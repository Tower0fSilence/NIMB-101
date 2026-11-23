/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101 feedback engine, phase E2.
 *
 * Format contract
 * ---------------
 * The graph is a 16 kHz stereo feedback network, played like a real no-input
 * board: a permanent, very low-level noise floor is amplified round a loop
 * whose gain passes unity only at the frequencies selected by the resonant
 * three-band EQ.  Keys are short disturbances of an already-live system, not
 * the sound source.  Each channel has its own short packed 12-bit loop delay
 * before the four-by-four matrix, so the loops are incommensurate and beat.
 *
 * The loop state is signed 12-bit Q11.  Dither is triangular (two independent
 * bits, half an LSB peak) with half of the previous quantisation error fed
 * back, keeping the required dithered/noise-shaped 12-bit storage without the
 * aggressive upward hiss of the E2 quantiser.  Quantisation happens only at
 * real storage boundaries.  Effect delay memory packs two 12-bit samples into
 * three bytes, mono, before the matrix sum; the four stereo loop delays use
 * the same packing, one line per side.  The result is reconstructed at the
 * FM-1's physical rate, 750000/17 Hz, by cubic interpolation and a two-pole
 * lowpass, then scaled into signed Q23.
 *
 * Nothing here is a synth engine.  Noise, gain, resonance, routing and the
 * effects in the loops are the whole instrument.
 */
#include "engine.h"
#include "plat.h"
#include "fastmath.h"
#include <string.h>

/* The linker's POOL is 0x54000 = 344,064 bytes.  A 240 x 60 canvas costs
 * 14,400 bytes and build.py keeps 8,192 bytes spare, so the largest round
 * delay pool we can take is 304 KiB (311,296 B).  Sixteen E1 delay slots use
 * 16 * 12,288 = 196,608 B of it, leaving room for the E2 reverbs. */
#define NIMB_POOL_BYTES   (304u * 1024u)
#define NIMB_POOL_BLKS    (NIMB_POOL_BYTES / 256u)
#define NIMB_DLY_SAMPLES  8192u                    /* 0.512 s at 16 kHz */
#define NIMB_DLY_BYTES    ((NIMB_DLY_SAMPLES * 3u) / 2u)

/* The feedback-path delay is the digital equivalent of a desk limiter's
 * look-ahead line: short settings whistle high, long settings drone low.  It
 * is a player-controlled 1..64 ms line, stored as dithered packed 12-bit
 * audio.  Four stereo lines cost 12 KiB. */
#define NIMB_LOOP_BYTES   (((NIMB_LOOP_LIMIT + 1u) / 2u) * 3u)

/* Small-signal loop growth at the default gain/EQ/out settings, in dB per
 * second.  Positive means a real desk would howl; the amplitude regulator
 * then sets the final radius.  Gain and output knobs move the player away
 * from this calibrated point in either direction. */
#define NIMB_GROWTH_DB_S  120.0f

/* The limiter ceiling is in Q11 units.  Like Lilliput's limiter, this is a
 * gain process; the only hard clamp is a last-resort safety net. */
#define NIMB_LIM_CEIL     900.0f

/* Mains drift table.  50 Hz is the power frequency in most of the world;
 * 60 Hz covers the other region.  Off and slow organic rates remain. */
static const float DRIFT_RATES[NIMB_DRIFT_RATES_N] = {
    0.0f, 0.1f, 0.5f, 1.0f, 5.0f, 10.0f, 25.0f, 50.0f, 60.0f
};

static uint8_t  nimb_fx_pool[NIMB_POOL_BYTES] __attribute__((aligned(4))) PLAT_POOL;
static uint16_t nimb_pool_map[NIMB_POOL_BLKS];

static nimb_settings_t cfg;

typedef struct {
    float b0, b1, b2, a1, a2;
    float z1, z2;
} nimb_bq;

typedef struct {
    uint16_t block;                 /* first 256-byte pool block, 0 = unallocated, 0xffff = failed */
    uint16_t len;
    uint16_t w;
    float    fb;
    float    wet;
    float    qerr;                  /* private noise-shaping error, not shared */
} nimb_fx_state_t;

static nimb_bq        bq[NIMB_CH][3][2];
static uint8_t        loop_mem[NIMB_CH][2][NIMB_LOOP_BYTES];
static uint16_t       loop_w[NIMB_CH];
static uint16_t       loop_len[NIMB_CH];      /* runtime, from the settings */
static int16_t        next_l[NIMB_CH], next_r[NIMB_CH]; /* one synchronous tick */
static float          qerr_l[NIMB_CH], qerr_r[NIMB_CH];
static float          seed_lp[NIMB_CH][2];
static float          dc_x[NIMB_CH][2], dc_y[NIMB_CH][2];
static float          fx_z[NIMB_CH][NIMB_SLOTS];
static float          fx_a[NIMB_CH][NIMB_SLOTS];
static nimb_fx_state_t fx[NIMB_CH][NIMB_SLOTS];

/* Per-channel loop regulation and the small-signal calibration trim. */
static float    loop_cal[NIMB_CH];
static float    loop_env[NIMB_CH];
static float    loop_gain[NIMB_CH];
static uint16_t loop_hold[NIMB_CH];
static float    growth_s[NIMB_CH];              /* estimated dB/s, for UI/renders */
static float    cal_eq[NIMB_CH], cal_fx[NIMB_CH]; /* calibration components */

/* Adjustable drift: a periodic mains-shaped walk or a slow bounded OU walk.
 * The EQ base values are kept so its centre can be detuned without losing
 * the player's knob positions. */
static int8_t   eq_base[NIMB_CH][3];
static float    drift_v[NIMB_CH];
static float    drift_phase;
static float    drift_ou[NIMB_CH];
static uint32_t drift_div;

/* The dirt models share five topologies; every channel and slot keeps its own
 * filters and sub-octave divider, so the same model can appear four times per
 * strip without sharing a state byte. */
typedef struct {
    float drive, level, bias, limit;
    float hp_a, lp_a, tone_a;
    float ap_a[2];                  /* fixed all-pass phase colour of the model */
    float mix;                      /* fuzz tone tilt, or the sub-octave amount */
    /* The phase shifter has its own LFO inside the insert.  It is an effect
     * control source, not a second oscillator voice or a synth engine. */
    float ph_rate, ph_depth, ph_res, ph_lo, ph_span;
    uint8_t topo;
} nimb_dirt_cfg_t;

#define NIMB_PHASE_STAGES 6u

typedef struct {
    float hp, lp, tone;             /* one-pole states */
    float sub_lp, sub_prev, env;    /* the sub-octave tracker */
    int8_t sub_flip;
    float os_prev;                  /* 4x clipper: previous baseband input */
    float os_hist[9];               /* 4x clipper: decimation FIR history */
    uint8_t os_init;
    float nz_pink, nz_brown;        /* this insert's own noise colour */
    float ph_ap[NIMB_PHASE_STAGES]; /* smoothed all-pass coefficients */
    float ph_z[NIMB_PHASE_STAGES];  /* all-pass states */
    float ph_phase;                 /* internal LFO phase, turns */
    uint8_t ph_ctrl;                /* coefficient-update divider */
    float oct_dc, oct_hp, oct_bp;   /* upper-octave rectifier tracking */
} nimb_dirt_state_t;

static nimb_dirt_cfg_t   dcfg[NIMB_CH][NIMB_SLOTS];
static nimb_dirt_state_t dst[NIMB_CH][NIMB_SLOTS];
static nimb_bq           dirt_eq[NIMB_CH][NIMB_SLOTS];

static float          inj_env[NIMB_CH];
static volatile uint8_t inj_pending[NIMB_CH];
static float          ingain[NIMB_CH], outgain[NIMB_CH];
static float          spread_l[NIMB_CH], spread_r[NIMB_CH];
static float          mx[NIMB_CH][NIMB_CH];

static uint32_t  engine_seed = 0x4E494D31u;
static uint32_t  rng = 0x4E494D31u;
static uint32_t  phase;                     /* 0..135: output-rate fractional index */
static float     hist_l[5], hist_r[5];      /* oldest .. newest, catmull uses [1..4] */
static nimb_bq    out_lp[2];                /* two-pole output reconstruction */
static float     master_now;
static float     internal_l, internal_r;
static uint32_t  watchdog_events;
static uint8_t   hist_ready;

static int16_t q11_quant(float x, float *err); /* delay storage uses it before its definition */

static uint32_t  taps[4];
static uint8_t   tap_n, tap_i;
static uint32_t  bpm_now = 120u;

/* ------------------------------------------------------------------ pool --- */

/* Block ids are 1-based: 0 is the "unallocated" sentinel in nimb_fx_state_t. */
static int nimb_pool_alloc(uint32_t bytes, uint16_t *out)
{
    uint32_t need = (bytes + 255u) / 256u, start, e, i;
    if (!need) need = 1u;
    for (start = 1u; start + need - 1u <= NIMB_POOL_BLKS; ) {
        if (nimb_pool_map[start]) { start++; continue; }
        e = start;
        while (e < start + need && !nimb_pool_map[e]) e++;
        if (e == start + need) {
            for (i = start; i < e; i++)
                nimb_pool_map[i] = (uint16_t)start;
            *out = (uint16_t)start;
            return 1;
        }
        start = e;
    }
    return 0;
}

static void nimb_pool_free(uint16_t block)
{
    uint32_t i;
    if (!block || block > NIMB_POOL_BLKS || nimb_pool_map[block] != block)
        return;
    for (i = block; i <= NIMB_POOL_BLKS && nimb_pool_map[i] == block; i++)
        nimb_pool_map[i] = 0u;
}

static uint8_t *nimb_pool_ptr(uint16_t block)
{
    return block && block <= NIMB_POOL_BLKS ?
        nimb_fx_pool + ((uint32_t)block - 1u) * 256u : nimb_fx_pool;
}

uint32_t nimb_engine_mem_free(void)
{
    uint32_t i, n = 0u;
    for (i = 1u; i <= NIMB_POOL_BLKS; i++)
        if (!nimb_pool_map[i]) n++;
    return n;
}

/* ------------------------------------------------------------ 12-bit pack --- */

static int16_t unpack12(uint16_t v)
{
    v &= 0x0FFFu;
    return (int16_t)(v & 0x0800u ? (int32_t)v - 0x1000 : (int32_t)v);
}

static uint16_t pack12(int16_t v)
{
    return (uint16_t)((int32_t)v & 0x0FFFu);
}

/* two samples per three bytes: [a11..a4][a3..a0 b11..b8][b7..b0] */
static int16_t delay_read(const nimb_fx_state_t *d, uint16_t idx)
{
    const uint8_t *p;
    uint32_t off;
    uint16_t v;
    if (!d->block || d->block == 0xFFFFu || idx >= d->len)
        return 0;
    p = nimb_pool_ptr(d->block);
    off = ((uint32_t)idx >> 1u) * 3u;
    if (idx & 1u)
        v = (uint16_t)(((uint16_t)(p[off + 1u] & 0x0Fu) << 8u) | p[off + 2u]);
    else
        v = (uint16_t)(((uint16_t)p[off] << 4u) | (p[off + 1u] >> 4u));
    return unpack12(v);
}

static void delay_write(nimb_fx_state_t *d, uint16_t idx, int16_t s)
{
    uint8_t *p;
    uint32_t off;
    uint16_t v = pack12(s);
    if (!d->block || d->block == 0xFFFFu || idx >= d->len)
        return;
    p = nimb_pool_ptr(d->block);
    off = ((uint32_t)idx >> 1u) * 3u;
    if (idx & 1u) {
        p[off + 1u] = (uint8_t)((p[off + 1u] & 0xF0u) | (v >> 8u));
        p[off + 2u] = (uint8_t)v;
    } else {
        p[off] = (uint8_t)(v >> 4u);
        p[off + 1u] = (uint8_t)((p[off + 1u] & 0x0Fu) | ((v & 0x0Fu) << 4u));
    }
}

/* Short feedback-path delay.  Packed exactly like the FX delay memory: two
 * 12-bit samples in three bytes.  The read position is the current write
 * position, i.e. the oldest sample in the ring.  A second tap one sample older
 * lets drift interpolate the line continuously instead of stepping in whole
 * samples. */
static int16_t loop_read_at(uint32_t c, uint32_t side, uint16_t idx)
{
    const uint8_t *p = loop_mem[c][side];
    uint32_t off;
    uint16_t v;
    if (idx >= loop_len[c]) idx = (uint16_t)(((uint32_t)idx + loop_len[c] - 1u) % loop_len[c]);
    off = ((uint32_t)idx >> 1u) * 3u;
    if (idx & 1u)
        v = (uint16_t)(((uint16_t)(p[off + 1u] & 0x0Fu) << 8u) | p[off + 2u]);
    else
        v = (uint16_t)(((uint16_t)p[off] << 4u) | (p[off + 1u] >> 4u));
    return unpack12(v);
}

static int16_t loop_read(uint32_t c, uint32_t side)
{
    return loop_read_at(c, side, loop_w[c]);
}

static float loop_read_frac(uint32_t c, uint32_t side, float frac)
{
    float now = (float)loop_read_at(c, side, loop_w[c]);
    if (frac <= 0.0f) return now;
    {
        uint16_t older = (uint16_t)(loop_w[c] ? loop_w[c] - 1u : loop_len[c] - 1u);
        float prev = (float)loop_read_at(c, side, older);
        return now + frac * (prev - now);
    }
}

static void loop_write(uint32_t c, uint32_t side, int16_t s)
{
    uint8_t *p = loop_mem[c][side];
    uint16_t idx = loop_w[c], v = pack12(s);
    uint32_t off = ((uint32_t)idx >> 1u) * 3u;
    if (idx & 1u) {
        p[off + 1u] = (uint8_t)((p[off + 1u] & 0xF0u) | (v >> 8u));
        p[off + 2u] = (uint8_t)v;
    } else {
        p[off] = (uint8_t)(v >> 4u);
        p[off + 1u] = (uint8_t)((p[off + 1u] & 0x0Fu) | ((v & 0x0Fu) << 4u));
    }
}

static uint16_t delay_len(int8_t p)
{
    /* The insert is in the feedback path, so its time has to be in the same
     * 1..64 ms range as a channel loop.  The old 0.5 s mapping spanned hundreds
     * of combs per knob step and the resonant EQ pinned one tooth: the TIME
     * knob moved hiss, not pitch.  Four samples per step is audible. */
    uint32_t n = (uint32_t)(p + 127) * 4u + NIMB_LOOP_MIN;
    if (n > NIMB_LOOP_LIMIT) n = NIMB_LOOP_LIMIT;
    return (uint16_t)n;
}

static void delay_config(nimb_fx_state_t *d, const int8_t p[4])
{
    uint16_t len = delay_len(p[0]);
    d->fb  = (float)p[1] / 127.0f * 0.94f;
    d->wet = (float)(p[2] + 127) / 254.0f;
    if (d->block && d->block != 0xFFFFu && len != d->len) {
        d->len = len;
        d->w = 0;
        memset(nimb_pool_ptr(d->block), 0, NIMB_DLY_BYTES);
    } else {
        d->len = len;
    }
}

static float delay_process(nimb_fx_state_t *d, float x)
{
    int16_t y;
    if (!d->block || d->block == 0xFFFFu || !d->len)
        return x;                            /* allocation failed: straight wire */
    y = delay_read(d, d->w);
    delay_write(d, d->w, q11_quant(x + d->fb * (float)y, &d->qerr));
    if (++d->w >= d->len) d->w = 0;
    return x + d->wet * ((float)y - x);      /* stay floating until the loop write */
}

/* ----------------------------------------------------------------- maths --- */

static uint32_t rnd(void)
{
    rng = rng * 1664525u + 1013904223u;
    return rng;
}

static int bad_float(float x)
{
    fm_bits_t b;
    b.f = x;
    return (b.u & 0x7F800000u) == 0x7F800000u;
}

static int16_t q11_quant(float x, float *err)
{
    int32_t v;
    float shaped, d;
    uint32_t a, c;
    if (bad_float(x)) { watchdog_events++; return 0; }
    a = rnd(); c = rnd();
    d = 0.5f * (float)((int32_t)(a >> 31) - (int32_t)(c >> 31)); /* +/-0.5 LSB TPDF */
    shaped = x + 0.5f * *err + d;                  /* gentle first-order shaping */
    v = (int32_t)(shaped + (shaped >= 0.0f ? 0.5f : -0.5f));
    if (v > NIMB_Q11_MAX) v = NIMB_Q11_MAX;
    else if (v < NIMB_Q11_MIN) v = NIMB_Q11_MIN;
    *err = x - (float)v;                           /* private error feedback */
    if (*err > 1.0f) *err = 1.0f;
    else if (*err < -1.0f) *err = -1.0f;
    return (int16_t)v;
}

static float softclip(float x)
{
    return (float)NIMB_Q11_MAX * fm_tanhf(x / (float)NIMB_Q11_MAX);
}

static float dc_block(uint32_t ch, uint32_t side, float x)
{
    float y = x - dc_x[ch][side] + 0.995f * dc_y[ch][side];
    dc_x[ch][side] = x;
    dc_y[ch][side] = y;
    return y;
}

static float bq_run(nimb_bq *b, float x)
{
    float y = b->b0 * x + b->z1;
    b->z1 = b->b1 * x - b->a1 * y + b->z2;
    b->z2 = b->b2 * x - b->a2 * y;
    return y;
}

static void bq_lowshelf_calc(nimb_bq *b, float fc, float db)
{
    float A = fm_db2lin(db * 0.5f), w = FM_TWO_PI * fc / (float)NIMB_RATE;
    float cw = fm_cosf(w), sw = fm_sinf(w);
    float al = sw * 0.5f * fm_sqrtf((A + 1.0f / A) * (1.0f / 0.9f - 1.0f) + 2.0f);
    float t = 2.0f * fm_sqrtf(A) * al;
    float b0 = A * ((A + 1.0f) - (A - 1.0f) * cw + t);
    float b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw);
    float b2 = A * ((A + 1.0f) - (A - 1.0f) * cw - t);
    float a0 = (A + 1.0f) + (A - 1.0f) * cw + t;
    float a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw);
    float a2 = (A + 1.0f) + (A - 1.0f) * cw - t;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
}

static void bq_lowshelf(nimb_bq *b, float fc, float db)
{
    bq_lowshelf_calc(b, fc, db);
    b->z1 = b->z2 = 0.0f;
}

static void bq_peak_calc(nimb_bq *b, float fc, float db)
{
    float A = fm_db2lin(db * 0.5f), w = FM_TWO_PI * fc / (float)NIMB_RATE;
    float al = fm_sinf(w) / (2.0f * 0.8f), cw = fm_cosf(w);
    float b0 = 1.0f + al * A, b1 = -2.0f * cw, b2 = 1.0f - al * A;
    float a0 = 1.0f + al / A, a1 = -2.0f * cw, a2 = 1.0f - al / A;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
}

static void bq_peak(nimb_bq *b, float fc, float db)
{
    bq_peak_calc(b, fc, db);
    b->z1 = b->z2 = 0.0f;
}

/* The board's three fixed bands stay peaking bands, but each knob moves its
 * centre inside that band and raises Q with boost.  That is what makes the
 * console's EQ a pitch control: the loop only sings where its gain passes
 * unity, so turning a band moves the dominant tone. */
static void bq_peak_q_calc(nimb_bq *b, float fc, float db, float q)
{
    float A = fm_db2lin(db * 0.5f), w = FM_TWO_PI * fc / (float)NIMB_RATE;
    float alpha = fm_sinf(w) / (2.0f * q), cw = fm_cosf(w);
    float b0 = 1.0f + alpha * A, b1 = -2.0f * cw, b2 = 1.0f - alpha * A;
    float a0 = 1.0f + alpha / A, a1 = -2.0f * cw, a2 = 1.0f - alpha / A;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
}

static void bq_eq_band_calc(nimb_bq *b, int8_t knob, float fmin, float octaves, float detune)
{
    float u = ((float)knob + 127.0f) / 254.0f;
    float fc = fmin * fm_exp2f(u * octaves + detune);
    float db = (float)knob * 0.14f;               /* -17.8 .. +17.8 dB */
    float q = 1.5f + 14.0f * (db > 0.0f ? db / 18.0f : 0.0f);
    if (fc > 6500.0f) fc = 6500.0f;
    bq_peak_q_calc(b, fc, db, q);
}

static void bq_eq_band(nimb_bq *b, int8_t knob, float fmin, float octaves)
{
    bq_eq_band_calc(b, knob, fmin, octaves, 0.0f);
    b->z1 = b->z2 = 0.0f;
}

/* Butterworth 2-pole lowpass.  The caller supplies the rate because the loop
 * bandwidth filter runs at 16 kHz while reconstruction runs at 44.1 kHz. */
static void bq_lowpass_at(nimb_bq *b, float fc, float q, float rate)
{
    float w = FM_TWO_PI * fc / rate;
    float cw = fm_cosf(w), alpha = fm_sinf(w) / (2.0f * q);
    float b0 = (1.0f - cw) * 0.5f, b1 = 1.0f - cw, b2 = b0;
    float a0 = 1.0f + alpha, a1 = -2.0f * cw, a2 = 1.0f - alpha;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
    b->z1 = b->z2 = 0.0f;
}

static void bq_lowpass(nimb_bq *b, float fc, float q)
{
    bq_lowpass_at(b, fc, q, 44117.65f);
}

static void bq_flat(nimb_bq *b)
{
    b->b0 = 1.0f;
    b->b1 = b->b2 = b->a1 = b->a2 = 0.0f;
    b->z1 = b->z2 = 0.0f;
}

static void bq_highshelf(nimb_bq *b, float fc, float db)
{
    float A = fm_db2lin(db * 0.5f), w = FM_TWO_PI * fc / (float)NIMB_RATE;
    float cw = fm_cosf(w), sw = fm_sinf(w);
    float al = sw * 0.5f * fm_sqrtf((A + 1.0f / A) * (1.0f / 0.9f - 1.0f) + 2.0f);
    float t = 2.0f * fm_sqrtf(A) * al;
    float b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + t);
    float b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw);
    float b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - t);
    float a0 = (A + 1.0f) - (A - 1.0f) * cw + t;
    float a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw);
    float a2 = (A + 1.0f) - (A - 1.0f) * cw - t;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
    b->z1 = b->z2 = 0.0f;
}

/* -------------------------------------------------------------- catalogue --- */

enum { TOPO_NONE, TOPO_CLEAN, TOPO_TREBLE, TOPO_SOFT, TOPO_HARD, TOPO_FUZZ, TOPO_SUB,
       TOPO_LP, TOPO_DLY, TOPO_PHASE, TOPO_PERC, TOPO_FUZZOP, TOPO_OCTFUZZ, TOPO_GOLD };

typedef struct {
    const char *name;
    const char *pn[4];              /* knob names, "" when the slot is unused */
    int8_t      pd[4];              /* defaults, -127..127 */
    uint8_t     topo;
    uint8_t     tap;                /* 1: this effect can use the tapped tempo */
    float       gain;               /* drive at the middle of K1 */
    float       hp;                 /* pre-clip high-pass, Hz (0: none) */
    float       lp;                 /* clipping-stage low-pass, Hz */
    float       limit;              /* hard-clip level, 0..1 */
    float       mid;                /* fixed mid lift/scoop, dB */
    float       bias;               /* fixed asymmetry, 0..1 */
} nimb_fx_info_t;

static const nimb_fx_info_t FX_INFO[NIMB_FX_N] = {
    [NIMB_FX_NONE] = { .name = "NONE", .topo = TOPO_NONE },

    [NIMB_FX_CLEAN] = { .name = "CLEAN", .pn = {"GAIN", "TONE", "LEVEL", "BODY"},
        .pd = {48, 0, 0, 0}, .topo = TOPO_CLEAN, .gain = 1.2f, .lp = 9000.0f, .limit = 1.0f },
    [NIMB_FX_TREBLE] = { .name = "TREBLE", .pn = {"GAIN", "TONE", "LEVEL", "BODY"},
        .pd = {40, 30, 0, 0}, .topo = TOPO_TREBLE, .gain = 1.5f, .hp = 1400.0f,
        .lp = 9000.0f, .limit = 1.0f },

    [NIMB_FX_SCREAM] = { .name = "SCREAM", .pn = {"DRIVE", "TONE", "LEVEL", "BITE"},
        .pd = {72, 0, -6, 0}, .topo = TOPO_SOFT, .gain = 2.2f, .hp = 720.0f,
        .lp = 4500.0f, .limit = 1.0f, .mid = 6.0f, .bias = 0.10f },
    [NIMB_FX_PONY] = { .name = "PONY", .pn = {"GAIN", "TONE", "LEVEL", "BITE"},
        .pd = {60, 0, 0, 0}, .topo = TOPO_SOFT, .gain = 1.8f, .hp = 400.0f,
        .lp = 7000.0f, .limit = 1.0f, .mid = 3.0f, .bias = 0.05f },
    [NIMB_FX_OCD] = { .name = "OCD", .pn = {"DRIVE", "TONE", "LEVEL", "BITE"},
        .pd = {70, 6, -6, 10}, .topo = TOPO_SOFT, .gain = 2.6f, .hp = 250.0f,
        .lp = 6000.0f, .limit = 1.0f, .mid = 2.0f, .bias = 0.05f },
    [NIMB_FX_OD250] = { .name = "OD250", .pn = {"DRIVE", "TONE", "LEVEL", "GRIT"},
        .pd = {68, 0, -6, 0}, .topo = TOPO_SOFT, .gain = 2.8f, .hp = 120.0f,
        .lp = 5000.0f, .limit = 1.0f },
    [NIMB_FX_DISTP] = { .name = "DIST+", .pn = {"DIST", "TONE", "LEVEL", "GRIT"},
        .pd = {76, 0, -10, 0}, .topo = TOPO_SOFT, .gain = 3.2f, .hp = 160.0f,
        .lp = 4500.0f, .limit = 0.95f },

    [NIMB_FX_RODENT] = { .name = "RODENT", .pn = {"DIST", "FILTER", "LEVEL", "GRIT"},
        .pd = {80, -10, -10, 20}, .topo = TOPO_HARD, .gain = 3.6f, .hp = 120.0f,
        .lp = 4200.0f, .limit = 0.90f, .mid = 2.0f },
    [NIMB_FX_DS1] = { .name = "DS1", .pn = {"DIST", "TONE", "LEVEL", "GRIT"},
        .pd = {70, 0, -8, 10}, .topo = TOPO_HARD, .gain = 3.2f, .hp = 180.0f,
        .lp = 5500.0f, .limit = 0.95f },
    [NIMB_FX_HM1] = { .name = "HM1", .pn = {"DIST", "TONE", "LEVEL", "MID"},
        .pd = {80, 10, -10, 30}, .topo = TOPO_HARD, .gain = 4.2f, .hp = 200.0f,
        .lp = 3800.0f, .limit = 0.85f, .mid = 8.0f },
    [NIMB_FX_SWEDE] = { .name = "SWEDE", .pn = {"DIST", "TONE", "LEVEL", "MID"},
        .pd = {86, 20, -12, 40}, .topo = TOPO_HARD, .gain = 5.0f, .hp = 250.0f,
        .lp = 3400.0f, .limit = 0.80f, .mid = 10.0f },
    [NIMB_FX_METAL] = { .name = "METAL", .pn = {"DIST", "TONE", "LEVEL", "MID"},
        .pd = {82, 0, -12, 20}, .topo = TOPO_HARD, .gain = 4.6f, .hp = 300.0f,
        .lp = 5000.0f, .limit = 0.85f, .mid = -10.0f },
    [NIMB_FX_BROWN] = { .name = "BROWN", .pn = {"DRIVE", "TONE", "LEVEL", "BITE"},
        .pd = {70, 0, -8, 20}, .topo = TOPO_HARD, .gain = 4.0f, .hp = 160.0f,
        .lp = 4500.0f, .limit = 0.90f, .mid = 4.0f },
    [NIMB_FX_VH4] = { .name = "VH4", .pn = {"DRIVE", "TONE", "LEVEL", "BITE"},
        .pd = {74, 0, -10, 16}, .topo = TOPO_HARD, .gain = 4.4f, .hp = 140.0f,
        .lp = 4000.0f, .limit = 0.90f, .mid = 2.0f },
    [NIMB_FX_GOLD] = { .name = "GOLD", .pn = {"DRIVE", "TONE", "LEVEL", "SAG"},
        .pd = {72, 0, -8, 40}, .topo = TOPO_GOLD, .gain = 5.5f, .hp = 90.0f,
        .lp = 4200.0f, .limit = 0.70f, .mid = 3.0f },

    [NIMB_FX_PUFF] = { .name = "PUFF", .pn = {"SUSTAIN", "TONE", "LEVEL", "BIAS"},
        .pd = {76, 0, -8, 30}, .topo = TOPO_FUZZ, .gain = 3.0f, .hp = 60.0f,
        .lp = 3000.0f, .limit = 1.0f, .bias = 0.05f },
    [NIMB_FX_OPUFF] = { .name = "OPUFF", .pn = {"SUSTAIN", "TONE", "LEVEL", "CONTOUR"},
        .pd = {74, -100, -8, 50}, .topo = TOPO_FUZZOP, .gain = 2.8f, .hp = 55.0f,
        .lp = 1200.0f, .limit = 1.0f, .bias = 0.05f, .mid = -2.0f },
    [NIMB_FX_FF] = { .name = "FF", .pn = {"FUZZ", "TONE", "LEVEL", "BIAS"},
        .pd = {70, 0, -10, 40}, .topo = TOPO_FUZZ, .gain = 3.6f, .hp = 40.0f,
        .lp = 2500.0f, .limit = 1.0f, .mid = 2.0f, .bias = 0.15f },
    [NIMB_FX_BENDER] = { .name = "BENDER", .pn = {"FUZZ", "TONE", "LEVEL", "BIAS"},
        .pd = {74, 0, -10, 30}, .topo = TOPO_FUZZ, .gain = 4.0f, .hp = 100.0f,
        .lp = 2800.0f, .limit = 1.0f, .mid = 4.0f, .bias = 0.10f },
    [NIMB_FX_PERC] = { .name = "PERC", .pn = {"FUZZ", "TONE", "LEVEL", "PERC"},
        .pd = {74, 100, -8, 45}, .topo = TOPO_PERC, .gain = 3.4f, .hp = 60.0f,
        .lp = 9000.0f, .limit = 1.0f, .mid = 12.0f, .bias = 0.18f },
    [NIMB_FX_OCTFUZZ] = { .name = "OCTFUZZ", .pn = {"FUZZ", "TONE", "LEVEL", "OCT"},
        .pd = {72, 0, -8, 55}, .topo = TOPO_OCTFUZZ, .gain = 3.4f, .hp = 50.0f,
        .lp = 2600.0f, .limit = 1.0f, .mid = 2.0f, .bias = 0.15f },
    [NIMB_FX_SUBFUZZ] = { .name = "SUBFUZZ", .pn = {"FUZZ", "TONE", "LEVEL", "SUB"},
        .pd = {80, 0, -8, 60}, .topo = TOPO_SUB, .gain = 3.2f, .hp = 70.0f,
        .lp = 2600.0f, .limit = 1.0f, .bias = 0.02f },

    [NIMB_FX_LP1] = { .name = "LP1", .pn = {"CUT", "", "", ""},
        .pd = {80, 0, 0, 0}, .topo = TOPO_LP },
    [NIMB_FX_DLY] = { .name = "DLY1", .pn = {"TIME", "FB", "MIX", ""},
        .pd = {40, 90, 96, 0}, .topo = TOPO_DLY },
    [NIMB_FX_PHASE] = { .name = "PHASE", .pn = {"RATE", "DEPTH", "RES", "TONE"},
        .pd = {20, 127, 64, 40}, .topo = TOPO_PHASE },
};

/* Real pedals are not just different gains: their input and output coupling
 * networks leave a different phase slope.  In a no-input loop that slope picks
 * the resonator, so give each model its own small, fixed all-pass colour.  The
 * values are deliberately gentle - they move the tooth, not replace it. */
static const float MODEL_PHASE[NIMB_FX_N][2] = {
    [NIMB_FX_CLEAN]    = {  0.00f,  0.00f },
    [NIMB_FX_TREBLE]   = { -0.55f, -0.30f },
    [NIMB_FX_SCREAM]   = {  0.75f,  0.38f },
    [NIMB_FX_PONY]     = { -0.75f, -0.38f },
    [NIMB_FX_OCD]      = {  0.70f,  0.35f },
    [NIMB_FX_OD250]    = { -0.45f, -0.20f },
    [NIMB_FX_DISTP]    = { -0.25f, -0.12f },
    [NIMB_FX_RODENT]   = {  0.00f,  0.00f },
    [NIMB_FX_DS1]      = {  0.25f,  0.12f },
    [NIMB_FX_HM1]      = {  0.85f,  0.45f },
    [NIMB_FX_SWEDE]    = {  0.90f,  0.50f },
    [NIMB_FX_METAL]    = {  0.00f,  0.00f },
    [NIMB_FX_BROWN]    = {  0.60f,  0.30f },
    [NIMB_FX_VH4]      = {  0.50f,  0.25f },
    [NIMB_FX_GOLD]     = {  0.55f,  0.28f },
    [NIMB_FX_PUFF]     = { -0.50f, -0.25f },
    [NIMB_FX_OPUFF]    = { -0.90f, -0.50f },
    [NIMB_FX_FF]       = { -0.65f, -0.35f },
    [NIMB_FX_BENDER]   = { -0.80f, -0.45f },
    [NIMB_FX_PERC]     = {  0.90f,  0.50f },
    [NIMB_FX_OCTFUZZ]  = { -0.60f, -0.30f },
    [NIMB_FX_SUBFUZZ]  = {  0.00f,  0.00f },
};

static const nimb_fx_info_t *info_of(uint8_t type)
{
    return type < NIMB_FX_N ? &FX_INFO[type] : &FX_INFO[NIMB_FX_NONE];
}

/* Storage IDs are append-only; this is the order the PRESET knob walks. */
const uint8_t NIMB_FX_ORDER[NIMB_FX_N] = {
    NIMB_FX_NONE, NIMB_FX_CLEAN, NIMB_FX_TREBLE, NIMB_FX_SCREAM, NIMB_FX_PONY,
    NIMB_FX_OD250, NIMB_FX_DISTP, NIMB_FX_DS1, NIMB_FX_OCD, NIMB_FX_RODENT,
    NIMB_FX_HM1, NIMB_FX_SWEDE, NIMB_FX_METAL, NIMB_FX_BROWN, NIMB_FX_GOLD,
    NIMB_FX_VH4, NIMB_FX_PUFF, NIMB_FX_OPUFF, NIMB_FX_FF, NIMB_FX_BENDER,
    NIMB_FX_PERC, NIMB_FX_OCTFUZZ, NIMB_FX_SUBFUZZ, NIMB_FX_PHASE,
    NIMB_FX_LP1, NIMB_FX_DLY
};

uint8_t nimb_fx_is_drive(uint8_t type)
{
    return (type >= NIMB_FX_CLEAN && type < NIMB_FX_LP1) ||
           (type >= NIMB_FX_PERC && type <= NIMB_FX_GOLD);
}

const char *nimb_fx_name(uint8_t type) { return info_of(type)->name; }

const char *nimb_fx_param_name(uint8_t type, uint32_t i)
{
    return i < 4u ? info_of(type)->pn[i] : "";
}

void nimb_fx_defaults(uint8_t type, int8_t p[4])
{
    uint32_t i;
    const nimb_fx_info_t *f = info_of(type);
    for (i = 0; i < 4u; i++) p[i] = f->pd[i];
}

/* --------------------------------------------------------------- dirt DSP --- */

static float op1(float *z, float a, float x)
{
    *z += a * (x - *z);
    return *z;
}

static float op1_a(float fc)
{
    if (fc <= 0.0f) return 0.000001f;
    if (fc >= (float)NIMB_RATE * 0.45f) return 1.0f;
    return 1.0f - fm_expf(-FM_TWO_PI * fc / (float)NIMB_RATE);
}

/* -------------------------------------------------------------- phaser DSP --- */

/* First-order all-pass, H(z) = (a + z^-1) / (1 + a z^-1).  Its magnitude is
 * exactly one; only the phase moves.  fm_tanf keeps the coefficient accurate
 * near 4 kHz, where the pole is close to the unit circle at this rate. */
static float phase_ap_a(float fc)
{
    float t;
    if (fc < 30.0f) fc = 30.0f;
    else if (fc > 7000.0f) fc = 7000.0f;
    t = fm_tanf(FM_PI * fc / (float)NIMB_RATE);
    return (1.0f - t) / (1.0f + t);
}

/* Direct-form all-pass section.  Magnitude is one for any |a| < 1. */
static float ap1_run(float *z, float a, float x)
{
    float y = a * x + *z;
    *z = x - a * y;
    return y;
}

/* A fixed a=0 all-pass is just a unit delay, which would detune every model.
 * Blend from the dry signal with the coefficient itself so "no colour" really
 * is a straight wire and larger coefficients give more phase slope. */
static float ap1_colour(float *z, float a, float x)
{
    float y = ap1_run(z, a, x);
    return x + (a / 0.92f) * (y - x);
}

static void phase_config(uint32_t c, uint32_t s, const int8_t p[4])
{
    nimb_dirt_cfg_t *g = &dcfg[c][s];
    float u0 = ((float)p[0] + 127.0f) / 254.0f;
    float u1 = ((float)p[1] + 127.0f) / 254.0f;
    float u2 = ((float)p[2] + 127.0f) / 254.0f;
    float u3 = ((float)p[3] + 127.0f) / 254.0f;
    float hi;

    g->topo = TOPO_PHASE;
    /* 0.05..2 Hz.  The LFO belongs to the insert, like the motor in a real
     * phaser pedal; it is not a separate voice or a synth engine. */
    g->ph_rate  = 0.05f * fm_exp2f(u0 * 5.3f);
    g->ph_depth = 0.10f + 0.90f * u1;
    g->ph_res   = u2;
    g->ph_lo    = 140.0f * fm_exp2f(u3 * 4.0f);
    if (g->ph_lo > 1800.0f) g->ph_lo = 1800.0f;
    /* A real pedal's sweep is wide enough to move the notch, but in a feedback
     * loop too wide a range just hops between adjacent comb modes. */
    hi = g->ph_lo * (1.4f + 4.0f * g->ph_depth);
    if (hi > 7200.0f) hi = 7200.0f;
    g->ph_span = fm_log2f(hi / g->ph_lo);
}

/* Six staggered all-pass sections sweep together.  The phase response gives
 * the feedback loop a movable resonance; the small dry blend makes the sweep
 * audible even when the loop is below unity. */
static float phase_process(uint32_t c, uint32_t s, float x)
{
    nimb_dirt_cfg_t *g = &dcfg[c][s];
    nimb_dirt_state_t *d = &dst[c][s];
    float dry = x;
    uint32_t i;

    d->ph_phase += g->ph_rate / (float)NIMB_RATE;
    if (d->ph_phase >= 1.0f) d->ph_phase -= 1.0f;

    if (++d->ph_ctrl >= 8u) {
        float sw = fm_sin_turns(d->ph_phase);
        float u = 0.5f + 0.5f * sw * g->ph_depth;
        float center = g->ph_lo * fm_exp2f(u * g->ph_span);
        d->ph_ctrl = 0;
        for (i = 0; i < NIMB_PHASE_STAGES; i++) {
            float off = ((float)i - 0.5f * (float)(NIMB_PHASE_STAGES - 1u)) * 0.30f;
            float fc = center * fm_exp2f(off);
            float a = phase_ap_a(fc);
            /* RES nudges the poles towards the unit circle: steeper phase,
             * still unity magnitude and still unconditionally stable. */
            a *= 0.88f + 0.11f * g->ph_res;
            if (a > 0.97f) a = 0.97f;
            else if (a < -0.97f) a = -0.97f;
            d->ph_ap[i] += 0.25f * (a - d->ph_ap[i]);
        }
    }

    for (i = 0; i < NIMB_PHASE_STAGES; i++)
        x = ap1_run(&d->ph_z[i], d->ph_ap[i], x);
    {
        float wet = 0.35f + 0.60f * g->ph_depth;
        return (1.0f - wet) * dry + wet * x;
    }
}

static void dirt_config(uint32_t c, uint32_t s, uint8_t type, const int8_t p[4])
{
    const nimb_fx_info_t *f = info_of(type);
    nimb_dirt_cfg_t *g = &dcfg[c][s];
    float u0 = ((float)p[0] + 127.0f) / 254.0f;
    float u1 = ((float)p[1] + 127.0f) / 254.0f;
    float u3 = ((float)p[3] + 127.0f) / 254.0f;
    float fc;

    g->topo  = f->topo;
    g->drive = f->gain * fm_exp2f((u0 - 0.5f) * 3.0f);
    /* Makeup falls as drive rises: clipping must grow progressively, not jump
     * straight to a square wave at the default knob position. */
    g->level = fm_db2lin((float)p[2] * 0.10f) / (1.0f + 0.10f * g->drive);
    g->limit = f->limit;
    g->bias  = f->bias;
    g->hp_a  = op1_a(f->hp);
    g->lp_a  = op1_a(f->lp > 0.0f ? f->lp : 12000.0f);
    fc = 350.0f * fm_exp2f(u1 * 4.2f);
    if (fc > 7200.0f) fc = 7200.0f;
    g->tone_a = op1_a(fc);
    /* The tone knob also tilts the coupling-network phase, so the resonator
     * glides with the knob instead of only changing its amplitude. */
    g->ap_a[0] = MODEL_PHASE[type][0] * (0.65f + 0.70f * u1);
    g->ap_a[1] = MODEL_PHASE[type][1] * (0.65f + 0.70f * u1);
    if (g->ap_a[0] > 0.92f) g->ap_a[0] = 0.92f;
    else if (g->ap_a[0] < -0.92f) g->ap_a[0] = -0.92f;
    if (g->ap_a[1] > 0.92f) g->ap_a[1] = 0.92f;
    else if (g->ap_a[1] < -0.92f) g->ap_a[1] = -0.92f;
    g->mix = u1;
    if (f->topo == TOPO_FUZZ)     g->bias += (u3 - 0.5f) * 0.40f;
    if (f->topo == TOPO_PERC)     g->bias += (u3 - 0.5f) * 0.50f;
    if (f->topo == TOPO_FUZZOP)   g->bias += (u3 - 0.5f) * 0.20f;
    if (f->topo == TOPO_OCTFUZZ) {
        g->bias += (u3 - 0.5f) * 0.20f;
        g->mix = u3;                            /* octave blend */
    }
    if (f->topo == TOPO_SUB)      g->mix = u3;
    if (f->topo == TOPO_GOLD)     g->mix = u3;   /* power-amp sag */

    switch (f->topo) {
    case TOPO_CLEAN:
    case TOPO_TREBLE:
        bq_lowshelf_calc(&dirt_eq[c][s], 250.0f, (u3 - 0.5f) * 20.0f);
        break;
    case TOPO_SOFT:
        bq_peak_calc(&dirt_eq[c][s], 2000.0f, (u3 - 0.5f) * 18.0f);
        break;
    case TOPO_HARD:
        bq_peak_calc(&dirt_eq[c][s], 800.0f, f->mid + (u3 - 0.5f) * 18.0f);
        break;
    case TOPO_PERC:
        bq_peak_calc(&dirt_eq[c][s], 3000.0f, f->mid + (u3 - 0.5f) * 10.0f);
        break;
    case TOPO_FUZZOP:
        bq_lowshelf_calc(&dirt_eq[c][s], 120.0f, (u3 - 0.5f) * 16.0f);
        break;
    case TOPO_OCTFUZZ:
        bq_peak_calc(&dirt_eq[c][s], 1800.0f, f->mid + (u1 - 0.5f) * 12.0f);
        break;
    case TOPO_GOLD:
        bq_lowshelf_calc(&dirt_eq[c][s], 180.0f, f->mid + (u3 - 0.5f) * 8.0f);
        break;
    default:
        bq_flat(&dirt_eq[c][s]);
        break;
    }
}

/* Re-centre the three fixed EQ bands around the player's knob positions.  The
 * detune is in octaves and is applied at a slow control rate so the biquad
 * coefficients do not chatter at audio rate. */
static void eq_detune(uint32_t c, float oct)
{
    bq_eq_band_calc(&bq[c][0][0], eq_base[c][0],  50.0f, 3.0f, oct);
    bq_eq_band_calc(&bq[c][0][1], eq_base[c][1],  50.0f, 3.0f, oct);
    bq_eq_band_calc(&bq[c][1][0], eq_base[c][1], 120.0f, 4.2f, oct);
    bq_eq_band_calc(&bq[c][1][1], eq_base[c][1], 120.0f, 4.2f, oct);
    bq_eq_band_calc(&bq[c][2][0], eq_base[c][2], 1200.0f, 2.8f, oct);
    bq_eq_band_calc(&bq[c][2][1], eq_base[c][2], 1200.0f, 2.8f, oct);
}

/* Drift is a control signal, not a voice.  Its depth scales both loop gain and
 * a tiny EQ detune, so a real desk's instability moves the whole resonator
 * rather than adding a 'synth LFO' on top of it. */
static void update_drift(void)
{
    uint32_t c;
    float depth = (float)cfg.drift_depth / 100.0f;
    uint32_t rate = cfg.drift_rate;

    if (rate == 0u || depth == 0.0f) {
        for (c = 0; c < NIMB_CH; c++) drift_v[c] = 0.0f;
        return;
    }
    if (cfg.drift_mode == NIMB_DRIFT_HUM) {
        float f = DRIFT_RATES[rate];
        drift_phase += f / (float)NIMB_RATE;
        if (drift_phase >= 1.0f) drift_phase -= 1.0f;
        for (c = 0; c < NIMB_CH; c++) {
            float ph = drift_phase + (float)c * 0.17f;
            float w;
            if (ph >= 1.0f) ph -= 1.0f;
            w = FM_TWO_PI * ph;
            /* Mains hum is not a sine: the 2nd and 3rd harmonics matter. */
            drift_v[c] = (5.0f * fm_sinf(w) + 3.0f * fm_sinf(2.0f * w)
                          + 2.0f * fm_sinf(3.0f * w)) / 10.0f;
        }
    } else {
        float f = DRIFT_RATES[rate];
        float a = fm_expf(-FM_TWO_PI * f / (float)NIMB_RATE);
        float innov = fm_sqrtf(1.0f - a * a)
                    * ((float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f);
        for (c = 0; c < NIMB_CH; c++) {
            drift_ou[c] = a * drift_ou[c] + innov;
            if (drift_ou[c] > 1.0f) drift_ou[c] = 1.0f;
            else if (drift_ou[c] < -1.0f) drift_ou[c] = -1.0f;
            drift_v[c] = drift_ou[c];
        }
    }
    if (++drift_div >= 8u) {
        drift_div = 0;
        for (c = 0; c < NIMB_CH; c++)
            eq_detune(c, drift_v[c] * depth * 0.08f);
    }
}

/* Every insert has its own hiss source.  It is added after the unit, so the
 * next insert amplifies and colours it exactly as it would on a real board.
 * A bypassed or empty slot contributes nothing. */
static float unit_noise(uint32_t c, uint32_t s, uint8_t type)
{
    nimb_dirt_state_t *d = &dst[c][s];
    const nimb_fx_info_t *f = info_of(type);
    float white, v, scale;
    if (!cfg.unit_noise) return 0.0f;
    white = (float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f;
    switch (f->topo) {
    case TOPO_FUZZ:
    case TOPO_SUB:
    case TOPO_PERC:
    case TOPO_FUZZOP:
    case TOPO_OCTFUZZ:
        d->nz_brown = 0.995f * d->nz_brown + 0.035f * white;
        v = 3.0f * d->nz_brown;
        scale = 1.2f;
        break;
    case TOPO_CLEAN:
    case TOPO_TREBLE:
        d->nz_pink += 0.05f * (white - d->nz_pink);
        v = 0.35f * white + 0.65f * d->nz_pink;
        scale = 0.35f;
        break;
    case TOPO_LP:
    case TOPO_DLY:
        v = white;
        scale = 0.15f;
        break;
    default:
        d->nz_pink += 0.12f * (white - d->nz_pink);
        v = 0.45f * white + 0.55f * d->nz_pink;
        scale = 1.0f;
        break;
    }
    return v * ((float)cfg.unit_noise / 100.0f) * scale * 2.5f;
}

/* One nonlinear stage at the oversampled rate.  Hard clipping uses a true
 * clamp; the other models keep their soft transfer curve. */
static float clip_stage(float s, const nimb_dirt_cfg_t *g)
{
    switch (g->topo) {
    case TOPO_HARD:
        {
            float lim = g->limit * (float)NIMB_Q11_MAX;
            if (s > lim) return lim;
            if (s < -lim) return -lim;
            return s;
        }
    case TOPO_SOFT:
        return softclip(s + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
    case TOPO_FUZZ:
        s = softclip(s + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
        return softclip(s * 2.0f);
    case TOPO_SUB:
        return softclip(s + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
    case TOPO_PERC:
        /* PNP Ge into NPN Si: two cascaded, deliberately lopsided stages.
         * The square term is the even-order "percolator" intermodulation. */
        s = softclip(s + g->bias * 1700.0f) - softclip(g->bias * 1700.0f);
        s = s * 1.7f + 0.22f * s * s / 2048.0f;
        return softclip(s);
    case TOPO_FUZZOP:
        /* Three op-amp gain stages instead of the PUFF's four transistor
         * blocks: smoother, flatter clipping and longer compressed sustain. */
        s = softclip(s + g->bias * 1200.0f) - softclip(g->bias * 1200.0f);
        s = softclip(s * 1.65f);
        return softclip(s * 1.45f);
    case TOPO_OCTFUZZ:
        s = softclip(s + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
        return softclip(s * 2.0f);
    case TOPO_GOLD:
        /* Two cascaded LM386-style power-amp stages, no clipping diodes:
         * stage one runs hot, stage two adds the final rail compression. */
        s = softclip(s * 2.2f);
        s = softclip(s * 1.7f + g->bias * 80.0f) - softclip(g->bias * 80.0f);
        return s * 0.90f;
    default:
        return softclip(s);
    }
}

/* 4x only inside the clipper.  Linear interpolation restores the four
 * sub-samples, and a 9-tap lowpass decimator keeps clipped harmonics from
 * folding back into a fixed 4.7 kHz whistle.  Loop memory stays 16 kHz. */
static float clip_run(float x, const nimb_dirt_cfg_t *g, nimb_dirt_state_t *d)
{
    static const float FIR[9] = {
        0.000000f, 0.013475f, 0.097598f, 0.235621f, 0.306612f,
        0.235621f, 0.097598f, 0.013475f, 0.000000f
    };
    float prev = d->os_prev, y = 0.0f;
    uint32_t k, i;
    if (!cfg.os_enable) return clip_stage(x, g);
    d->os_prev = x;
    if (!d->os_init) {
        for (i = 0; i < 9u; i++) d->os_hist[i] = clip_stage(prev, g);
        d->os_init = 1;
    }
    for (k = 0; k < 4u; k++) {
        float sub = prev + (x - prev) * (0.25f * (float)(k + 1u));
        float c = clip_stage(sub, g);
        for (i = 0; i < 8u; i++) d->os_hist[i] = d->os_hist[i + 1u];
        d->os_hist[8u] = c;
    }
    for (i = 0; i < 9u; i++) y += FIR[i] * d->os_hist[i];
    return y;
}

static float dirt_process(uint32_t c, uint32_t s, float x)
{
    nimb_dirt_cfg_t *g = &dcfg[c][s];
    nimb_dirt_state_t *d = &dst[c][s];
    float y;

    switch (g->topo) {
    case TOPO_CLEAN:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_TREBLE:
        y = x - op1(&d->hp, g->hp_a, x);
        y = clip_run(y * g->drive, g, d);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_SOFT:
        y = x - op1(&d->hp, g->hp_a, x);
        y = clip_run(y * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_HARD:
        y = x - op1(&d->hp, g->hp_a, x);
        y = clip_run(y * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_FUZZ:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            float lo = op1(&d->tone, g->tone_a, y);
            y = y * g->mix + lo * (1.0f - g->mix);
        }
        break;
    case TOPO_SUB:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            float track = op1(&d->sub_lp, 0.35f, y);
            float hyst = 80.0f;                     /* ~4% of full scale */
            if (d->sub_prev < 0.0f && track >= hyst)
                d->sub_flip = (int8_t)-d->sub_flip;
            else if (d->sub_prev > 0.0f && track <= -hyst)
                d->sub_flip = (int8_t)-d->sub_flip;
            d->sub_prev = track;
            {
                float a = track < 0.0f ? -track : track;
                float k = a > d->env ? 0.05f : 0.0005f;
                d->env += k * (a - d->env);
            }
            {
                float sub = (float)d->sub_flip * d->env;
                y = y * (1.0f - 0.6f * g->mix) + sub * g->mix;
            }
        }
        break;
    case TOPO_PERC:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            float lo = op1(&d->tone, g->tone_a, y);
            y = y * (0.45f + 0.55f * g->mix) + lo * (0.55f - 0.55f * g->mix);
        }
        break;
    case TOPO_FUZZOP:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            float hi = y - op1(&d->hp, g->hp_a, y);
            y = op1(&d->tone, g->tone_a, y);
            y = y * (1.0f - 0.35f * g->mix) + hi * (0.35f * g->mix);
        }
        break;
    case TOPO_OCTFUZZ:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            /* Full-wave rectification folds energy up an octave.  Remove the
             * rectifier's DC and band-limit the doubled component before
             * blending it with the fuzz core. */
            float a = y > 0.0f ? y : -y;
            float oct;
            d->oct_dc += 0.002f * (a - d->oct_dc);
            oct = a - d->oct_dc;
            oct = op1(&d->oct_hp, 0.35f, oct);
            oct = op1(&d->oct_bp, g->tone_a, oct);
            y = y * (1.0f - 0.80f * g->mix) + oct * (1.6f * 0.80f * g->mix);
        }
        break;
    case TOPO_GOLD:
        y = clip_run(x * g->drive, g, d);
        y = op1(&d->lp, g->lp_a, y);
        {
            float a = y > 0.0f ? y : -y;
            float k = a > d->env ? 0.02f : 0.0005f;
            d->env += k * (a - d->env);
            y *= 1.0f - 0.35f * g->mix * (d->env / (400.0f + d->env));
        }
        y = op1(&d->tone, g->tone_a, y);
        break;
    default:
        return x;
    }
    y = ap1_colour(&d->ph_z[0], g->ap_a[0], y);
    y = ap1_colour(&d->ph_z[1], g->ap_a[1], y);
    /* The two transistor fuzz families have opposite output coupling polarity:
     * the Ge/Ge percolator pushes a leading tooth, the op-amp Muff a lagging
     * one.  That extra all-pass is part of the pedal, not a separate LFO. */
    if (g->topo == TOPO_PERC)
        y = ap1_colour(&d->ph_z[2], 0.85f, y);
    else if (g->topo == TOPO_FUZZOP)
        y = ap1_colour(&d->ph_z[2], -0.85f, y);
    y = bq_run(&dirt_eq[c][s], y);
    return y * g->level;
}

/* --------------------------------------------------------------- settings --- */

void nimb_engine_defaults(nimb_settings_t *s)
{
    uint32_t c, i, sidx;
    memset(s, 0, sizeof *s);
    s->magic = NIMB_SETTINGS_MAGIC;
    s->bpm = 120u;
    for (c = 0; c < NIMB_CH; c++) {
        s->ch[c].gain = 64;                 /* +8 dB: just past the singing point */
        s->ch[c].low = 35;                  /* ~190 Hz resonance */
        s->ch[c].mid = 0;                   /* unity: turn up to select a higher mode */
        s->ch[c].high = 10;                 /* gentle top lift */
        s->ch[c].out = 0;                   /* unity; the limiter holds the loop */
        s->ch[c].pan = (int8_t)((int32_t)c * 84 - 126);
        s->ch[c].mute = 0;
        for (i = 0; i < NIMB_CH; i++)
            s->matrix[i][c] = (int8_t)(i == c ? 62 : 28);
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            s->ch[c].fxtype[sidx] = NIMB_FX_NONE;
            s->ch[c].bypass[sidx] = 0;
            for (i = 0; i < 4u; i++)
                s->ch[c].fxparam[sidx][i] = 0;
        }
    }
    /* Three audible inserts for the first boot: a hard-clipping dirt model, a
     * packed 12-bit delay, and the sub-octave fuzz in the third strip. */
    s->ch[0].fxtype[0] = NIMB_FX_RODENT;
    nimb_fx_defaults(NIMB_FX_RODENT, s->ch[0].fxparam[0]);
    s->ch[1].fxtype[0] = NIMB_FX_DLY;
    nimb_fx_defaults(NIMB_FX_DLY, s->ch[1].fxparam[0]);
    s->ch[2].fxtype[0] = NIMB_FX_SUBFUZZ;
    nimb_fx_defaults(NIMB_FX_SUBFUZZ, s->ch[2].fxparam[0]);

    /* Incommensurate loop lengths give the four strips different combs. */
    s->loop[0] = 251u;
    s->loop[1] = 277u;
    s->loop[2] = 307u;
    s->loop[3] = 337u;
    s->drift_depth = 8u;                        /* subtle, not a wobble */
    s->drift_rate = (uint8_t)NIMB_DRIFT_RATE_DEFAULT; /* 50 Hz mains */
    s->drift_mode = NIMB_DRIFT_HUM;
    s->unit_noise = 25u;                        /* audible below unity */
    s->os_enable = 1u;                          /* 4x clippers on */
}

int nimb_engine_valid(const nimb_settings_t *s)
{
    uint32_t c, i, j;
    if (s->magic != NIMB_SETTINGS_MAGIC || s->bpm < 40u || s->bpm > 240u)
        return 0;
    for (c = 0; c < NIMB_CH; c++) {
        if (s->ch[c].gain < -120 || s->ch[c].gain > 120 ||
            s->ch[c].out  < -120 || s->ch[c].out  > 120 ||
            s->ch[c].low  < -120 || s->ch[c].low  > 120 ||
            s->ch[c].mid  < -120 || s->ch[c].mid  > 120 ||
            s->ch[c].high < -120 || s->ch[c].high > 120 ||
            s->ch[c].pan  < -127 || s->ch[c].pan  > 127 ||
            s->ch[c].mute > 1u)
            return 0;
        for (i = 0; i < NIMB_CH; i++)
            if (s->matrix[i][c] < -127 || s->matrix[i][c] > 127) return 0;
        for (i = 0; i < NIMB_SLOTS; i++) {
            if (s->ch[c].fxtype[i] >= NIMB_FX_N || s->ch[c].bypass[i] > 1u) return 0;
            for (j = 0; j < 4u; j++)
                if (s->ch[c].fxparam[i][j] < -127 || s->ch[c].fxparam[i][j] > 127) return 0;
        }
        if (s->loop[c] < NIMB_LOOP_MIN || s->loop[c] > NIMB_LOOP_LIMIT) return 0;
    }
    if (s->drift_depth > 100u || s->drift_rate >= NIMB_DRIFT_RATES_N ||
        s->drift_mode > NIMB_DRIFT_OU || s->unit_noise > 100u || s->os_enable > 1u)
        return 0;
    return 1;
}

/* Small-signal gain of the insert chain.  The calibration below cancels the
 * unit's fixed drive so the DRIVE knob changes clipping, not loop radius, but
 * it deliberately leaves LEVEL out: a pedal's output knob is a real loop-gain
 * control, so turning it down must be able to take a strip subcritical. */
static float insert_small_gain(uint32_t c, const nimb_settings_t *s)
{
    float g = 1.0f;
    uint32_t sidx;
    for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
        uint8_t type = s->ch[c].fxtype[sidx];
        float v;
        if (s->ch[c].bypass[sidx] || type == NIMB_FX_NONE) continue;
        if (nimb_fx_is_drive(type)) {
            v = fm_fabsf(dcfg[c][sidx].drive);
            if (v < 0.01f) v = 0.01f;
            else if (v > 8.0f) v = 8.0f;
            g *= v;
        } else if (type == NIMB_FX_PHASE) {
            /* Dry/wet all-pass never exceeds unity and dips a little at the
             * moving notch; leave headroom so the loop still finds unity. */
            g *= 0.80f;
        }
    }
    if (g < 0.01f) g = 0.01f;
    else if (g > 8.0f) g = 8.0f;
    return g;
}

/* Gain compensation above must not change a model's character, so it cancels
 * out of loop_cal.  The real loop gain also depends on each unit's coupling
 * filters and clipping curve: soft/hard-clipping pedals lose far more at the
 * selected comb tooth than a clean boost does.  These measured trims put every
 * model past unity when it is the only active strip, without changing its
 * topology or its knob mapping. */
static const float MODEL_BOOST[NIMB_FX_N] = {
    [NIMB_FX_CLEAN]    =    0.0f,
    [NIMB_FX_TREBLE]   =  500.0f,
    [NIMB_FX_SCREAM]   = 1250.0f,
    [NIMB_FX_PONY]     =  800.0f,
    [NIMB_FX_RODENT]   = 1000.0f,
    [NIMB_FX_DS1]      = 1000.0f,
    [NIMB_FX_DISTP]    = 1000.0f,
    [NIMB_FX_OD250]    = 1000.0f,
    [NIMB_FX_OCD]      = 1000.0f,
    [NIMB_FX_HM1]      = 1000.0f,
    [NIMB_FX_SWEDE]    =    0.0f,
    [NIMB_FX_METAL]    = 1500.0f,
    [NIMB_FX_BROWN]    = 1000.0f,
    [NIMB_FX_VH4]      = 1000.0f,
    [NIMB_FX_GOLD]     = 1000.0f,
    [NIMB_FX_PUFF]     =    0.0f,
    [NIMB_FX_OPUFF]    =    0.0f,
    [NIMB_FX_FF]       =    0.0f,
    [NIMB_FX_BENDER]   =    0.0f,
    [NIMB_FX_PERC]     =    0.0f,
    [NIMB_FX_OCTFUZZ]  = 1000.0f,
    [NIMB_FX_SUBFUZZ]  = 1500.0f,
    [NIMB_FX_LP1]      =    0.0f,
    [NIMB_FX_DLY]      = 1000.0f,
    [NIMB_FX_PHASE]    =    0.0f,
};

static float insert_target_boost(uint32_t c, const nimb_settings_t *s)
{
    uint32_t sidx;
    float boost = 0.0f;
    for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
        uint8_t type = s->ch[c].fxtype[sidx];
        if (s->ch[c].bypass[sidx] || type == NIMB_FX_NONE) continue;
        boost += MODEL_BOOST[type];
    }
    return boost;
}

void nimb_engine_apply(const nimb_settings_t *s)
{
    uint32_t c, i, sidx;
    int os_changed = (cfg.os_enable != s->os_enable);

    for (c = 0; c < NIMB_CH; c++) {
        if (loop_len[c] != s->loop[c]) {
            loop_len[c] = s->loop[c];
            memset(loop_mem[c], 0, sizeof loop_mem[c]);
            loop_w[c] = 0;
            loop_env[c] = 0.0f;
            loop_gain[c] = 1.0f;
            loop_hold[c] = 0;
        }
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            uint8_t want = s->ch[c].fxtype[sidx];
            uint8_t changed = (want != cfg.ch[c].fxtype[sidx]) ||
                              (s->ch[c].bypass[sidx] && !cfg.ch[c].bypass[sidx]);
            if (want == NIMB_FX_DLY) {
                if (!fx[c][sidx].block) {
                    uint16_t blk;
                    if (nimb_pool_alloc(NIMB_DLY_BYTES, &blk)) {
                        fx[c][sidx].block = blk;
                        fx[c][sidx].len = NIMB_DLY_SAMPLES;
                        fx[c][sidx].w = 0;
                        fx[c][sidx].qerr = 0.0f;
                        memset(nimb_pool_ptr(blk), 0, NIMB_DLY_BYTES);
                    } else {
                        fx[c][sidx].block = 0xFFFFu;    /* out of memory: hard-wire it */
                    }
                }
                delay_config(&fx[c][sidx], s->ch[c].fxparam[sidx]);
            } else if (fx[c][sidx].block) {
                nimb_pool_free(fx[c][sidx].block);
                fx[c][sidx].block = 0;
                fx[c][sidx].len = 0;
                fx[c][sidx].w = 0;
            }
            if (nimb_fx_is_drive(want))
                dirt_config(c, sidx, want, s->ch[c].fxparam[sidx]);
            if (want == NIMB_FX_PHASE)
                phase_config(c, sidx, s->ch[c].fxparam[sidx]);
            if (changed || os_changed) {
                fx_z[c][sidx] = 0.0f;                  /* private state, reset on a change of insert */
                dst[c][sidx].hp = dst[c][sidx].lp = dst[c][sidx].tone = 0.0f;
                dst[c][sidx].sub_lp = dst[c][sidx].sub_prev = dst[c][sidx].env = 0.0f;
                dst[c][sidx].sub_flip = 1;
                dst[c][sidx].os_prev = 0.0f;
                dst[c][sidx].os_init = 0;
                memset(dst[c][sidx].os_hist, 0, sizeof dst[c][sidx].os_hist);
                memset(dst[c][sidx].ph_ap, 0, sizeof dst[c][sidx].ph_ap);
                memset(dst[c][sidx].ph_z, 0, sizeof dst[c][sidx].ph_z);
                dst[c][sidx].ph_phase = 0.0f;
                dst[c][sidx].ph_ctrl = 0;
                dst[c][sidx].oct_dc = dst[c][sidx].oct_hp = dst[c][sidx].oct_bp = 0.0f;
                dirt_eq[c][sidx].z1 = dirt_eq[c][sidx].z2 = 0.0f;
            }
        }

        ingain[c] = fm_db2lin((float)s->ch[c].gain * 0.125f);
        outgain[c] = fm_db2lin((float)s->ch[c].out * 0.125f);
        {
            float p = (float)s->ch[c].pan / 127.0f;
            float a = (p + 1.0f) * (float)(FM_PI * 0.5);
            spread_l[c] = fm_cosf(a);
            spread_r[c] = fm_sinf(a);
        }
        eq_base[c][0] = s->ch[c].low;
        eq_base[c][1] = s->ch[c].mid;
        eq_base[c][2] = s->ch[c].high;
        bq_eq_band(&bq[c][0][0], s->ch[c].low,  50.0f, 3.0f);
        bq_eq_band(&bq[c][0][1], s->ch[c].low,  50.0f, 3.0f);
        bq_eq_band(&bq[c][1][0], s->ch[c].mid, 120.0f, 4.2f);
        bq_eq_band(&bq[c][1][1], s->ch[c].mid, 120.0f, 4.2f);
        bq_eq_band(&bq[c][2][0], s->ch[c].high, 1200.0f, 2.8f);
        bq_eq_band(&bq[c][2][1], s->ch[c].high, 1200.0f, 2.8f);
        for (i = 0; i < NIMB_CH; i++)
            mx[i][c] = (float)s->matrix[i][c] / 127.0f;
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            float p = (float)s->ch[c].fxparam[sidx][0] / 127.0f;
            float fc = 120.0f * fm_exp2f(p * 6.0f);
            if (fc > 6800.0f) fc = 6800.0f;
            fx_a[c][sidx] = 1.0f - fm_expf(-FM_TWO_PI * fc / (float)NIMB_RATE);
        }
        {
            /* Calibrate well above unity at the default gain and output: the
             * envelope sets the final radius.  The knobs still decide which
             * side of the singing threshold the player is on. */
            float eqpk = (float)fm_db2lin((float)s->ch[c].low  * 0.14f);
            float m = (float)fm_db2lin((float)s->ch[c].mid  * 0.14f);
            float h = (float)fm_db2lin((float)s->ch[c].high * 0.14f);
            float refgain = fm_db2lin(64.0f * 0.125f);
            float static_g, target, db;
            if (m > eqpk) eqpk = m;
            if (h > eqpk) eqpk = h;
            cal_eq[c] = eqpk;
            cal_fx[c] = insert_small_gain(c, s);
            /* The inserts are mono: 0.5*(L+R), then the stereo pair is
             * panned back out.  That round trip is part of the loop gain. */
            static_g = refgain * eqpk * cal_fx[c]
                     * (fm_fabsf(mx[c][c]) > 0.01f ? fm_fabsf(mx[c][c]) : 0.01f)
                     * 0.5f * (spread_l[c] + spread_r[c]);
            if (static_g < 0.01f) static_g = 0.01f;
            db = (NIMB_GROWTH_DB_S + insert_target_boost(c, s))
               * (float)loop_len[c] / (float)NIMB_RATE;
            target = fm_db2lin(db);
            loop_cal[c] = target / static_g;
            if (loop_cal[c] < 0.05f) loop_cal[c] = 0.05f;
            else if (loop_cal[c] > 16.0f) loop_cal[c] = 16.0f;
            {
                /* The knobs are the player's loop-growth control.  Report the
                 * resulting dB/s so the UI and renders can say HISS/EDGE/SING. */
                float ratio = ingain[c] * outgain[c] / refgain;
                float ratio_db = 6.0205999f * fm_log2f(ratio > 0.000001f ? ratio : 0.000001f);
                growth_s[c] = NIMB_GROWTH_DB_S
                            + ratio_db * (float)NIMB_RATE / (float)loop_len[c];
                if (growth_s[c] > 200.0f) growth_s[c] = 200.0f;
                else if (growth_s[c] < -200.0f) growth_s[c] = -200.0f;
            }
        }
    }
    if (cfg.drift_mode != s->drift_mode || cfg.drift_rate == 0u || s->drift_rate == 0u) {
        memset(drift_ou, 0, sizeof drift_ou);
        drift_phase = 0.0f;
    }
    drift_div = 0;
    cfg = *s;
    bpm_now = cfg.bpm;
    for (c = 0; c < NIMB_CH; c++) eq_detune(c, 0.0f);
}

void nimb_engine_reset(void)
{
    uint32_t c, i, j;
    for (c = 0; c < NIMB_CH; c++)
        for (i = 0; i < NIMB_SLOTS; i++)
            if (fx[c][i].block && fx[c][i].block != 0xFFFFu)
                memset(nimb_pool_ptr(fx[c][i].block), 0, NIMB_DLY_BYTES);
    memset(loop_mem, 0, sizeof loop_mem);
    memset(loop_w, 0, sizeof loop_w);
    memset(seed_lp, 0, sizeof seed_lp);
    memset(dc_x, 0, sizeof dc_x);
    memset(dc_y, 0, sizeof dc_y);
    memset(fx_z, 0, sizeof fx_z);
    memset(dst, 0, sizeof dst);
    for (c = 0; c < NIMB_CH; c++)
        for (i = 0; i < NIMB_SLOTS; i++) {
            dst[c][i].sub_flip = 1;
            dirt_eq[c][i].z1 = dirt_eq[c][i].z2 = 0.0f;
        }
    memset(inj_env, 0, sizeof inj_env);
    memset(inj_pending, 0, sizeof inj_pending);
    memset(hist_l, 0, sizeof hist_l);
    memset(hist_r, 0, sizeof hist_r);
    for (c = 0; c < NIMB_CH; c++)
        for (i = 0; i < 3u; i++)
            for (j = 0; j < 2u; j++) {
                bq[c][i][j].z1 = 0.0f;
                bq[c][i][j].z2 = 0.0f;
            }
    for (c = 0; c < NIMB_CH; c++) {
        loop_env[c] = 0.0f;
        loop_gain[c] = 1.0f;
        loop_hold[c] = 0;
        qerr_l[c] = 0.0f;
        qerr_r[c] = 0.0f;
        for (i = 0; i < NIMB_SLOTS; i++) {
            fx[c][i].w = 0;
            fx[c][i].qerr = 0.0f;
        }
    }
    memset(drift_v, 0, sizeof drift_v);
    memset(drift_ou, 0, sizeof drift_ou);
    drift_phase = 0.0f;
    drift_div = 0;
    rng = engine_seed;                    /* deterministic noise seed for renders */
    phase = 0;
    bq_lowpass(&out_lp[0], 9000.0f, 0.707f);
    bq_lowpass(&out_lp[1], 9000.0f, 0.707f);
    master_now = 0.0f;
    hist_ready = 0;
}

/* ------------------------------------------------------------------- taps --- */

void nimb_engine_tap(uint32_t ms)
{
    uint32_t i, sum = 0, avg, bpm;
    if (tap_n && ms > taps[(tap_i + 3u) & 3u] && ms - taps[(tap_i + 3u) & 3u] > 2000u)
        tap_n = 0;
    taps[tap_i & 3u] = ms;
    tap_i = (tap_i + 1u) & 3u;
    if (tap_n < 4u) tap_n++;
    if (tap_n < 2u) return;
    for (i = 1u; i < tap_n; i++)
        sum += taps[i & 3u] > taps[(i - 1u) & 3u] ? taps[i & 3u] - taps[(i - 1u) & 3u] : 0u;
    if (!sum) return;
    avg = sum / (tap_n - 1u);
    bpm = 60000u / (avg ? avg : 1u);
    if (bpm < 40u) bpm = 40u;
    if (bpm > 240u) bpm = 240u;
    bpm_now = bpm;
    cfg.bpm = (uint16_t)bpm;
}

uint32_t nimb_engine_bpm(void) { return bpm_now; }
uint32_t nimb_engine_watchdog(void) { return watchdog_events; }

void nimb_engine_set_seed(uint32_t seed)
{
    engine_seed = seed ? seed : 0x4E494D31u;
    rng = engine_seed;
}

uint32_t nimb_engine_growth(uint32_t ch)
{
    float env;
    if (ch >= NIMB_CH || cfg.ch[ch].mute) return 0u;
    /* Use the regulated loop envelope, not the static gain estimate: a pedal's
     * LEVEL or a deep EQ cut can take an otherwise "unity" strip subcritical.
     * The envelope is the peak seen by the limiter, refreshed while the loop
     * actually regenerates and decaying to the noise floor when it does not. */
    env = loop_env[ch];
    if (env > 64.0f) return 2u;                 /* sustained regeneration */
    if (env > 8.0f) return 1u;                  /* edge / decaying strike */
    return 0u;                                  /* hiss */
}

void nimb_engine_debug(float *out)
{
    uint32_t c, i;
    if (!out) return;
    for (i = 0; i < 12u; i++) out[i] = 0.0f;
    for (c = 0; c < NIMB_CH && c < 3u; c++) {
        out[c * 4u]      = loop_cal[c];
        out[c * 4u + 1u] = cal_eq[c];
        out[c * 4u + 2u] = cal_fx[c];
        out[c * 4u + 3u] = growth_s[c];
    }
    out[12u - 4u] = ingain[0];
    out[12u - 3u] = outgain[0];
    out[12u - 2u] = mx[0][0];
    out[12u - 1u] = loop_env[0];
}

void nimb_engine_toggle_mute(uint32_t ch)
{
    if (ch < NIMB_CH) {
        cfg.ch[ch].mute = (uint8_t)!cfg.ch[ch].mute;
        if (cfg.ch[ch].mute) {
            memset(loop_mem[ch], 0, sizeof loop_mem[ch]);
            loop_w[ch] = 0;
            inj_env[ch] = 0.0f;
        }
    }
}

void nimb_engine_inject(uint32_t ch, uint32_t vel)
{
    if (ch < NIMB_CH) inj_pending[ch] = (uint8_t)(vel ? vel : 1u);
}

/* ----------------------------------------------------------------- engine --- */

static void internal_tick(void)
{
    uint32_t c, j, sidx;
    float sum_l = 0.0f, sum_r = 0.0f;
    float depth = (float)cfg.drift_depth / 100.0f;

    update_drift();

    for (c = 0; c < NIMB_CH; c++) {
        float il = 0.0f, ir = 0.0f, ol, orr, inj, white, frac, dgain, peak;
        uint8_t pend;

        /* Every channel sees the same previous tick: the loop delay is read
         * here, and all writes are committed together at the end.  Drift adds
         * at most half a sample of continuously interpolated line length. */
        frac = 0.5f + 0.5f * drift_v[c] * depth;
        for (j = 0; j < NIMB_CH; j++) {
            il += mx[j][c] * loop_read_frac(j, 0, frac);
            ir += mx[j][c] * loop_read_frac(j, 1, frac);
        }

        /* The board's own input-stage noise is now only one source among
         * many: every insert adds its own colour later in the chain. */
        white = (float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f;
        seed_lp[c][0] += 0.12f * (white - seed_lp[c][0]);
        il += 2.0f * (0.35f * white + 0.65f * seed_lp[c][0]);
        white = (float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f;
        seed_lp[c][1] += 0.12f * (white - seed_lp[c][1]);
        ir += 2.0f * (0.35f * white + 0.65f * seed_lp[c][1]);

        pend = inj_pending[c];
        if (pend) {
            inj_pending[c] = 0;
            inj_env[c] = (float)pend / 127.0f;
        }
        inj = (float)((int32_t)(rnd() & 0x0FFFu) - 2048) / 2048.0f * inj_env[c] * 320.0f;
        inj_env[c] *= 0.975f;                    /* a tap, not a noise bed */
        il += inj;
        ir += inj;

        dgain = fm_db2lin(drift_v[c] * depth * 8.0f);
        il *= ingain[c] * dgain;
        ir *= ingain[c] * dgain;
        il = bq_run(&bq[c][0][0], il);
        ir = bq_run(&bq[c][0][1], ir);
        il = bq_run(&bq[c][1][0], il);
        ir = bq_run(&bq[c][1][1], ir);
        il = bq_run(&bq[c][2][0], il);
        ir = bq_run(&bq[c][2][1], ir);

        {
            float x = 0.5f * (il + ir);          /* mono through the inserts */
            for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
                uint8_t type = cfg.ch[c].fxtype[sidx];
                if (cfg.ch[c].bypass[sidx] || type == NIMB_FX_NONE)
                    continue;                   /* true bypass: straight wire */
                if (type == NIMB_FX_LP1) {
                    fx_z[c][sidx] += fx_a[c][sidx] * (x - fx_z[c][sidx]);
                    x = fx_z[c][sidx];
                } else if (type == NIMB_FX_DLY) {
                    x = delay_process(&fx[c][sidx], x);
                } else if (type == NIMB_FX_PHASE) {
                    x = phase_process(c, sidx, x);
                } else if (nimb_fx_is_drive(type)) {
                    x = dirt_process(c, sidx, x);
                }
                x += unit_noise(c, sidx, type); /* accumulated, unit by unit */
            }
            ol = x * outgain[c] * spread_l[c] * loop_cal[c];
            orr = x * outgain[c] * spread_r[c] * loop_cal[c];
        }

        if (cfg.ch[c].mute) ol = orr = 0.0f;
        ol = dc_block(c, 0, ol);
        orr = dc_block(c, 1, orr);

        /* Peak-hold envelope regulation.  This is a gain change, not a
         * waveshaper: the resonator's angle and therefore its pitch survive
         * while its radius is pulled back inside the Q11 storage range. */
        peak = ol > 0.0f ? ol : -ol;
        {
            float pa = orr > 0.0f ? orr : -orr;
            if (pa > peak) peak = pa;
        }
        if (peak > loop_env[c]) {
            loop_env[c] = peak;
            loop_hold[c] = loop_len[c];
        } else if (loop_hold[c]) {
            loop_hold[c]--;
        } else {
            loop_env[c] *= 1.0f - 1.0f / (16.0f * (float)loop_len[c]);
            if (loop_env[c] < 1.0f) loop_env[c] = 1.0f;
        }
        {
            float want = loop_env[c] > NIMB_LIM_CEIL ? NIMB_LIM_CEIL / loop_env[c] : 1.0f;
            if (want < 0.05f) want = 0.05f;
            if (want < loop_gain[c]) loop_gain[c] = want;      /* instant attenuation */
            else loop_gain[c] += 0.05f * (want - loop_gain[c]); /* gentle release */
            if (loop_gain[c] > 1.0f) loop_gain[c] = 1.0f;
            ol *= loop_gain[c];
            orr *= loop_gain[c];
        }

        /* Last-resort clamp only; the envelope above does the regulation. */
        if (ol > (float)NIMB_Q11_MAX) ol = (float)NIMB_Q11_MAX;
        else if (ol < (float)NIMB_Q11_MIN) ol = (float)NIMB_Q11_MIN;
        if (orr > (float)NIMB_Q11_MAX) orr = (float)NIMB_Q11_MAX;
        else if (orr < (float)NIMB_Q11_MIN) orr = (float)NIMB_Q11_MIN;

        next_l[c] = q11_quant(ol, &qerr_l[c]);
        next_r[c] = q11_quant(orr, &qerr_r[c]);
        sum_l += (float)next_l[c];
        sum_r += (float)next_r[c];
    }

    /* Commit the stereo loop delays only after all four strips are computed. */
    for (c = 0; c < NIMB_CH; c++) {
        loop_write(c, 0, next_l[c]);
        loop_write(c, 1, next_r[c]);
        if (++loop_w[c] >= loop_len[c]) loop_w[c] = 0;
    }

    internal_l = softclip(sum_l);               /* master bus stays floating */
    internal_r = softclip(sum_r);
    hist_l[0] = hist_l[1]; hist_l[1] = hist_l[2]; hist_l[2] = hist_l[3]; hist_l[3] = hist_l[4]; hist_l[4] = internal_l;
    hist_r[0] = hist_r[1]; hist_r[1] = hist_r[2]; hist_r[2] = hist_r[3]; hist_r[3] = hist_r[4]; hist_r[4] = internal_r;
}

static float catmull(const float *h, float f)
{
    float p0 = h[0], p1 = h[1], p2 = h[2], p3 = h[3];
    float a = -0.5f * p0 + 1.5f * p1 - 1.5f * p2 + 0.5f * p3;
    float b = p0 - 2.5f * p1 + 2.0f * p2 - 0.5f * p3;
    float c = -0.5f * p0 + 0.5f * p2;
    return ((a * f + b) * f + c) * f + p1;
}

static int32_t to_q23(float x)
{
    if (bad_float(x)) return 0;
    if (x > 8388607.0f) return 8388607;
    if (x < -8388608.0f) return -8388608;
    return (int32_t)x;
}

void nimb_engine_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float target = (float)master_q12 / 4096.0f;
    if (!hist_ready) {
        master_now = target;                       /* no boot-up fade-in */
        for (i = 0; i < 5u; i++) internal_tick();
        hist_ready = 1;
    }
    for (i = 0; i < n; i++) {
        float f, yl, yr, out;
        phase += 375u;                       /* 16000 * 375 / 136 = 44117.647 Hz */
        while (phase >= 136u) {
            phase -= 136u;
            internal_tick();
        }
        f = (float)phase / 136.0f;
        yl = catmull(&hist_l[1], f);               /* between the last two internal samples */
        yr = catmull(&hist_r[1], f);
        yl = bq_run(&out_lp[0], yl);               /* 2-pole 9 kHz reconstruction */
        yr = bq_run(&out_lp[1], yr);
        master_now += 0.01f * (target - master_now);
        if (bad_float(yl) || bad_float(yr) || bad_float(master_now)) {
            watchdog_events++;
            nimb_engine_reset();
            memset(lr + 2u * i, 0, (size_t)(n - i) * 2u * sizeof(int32_t));
            return;
        }
        out = yl * master_now * 4096.0f;
        lr[2u * i] = to_q23(out);
        out = yr * master_now * 4096.0f;
        lr[2u * i + 1u] = to_q23(out);
    }
}

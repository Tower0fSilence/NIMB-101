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

/* The linker's POOL is 0x54000 = 344,064 bytes.  A 240 x 48 canvas costs
 * 23,040 bytes and build.py keeps 8,192 bytes spare, so the largest round
 * delay pool we can take is 304 KiB (311,296 B).  Sixteen E1 delay slots use
 * 16 * 12,288 = 196,608 B of it, leaving room for the E2 reverbs. */
#define NIMB_POOL_BYTES   (304u * 1024u)
#define NIMB_POOL_BLKS    (NIMB_POOL_BYTES / 256u)
#define NIMB_DLY_SAMPLES  8192u                    /* 0.512 s at 16 kHz */
#define NIMB_DLY_BYTES    ((NIMB_DLY_SAMPLES * 3u) / 2u)

/* The transport delay is part of the loop, not an effect slot.  These are the
 * digital equivalent of the analogue desk's limiter look-ahead: 15-21 ms at
 * 16 kHz puts the comb fundamentals around 47-64 Hz, so the resonant EQ selects
 * a low harmonic instead of a high whistle.  Prime lengths keep the strips
 * from locking to one pitch.  Four stereo packed 12-bit lines cost ~4 KiB. */
#define NIMB_LOOP_MAX     337u
#define NIMB_LOOP_BYTES   (((NIMB_LOOP_MAX + 1u) / 2u) * 3u)
static const uint16_t loop_len[NIMB_CH] = { 251u, 277u, 307u, 337u };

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
} nimb_fx_state_t;

static nimb_bq        bq[NIMB_CH][3][2];
static nimb_bq        loop_lp[NIMB_CH];       /* channel bandwidth inside the loop */
static uint8_t        loop_mem[NIMB_CH][2][NIMB_LOOP_BYTES];
static uint16_t       loop_w[NIMB_CH];
static int16_t        next_l[NIMB_CH], next_r[NIMB_CH]; /* one synchronous tick */
static float          seed_lp[NIMB_CH][2];
static float          dc_x[NIMB_CH][2], dc_y[NIMB_CH][2];
static float          fx_z[NIMB_CH][NIMB_SLOTS];
static float          fx_a[NIMB_CH][NIMB_SLOTS];
static nimb_fx_state_t fx[NIMB_CH][NIMB_SLOTS];

/* The dirt models share five topologies; every channel and slot keeps its own
 * filters and sub-octave divider, so the same model can appear four times per
 * strip without sharing a state byte. */
typedef struct {
    float drive, level, bias, limit;
    float hp_a, lp_a, tone_a;
    float mix;                      /* fuzz tone tilt, or the sub-octave amount */
    uint8_t topo;
} nimb_dirt_cfg_t;

typedef struct {
    float hp, lp, tone;             /* one-pole states */
    float sub_lp, sub_prev, env;    /* the sub-octave tracker */
    int8_t sub_flip;
} nimb_dirt_state_t;

static nimb_dirt_cfg_t   dcfg[NIMB_CH][NIMB_SLOTS];
static nimb_dirt_state_t dst[NIMB_CH][NIMB_SLOTS];
static nimb_bq           dirt_eq[NIMB_CH][NIMB_SLOTS];

static float          inj_env[NIMB_CH];
static volatile uint8_t inj_pending[NIMB_CH];
static float          ingain[NIMB_CH], outgain[NIMB_CH];
static float          spread_l[NIMB_CH], spread_r[NIMB_CH];
static float          mx[NIMB_CH][NIMB_CH];

static uint32_t  rng = 0x4E494D31u;
static float     qerr;                      /* previous 12-bit quantisation error */
static uint32_t  phase;                     /* 0..135: output-rate fractional index */
static float     hist_l[5], hist_r[5];      /* oldest .. newest, catmull uses [1..4] */
static nimb_bq    out_lp[2];                /* two-pole output reconstruction */
static float     master_now;
static float     internal_l, internal_r;
static uint32_t  watchdog_events;
static uint8_t   hist_ready;

static int16_t q11_quant(float x);          /* delay storage uses it before its definition */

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
 * position, i.e. the oldest sample in the ring. */
static int16_t loop_read(uint32_t c, uint32_t side)
{
    const uint8_t *p = loop_mem[c][side];
    uint16_t idx = loop_w[c], v;
    uint32_t off = ((uint32_t)idx >> 1u) * 3u;
    if (idx & 1u)
        v = (uint16_t)(((uint16_t)(p[off + 1u] & 0x0Fu) << 8u) | p[off + 2u]);
    else
        v = (uint16_t)(((uint16_t)p[off] << 4u) | (p[off + 1u] >> 4u));
    return unpack12(v);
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
    uint32_t n = 256u + (uint32_t)(p + 127) * 31u;
    if (n > NIMB_DLY_SAMPLES) n = NIMB_DLY_SAMPLES;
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
    delay_write(d, d->w, q11_quant(x + d->fb * (float)y));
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

static int16_t q11_quant(float x)
{
    int32_t v;
    float shaped, d;
    uint32_t a, c;
    if (bad_float(x)) { watchdog_events++; return 0; }
    a = rnd(); c = rnd();
    d = 0.5f * (float)((int32_t)(a >> 31) - (int32_t)(c >> 31)); /* +/-0.5 LSB TPDF */
    shaped = x + 0.5f * qerr + d;                  /* gentle first-order shaping */
    v = (int32_t)(shaped + (shaped >= 0.0f ? 0.5f : -0.5f));
    if (v > NIMB_Q11_MAX) v = NIMB_Q11_MAX;
    else if (v < NIMB_Q11_MIN) v = NIMB_Q11_MIN;
    qerr = x - (float)v;                           /* error fed to the next sample */
    if (qerr > 1.0f) qerr = 1.0f;
    else if (qerr < -1.0f) qerr = -1.0f;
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

static void bq_eq_band(nimb_bq *b, int8_t knob, float fmin, float octaves)
{
    float u = ((float)knob + 127.0f) / 254.0f;
    float fc = fmin * fm_exp2f(u * octaves);
    float db = (float)knob * 0.14f;               /* -17.8 .. +17.8 dB */
    float q = 1.5f + 14.0f * (db > 0.0f ? db / 18.0f : 0.0f);
    if (fc > 6500.0f) fc = 6500.0f;
    bq_peak_q_calc(b, fc, db, q);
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
       TOPO_LP, TOPO_DLY };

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

    [NIMB_FX_SCREAMER] = { .name = "SCREAMER", .pn = {"DRIVE", "TONE", "LEVEL", "BITE"},
        .pd = {72, 0, -6, 0}, .topo = TOPO_SOFT, .gain = 2.2f, .hp = 720.0f,
        .lp = 4500.0f, .limit = 1.0f, .mid = 6.0f, .bias = 0.10f },
    [NIMB_FX_KLON] = { .name = "KLON", .pn = {"GAIN", "TONE", "LEVEL", "BITE"},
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
    [NIMB_FX_CHAINSAW] = { .name = "CHAINSAW", .pn = {"DIST", "TONE", "LEVEL", "MID"},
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

    [NIMB_FX_MUFF] = { .name = "MUFF", .pn = {"SUSTAIN", "TONE", "LEVEL", "BIAS"},
        .pd = {76, 0, -8, 30}, .topo = TOPO_FUZZ, .gain = 3.0f, .hp = 60.0f,
        .lp = 3000.0f, .limit = 1.0f, .bias = 0.05f },
    [NIMB_FX_FACE] = { .name = "FACE", .pn = {"FUZZ", "TONE", "LEVEL", "BIAS"},
        .pd = {70, 0, -10, 40}, .topo = TOPO_FUZZ, .gain = 3.6f, .hp = 40.0f,
        .lp = 2500.0f, .limit = 1.0f, .mid = 2.0f, .bias = 0.15f },
    [NIMB_FX_BENDER] = { .name = "BENDER", .pn = {"FUZZ", "TONE", "LEVEL", "BIAS"},
        .pd = {74, 0, -10, 30}, .topo = TOPO_FUZZ, .gain = 4.0f, .hp = 100.0f,
        .lp = 2800.0f, .limit = 1.0f, .mid = 4.0f, .bias = 0.10f },
    [NIMB_FX_SUBFUZZ] = { .name = "SUBFUZZ", .pn = {"FUZZ", "TONE", "LEVEL", "SUB"},
        .pd = {80, 0, -8, 60}, .topo = TOPO_SUB, .gain = 3.2f, .hp = 70.0f,
        .lp = 2600.0f, .limit = 1.0f, .bias = 0.02f },

    [NIMB_FX_LP1] = { .name = "LP1", .pn = {"CUT", "", "", ""},
        .pd = {80, 0, 0, 0}, .topo = TOPO_LP },
    [NIMB_FX_DLY] = { .name = "DLY1", .pn = {"TIME", "FB", "MIX", ""},
        .pd = {40, 90, 96, 0}, .topo = TOPO_DLY },
};

static const nimb_fx_info_t *info_of(uint8_t type)
{
    return type < NIMB_FX_N ? &FX_INFO[type] : &FX_INFO[NIMB_FX_NONE];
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
    g->mix = u1;
    if (f->topo == TOPO_FUZZ) g->bias += (u3 - 0.5f) * 0.40f;
    if (f->topo == TOPO_SUB)  g->mix = u3;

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
    default:
        bq_flat(&dirt_eq[c][s]);
        break;
    }
}

static float dirt_process(uint32_t c, uint32_t s, float x)
{
    nimb_dirt_cfg_t *g = &dcfg[c][s];
    nimb_dirt_state_t *d = &dst[c][s];
    float y;

    switch (g->topo) {
    case TOPO_CLEAN:
        y = softclip(x * g->drive);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_TREBLE:
        y = x - op1(&d->hp, g->hp_a, x);
        y = softclip(y * g->drive);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_SOFT:
        y = x - op1(&d->hp, g->hp_a, x);
        y *= g->drive;
        y = softclip(y + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
        y = op1(&d->lp, g->lp_a, y);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_HARD:
        y = x - op1(&d->hp, g->hp_a, x);
        y *= g->drive;
        {
            float lim = g->limit * (float)NIMB_Q11_MAX;
            if (y > lim) y = lim;
            else if (y < -lim) y = -lim;
        }
        y = op1(&d->lp, g->lp_a, y);
        y = op1(&d->tone, g->tone_a, y);
        break;
    case TOPO_FUZZ:
        y = x * g->drive;
        y = softclip(y + g->bias * 1500.0f) - softclip(g->bias * 1500.0f);
        y = softclip(y * 2.0f);
        y = op1(&d->lp, g->lp_a, y);
        {
            float lo = op1(&d->tone, g->tone_a, y);
            y = y * g->mix + lo * (1.0f - g->mix);
        }
        break;
    case TOPO_SUB:
        y = softclip(x * g->drive);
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
    default:
        return x;
    }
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
    }
    return 1;
}

void nimb_engine_apply(const nimb_settings_t *s)
{
    uint32_t c, i, sidx;
    for (c = 0; c < NIMB_CH; c++) {
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            uint8_t want = s->ch[c].fxtype[sidx];
            if (want == NIMB_FX_DLY) {
                if (!fx[c][sidx].block) {
                    uint16_t blk;
                    if (nimb_pool_alloc(NIMB_DLY_BYTES, &blk)) {
                        fx[c][sidx].block = blk;
                        fx[c][sidx].len = NIMB_DLY_SAMPLES;
                        fx[c][sidx].w = 0;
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
            if (want >= NIMB_FX_CLEAN && want < NIMB_FX_LP1)
                dirt_config(c, sidx, want, s->ch[c].fxparam[sidx]);
            if (want != cfg.ch[c].fxtype[sidx] ||
                (s->ch[c].bypass[sidx] && !cfg.ch[c].bypass[sidx])) {
                fx_z[c][sidx] = 0.0f;                  /* private state, reset on a change of insert */
                dst[c][sidx].hp = dst[c][sidx].lp = dst[c][sidx].tone = 0.0f;
                dst[c][sidx].sub_lp = dst[c][sidx].sub_prev = dst[c][sidx].env = 0.0f;
                dst[c][sidx].sub_flip = 1;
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
        bq_eq_band(&bq[c][0][0], s->ch[c].low,  50.0f, 3.0f);
        bq_eq_band(&bq[c][0][1], s->ch[c].low,  50.0f, 3.0f);
        bq_eq_band(&bq[c][1][0], s->ch[c].mid, 120.0f, 4.2f);
        bq_eq_band(&bq[c][1][1], s->ch[c].mid, 120.0f, 4.2f);
        bq_eq_band(&bq[c][2][0], s->ch[c].high, 1200.0f, 2.8f);
        bq_eq_band(&bq[c][2][1], s->ch[c].high, 1200.0f, 2.8f);
        /* Fixed channel bandwidth, like an op-amp rolling off before the
         * output stage.  It stops dirt harmonics turning the loop into an
         * ultrasonic whistle and is outside the user's EQ by design. */
        bq_lowpass_at(&loop_lp[c], 600.0f, 0.707f, (float)NIMB_RATE);
        for (i = 0; i < NIMB_CH; i++)
            mx[i][c] = (float)s->matrix[i][c] / 127.0f;
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            float p = (float)s->ch[c].fxparam[sidx][0] / 127.0f;
            float fc = 120.0f * fm_exp2f(p * 6.0f);
            if (fc > 6800.0f) fc = 6800.0f;
            fx_a[c][sidx] = 1.0f - fm_expf(-FM_TWO_PI * fc / (float)NIMB_RATE);
        }
    }
    cfg = *s;
    bpm_now = cfg.bpm;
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
        loop_lp[c].z1 = 0.0f;
        loop_lp[c].z2 = 0.0f;
    }
    for (c = 0; c < NIMB_CH; c++)
        for (i = 0; i < NIMB_SLOTS; i++)
            fx[c][i].w = 0;
    qerr = 0.0f;
    rng = 0x4E494D31u;                    /* deterministic noise seed for renders */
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

    for (c = 0; c < NIMB_CH; c++) {
        float il = 0.0f, ir = 0.0f, ol, orr, inj, white;
        uint8_t pend;

        /* Every channel sees the same previous tick: the loop delay is read
         * here, and all writes are committed together at the end. */
        for (j = 0; j < NIMB_CH; j++) {
            il += mx[j][c] * (float)loop_read(j, 0);
            ir += mx[j][c] * (float)loop_read(j, 1);
        }

        /* The board's noise floor is the seed.  A little one-pole colouring
         * keeps it pink-ish instead of a pure white hiss. */
        white = (float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f;
        seed_lp[c][0] += 0.12f * (white - seed_lp[c][0]);
        il += 0.8f * (0.35f * white + 0.65f * seed_lp[c][0]);
        white = (float)((int32_t)(rnd() & 0xFFFFu) - 32768) / 32768.0f;
        seed_lp[c][1] += 0.12f * (white - seed_lp[c][1]);
        ir += 0.8f * (0.35f * white + 0.65f * seed_lp[c][1]);

        pend = inj_pending[c];
        if (pend) {
            inj_pending[c] = 0;
            inj_env[c] = (float)pend / 127.0f;
        }
        inj = (float)((int32_t)(rnd() & 0x0FFFu) - 2048) / 2048.0f * inj_env[c] * 320.0f;
        inj_env[c] *= 0.975f;                    /* a tap, not a noise bed */
        il += inj;
        ir += inj;

        il *= ingain[c];
        ir *= ingain[c];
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
                } else if (type < NIMB_FX_LP1) {
                    x = dirt_process(c, sidx, x);
                }
            }
            x = bq_run(&loop_lp[c], x);          /* channel bandwidth in the loop */
            x = q11_quant(x);                    /* one dithered loop write */
            ol = x * outgain[c] * spread_l[c];
            orr = x * outgain[c] * spread_r[c];
        }

        if (cfg.ch[c].mute) ol = orr = 0.0f;
        ol = dc_block(c, 0, ol);
        orr = dc_block(c, 1, orr);
        next_l[c] = q11_quant(softclip(ol));
        next_r[c] = q11_quant(softclip(orr));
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

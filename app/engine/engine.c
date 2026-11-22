/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101 feedback engine, phase E1.
 *
 * Format contract
 * ---------------
 * The graph is a 16 kHz stereo feedback network.  Channel outputs are written
 * into a four-by-four matrix and read back one internal sample later, so every
 * loop has at least one sample of delay.  All stored loop values are signed
 * 12-bit Q11.  Dither is triangular (two independent bits) and the previous
 * quantisation error is fed forward, giving a first-order noise shaper.  Delay
 * lines pack two 12-bit samples into three bytes, mono, before the matrix sum.
 * The result is reconstructed at the FM-1's physical rate, 750000/17 Hz, by
 * cubic interpolation and a gentle reconstruction filter, then scaled into
 * signed Q23.
 *
 * Nothing here is a synth engine.  The only source is the key injection noise
 * burst in nimb_engine_inject(); after that, the sound is the effects feeding
 * back into themselves.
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
static float          ch_prev[NIMB_CH][2];
static float          dc_x[NIMB_CH][2], dc_y[NIMB_CH][2];
static float          fx_z[NIMB_CH][NIMB_SLOTS];
static float          fx_a[NIMB_CH][NIMB_SLOTS];
static nimb_fx_state_t fx[NIMB_CH][NIMB_SLOTS];
static float          inj_env[NIMB_CH];
static volatile uint8_t inj_pending[NIMB_CH];
static float          ingain[NIMB_CH], outgain[NIMB_CH];
static float          spread_l[NIMB_CH], spread_r[NIMB_CH];
static float          mx[NIMB_CH][NIMB_CH];

static uint32_t  rng = 0x4E494D31u;
static int32_t   qerr;
static uint32_t  phase;                     /* 0..135: output-rate fractional index */
static int32_t   hist_l[5], hist_r[5];       /* oldest .. newest, catmull uses [1..4] */
static float     recon_l, recon_r;
static float     master_now;
static int32_t   internal_l, internal_r;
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

static int16_t delay_process(nimb_fx_state_t *d, int16_t x)
{
    int16_t y;
    float out;
    if (!d->block || d->block == 0xFFFFu || !d->len)
        return x;                            /* allocation failed: straight wire */
    y = delay_read(d, d->w);
    delay_write(d, d->w, q11_quant((float)x + d->fb * (float)y));
    if (++d->w >= d->len) d->w = 0;
    out = (float)x + d->wet * ((float)y - (float)x);
    return q11_quant(out);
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
    int32_t base, v, d;
    uint32_t a, c;
    if (bad_float(x)) { watchdog_events++; return 0; }
    a = rnd(); c = rnd();
    d = (int32_t)(a >> 31) - (int32_t)(c >> 31);   /* -1, 0 or 1 LSB, triangular */
    base = (int32_t)(x + (x >= 0.0f ? 0.5f : -0.5f));
    v = base + qerr + d;
    if (v > NIMB_Q11_MAX) v = NIMB_Q11_MAX;
    else if (v < NIMB_Q11_MIN) v = NIMB_Q11_MIN;
    qerr = base + qerr - v;                        /* first-order upward shaping */
    if (qerr > 2) qerr = 2;
    else if (qerr < -2) qerr = -2;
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

static void bq_lowshelf(nimb_bq *b, float fc, float db)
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
    b->z1 = b->z2 = 0.0f;
}

static void bq_peak(nimb_bq *b, float fc, float db)
{
    float A = fm_db2lin(db * 0.5f), w = FM_TWO_PI * fc / (float)NIMB_RATE;
    float al = fm_sinf(w) / (2.0f * 0.8f), cw = fm_cosf(w);
    float b0 = 1.0f + al * A, b1 = -2.0f * cw, b2 = 1.0f - al * A;
    float a0 = 1.0f + al / A, a1 = -2.0f * cw, a2 = 1.0f - al / A;
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0;
    b->a1 = a1 / a0; b->a2 = a2 / a0;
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

/* --------------------------------------------------------------- settings --- */

void nimb_engine_defaults(nimb_settings_t *s)
{
    uint32_t c, i, sidx;
    memset(s, 0, sizeof *s);
    s->magic = NIMB_SETTINGS_MAGIC;
    s->bpm = 120u;
    for (c = 0; c < NIMB_CH; c++) {
        s->ch[c].gain = 32;                 /* about +4 dB */
        s->ch[c].low = 0;
        s->ch[c].mid = 0;
        s->ch[c].high = 0;
        s->ch[c].out = 16;                  /* about +2 dB */
        s->ch[c].pan = (int8_t)((int32_t)c * 84 - 126);
        s->ch[c].mute = 0;
        for (i = 0; i < NIMB_CH; i++)
            s->matrix[i][c] = (int8_t)(i == c ? 84 : 18);
        for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
            s->ch[c].fxtype[sidx] = NIMB_FX_NONE;
            s->ch[c].bypass[sidx] = 0;
            for (i = 0; i < 4u; i++)
                s->ch[c].fxparam[sidx][i] = 0;
        }
    }
    /* two audible test inserts: a filter in slot 1 and a packed 12-bit delay
     * in slot 2.  E2 replaces these ids with the real 68-effect palette. */
    s->ch[0].fxtype[0] = NIMB_FX_LP1;
    s->ch[0].fxparam[0][0] = 80;
    s->ch[1].fxtype[0] = NIMB_FX_DLY;
    s->ch[1].fxparam[0][0] = 40;
    s->ch[1].fxparam[0][1] = 90;
    s->ch[1].fxparam[0][2] = 96;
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
            if ((s->ch[c].bypass[sidx] && !cfg.ch[c].bypass[sidx]) ||
                want != cfg.ch[c].fxtype[sidx] ||
                memcmp(s->ch[c].fxparam[sidx], cfg.ch[c].fxparam[sidx], 4))
                fx_z[c][sidx] = 0.0f;                  /* private state, reset on change */
        }

        ingain[c] = fm_db2lin((float)s->ch[c].gain * 0.125f);
        outgain[c] = fm_db2lin((float)s->ch[c].out * 0.125f);
        {
            float p = (float)s->ch[c].pan / 127.0f;
            float a = (p + 1.0f) * (float)(FM_PI * 0.5);
            spread_l[c] = fm_cosf(a);
            spread_r[c] = fm_sinf(a);
        }
        bq_lowshelf(&bq[c][0][0], 220.0f, (float)s->ch[c].low * 0.12f);
        bq_lowshelf(&bq[c][0][1], 220.0f, (float)s->ch[c].low * 0.12f);
        bq_peak(&bq[c][1][0], 1000.0f, (float)s->ch[c].mid * 0.12f);
        bq_peak(&bq[c][1][1], 1000.0f, (float)s->ch[c].mid * 0.12f);
        bq_highshelf(&bq[c][2][0], 4000.0f, (float)s->ch[c].high * 0.12f);
        bq_highshelf(&bq[c][2][1], 4000.0f, (float)s->ch[c].high * 0.12f);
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
    memset(ch_prev, 0, sizeof ch_prev);
    memset(dc_x, 0, sizeof dc_x);
    memset(dc_y, 0, sizeof dc_y);
    memset(fx_z, 0, sizeof fx_z);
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
    for (c = 0; c < NIMB_CH; c++)
        for (i = 0; i < NIMB_SLOTS; i++)
            fx[c][i].w = 0;
    qerr = 0;
    phase = 0;
    recon_l = recon_r = 0.0f;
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
            ch_prev[ch][0] = ch_prev[ch][1] = 0.0f;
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
    int32_t sum_l = 0, sum_r = 0;
    for (c = 0; c < NIMB_CH; c++) {
        float il = 0.0f, ir = 0.0f, ol, orr, inj;
        uint8_t pend;

        for (j = 0; j < NIMB_CH; j++) {
            il += mx[j][c] * ch_prev[j][0];
            ir += mx[j][c] * ch_prev[j][1];
        }
        pend = inj_pending[c];
        if (pend) {
            inj_pending[c] = 0;
            inj_env[c] = (float)pend / 127.0f;
        }
        inj = (float)((int32_t)(rnd() & 0x0FFFu) - 2048) / 2048.0f * inj_env[c];
        inj_env[c] *= 0.94f;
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
            int16_t x = q11_quant(il);          /* mono until the output pan */
            for (sidx = 0; sidx < NIMB_SLOTS; sidx++) {
                uint8_t type = cfg.ch[c].fxtype[sidx];
                if (cfg.ch[c].bypass[sidx] || type == NIMB_FX_NONE)
                    continue;                   /* true bypass: straight wire */
                if (type == NIMB_FX_LP1) {
                    fx_z[c][sidx] += fx_a[c][sidx] * ((float)x - fx_z[c][sidx]);
                    x = q11_quant(fx_z[c][sidx]);
                } else if (type == NIMB_FX_DLY) {
                    x = delay_process(&fx[c][sidx], x);
                }
            }
            ol = (float)x * outgain[c] * spread_l[c];
            orr = (float)x * outgain[c] * spread_r[c];
        }
        if (cfg.ch[c].mute) ol = orr = 0.0f;
        ol = dc_block(c, 0, ol);
        orr = dc_block(c, 1, orr);
        {
            int16_t ql = q11_quant(softclip(ol));
            int16_t qr = q11_quant(softclip(orr));
            ch_prev[c][0] = (float)ql;
            ch_prev[c][1] = (float)qr;
            sum_l += ql;
            sum_r += qr;
        }
    }
    internal_l = q11_quant(softclip((float)sum_l));
    internal_r = q11_quant(softclip((float)sum_r));
    (void)internal_l; (void)internal_r;
    hist_l[0] = hist_l[1]; hist_l[1] = hist_l[2]; hist_l[2] = hist_l[3]; hist_l[3] = hist_l[4]; hist_l[4] = internal_l;
    hist_r[0] = hist_r[1]; hist_r[1] = hist_r[2]; hist_r[2] = hist_r[3]; hist_r[3] = hist_r[4]; hist_r[4] = internal_r;
}

static float catmull(const int32_t *h, float f)
{
    float p0 = (float)h[0], p1 = (float)h[1], p2 = (float)h[2], p3 = (float)h[3];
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
        recon_l += 0.62f * (yl - recon_l);         /* ~7 kHz reconstruction */
        recon_r += 0.62f * (yr - recon_r);
        master_now += 0.01f * (target - master_now);
        if (bad_float(recon_l) || bad_float(recon_r) || bad_float(master_now) || watchdog_events) {
            watchdog_events++;
            nimb_engine_reset();
            memset(lr + 2u * i, 0, (size_t)(n - i) * 2u * sizeof(int32_t));
            return;
        }
        out = recon_l * master_now * 4096.0f;
        lr[2u * i] = to_q23(out);
        out = recon_r * master_now * 4096.0f;
        lr[2u * i + 1u] = to_q23(out);
    }
}

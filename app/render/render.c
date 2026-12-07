/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101 offline render wrapper.
 *
 * This is not a second engine: it compiles the very same engine.c as the
 * firmware and the browser emulator, then exposes a small block renderer to a
 * page.  The page writes the Q23 output to a 16-bit WAV.
 */
#include "engine.h"
#include <emscripten/emscripten.h>

#define NIMB_OFFLINE_BLOCK 4096u

static nimb_settings_t offline_set;
static int32_t offline_out[NIMB_OFFLINE_BLOCK * 2u];

EMSCRIPTEN_KEEPALIVE nimb_settings_t *nimb_offline_settings(void) { return &offline_set; }
EMSCRIPTEN_KEEPALIVE int nimb_offline_settings_size(void) { return (int)sizeof offline_set; }
EMSCRIPTEN_KEEPALIVE int32_t *nimb_offline_buffer(void) { return offline_out; }
EMSCRIPTEN_KEEPALIVE uint32_t nimb_offline_block(void) { return NIMB_OFFLINE_BLOCK; }

EMSCRIPTEN_KEEPALIVE void nimb_offline_init(void)
{
    nimb_engine_defaults(&offline_set);
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_patch(uint32_t ch, uint32_t slot, uint32_t type,
                                             int8_t p0, int8_t p1, int8_t p2, int8_t p3,
                                             int8_t p4, int8_t p5, int8_t p6, int8_t p7,
                                              uint8_t bypass)
{
    if (ch >= NIMB_CH || slot >= NIMB_SLOTS || type >= NIMB_FX_N)
        return;
    offline_set.ch[ch].fxtype[slot] = (uint8_t)type;
    offline_set.ch[ch].bypass[slot] = bypass;
    offline_set.ch[ch].fxparam[slot][0] = p0;
    offline_set.ch[ch].fxparam[slot][1] = p1;
    offline_set.ch[ch].fxparam[slot][2] = p2;
    offline_set.ch[ch].fxparam[slot][3] = p3;
    offline_set.ch[ch].fxparam[slot][4] = p4;
    offline_set.ch[ch].fxparam[slot][5] = p5;
    offline_set.ch[ch].fxparam[slot][6] = p6;
    offline_set.ch[ch].fxparam[slot][7] = p7;
}

/* Measurement helpers for catalogue sweeps: ground-truth defaults/class
 * straight from the engine, so sweeps never paraphrase the catalogue. */
EMSCRIPTEN_KEEPALIVE int nimb_offline_fx_class(uint32_t type)
{
    return type < NIMB_FX_N ? (int)nimb_fx_class((uint8_t)type) : -1;
}

EMSCRIPTEN_KEEPALIVE int8_t *nimb_offline_fx_defaults(uint32_t type)
{
    static int8_t p[NIMB_FX_PARAMS];
    nimb_fx_defaults((uint8_t)type, p);
    return p;
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_apply(void)
{
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

/* Measurement hook only.  It lets the render page sweep the loop operating
 * point without rebuilding the WASM; the firmware knobs are unchanged. */
EMSCRIPTEN_KEEPALIVE void nimb_offline_loop(int8_t gain, int8_t low, int8_t mid,
                                            int8_t high, int8_t self, int8_t cross,
                                            int8_t out)
{
    uint32_t c, i;
    for (c = 0; c < NIMB_CH; c++) {
        offline_set.ch[c].gain = gain;
        offline_set.ch[c].low = low;
        offline_set.ch[c].mid = mid;
        offline_set.ch[c].high = high;
        offline_set.ch[c].out = out;
        for (i = 0; i < NIMB_CH; i++)
            offline_set.matrix[i][c] = i == c ? self : cross;
    }
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

/* Per-strip measurement hook for the EQ-as-pitch-control tests. */
EMSCRIPTEN_KEEPALIVE void nimb_offline_eq(uint32_t ch, int8_t low, int8_t mid, int8_t high)
{
    if (ch >= NIMB_CH) return;
    offline_set.ch[ch].low = low;
    offline_set.ch[ch].mid = mid;
    offline_set.ch[ch].high = high;
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

/* Mute individual strips for isolated effect measurements.  The firmware keys
 * still toggle mute; this only saves rebuilding WASM between sweep jobs. */
EMSCRIPTEN_KEEPALIVE void nimb_offline_mute(uint32_t ch, uint8_t mute)
{
    if (ch < NIMB_CH) {
        offline_set.ch[ch].mute = mute ? 1u : 0u;
        nimb_engine_apply(&offline_set);
    }
}

/* Measurement hooks for the E2 rework: loop length, drift, unit noise, clipper
 * oversampling and seed are all part of the instrument now. */
EMSCRIPTEN_KEEPALIVE void nimb_offline_loop_time(uint32_t ch, uint16_t len)
{
    if (ch >= NIMB_CH) return;
    if (len < NIMB_LOOP_MIN) len = NIMB_LOOP_MIN;
    else if (len > NIMB_LOOP_LIMIT) len = NIMB_LOOP_LIMIT;
    offline_set.loop[ch] = len;
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_drift(uint8_t depth, uint8_t rate,
                                             uint8_t mode, uint8_t noise,
                                             uint8_t os)
{
    offline_set.drift_depth = depth > 100u ? 100u : depth;
    offline_set.drift_rate = rate >= NIMB_DRIFT_RATES_N ? 0u : rate;
    offline_set.drift_mode = mode > NIMB_DRIFT_OU ? 0u : mode;
    offline_set.unit_noise = noise > 100u ? 100u : noise;
    offline_set.os_enable = os ? 1u : 0u;
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_seed(uint32_t seed)
{
    nimb_engine_set_seed(seed);
    nimb_engine_reset();
}

EMSCRIPTEN_KEEPALIVE uint32_t nimb_offline_growth(void)
{
    uint32_t c, mask = 0u;
    for (c = 0; c < NIMB_CH; c++) mask |= nimb_engine_growth(c) << (2u * c);
    return mask;
}

EMSCRIPTEN_KEEPALIVE float *nimb_offline_debug(void)
{
    static float values[16];
    nimb_engine_debug(values);
    return values;
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_inject(uint32_t ch, uint32_t vel)
{
    nimb_engine_inject(ch, vel);
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_render(uint32_t n, uint32_t master_q12)
{
    if (n > NIMB_OFFLINE_BLOCK) n = NIMB_OFFLINE_BLOCK;
    nimb_engine_render(offline_out, n, master_q12);
}

EMSCRIPTEN_KEEPALIVE uint32_t nimb_offline_watchdog(void) { return nimb_engine_watchdog(); }
EMSCRIPTEN_KEEPALIVE uint32_t nimb_offline_mem(void) { return nimb_engine_mem_free(); }

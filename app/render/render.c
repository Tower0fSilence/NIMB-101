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
}

EMSCRIPTEN_KEEPALIVE void nimb_offline_apply(void)
{
    nimb_engine_apply(&offline_set);
    nimb_engine_reset();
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

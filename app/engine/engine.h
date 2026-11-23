/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101: the no-input feedback engine.
 *
 * The graph runs at 16 kHz.  All loop state is quantised to signed 12-bit Q11
 * with dither and first-order noise shaping, and is resampled to the FM-1's
 * fixed ~44.1 kHz / Q23 output at the very end.
 */
#pragma once
#include <stdint.h>

#define NIMB_CH        4u
#define NIMB_SLOTS     4u
#define NIMB_RATE      16000u
#define NIMB_Q11_MAX   2047
#define NIMB_Q11_MIN   (-2048)

/* E2 catalogue: 22 drive, fuzz and preamp models.  IDs are explicit so a new
 * model can be appended without moving any saved patch.  The UI order is
 * separate (NIMB_FX_ORDER) and places each model with its pedal family. */
enum {
    NIMB_FX_NONE       =  0,
    NIMB_FX_CLEAN      =  1,
    NIMB_FX_TREBLE     =  2,
    NIMB_FX_SCREAM     =  3,   /* TS808 / TS9 */
    NIMB_FX_PONY       =  4,   /* Klon Centaur */
    NIMB_FX_RODENT     =  5,
    NIMB_FX_DS1        =  6,
    NIMB_FX_DISTP      =  7,
    NIMB_FX_OD250      =  8,
    NIMB_FX_OCD        =  9,
    NIMB_FX_HM1        = 10,
    NIMB_FX_SWEDE      = 11,   /* dimed / stacked HM-2 */
    NIMB_FX_METAL      = 12,
    NIMB_FX_BROWN      = 13,
    NIMB_FX_VH4        = 14,
    NIMB_FX_PUFF       = 15,   /* transistor Big Muff */
    NIMB_FX_FF         = 16,   /* Fuzz Face */
    NIMB_FX_BENDER     = 17,
    NIMB_FX_SUBFUZZ    = 18,
    NIMB_FX_PHASE      = 19,   /* modulation: internal all-pass LFO */
    NIMB_FX_LP1        = 20,   /* E1 utility insert */
    NIMB_FX_DLY        = 21,   /* E1 packed 12-bit delay */
    /* Appended later: stored IDs stay fixed while the UI order changes. */
    NIMB_FX_PERC       = 22,   /* Harmonic Percolator */
    NIMB_FX_OPUFF      = 23,   /* op-amp Big Muff */
    NIMB_FX_OCTFUZZ    = 24,   /* upper-octave fuzz */
    NIMB_FX_GOLD       = 25,   /* Acapulco Gold */
    NIMB_FX_N
};

/* The saved layout grew twice: NIM2 adds the four channel loop lengths, the
 * mains-frequency drift, the per-unit noise floor and the clipper switch.
 * Old NIM1 patches are rejected cleanly rather than read as nonsense. */
#define NIMB_SETTINGS_MAGIC 0x4E494D32u   /* "NIM2" */

/* The loop delay is the digital equivalent of a real desk's limiter look-ahead:
 * short lines give high whistles, long lines low drones.  16 samples = 1 ms. */
#define NIMB_LOOP_MIN       16u
#define NIMB_LOOP_LIMIT     1024u

/* Drift rates are indices so the UI can step them without float maths.  50 Hz
 * is the default: the common AC mains frequency is a real part of a desk's
 * noise floor.  60 Hz is there for the other mains region. */
#define NIMB_DRIFT_RATES_N  9u
#define NIMB_DRIFT_HUM      0u
#define NIMB_DRIFT_OU       1u
#define NIMB_DRIFT_RATE_DEFAULT 7u      /* index 7 = 50 Hz */

typedef struct {
    uint32_t magic;
    uint16_t bpm;
    int8_t matrix[NIMB_CH][NIMB_CH];       /* -127..127, from -> to */
    struct {
        int8_t  gain, low, mid, high, out, pan;
        uint8_t mute;
        uint8_t fxtype[NIMB_SLOTS];
        int8_t  fxparam[NIMB_SLOTS][4];
        uint8_t bypass[NIMB_SLOTS];
    } ch[NIMB_CH];
    uint16_t loop[NIMB_CH];                /* feedback-path delay, samples */
    uint8_t drift_depth;                   /* 0..100 %, 0 = perfectly stable */
    uint8_t drift_rate;                    /* index into the rate table */
    uint8_t drift_mode;                    /* NIMB_DRIFT_HUM or NIMB_DRIFT_OU */
    uint8_t unit_noise;                    /* 0..100 %, per-insert hiss */
    uint8_t os_enable;                     /* 4x oversampled hard clippers */
    uint8_t rsv[3];
} nimb_settings_t;

void nimb_engine_defaults(nimb_settings_t *s);
int  nimb_engine_valid(const nimb_settings_t *s);
void nimb_engine_apply(const nimb_settings_t *s);
void nimb_engine_reset(void);
void nimb_engine_tap(uint32_t ms);
void nimb_engine_inject(uint32_t ch, uint32_t vel);
void nimb_engine_toggle_mute(uint32_t ch);
void nimb_engine_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void nimb_engine_set_seed(uint32_t seed);          /* deterministic renders */
uint32_t nimb_engine_growth(uint32_t ch);         /* 0 hiss, 1 edge, 2 singing */
void nimb_engine_debug(float *out);                /* measurement hook, 12 floats */

/* the effect catalogue, for the UI */
extern const uint8_t NIMB_FX_ORDER[NIMB_FX_N];
uint8_t nimb_fx_is_drive(uint8_t type);
const char *nimb_fx_name(uint8_t type);
const char *nimb_fx_param_name(uint8_t type, uint32_t i);   /* "" when unused */
void nimb_fx_defaults(uint8_t type, int8_t p[4]);

uint32_t nimb_engine_bpm(void);
uint32_t nimb_engine_watchdog(void);       /* non-finite events since boot */
uint32_t nimb_engine_mem_free(void);       /* free 256-byte pool blocks */

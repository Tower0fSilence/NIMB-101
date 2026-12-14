/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101: the board UI over the feedback engine.
 *
 * The home screen is a vertical four-channel mixer; the detailed MIXER page
 * and the EFFECT page are single full-screen big-value grids, all drawn in
 * 240x240 coordinates and blitted to the LCD in four 240x60 slices.  The 16
 * white keys are the 4x4 insert grid (channel-major); the 11 black keys
 * select channel and jump to mixer controls.  The audio itself is entirely
 * in engine.c.
 */
#include "engine/engine.h"
#ifdef PLAT_HOST
#include <stdlib.h>
#include <string.h>
#endif
/* Device unity build: bsp/chip/libc.c (included before this file by
 * unity.c) already defines memcpy/memset/memcmp with `unsigned` sizes, and
 * the toolchain newlib <string.h> prototypes conflict with them; there is
 * no strcpy on device at all.  So device builds include no libc headers
 * and copy strings with str_cpy0 below instead. */

/* Fixed NIMB visual identity from the project logo.  These are deliberately
 * local: the FM-1's user THEME does not recolour this instrument's panel. */
#define NIMB_C_BG    RGB(12, 9, 20)
#define NIMB_C_WELL  RGB(20, 16, 36)
#define NIMB_C_LINE  RGB(49, 35, 89)
#define NIMB_C_LABEL RGB(123, 116, 149)
#define NIMB_C_VALUE RGB(173, 203, 211)
#define NIMB_C_SEL   RGB(214, 120, 216)
#define NIMB_C_BYP   RGB(255, 64, 84)   /* crimson: bypassed effect slot */
#define NIMB_C_BYPBG RGB(48, 7, 17)     /* dark crimson screen wash when bypassed */

static nimb_settings_t set;
static uint8_t set_dirty;
static uint8_t backup_held;   /* a USB backup is streaming: saves wait */
static uint32_t store_writes;

static const char *const BTN_NAME[NB] = {"FX", "SEL", "RND", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};

static const char *const PAGE_NAME[9] = {"BOARD", "LOOP", "DRIFT", "MIXER", "USER", "EFFECT", "CORE", "OUTPUT", "CATALOG"};
static const char *const BANK_NAME[4] = {"CORE", "MATRIX", "FX", "OUTPUT"};
/* Effect browsing on the EFFECT page: SELECT changes the insert slot,
 * ALGO jumps between player-facing families, PRESET steps effects in
 * catalogue order.  Families (DRIVE / DISTORTION / FUZZ / REVERB / DELAY /
 * TIME MOD / PITCH MOD / FREQ MOD / DYNAMICS / FILTER) come from the
 * engine catalogue via nimb_fx_class(). */
/* FM-1's physical key ids are chromatic (F3..G5).  These are the base's own
 * white/black maps, left to right, so a player's row order is logical order. */
#define NWHITE 16u
#define NBLACK 11u
static const uint8_t WHITE_KEY[NWHITE] = PLAT_WHITE_KEYS;
static const uint8_t BLACK_KEY[NBLACK] = PLAT_BLACK_KEYS;
static const char *const DRIFT_RATE[NIMB_DRIFT_RATES_N] = {
    "OFF", "0.1", "0.5", "1", "5", "10", "25", "50", "60"
};
/* the engine's first-boot loop length (identical strips), also used if a saved field is out of range */
static const uint16_t LOOP_FALLBACK[NIMB_CH] = {420u, 420u, 420u, 420u};

enum { PAGE_HOME = 0, PAGE_LOOP, PAGE_DRIFT, PAGE_MIXER, PAGE_USER, PAGE_FX, PAGE_CORE, PAGE_OUTPUT, PAGE_CATALOG };
enum { BANK_CORE = 0, BANK_MATRIX, BANK_FX, BANK_OUTPUT, BANK_N };

/* Four independent NIM4 snapshots in their own store object.  This is not the
 * 228-byte companion settings object: OBJ_USER is a separate, pair-safe flash
 * object and remains a computer-invisible file. */
#define USER_BANK_MAGIC 0x4E495355u     /* "NISU" */
typedef struct {
    uint32_t magic;
    uint8_t  chosen;
    uint8_t  rsv[3];
    nimb_settings_t snap[NIMB_CH];
} nimb_user_bank_t;

static uint32_t loop_get(uint32_t c);
static void source_text(uint32_t c, char *b);
static void drift_rate_text(uint32_t i, char *b);
static uint8_t catalog_type(void);
static int32_t first_empty_slot(uint32_t *ch_out, uint32_t *slot_out);

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint8_t vel[NKEYS], prs[NKEYS];
    int32_t last_key;
    int32_t ch, slot;                    /* selected strip and effect slot */
    uint32_t rec_t;
    uint32_t edit_t;                     /* when EDIT went down */
    uint32_t home_t;                     /* when HOME went down */
    uint32_t save_t;                     /* when SAVE went down */
    uint32_t rnd_t;                      /* when RND/ENV went down */
    uint8_t edit_held, home_held, save_held, rnd_held;
    uint8_t pmode;                       /* K1..K4 edit the selected effect (FX bank) */
    uint8_t fxpage;                      /* first or second four-control FX page */
    uint8_t bank;                        /* K1..K4 meaning on the BOARD page */
    uint8_t focus;                       /* which K knob a black key highlighted */
    uint8_t page;                        /* BOARD / LOOP / DRIFT / MIXER / USER */
    uint8_t hold;                        /* FX strikes are ignored (legacy; FX is the catalogue now) */
    int32_t cat;                         /* catalogue index (NIMB_FX_ORDER) on PAGE_CATALOG */
    int32_t cat_top;                     /* first visible row of the scrolling catalogue list */
    uint8_t panic;                       /* REC panic mute: main out gated in app_render */
    uint8_t rec_held;                    /* REC is down (short = panic mute, long = unmute all) */
    int32_t turns[NE];
    uint32_t turned_at[NE];
    uint32_t knob_at[NE];                /* last K turn, for three-speed acceleration */
    uint32_t key_t[NKEYS];               /* press time, for white-key long press */
    uint8_t inj_flash[NIMB_CH];
    uint8_t redraw;
} ui;

static nimb_user_bank_t user;
static uint8_t user_slot_saved(uint32_t c);
static uint32_t rnd_state = 0x5A17C0DEu;   /* RAM only; never stored */

static void text_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}

/* strcpy replacement for the device build (see the include note above);
 * every call site's destination is sized for its literal source. */
static void str_cpy0(char *d, const char *s)
{
    while ((*d++ = *s++)) ;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

static void ch_text(uint32_t c, char *b)
{
    b[0] = 'C';
    b[1] = 'H';
    b[2] = (char)('1' + (int32_t)c);
    b[3] = 0;
}

/* put at most max chars into d (which starts empty), for a fixed-width screen line */
static void putn(char *d, const char *s, uint32_t max)
{
    while (*d && max) { d++; max--; }
    while (*s && max) { *d++ = *s++; max--; }
    *d = 0;
}

/* Real switches are not continuous knob positions.  Announce and draw them as
 * the toggle positions printed on the pedals. */
static const char *param_value(uint8_t type, uint32_t i, int8_t v, char *b)
{
    if (type == NIMB_FX_OCD && i == 3u) { str_cpy0(b, v <= 0 ? "HP" : "LP"); return b; }
    if ((type == NIMB_FX_OPUFF || type == NIMB_FX_OCTFUZZ) && i == 3u) {
        str_cpy0(b, v > 0 ? "ON" : "OFF"); return b;
    }
    if ((type == NIMB_FX_VZ63SPRING || (type >= NIMB_FX_VZSPRING && type <= NIMB_FX_VZECHO)) && i == 4u) {
        str_cpy0(b, v > 0 ? "ON" : "OFF"); return b;
    }
    if (type == NIMB_FX_RM102 && i == 5u) { str_cpy0(b, v > 0 ? "SQR" : "SIN"); return b; }
    if (type == NIMB_FX_RM102 && i == 6u) { str_cpy0(b, v > 0 ? "HI" : "LO"); return b; }
    if (type == NIMB_FX_RMRR && i == 4u) { str_cpy0(b, v > 0 ? "SQR" : "SIN"); return b; }
    if (type == NIMB_FX_RMRR && i == 5u) { str_cpy0(b, v > 0 ? "HI" : "LO"); return b; }
    if ((type == NIMB_FX_L6_BARBER || type == NIMB_FX_L6_FREQSH) &&
        i == (type == NIMB_FX_L6_BARBER ? 2u : 1u)) {
        str_cpy0(b, v < 0 ? "DWN" : v > 0 ? "UP" : "ST"); return b;
    }
    if (type == NIMB_FX_UV1 && i == 3u) { str_cpy0(b, v > 0 ? "CHV" : "VIB"); return b; }
    if (type == NIMB_FX_PN2 && i == 2u) { str_cpy0(b, v > 0 ? "TREM" : "PAN"); return b; }
    if ((type == NIMB_FX_VB2STD || type == NIMB_FX_VB2CUS) && i == 3u) {
        str_cpy0(b, v < 0 ? "BYP" : v > 0 ? "UNL" : "LAT"); return b;
    }
    if (type == NIMB_FX_DEM && i == 3u) { str_cpy0(b, v > 0 ? "ON" : "OFF"); return b; }
    if ((type == NIMB_FX_DD8GLT || type == NIMB_FX_RV7REV) && i == 3u) {
        str_cpy0(b, v > 0 ? "ON" : "OFF"); return b;
    }
    if (type == NIMB_FX_MUTRON3 && i == 0u) {
        str_cpy0(b, v < 0 ? "LP" : v > 0 ? "HP" : "BP"); return b;
    }
    if (type == NIMB_FX_MUTRON3 && i == 3u) { str_cpy0(b, v > 0 ? "HI" : "LO"); return b; }
    if (type == NIMB_FX_MUTRON3 && i == 4u) { str_cpy0(b, v > 0 ? "DN" : "UP"); return b; }
    if (type == NIMB_FX_PH2 && i == 3u) { str_cpy0(b, v > 0 ? "II" : "I"); return b; }
    if (type == NIMB_FX_CE1 && i == 5u) { str_cpy0(b, v > 0 ? "VIB" : "CH"); return b; }
    int_text(v, b);
    return b;
}

/* A real switch moves one state per action, never by an accelerated knob turn. */
static uint8_t param_is_switch(uint8_t type, uint32_t i)
{
    if (type == NIMB_FX_OCD && i == 3u) return 1u;
    if ((type == NIMB_FX_OPUFF || type == NIMB_FX_OCTFUZZ) && i == 3u) return 1u;
    if (type == NIMB_FX_DEM && i == 3u) return 1u;
    if ((type == NIMB_FX_DD8GLT || type == NIMB_FX_RV7REV) && i == 3u) return 1u;
    if ((type == NIMB_FX_VZ63SPRING || (type >= NIMB_FX_VZSPRING && type <= NIMB_FX_VZECHO)) && i == 4u) return 1u;
    if (type == NIMB_FX_RM102 && (i == 5u || i == 6u)) return 1u;
    if (type == NIMB_FX_RMRR && (i == 4u || i == 5u)) return 1u;
    if ((type == NIMB_FX_L6_BARBER && i == 2u) || (type == NIMB_FX_L6_FREQSH && i == 1u)) return 1u;
    if (type == NIMB_FX_UV1 && i == 3u) return 1u;
    if (type == NIMB_FX_PN2 && i == 2u) return 1u;
    if ((type == NIMB_FX_VB2STD || type == NIMB_FX_VB2CUS) && i == 3u) return 1u;
    if (type == NIMB_FX_MUTRON3 && (i == 0u || i == 3u || i == 4u)) return 1u;
    if (type == NIMB_FX_PH2 && i == 3u) return 1u;
    if (type == NIMB_FX_CE1 && i == 5u) return 1u;
    return 0u;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { text_cat(t, " "); text_cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}

/* a screen reader that has just started listening hears the whole board */
static void speak(void)
{
    /* Worst case is the MIXER page: prefix plus four strips × ~59 chars of
     * GAIN/LOW/MID/HIGH/OUT/PAN at three-digit negative values (~260 chars).
     * The buffer must hold that with the NUL: 320 bytes. */
    char t[320], n[12], src[8];
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". ");
        text_cat(t, PAGE_NAME[ui.page]);
        text_cat(t, ". ");
        if (ui.page == PAGE_HOME) {
            text_cat(t, BANK_NAME[ui.bank]);
            text_cat(t, " BANK. ");
            for (uint32_t c = 0; c < NIMB_CH; c++) {
                text_cat(t, ". "); ch_text(c, n); text_cat(t, n);
                source_text(c, src); text_cat(t, " "); text_cat(t, src);
                text_cat(t, set.ch[c].mute ? " MUTED" : " LIVE");
                text_cat(t, " "); text_cat(t, nimb_fx_speech_name(set.ch[c].fxtype[ui.slot < (int32_t)NIMB_SLOTS ? ui.slot : 0u]));
                if ((int32_t)c == ui.ch) {
                    text_cat(t, " OUT "); int_text(set.ch[c].out, n); text_cat(t, n);
                    text_cat(t, " PAN "); int_text(set.ch[c].pan, n); text_cat(t, n);
                    text_cat(t, " LOW "); int_text(set.ch[c].low, n); text_cat(t, n);
                    text_cat(t, " MID "); int_text(set.ch[c].mid, n); text_cat(t, n);
                    text_cat(t, " HIGH "); int_text(set.ch[c].high, n); text_cat(t, n);
                }
            }
        } else if (ui.page == PAGE_LOOP) {
            for (uint32_t c = 0; c < NIMB_CH; c++) {
                uint32_t lp = loop_get(c);
                text_cat(t, ". "); ch_text(c, n); text_cat(t, n);
                int_text((int32_t)lp, n); text_cat(t, " "); text_cat(t, n); text_cat(t, "SMP ");
                int_text((int32_t)((NIMB_RATE + lp / 2u) / lp), n); text_cat(t, n); text_cat(t, "HZ");
                if (lp >= NIMB_LOOP_LIMIT) text_cat(t, " FREEZE");
            }
        } else if (ui.page == PAGE_MIXER) {
            text_cat(t, "VIRTUAL ANALOGUE MIXER. ");
            for (uint32_t c = 0; c < NIMB_CH; c++) {
                ch_text(c, n); text_cat(t, n);
                text_cat(t, " GAIN "); int_text(set.ch[c].gain, n); text_cat(t, n);
                text_cat(t, " LOW "); int_text(set.ch[c].low, n); text_cat(t, n);
                text_cat(t, " MID "); int_text(set.ch[c].mid, n); text_cat(t, n);
                text_cat(t, " HIGH "); int_text(set.ch[c].high, n); text_cat(t, n);
                text_cat(t, " OUT "); int_text(set.ch[c].out, n); text_cat(t, n);
                text_cat(t, " PAN "); int_text(set.ch[c].pan, n); text_cat(t, n);
            }
        } else if (ui.page == PAGE_FX) {
            uint8_t type = set.ch[ui.ch].fxtype[ui.slot];
            uint32_t i;
            ch_text((uint32_t)ui.ch, n); text_cat(t, n);
            text_cat(t, " SLOT "); int_text((int32_t)ui.slot + 1, n); text_cat(t, n);
            text_cat(t, " "); text_cat(t, nimb_fx_speech_name(type));
            text_cat(t, " "); text_cat(t, nimb_fx_class_name(type));
            text_cat(t, " PAGE "); int_text((int32_t)ui.fxpage + 1, n); text_cat(t, n);
            if (set.ch[ui.ch].bypass[ui.slot]) text_cat(t, " BYPASSED");
            for (i = 0; i < 4u; i++) {
                uint32_t abs = nimb_fx_param_index(type, i + ui.fxpage * 4u);
                char vb[8];
                if (abs >= NIMB_FX_PARAMS) continue;
                text_cat(t, " ");
                text_cat(t, nimb_fx_param_name(type, abs));
                text_cat(t, " ");
                param_value(type, abs, set.ch[ui.ch].fxparam[ui.slot][abs], vb);
                text_cat(t, vb);
            }
        } else if (ui.page == PAGE_USER) {
            /* The save menu is preset-shaped only: speak slots, not channels. */
            for (uint32_t c = 0; c < NIMB_CH; c++) {
                uint32_t fxcount = 0, s2;
                /* count across the whole stored patch, all four strips */
                for (uint32_t ch2 = 0; ch2 < NIMB_CH; ch2++)
                    for (s2 = 0; s2 < NIMB_SLOTS; s2++)
                        if (user.snap[c].ch[ch2].fxtype[s2] != NIMB_FX_NONE) fxcount++;
                text_cat(t, ". PRESET "); int_text((int32_t)c + 1, n); text_cat(t, n);
                if (user_slot_saved(c)) {
                    text_cat(t, " SAVED "); int_text((int32_t)fxcount, n); text_cat(t, n);
                    text_cat(t, " EFFECTS");
                } else {
                    text_cat(t, " EMPTY");
                }
            }
        } else if (ui.page == PAGE_CORE) {
            ch_text((uint32_t)ui.ch, n); text_cat(t, n);
            text_cat(t, " LOW "); int_text(set.ch[ui.ch].low, n); text_cat(t, n);
            text_cat(t, " MID "); int_text(set.ch[ui.ch].mid, n); text_cat(t, n);
            text_cat(t, " HIGH "); int_text(set.ch[ui.ch].high, n); text_cat(t, n);
            text_cat(t, " OUT "); int_text(set.ch[ui.ch].out, n); text_cat(t, n);
        } else if (ui.page == PAGE_OUTPUT) {
            uint32_t lp = loop_get((uint32_t)ui.ch);
            ch_text((uint32_t)ui.ch, n); text_cat(t, n);
            text_cat(t, " GAIN "); int_text(set.ch[ui.ch].gain, n); text_cat(t, n);
            text_cat(t, " PAN "); int_text(set.ch[ui.ch].pan, n); text_cat(t, n);
            text_cat(t, " LOOP "); int_text((int32_t)lp, n); text_cat(t, n);
            text_cat(t, set.ch[ui.ch].mute ? " MUTED" : " LIVE");
        } else if (ui.page == PAGE_CATALOG) {
            uint8_t type = catalog_type();
            uint32_t tc, ts;
            text_cat(t, " CATALOG ");
            text_cat(t, nimb_fx_class_name(type));
            text_cat(t, " ");
            text_cat(t, nimb_fx_speech_name(type));
            if (first_empty_slot(&tc, &ts)) {
                text_cat(t, " TO ");
                ch_text(tc, n); text_cat(t, n);
                text_cat(t, " FX"); int_text((int32_t)ts + 1, n); text_cat(t, n);
            } else {
                text_cat(t, " ALL FULL");
            }
        } else {
            text_cat(t, "DEPTH "); int_text(set.drift_depth, n); text_cat(t, n);
            text_cat(t, " RATE "); drift_rate_text(set.drift_rate, n); text_cat(t, n);
            if (set.drift_rate) text_cat(t, "HZ");
            text_cat(t, " NOISE "); int_text(set.unit_noise, n); text_cat(t, n);
            text_cat(t, " 2X "); text_cat(t, set.os_enable ? "ON" : "OFF");
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* --------------------------------------------------------------- settings --- */

static uint32_t loop_get(uint32_t c)
{
    uint16_t v;
    if (c >= NIMB_CH) c = 0;
    v = set.loop[c];
    return v >= NIMB_LOOP_MIN && v <= NIMB_LOOP_LIMIT ? (uint32_t)v : (uint32_t)LOOP_FALLBACK[c];
}

static void loop_fix(void)
{
    uint32_t c;
    for (c = 0; c < NIMB_CH; c++)
        set.loop[c] = (uint16_t)loop_get(c);
}

static void settings_normalize(nimb_settings_t *s)
{
    uint32_t c;
    if (s->drift_rate >= NIMB_DRIFT_RATES_N) s->drift_rate = NIMB_DRIFT_RATE_DEFAULT;
    if (s->drift_mode > NIMB_DRIFT_OU) s->drift_mode = NIMB_DRIFT_HUM;
    if (s->drift_depth > 100u) s->drift_depth = 0;
    if (s->unit_noise > 100u) s->unit_noise = 0;
    if (s->os_enable > 1u) s->os_enable = 0;
    for (c = 0; c < NIMB_CH; c++) {
        uint16_t lp = s->loop[c];
        if (lp < NIMB_LOOP_MIN || lp > NIMB_LOOP_LIMIT) lp = LOOP_FALLBACK[c];
        s->loop[c] = lp;
    }
}

static void settings_defaults(void)
{
    nimb_engine_defaults(&set);
    settings_normalize(&set);
    set_dirty = 1;
}

/* Retired IDs are still in the append-only storage space.  Bring old patches
 * forward before the validity check: SWEDE was the all-controls-max HM-2, and
 * the four unsupported models become an empty slot. */
static void fx_sanitize(void)
{
    uint32_t c, s;
    for (c = 0; c < NIMB_CH; c++) {
        for (s = 0; s < NIMB_SLOTS; s++) {
            uint8_t old = set.ch[c].fxtype[s];
            uint8_t now = nimb_fx_migrate_type(old);
            if (now == old) continue;
            set.ch[c].fxtype[s] = now;
            if (old == 11u) {   /* deleted SWEDE preset: all-controls-max HM1 */
                int32_t i;
                for (i = 0; i < (int32_t)NIMB_FX_PARAMS; i++) set.ch[c].fxparam[s][i] = 127;
            } else {
                nimb_fx_defaults(now, set.ch[c].fxparam[s]);
            }
            set_dirty = 1;
        }
    }
}

static void settings_load(void)
{
    int got;
    store_writes = 0;
    got = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if (got == (int)NIMB_SETTINGS_LEGACY_BYTES) {
        uint8_t legacy[NIMB_SETTINGS_LEGACY_BYTES];
        if (plat_store_load(OBJ_SETTINGS, legacy, sizeof legacy) == got &&
            nimb_engine_migrate_legacy(legacy, &set)) {
            fx_sanitize();
            settings_normalize(&set);
            loop_fix();
            set_dirty = 1;
        } else {
            settings_defaults();
        }
    } else if (got != (int)sizeof set)
        settings_defaults();
    else if (!nimb_engine_migrate_v2(&set)) {
        /* NIM4 object: fx_sanitize only retires IDs; loops stay in seconds. */
        fx_sanitize();
        if (!nimb_engine_valid(&set))
            settings_defaults();
        else {
            settings_normalize(&set);
            loop_fix();
        }
    } else {
        /* A stored NIM2 object (same 228-byte size, V2 magic) was migrated
         * in place above (loops doubled for the 32 kHz tick); sanitize and
         * validate like any other loaded settings. */
        fx_sanitize();
        if (!nimb_engine_valid(&set))
            settings_defaults();
        else {
            settings_normalize(&set);
            loop_fix();
        }
    }
}

static void settings_apply(void)
{
    nimb_engine_apply(&set);
    set_dirty = 1;
    ui.redraw = 1;
}

static void settings_save(void)
{
    if (backup_held) return;
    store_writes++;
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
        set_dirty = 0;
        app_say("SAVED", "");
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* OBJ_USER is intentionally a separate store object: the computer-visible
 * companion file stays exactly one 228-byte NIM4 settings object. */
static void user_defaults(void)
{
    uint32_t i;
    user.magic = USER_BANK_MAGIC;
    user.chosen = 0;
    for (i = 0; i < 3u; i++) user.rsv[i] = 0;
    for (i = 0; i < NIMB_CH; i++) {
        nimb_engine_defaults(&user.snap[i]);
        settings_normalize(&user.snap[i]);
    }
}

static void user_load(void)
{
    uint32_t i;
    if (plat_store_load(OBJ_USER, &user, sizeof user) != (int)sizeof user ||
        user.magic != USER_BANK_MAGIC) {
        user_defaults();
        return;
    }
    for (i = 0; i < NIMB_CH; i++) {
        if (!nimb_engine_valid(&user.snap[i])) {
            nimb_engine_defaults(&user.snap[i]);
            settings_normalize(&user.snap[i]);
            user.rsv[0] &= (uint8_t)~(1u << i);   /* replaced snapshot was never saved */
        }
    }
    if (user.chosen >= NIMB_CH) user.chosen = 0;
}

static void user_save(void)
{
    if (backup_held) return;
    store_writes++;
    if (plat_store_save(OBJ_USER, &user, sizeof user) != 0)
        app_say("USER", "FAILED");
}

static void user_commit_selected(void)
{
    if (ui.ch < 0 || (uint32_t)ui.ch >= NIMB_CH) return;
    user.snap[(uint32_t)ui.ch] = set;
    user.chosen = (uint8_t)ui.ch;
    user.rsv[0] |= (uint8_t)(1u << (uint32_t)ui.ch);   /* slot now holds a saved preset */
    user_save();
}

/* Bitmask in the bank's reserved byte: which of the four slots have ever
 * been saved into.  Drives the USER page's SAVED/EMPTY text and colour. */
static uint8_t user_slot_saved(uint32_t c)
{
    return (uint8_t)((user.rsv[0] >> c) & 1u);
}

static void user_recall_selected(void)
{
    if (ui.ch < 0 || (uint32_t)ui.ch >= NIMB_CH) return;
    set = user.snap[(uint32_t)ui.ch];
    fx_sanitize();
    settings_normalize(&set);
    settings_apply();
    nimb_engine_reset();
    app_say("USER", "LOAD");
}

/* Saving presets is a two-step, no-surprise flow: a long SAVE press only
 * opens the USER page with its four slots (nothing is written), the SELECT
 * knob chooses the slot, and one short SAVE press then commits the live
 * preset into that slot (see the release handler in input()). */

/* ------------------------------------------------------------------- audio --- */

void app_init(void)
{
    settings_load();
    user_load();
    set_dirty = 0;
    nimb_engine_apply(&set);
    nimb_engine_reset();
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    nimb_engine_render(lr, n, ui.panic ? 0u : master_q12);   /* REC panic mute gates the main out */
}

void app_panic(void)
{
    nimb_engine_reset();
}

/* USB backup hooks (device/backup.c): a backup streams the two saved
 * objects while the desk plays on; a restore stops the frame itself, so
 * playing() is always 0 here and the reload happens in app_backup_restored. */
int app_backup_playing(void) { return 0; }
void app_backup_flush(void)
{
    settings_save();
    user_save();
}
void app_backup_hold(int on) { backup_held = on ? 1u : 0u; }
void app_backup_restored(void)
{
    settings_load();
    user_load();
    set_dirty = 0;
    nimb_engine_apply(&set);
    nimb_engine_reset();
    ui.redraw = 1;
}

/* ------------------------------------------------------- screen statistics --- */

/* The strongest matrix send from this strip is its monitor destination.  Two
 * comparable off-diagonal sends read as one of the two mix busses. */
static void source_text(uint32_t c, char *b)
{
    int32_t best = -1, best_v = 0, other_v = 0, s;
    for (s = 0; s < (int32_t)NIMB_CH; s++) {
        int32_t v = set.matrix[c][s];
        if (v < 0) v = -v;
        if (v > best_v) { other_v = best_v; best_v = v; best = s; }
        else if (v > other_v) other_v = v;
    }
    if (!best_v) str_cpy0(b, "NONE");
    else if (best == (int32_t)c) str_cpy0(b, "SELF");
    else if (other_v >= best_v - 8) str_cpy0(b, (c & 1u) ? "MIXR" : "MIXL");
    else { b[0] = 'C'; b[1] = 'H'; b[2] = (char)('1' + best); b[3] = 0; }
}

static void drift_rate_text(uint32_t i, char *b)
{
    if (i >= NIMB_DRIFT_RATES_N) i = NIMB_DRIFT_RATE_DEFAULT;
    str_cpy0(b, DRIFT_RATE[i]);
}

/* K1..K4 have four BOARD-page meanings.  Keeping them in one state variable
 * lets a key press jump straight to a bank without a timed hold first. */
static void set_bank_msg(uint8_t b, const char *detail)
{
    if (b >= BANK_N) b = BANK_CORE;
    /* Mixer views are mixer-controls only: the FX bank (effect parameters)
     * and the MATRIX send bank are unreachable there.  Every strip is
     * isolated; there is no send/return control on a mixer page. */
    if ((b == BANK_FX || b == BANK_MATRIX) && (ui.page == PAGE_HOME || ui.page == PAGE_MIXER))
        b = BANK_CORE;
    ui.bank = b;
    if (b != BANK_FX && ui.page == PAGE_FX) ui.page = PAGE_HOME;
    ui.focus = 0;
    ui.pmode = (b == BANK_FX);
    ui.fxpage = 0u;
    ui.redraw = 1;
    app_say(BANK_NAME[b], detail ? detail : "");
}

static void set_bank(uint8_t b) { set_bank_msg(b, ""); }

static void select_ch(uint32_t c)
{
    char b[4];
    if (c >= NIMB_CH) return;
    ui.ch = (int32_t)c;
    ch_text(c, b);
    app_say("CHANNEL", b);
}

static void select_slot(uint32_t s)
{
    uint8_t type;
    if (s >= NIMB_SLOTS) return;
    ui.slot = (int32_t)s;
    type = set.ch[ui.ch].fxtype[s];
    app_say(nimb_fx_speech_name(type), nimb_fx_class_name(type));
}

/* Physical key -> left-to-right index in its own row.  ~0 means "not in it". */
static int row_index(const uint8_t *map, uint32_t n, uint32_t key)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (map[i] == key) return (int)i;
    return -1;
}

/* A white key is one insert position: channel-major, then slot within it.
 * Opening an insert returns to page 1 and loads that effect's panel defaults. */
static void open_insert(uint32_t c, uint32_t s)
{
    char b[2];
    if (c >= NIMB_CH || s >= NIMB_SLOTS) return;
    select_ch(c);
    select_slot(s);
    ui.page = PAGE_FX;      /* white keys open the dedicated EFFECT page */
    ui.fxpage = 0u;
    /* Opening an insert never reloads its stored parameters (only an
     * effect change in change_fx_to loads defaults). */
    b[0] = (char)('1' + (int32_t)s);
    b[1] = 0;
    set_bank_msg(BANK_FX, b);
}

static void toggle_insert(uint32_t c, uint32_t s)
{
    if (c >= NIMB_CH || s >= NIMB_SLOTS) return;
    select_ch(c);
    select_slot(s);
    set.ch[c].bypass[s] ^= 1u;
    settings_apply();
    app_say(set.ch[c].bypass[s] ? "BYPASS" : "INSERT",
            nimb_fx_speech_name(set.ch[c].fxtype[s]));
}

/* Black keys 1-4 select the channel on HOME; 5-8 open the dedicated
 * CORE page (LOW/MID/HIGH/VOL), 9-11 the dedicated OUTPUT page
 * (GAIN/PAN/LOOP/MUTE), each landing on the pressed control's row.
 * They never change the effect type. */
static void mixer_key(uint32_t b)
{
    ui.redraw = 1;
    if (b < NIMB_CH) {
        ui.page = PAGE_HOME;
        set_bank_msg(BANK_CORE, "");
        select_ch(b);
    } else if (b < NIMB_CH + 4u) {
        static const char *const name[4] = {"LOW", "MID", "HIGH", "OUT"};
        ui.page = PAGE_CORE;
        set_bank_msg(BANK_CORE, "");
        ui.focus = (uint8_t)(b - NIMB_CH);
        app_say("CORE", name[b - NIMB_CH]);
    } else {
        static const char *const name[3] = {"GAIN", "PAN", "LOOP TIME"};
        uint32_t k = b - NIMB_CH - 4u;
        ui.page = PAGE_OUTPUT;
        set_bank_msg(BANK_OUTPUT, "");
        ui.focus = (uint8_t)k;
        app_say("OUTPUT", name[k]);
    }
}

/* ------------------------------------------------------------------- input --- */

static int32_t wrap4(int32_t v)
{
    v %= (int32_t)NIMB_CH;
    return v < 0 ? v + (int32_t)NIMB_CH : v;
}

static void change_ch(int32_t d)
{
    char b[4];
    ui.ch = wrap4(ui.ch + d);
    b[0] = (char)('1' + ui.ch);
    b[1] = 0;
    app_say("CHANNEL", b);
}

/* On the USER page ui.ch doubles as the preset-slot cursor: the SELECT
 * knob walks the four slots — the HERE cursor follows it on screen and
 * the slot is announced, so the choice is never in doubt — then one
 * short SAVE press writes the live preset into the chosen slot
 * (nothing is written while choosing). */
static void select_preset_slot(int32_t d)
{
    char b[2];
    ui.ch = wrap4(ui.ch + d);
    ui.redraw = 1;
    b[0] = (char)('1' + ui.ch);
    b[1] = 0;
    app_say("PRESET", b);
}

static void change_slot(int32_t d)
{
    uint8_t type;
    ui.slot = (uint32_t)wrap4((int32_t)ui.slot + d);
    ui.fxpage = 0u;                      /* a new insert always opens on page 1 */
    ui.focus = 0u;
    /* Re-opening an existing insert must NOT reload its stored parameters
     * (defaults load only in change_fx_to, on an actual effect change);
     * this used to wipe the destination slot's tuning on every walk. */
    ui.redraw = 1;
    type = set.ch[ui.ch].fxtype[ui.slot];
    app_say(nimb_fx_speech_name(type), nimb_fx_class_name(type));
}

/* The SELECT-knob browser family is the effect's player-facing type. */
static uint8_t fx_family(uint8_t type)
{
    return nimb_fx_class(type);
}

static void change_fx_to(uint8_t type)
{
    set.ch[ui.ch].fxtype[ui.slot] = type;
    nimb_fx_defaults(type, set.ch[ui.ch].fxparam[ui.slot]);
    ui.fxpage = 0u;                      /* a new insert always opens on page 1 */
    ui.focus = 0u;
    ui.redraw = 1;
    settings_apply();
    app_say(nimb_fx_speech_name(type), nimb_fx_class_name(type));
}

/* PRESET is deliberately flat through NIMB_FX_ORDER. */
static void change_fx(int32_t d)
{
    int32_t i, t = (int32_t)set.ch[ui.ch].fxtype[ui.slot];
    for (i = 0; i < (int32_t)NIMB_FX_ACTIVE_N; i++)
        if ((int32_t)NIMB_FX_ORDER[i] == t) break;
    if (i >= (int32_t)NIMB_FX_ACTIVE_N) i = 0;
    i += d;
    i %= (int32_t)NIMB_FX_ACTIVE_N;
    if (i < 0) i += (int32_t)NIMB_FX_ACTIVE_N;
    change_fx_to(NIMB_FX_ORDER[i]);
}

/* ALGO jumps effect families: one detent moves to the first effect of the
 * next/previous player-facing class (DRIVE..FILTER).  PRESET then steps
 * through the catalogue in order inside the family. */
static void change_fx_family(int32_t d)
{
    static const uint8_t FAM_SEQ[] = {
        NIMB_FXC_DRIVE, NIMB_FXC_DISTORTION, NIMB_FXC_FUZZ, NIMB_FXC_REVERB,
        NIMB_FXC_DELAY, NIMB_FXC_TIMEMOD, NIMB_FXC_PITCHMOD, NIMB_FXC_FREQMOD,
        NIMB_FXC_DYNAMICS, NIMB_FXC_FILTER
    };
    int32_t i, step, n = d > 0 ? d : -d;
    if (n > 3) n = 3;                    /* a batched spin jumps at most 3 families */
    for (step = 0; step < n; step++) {
        uint8_t cur = fx_family(set.ch[ui.ch].fxtype[ui.slot]);
        int32_t idx = -1, ti;
        uint8_t target;
        for (i = 0; i < 10; i++)
            if (FAM_SEQ[i] == cur) idx = i;
        if (idx < 0)
            ti = d > 0 ? 0 : 9;          /* from NONE: forward to DRIVE, back to FILTER */
        else {
            ti = idx + (d > 0 ? 1 : -1);
            if (ti < 0) ti += 10;
            else if (ti >= 10) ti -= 10;
        }
        target = FAM_SEQ[ti];
        for (i = 0; i < (int32_t)NIMB_FX_ACTIVE_N; i++) {
            uint8_t t = NIMB_FX_ORDER[i];
            if (fx_family(t) == target) { change_fx_to(t); break; }
        }
    }
}

/* ------------------------------------------------------- FX catalogue ---
 * The FX button opens one continuously scrolling list: every family is a
 * headline row with all its members listed under it (catalogue order
 * within the family), no catalogue numbers anywhere.  SELECT/PRESET move
 * the cursor through the effects, ALGO jumps headline to headline.
 * Pressing FX (or a short EDIT) assigns the shown effect to the first
 * empty slot (CH1 FX1 first, CH4 FX4 last) and opens that slot's page. */
static const uint8_t CAT_FAMS[11] = {
    NIMB_FXC_NONE, NIMB_FXC_DRIVE, NIMB_FXC_DISTORTION, NIMB_FXC_FUZZ,
    NIMB_FXC_REVERB, NIMB_FXC_DELAY, NIMB_FXC_TIMEMOD, NIMB_FXC_PITCHMOD,
    NIMB_FXC_FREQMOD, NIMB_FXC_DYNAMICS, NIMB_FXC_FILTER
};
static int16_t cat_row_ord[114];       /* row -> NIMB_FX_ORDER index, -1 = headline */
static int8_t  cat_row_fam[114];       /* row -> family (class) */
static int16_t cat_pos_of_ord[NIMB_FX_ACTIVE_N];
static int16_t cat_gord[NIMB_FX_ACTIVE_N];   /* grouped effect position -> order index */
static int16_t cat_gpos_of_ord[NIMB_FX_ACTIVE_N];
static uint8_t cat_nrows;
static uint8_t cat_built;

static void catalog_build(void)
{
    uint32_t fi, oi;
    int32_t n = 0, g = 0;
    if (cat_built) return;
    cat_built = 1;
    for (fi = 0; fi < 11u; fi++) {
        cat_row_fam[n] = (int8_t)CAT_FAMS[fi];
        cat_row_ord[n] = -1;
        n++;
        for (oi = 0; oi < NIMB_FX_ACTIVE_N; oi++) {
            if (fx_family(NIMB_FX_ORDER[oi]) != CAT_FAMS[fi]) continue;
            cat_row_fam[n] = (int8_t)CAT_FAMS[fi];
            cat_row_ord[n] = (int16_t)oi;
            cat_pos_of_ord[oi] = (int16_t)n;
            cat_gpos_of_ord[oi] = (int16_t)g;
            cat_gord[g++] = (int16_t)oi;
            n++;
        }
    }
    cat_nrows = (uint8_t)n;
}

static int32_t catalog_order_idx(void)
{
    int32_t i = ui.cat % (int32_t)NIMB_FX_ACTIVE_N;
    if (i < 0) i += (int32_t)NIMB_FX_ACTIVE_N;
    return i;
}

static uint8_t catalog_type(void)
{
    return NIMB_FX_ORDER[catalog_order_idx()];
}

static void catalog_ensure_visible(void)
{
    int32_t pos, top;
    catalog_build();
    pos = cat_pos_of_ord[catalog_order_idx()];
    top = ui.cat_top;
    if (pos < top) top = pos;
    else if (pos >= top + 16) top = pos - 15;
    if (top < 0) top = 0;
    if (top > (int32_t)cat_nrows - 16) top = (int32_t)cat_nrows - 16;
    if (top < 0) top = 0;
    ui.cat_top = top;
}

static void catalog_announce(void)
{
    uint8_t type = catalog_type();
    app_say(nimb_fx_class_name(type), nimb_fx_speech_name(type));
}

static void open_catalog(void)
{
    uint32_t i;
    ui.cat = 0;
    for (i = 0; i < NIMB_FX_ACTIVE_N; i++)
        if (NIMB_FX_ORDER[i] == set.ch[ui.ch].fxtype[ui.slot]) { ui.cat = (int32_t)i; break; }
    catalog_build();
    ui.cat_top = cat_pos_of_ord[ui.cat] > 4 ? cat_pos_of_ord[ui.cat] - 4 : 0;
    catalog_ensure_visible();
    ui.page = PAGE_CATALOG;
    ui.redraw = 1;
    catalog_announce();
}

static void catalog_step(int32_t d)
{
    int32_t gp;
    catalog_build();
    gp = cat_gpos_of_ord[catalog_order_idx()] + d;
    gp %= (int32_t)NIMB_FX_ACTIVE_N;
    if (gp < 0) gp += (int32_t)NIMB_FX_ACTIVE_N;
    ui.cat = cat_gord[gp];
    catalog_ensure_visible();
    ui.redraw = 1;
    catalog_announce();
}

static void catalog_family_jump(int32_t d)
{
    int32_t i, step, n = d > 0 ? d : -d;
    if (n > 3) n = 3;
    catalog_build();
    for (step = 0; step < n; step++) {
        uint8_t cur = fx_family(catalog_type());
        int32_t idx = 0, ti;
        uint8_t target;
        for (i = 0; i < 11; i++)
            if (CAT_FAMS[i] == cur) idx = i;
        ti = idx + (d > 0 ? 1 : -1);
        if (ti < 0) ti += 11;
        else if (ti >= 11) ti -= 11;
        target = CAT_FAMS[ti];
        for (i = 0; i < (int32_t)cat_nrows; i++)
            if (cat_row_ord[i] >= 0 && (uint8_t)cat_row_fam[i] == target) { ui.cat = cat_row_ord[i]; break; }
    }
    catalog_ensure_visible();
    ui.redraw = 1;
    catalog_announce();
}

static int32_t first_empty_slot(uint32_t *ch_out, uint32_t *slot_out)
{
    uint32_t c, s;
    for (c = 0; c < NIMB_CH; c++)
        for (s = 0; s < NIMB_SLOTS; s++)
            if (set.ch[c].fxtype[s] == NIMB_FX_NONE) {
                *ch_out = c;
                *slot_out = s;
                return 1;
            }
    return 0;
}

static void catalog_assign(void)
{
    uint8_t type = catalog_type();
    uint32_t c, s;
    if (!first_empty_slot(&c, &s)) {
        app_say("ALL SLOTS", "FULL");
        return;
    }
    set.ch[c].fxtype[s] = type;
    set.ch[c].bypass[s] = 0;
    nimb_fx_defaults(type, set.ch[c].fxparam[s]);
    ui.ch = (int32_t)c;
    ui.slot = (int32_t)s;
    ui.page = PAGE_FX;
    ui.bank = BANK_FX;
    ui.pmode = 1u;
    ui.fxpage = 0u;
    ui.focus = 0u;
    ui.redraw = 1;
    settings_apply();
    app_say(nimb_fx_speech_name(type), nimb_fx_class_name(type));
}

/* plat_enc returns the detents accumulated since the last call, and on
 * hardware turns arrive batched between polls — the count is honoured,
 * never collapsed to a sign.  K1..K4 additionally accelerate on
 * consecutive turns: >=120 ms or the first turn is x1, below 120 ms is
 * x2, below 60 ms is x4 (delta = detents x multiplier, capped).
 * SELECT/ALGO/PRESET take their detent count as-is. */
static int32_t knob_step(int32_t enc, int32_t e)
{
    int32_t mult;
    uint32_t now, ago;
    if (!e) return 0;
    if (enc < EN_K1 || enc > EN_K4) return e;
    now = plat_ms();
    ago = ui.knob_at[enc] ? now - ui.knob_at[enc] : 0xFFFFFFFFu;
    ui.knob_at[enc] = now;
    mult = ago >= 120u ? 1 : ago >= 60u ? 2 : 4;
    e *= mult;
    if (e > 48) e = 48;
    else if (e < -48) e = -48;
    return e;
}

static void edit_loop(int32_t enc, int32_t d)
{
    uint32_t c = (uint32_t)(enc - EN_K1), lp, ms, hz;
    char a[4], b[32], n[12];
    if (c >= NIMB_CH) return;
    lp = (uint32_t)clamp((int32_t)loop_get(c) + d,
                         (int32_t)NIMB_LOOP_MIN, (int32_t)NIMB_LOOP_LIMIT);
    set.loop[c] = (uint16_t)lp;
    settings_apply();
    ms = (lp * 1000u + NIMB_RATE / 2u) / NIMB_RATE;
    hz = (NIMB_RATE + lp / 2u) / lp;
    ch_text(c, a);
    b[0] = 0;
    int_text((int32_t)lp, n); putn(b, n, 20); putn(b, "SMP ", 20);
    int_text((int32_t)ms, n); putn(b, n, 20); putn(b, "MS ", 20);
    int_text((int32_t)hz, n); putn(b, n, 32); putn(b, "HZ", 32);
    if (lp >= NIMB_LOOP_LIMIT) putn(b, " FREEZE", 32);
    app_say(a, b);
}

static void edit_drift(int32_t enc, int32_t d)
{
    char b[16];
    if (enc < EN_K1 || enc > EN_K4) return;
    if (enc == EN_K1) {
        set.drift_depth = (uint8_t)clamp((int32_t)set.drift_depth + d, 0, 100);
        int_text(set.drift_depth, b);
        app_say("DEPTH", b);
    } else if (enc == EN_K2) {
        uint32_t r = (uint32_t)clamp((int32_t)set.drift_rate + d, 0, (int32_t)NIMB_DRIFT_RATES_N - 1);
        set.drift_rate = (uint8_t)r;
        drift_rate_text(r, b);
        if (r >= 7u) { text_cat(b, " "); text_cat(b, "AC"); }
        app_say("DRIFT RATE", b);
    } else if (enc == EN_K3) {
        set.unit_noise = (uint8_t)clamp((int32_t)set.unit_noise + d, 0, 100);
        int_text(set.unit_noise, b);
        app_say("UNIT NOISE", b);
    } else {
        set.os_enable ^= 1u;
        app_say("2X", set.os_enable ? "ON" : "OFF");
    }
    settings_apply();
}

static void change_param(int32_t enc, int32_t d)
{
    int32_t i = enc - EN_K1;
    int8_t *p;
    if (i < 0 || i > 3) return;
    if (ui.page == PAGE_LOOP) { edit_loop(enc, d); return; }
    if (ui.page == PAGE_DRIFT) { edit_drift(enc, d); return; }
    if (ui.page == PAGE_USER || ui.page == PAGE_CATALOG) return;   /* not edited here */
    /* PAGE_MIXER and PAGE_HOME are mixer-controls only: K1..K4 fall through
     * to the CORE/OUTPUT banks below.  There is deliberately no send block
     * here (each strip is isolated; the matrix is post-loop monitoring). */

    if (ui.page == PAGE_FX || (ui.bank == BANK_FX && ui.page != PAGE_HOME && ui.page != PAGE_MIXER)) {
        uint32_t type = set.ch[ui.ch].fxtype[ui.slot];
        uint32_t abs;
        ui.focus = (uint8_t)i;                /* the EFFECT page shows this control */
        abs = nimb_fx_param_index(type, (uint32_t)i + ui.fxpage * 4u);
        if (abs >= NIMB_FX_PARAMS) return;    /* an empty page 2 does nothing */
        p = &set.ch[ui.ch].fxparam[ui.slot][abs];
        if (param_is_switch((uint8_t)type, abs)) {
            int32_t v = *p > 0 ? 0 : 1;       /* one state per action */
            if (type == NIMB_FX_MUTRON3 && abs == 0u) {
                v = *p < 0 ? 1 : *p > 0 ? -1 : 0;   /* BP -> HP -> LP -> BP */
            }
            *p = (int8_t)v;
        } else {
            *p = (int8_t)clamp((int32_t)*p + d, -127, 127);
        }
        settings_apply();
        {
            char b[8];
            int_text(*p, b);
            app_say(nimb_fx_param_name(type, abs),
                    param_value(type, abs, *p, b));
        }
        return;
    }

    if (ui.bank == BANK_OUTPUT) {
        /* OUTPUT page (long EDIT from CORE): GAIN / PAN / LOOP / MUTE. */
        char b[12];
        ui.focus = (uint8_t)i;
        if (i == 0) {
            set.ch[ui.ch].gain = (int8_t)clamp((int32_t)set.ch[ui.ch].gain + d, -120, 120);
            int_text(set.ch[ui.ch].gain, b);
            app_say("GAIN", b);
        } else if (i == 1) {
            set.ch[ui.ch].pan = (int8_t)clamp((int32_t)set.ch[ui.ch].pan + d, -127, 127);
            int_text(set.ch[ui.ch].pan, b);
            app_say("PAN", b);
        } else if (i == 2) {
            uint32_t lp = (uint32_t)clamp((int32_t)loop_get((uint32_t)ui.ch) + d,
                                         (int32_t)NIMB_LOOP_MIN, (int32_t)NIMB_LOOP_LIMIT);
            set.loop[ui.ch] = (uint16_t)lp;
            int_text((int32_t)lp, b);
            app_say("LOOP TIME", b);
        } else {
            uint8_t want = d > 0 ? 1u : 0u;   /* CW mutes, CCW unmutes: turning
                                                * to a state sticks, instead of
                                                * toggling once per detent */
            if (want != set.ch[ui.ch].mute) {
                set.ch[ui.ch].mute = want;
                app_say("MUTE", want ? "MUTED" : "LIVE");
            }
        }
        settings_apply();
        return;
    }

    /* BANK_CORE: the three fixed EQ bands and channel volume (LOW/MID/HIGH/VOL). */
    ui.focus = (uint8_t)i;
    if (i == 3) {
        char b[8];
        set.ch[ui.ch].out = (int8_t)clamp((int32_t)set.ch[ui.ch].out + d, -120, 120);
        int_text(set.ch[ui.ch].out, b);
        settings_apply();
        app_say("VOL", b);
        return;
    }
    p = i == 0 ? &set.ch[ui.ch].low : i == 1 ? &set.ch[ui.ch].mid : &set.ch[ui.ch].high;
    *p = (int8_t)clamp((int32_t)*p + d, -120, 120);
    settings_apply();
    {
        char b[8];
        int_text(*p, b);
        app_say(i == 0 ? "LOW" : i == 1 ? "MID" : "HIGH", b);
    }
}

static void toggle_mute(uint32_t c)
{
    char a[4];
    if (c >= NIMB_CH) return;
    set.ch[c].mute ^= 1u;
    nimb_engine_apply(&set);
    set_dirty = 1;
    ui.redraw = 1;
    ch_text(c, a);
    app_say(a, set.ch[c].mute ? "MUTED" : "LIVE");
}

/* ------------------------------------------------------------- randomizer --- */

/* A short ENV press randomises only the visible page.  The generator is RAM
 * only: a new seed is mixed in from the clock and the current selection, and
 * no flash object is written until an explicit SAVE. */
static uint32_t rnd_next(void)
{
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return rnd_state;
}

static uint32_t rnd_between(uint32_t lo, uint32_t hi)
{
    if (hi <= lo) return lo;
    return lo + (rnd_next() % (hi - lo + 1u));
}

static int8_t rnd_i8(int32_t lo, int32_t hi)
{
    return (int8_t)(lo + (int32_t)rnd_between(0u, (uint32_t)(hi - lo)));
}

static uint16_t rnd_loop(void)
{
    static const uint16_t safe[] = {743u, 1087u, 1409u, 1777u, 2111u, 2521u, 2971u};
    return safe[rnd_between(0u, (uint32_t)(sizeof safe / sizeof safe[0]) - 1u)];
}

static uint32_t selected_ch(void)
{
    if (ui.ch < 0) return 0u;
    return (uint32_t)ui.ch < NIMB_CH ? (uint32_t)ui.ch : 0u;
}

static void randomize_core(uint32_t c)
{
    set.ch[c].gain = rnd_i8(20, 120);
    set.ch[c].low  = rnd_i8(-100, 100);
    set.ch[c].mid  = rnd_i8(-100, 100);
    set.ch[c].high = rnd_i8(-100, 100);
}

static void randomize_out(uint32_t c)
{
    set.ch[c].out = rnd_i8(-50, 100);
    set.ch[c].pan = rnd_i8(-100, 100);
}

static void randomize_matrix_row(uint32_t c)
{
    uint32_t i;
    for (i = 0; i < NIMB_CH; i++)
        set.matrix[c][i] = rnd_i8(-90, 90);
    /* Keep at least one deliberate send on every randomised row. */
    set.matrix[c][rnd_between(0u, NIMB_CH - 1u)] = rnd_i8(24, 90);
}

static uint8_t random_fx_type(void)
{
    uint8_t t = NIMB_FX_CLEAN;
    uint32_t i, guard = 0;
    do {
        i = rnd_between(0u, NIMB_FX_ACTIVE_N - 1u);
        t = NIMB_FX_ORDER[i];
    } while (t == NIMB_FX_NONE && ++guard < 8u);
    return t == NIMB_FX_NONE ? NIMB_FX_CLEAN : t;
}

static int8_t random_param(uint8_t type, uint32_t abs, int8_t old)
{
    (void)old;
    if (!param_is_switch(type, abs)) return rnd_i8(-110, 110);
    if (type == NIMB_FX_MUTRON3 && abs == 0u) return (int8_t)rnd_between(0u, 2u) - 1;
    return (int8_t)rnd_between(0u, 1u);
}

static void randomize_fx_params(uint8_t type, int8_t p[NIMB_FX_PARAMS], uint32_t page)
{
    uint32_t i, abs;
    for (i = 0; i < 4u; i++) {
        abs = nimb_fx_param_index(type, i + page * 4u);
        if (abs >= NIMB_FX_PARAMS) continue;   /* NO-OP controls stay untouched */
        p[abs] = random_param(type, abs, p[abs]);
    }
}

static void randomize_fx_insert(uint32_t c, uint32_t s, uint32_t page)
{
    uint8_t type = random_fx_type();
    set.ch[c].fxtype[s] = type;
    nimb_fx_defaults(type, set.ch[c].fxparam[s]);
    randomize_fx_params(type, set.ch[c].fxparam[s], page);
    /* A newly chosen insert always opens its first four controls. */
    ui.fxpage = 0u;
}

static void randomize_drift(void)
{
    set.drift_depth = (uint8_t)rnd_between(0u, 70u);
    set.drift_rate = (uint8_t)rnd_between(0u, NIMB_DRIFT_RATES_N - 1u);
    set.drift_mode = (uint8_t)rnd_between(0u, NIMB_DRIFT_OU);
    set.unit_noise = (uint8_t)rnd_between(0u, 60u);
    set.os_enable = (uint8_t)rnd_between(0u, 1u);
}

static void ensure_one_live(uint32_t first, uint32_t last)
{
    uint32_t c;
    for (c = first; c <= last; c++)
        if (!set.ch[c].mute) return;
    set.ch[first].mute = 0u;
}

/* Keep a non-bypassed real insert on every live channel.  A visible FX
 * randomisation leaves bypass flags alone; the whole-board actions may clear
 * one flag so a muted/bypassed patch cannot be randomised into silence. */
static void ensure_one_fx(uint32_t c)
{
    uint32_t s;
    for (s = 0u; s < NIMB_SLOTS; s++)
        if (!set.ch[c].bypass[s] && set.ch[c].fxtype[s] != NIMB_FX_NONE) return;
    for (s = 0u; s < NIMB_SLOTS; s++) {
        if (set.ch[c].fxtype[s] != NIMB_FX_NONE && !set.ch[c].bypass[s]) continue;
        {
            uint8_t type = random_fx_type();
            set.ch[c].fxtype[s] = type;
            nimb_fx_defaults(type, set.ch[c].fxparam[s]);
            set.ch[c].bypass[s] = 0u;
            return;
        }
    }
}

static void randomize_live_board(uint32_t all_channels)
{
    uint32_t c, first = all_channels ? 0u : selected_ch();
    uint32_t last = all_channels ? NIMB_CH - 1u : first;
    for (c = first; c <= last; c++) {
        randomize_core(c);
        randomize_out(c);
        set.ch[c].mute = (uint8_t)rnd_between(0u, 1u);
        set.loop[c] = rnd_loop();
        randomize_fx_insert(c, (uint32_t)ui.slot, 0u);
        randomize_matrix_row(c);
        ensure_one_fx(c);
    }
    ensure_one_live(first, last);
}

static void randomize_active_page(void)
{
    uint32_t c = selected_ch(), i;
    char detail[8];

    rnd_state ^= plat_ms() ^ ((uint32_t)(ui.ch + 1) << 8) ^
                 ((uint32_t)ui.slot << 4) ^ ((uint32_t)ui.page << 12) ^
                 ((uint32_t)ui.bank << 16) ^ 0x9E3779B9u;
    if (!rnd_state) rnd_state = 0x5A17C0DEu;

    if (ui.page == PAGE_HOME || ui.page == PAGE_FX) {
        if (ui.bank == BANK_CORE) {
            randomize_core(c);
            detail[0] = 0; putn(detail, BANK_NAME[ui.bank], 8);
        } else if (ui.bank == BANK_FX) {
            uint32_t page = ui.fxpage ? 1u : 0u;
            /* An empty page 2 still picks a real type and defaults; its four
             * positions are NO-OP, so randomize_fx_params() skips them. */
            randomize_fx_insert(c, (uint32_t)ui.slot, page);
            detail[0] = 0; putn(detail, "FX P", 8);
            putn(detail, page ? "2" : "1", 8);
        } else {
            randomize_out(c);
            set.loop[c] = rnd_loop();
            set.drift_depth = (uint8_t)rnd_between(0u, 70u);
            detail[0] = 0; putn(detail, BANK_NAME[ui.bank], 8);
        }
    } else if (ui.page == PAGE_LOOP) {
        for (i = 0; i < NIMB_CH; i++) set.loop[i] = rnd_loop();
        detail[0] = 0; putn(detail, PAGE_NAME[ui.page], 8);
    } else if (ui.page == PAGE_DRIFT) {
        randomize_drift();
        detail[0] = 0; putn(detail, PAGE_NAME[ui.page], 8);
    } else if (ui.page == PAGE_MIXER) {
        /* Mixer page randomises mixer controls only: no sends are touched. */
        for (i = 0; i < NIMB_CH; i++) {
            randomize_core(i);
            randomize_out(i);
            set.ch[i].mute = (uint8_t)rnd_between(0u, 1u);
            ensure_one_fx(i);
        }
        ensure_one_live(0u, NIMB_CH - 1u);
        detail[0] = 0; putn(detail, "MIXER", 8);
    } else if (ui.page == PAGE_CORE) {
        set.ch[c].low = rnd_i8(-100, 100);
        set.ch[c].mid = rnd_i8(-100, 100);
        set.ch[c].high = rnd_i8(-100, 100);
        set.ch[c].out = rnd_i8(-50, 100);
        detail[0] = 0; putn(detail, PAGE_NAME[ui.page], 8);
    } else if (ui.page == PAGE_OUTPUT) {
        set.ch[c].gain = rnd_i8(20, 120);
        set.ch[c].pan = rnd_i8(-100, 100);
        set.loop[c] = rnd_loop();
        detail[0] = 0; putn(detail, PAGE_NAME[ui.page], 8);
    } else if (ui.page == PAGE_CATALOG) {
        ui.cat = (int32_t)rnd_between(0u, (uint32_t)NIMB_FX_ACTIVE_N - 1u);
        ui.redraw = 1;
        detail[0] = 0; putn(detail, PAGE_NAME[ui.page], 8);
    } else {
        randomize_live_board(1u);            /* USER: live patch only */
        detail[0] = 0; putn(detail, "USER LIVE", 8);
    }
    settings_apply();
    app_say("RANDOM", detail);
}

static void input(void)
{
    uint32_t now = plat_ms(), keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        int w = row_index(WHITE_KEY, NWHITE, k);
        int b = row_index(BLACK_KEY, NBLACK, k);
        if ((keys & bit) && !(ui.keys & bit)) {
            ui.vel[k] = (uint8_t)touch_vel(k);
            ui.prs[k] = 0;
            ui.key_t[k] = now;
            ui.last_key = (int32_t)k;
            /* A black key is an immediate mixer-bank switch.  A white key's
             * action waits for release so a long hold can mean bypass. */
            if (b >= 0) mixer_key((uint32_t)b);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            if (w >= 0 && ui.key_t[k]) {
                uint32_t wkey = (uint32_t)w;
                uint32_t c = wkey / NIMB_SLOTS, s = wkey % NIMB_SLOTS;
                if (now - ui.key_t[k] >= 600u) toggle_insert(c, s);
                else open_insert(c, s);
            }
            ui.key_t[k] = 0;
            ui.prs[k] = 0;
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {
            ui.prs[k] = touch_pressure(k);
            ui.redraw = 1;
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) {
            if (k == B_EDIT) {
                ui.edit_t = now;                /* bypass, bank swap, or USER load on release */
                ui.edit_held = 1;
            } else if (k == B_SAVE) {
                ui.save_t = now;
                ui.save_held = 1;
            } else if (k == B_HOME) {
                ui.home_t = now;
                ui.home_held = 1;
            } else if (k == B_ENV) {
                ui.rnd_t = now;         /* short: random page, long: slot -1 */
                ui.rnd_held = 1;
            } else if (k == B_SEL) {
                change_ch(-1);              /* SEL = previous channel everywhere */
            } else if (k == B_LFO) {
                change_ch(1);               /* LFO = next channel everywhere */
            }
            else if (k == B_FX) {
                if (ui.page == PAGE_CATALOG) catalog_assign();
                else open_catalog();
            }
            else if (k == B_GLO) toggle_mute((uint32_t)ui.ch);
            else if (k == B_PLAY) {
                ui.page = ui.page == PAGE_LOOP ? PAGE_HOME : PAGE_LOOP;
                ui.redraw = 1;
                app_say(PAGE_NAME[ui.page], "");
            } else if (k == B_SEQ) {
                ui.page = ui.page == PAGE_DRIFT ? PAGE_HOME : PAGE_DRIFT;
                ui.redraw = 1;
                app_say(PAGE_NAME[ui.page], "");
            } else if (k == B_ARP) {
                nimb_engine_tap(plat_ms());
                {
                    uint32_t centi = nimb_engine_bpm();
                    char b[16];
                    set.bpm = (uint16_t)(centi / 100u);
                    set.rsv[0] = (uint8_t)(centi % 100u);
                    set_dirty = 1;
                    /* Announce the tapped rate as a frequency in Hz
                     * (centi-BPM * 1e6 / 60000, shown as micro-Hz with
                     * trailing zeros trimmed; >= 1 Hz keeps 3 decimals). */
                    {
                        uint32_t uhz = (centi * 500u + 1u) / 3u;
                        uint32_t whole = uhz / 1000000u;
                        uint32_t rem = uhz % 1000000u;
                        char fd[8];
                        int32_t fi;
                        int_text((int32_t)whole, b);
                        text_cat(b, ".");
                        for (fi = 5; fi >= 0; fi--) { fd[fi] = (char)('0' + (rem % 10u)); rem /= 10u; }
                        fd[6] = 0;
                        fi = whole >= 1u ? 2 : 5;
                        while (fi > 0 && fd[fi] == '0') fi--;
                        fd[fi + 1] = 0;
                        text_cat(b, fd);
                        text_cat(b, " HZ");
                    }
                    app_say("TEMPO", b);
                }
            } else if (k == B_REC) {
                ui.rec_t = now;             /* short press: panic mute; long: unmute all */
                ui.rec_held = 1;
            } else if (k == B_OCTDN) {
                ui.page = PAGE_FX;
                ui.bank = BANK_FX;
                ui.focus = 0;
                ui.pmode = 1u;
                ui.fxpage = 0u;
                ui.redraw = 1;
                app_say("PAGE", "1");
            } else if (k == B_OCTUP) {
                ui.page = PAGE_FX;
                ui.bank = BANK_FX;
                ui.focus = 0;
                ui.pmode = 1u;
                ui.fxpage = 1u;
                ui.redraw = 1;
                if (nimb_fx_param_count(set.ch[ui.ch].fxtype[ui.slot]) <= 4u)
                    app_say("PAGE", "2 EMPTY");
                else
                    app_say("PAGE", "2");
            } else app_say("BUTTON", BTN_NAME[k]);
        } else if (!(btn & bit) && (ui.btn & bit)) {
            if (k == B_EDIT && ui.edit_held) {
                ui.edit_held = 0;
                if (ui.page == PAGE_USER) {
                    user_recall_selected();
                } else if (ui.page == PAGE_CATALOG) {
                    if (now - ui.edit_t < 600u) catalog_assign();
                } else if (now - ui.edit_t >= 600u) {
                    if (ui.page == PAGE_CORE || ui.page == PAGE_OUTPUT) {
                        /* dedicated pages: long EDIT swaps CORE <-> OUTPUT page */
                        ui.page = ui.page == PAGE_CORE ? PAGE_OUTPUT : PAGE_CORE;
                        set_bank(ui.page == PAGE_OUTPUT ? BANK_OUTPUT : BANK_CORE);
                        ui.redraw = 1;
                        app_say(PAGE_NAME[ui.page], "");
                    } else if (ui.page == PAGE_HOME || ui.page == PAGE_MIXER) {
                        /* mixer pages: toggle CORE <-> OUTPUT only (no sends) */
                        set_bank(ui.bank == BANK_CORE ? BANK_OUTPUT : BANK_CORE);
                    } else {
                        set_bank(ui.bank == BANK_FX ? BANK_CORE : BANK_FX);
                        app_say("PARAM", ui.pmode ?
                            nimb_fx_speech_name(set.ch[ui.ch].fxtype[ui.slot]) : "OFF");
                    }
                } else {
                    set.ch[ui.ch].bypass[ui.slot] ^= 1u;
                    settings_apply();
                    app_say(set.ch[ui.ch].bypass[ui.slot] ? "BYPASS" : "INSERT",
                            nimb_fx_speech_name(set.ch[ui.ch].fxtype[ui.slot]));
                }
            } else if (k == B_HOME && ui.home_held) {
                ui.home_held = 0;
                if (now - ui.home_t >= 600u) {
                    settings_defaults();
                    settings_apply();
                    nimb_engine_reset();
                    app_say("RESET", "");
                } else {
                    /* HOME returns to the vertical mixer home screen; pressing
                     * HOME again there opens the detailed MIXER page.  Either
                     * way the bank becomes a mixer bank (never FX). */
                    ui.page = ui.page == PAGE_HOME ? PAGE_MIXER : PAGE_HOME;
                    if (ui.bank == BANK_FX || ui.bank == BANK_MATRIX) { ui.bank = BANK_CORE; ui.pmode = 0u; }
                    ui.redraw = 1;
                    app_say(PAGE_NAME[ui.page], "");
                }
            } else if (k == B_SAVE && ui.save_held) {
                ui.save_held = 0;
                if (ui.page == PAGE_USER) {
                    char b[2];
                    b[0] = (char)('1' + ui.ch);
                    b[1] = 0;
                    if (now - ui.save_t >= 600u) {
                        app_say("SAVE TO SLOT", b);   /* still choosing: nothing written yet */
                    } else {
                        user_commit_selected();
                        settings_save();
                        app_say("SAVED SLOT", b);
                    }
                } else if (now - ui.save_t >= 600u) {
                    /* Long SAVE only opens the four USER slots: turn SELECT
                     * to pick one, then a short SAVE writes the preset. */
                    char b[2];
                    b[0] = (char)('1' + ui.ch);
                    b[1] = 0;
                    ui.page = PAGE_USER;
                    ui.redraw = 1;
                    app_say("SAVE TO SLOT", b);
                } else {
                    user_commit_selected();
                }
            } else if (k == B_ENV && ui.rnd_held) {
                ui.rnd_held = 0;
                if (now - ui.rnd_t >= 600u) change_slot(-1);
                else randomize_active_page();
            } else if (k == B_REC && ui.rec_held) {
                uint32_t c;
                ui.rec_held = 0;
                if (now - ui.rec_t >= 600u) {
                    for (c = 0; c < NIMB_CH; c++) set.ch[c].mute = 0;
                    ui.panic = 0;
                    settings_apply();
                    app_say("PANIC", "OFF");
                } else {
                    for (c = 0; c < NIMB_CH; c++) set.ch[c].mute = 1;
                    ui.panic = 1;
                    settings_apply();
                    app_say("PANIC", "ON");
                }
            }
        }
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0) continue;
        ui.turns[k] += e;
        ui.turned_at[k] = now;
        ui.redraw = 1;
        /* On the EFFECT page: SELECT = insert slot, ALGO = jump effect
         * family, PRESET = step effects in catalogue order.  On the mixer
         * views those knobs work the selected channel instead:
         * SELECT = channel, ALGO = pan, PRESET = gain (in).  On the USER
         * page SELECT walks preset slots; ALGO/PRESET stay idle there,
         * as do all three on LOOP/DRIFT/CORE/OUTPUT (K1..K4 own those pages).
         * On the CATALOG page SELECT/PRESET step effects and ALGO jumps
         * family; K1..K4 stay idle there. */
        if (ui.page == PAGE_CATALOG && k == EN_SELECT) catalog_step(e);
        else if (ui.page == PAGE_CATALOG && k == EN_PRESET) catalog_step(e);
        else if (ui.page == PAGE_CATALOG && k == EN_ALGO) catalog_family_jump(e);
        else if (k == EN_SELECT) {
            if (ui.page == PAGE_HOME || ui.page == PAGE_MIXER) change_ch(e);
            else if (ui.page == PAGE_USER) select_preset_slot(e);
            else if (ui.page == PAGE_FX) change_slot(e);
        } else if (k == EN_ALGO) {
            if (ui.page == PAGE_HOME || ui.page == PAGE_MIXER) {
                char b[8];
                set.ch[ui.ch].pan = (int8_t)clamp((int32_t)set.ch[ui.ch].pan + knob_step((int32_t)k, e), -127, 127);
                settings_apply();
                int_text(set.ch[ui.ch].pan, b);
                app_say("PAN", b);
            } else if (ui.page == PAGE_FX) change_fx_family(e);
        } else if (k == EN_PRESET) {
            if (ui.page == PAGE_HOME || ui.page == PAGE_MIXER) {
                char b[8];
                set.ch[ui.ch].gain = (int8_t)clamp((int32_t)set.ch[ui.ch].gain + knob_step((int32_t)k, e), -120, 120);
                settings_apply();
                int_text(set.ch[ui.ch].gain, b);
                app_say("GAIN", b);
            } else if (ui.page == PAGE_FX) change_fx(e);
        } else change_param((int32_t)k, knob_step((int32_t)k, e));
    }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u) | (ui.panic ? 1u << B_REC : 0u), keys);
}

void app_input_only(void) { input(); }

/* ------------------------------------------------------------------- draw --- */

static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, h, c);
}

static void fill_bar(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t pct, uint16_t c)
{
    if (pct > 100u) pct = 100u;
    box(x, y, w, h, NIMB_C_LINE);
    box(x, y, (w * (int32_t)pct + 50) / 100, h, c);
}

static void strip_frame(uint32_t r, uint8_t selected)
{
    (void)r;
    if (selected) {
        cv_rect(0, 0, 240, 1, NIMB_C_SEL);
        cv_rect(0, 59, 240, 1, NIMB_C_SEL);
        cv_rect(0, 0, 1, 60, NIMB_C_SEL);
        cv_rect(239, 0, 1, 60, NIMB_C_SEL);
    } else {
        cv_rect(0, 59, 240, 1, NIMB_C_LINE);
    }
}

/* Full-screen drawing helpers for the vertical mixer home screen.  The
 * platform still blits four 240x60 slices; draw_y0 is the current slice's
 * global Y offset, so rects/text are placed in 240x240 coordinates and
 * clipped to the slice being drawn. */
static uint32_t draw_y0;
static void greect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t y1 = y < (int32_t)draw_y0 ? (int32_t)draw_y0 : y;
    int32_t y2 = y + h > (int32_t)(draw_y0 + 60u) ? (int32_t)(draw_y0 + 60u) : y + h;
    if (y2 > y1 && w > 0) cv_rect(x, y1 - (int32_t)draw_y0, w, (uint32_t)(y2 - y1), c);
}
#define GTEXT(gx, gy, gfont, gs, gc) do { \
    if ((gy) >= (int32_t)draw_y0 && (gy) < (int32_t)(draw_y0 + 60u)) \
        cv_text((gx), (gy) - (int32_t)draw_y0, &gfont, (gs), (gc)); \
} while (0)
/* Like GTEXT but also draws in the neighbouring slice when the glyph run
 * crosses a slice boundary (local Y may be negative there). */
#define GTEXTX(gx, gy, gfont, gs, gc) do { \
    if ((gy) < (int32_t)(draw_y0 + 60u) && (gy) + 32 >= (int32_t)draw_y0) \
        cv_text((gx), (gy) - (int32_t)draw_y0, &gfont, (gs), (gc)); \
} while (0)

/* The engine's three growth states become a single, calm level meter. */
static uint32_t growth_pct(uint32_t c)
{
    uint32_t g;
    if (set.ch[c].mute) return 0u;
    g = nimb_engine_growth(c);
    return g == 2u ? 100u : g == 1u ? 64u : 24u;
}

/* Readable strip layout (top to bottom): context header in FONT_T, one
 * value line in FONT_S, K1-K4 (or slot) labels in FONT_T, then the control
 * graphic.  The screen reader still speaks full sentences; the LCD now
 * names the page, bank, selected control and value so the board can be
 * played by eye as well as by ear. */
static void cat_bounded(char *d, const char *s, uint32_t max)
{
    uint32_t n = 0;
    while (d[n] && n < max) n++;
    while (*s && n < max) d[n++] = *s++;
    d[n] = 0;
}

static void head_line(const char *s, uint16_t ink)
{
    char b[40];
    b[0] = 0;
    cat_bounded(b, s, 37);
    cv_text(8, 2, &FONT_T, b, ink);
}

static void draw_value_line(const char *normal, uint32_t now, uint16_t ink)
{
    char b[40];
    b[0] = 0;
    if (now < ui.msg_until) {
        cat_bounded(b, ui.msg[0], 37);
        if (ui.msg[1][0]) {
            cat_bounded(b, " ", 37);
            cat_bounded(b, ui.msg[1], 37);
        }
        cv_text(8, 15, &FONT_S, b, NIMB_C_SEL);
    } else {
        cat_bounded(b, normal, 37);
        cv_text(8, 15, &FONT_S, b, ink);
    }
}

static void draw_knob_labels(const char *const labels[4], uint32_t now, int32_t active)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        int32_t x = 8 + (int32_t)i * 56;
        uint16_t ink = NIMB_C_LABEL;
        if (ui.turned_at[EN_K1 + i] && now - ui.turned_at[EN_K1 + i] < 400u)
            ink = NIMB_C_SEL;
        if (labels[i] && labels[i][0]) cv_text(x, 32, &FONT_T, labels[i], ink);
        if ((int32_t)i == active) cv_rect(x, 45, 54, 1, NIMB_C_SEL);
    }
}

static void draw_level(uint32_t c, uint8_t selected)
{
    uint32_t pct = growth_pct(c);
    box(236, 3, 3, 52, NIMB_C_LINE);
    if (pct) {
        uint32_t h = 52u * pct / 100u;
        cv_rect(236, 3 + (52u - h), 3, (int32_t)h,
                selected ? NIMB_C_SEL : NIMB_C_VALUE);
    }
}

/* HOME: vertical four-channel mixer, hardware-style.  Each column is one
 * channel: PAN knob, LOW/MID/HIGH EQ knobs, VOL vertical fader + level.
 * Drawn in full-screen coordinates and clipped per 240x60 slice. */
static void draw_mixer_slice(uint32_t sl, uint32_t now)
{
    char kb[40];
    uint32_t c;
    (void)sl;
    if (draw_y0 == 0u) {
        char bankstr[16];
        str_cpy0(bankstr, BANK_NAME[ui.bank]);
        GTEXT(8, 2, FONT_T, "NIMB-101 MIXER", NIMB_C_VALUE);
        GTEXT(232 - text_w(&FONT_T, bankstr), 2, FONT_T, bankstr, NIMB_C_SEL);
        if (now < ui.msg_until) {
            char b[40];
            b[0] = 0;
            cat_bounded(b, ui.msg[0], 37);
            if (ui.msg[1][0]) {
                cat_bounded(b, " ", 37);
                cat_bounded(b, ui.msg[1], 37);
            }
            GTEXT(8, 15, FONT_T, b, NIMB_C_SEL);
        } else {
            kb[0] = 0;
            /* On the home screen the bank is only ever CORE or OUTPUT
             * (set_bank_msg converts FX/MATRIX there), so the kb line has
             * exactly these two forms. */
            if (ui.bank == BANK_OUTPUT) {
                str_cpy0(kb, "K1 GAIN K2 PAN K3 LOOP K4 MUTE");
            } else {
                str_cpy0(kb, "K1 LOW K2 MID K3 HIGH K4 VOL");
            }
            GTEXT(8, 15, FONT_T, kb, NIMB_C_LABEL);
        }
        if (set_dirty) greect(236, 28, 3, 3, NIMB_C_SEL);
    }

    for (c = 0; c < NIMB_CH; c++) {
        int32_t x0 = (int32_t)c * 60;
        uint8_t sel = (int32_t)c == ui.ch;
        uint16_t ink = set.ch[c].mute ? NIMB_C_LABEL : NIMB_C_VALUE;
        char chb[4];
        int32_t off, pct, cy, fh;
        static const char *const eqlab[3] = {"LOW", "MID", "HI"};
        static const int32_t eqy[3] = {76, 104, 132};
        int32_t eqv[3];
        uint32_t i;
        eqv[0] = set.ch[c].low;
        eqv[1] = set.ch[c].mid;
        eqv[2] = set.ch[c].high;

        if (sel) {
            greect(x0, 28, 60, 1, NIMB_C_SEL);
            greect(x0, 239, 60, 1, NIMB_C_SEL);
            greect(x0, 28, 1, 212, NIMB_C_SEL);
            greect(x0 + 59, 28, 1, 212, NIMB_C_SEL);
        } else if (c) {
            greect(x0, 28, 1, 212, NIMB_C_LINE);
        }

        chb[0] = 'C'; chb[1] = 'H'; chb[2] = (char)('1' + (int32_t)c); chb[3] = 0;
        GTEXT(x0 + 6, 30, FONT_S, chb, sel ? NIMB_C_SEL : ink);
        if (set.ch[c].mute) {
            GTEXT(x0 + 34, 34, FONT_T, "MUTE", NIMB_C_LABEL);
        } else {
            /* Slot-state squares for this channel: filled bright = effect
             * active, grey = bypassed, absent = NONE.  The selected slot
             * of the selected channel is magenta. */
            uint32_t s;
            for (s = 0; s < NIMB_SLOTS; s++) {
                uint8_t st = set.ch[c].fxtype[s];
                if (st == NIMB_FX_NONE) continue;
                greect(x0 + 33 + (int32_t)s * 6, 38, 5, 5,
                       set.ch[c].bypass[s] ? NIMB_C_BYP :
                       (sel && (int32_t)s == ui.slot) ? NIMB_C_SEL : ink);
            }
        }

        GTEXT(x0 + 4, 48, FONT_T, "PAN", NIMB_C_LABEL);
        greect(x0 + 24, 48, 28, 24, NIMB_C_WELL);
        greect(x0 + 24, 48, 28, 1, NIMB_C_LINE);
        greect(x0 + 24, 71, 28, 1, NIMB_C_LINE);
        off = ((int32_t)set.ch[c].pan + 127) * 16 / 254 - 8;
        greect(x0 + 36 + off, 52, 4, 8, sel ? NIMB_C_SEL : ink);

        for (i = 0; i < 3u; i++) {
            int32_t ky = eqy[i];
            GTEXT(x0 + 3, ky + 4, FONT_T, eqlab[i], NIMB_C_LABEL);
            greect(x0 + 26, ky, 26, 24, NIMB_C_WELL);
            greect(x0 + 26, ky, 26, 1, NIMB_C_LINE);
            greect(x0 + 26, ky + 23, 26, 1, NIMB_C_LINE);
            off = ((eqv[i] + 120) * 16) / 240 - 8;
            greect(x0 + 37 + off, ky + 3, 4, 9, sel ? NIMB_C_SEL : ink);
        }

        GTEXT(x0 + 4, 164, FONT_T, "VOL", NIMB_C_LABEL);
        greect(x0 + 28, 178, 4, 54, NIMB_C_LINE);
        greect(x0 + 24, 204, 12, 1, NIMB_C_LABEL);
        pct = ((int32_t)set.ch[c].out + 120) * 100 / 240;
        cy = 232 - 10 - (44 * pct) / 100;
        greect(x0 + 20, cy, 20, 10, sel ? NIMB_C_SEL : ink);
        fh = (int32_t)(54u * growth_pct(c) / 100u);
        greect(x0 + 46, 178, 4, 54, NIMB_C_LINE);
        if (fh > 0) greect(x0 + 46, 232 - fh, 4, fh, sel ? NIMB_C_SEL : ink);
    }
}

/* LOOP: channel + LOOP LENGTH header, samples/ms/Hz value, K labels. */
static void draw_loop_strip(uint32_t c, uint32_t now)
{
    char big[32], n[12], hdr[40];
    uint32_t lp = loop_get(c);
    uint32_t ms = (lp * 1000u + NIMB_RATE / 2u) / NIMB_RATE;
    uint32_t hz = (NIMB_RATE + lp / 2u) / lp;
    uint32_t pct = ((lp - NIMB_LOOP_MIN) * 100u) / (NIMB_LOOP_LIMIT - NIMB_LOOP_MIN);
    uint8_t sel = (int32_t)c == ui.ch;
    uint16_t ink = sel ? NIMB_C_SEL : NIMB_C_VALUE;
    static const char *const labs[4] = {"K1 CH1", "K2 CH2", "K3 CH3", "K4 CH4"};

    strip_frame(c, sel);
    hdr[0] = 0;
    ch_text(c, hdr);
    text_cat(hdr, " LOOP LENGTH");
    head_line(hdr, sel ? NIMB_C_SEL : NIMB_C_LABEL);

    big[0] = 0;
    int_text((int32_t)lp, big);
    text_cat(big, " SMP ");
    int_text((int32_t)ms, n); text_cat(big, n);
    text_cat(big, "MS ");
    int_text((int32_t)hz, n); text_cat(big, n);
    text_cat(big, "HZ");
    if (lp >= NIMB_LOOP_LIMIT) text_cat(big, " FREEZE");
    draw_value_line(big, now, ink);

    draw_knob_labels(labs, now, (int32_t)c);
    fill_bar(8, 44, 224, 13, pct, ink);
    draw_level(c, sel);
}

/* DRIFT: four labelled parameter rows (not channels): depth, rate,
 * unit noise, 2x clippers.  Each row names its own K knob. */
static void draw_drift_strip(uint32_t r, uint32_t now)
{
    char val[16];
    uint32_t pct = 0;
    uint16_t ink = NIMB_C_VALUE;
    static const char *const rowname[4] = {"DRIFT DEPTH", "DRIFT RATE", "UNIT NOISE", "2X CLIPPERS"};
    static const char *const rowknob[4] = {"K1 DEPTH", "K2 RATE", "K3 NOISE", "K4 2X"};
    const char *labs[4] = {"", "", "", ""};

    strip_frame(r, 0);
    head_line(rowname[r], NIMB_C_LABEL);

    val[0] = 0;
    if (r == 0u) {
        pct = set.drift_depth;
        int_text(set.drift_depth, val); text_cat(val, "%");
    } else if (r == 1u) {
        pct = (uint32_t)set.drift_rate * 100u / (NIMB_DRIFT_RATES_N - 1u);
        drift_rate_text(set.drift_rate, val);
        text_cat(val, " HZ");
    } else if (r == 2u) {
        pct = set.unit_noise;
        int_text(set.unit_noise, val); text_cat(val, "%");
    } else {
        pct = set.os_enable ? 100u : 0u;
        str_cpy0(val, set.os_enable ? "ON" : "OFF");
    }
    draw_value_line(val, now, ink);

    labs[r] = rowknob[r];
    draw_knob_labels(labs, now, (int32_t)r);
    fill_bar(8, 44, 224, 13, pct, r == 3u ? NIMB_C_VALUE : ink);
}

/* CORE: the dedicated EQ/volume page (black keys 5-8): four parameter
 * rows for the selected channel — LOW / MID / HIGH / VOL, K1-K4 each. */
static void draw_core_strip(uint32_t r, uint32_t now)
{
    char val[16], hdr[24];
    uint32_t c = selected_ch();
    int32_t v = r == 0 ? set.ch[c].low : r == 1 ? set.ch[c].mid
              : r == 2 ? set.ch[c].high : set.ch[c].out;
    uint32_t pct = (uint32_t)clamp((v + 120) * 100 / 240, 0, 100);
    uint8_t sel = r == ui.focus;
    uint16_t ink = sel ? NIMB_C_SEL : NIMB_C_VALUE;
    static const char *const rowname[4] = {"LOW", "MID", "HIGH", "VOL"};
    static const char *const rowknob[4] = {"K1 LOW", "K2 MID", "K3 HIGH", "K4 VOL"};
    const char *labs[4] = {"", "", "", ""};

    strip_frame(r, sel);
    hdr[0] = 0;
    ch_text(c, hdr);
    text_cat(hdr, " ");
    text_cat(hdr, rowname[r]);
    head_line(hdr, sel ? NIMB_C_SEL : NIMB_C_LABEL);
    int_text(v, val);
    draw_value_line(val, now, ink);
    labs[r] = rowknob[r];
    draw_knob_labels(labs, now, (int32_t)r);
    fill_bar(8, 44, 224, 13, pct, ink);
}

/* OUTPUT: the dedicated output page (black keys 9-11): four parameter
 * rows for the selected channel — GAIN / PAN / LOOP / MUTE, K1-K4 each.
 * MUTE reads crimson while muted; K4 sets it by direction (CW mutes). */
static void draw_output_strip(uint32_t r, uint32_t now)
{
    char val[32], hdr[24], n[12];
    uint32_t c = selected_ch();
    uint32_t pct = 0;
    uint8_t sel = r == ui.focus;
    uint16_t ink = sel ? NIMB_C_SEL : NIMB_C_VALUE;
    static const char *const rowname[4] = {"GAIN", "PAN", "LOOP", "MUTE"};
    static const char *const rowknob[4] = {"K1 GAIN", "K2 PAN", "K3 LOOP", "K4 MUTE"};
    const char *labs[4] = {"", "", "", ""};

    strip_frame(r, sel);
    hdr[0] = 0;
    ch_text(c, hdr);
    text_cat(hdr, " ");
    text_cat(hdr, rowname[r]);
    head_line(hdr, sel ? NIMB_C_SEL : NIMB_C_LABEL);

    val[0] = 0;
    if (r == 0) {
        int32_t v = set.ch[c].gain;
        pct = (uint32_t)clamp((v + 120) * 100 / 240, 0, 100);
        int_text(v, val);
    } else if (r == 1) {
        int32_t v = set.ch[c].pan;
        pct = (uint32_t)clamp((v + 127) * 100 / 254, 0, 100);
        int_text(v, val);
    } else if (r == 2) {
        uint32_t lp = loop_get(c);
        uint32_t ms = (lp * 1000u + NIMB_RATE / 2u) / NIMB_RATE;
        uint32_t hz = (NIMB_RATE + lp / 2u) / lp;
        pct = ((lp - NIMB_LOOP_MIN) * 100u) / (NIMB_LOOP_LIMIT - NIMB_LOOP_MIN);
        int_text((int32_t)lp, val);
        text_cat(val, " SMP ");
        int_text((int32_t)ms, n); text_cat(val, n);
        text_cat(val, "MS ");
        int_text((int32_t)hz, n); text_cat(val, n);
        text_cat(val, "HZ");
        if (lp >= NIMB_LOOP_LIMIT) text_cat(val, " FREEZE");
    } else {
        pct = set.ch[c].mute ? 100u : 0u;
        str_cpy0(val, set.ch[c].mute ? "MUTED" : "LIVE");
        if (set.ch[c].mute) ink = NIMB_C_BYP;
    }
    draw_value_line(val, now, ink);
    labs[r] = rowknob[r];
    draw_knob_labels(labs, now, (int32_t)r);
    fill_bar(8, 44, 224, 13, pct, ink);
}

/* MIXER: single full-screen mixer channel page, structured like the EFFECT
 * page: channel/bank header, one big bank title, then ALL mixer parameters
 * in a 2-row x 4-column grid of equal cells (big name + big numerical
 * value): top row LOW / MID / HIGH / VOL, bottom row GAIN / PAN / LOOP /
 * MUTE.  K1-K4 edit the active row's cells (long EDIT swaps the active row;
 * the other row stays visible, dimmed, so every parameter is always on
 * screen).  The focused cell in the active row is highlighted/underlined.
 * Drawn in full-screen coordinates and clipped per 240x60 slice, like
 * draw_fx_page. */
static void draw_mixer_page(uint32_t sl, uint32_t now)
{
    char hdr[24], n[12];
    uint32_t c = (uint32_t)ui.ch;
    uint8_t out_bank = ui.bank == BANK_OUTPUT;
    uint32_t i, r;
    static const char *const lab[2][4] = {
        {"LOW", "MID", "HIGH", "VOL"},
        {"GAIN", "PAN", "LOOP", "MUTE"}
    };
    (void)sl;

    hdr[0] = 0;
    ch_text(c, hdr);
    text_cat(hdr, " MIXER ");
    text_cat(hdr, out_bank ? "GAIN" : "EQ");
    GTEXT(8, 8, FONT_S, hdr, NIMB_C_VALUE);
    {
        char tb[28];
        uint8_t st = set.ch[c].fxtype[ui.slot];
        uint8_t byp = set.ch[c].bypass[ui.slot] && st != NIMB_FX_NONE;
        tb[0] = 0;
        text_cat(tb, "S");
        int_text((int32_t)ui.slot + 1, n);
        text_cat(tb, n);
        text_cat(tb, " ");
        text_cat(tb, nimb_fx_class_name(st));
        if (byp) text_cat(tb, " BYP");
        GTEXT(232 - text_w(&FONT_T, tb), 8, FONT_T, tb,
              byp ? NIMB_C_BYP : NIMB_C_VALUE);
    }

    if (now < ui.msg_until) {
        char b[16];
        b[0] = 0;
        cat_bounded(b, ui.msg[0], 14);
        GTEXT(8, 26, FONT_L, b, NIMB_C_SEL);
    } else {
        GTEXT(8, 26, FONT_L, out_bank ? "GAIN LOOP" : "EQ VOL", NIMB_C_VALUE);
    }

    for (r = 0; r < 2u; r++) {
        uint8_t active = (r == 1u) == (uint8_t)out_bank;
        for (i = 0; i < 4u; i++) {
            int32_t cx = (int32_t)i * 60 + 4;
            int32_t ny = r ? 164 : 84;
            int32_t vy = r ? 196 : 116;
            uint16_t col = !active ? NIMB_C_LABEL :
                           (int32_t)i == (int32_t)ui.focus ? NIMB_C_SEL : NIMB_C_VALUE;
            char vb[8];

            GTEXTX(cx, ny, FONT_M, lab[r][i], col);

            if (r == 0u)
                int_text(i == 0u ? set.ch[c].low : i == 1u ? set.ch[c].mid :
                         i == 2u ? set.ch[c].high : set.ch[c].out, vb);
            else if (i == 0u)
                int_text(set.ch[c].gain, vb);
            else if (i == 1u)
                int_text(set.ch[c].pan, vb);
            else if (i == 2u)
                int_text((int32_t)loop_get(c), vb);
            else
                str_cpy0(vb, set.ch[c].mute ? "MUT" : "LIVE");
            GTEXTX(cx, vy, FONT_M, vb, col);

            if (active && (int32_t)i == (int32_t)ui.focus)
                greect(cx, vy + 26, 48, 2, NIMB_C_SEL);
        }
    }
}

/* EFFECT: the white-key page.  One full-screen effect view and nothing
 * else: channel/slot line, effect name, then this parameter page's
 * controls in a 2x2 grid at equal size (big name + big numerical value
 * per cell).  Turning K1-K4 focuses and edits that cell. */
static void draw_fx_page(uint32_t sl, uint32_t now)
{
    char hdr[24], n[12];
    uint8_t type = set.ch[ui.ch].fxtype[ui.slot];
    uint8_t byp = set.ch[ui.ch].bypass[ui.slot] && type != NIMB_FX_NONE;
    uint16_t ink = byp ? NIMB_C_BYP : NIMB_C_VALUE;
    uint32_t i, real = 0;
    (void)sl;
    if (byp) greect(0, 0, 240, 240, NIMB_C_BYPBG);   /* crimson screen: bypassed */

    hdr[0] = 0;
    ch_text((uint32_t)ui.ch, hdr);
    text_cat(hdr, " SLOT ");
    int_text((int32_t)ui.slot + 1, n);
    text_cat(hdr, n);
    if (ui.fxpage) text_cat(hdr, " P2");
    GTEXT(8, 8, FONT_S, hdr, NIMB_C_VALUE);
    {
        char tb[24];
        tb[0] = 0;
        text_cat(tb, nimb_fx_class_name(type));
        if (byp) text_cat(tb, " BYP");
        GTEXT(232 - text_w(&FONT_T, tb), 8, FONT_T, tb,
              byp ? NIMB_C_BYP : NIMB_C_VALUE);
    }

    if (now < ui.msg_until) {
        char b[16];
        b[0] = 0;
        cat_bounded(b, ui.msg[0], 14);
        GTEXT(8, 26, FONT_L, b, byp ? NIMB_C_BYP : NIMB_C_SEL);
        if (ui.msg[1][0]) GTEXT(8, 58, FONT_M, ui.msg[1], NIMB_C_SEL);   /* e.g. tapped Hz value */
    } else {
        GTEXT(8, 26, FONT_L, nimb_fx_name(type), ink);
    }

    for (i = 0; i < 4u; i++)
        if (nimb_fx_param_index(type, i + ui.fxpage * 4u) < NIMB_FX_PARAMS) real++;

    if (!real) {
        if (now >= ui.msg_until)
            GTEXT(8, 70, FONT_S, ui.fxpage && nimb_fx_param_count(type) <= 4u ? "PAGE 2 EMPTY" : "EMPTY", NIMB_C_LABEL);
        GTEXT(8, 128, FONT_L, "--", NIMB_C_LABEL);
        return;
    }

    for (i = 0; i < 4u; i++) {
        uint32_t abs = nimb_fx_param_index(type, i + ui.fxpage * 4u);
        int32_t cx = (int32_t)(i & 1u) * 120 + 8;
        int32_t ny = (i < 2u) ? 84 : 164;
        int32_t vy = (i < 2u) ? 116 : 196;
        char lb[12], vb[8];
        uint16_t col;
        if (abs >= NIMB_FX_PARAMS) continue;
        col = byp ? NIMB_C_BYP : ((int32_t)i == (int32_t)ui.focus ? NIMB_C_SEL : NIMB_C_VALUE);

        lb[0] = 0;
        cat_bounded(lb, nimb_fx_param_name(type, abs), 9);
        GTEXTX(cx, ny, FONT_M, lb, col);

        param_value(type, abs, set.ch[ui.ch].fxparam[ui.slot][abs], vb);
        GTEXTX(cx, vy, FONT_L, vb, col);

        if ((int32_t)i == (int32_t)ui.focus) greect(cx, vy + 34, 100, 2, NIMB_C_SEL);
    }
}

/* USER (the preset save menu): four preset slots and nothing else —
 * large text only.  Each row is one full-patch preset (all channels,
 * parameters, effect slots and parameters).  Saved vs never-saved is
 * shown by BOTH text (SAVED/EMPTY wording) and colour (bright value ink
 * vs dim label ink); the selected slot also says HERE, where the next
 * short SAVE press will write. */
static void draw_user_strip(uint32_t c, uint32_t now)
{
    char hdr[16], n[12];
    uint8_t sel = (int32_t)c == ui.ch;
    uint8_t saved = user_slot_saved(c);
    uint16_t ink = sel ? NIMB_C_SEL : (saved ? NIMB_C_VALUE : NIMB_C_LABEL);

    strip_frame(c, sel);
    if (now < ui.msg_until) {
        cv_text(8, 2, &FONT_L, ui.msg[0], NIMB_C_SEL);
        if (ui.msg[1][0]) cv_text(8, 34, &FONT_M, ui.msg[1], NIMB_C_SEL);
        return;
    }
    hdr[0] = 0;
    text_cat(hdr, "PRESET ");
    int_text((int32_t)c + 1, n);
    text_cat(hdr, n);
    cv_text(8, 2, &FONT_L, hdr, ink);
    cv_text(8, 34, &FONT_M,
            sel ? (saved ? "SAVED HERE" : "EMPTY HERE")
                : (saved ? "SAVED" : "EMPTY"), ink);
}

/* CATALOG (FX button): one continuously scrolling list, top to bottom.
 * Family names are headline rows in magenta with every member listed
 * under its headline in the small font; no catalogue numbers.  The
 * cursor row is marked and the list scrolls to keep it visible.
 * SELECT/PRESET move, ALGO jumps headline to headline, FX or short EDIT
 * assigns to the first empty slot (CH1 FX1 first). */
static void draw_catalog_strip(uint32_t r, uint32_t now)
{
    uint32_t row0, i;
    int32_t selpos;
    (void)now;
    catalog_build();
    selpos = cat_pos_of_ord[catalog_order_idx()];
    row0 = (uint32_t)ui.cat_top + r * 4u;
    strip_frame(r, selpos >= (int32_t)row0 && selpos < (int32_t)row0 + 4);
    for (i = 0; i < 4u; i++) {
        uint32_t row = row0 + i;
        int32_t y = (int32_t)(r * 60u) + 1 + (int32_t)i * 14;   /* GTEXT takes absolute Y */
        if (row >= cat_nrows) break;
        if (cat_row_ord[row] < 0) {
            /* class_name takes an effect type: use the headline's first member */
            const char *hn = (row + 1 < cat_nrows && cat_row_ord[row + 1] >= 0)
                ? nimb_fx_class_name(NIMB_FX_ORDER[cat_row_ord[row + 1]]) : "NONE";
            GTEXT(8, y, FONT_S, hn, NIMB_C_SEL);
        } else if ((int32_t)row == selpos) {
            GTEXT(2, y, FONT_S, ">", NIMB_C_SEL);
            GTEXT(14, y, FONT_S, nimb_fx_speech_name(NIMB_FX_ORDER[cat_row_ord[row]]), NIMB_C_SEL);
        } else {
            GTEXT(14, y, FONT_S, nimb_fx_speech_name(NIMB_FX_ORDER[cat_row_ord[row]]), NIMB_C_VALUE);
        }
    }
}

/* Four strips, one reusable canvas.  The LCD keeps all four rows after blitting. */
static void draw(void)
{
    uint32_t now = plat_ms(), c;
    for (c = 0; c < NIMB_CH; c++) {
        draw_y0 = c * 60u;
        cv_begin(240, 60, NIMB_C_BG);
        if (ui.page == PAGE_HOME) draw_mixer_slice(c, now);
        else if (ui.page == PAGE_LOOP) draw_loop_strip(c, now);
        else if (ui.page == PAGE_DRIFT) draw_drift_strip(c, now);
        else if (ui.page == PAGE_MIXER) draw_mixer_page(c, now);
        else if (ui.page == PAGE_FX) draw_fx_page(c, now);
        else if (ui.page == PAGE_CORE) draw_core_strip(c, now);
        else if (ui.page == PAGE_OUTPUT) draw_output_strip(c, now);
        else if (ui.page == PAGE_CATALOG) draw_catalog_strip(c, now);
        else draw_user_strip(c, now);
        cv_blit(0, c * 60u);
    }
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, NIMB_C_BG);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t i, now = plat_ms();
    input();
    speak();
    for (i = 0; i < NE; i++)
        if (ui.turned_at[i] && now - ui.turned_at[i] >= 400u)
            ui.turned_at[i] = 0u;            /* the highlight is over */
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (ui.redraw) { ui.redraw = 0; draw(); }
}

/* ------------------------------------------------------------ companion --- */

int app_file_busy(void) { return 0; }

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_USER) {
        user_load();
        ui.redraw = 1;
        return;
    }
    if (obj != OBJ_SETTINGS) return;
    settings_load();
    set_dirty = 0;
    nimb_engine_apply(&set);
    nimb_engine_reset();
    ui.redraw = 1;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "ch")) *got = ui.ch;
    else if (!strcmp(what, "slot")) *got = ui.slot;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "fx")) *got = set.ch[ui.ch].fxtype[ui.slot];
    else if (!strcmp(what, "bypass")) *got = set.ch[ui.ch].bypass[ui.slot];
    else if (!strcmp(what, "gain")) *got = set.ch[ui.ch].gain;
    else if (!strcmp(what, "low")) *got = set.ch[ui.ch].low;
    else if (!strcmp(what, "mid")) *got = set.ch[ui.ch].mid;
    else if (!strcmp(what, "high")) *got = set.ch[ui.ch].high;
    else if (!strcmp(what, "out")) *got = set.ch[ui.ch].out;
    else if (!strcmp(what, "pan")) *got = set.ch[ui.ch].pan;
    else if (!strcmp(what, "mute")) *got = set.ch[ui.ch].mute;
    else if (!strcmp(what, "pmode")) *got = ui.pmode;
    else if (!strcmp(what, "fxpage")) *got = ui.fxpage;
    else if (!strcmp(what, "bank")) *got = ui.bank;
    else if (!strcmp(what, "focus")) *got = ui.focus;
    else if (!strcmp(what, "family")) *got = (int)fx_family(set.ch[ui.ch].fxtype[ui.slot]);
    else if (!strcmp(what, "user_slot")) *got = (int)ui.ch;
    else if (!strcmp(what, "user_magic")) *got = (int)(user.magic == USER_BANK_MAGIC);
    else if (!strcmp(what, "user_fx")) *got = (int)user.snap[(uint32_t)ui.ch].ch[(uint32_t)ui.ch].fxtype[ui.slot];
    else if (!strncmp(what, "mx", 2) && what[2] >= '0' && what[2] <= '3' && !what[3])
        *got = set.matrix[ui.ch][what[2] - '0'];
    else if (!strcmp(what, "hold")) *got = ui.hold;
    else if (!strcmp(what, "drift_depth")) *got = set.drift_depth;
    else if (!strcmp(what, "drift_rate")) *got = set.drift_rate;
    else if (!strcmp(what, "drift_mode")) *got = set.drift_mode;
    else if (!strcmp(what, "unit_noise")) *got = set.unit_noise;
    else if (!strcmp(what, "os_enable")) *got = set.os_enable;
    else if (!strncmp(what, "loop", 4) && what[4] >= '0' && what[4] <= '3' && !what[5])
        *got = (int)loop_get((uint32_t)(what[4] - '0'));
    else if (what[0] == 'p' && what[1] >= '0' && what[1] <= '7' && !what[2])
        *got = set.ch[ui.ch].fxparam[ui.slot][what[1] - '0'];
    else if (!strcmp(what, "bpm")) *got = nimb_engine_bpm();
    else if (!strcmp(what, "watchdog")) *got = nimb_engine_watchdog();
    else if (!strcmp(what, "mem")) *got = nimb_engine_mem_free();
    else if (!strcmp(what, "dirty")) *got = set_dirty;
    else if (!strcmp(what, "store_writes")) *got = (int)store_writes;
    else if (!strcmp(what, "vel")) *got = ui.vel[ui.last_key < 0 ? 0 : (uint32_t)ui.last_key];
    else if (!strcmp(what, "prs")) *got = ui.prs[ui.last_key < 0 ? 0 : (uint32_t)ui.last_key];
    else if (!strncmp(what, "turns", 5)) *got = ui.turns[atoi(what + 5) % NE];
    else return 0;
    return 1;
}
#endif

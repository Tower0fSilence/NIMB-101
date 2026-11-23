/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101: the board UI over the feedback engine.
 *
 * Four horizontal strips are the whole board: each is one channel's signal
 * path, drawn in its own 240 x 60 canvas and blitted to its quarter of the
 * LCD.  Keys inject a channel (1-4) or toggle its mute (5-8); the other
 * controls edit the selected strip, its inserts, the channel loops and the
 * drift/noise floor.  The audio itself is entirely in engine.c.
 */
#include "engine/engine.h"
#include <stdlib.h>
#include <string.h>

static nimb_settings_t set;
static uint8_t set_dirty;

static const char *const BTN_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "CH-", "CH+"};
static const char *const ENC_NAME[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};
static const char *const PAGE_NAME[3] = {"BOARD", "LOOP", "DRIFT"};
static const char *const BANK_NAME[4] = {"CORE", "MATRIX", "FX", "OUTPUT"};
static const char *const DRIFT_RATE[NIMB_DRIFT_RATES_N] = {
    "OFF", "0.1", "0.5", "1", "5", "10", "25", "50", "60"
};
/* the engine's first-boot loop lengths, also used if a saved field is out of range */
static const uint16_t LOOP_FALLBACK[NIMB_CH] = {251u, 277u, 307u, 337u};

enum { PAGE_HOME = 0, PAGE_LOOP, PAGE_DRIFT };
enum { BANK_CORE = 0, BANK_MATRIX, BANK_FX, BANK_OUTPUT, BANK_N };

static uint32_t loop_get(uint32_t c);
static void source_text(uint32_t c, char *b);
static void drift_rate_text(uint32_t i, char *b);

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
    uint8_t edit_held;
    uint8_t pmode;                       /* K1..K4 edit the selected effect (FX bank) */
    uint8_t bank;                        /* K1..K4 meaning on the BOARD page */
    uint8_t page;                        /* BOARD / LOOP / DRIFT */
    uint8_t hold;                        /* key strikes are ignored */
    int32_t turns[NE];
    uint32_t turned_at[NE];
    uint32_t key_t[NKEYS];               /* press time, for long-press banks */
    uint32_t bypass_t;                   /* last bypass-key press, for double-press */
    int32_t bypass_ch, bypass_slot;
    uint8_t inj_flash[NIMB_CH];
    uint8_t redraw;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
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
    char t[144], n[12], src[8];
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
                text_cat(t, " "); text_cat(t, nimb_fx_name(set.ch[c].fxtype[ui.slot < NIMB_SLOTS ? ui.slot : 0u]));
            }
        } else if (ui.page == PAGE_LOOP) {
            for (uint32_t c = 0; c < NIMB_CH; c++) {
                uint32_t lp = loop_get(c);
                text_cat(t, ". "); ch_text(c, n); text_cat(t, n);
                int_text((int32_t)lp, n); text_cat(t, " "); text_cat(t, n); text_cat(t, "SMP ");
                int_text((int32_t)((NIMB_RATE + lp / 2u) / lp), n); text_cat(t, n); text_cat(t, "HZ");
            }
        } else {
            text_cat(t, "DEPTH "); int_text(set.drift_depth, n); text_cat(t, n);
            text_cat(t, " RATE "); drift_rate_text(set.drift_rate, n); text_cat(t, n);
            if (set.drift_rate) text_cat(t, "HZ");
            text_cat(t, " NOISE "); int_text(set.unit_noise, n); text_cat(t, n);
            text_cat(t, " 4X "); text_cat(t, set.os_enable ? "ON" : "OFF");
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

static void settings_defaults(void)
{
    nimb_engine_defaults(&set);
    loop_fix();
    if (set.drift_rate == 0u) set.drift_rate = NIMB_DRIFT_RATE_DEFAULT;
    if (set.drift_mode > NIMB_DRIFT_OU) set.drift_mode = NIMB_DRIFT_HUM;
    if (set.drift_depth > 100u) set.drift_depth = 0;
    if (set.unit_noise > 100u) set.unit_noise = 0;
    if (set.os_enable > 1u) set.os_enable = 0;
    set_dirty = 1;
}

static void settings_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || !nimb_engine_valid(&set))
        settings_defaults();
    else if (set.drift_rate >= NIMB_DRIFT_RATES_N || set.drift_mode > NIMB_DRIFT_OU ||
             set.drift_depth > 100u || set.unit_noise > 100u || set.os_enable > 1u)
        settings_defaults();
    else
        loop_fix();
}

static void settings_apply(void)
{
    nimb_engine_apply(&set);
    set_dirty = 1;
    ui.redraw = 1;
}

static void settings_save(void)
{
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
        set_dirty = 0;
        app_say("SAVED", "");
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* ------------------------------------------------------------------- audio --- */

void app_init(void)
{
    settings_load();
    set_dirty = 0;
    nimb_engine_apply(&set);
    nimb_engine_reset();
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    nimb_engine_render(lr, n, master_q12);
}

void app_panic(void)
{
    nimb_engine_reset();
}

/* ------------------------------------------------------- screen statistics --- */

/* The strongest incoming matrix feed is this strip's source.  Two comparable
 * off-diagonal feeds read as one of the two mix busses (left = even strips). */
static void source_text(uint32_t c, char *b)
{
    int32_t best = -1, best_v = 0, other_v = 0, s;
    for (s = 0; s < (int32_t)NIMB_CH; s++) {
        int32_t v = set.matrix[s][c];
        if (v < 0) v = -v;
        if (v > best_v) { other_v = best_v; best_v = v; best = s; }
        else if (v > other_v) other_v = v;
    }
    if (!best_v) strcpy(b, "NONE");
    else if (best == (int32_t)c) strcpy(b, "SELF");
    else if (other_v >= best_v - 8) strcpy(b, (c & 1u) ? "MIXR" : "MIXL");
    else { b[0] = 'C'; b[1] = 'H'; b[2] = (char)('1' + best); b[3] = 0; }
}

/* The engine reports its own small-signal loop growth, so the strip says what
 * the circuit is actually doing rather than guessing from the knobs. */
static void growth_text(uint32_t c, char *b)
{
    uint32_t g;
    if (set.ch[c].mute) { strcpy(b, "NONE"); return; }
    g = nimb_engine_growth(c);
    if (g == 2u) strcpy(b, "SING");
    else if (g == 1u) strcpy(b, "EDGE");
    else strcpy(b, "HISS");
}

static void fx_abbrev(uint8_t type, char *b)
{
    const char *s;
    uint32_t n = 0;
    if (type == NIMB_FX_NONE) { strcpy(b, "--"); return; }
    for (s = nimb_fx_name(type); *s && n < 3u; s++)
        if (*s >= 'A' && *s <= 'Z') b[n++] = *s;
    b[n] = 0;
}

static void drift_rate_text(uint32_t i, char *b)
{
    if (i >= NIMB_DRIFT_RATES_N) i = NIMB_DRIFT_RATE_DEFAULT;
    strcpy(b, DRIFT_RATE[i]);
}

/* K1..K4 have four BOARD-page meanings.  Keeping them in one state variable
 * lets a key press jump straight to a bank without a timed hold first. */
static void set_bank_msg(uint8_t b, const char *detail)
{
    if (b >= BANK_N) b = BANK_CORE;
    ui.bank = b;
    ui.pmode = (b == BANK_FX);
    ui.redraw = 1;
    app_say(BANK_NAME[b], detail ? detail : "");
}

static void set_bank(uint8_t b) { set_bank_msg(b, ""); }

static void set_page(uint32_t p)
{
    if (p > PAGE_DRIFT) p = PAGE_HOME;
    ui.page = (uint8_t)p;
    ui.redraw = 1;
    app_say(PAGE_NAME[p], "");
}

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
    char b[2];
    if (s >= NIMB_SLOTS) return;
    ui.slot = (int32_t)s;
    b[0] = (char)('1' + (int32_t)s);
    b[1] = 0;
    app_say("SLOT", b);
}

/* Keys 17..20 bypass one insert.  A double press undoes that bypass and opens
 * the same slot's four parameters, so both live actions stay one gesture. */
static void bypass_key(uint32_t s, uint32_t now)
{
    char b[2];
    if (s >= NIMB_SLOTS) return;
    if (ui.bypass_slot == (int32_t)s && ui.bypass_ch == ui.ch &&
        now >= ui.bypass_t && now - ui.bypass_t < 450u) {
        set.ch[ui.ch].bypass[s] ^= 1u;          /* undo the first press */
        settings_apply();
        ui.slot = (int32_t)s;
        b[0] = (char)('1' + (int32_t)s);
        b[1] = 0;
        set_bank_msg(BANK_FX, b);
        ui.bypass_t = 0;
        return;
    }
    ui.bypass_ch = ui.ch;
    ui.bypass_slot = (int32_t)s;
    ui.bypass_t = now;
    set.ch[ui.ch].bypass[s] ^= 1u;
    settings_apply();
    app_say(set.ch[ui.ch].bypass[s] ? "BYPASS" : "INSERT",
            nimb_fx_name(set.ch[ui.ch].fxtype[s]));
}

/* ------------------------------------------------------------------- input --- */

static void change_ch(int32_t d)
{
    char b[4];
    ui.ch = (ui.ch + d + (int32_t)NIMB_CH) % (int32_t)NIMB_CH;
    b[0] = (char)('1' + ui.ch);
    b[1] = 0;
    app_say("CHANNEL", b);
}

static void change_slot(int32_t d)
{
    char b[2];
    ui.slot = (ui.slot + d + (int32_t)NIMB_SLOTS) % (int32_t)NIMB_SLOTS;
    b[0] = (char)('1' + ui.slot);
    b[1] = 0;
    app_say("SLOT", b);
}

static void change_fx(int32_t d)
{
    int32_t i, t = (int32_t)set.ch[ui.ch].fxtype[ui.slot];
    for (i = 0; i < (int32_t)NIMB_FX_N; i++)
        if ((int32_t)NIMB_FX_ORDER[i] == t) break;
    if (i >= (int32_t)NIMB_FX_N) i = 0;
    i = (i + d + (int32_t)NIMB_FX_N) % (int32_t)NIMB_FX_N;
    t = (int32_t)NIMB_FX_ORDER[i];
    set.ch[ui.ch].fxtype[ui.slot] = (uint8_t)t;
    nimb_fx_defaults((uint8_t)t, set.ch[ui.ch].fxparam[ui.slot]);
    settings_apply();
    app_say(nimb_fx_name((uint8_t)t), "");
}

static void edit_loop(int32_t enc, int32_t d)
{
    uint32_t c = (uint32_t)(enc - EN_K1), lp, ms, hz;
    char a[4], b[20], n[12];
    if (c >= NIMB_CH) return;
    lp = (uint32_t)clamp((int32_t)loop_get(c) + d,
                         (int32_t)NIMB_LOOP_MIN, (int32_t)NIMB_LOOP_LIMIT);
    set.loop[c] = (uint16_t)lp;
    settings_apply();
    ms = lp / 16u;                          /* 16 samples = 1 ms at 16 kHz */
    hz = (NIMB_RATE + lp / 2u) / lp;
    ch_text(c, a);
    b[0] = 0;
    int_text((int32_t)lp, n); putn(b, n, 20); putn(b, "SMP ", 20);
    int_text((int32_t)ms, n); putn(b, n, 20); putn(b, "MS ", 20);
    int_text((int32_t)hz, n); putn(b, n, 20); putn(b, "HZ", 20);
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
        app_say("4X", set.os_enable ? "ON" : "OFF");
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

    if (ui.bank == BANK_FX) {
        p = &set.ch[ui.ch].fxparam[ui.slot][i];
        *p = (int8_t)clamp((int32_t)*p + d, -127, 127);
        settings_apply();
        {
            char b[8];
            int_text(*p, b);
            app_say(nimb_fx_param_name(set.ch[ui.ch].fxtype[ui.slot], (uint32_t)i), b);
        }
        return;
    }

    if (ui.bank == BANK_MATRIX) {
        char b[16], v[8];
        p = &set.matrix[ui.ch][i];                /* selected source -> K1..K4 destinations */
        *p = (int8_t)clamp((int32_t)*p + d, -127, 127);
        settings_apply();
        ch_text((uint32_t)i, b);
        text_cat(b, " ");
        int_text(*p, v);
        text_cat(b, v);
        app_say("SEND", b);
        return;
    }

    if (ui.bank == BANK_OUTPUT) {
        char b[12];
        if (i == 0) {
            set.ch[ui.ch].out = (int8_t)clamp((int32_t)set.ch[ui.ch].out + d, -120, 120);
            int_text(set.ch[ui.ch].out, b);
            app_say("OUT", b);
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
            set.drift_depth = (uint8_t)clamp((int32_t)set.drift_depth + d, 0, 100);
            int_text(set.drift_depth, b);
            app_say("DRIFT DEPTH", b);
        }
        settings_apply();
        return;
    }

    /* BANK_CORE: input gain and the three fixed EQ bands. */
    p = i == 0 ? &set.ch[ui.ch].gain : i == 1 ? &set.ch[ui.ch].low :
        i == 2 ? &set.ch[ui.ch].mid : &set.ch[ui.ch].high;
    *p = (int8_t)clamp((int32_t)*p + d, -120, 120);
    settings_apply();
    {
        char a[8], b[8];
        ch_text((uint32_t)ui.ch, a);
        int_text(*p, b);
        app_say(a, b);
    }
}

static void toggle_mute(uint32_t c)
{
    char a[4], b[8];
    if (c >= NIMB_CH) return;
    set.ch[c].mute ^= 1u;
    nimb_engine_apply(&set);
    set_dirty = 1;
    ui.redraw = 1;
    ch_text(c, a);
    app_say(a, set.ch[c].mute ? "MUTED" : "LIVE");
}

static void input(void)
{
    uint32_t now = plat_ms(), keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0;
            ui.key_t[k] = now;
            ui.last_key = (int32_t)k;
            /* 1-4 strike, 5-8 mute; the rest are live selectors and banks. */
            if (k < 4u) {
                if (!ui.hold) {
                    nimb_engine_inject(k, v);
                    ui.inj_flash[k] = 1;
                    {
                        char a[4];
                        ch_text(k, a);
                        app_say("INJECT", a);
                    }
                }
            } else if (k < 8u) {
                toggle_mute(k - 4u);
            } else if (k < 12u) {
                select_ch(k - 8u);
            } else if (k < 16u) {
                select_slot(k - 12u);
            } else if (k < 20u) {
                bypass_key(k - 16u, now);
            } else if (k < 24u) {
                set_bank((uint8_t)(k - 20u));
            } else {
                set_page(k - 24u);
            }
        } else if (!(keys & bit) && (ui.keys & bit)) {
            /* Long-press a channel or slot key to jump straight to its bank. */
            if (ui.key_t[k] && now - ui.key_t[k] >= 600u) {
                if (k >= 8u && k < 12u) {
                    select_ch(k - 8u);
                    set_bank(BANK_MATRIX);
                } else if (k >= 12u && k < 16u) {
                    select_slot(k - 12u);
                    set_bank(BANK_FX);
                }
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
                ui.edit_t = plat_ms();          /* bypass or the parameter page, on release */
                ui.edit_held = 1;
            } else if (k == B_SAVE) settings_save();
            else if (k == B_SEL) change_ch(1);
            else if (k == B_LFO) change_ch(-1);
            else if (k == B_FX) change_slot(1);
            else if (k == B_ENV) change_slot(-1);
            else if (k == B_GLO) toggle_mute((uint32_t)ui.ch);
            else if (k == B_HOME) { nimb_engine_reset(); app_say("RESET", ""); }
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
                set.bpm = (uint16_t)nimb_engine_bpm();
                set_dirty = 1;
                {
                    char b[8]; int_text(set.bpm, b); app_say("TEMPO", b);
                }
            } else if (k == B_REC) {
                ui.hold ^= 1u;
                app_say("HOLD", ui.hold ? "ON" : "OFF");
            } else if (k == B_OCTDN) change_fx(-1);
            else if (k == B_OCTUP) change_fx(1);
            else app_say("BUTTON", BTN_NAME[k]);
        } else if (!(btn & bit) && (ui.btn & bit)) {
            if (k == B_EDIT && ui.edit_held) {
                ui.edit_held = 0;
                if (now - ui.edit_t >= 600u) {
                    set_bank(ui.bank == BANK_FX ? BANK_CORE : BANK_FX);
                    app_say("PARAM", ui.pmode ?
                        nimb_fx_name(set.ch[ui.ch].fxtype[ui.slot]) : "OFF");
                } else {
                    set.ch[ui.ch].bypass[ui.slot] ^= 1u;
                    settings_apply();
                    app_say(set.ch[ui.ch].bypass[ui.slot] ? "BYPASS" : "INSERT",
                            nimb_fx_name(set.ch[ui.ch].fxtype[ui.slot]));
                }
            }
        }
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0) continue;
        ui.turns[k] += e;
        ui.turned_at[k] = plat_ms();
        ui.redraw = 1;
        if (k == EN_SELECT) change_ch(e);
        else if (k == EN_ALGO) change_slot(e);
        else if (k == EN_PRESET) change_fx(e);
        else change_param((int32_t)k, e);
    }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u) | (ui.hold ? 1u << B_REC : 0u), keys);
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
    box(x, y, w, h, C_DIM);
    box(x, y, (w * (int32_t)pct + 50) / 100, h, c);
}

static void bipolar_bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, int32_t range, uint16_t c)
{
    int32_t mid = x + w / 2, half = w / 2, n;
    if (range <= 0) range = 1;
    n = (v * half + range / 2) / range;
    if (n > half) n = half;
    if (n < -half) n = -half;
    box(x, y, w, h, C_DIM);
    cv_rect(mid, y, 1, h, C_GRAY);
    if (n >= 0) cv_rect(mid, y, n, h, c);
    else cv_rect(mid + n, y, -n, h, c);
}

static void strip_frame(uint32_t r, uint8_t selected)
{
    if (selected) {
        cv_rect(0, 0, 240, 1, C_HI);
        cv_rect(0, 59, 240, 1, C_HI);
        cv_rect(0, 0, 1, 60, C_HI);
        cv_rect(239, 0, 1, 60, C_HI);
    } else {
        cv_rect(0, 59, 240, 1, C_LINE);
    }
}

/* HOME: CH, source, mute/inject, IN gain, EQ, four inserts, OUT, PAN, growth. */
static void draw_home_strip(uint32_t c, uint32_t now)
{
    char t[40], n[12], src[8], growth[8], ab[4];
    uint8_t sel = (int32_t)c == ui.ch;
    uint16_t frame = sel ? C_HI : set.ch[c].mute ? C_DIM : C_LINE;
    uint32_t s;

    strip_frame(c, sel);

    /* header: channel, dominant matrix source, mute/inject, page, dirty dot */
    ch_text(c, t);
    cv_text(4, 1, &FONT_XS, t, frame);
    source_text(c, src);
    cv_text(26, 1, &FONT_XS, src, C_GRAY);
    if (ui.inj_flash[c] && now < ui.msg_until)
        cv_text(54, 1, &FONT_XS, "INJ", C_HI);
    else
        cv_text(54, 1, &FONT_XS, set.ch[c].mute ? "MUTE" : "LIVE",
                set.ch[c].mute ? C_DIM : C_AMB);
    if (now < ui.msg_until && ui.msg[0][0]) {
        t[0] = 0; putn(t, ui.msg[0], 16);
        cv_text(82, 1, &FONT_XS, t, C_HI);
    }
    cv_text(200, 1, &FONT_XS, BANK_NAME[ui.bank], C_GRAY);
    if (set_dirty) cv_rect(236, 3, 3, 3, C_HI);

    /* the signal path's numbers */
    t[0] = 0;
    putn(t, "IN", 40); int_text(set.ch[c].gain, n); putn(t, n, 40);
    putn(t, " L", 40); int_text(set.ch[c].low, n); putn(t, n, 40);
    putn(t, " M", 40); int_text(set.ch[c].mid, n); putn(t, n, 40);
    putn(t, " H", 40); int_text(set.ch[c].high, n); putn(t, n, 40);
    putn(t, " O", 40); int_text(set.ch[c].out, n); putn(t, n, 40);
    putn(t, " P", 40); int_text(set.ch[c].pan, n); putn(t, n, 40);
    cv_text(4, 14, &FONT_XS, t, C_AMB);

    /* IN gain and the three fixed EQ marks */
    bipolar_bar(4, 32, 34, 8, set.ch[c].gain, 120, C_HI);
    {
        int32_t eq[3], i;
        eq[0] = set.ch[c].low; eq[1] = set.ch[c].mid; eq[2] = set.ch[c].high;
        for (i = 0; i < 3; i++) {
            int32_t v = eq[i], h = 2 + (v < 0 ? -v : v) * 10 / 120, bx = 44 + i * 8;
            if (h > 12) h = 12;
            cv_rect(bx, 42 - h, 6, h, v < 0 ? C_DIM : C_AMB);
            cv_rect(bx, 42, 6, 1, C_LINE);
        }
    }

    /* FX1..FX4: the abbreviation is the model, the frame its bypass state */
    for (s = 0; s < NIMB_SLOTS; s++) {
        int32_t x = 68 + (int32_t)s * 24;
        uint8_t type = set.ch[c].fxtype[s];
        uint8_t active = type != NIMB_FX_NONE && !set.ch[c].bypass[s];
        uint8_t focus = sel && (int32_t)s == ui.slot;
        uint16_t cfx = focus ? C_HI : active ? C_AMB : C_DIM;
        fx_abbrev(type, ab);
        box(x, 29, 22, 14, cfx);
        cv_text(x + 2, 30, &FONT_XS, ab, cfx);
        if (set.ch[c].bypass[s]) cv_line(x, 42, x + 21, 29, C_DIM);
        if (focus && active) cv_rect(x + 9, 41, 4, 2, C_BLACK);
    }

    /* OUT and PAN */
    bipolar_bar(168, 32, 34, 8, set.ch[c].out, 120, C_AMB);
    cv_rect(208, 36, 26, 2, C_DIM);
    cv_rect(220, 34, 1, 6, C_GRAY);
    cv_rect(220 + (set.ch[c].pan * 12) / 127, 34, 3, 6, C_HI);

    /* growth and the selected insert, then the K keys' current meaning */
    growth_text(c, growth);
    cv_text(4, 47, &FONT_XS, growth, set.ch[c].mute ? C_DIM : C_HI);
    t[0] = 'S'; t[1] = (char)('1' + ui.slot); t[2] = 0;
    putn(t, " ", 20); putn(t, nimb_fx_name(set.ch[c].fxtype[ui.slot]), 20);
    if (set.ch[c].bypass[ui.slot]) putn(t, " BYP", 20);
    cv_text(36, 47, &FONT_XS, t, C_AMB);
    t[0] = 0;
    if (sel && ui.bank == BANK_FX) {
        uint32_t i;
        for (i = 0; i < 4u; i++) {
            const char *pn = nimb_fx_param_name(set.ch[ui.ch].fxtype[ui.slot], i);
            if (!pn[0]) continue;
            putn(t, pn, 18); putn(t, " ", 18);
            int_text(set.ch[ui.ch].fxparam[ui.slot][i], n); putn(t, n, 18); putn(t, " ", 18);
        }
    } else if (now < ui.msg_until && ui.msg[1][0]) {
        putn(t, ui.msg[1], 22);
    } else if (sel) {
        if (ui.bank == BANK_MATRIX) strcpy(t, "K:M1 M2 M3 M4");
        else if (ui.bank == BANK_OUTPUT) strcpy(t, "K1O K2P K3L K4D");
        else strcpy(t, "K1G K2L K3M K4H");
    }
    cv_text(118, 47, &FONT_XS, t, C_GRAY);
}

/* LOOP: one channel's loop fader, in ms, with its comb spacing in Hz. */
static void draw_loop_strip(uint32_t c, uint32_t now)
{
    char t[40], n[12];
    uint32_t lp = loop_get(c), ms = lp / 16u, hz = (NIMB_RATE + lp / 2u) / lp;
    uint32_t pct = ((lp - NIMB_LOOP_MIN) * 100u) / (NIMB_LOOP_LIMIT - NIMB_LOOP_MIN);
    uint8_t sel = (int32_t)c == ui.ch;
    uint32_t i;

    (void)now;
    strip_frame(c, sel);

    ch_text(c, t);
    cv_text(4, 1, &FONT_XS, t, sel ? C_HI : C_GRAY);
    t[0] = 0; int_text((int32_t)lp, n); putn(t, n, 12); putn(t, "SMP", 12);
    cv_text(28, 1, &FONT_XS, t, C_AMB);
    t[0] = 0; putn(t, "COMB ", 12); int_text((int32_t)hz, n); putn(t, n, 12); putn(t, "HZ", 12);
    cv_text(84, 1, &FONT_XS, t, C_HI);
    cv_text(200, 1, &FONT_XS, "LOOP", C_GRAY);

    cv_text(8, 14, &FONT_XS, "16S=1MS   512S=32MS   1024S=64MS", C_GRAY);
    box(8, 28, 224, 16, C_LINE);
    box(8, 28, (int32_t)((224u * pct + 50u) / 100u), 16, sel ? C_HI : C_AMB);
    for (i = 1u; i < 4u; i++) cv_rect(8 + (int32_t)(224u * i / 4u), 26, 1, 20, C_DIM);

    t[0] = 'K'; t[1] = (char)('1' + (int32_t)c); t[2] = 0;
    putn(t, " ", 40); int_text((int32_t)ms, n); putn(t, n, 40); putn(t, "MS ", 40);
    int_text((int32_t)lp, n); putn(t, n, 40); putn(t, "SMP ", 40);
    int_text((int32_t)hz, n); putn(t, n, 40); putn(t, "HZ", 40);
    cv_text(8, 47, &FONT_XS, t, sel ? C_HI : C_AMB);
    if (now < ui.msg_until && ui.msg[0][0]) {
        t[0] = 0; putn(t, ui.msg[0], 14); putn(t, " ", 14);
        if (ui.msg[1][0]) putn(t, ui.msg[1], 14);
        cv_text(150, 47, &FONT_XS, t, C_HI);
    }
}

/* DRIFT: four rows, K1 depth, K2 rate, K3 unit noise, K4 4x clippers. */
static void draw_drift_strip(uint32_t r, uint32_t now)
{
    char t[40], n[12], val[16];
    uint32_t pct = 0, i;
    const char *label = "";
    uint8_t sel = (int32_t)r == ui.ch;

    strip_frame(r, sel);
    t[0] = 'K'; t[1] = (char)('1' + (int32_t)r); t[2] = 0;
    cv_text(4, 1, &FONT_XS, t, sel ? C_HI : C_GRAY);

    val[0] = 0;
    if (r == 0u) {
        label = "DEPTH";
        pct = set.drift_depth;
        int_text(set.drift_depth, val); text_cat(val, "% ");
        text_cat(val, set.drift_mode == NIMB_DRIFT_OU ? "OU" : "HUM");
    } else if (r == 1u) {
        label = "RATE";
        pct = (uint32_t)set.drift_rate * 100u / (NIMB_DRIFT_RATES_N - 1u);
        drift_rate_text(set.drift_rate, val);
        if (set.drift_rate) text_cat(val, "HZ");
        if (set.drift_rate >= 7u) text_cat(val, " AC");
    } else if (r == 2u) {
        label = "UNIT NOISE";
        pct = set.unit_noise;
        int_text(set.unit_noise, val); text_cat(val, "%");
    } else {
        label = "4X CLIP";
        pct = set.os_enable ? 100u : 0u;
        strcpy(val, set.os_enable ? "ON" : "OFF");
    }
    cv_text(26, 1, &FONT_XS, label, C_GRAY);
    t[0] = 0; putn(t, val, 8);
    cv_text(156, 1, &FONT_XS, t, sel ? C_HI : C_AMB);
    cv_text(200, 1, &FONT_XS, "DRIFT", C_GRAY);

    fill_bar(8, 28, 180, 12, pct, r == 3u ? C_AMB : C_HI);
    for (i = 1u; i < 4u; i++) cv_rect(8 + (int32_t)(180u * i / 4u), 26, 1, 16, C_DIM);

    t[0] = 0;
    if (now < ui.msg_until && ui.msg[0][0]) {
        putn(t, ui.msg[0], 22); putn(t, " ", 22);
        if (ui.msg[1][0]) putn(t, ui.msg[1], 22);
    } else if (r == 0u) {
        strcpy(t, set.drift_mode == NIMB_DRIFT_OU ? "OU DRIFT 0..100" : "HUM DRIFT 0..100");
    } else if (r == 1u) {
        strcpy(t, "OFF .1 .5 1 5 10 25 50 60 HZ");
        if (set.drift_rate >= 7u) { t[0] = 0; strcpy(t, "AC PRESET 50/60 HZ"); }
    } else if (r == 2u) {
        strcpy(t, "PER-INSERT HISS 0..100");
    } else {
        strcpy(t, "4X OVERSAMPLED CLIPPERS");
    }
    cv_text(8, 47, &FONT_XS, t, C_GRAY);
}

/* Four strips, one reusable canvas.  The LCD keeps all four rows after blitting. */
static void draw(void)
{
    uint32_t now = plat_ms(), c;
    for (c = 0; c < NIMB_CH; c++) {
        cv_begin(240, 60, C_BLACK);
        if (ui.page == PAGE_HOME) draw_home_strip(c, now);
        else if (ui.page == PAGE_LOOP) draw_loop_strip(c, now);
        else draw_drift_strip(c, now);
        cv_blit(0, c * 60u);
    }
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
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
    else if (!strcmp(what, "bank")) *got = ui.bank;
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
    else if (what[0] == 'p' && what[1] >= '0' && what[1] <= '3' && !what[2])
        *got = set.ch[ui.ch].fxparam[ui.slot][what[1] - '0'];
    else if (!strcmp(what, "bpm")) *got = nimb_engine_bpm();
    else if (!strcmp(what, "watchdog")) *got = nimb_engine_watchdog();
    else if (!strcmp(what, "mem")) *got = nimb_engine_mem_free();
    else if (!strcmp(what, "dirty")) *got = set_dirty;
    else if (!strcmp(what, "vel")) *got = ui.vel[ui.last_key < 0 ? 0 : (uint32_t)ui.last_key];
    else if (!strcmp(what, "prs")) *got = ui.prs[ui.last_key < 0 ? 0 : (uint32_t)ui.last_key];
    else if (!strncmp(what, "turns", 5)) *got = ui.turns[atoi(what + 5) % NE];
    else return 0;
    return 1;
}
#endif

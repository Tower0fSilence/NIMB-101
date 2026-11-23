/* SPDX-License-Identifier: MPL-2.0
 * NIMB-101: the board UI over the feedback engine.
 *
 * Keys inject noise into a channel (keys 0-3) or toggle its mute (keys 4-7);
 * the other keys inject by key number modulo four.  The buttons and encoders
 * edit the E1 strip parameters and the four effect slots.  The audio itself is
 * entirely in engine.c and is compiled as an -O2 unit.
 */
#include "engine/engine.h"
#include <stdlib.h>
#include <string.h>

static nimb_settings_t set;
static uint8_t set_dirty;

static const char *const BTN_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                         "PLAY", "REC", "CH-", "CH+"};
static const char *const ENC_NAME[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};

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
    uint8_t pmode;                       /* K1..K4 edit the selected effect */
    uint8_t hold;                        /* key strikes are ignored */
    int32_t turns[NE];
    uint32_t turned_at[NE];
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
    char t[144], n[12];
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". BOARD. ");
        for (uint32_t c = 0; c < NIMB_CH; c++) {
            text_cat(t, ". "); ch_text(c, n); text_cat(t, n);
            text_cat(t, set.ch[c].mute ? " MUTED" : " LIVE");
            text_cat(t, " FX ");
            text_cat(t, nimb_fx_name(set.ch[c].fxtype[ui.slot < NIMB_SLOTS ? ui.slot : 0u]));
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* --------------------------------------------------------------- settings --- */

static void settings_defaults(void)
{
    nimb_engine_defaults(&set);
    set_dirty = 1;
}

static void settings_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || !nimb_engine_valid(&set))
        settings_defaults();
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

/* ------------------------------------------------------------------- input --- */

static void change_ch(int32_t d)
{
    char b[4];
    ui.ch = (ui.ch + d + (int32_t)NIMB_CH) % (int32_t)NIMB_CH;
    ui.pmode = 0;
    b[0] = (char)('1' + ui.ch);
    b[1] = 0;
    app_say("CHANNEL", b);
}

static void change_slot(int32_t d)
{
    char b[2];
    ui.slot = (ui.slot + d + (int32_t)NIMB_SLOTS) % (int32_t)NIMB_SLOTS;
    ui.pmode = 0;
    b[0] = (char)('1' + ui.slot);
    b[1] = 0;
    app_say("SLOT", b);
}

static void change_fx(int32_t d)
{
    int32_t t = (int32_t)set.ch[ui.ch].fxtype[ui.slot];
    t = (t + d + (int32_t)NIMB_FX_N) % (int32_t)NIMB_FX_N;
    set.ch[ui.ch].fxtype[ui.slot] = (uint8_t)t;
    nimb_fx_defaults((uint8_t)t, set.ch[ui.ch].fxparam[ui.slot]);
    settings_apply();
    app_say(nimb_fx_name((uint8_t)t), "");
}

static void change_param(int32_t enc, int32_t d)
{
    static const uint8_t map[4] = {0, 1, 2, 3};    /* K1..K4 -> input gain, low, mid, high */
    int32_t i = enc - EN_K1;
    int8_t *p;
    if (i < 0 || i > 3) return;
    if (ui.pmode) {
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
    i = map[i];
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
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k), c = k & (NIMB_CH - 1u);
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0;
            ui.last_key = (int32_t)k;
            if (k < 8u && (k & 4u)) {
                toggle_mute(c);
            } else if (!ui.hold) {
                nimb_engine_inject(c, v);
                ui.inj_flash[c] = 1;
                {
                    char a[4];
                    ch_text(c, a);
                    app_say("INJECT", a);
                }
            }
        } else if (!(keys & bit) && (ui.keys & bit)) {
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
            else if (k == B_ARP) {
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
                if (plat_ms() - ui.edit_t >= 600u) {
                    ui.pmode ^= 1u;
                    app_say("PARAM", ui.pmode ?
                        nimb_fx_name(set.ch[ui.ch].fxtype[ui.slot]) : "OFF");
                    ui.redraw = 1;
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

/* put at most max chars into d (which starts empty), for a fixed-width screen line */
static void putn(char *d, const char *s, uint32_t max)
{
    while (*d && max) { d++; max--; }
    while (*s && max) { *d++ = *s++; max--; }
    *d = 0;
}

/* One 48-row canvas is reused for five bands.  gfx.c keeps only that strip in
 * the pool; the LCD (and the host emulator's framebuffer) retains every row
 * once it has been blitted, so five blits fill the whole 240 x 240 screen. */
static void band_begin(void) { cv_begin(240, 48, C_BLACK); }

static void header_band(uint32_t now)
{
    char t[32], n[8];

    if (ui.pmode) {
        t[0] = 0;
        putn(t, "PARAM ", 24);
        putn(t, nimb_fx_name(set.ch[ui.ch].fxtype[ui.slot]), 24);
        cv_text(6, 1, &FONT_M, t, C_HI);
    } else if (now < ui.msg_until && ui.msg[0][0]) {
        cv_text(6, 1, &FONT_M, ui.msg[0], C_HI);
    } else {
        cv_text(6, 1, &FONT_M, "BOARD", C_HI);
    }
    if (set_dirty) cv_rect(230, 6, 4, 4, C_HI);
    cv_rect(4, 28, 232, 1, C_LINE);

    t[0] = 0;
    if (now < ui.msg_until && !ui.pmode && ui.msg[1][0]) {
        putn(t, ui.msg[1], 28);
    } else if (now < ui.msg_until && ui.msg[0][0]) {
        putn(t, ui.msg[0], 28);
        if (ui.msg[1][0]) {
            putn(t, " ", 28);
            putn(t, ui.msg[1], 28);
        }
    } else {
        putn(t, "FREE ", 28);
        int_text((int32_t)nimb_engine_mem_free(), n);
        putn(t, n, 28);
    }
    cv_text(6, 31, &FONT_S, t, C_AMB);
}

static void channel_band_cell(uint32_t c, int32_t x, uint32_t now)
{
    char t[32], n[8];
    uint16_t frame = (int32_t)c == ui.ch ? C_HI : set.ch[c].mute ? C_DIM : C_LINE;
    uint16_t ink = set.ch[c].mute ? C_DIM : C_WHITE;
    uint32_t s;

    box(x + 1, 0, 118, 24, C_LINE);
    cv_rect(x + 1, 0, 118, 1, frame);
    cv_rect(x + 1, 23, 118, 1, frame);
    cv_rect(x + 1, 0, 1, 24, frame);
    cv_rect(x + 118, 0, 1, 24, frame);
    ch_text(c, t);
    cv_text(x + 5, 0, &FONT_S, t, ink);
    int_text(set.ch[c].gain, n);
    cv_text(x + 34, 0, &FONT_S, n, C_HI);
    for (s = 0; s < NIMB_SLOTS; s++) {
        int32_t sx = x + 70 + (int32_t)s * 12;
        uint8_t on = set.ch[c].fxtype[s] != NIMB_FX_NONE && !set.ch[c].bypass[s];
        uint8_t sel = (int32_t)c == ui.ch && s == (uint32_t)ui.slot;
        box(sx, 2, 10, 10, sel ? C_HI : on ? C_AMB : C_DIM);
        if (sel && on) box(sx + 3, 5, 4, 4, C_BLACK);
    }
    t[0] = 'L';
    int_text(set.ch[c].low, n); putn(t, n, 32);
    putn(t, " M", 32); int_text(set.ch[c].mid, n); putn(t, n, 32);
    putn(t, " H", 32); int_text(set.ch[c].high, n); putn(t, n, 32);
    cv_text(x + 5, 12, &FONT_XS, t, C_GRAY);
    if (ui.inj_flash[c]) {
        if (now < ui.msg_until) cv_rect(x + 113, 4, 4, 4, C_HI);
        else ui.inj_flash[c] = 0;
    }
}

static void matrix_band(void)
{
    uint32_t c, s;
    char n[8];
    cv_text(6, 2, &FONT_S, "MATRIX", C_GRAY);
    for (s = 0; s < NIMB_CH; s++) {
        int_text((int32_t)s + 1, n);
        cv_text(64 + (int32_t)s * 40, 2, &FONT_S, n, C_GRAY);
    }
    for (c = 0; c < NIMB_CH; c++) {
        int32_t cy = 16 + (int32_t)c * 8;
        int_text((int32_t)c + 1, n);
        cv_text(32, cy, &FONT_S, n, C_GRAY);
        for (s = 0; s < NIMB_CH; s++) {
            int32_t v = set.matrix[c][s];
            int32_t x = 64 + (int32_t)s * 40;
            cv_rect(x, cy, 36, 7, C_DIM);
            if (v > 0) cv_rect(x, cy, (36 * v + 127) / 127, 7, C_AMB);
            else if (v < 0) cv_rect(x + 36 + (36 * v) / 127, cy, (-36 * v) / 127, 7, C_HI);
        }
    }
}

static void detail_band(void)
{
    char t[32], n[8];
    uint8_t type = set.ch[ui.ch].fxtype[ui.slot];
    uint8_t byp = set.ch[ui.ch].bypass[ui.slot];

    if (ui.pmode) {
        uint32_t i;
        for (i = 0; i < 4u; i++) {
            const char *pn = nimb_fx_param_name(type, i);
            int32_t x, y;
            if (!pn[0]) continue;
            x = 6 + (int32_t)(i & 1u) * 118;
            y = 2 + (int32_t)(i >> 1u) * 22;
            cv_text(x, y, &FONT_S, pn, C_GRAY);
            int_text(set.ch[ui.ch].fxparam[ui.slot][i], n);
            cv_text(x + 104 - text_w(&FONT_S, n), y, &FONT_S, n, C_HI);
        }
        return;
    }

    cv_text(6, 1, &FONT_M, nimb_fx_name(type), C_HI);
    cv_text(150, 1, &FONT_M, byp ? "BYP" : "ON", byp ? C_DIM : C_AMB);
    t[0] = 'C';
    int_text((int32_t)ui.ch + 1, n); putn(t, n, 32);
    putn(t, " S", 32); int_text((int32_t)ui.slot + 1, n); putn(t, n, 32);
    putn(t, " G", 32); int_text(set.ch[ui.ch].gain, n); putn(t, n, 32);
    putn(t, " O", 32); int_text(set.ch[ui.ch].out, n); putn(t, n, 32);
    putn(t, " P", 32); int_text(set.ch[ui.ch].pan, n); putn(t, n, 32);
    cv_text(6, 27, &FONT_S, t, C_GRAY);
}

static void draw(void)
{
    uint32_t now = plat_ms();

    band_begin();
    header_band(now);
    cv_blit(0, 0);

    band_begin();
    channel_band_cell(0, 0, now);
    channel_band_cell(1, 120, now);
    cv_blit(0, 48);

    band_begin();
    channel_band_cell(2, 0, now);
    channel_band_cell(3, 120, now);
    cv_blit(0, 96);

    band_begin();
    matrix_band();
    cv_blit(0, 144);

    band_begin();
    detail_band();
    cv_blit(0, 192);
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
    else if (!strcmp(what, "hold")) *got = ui.hold;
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

/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-202's screen, 240 x 240: a warm grey panel of black faders with coloured caps, white lettering, knobs, blue key
 * caps, a green-grey LCD with segment digits. An original layout: each page is one section of the panel, its four
 * controls over the four knobs. Only what changed is drawn. */
#pragma once
#include "tl_qr.h"

#define C_PAN RGB(106, 106, 98)                 /* the panel */
#define C_PAN2 RGB(78, 78, 73)                  /* its darker parts */
#define C_INK RGB(236, 236, 228)                /* the lettering */
#define C_SOFT RGB(158, 158, 148)               /* ticks, what is not chosen */
#define C_SLOT RGB(24, 24, 24)
#define C_CAP RGB(44, 44, 44)
#define C_ORG RGB(255, 150, 40)
#define C_GRN RGB(110, 224, 80)
#define C_BLU RGB(40, 116, 184)
#define C_LCD RGB(138, 152, 116)
#define C_GHO RGB(124, 138, 104)                /* a segment that is off */
#define C_SEG RGB(26, 34, 22)
#define C_RED RGB(230, 50, 40)

enum { PG_SEQ = 6, PG_GLO1, PG_GLO2, PG_SAVE, PG_NAME };
enum { W_SOUND = 1, W_TAPE, W_LOAD, W_NAME };
static uint32_t page, cursor, save_to, tape_to, want;
static uint32_t scr_head = 1, scr_seq = 1, scr_lcd = 1, page_new = 1;
static const char *msg;
static uint32_t msg_t;
static void say(const char *s) { msg = s; msg_t = fm1_ms; scr_lcd = 1; }
static void scr_all(void) { page_new = 1; }

enum { K_FADE, K_SW, K_KNOB, K_NONE };
typedef struct { const char *name; uint8_t kind, max; const char *lab[4]; } ctl_t;
static const ctl_t CTL[6][4] = {
    {{"RATE", K_FADE, 127, {0}}, {"DELAY", K_FADE, 127, {0}}, {"VCO MOD", K_FADE, 127, {0}}, {"RANGE", K_SW, 3, {"16'", "8'", "4'", "2'"}}},
    {{"WIDTH", K_FADE, 127, {0}}, {"PW BY", K_SW, 2, {"LFO", "MAN", "ENV"}}, {"TUNE", K_KNOB, 127, {0}}, {"PORTA", K_KNOB, 127, {0}}},
    {{"PULSE", K_FADE, 127, {0}}, {"SAW", K_FADE, 127, {0}}, {"SUB", K_FADE, 127, {0}}, {"OCT", K_SW, 2, {"-1", "-2", "-2P"}}},
    {{"FREQ", K_FADE, 127, {0}}, {"RES", K_FADE, 127, {0}}, {"ENV", K_FADE, 127, {0}}, {"MOD", K_FADE, 127, {0}}},
    {{"KYBD", K_FADE, 127, {0}}, {"VCA", K_SW, 1, {"ENV", "GATE"}}, {"ACCENT", K_KNOB, 127, {0}}, {"ACC TO", K_SW, 1, {"VCA", "BOTH"}}},
    {{"A", K_FADE, 127, {0}}, {"D", K_FADE, 127, {0}}, {"S", K_FADE, 127, {0}}, {"R", K_FADE, 127, {0}}},
};
static const ctl_t GLO[3][4] = {
    {{"TEMPO", K_KNOB, 0, {0}}, {"SYNC", K_SW, 1, {"AUTO", "INT"}}, {"CYCLE", K_SW, 1, {"OFF", "ON"}}, {"TRANSP", K_KNOB, 0, {0}}},
    {{"MIDI", K_KNOB, 0, {0}}, {"CH2 TO", K_SW, 2, {"INT", "MIDI", "BOTH"}}, {"GRID", K_SW, 3, {"1/16", "16T", "1/32", "FREE"}}, {"CLICK", K_SW, 1, {"OFF", "ON"}}},
    {{"SOUND", K_KNOB, 0, {0}}, {"TAPE", K_KNOB, 0, {0}}, {"", K_NONE, 0, {0}}, {"", K_NONE, 0, {0}}},
};
static const char *const SECT[6] = {"LFO", "PW", "MIX", "VCF", "VCA", "ENV"};

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v, uint32_t digits)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v || n < digits);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void cv_mid(int32_t x, int32_t w, int32_t y, const char *s, uint16_t c) { cv_text(x + (w - text_w(&FONT_S, s)) / 2, y, &FONT_S, s, c); }

/* seven segments, 13 x 24: bit 0 a (top), clockwise, 6 g (the middle) */
static void seg(int32_t x, int32_t y, uint32_t m)
{
    static const uint8_t R[7][4] = {{2, 0, 9, 3}, {10, 2, 3, 9}, {10, 13, 3, 9}, {2, 21, 9, 3}, {0, 13, 3, 9}, {0, 2, 3, 9}, {2, 11, 9, 2}};
    uint32_t i;
    for (i = 0; i < 7u; i++) cv_rect(x + R[i][0], y + R[i][1], R[i][2], R[i][3], m >> i & 1u ? C_SEG : C_GHO);
}
static const uint8_t DIG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static void seg_num(int32_t x, int32_t y, uint32_t v)   /* three digits, no leading zeros */
{
    seg(x, y, v >= 100u ? DIG[v / 100u % 10u] : 0u);
    seg(x + 16, y, v >= 10u ? DIG[v / 10u % 10u] : 0u);
    seg(x + 32, y, DIG[v % 10u]);
}
static void seg_note(int32_t x, int32_t y, uint32_t n)  /* C, a raised square for a sharp, the octave; --- a rest */
{
    static const uint8_t L[12] = {0x39, 0x39, 0x5E, 0x5E, 0x79, 0x71, 0x71, 0x3D, 0x3D, 0x77, 0x77, 0x7C};
    if (!n) { seg(x, y, 0x40); seg(x + 16, y, 0x40); seg(x + 32, y, 0x40); return; }
    seg(x, y, L[n % 12u]);
    seg(x + 16, y, 0x54Au >> (n % 12u) & 1u ? 0x63u : 0u);
    seg(x + 32, y, n >= 12u ? DIG[(n / 12u - 1u) % 10u] : 0x40u);
}

/* ---- a control: 60 x 116, canvas */
#define CT_Y 24
#define CT_H 116
static void draw_ctl(uint32_t col, const ctl_t *t, int32_t v, int32_t lo, int32_t hi, const char *val, uint16_t cap)
{
    int32_t i;
    cv_begin(60, CT_H, C_PAN);
    if (t->kind == K_NONE) { cv_blit(col * 60u, CT_Y); return; }
    cv_mid(0, 60, 2, t->name, C_INK);
    if (t->kind == K_FADE) {                    /* a slot of 74, ticks, the cap with its line */
        int32_t y = 90 - (v - lo) * 58 / (hi - lo);
        for (i = 0; i <= 10; i++) cv_rect(i % 5 ? 13 : 9, 32 + i * 58 / 10, i % 5 ? 34 : 42, 1, C_SOFT);
        cv_rect(26, 24, 8, 74, C_SLOT);
        cv_rect(18, y - 7, 24, 15, C_CAP);
        cv_rect(18, y - 7, 24, 2, C_PAN2);
        cv_rect(18, y - 1, 24, 3, cap);
    } else if (t->kind == K_SW) {               /* a slide switch, its positions beside it */
        int32_t n = t->max + 1, h = n * 18;
        int32_t y0 = 26 + (72 - h) / 2;
        cv_rect(5, y0, 14, h, C_SLOT);
        for (i = 0; i < n; i++) cv_text(25, y0 + (n - 1 - i) * 18 + 1, &FONT_S, t->lab[i], i == v ? C_WHITE : C_SOFT);
        i = y0 + (n - 1 - v) * 18;
        cv_rect(6, i + 1, 12, 16, C_PAN2);
        cv_rect(6, i + 8, 12, 2, C_ORG);
    } else {                                    /* a knob, 270 degrees */
        uint32_t a = 0xA0000000u - (uint32_t)((v - lo) * 256 / (hi - lo)) * 0xC00000u;   /* 225 deg .. -45 deg */
        int32_t cx = 30, cy = 60, dx = sine(a + 0x40000000u), dy = -sine(a), r, x;
        for (i = 0; i <= 10; i++) {
            uint32_t q = 0xA0000000u - (uint32_t)i * 322122547u;
            int32_t ex = sine(q + 0x40000000u), ey = -sine(q);
            cv_line(cx + ex * 23 / 32768, cy + ey * 23 / 32768, cx + ex * 26 / 32768, cy + ey * 26 / 32768, C_INK);
        }
        for (r = -19; r <= 19; r++) {
            for (x = 0; x * x + r * r <= 19 * 19 + 10; x++) {}
            cv_rect(cx - x + 1, cy + r, 2 * x - 1, 1, C_CAP);
        }
        for (r = -11; r <= 11; r++) {
            for (x = 0; x * x + r * r <= 11 * 11 + 6; x++) {}
            cv_rect(cx - x + 1, cy + r, 2 * x - 1, 1, C_SLOT);
        }
        for (i = -1; i <= 1; i++)
            cv_line(cx + dx * 6 / 32768 + (dy > 20000 || dy < -20000 ? i : 0), cy + dy * 6 / 32768 + (dy > 20000 || dy < -20000 ? 0 : i),
                    cx + dx * 18 / 32768 + (dy > 20000 || dy < -20000 ? i : 0), cy + dy * 18 / 32768 + (dy > 20000 || dy < -20000 ? 0 : i), C_ORG);
    }
    if (val) cv_mid(0, 60, 99, val, C_INK);
    cv_blit(col * 60u, CT_Y);
}

static void draw_page_ctl(uint32_t i)           /* control i of this page */
{
    char s[12];
    s[0] = 0;
    if (page < 6u) {
        const ctl_t *t = &CTL[page][i];
        uint32_t v = par[page * 4u + i];
        if (page == 1u && i == 2u) { int32_t c = ((int32_t)v - 64) * 100 / 64; char *p = s; *p++ = c < 0 ? '-' : '+'; put_u(p, (uint32_t)(c < 0 ? -c : c), 1); }
        else put_u(s, v, 1);
        draw_ctl(i, t, (int32_t)v, 0, t->max, t->kind == K_SW ? 0 : s, page == 2u ? C_GRN : C_ORG);
    } else if (page == PG_GLO1) {
        int32_t v = i == 0u ? set.tempo : i == 1u ? set.sync_int : i == 2u ? set.cycle : set.transpose;
        if (i == 0u) put_u(s, set.tempo, 1);
        if (i == 3u) { char *p = s; *p++ = v < 0 ? '-' : '+'; put_u(p, (uint32_t)(v < 0 ? -v : v), 1); }
        draw_ctl(i, &GLO[0][i], v, i == 0u ? 40 : i == 3u ? -12 : 0, i == 0u ? 300 : 12, i == 0u || i == 3u ? s : 0, C_ORG);
    } else if (page == PG_GLO2) {
        int32_t v = i == 0u ? set.pad[0] : i == 1u ? set.ch2out : i == 2u ? set.grid : set.click;
        if (i == 0u) { if (v) put_u(s, (uint32_t)v, 1); else put(s, "OMNI"); }
        draw_ctl(i, &GLO[1][i], v, 0, 16, i ? 0 : s, C_ORG);
    } else {
        char *p = put(s, i ? "TAPE " : "U");
        put_u(p, (i ? tape_to : save_to) + 1u, i ? 1 : 2);
        draw_ctl(i, &GLO[2][i], (int32_t)(i ? tape_to : save_to), 0, i ? 7 : 31, s, C_ORG);
    }
}

/* ---- the strips */
static void draw_batt(int32_t x, int32_t y)     /* 30 x 13: the level as a bar, red when low; a bolt on a computer's power */
{
    static const uint8_t BOLT[9] = {0x04, 0x0C, 0x18, 0x38, 0x7E, 0x1C, 0x18, 0x30, 0x20};
    int32_t i, k;
    cv_rect(x, y, 28, 13, C_INK);
    cv_rect(x + 28, y + 4, 2, 5, C_INK);
    cv_rect(x + 1, y + 1, 26, 11, C_SLOT);
    if (batt_px > 0) cv_rect(x + 2, y + 2, batt_px, 9, batt_usb || batt_px > 8 ? C_GRN : batt_px > 3 ? C_ORG : C_RED);
    if (batt_px == 0 && !batt_usb) cv_rect(x + 2, y + 2, 2, 9, C_RED);
    if (batt_usb)
        for (i = 0; i < 9; i++)
            for (k = 0; k < 8; k++)
                if (BOLT[i] >> (7 - k) & 1) {
                    int32_t px = x + 10 + k;
                    cv_rect(px, y + 2 + i, 1, 1, px < x + 2 + batt_px ? C_BLACK : C_WHITE);
                }
}
static void draw_head(void)                     /* 240 x 24: the name, the channel, the battery, the sound */
{
    char s[24], *p = s;
    cv_begin(240, 24, C_PAN2);
    cv_rect(0, 22, 240, 1, C_INK);
    cv_text(6, 3, &FONT_S, "FM-202", C_INK);
    cv_rect(60, 4, 34, 15, set.ch ? C_GRN : C_ORG);
    draw_batt(101, 5);
    cv_mid(60, 34, 3, set.ch ? "CH 2" : "CH 1", C_BLACK);
    *p++ = set.preset < NFACT ? 'F' : 'U';
    p = put_u(p, set.preset % NFACT + 1u, 2);
    *p++ = ' ';
    put(p, cur_name);
    cv_text(236 - text_w(&FONT_S, s), 3, &FONT_S, s, C_INK);
    cv_blit(0, 0);
}
static void draw_tabs(void)                     /* 240 x 20 at 140: the sections; the step on the SEQ page */
{
    uint32_t i;
    char s[40], *p;
    cv_begin(240, 20, C_PAN);
    if (page < 6u) {
        for (i = 0; i < 6u; i++) {
            if (i == page) cv_rect((int32_t)i * 40 + 2, 1, 36, 17, C_PAN2);
            cv_mid((int32_t)i * 40, 40, 1, SECT[i], i == page ? C_WHITE : C_SOFT);
            if (i == page) cv_rect((int32_t)i * 40 + 2, 17, 36, 2, C_ORG);
        }
    } else if (page == PG_SEQ) {
        uint32_t t = 0, n = seq_len[set.ch];
        for (i = 0; i < cursor && i < n; i++) t += seq_at(set.ch, i)->step;
        p = put_u(s, cursor + 1u, 3); *p++ = '/'; put_u(p, n, 3);
        cv_text(6, 1, &FONT_S, s, C_WHITE);
        p = put_u(put(s, "BAR "), t / 96u + 1u, 1); *p++ = '.'; put_u(p, t % 96u / 24u + 1u, 1);
        cv_mid(70, 90, 1, s, C_INK);
        p = put_u(s, seq_free(), 1); put(p, " FREE");
        cv_text(236 - text_w(&FONT_S, s), 1, &FONT_S, s, C_INK);
    } else if (page == PG_GLO2) {
        p = put(s, "MIDI, REC  2/2   DSP ");
        p = put_u(p, dsp_load, 1);
        *p++ = '%'; *p = 0;
        cv_mid(0, 240, 1, s, C_INK);
        dsp_load = 0;
    } else if (page == PG_SAVE) {               /* what the slot holds, and the way to its name */
        *s = 'U'; p = put_u(s + 1, save_to + 1u, 2); *p++ = ' ';
        for (i = 0; i < NAME_N && user[save_to].name[i]; i++) *p++ = user[save_to].name[i];
        *p = 0;
        cv_text(6, 1, &FONT_S, s, C_WHITE);
        cv_rect(160, 0, 80, 19, C_PAN2);
        cv_rect(161, 1, 77, 16, C_BLU);
        cv_mid(160, 80, 1, "EDIT NAME", C_WHITE);
    } else if (page == PG_NAME)
        cv_mid(0, 240, 1, "TYPE ON THE KEYS", C_INK);
    else
        cv_mid(0, 240, 1, "TEMPO AND CYCLE  1/2", C_INK);
    cv_blit(0, 140);
}
static void draw_lcd(uint32_t arm)              /* 240 x 56 at 161 */
{
    const char *const *l;
    static const char *const LP[3] = {"STEP", "PITCH", "TEMPO"}, *const LS[3] = {"PITCH", "STEP", "GATE"};
    uint32_t i, c = set.ch, run = clk_run, on[3];
    const char *an[3];
    cv_begin(240, 56, C_PAN);
    cv_rect(4, 0, 232, 56, C_SLOT);
    cv_rect(7, 3, 226, 50, C_LCD);
    if (msg) { cv_mid(7, 226, 20, msg, C_SEG); cv_blit(0, 161); return; }
    if (page == PG_NAME) {
        cv_text(14, 4, &FONT_S, "SELECT  MOVES", C_SEG);
        cv_text(14, 20, &FONT_S, "KNOB 1  TURNS THE LETTER", C_SEG);
        cv_text(14, 36, &FONT_S, "HOME    LEAVES IT AS IT WAS", C_SEG);
        cv_blit(0, 161);
        return;
    }
    if (page == PG_SEQ && (!run || seq_rec)) {
        step_t s = {0, 0, 0, 0};
        uint32_t k = seq_rec ? (rec.state == 2u ? rec.i : 0u) : cursor;
        if (k < seq_len[c]) s = *seq_at(c, k);
        l = LS;
        seg_note(14, 24, s.pitch);
        seg_num(74, 24, s.step);
        seg_num(134, 24, s.pitch ? s.gate : 0u);
        an[0] = "ACC"; on[0] = s.fl & STEP_ACC; an[1] = "PORTA"; on[1] = s.fl & STEP_POR; an[2] = "REC"; on[2] = arm || seq_rec;
    } else {
        uint32_t k = seq_pos[c];
        l = LP;
        seg_num(14, 24, (run ? k + 1u : 0u) % 1000u);
        seg_note(74, 24, snd_note[c] ? snd_note[c] : run && k < seq_len[c] ? seq_at(c, k)->pitch : 0u);
        seg_num(134, 24, (clock_bpm10() + 5u) / 10u);
        an[0] = "PLAY"; on[0] = run; an[1] = "CYCLE"; on[1] = set.cycle; an[2] = clk_ext() ? "EXT" : "REC"; on[2] = clk_ext() || arm || seq_rec;
    }
    for (i = 0; i < 3u; i++) {
        cv_mid(14 + (int32_t)i * 60, 45, 5, l[i], C_SEG);
        cv_text(189, 4 + (int32_t)i * 16, &FONT_S, an[i], on[i] ? C_SEG : C_GHO);
    }
    cv_blit(0, 161);
}
static void draw_hint(void)                     /* 240 x 22 at 218: blue key caps, what the buttons do here */
{
    static const char *const H[6][3] = {{"SEQ STEPS", "GLO SETUP", "SAVE TAPE"}, {"SEL INS", "FX DEL", "EDIT REST"},
                                        {"SEL TAP", "GLO NEXT", "HOME"}, {"SAVE SND", "REC TAPE", "PLAY LOAD"}, {"EDIT TAP", "KEYS NOTES", "PLAY END"},
                                        {"SAVE KEEP", "FX DEL", "SEL abc 1"}};
    const char *const *h = H[page < 6u ? 0 : page == PG_SEQ ? (seq_rec ? 4 : 1) : page == PG_SAVE ? 3 : page == PG_NAME ? 5 : 2];
    uint32_t i;
    cv_begin(240, 23, C_PAN);
    for (i = 0; i < 3u; i++) {
        int32_t x = (int32_t)i * 80;
        cv_rect(x, 2, 80, 19, C_PAN2);
        cv_rect(x + 1, 3, 77, 16, C_BLU);
        cv_mid(x, 80, 3, h[i], C_WHITE);
    }
    cv_blit(0, 217);
}
static void draw_roll(void)                     /* 240 x 116: the line around the cursor, two bars wide */
{
    uint32_t c = set.ch, n = seq_len[c], i, first = cursor > 6u ? cursor - 6u : 0u, lo = 127, hi = 0, t = 0, bar = 0;
    int32_t x, span;
    cv_begin(240, CT_H, C_PAN);
    cv_rect(4, 4, 232, 108, C_SLOT);
    for (i = 0; i < first; i++) t += seq_at(c, i)->step;
    bar = t;
    for (i = first, x = 8; i < n && x < 232; i++) {
        step_t s = *seq_at(c, i);
        if (s.pitch) { if (s.pitch < lo) lo = s.pitch; if (s.pitch > hi) hi = s.pitch; }
        x += s.step * 7 / 6;
    }
    if (hi < lo) lo = hi = 60;
    span = (int32_t)(hi - lo) < 12 ? 12 : (int32_t)(hi - lo);
    for (i = 0; i < 9u; i++) {                  /* beats and bars */
        int32_t bx = 8 + ((int32_t)((bar + 23u) / 24u * 24u + i * 24u - bar) * 7) / 6;
        if (bx < 234) cv_rect(bx, 6, 1, 104, ((bar + 23u) / 24u + i) % 4u ? RGB(48, 48, 46) : C_SOFT);
    }
    for (i = first, x = 8; i < n && x < 234; i++) {
        step_t s = *seq_at(c, i);
        int32_t w = s.step * 7 / 6, g = s.gate * 7 / 6, y = 90 - ((int32_t)s.pitch - (int32_t)lo) * 78 / span;
        if (w < 2) w = 2;
        if (g < 1) g = 1;
        if (x + w > 234) w = 234 - x;
        if (g > w) g = w;
        if (i == cursor) cv_rect(x, 6, w, 104, RGB(62, 62, 58));
        if (s.pitch) {
            cv_rect(x, y, w - 1, 8, C_PAN);     /* the step, the gate in it */
            cv_rect(x, y, g < w ? g : w - 1, 8, s.fl & STEP_ACC ? C_ORG : c ? C_GRN : C_INK);
            if (s.fl & STEP_POR) cv_line(x - 5, y + 14, x + 3, y + 9, C_BLU);
        } else cv_rect(x + 1, 104, w > 3 ? w - 2 : 1, 2, C_SOFT);
        x += w;
    }
    if (cursor >= n && x < 230) cv_rect(x + 2, 20, 2, 76, C_RED);   /* the end: the next key goes here */
    if (!n) cv_mid(0, 240, 44, "PRESS REC, THEN KEYS", C_INK);
    cv_blit(0, CT_Y);
}

/* ---- the start: the name in big letters, who made it, a row of faders. Any key, button or knob ends it */
static uint32_t splash = 1;
static void big_text(int32_t x, int32_t y, const char *s, uint16_t c)   /* FONT_L twice as big, canvas */
{
    const felucca_font_t *f = &FONT_L;
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), gx, gy, w = f->bw[gi], bpr = (w + 1u) / 2u;
        const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t v = gd[gy * bpr + gx / 2u];
                if (((gx & 1u) ? (v & 15u) : (v >> 4)) > 7u)
                    cv_rect(x + 2 * ((int32_t)gx - f->pad), y + 2 * (int32_t)gy, 2, 2, c);
            }
        x += 2 * f->adv[gi];
    }
}
static void draw_splash(void)
{
    static const uint8_t F[8] = {20, 34, 12, 40, 26, 8, 30, 18};   /* where the caps stand */
    int32_t i;
    lcd_fill(0, 0, 240, 240, C_PAN);
    cv_begin(240, 124, C_PAN);
    big_text((240 - 2 * text_w(&FONT_L, "FM-202")) / 2, 30, "FM-202", C_INK);
    cv_rect(24, 96, 192, 2, C_ORG);
    cv_mid(0, 240, 104, "by drip-133", C_INK);
    cv_blit(0, 16);
    cv_begin(240, 72, C_PAN);
    for (i = 0; i < 8; i++) {
        int32_t x = 24 + i * 25;
        cv_rect(x + 5, 4, 7, 60, C_SLOT);
        cv_rect(x, F[i], 17, 14, C_CAP);
        cv_rect(x, F[i], 17, 2, C_PAN2);
        cv_rect(x, F[i] + 6, 17, 3, i >= 3 && i <= 5 ? C_GRN : C_ORG);
    }
    cv_blit(0, 152);
}

/* ---- HOME held for 5 s: the QR code, 6 pixels a module, black on white with the quiet zone a phone needs */
static uint32_t qr_on;
static void draw_qr(void)
{
    uint32_t r, c;
    lcd_fill(0, 0, 240, 240, C_WHITE);
    for (r = 0; r < QR_N; r++) {
        cv_begin(QR_N * 6u, 6, C_WHITE);
        for (c = 0; c < QR_N; c++) if (QR[r] >> (QR_N - 1u - c) & 1u) cv_rect((int32_t)c * 6, 0, 6, 6, C_BLACK);
        cv_blit(33, 33u + r * 6u);
    }
}

static void draw_name(void)                     /* 240 x 116: the name in eight cells, the keyboard with its letters */
{
    static const uint8_t BLACK[27] = {0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0};   /* F3 .. G5 */
    char s[16], *p;
    uint32_t i, pass, w;
    cv_begin(240, CT_H, C_PAN);
    p = put_u(put(s, "NAME OF U"), nm.slot + 1u, 2); (void)p;
    cv_text(12, 1, &FONT_S, s, C_INK);
    cv_text(204, 1, &FONT_S, NM_SET_NAME[nm.set], C_ORG);
    for (i = 0; i < NAME_N; i++) {              /* the cells: marked while fresh, the cursor orange below */
        int32_t x = 12 + (int32_t)i * 27;
        uint32_t mark = nm.fresh && i < nm.len;
        char c[2] = {nm.s[i], 0};
        cv_rect(x, 18, 25, 34, mark ? C_BLU : C_SLOT);
        if (c[0]) cv_text(x + 5, 19, &FONT_L, c, C_WHITE);
        if (i == nm.cur && !nm.fresh) cv_rect(x, 53, 25, 3, C_ORG);
    }
    for (pass = 0; pass < 2u; pass++)           /* white keys, then the black ones over them */
        for (i = w = 0; i < 27u; i++) {
            char c[2] = {NM_SET[nm.set][i], 0};
            if (!BLACK[i]) {
                if (!pass) {
                    int32_t x = (int32_t)w * 15;
                    cv_rect(x, 62, 14, 54, C_INK);
                    if (c[0] != ' ') cv_text(x + 3, 99, &FONT_S, c, C_BLACK);
                    else cv_rect(x + 3, 110, 8, 2, C_BLACK);
                }
                w++;
            } else if (pass) {
                int32_t x = (int32_t)w * 15 - 6;
                cv_rect(x, 62, 11, 33, C_SLOT);
                cv_text(x + 2, 77, &FONT_S, c, C_WHITE);
            }
        }
    cv_blit(0, CT_Y);
}

static void scr_draw(uint32_t arm)
{
    static uint32_t page_was = ~0u, lcd_was, t_lcd, rec_was, t_dsp;
    static int32_t val_was[4];
    uint32_t i, k, h;
    if (qr_on) {
        if (page_new) { page_new = 0; draw_qr(); }
        return;
    }
    if (splash) {
        if (page_new) { page_new = 0; draw_splash(); }
        return;
    }
    if (msg && fm1_ms - msg_t > 1400u) { msg = 0; scr_lcd = 1; }
    if (page != page_was || page_new || rec_was != seq_rec) {
        if (page_new) lcd_fill(0, 0, 240, 240, C_PAN);
        if (page_new) scr_head = 1;
        page_new = 0; page_was = page; rec_was = seq_rec;
        for (i = 0; i < 4u; i++) val_was[i] = -99999;
        panel_dirty = scr_seq = scr_lcd = nm_draw = 1;
        draw_tabs();
        draw_hint();
    }
    if (scr_head) { scr_head = 0; draw_head(); }
    if (page == PG_SEQ) {
        if (seq_rec && rec.state == 2u && cursor != rec.i) { cursor = rec.i; scr_seq = 1; }
        if (scr_seq) { scr_seq = 0; draw_roll(); draw_tabs(); scr_lcd = 1; }
    } else if (page == PG_NAME) {
        if (nm_draw) { nm_draw = 0; draw_name(); }
    } else if (panel_dirty) {
        panel_dirty = 0;
        if (page == PG_SAVE) draw_tabs();
        for (i = 0; i < 4u; i++) {
            int32_t v = page < 6u ? par[page * 4u + i]
                      : page == PG_GLO1 ? (i == 0u ? set.tempo : i == 1u ? set.sync_int : i == 2u ? set.cycle : set.transpose)
                      : page == PG_GLO2 ? (i == 0u ? set.pad[0] : i == 1u ? set.ch2out : i == 2u ? set.grid : set.click)
                      : i == 0u ? (int32_t)save_to : i == 1u ? (int32_t)tape_to : 0;
            if (v != val_was[i]) { val_was[i] = v; draw_page_ctl(i); }
        }
    }
    if (page == PG_GLO2 && fm1_ms - t_dsp > 1000u) { t_dsp = fm1_ms; draw_tabs(); }
    k = clk_run | seq_pos[set.ch] << 1 | snd_note[set.ch] << 13 | (uint32_t)clk_ext() << 20 | arm << 21 | (uint32_t)set.cycle << 22;
    h = (clock_bpm10() + 5u) / 10u;
    k ^= h << 23;
    if (scr_lcd || (k != lcd_was && fm1_ms - t_lcd > 40u)) { scr_lcd = 0; lcd_was = k; t_lcd = fm1_ms; draw_lcd(arm); }
}

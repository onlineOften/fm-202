/* SPDX-License-Identifier: GPL-3.0-only */
/* Naming a sound of the user bank. The 27 keys type: A..Z and a space (SEL: small letters, then figures and signs); KNOB 1
 * turns the letter under the cursor. A copy is edited; the slot changes only when SAVE keeps it. */
#pragma once
#define NAME_N 8u

static struct {
    char s[NAME_N + 1u];                        /* the text, no gaps past its end */
    uint8_t len, cur, set, fresh, slot;         /* cur: 0..len; fresh: nothing typed yet, the old name is marked: typing replaces it */
} nm;
static uint32_t nm_draw;

static const char NM_SET[3][28] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ ", "abcdefghijklmnopqrstuvwxyz ", "0123456789-+.,&#/!?*()'=:_ "};
static const char *const NM_SET_NAME[3] = {"ABC", "abc", "123"};

static void nm_open(uint32_t slot, const char *old)
{
    uint32_t i;
    for (i = 0; i < NAME_N && old[i]; i++) nm.s[i] = old[i];
    nm.len = nm.cur = (uint8_t)i;
    for (; i <= NAME_N; i++) nm.s[i] = 0;
    nm.set = 0; nm.fresh = nm.len != 0; nm.slot = (uint8_t)slot;
    nm_draw = 1;
}
static void nm_clear(void)
{
    uint32_t i;
    for (i = 0; i <= NAME_N; i++) nm.s[i] = 0;
    nm.len = nm.cur = nm.fresh = 0;
}
static void nm_type(uint32_t key)               /* key 0..26: writes at the cursor, over what is there, and moves on */
{
    if (key > 26u) return;
    if (nm.fresh) nm_clear();
    if (nm.cur >= NAME_N) return;
    nm.s[nm.cur++] = NM_SET[nm.set][key];
    if (nm.cur > nm.len) nm.len = nm.cur;
    nm_draw = 1;
}
static void nm_del(void)                        /* the letter before the cursor; the whole name while it is marked */
{
    uint32_t i;
    if (nm.fresh) nm_clear();
    else if (nm.cur) {
        for (i = nm.cur - 1u; i < NAME_N; i++) nm.s[i] = nm.s[i + 1u];
        nm.cur--; nm.len--;
    }
    nm_draw = 1;
}
static void nm_move(int32_t d)
{
    int32_t c = (int32_t)nm.cur + d;
    nm.cur = (uint8_t)(c < 0 ? 0 : c > nm.len ? nm.len : c);
    nm.fresh = 0;
    nm_draw = 1;
}
static void nm_turn(int32_t d)                  /* through all the signs, round and round; past the end: a new letter */
{
    int32_t i, at = -1;
    if (nm.fresh) { nm.fresh = 0; nm.cur = 0; }
    if (nm.cur >= NAME_N) nm.cur = NAME_N - 1u;
    if (nm.cur < nm.len)
        for (i = 0; i < 79 && at < 0; i++) if ((i < 78 ? NM_SET[i / 26][i % 26] : ' ') == nm.s[nm.cur]) at = i;
    if (at < 0) { at = d > 0 ? -1 : 0; }
    at = ((at + d) % 79 + 79) % 79;
    nm.s[nm.cur] = at < 78 ? NM_SET[at / 26][at % 26] : ' ';
    if (nm.cur >= nm.len) nm.len = (uint8_t)(nm.cur + 1u);
    nm_draw = 1;
}
static void nm_trim(void)                       /* spaces at the end go; nothing left: NO NAME */
{
    static const char NONE[] = "NO NAME";
    uint32_t i;
    while (nm.len && nm.s[nm.len - 1u] == ' ') nm.s[--nm.len] = 0;
    if (!nm.len) { for (i = 0; NONE[i]; i++) nm.s[i] = NONE[i]; nm.len = (uint8_t)i; }
    nm.cur = nm.len; nm.fresh = 0;
}

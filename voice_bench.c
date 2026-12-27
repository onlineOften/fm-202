/* SPDX-License-Identifier: GPL-3.0-only */
/* The voice alone, for tests/voice_test.py: voice_bench NOTE GATE_MS TOTAL_MS p0..p23 [NOTE2] > int32 samples (NOTE2: a legato glide at 100 ms) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../firmware/gen/tl_tables.h"
#include "../firmware/src/tl_voice.h"
int main(int c, char **a)
{
    static vox_t v; static uint8_t p[NPAR]; uint32_t t, i, n = (uint32_t)atoi(a[3]) * 441 / 160, off = (uint32_t)atoi(a[2]) * 441 / 160;
    for (i = 0; i < NPAR; i++) p[i] = (uint8_t)atoi(a[4 + i]);
    v.rnd = 1;
    for (t = 0; t < 100; t++) { int32_t m[VCTL] = {0}; vox_render(&v, p, 0, m); }   /* (the smoothed controls settle) */
    vox_on(&v, (uint32_t)atoi(a[1]), getenv("ACC") != 0, 0, 0, 0);
    for (t = 0; t < n; t++) {
        int32_t m[VCTL] = {0};
        if (t == off) vox_off(&v);
        if (c > 28 && t == 276) vox_on(&v, (uint32_t)atoi(a[28]), 0, 1, 1, 0);
        vox_render(&v, p, 0, m);
        fwrite(m, 4, VCTL, stdout);
    }
    return 0;
}

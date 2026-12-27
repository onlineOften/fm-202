#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Constants of the FM-202 voice (no float on the chip): writes firmware/gen/tl_tables.h"""
from math import tan, pi, exp, log
from pathlib import Path
FS, OS, CTL = 44100, 2, 16
FS2 = FS * OS
CT = CTL / FS                                   # a control step, s
def arr(t, n, v):
    s = f"static const {t} {n}[{len(v)}] = {{\n"
    for i in range(0, len(v), 8):
        s += "    " + ", ".join(f"{int(x)}u" for x in v[i:i + 8]) + ",\n"
    return s + "};\n"
def exp_t(lo, hi, i): return lo * (hi / lo) ** (i / 127)
k = lambda tau: min((1 << 30), round((1 << 30) * (1 - exp(-CT / tau))))
out = "/* made by tools/gen_tables.py: do not edit */\n#pragma once\n#include <stdint.h>\n"
out += "/* phase step at 88.2 kHz, one octave from MIDI 120 in 1/16 semitones */\n"
out += arr("uint32_t", "T_INC", [round(440 * 2 ** ((120 + i / 16 - 69) / 12) * 2 ** 32 / FS2) for i in range(193)])
out += "/* filter: g/(1+g), g = tan(pi f / 88200), Q30, f = 10 Hz * 2^(i/32) */\n"
def G(i):
    g = tan(pi * min(10 * 2 ** (i / 32), 20500) / FS2)
    return round((1 << 30) * g / (1 + g))
out += arr("uint32_t", "T_G", [G(i) for i in range(11 * 32 + 2)])
out += "/* envelope: attack 2 ms..1.5 s (to the top), decay 2 ms..5 s, release 1 ms..5 s (to 5 %), step per 16 frames, Q30 */\n"
out += arr("uint32_t", "T_ATK", [k(exp_t(.002, 1.5, i) / log(3)) for i in range(128)])
out += arr("uint32_t", "T_DEC", [k(exp_t(.002, 5, i) / 3) for i in range(128)])
out += arr("uint32_t", "T_REL", [k(exp_t(.001, 5, i) / 3) for i in range(128)])
out += "/* portamento 0..2 s (to 5 %), Q30 */\n"
out += arr("uint32_t", "T_POR", [1 << 30] + [k(exp_t(.005, 2, i) / 3) for i in range(1, 128)])
out += "/* LFO 0.1..30 Hz, phase step per 16 frames */\n"
out += arr("uint32_t", "T_LFO", [round(exp_t(.1, 30, i) * CT * 2 ** 32) for i in range(128)])
(Path(__file__).resolve().parents[1] / "firmware/gen/tl_tables.h").write_text(out)

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""a random player: fuzz.py SEED > script"""
import random, sys
r = random.Random(int(sys.argv[1])); t = 100
while t < 60000:
    t += r.choice([1, 3, 20, 90, 300]); k = r.random()
    if k < .35: print(t, "keys", r.getrandbits(27) & r.getrandbits(27) & r.getrandbits(27))
    elif k < .6: print(t, "btn", r.randrange(14))
    elif k < .63: b = r.randrange(14); print(t, "btndown", b); t += 1400; print(t, "btnup", b)
    elif k < .92: print(t, "enc", r.randrange(7), r.choice([-9, -3, -1, 1, 3, 9]))
    else: print(t, "midi", r.choice([0x90, 0x80, 0xB0, 0xE0, 0xC0]), r.randrange(128), r.randrange(128))
    if r.random() < .02: print(t, "batt", r.randrange(400, 700))
print(t + 100, "end")

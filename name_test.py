#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Naming user sounds, and the battery bar, through the whole firmware (tests/run_host.sh first)."""
import re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; X = R / "build/host/fm202"; O = R / "build/host/name"; bad = 0
SET = ["ABCDEFGHIJKLMNOPQRSTUVWXYZ ", "0123456789-+.,&#/!?*()'=:_ "]
SAVE, EDIT, FX, SEL, HOME, OCTDN, PLAY = 9, 6, 2, 3, 8, 0, 12
class S:
    def __init__(s): s.t = 3000; s.l = []
    def ev(s, e, w=60): s.l.append(f"{s.t} {e}"); s.t += w; return s
    def btn(s, *b):
        for x in b: s.ev(f"btn {x}")
        return s
    def enc(s, e, n): return s.ev(f"enc {e} {n}")
    def typ(s, txt, st=0):
        for c in txt: s.ev(f"keys {1 << SET[st].index(c)}", 40).ev("keys 0", 40)
        return s
    def wait(s, ms): s.t += ms; return s
    def run(s):
        s.wait(200).ev("dump").ev("end"); f = O.with_suffix(".txt"); f.write_text("\n".join(s.l) + "\n")
        o = subprocess.run([str(X), str(O), str(f)], check=True, capture_output=True, text=True).stdout
        m = re.findall(r"dump now=(...) \[(.*?)\] page=(\d+) batt=(-?\d+) usb=(\d)", o)
        return m, dict(re.findall(r"dump (U\d\d) \[(.*?)\]", o)), dict(re.findall(r"dump (U\d\d) \[.*?\] (\w+)", o)), o
def ok(c, n, *x):
    global bad; bad += not c; print("  ok   " if c else "  FAIL ", n, *(() if c else x))
def slot(s, n): return s.btn(SAVE).enc(2, n - 1)      # the SAVE page, slot n
m, n, h, o = slot(S(), 5).btn(EDIT).typ("ACID LINE").btn(SAVE).wait(300).run()
ok(n["U05"] == "ACID LIN" and n["U04"] == "INIT", "typed over the old name, 8 letters at most", n)
ok(m[-1][:2] == ("F01", "ROOTS"), "the playing factory sound keeps its name", m)
ok("90" not in re.findall(r"MIDI out (\w\w)", o), "typing sends no notes")
init = h["U01"]; ok(h["U05"] == init, "naming leaves the slot's sound alone")
m, n, h, _ = S().btn(SAVE, SAVE).wait(300).ev("dump").btn(EDIT).typ("MY").btn(SEL, SEL).typ("-1", 1).btn(SAVE).wait(300).run()
ok(m[-1][:2] == ("U01", "MY-1") and n["U01"] == "MY-1", "save a sound, name it: the header follows at once", m)
ok(h["U01"] != init, "the saved sound is still in its slot")
m, n, h, _ = S().btn(SAVE, SAVE).wait(300).btn(EDIT).typ("WRONG").btn(HOME).wait(300).run()
ok(n["U01"] == "ROOTS" and m[-1][1] == "ROOTS" and m[-1][2] == "9", "HOME leaves the old name", n["U01"], m)
_, n, _, _ = S().btn(SAVE, SAVE).wait(300).btn(EDIT, OCTDN).btn(FX).btn(SAVE).wait(300).run()
ok(n["U01"] == "ROOS", "cursor back, delete one letter", n["U01"])
_, n, _, _ = S().btn(SAVE, SAVE).wait(300).btn(EDIT).enc(0, -5).enc(2, 1).btn(SAVE).wait(300).run()
ok(n["U01"] == "SOOTS", "SELECT to the first letter, KNOB 1 turns it", n["U01"])
_, n, _, _ = S().btn(SAVE).btn(EDIT, FX, SAVE).wait(300).run()
ok(n["U01"] == "NO NAME", "an empty name becomes NO NAME", n["U01"])
_, n, _, _ = S().btn(SAVE).btn(EDIT).typ("AB  ").btn(SAVE).wait(300).run(); ok(n["U01"] == "AB", "spaces at the end go", repr(n["U01"]))
s = S()
for i in range(32): (slot(s, 1) if not i else s.enc(2, 1)).btn(EDIT).typ("N" + chr(65 + i % 26)).btn(SAVE).wait(300)
_, n, h, _ = s.run(); ok([n[f"U{i + 1:02}"] for i in range(32)] == ["N" + chr(65 + i % 26) for i in range(32)] and set(h.values()) == {init}, "all 32 slots, each its own name", n)
m, n, _, _ = S().btn(PLAY).wait(500).btn(SAVE).btn(EDIT).typ("LIVE").btn(SAVE).wait(6500).run(); ok(n["U01"] == "LIVE", "naming while the sequence plays: it stops, then saves", n["U01"])
m, _, _, _ = S().btn(SAVE).enc(0, 3).enc(5, 9).enc(4, 9).btn(HOME).wait(100).run(); ok(m[-1][2] == "3", "idle knobs do not come out on the next page", m)
for raw, want in ((620, 24), (591, 24), (561, 16), (531, 8), (501, 0), (450, 0)):
    m, *_ = S().ev(f"batt {raw}").wait(30000).run(); ok(abs(int(m[-1][3]) - want) <= 1, f"battery reading {raw}: {m[-1][3]} of 24")
s = S().ev("batt 561").wait(20000); L = []
for i in range(40): s.ev(f"batt {561 + (i % 2) * 5 - 2}", 500).ev("dump", 10)
m, *_ = s.run(); ok(len({x[3] for x in m}) == 1, "a noisy reading: the bar stands still", {x[3] for x in m})
m, *_ = S().ev("dump").ev("usb 1").wait(50).ev("dump").ev("usb 0").wait(50).run(); ok([x[4] for x in m] == ["0", "1", "0"], "a computer's power shows and goes")
sys.exit(bool(bad))

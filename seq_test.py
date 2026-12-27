#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The sequencer through the whole firmware, by the MIDI it sends (tests/run_host.sh first)."""
import re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; X = R / "build/host/fm202"; bad = 0
def notes(script, t0, t1):
    o = subprocess.run([str(X), str(R / "build/host/seqtest"), str(R / "tests/scripts" / script)], capture_output=True, text=True, check=True).stdout
    ev = [(int(a), b, int(c)) for a, b, c in re.findall(r"^\s*(\d+) ms  MIDI out (90|80) (\d+) ", o, re.M) if t0 <= int(a) < t1]
    on = [(t, n) for t, k, n in ev if k == "90"]
    return on, [(t - s, n) for s, n in on for t in [min([t for t, k, m in ev if k == "80" and m == n and t > s] or [99999])]]
def check(name, got, want, tol=14):
    global bad
    on, ln = got; t0 = on[0][0] if on else 0
    ok = [n for _, n in on] == [w[1] for w in want] and all(abs(t - t0 - w[0]) <= tol for (t, _), w in zip(on, want)) \
        and all(abs(l - w[2]) <= tol for (l, _), w in zip(ln, want))
    bad += not ok; print("  ok   " if ok else "  FAIL ", name, "" if ok else (on, ln))
# (on at, note, length) in ms at 120 BPM: a tick is 20.8 ms
check("steps written by hand play once: STEP 24, GATE 12, a rest", notes("seq.txt", 3900, 6500), [(0, 57, 250), (500, 59, 250), (1500, 60, 250)])
check("a real-time take comes back, legato kept", notes("seq.txt", 11400, 13400), [(0, 53, 200), (500, 55, 200), (1000, 57, 500), (1500, 60, 200)], 22)
check("TAP gives written pitches their rhythm", notes("tap.txt", 8900, 10900), [(0, 57, 396), (750, 59, 104), (1000, 60, 104), (1250, 62, 458)], 26)
print("ALL OK" if not bad else f"{bad} FAILED"); sys.exit(bool(bad))

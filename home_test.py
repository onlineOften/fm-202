#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""HOME: a press never shows the QR code, 5 s held do, letting go keeps it, any button closes it (run_host.sh first)."""
import subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; X = R / "build/host/fm202"; O = R / "build/host/home"; bad = 0
def qr(t):                                      # the screen's corners are white only behind the QR code
    d = Path(f"{O}-{t}.ppm").read_bytes()[-240 * 240 * 3:]; return d[:3] == d[-3:] == b"\xff\xff\xff"
def run(ev, shots):
    s = O.with_suffix(".txt"); s.write_text("\n".join([*ev, *[f"{t} shot" for t in shots], f"{max(shots) + 50} end"]) + "\n")
    subprocess.run([str(X), str(O), str(s)], check=True, capture_output=True); return [qr(t) for t in shots]
def ok(c, s):
    global bad; bad += not c; print("  ok   " if c else "  FAIL ", s)
for hold in (0, 60, 500, 2000, 4900):           # pressed on odd and even milliseconds, from every page
    r = []
    for t in (3500, 3501, 3502, 3503):
        for page in (4, 11, 7, 9):
            sh = [t + 7, t + max(hold, 20) - 10, t + hold + 40, t + hold + 5600]
            r += run([f"3100 btn {page}", *([f"{t} btndown 8", f"{t + hold} btnup 8"] if hold else [f"{t} btn 8"])], sorted(set(sh)))
    ok(not any(r), f"HOME for {hold} ms: no QR code")
for t in (3500, 3501):
    a = run([f"{t} btndown 8", f"{t + 6000} btnup 8", f"{t + 9000} btn 8"], [t + 4950, t + 5050, t + 5950, t + 8900, t + 9100, t + 14500])
    ok(a == [False, True, True, True, False, False], f"HOME held from {t}: shown at 5 s, stays after letting go, a press closes it and it stays closed")
a = run([f"{t} btn 8" for t in range(3500, 9500, 200)], [6000, 9000, 9600]); ok(not any(a), "HOME tapped again and again: no QR code")
sys.exit(bool(bad))

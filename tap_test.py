#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SEL taps the tempo on both GLO pages and stays there (tests/run_host.sh first)."""
import re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]; X = R / "build/host/fm202"; O = R / "build/host/tapt"; bad = 0
for glo, page in ((1, 7), (2, 8)):
    for ms, bpm in ((400, 150), (600, 100)):
        l = [f"{3000 + i * 100} btn 7" for i in range(glo)] + [f"{4000 + i * ms} btn 3" for i in range(6)] + ["8000 dump", "8100 end"]
        O.with_suffix(".txt").write_text("\n".join(l) + "\n")
        o = subprocess.run([str(X), str(O), str(O.with_suffix(".txt"))], check=True, capture_output=True, text=True).stdout
        p, t = map(int, re.search(r"page=(\d+) .*tempo=(\d+)", o).groups()); ok = p == page and abs(t - bpm) <= 1; bad += not ok
        print("  ok   " if ok else "  FAIL ", f"GLO page {glo}, a tap every {ms} ms: page {p}, tempo {t}")
sys.exit(bool(bad))

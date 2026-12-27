#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measures the voice against its specification. Needs numpy."""
import os, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parents[1]; X = R / "build/host/voice_bench"; X.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(["gcc", "-O2", "-fsanitize=signed-integer-overflow,shift-exponent,bounds,integer-divide-by-zero", "-fno-sanitize-recover=all", "-I" + str(R / "firmware/gen"), "-o", str(X), str(R / "tests/voice_bench.c")], check=True)
N = "LRATE LDELAY VMOD RANGE PW PWSRC TUNE PORTA PULSE SAW SUB SUBTYPE FREQ RES FENV FMOD KYBD VCA ACC ACCDST A D S R".split()
FS = 44100; bad = 0
def run(note=57, gate=2000, total=2000, n2=None, acc=False, **k):
    p = dict.fromkeys(N, 0); p.update(RANGE=1, PWSRC=1, TUNE=64, VCA=1, FREQ=127, S=127); p.update(k)
    e = dict(os.environ); e.pop("ACC", None)
    if acc: e["ACC"] = "1"
    r = subprocess.run([str(X), str(note), str(gate), str(total), *[str(p[n]) for n in N], *([str(n2)] if n2 else [])], capture_output=True, env=e)
    if r.returncode: raise SystemExit(r.stderr.decode())
    return np.frombuffer(r.stdout, "<i4").astype(float) / 32768
def ok(c, s):
    global bad; bad += not c; print("  ok   " if c else "  FAIL ", s)
def spec(x):
    x = x[FS // 2:]; w = np.blackman(len(x)); return np.abs(np.fft.rfft(x * w)) / w.sum() * 2, np.fft.rfftfreq(len(x), 1 / FS)
def peak(x, lo=5):
    s, f = spec(x); i = np.argmax(s * (f > lo)); a, b, c = np.log(s[i - 1:i + 2] + 1e-12); return f[i] + (a - c) / 2 / (a - 2 * b + c) * f[1]
def at(x, fr):
    s, f = spec(x); i = int(round(fr / f[1])); return 20 * np.log10(s[i - 3:i + 4].max() + 1e-12)
hz = lambda n: 440 * 2 ** ((n - 69) / 12)
for n in (29, 45, 57, 69, 81, 93):
    c = 1200 * np.log2(peak(run(n, SAW=110, FREQ=127)) / hz(n)); ok(abs(c) < 3, f"note {n}: {c:+.2f} cent (the drift is +-2)")
for r, m in enumerate((.5, 1, 2, 4)):
    f = peak(run(57, SAW=110, RANGE=r)); ok(abs(f / (220 * m) - 1) < .003, f"range {[16, 8, 4, 2][r]}': {f:.1f} Hz")
for t, m in enumerate((.5, .25, .25)):
    f = peak(run(57, SUB=110, SUBTYPE=t)); ok(abs(f / (220 * m) - 1) < .003, f"sub {['1 oct', '2 oct', '2 oct pulse'][t]}: {f:.1f} Hz")
x = run(57, PULSE=110); ok(at(x, 440) < at(x, 220) - 40, f"50 % pulse: 2nd harmonic {at(x, 440) - at(x, 220):.0f} dB")
# slope: a low cutoff, harmonics of a saw against the open filter
o, l = run(33, SAW=20), run(33, SAW=20, FREQ=54)
g = [at(l, 55 * k) - at(o, 55 * k) for k in (16, 32)]; ok(-26 < g[1] - g[0] < -21, f"filter slope: {g[1] - g[0]:.1f} dB/octave")
for fr, want in ((40, 10 * 2 ** (40 * 355 / 4096)), (70, 10 * 2 ** (70 * 355 / 4096)), (100, 10 * 2 ** (100 * 355 / 4096))):
    f = peak(run(57, FREQ=fr, RES=127, SAW=1)); ok(abs(12 * np.log2(f / want)) < 1.0, f"self-oscillation, FREQ {fr}: {f:.0f} Hz (cutoff {want:.0f})")
f1, f2 = (peak(run(n, FREQ=60, RES=127, KYBD=127)) for n in (60, 72)); ok(abs(f2 / f1 - 2) < .03, f"KYBD 100 %: an octave moves the filter x{f2 / f1:.3f}")
env = lambda x: np.array([np.abs(x[i:i + 16]).max() for i in range(0, len(x) - 16, 16)])
def t_rise(a):
    e = env(run(105, 4000, 4000, SAW=110, A=a, D=127, VCA=0)); return np.argmax(e > .97 * e.max()) * 16 / FS
for a, w in ((0, .002), (127, 1.5)):
    t = t_rise(a); ok(w * .7 < t + .0005 < w * 1.4 + .003, f"attack {a}: {t * 1000:.1f} ms (spec {w * 1000:.0f})")
for r, w in ((0, .001), (127, 5)):
    e = env(run(105, 500, 7000, SAW=110, R=r, VCA=0)); i = int(.5 * FS / 16); t = np.argmax(e[i:] < .05 * e[i - 8]) * 16 / FS
    ok(w * .7 < t + .001 < w * 1.4 + .003, f"release {r} to 5 %: {t * 1000:.1f} ms (spec {w * 1000:.0f})")
for n in (84, 96):                              # aliasing: what is not a harmonic
    s, f = spec(run(n, SAW=110, PULSE=110)); s = s.copy(); s[f < 30] = 0; m = s.max()
    for k in range(1, 40): s[abs(f - k * hz(n)) < 25 + 6 * k] = 0
    ok(20 * np.log10(s.max() / m) < -48, f"aliasing at {hz(n):.0f} Hz: {20 * np.log10(s.max() / m):.0f} dB")
x = run(45, 3000, 3000, n2=57, SAW=110, PORTA=100); ok(abs(peak(x[FS:]) / 220 - 1) < .003, "portamento arrives in tune")
a, b = run(45, SAW=110, ACC=127), run(45, acc=True, SAW=110, ACC=127); ok(1.7 < np.abs(b).max() / np.abs(a).max() < 2.1, f"accent: x{np.abs(b).max() / np.abs(a).max():.2f}")
rng = np.random.default_rng(1); m = 0           # any panel: no overflow (the sanitizer stops), no runaway
M = dict(RANGE=3, PWSRC=2, SUBTYPE=2, VCA=1, ACCDST=1)
for i in range(300):
    k = {n: int(rng.choice([0, M.get(n, 127), rng.integers(0, M.get(n, 127) + 1)])) for n in N}
    m = max(m, np.abs(run(int(rng.integers(1, 128)), 300, 500, acc=bool(i & 1), **k)).max())
ok(m < 3.5, f"300 random panels: no overflow, loudest {m:.2f}")
print("ALL OK" if not bad else f"{bad} FAILED"); sys.exit(bool(bad))

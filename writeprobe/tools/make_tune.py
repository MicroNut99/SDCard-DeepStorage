#!/usr/bin/env python3
"""make_tune.py <out TUNE.BIN> [seconds] - the music test's tune, made here from sines (no recording, no game's music): eight
chords of broken eighth notes over a bass, stereo, 44,100 Hz, never silent - so a stop or a click is heard at once.  Written as the sound
core's 8-bit stream (../../rbf/MUSIC.md) by ../../rbf/tools/wav_to_mus.py."""
import os, subprocess, sys, tempfile, wave
import numpy as np
out, secs = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 40.0
R, n = 44100, int(44100 * secs)
t = np.arange(n) / R
L, Q = np.zeros(n), np.zeros(n)
f = lambda m: 440.0 * 2 ** ((m - 69) / 12)
def note(at, m, dur, vol, pan, bright):
    a = int(at * R); k = min(int(dur * R), n - a)
    if k <= 0: return
    x = np.arange(k) / R
    env = np.minimum(x / 0.006, 1) * np.exp(-x * 2.2) * np.minimum((k / R - x) / 0.03, 1)
    y = vol * env * sum(np.sin(2 * np.pi * f(m) * h * x) / h ** bright for h in (1, 2, 3))
    L[a:a + k] += y * (1 - pan); Q[a:a + k] += y * pan
step, chords = 0.2, [(57, 60, 64, 67), (53, 57, 60, 64), (48, 55, 60, 64), (55, 59, 62, 67), (50, 57, 60, 65), (52, 55, 59, 64), (53, 57, 60, 69), (52, 56, 59, 62)]
order = (0, 2, 1, 3, 2, 3, 1, 2)
for b in range(int(secs / (8 * step)) + 1):
    c = chords[b % 8]
    note(b * 8 * step, c[0] - 24, 8 * step, 0.55, 0.5, 1.6)
    for i, k in enumerate(order):
        note((b * 8 + i) * step, c[k] + 12, 3 * step, 0.35, 0.3 + 0.4 * (i & 1), 2.0)
for m, p in ((45, 0.35), (52, 0.65)):                         # a held tone under it all: never silent
    y = 0.10 * np.sin(2 * np.pi * f(m) * t); L += y * (1 - p); Q += y * p
g = 24000 / max(np.abs(L).max(), np.abs(Q).max())
x = np.stack([L, Q], 1) * g
with tempfile.TemporaryDirectory() as d:
    w = wave.open(d + '/t.wav', 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(R)
    w.writeframes(np.round(x).astype('<i2').tobytes()); w.close()
    subprocess.check_call([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'rbf', 'tools', 'wav_to_mus.py'), d + '/t.wav', out])

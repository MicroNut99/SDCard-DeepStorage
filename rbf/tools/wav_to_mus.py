#!/usr/bin/env python3
"""wav_to_mus.py <in.wav> <MUSnn.BIN>            one track
   wav_to_mus.py <folder of .wav> <out folder>   every .wav in the folder -> the same name with .BIN

A WAV file -> a music file for the Mega EverDrive PRO sound core (mega-pro.rbf, kit 6).
Needs only Python 3 (python.org): nothing to install, no compiler. Works on Windows, macOS and Linux.

The WAV must be 16-bit PCM, mono or stereo, 44,100 Hz (best) or 22,050 Hz. Anything else (MP3, FLAC, 48,000 Hz,
24-bit): open it in Audacity and export it as "WAV (Microsoft) signed 16-bit PCM" at 44,100 Hz first.

The .BIN: 'MU', a flags word (bit 0 stereo, bit 1 44,100 Hz), the count of frames (32 bits), then IMA ADPCM, 4 bits a
sample - a stereo frame a byte (the left sample in the high half), or two mono samples a byte. Padded to 4 KB.
The same bytes as doom32xsd/fpga/tools/make_music.py writes. MIT licence."""
import os, struct, sys, wave, array

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
        118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
        1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
        6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
        32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]


def encode(samples):
    """16-bit samples -> a list of nibbles (the encoder runs the core's own decoder, so the two never drift apart)"""
    pred = idx = 0
    out = bytearray(len(samples))
    step, idxt = STEP, IDX
    for i, x in enumerate(samples):
        st = step[idx]
        diff = x - pred
        nib = 0
        if diff < 0:
            nib = 8
            diff = -diff
        d = st >> 3
        if diff >= st:
            nib |= 4; diff -= st; d += st
        h = st >> 1
        if diff >= h:
            nib |= 2; diff -= h; d += h
        q = st >> 2
        if diff >= q:
            nib |= 1; d += q
        pred = pred - d if nib & 8 else pred + d
        if pred > 32767: pred = 32767
        elif pred < -32768: pred = -32768
        idx += idxt[nib & 7]
        if idx < 0: idx = 0
        elif idx > 88: idx = 88
        out[i] = nib
    return out


def convert(src, dst):
    try:
        w = wave.open(src, 'rb')
    except wave.Error as e:
        sys.exit('*** %s: not a plain PCM WAV file (%s). Export it from Audacity as "WAV, signed 16-bit PCM".' % (src, e))
    ch, rate, width, n = w.getnchannels(), w.getframerate(), w.getsampwidth(), w.getnframes()
    if width != 2:
        sys.exit('*** %s: %d-bit. It must be 16-bit (Audacity: export as "signed 16-bit PCM").' % (src, width * 8))
    if ch not in (1, 2):
        sys.exit('*** %s: %d channels. It must be mono or stereo.' % (src, ch))
    if rate not in (44100, 22050):
        sys.exit('*** %s: %d Hz. It must be 44,100 Hz (or 22,050): in Audacity set the project rate to 44100 and export again.' % (src, rate))
    a = array.array('h')
    a.frombytes(w.readframes(n))
    w.close()
    if sys.byteorder == 'big':
        a.byteswap()
    if ch == 2:
        left, right = a[0::2], a[1::2]
        if left == right:
            ch = 1                              # the same on both sides: a mono file, half the size
    else:
        left = a
    frames = len(left)
    if not frames:
        sys.exit('*** %s: no sound in it' % src)
    if ch == 2:
        nl, nr = encode(left), encode(right)
        body = bytes((l << 4) | r for l, r in zip(nl, nr))
    else:
        nm = encode(left)
        if len(nm) & 1:
            nm.append(0)
        body = bytes((nm[i] << 4) | nm[i + 1] for i in range(0, len(nm), 2))
    data = struct.pack('>HHI', 0x4D55, (1 if ch == 2 else 0) | (2 if rate == 44100 else 0), frames) + body
    data += bytes(-len(data) % 4096)
    with open(dst, 'wb') as f:
        f.write(data)
    print('%s -> %s: %d:%02d, %s, %d Hz, %.1f MB' % (os.path.basename(src), os.path.basename(dst), frames // rate // 60,
          frames // rate % 60, 'stereo' if ch == 2 else 'mono', rate, len(data) / 1048576))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    if os.path.isdir(src):
        os.makedirs(dst, exist_ok=True)
        names = sorted(f for f in os.listdir(src) if f.lower().endswith('.wav'))
        if not names:
            sys.exit('*** no .wav files in %s' % src)
        for f in names:
            convert(os.path.join(src, f), os.path.join(dst, os.path.splitext(f)[0] + '.BIN'))
    else:
        convert(src, dst)


if __name__ == '__main__':
    main()

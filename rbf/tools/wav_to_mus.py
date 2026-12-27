#!/usr/bin/env python3
"""wav_to_mus.py [--4bit] <in.wav> <MUSnn.BIN>            one track
   wav_to_mus.py [--4bit] <folder of .wav> <out folder>   every .wav in the folder -> the same name with .BIN

A WAV file -> a music file for the Mega EverDrive PRO sound core (mega-pro.rbf).
  (nothing)   8 bits a sample: for the kit 7 core. The better sound, twice the size.
  --4bit      4 bits a sample (IMA ADPCM): for the kit 6 core (kit 7 plays these too).
Needs only Python 3 (python.org): nothing to install, no compiler. Works on Windows, macOS and Linux.

The WAV must be 16-bit PCM, mono or stereo, 44,100 Hz (best) or 22,050 Hz. Anything else (MP3, FLAC, 48,000 Hz,
24-bit): open it in Audacity and export it as "WAV (Microsoft) signed 16-bit PCM" at 44,100 Hz first.

The .BIN: 'MU', a flags word (bit 0 stereo, bit 1 44,100 Hz, bit 2 8-bit codes), the count of frames (32 bits), then
the samples. 4-bit: IMA ADPCM - a stereo frame a byte (the left sample in the high half), or two mono samples a byte.
8-bit: a byte a sample, left then right (doom32xsd/fpga/model/doomsfx.h SFX_MUSIC_8BIT says what a byte is). Padded
to 4 KB.
The same bytes as doom32xsd/fpga/tools/make_music.py writes. MIT licence."""
import os, struct, sys, wave, array

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
        118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
        1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
        6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
        32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]


VAL8 = [2 * (m if m < 64 else (8 + (m & 7)) << (((m - 64) >> 3) + 3)) + 1 for m in range(128)]
IDX8 = [-1, 0, 1, 3, 6, 9, 11, 12]


def encode8(samples):
    """16-bit samples -> 8-bit codes: the sign, and the nearest of 128 sizes, tried with the core's own decoder"""
    from bisect import bisect_right
    pred = idx = 0
    out = bytearray(len(samples))
    step, val, idxt = STEP, VAL8, IDX8
    for i, x in enumerate(samples):
        st = step[idx]
        d = x - pred
        sg = 0
        if d < 0:
            sg = 128
            d = -d
        lo = bisect_right(val, (d << 4) // st) - 1
        if lo < 0:
            lo = 0
        best = be = bp = None
        for k in (lo - 1, lo, lo + 1):
            if k < 0 or k > 127:
                continue
            q = (val[k] * st) >> 4
            if q > 65535:
                q = 65535
            p = pred - q if sg else pred + q
            if p > 32767: p = 32767
            elif p < -32768: p = -32768
            er = x - p
            if er < 0: er = -er
            if be is None or er < be:
                be, best, bp = er, k, p
        pred = bp
        idx += idxt[best >> 4]
        if idx < 0: idx = 0
        elif idx > 88: idx = 88
        out[i] = sg | best
    return out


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


def convert(src, dst, four=False):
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
    if not four:
        if ch == 2:
            nl, nr = encode8(left), encode8(right)
            body = bytearray(2 * frames)
            body[0::2] = nl
            body[1::2] = nr
            body = bytes(body)
        else:
            body = bytes(encode8(left))
        body += bytes(len(body) & 1)
    elif ch == 2:
        nl, nr = encode(left), encode(right)
        body = bytes((l << 4) | r for l, r in zip(nl, nr))
    else:
        nm = encode(left)
        if len(nm) & 1:
            nm.append(0)
        body = bytes((nm[i] << 4) | nm[i + 1] for i in range(0, len(nm), 2))
    data = struct.pack('>HHI', 0x4D55, (1 if ch == 2 else 0) | (2 if rate == 44100 else 0) | (0 if four else 4), frames) + body
    data += bytes(-len(data) % 4096)
    with open(dst, 'wb') as f:
        f.write(data)
    print('%s -> %s: %d:%02d, %s, %d Hz, %s, %.1f MB' % (os.path.basename(src), os.path.basename(dst), frames // rate // 60,
          frames // rate % 60, 'stereo' if ch == 2 else 'mono', rate, '4-bit (kit 6)' if four else '8-bit (kit 7)',
          len(data) / 1048576))


def main():
    four = '--4bit' in sys.argv
    args = [a for a in sys.argv[1:] if a != '--4bit']
    if len(args) != 2:
        sys.exit(__doc__)
    src, dst = args
    if os.path.isdir(src):
        os.makedirs(dst, exist_ok=True)
        names = sorted(f for f in os.listdir(src) if f.lower().endswith('.wav'))
        if not names:
            sys.exit('*** no .wav files in %s' % src)
        for f in names:
            convert(os.path.join(src, f), os.path.join(dst, os.path.splitext(f)[0] + '.BIN'), four)
    else:
        convert(src, dst, four)


if __name__ == '__main__':
    main()

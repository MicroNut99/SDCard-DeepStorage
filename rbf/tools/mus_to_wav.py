#!/usr/bin/env python3
"""mus_to_wav.py <MUSnn.BIN> <out.wav>

A music file of the Mega EverDrive PRO sound core back to a WAV, to hear on a computer what the console will play
(a .BIN is not a format a media player knows). Needs only Python 3. MIT licence."""
import struct, sys, wave, array
from wav_to_mus import STEP, IDX, VAL8, IDX8


def decode(nibs):
    pred = idx = 0
    out = array.array('h', bytes(2 * len(nibs)))
    for i, nib in enumerate(nibs):
        st = STEP[idx]
        d = st >> 3
        if nib & 4: d += st
        if nib & 2: d += st >> 1
        if nib & 1: d += st >> 2
        pred = pred - d if nib & 8 else pred + d
        if pred > 32767: pred = 32767
        elif pred < -32768: pred = -32768
        idx += IDX[nib & 7]
        if idx < 0: idx = 0
        elif idx > 88: idx = 88
        out[i] = pred
    return out


def decode8(codes):
    pred = idx = 0
    out = array.array('h', bytes(2 * len(codes)))
    for i, c in enumerate(codes):
        m = c & 127
        q = (VAL8[m] * STEP[idx]) >> 4
        if q > 65535: q = 65535
        pred = pred - q if c & 128 else pred + q
        if pred > 32767: pred = 32767
        elif pred < -32768: pred = -32768
        idx += IDX8[m >> 4]
        if idx < 0: idx = 0
        elif idx > 88: idx = 88
        out[i] = pred
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    d = open(sys.argv[1], 'rb').read()
    magic, flags, frames = struct.unpack('>HHI', d[:8])
    if magic != 0x4D55:
        sys.exit('*** %s is not a music file of the sound core (no "MU" at its start)' % sys.argv[1])
    stereo, rate = flags & 1, 44100 if flags & 2 else 22050
    body = d[8:]
    if flags & 4:                               # 8-bit codes (kit 7)
        if stereo:
            body = body[:2 * frames]
            l, r = decode8(body[0::2]), decode8(body[1::2])
            pcm = array.array('h', bytes(4 * len(l)))
            pcm[0::2] = l
            pcm[1::2] = r
        else:
            pcm = decode8(body[:frames])
    elif stereo:
        body = body[:frames]
        l, r = decode([b >> 4 for b in body]), decode([b & 15 for b in body])
        pcm = array.array('h', bytes(4 * len(l)))
        pcm[0::2] = l
        pcm[1::2] = r
    else:
        body = body[:(frames + 1) // 2]
        nibs = []
        for b in body:
            nibs.append(b >> 4); nibs.append(b & 15)
        pcm = decode(nibs[:frames])
    if sys.byteorder == 'big':
        pcm.byteswap()
    w = wave.open(sys.argv[2], 'wb')
    w.setnchannels(2 if stereo else 1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(pcm.tobytes()); w.close()
    print('%s: %d:%02d, %s, %d Hz, %s' % (sys.argv[2], frames // rate // 60, frames // rate % 60, 'stereo' if stereo else 'mono', rate, '8-bit' if flags & 4 else '4-bit'))


if __name__ == '__main__':
    main()

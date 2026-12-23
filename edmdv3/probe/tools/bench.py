#!/usr/bin/env python3
"""bench.py [MDOS.BIN] - the probe itself on an emulated 68000 (unicorn), against a pretend V3 cart with an SD card.
What the real CPLD does in the game modes is not known, so each possible behaviour is played through: the port gone with
bit 3 only ("lock8"), in every game mode ("lockall"), never ("open"), gone for good or not; no card; an old card.
Stops on any write to the cart that is not one of its registers. It proves the program, never the cart."""
import struct, sys
from unicorn import *
from unicorn.m68k_const import *
import unicorn.m68k_const as K

class Cart:
    def __init__(s, lock, sticky, card=True, sdhc=True, opened=False):
        s.lock, s.sticky, s.card, s.hc = lock, sticky, card, sdhc
        s.idx = 0; s.r = [0, 1, 0, 0, 0, 0, 0, 0x0300]; s.inb = 0xFF; s.latch = 0xFFFF
        s.cb = bytearray(); s.q = bytearray(); s.stream = None; s.init = opened; s.tries = 0; s.busy = 0; s.err = []; s.dead = False; s.app = False
        if opened: s.stream = 5
        s.flash = bytearray((i * 7 + (i >> 9) * 13 + (i >> 16)) & 255 for i in range(0x400000)); s.flash[0x100:0x110] = b'SEGA 32X        '
        s.sd = bytearray((i * 5 + (i >> 9) * 3) & 255 for i in range(8000 * 512))
        s.sd[0:512] = bytes(0x1BE) + struct.pack('<BBBBBBBBII', 0, 0, 0, 0, 12, 0, 0, 0, 2048, 5000) + bytes(48) + b'\x55\xaa'
        s.sd[2048 * 512:2048 * 512 + 16] = b'\xeb\x58\x90MSDOS5.0' + struct.pack('<HBH', 512, 8, 32); s.sd[2048 * 512 + 510:2048 * 512 + 512] = b'\x55\xaa'
        s.reads = []
    def regs_on(s):
        m = s.r[4]
        if s.dead: return False
        return {'open': True, 'lock8': not m & 8, 'lockall': m == 0}[s.lock]
    def clk(s, out):
        if s.r[1] & 1 or not s.card: return 0xFF
        i = 0xFF
        if s.q: i = s.q.pop(0)
        elif s.busy: s.busy -= 1; i = 0
        elif s.stream is not None:
            l = s.stream; s.stream += 1
            s.q += b'\xff\xff\xfe' + s.sd[l * 512:l * 512 + 512] + b'\x55\x55'; i = 0xFF
        if s.cb or (out & 0xC0) == 0x40:
            s.cb.append(out)
            if len(s.cb) == 6: s.cmd(s.cb); s.cb = bytearray()
        return i
    def cmd(s, b):
        c = b[0] & 63; a = struct.unpack('>I', b[1:5])[0]; r1 = 0 if s.init else 1
        app, s.app = s.app, False
        if s.stream is not None and c != 12: s.err.append('CMD%d inside a read' % c)
        if c == 0: s.init = False; s.tries = 0; s.q = bytearray(b'\xff\x01')
        elif c == 12: s.stream = None; s.q = bytearray(b'\xff\x00'); s.busy = 6      # the stuff byte, then R1
        elif c == 8: s.q += b'\xff' + (bytes([r1, 0, 0, 1, 0xAA]) if s.hc else b'\x05')
        elif c == 55: s.app = True; s.q += bytes([0xff, r1])
        elif c == 41 and app: s.tries += 1; s.init = s.tries > 3; s.q += bytes([0xff, 0 if s.init else 1])
        elif c == 58: s.q += bytes([0xff, r1, 0xC0 if s.hc else 0x80, 0xFF, 0x80, 0])
        elif c == 16: s.q += b'\xff\x00'
        elif c == 18:
            if not s.init: s.err.append('read before the start')
            s.q += b'\xff\x00'; s.stream = a if s.hc else a // 512; s.reads.append(s.stream)
        else: s.err.append('CMD%d' % c)
    def read(s, a):                             # a word of the cart
        if s.regs_on() and 0x80000 <= a < 0x80008:
            if a == 0x80000: return s.idx
            if a == 0x80006: return 0
            if a == 0x80002:
                if s.idx == 0:
                    if s.r[1] & 8:
                        v = s.latch; s.latch = s.clk(0xFF) << 8 | s.clk(0xFF); return v
                    return s.inb
                return s.r[s.idx]
            return 0
        if s.r[4] == 0:
            if 0x200000 <= a < 0x300000: o = (s.r[3] & 7) << 20 | (a & 0xFFFFF); return struct.unpack('>H', s.flash[o:o + 2])[0] if o < 0x400000 else 0xFFFF
            return 0x4E71
        return struct.unpack('>H', s.flash[a:a + 2])[0] if a < 0x400000 else 0xFFFF
    def write(s, a, v, size):
        if not (0x80000 <= a <= 0x80006) or size != 2: s.err.append('a write to the cart at %06X' % a); return
        if not s.regs_on(): return
        if a == 0x80000: s.idx = v & 7
        elif a == 0x80002:
            if s.idx == 0:
                if s.r[1] & 8: s.err.append('a write in the auto-read mode')
                s.inb = s.clk(v & 0xFF)
            else:
                s.r[s.idx] = v
                if s.idx == 4 and not s.regs_on() and s.sticky: s.dead = True

def run(path, cart, label):
    mu = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN); mu.ctl_set_cpu_model(K.UC_CPU_M68K_M68000)
    st = {'v': 0, 'line': 0, 'code': 0, 'addr': 0, 'pend': None, 'vram': bytearray(65536), 'a130': []}
    def cr(m, o, n, u):
        if n == 1: w = cart.read(o & ~1); return w & 255 if o & 1 else w >> 8
        if n == 2: return cart.read(o)
        return cart.read(o) << 16 | cart.read(o + 2)
    def cw(m, o, n, v, u): cart.write(o, v, n)
    mu.mmio_map(0, 0x800000, cr, None, cw, None)
    mu.mem_map(0xFF0000, 0x10000)
    def ir(m, o, n, u): return 0xA0 if o in (0, 1) else 0
    def iw(m, o, n, v, u):
        if 0x3000 <= o < 0x3100: st['a130'].append((o, v))
    mu.mmio_map(0xA10000, 0x10000, ir, None, iw, None)
    def vr(m, o, n, u):
        if o == 8:
            st['line'] = (st['line'] + 40) % 262; return st['line'] & 255 if st['line'] < 256 else 0
        return 0
    def vw(m, o, n, v, u):
        if o == 4:
            for w in ([v >> 16, v & 0xFFFF] if n == 4 else [v]):
                if st['pend'] is None and (w & 0xE000) == 0x8000: continue
                if st['pend'] is None: st['pend'] = w
                else: st['addr'] = st['pend'] & 0x3FFF | (w & 3) << 14; st['code'] = st['pend'] >> 14 | w >> 2 & 0x3C; st['pend'] = None
        elif o == 0:
            for w in ([v >> 16, v & 0xFFFF] if n == 4 else [v]):
                if st['code'] == 1: st['vram'][st['addr']:st['addr'] + 2] = struct.pack('>H', w)
                st['addr'] = st['addr'] + 2 & 0xFFFF
    mu.mmio_map(0xC00000, 0x10000, vr, None, vw, None)
    img = open(path, 'rb').read()[:0x8000]
    mu.mem_write(0xFF0000, b'\xA5' * 0x10000); mu.mem_write(0xFF0000, img)
    mu.mem_write(0xFF0020, b'\xEE' * 0x7E0)                         # the boot program's own block over 0x20-0x7FF
    pc = struct.unpack('>I', img[:4])[0]; mu.reg_write(UC_M68K_REG_SR, 0x2700); mu.reg_write(UC_M68K_REG_A7, 0xFFFF00)
    try: mu.emu_start(pc, 0, count=60_000_000)
    except UcError as e: cart.err.append('CPU %s at %06X' % (e, mu.reg_read(UC_M68K_REG_PC)))
    txt = [''.join(chr(st['vram'][0xC001 + y * 128 + x * 2]) if st['vram'][0xC001 + y * 128 + x * 2] else ' ' for x in range(40)).rstrip() for y in range(28)]
    ram = mu.mem_read(0xFF0000, 0x10000); low = next(i for i in [*range(0xA000, 0x10000), 0xFFFF] if ram[i] != 0xA5 or i == 0xFFFF)
    done = any('DONE' in t for t in txt)
    print('=' * 8, label, '- DONE' if done else '- *** NOT DONE', '| stack down to %04X' % low, '| faults:', cart.err[:4] or 'none', '| reads from', sorted(set(cart.reads)))
    print('\n'.join(txt[:24]))
    return done and not cart.err

if __name__ == '__main__':
    p = sys.argv[1] if len(sys.argv) > 1 else 'out/MDOS.BIN'
    ok = [run(p, Cart('lock8', True, opened=True), 'bit 3 takes the port away for good; a read left open'),
          run(p, Cart('lockall', False), 'no port in any game mode, it comes back'),
          run(p, Cart('lockall', True), 'no port in any game mode, for good'),
          run(p, Cart('open', False, sdhc=False), 'the port always there; an old SD card'),
          run(p, Cart('lock8', True, card=False), 'no card')]
    sys.exit(0 if all(ok) else 1)

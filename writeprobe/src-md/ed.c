/* ed.c - the write probe, the PRO's 68000 side (29 Dec 2026): how fast does the Mega EverDrive PRO write its sdcard for a game?
 *
 * krikzz's edio protocol (github.com/krikzz/mega-ed-pub, edio/everdrive.c, MIT: ../LICENSE-krikzz.md) as in
 * ../medpro/probe (src-md/edio.c, run on a PRO): the card belongs to the cart's MCU, which works on files. Every wait has a
 * limit. Times are the MCU's own milliseconds (0xA130D6). This file is in work RAM (the Makefile renames its sections into
 * .data): with RV = 1 nothing may be read from the cart. No string literal is used.
 *
 * Commands (COMM0; arguments in COMM2 / COMM8 / COMM12; answers in COMM2..COMM14, then COMM0 = 0).  COMM2 = the result:
 * 0 right, 0x00nn the MCU's error, 0xEE01 a copy that never ended, 0xEE02 no answer; COMM4 = milliseconds:
 *   0x0D00 INIT   COMM4 / COMM6 the status' raw words, COMM8 the card (DIR_LD "/"), COMM10 SYSSTAT, COMM12 FIFOSTAT
 *   0x0Epp INFO   file pp's size in COMM8 (0 /PROWRITE/PWDATA.BIN, 1 /PROWRITE/NEWFILE.BIN, 2 /PROWRITE/NEWDIR/A.BIN)
 *   0x0Fpp OPEN   file pp with FatFs' mode COMM2 (1 read, 3 read + write, 0x0A write a new one, 0x32 write at the end)
 *   0x1000 CLOSE
 *   0x1100 SEEK   to COMM8
 *   0x120w READ   COMM8 bytes through the FIFO, 512 a time, w = 0 a byte a time as ../medpro/probe, 1 sixteen moves in a row
 *   0x1201 + 0x10 the same, every word checked against the file's pattern (its first 512 KB): COMM12 = wrong words
 *   0x1300 LOAD   the MCU copies COMM12 x 4 KB of the file into the cart's memory at COMM8 (FRD_MEM)
 *   0x140w WRITE  COMM8 bytes through the FIFO, 1 KB a time as krikzz's library, w as in READ; the data is round COMM2's
 *   0x1500 BACK   COMM8 bytes read (w = 1) and compared with what WRITE sent for round COMM2: COMM12 = wrong bytes
 *   0x1600 STORE  the MCU copies COMM12 x 4 KB of the cart's memory at COMM8 into the file (FWR_MEM)
 *   0x1601 FOLDER the folder /PROWRITE/NEWDIR made (DIR_MK)
 *   0x1602 COUNT  1 KB at the open file's place: its run count read (COMM8), one more written there and read back (COMM12 = 1)
 * For the path test (src/main_path.c):
 *   0x1603 SYSINF the cart's own versions (CMD_SYS_INF, 64 bytes): COMM6 = bytes that came
 *   0x1604 STAT2  CMD_STATUS2, 4 bytes ("since fw v24"): COMM6 = bytes that came
 *   0x1610 PATH   CMD_ROM_PATH, type 0, as krikzz's library; 0x1611 the same without its type byte: COMM6 = the length that
 *                 came (0xFFFF nothing in about 3 s), COMM8 = the raw status after it
 *   0x1630 LEND   as LOAD, but once the copy runs the cart is given back (RV = 0) for COMM2 frames while an SH2 reads it ('GO' in
 *                 COMM14, its 'RD' in COMM12, 'ST', its 'OK'): COMM4 = ms for all of it, COMM6 = 1 the MCU was still copying
 *                 when that time ended, COMM8 = ms the SH2 had the cart
 *   0x162k BYTES  12 bytes of what came, from k x 12 on, in COMM2-COMM12
 * 0x164n: the music test (src/main_music.c, -DMUSIC; below)
 */
#include <stdint.h>

typedef volatile uint8_t  vu8;
typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
#define COMMW(o)  (*(vu16 *)(0xA15120 + (o)))
#define COMML(o)  (*(vu32 *)(0xA15120 + (o)))
#define ED_DATA   (*(vu8  *)0xA130D1)
#define ED_FSTAT  (*(vu16 *)0xA130D2)
#define ED_SYS    (*(vu16 *)0xA130D4)
#define ED_TIMER  (*(vu16 *)0xA130D6)
/* (move.b, never gcc's clr.b: the 68000's clr reads before it writes - seen on the console) */
#define RV_ON()   __asm__ volatile("move.b #1,0xA15107" ::: "memory")
#define RV_OFF()  __asm__ volatile("move.b #0,0xA15107" ::: "memory")
static uint32_t wait_limit = 2000000UL;                          /* ~10 s: a write can wait for the card */
#define HALT_LIMIT 9000000UL        /* ~60 s: the MCU's copy */
#define NOANS      0xEE02

static uint16_t last_raw, t0;
static uint8_t  buf[1024] __attribute__((aligned(2)));
static uint8_t  gen[1024] __attribute__((aligned(2)));
#ifdef MUSIC
static char paths[3][24] = {
    { '/','T','R','M','U','S','I','C','/','L','O','A','D','.','B','I','N',0 },
    { '/','T','R','M','U','S','I','C','/','T','U','N','E','.','B','I','N',0 }, { 0 } };
#else
static char paths[3][24] = {
    { '/','P','R','O','W','R','I','T','E','/','P','W','D','A','T','A','.','B','I','N',0 },
    { '/','P','R','O','W','R','I','T','E','/','N','E','W','F','I','L','E','.','B','I','N',0 },
    { '/','P','R','O','W','R','I','T','E','/','N','E','W','D','I','R','/','A','.','B','I','N',0 } };
#endif
static char n_dir[] = { '/','P','R','O','W','R','I','T','E','/','N','E','W','D','I','R',0 };
static char n_root[] = { '/',0 };
static uint8_t z_mark[8] = { 'D','E','E','P','S','T','O','W' };

static void put16(uint16_t v) { ED_DATA = (uint8_t)(v >> 8); ED_DATA = (uint8_t)v; }
static void put32(uint32_t v) { put16((uint16_t)(v >> 16)); put16((uint16_t)v); }
static void ed_wr(const void *p, uint16_t n) { const uint8_t *b = p; while (n--) ED_DATA = *b++; }

/* n bytes from the MCU, -1 after about 10 s with nothing there */
static int ed_rd(void *p, uint16_t n, int fast)
{
    uint8_t *d = p;
    vu8 *port = &ED_DATA;
    while (n) {
        uint32_t w = 0;
        uint16_t k;
        while (((k = ED_FSTAT) & 0x8000) || (k & 0x7FF) == 0)
            if (++w > wait_limit) return -1;
        k &= 0x7FF;
        if (k > n) k = n;
        n -= k;
        if (fast && k >= 16) {
            uint16_t c = (uint16_t)((k >> 4) - 1);
            k &= 15;
            __asm__ volatile("1:\n\t.rept 16\n\tmove.b (%1),(%0)+\n\t.endr\n\tdbra %2,1b"
                             : "+a"(d), "+a"(port), "+d"(c) : : "memory", "cc");
        }
        while (k--) *d++ = ED_DATA;
    }
    return 0;
}
static void ed_cmd(uint8_t c) { ED_DATA = '+'; ED_DATA = (uint8_t)('+' ^ 0xFF); ED_DATA = c; ED_DATA = (uint8_t)(c ^ 0xFF); }
static void ed_str(const char *s) { uint16_t n = 0; while (s[n]) n++; put16(n); ed_wr(s, n); }
static void ed_flush(void)
{
    uint32_t i;
    uint16_t a;
    ED_DATA = 0; ED_DATA = 0;
    a = ED_TIMER;
    for (i = 0; i < 400000 && (uint16_t)(ED_TIMER - a) < 10; i++) { }
    for (i = 0; i < 8192 && !(ED_FSTAT & 0x8000); i++) (void)ED_DATA;
}
/* the last command's result */
static uint16_t ed_status(void)
{
    uint8_t s[2];
    ed_cmd(0x10);
    if (ed_rd(s, 2, 0)) { last_raw = 0xFFFF; return NOANS; }
    last_raw = (uint16_t)(s[0] << 8 | s[1]);
    if (s[0] != 0xA5 && s[0] != 0x5A) return (uint16_t)(0x100 | s[0]);
    return s[1];
}
static void done(uint16_t r) { COMMW(2) = r; COMMW(4) = (uint16_t)(ED_TIMER - t0); }

static void c_init(void)
{
    uint16_t a, b, r;
    uint8_t z = 0;
    const uint16_t sys = ED_SYS, fst = ED_FSTAT;
    wait_limit = 300000UL;                                       /* (about 1.5 s: is there an MCU at all?) */
    ed_flush();
    (void)ed_status(); a = last_raw;
    ed_flush();
    (void)ed_status(); b = last_raw;
    r = NOANS;
    if (b != 0xFFFF) {
        ed_cmd(0xC5); ed_wr(&z, 1); ed_str(n_root);
        r = ed_status();
        if (r) { ed_cmd(0xC0); (void)ed_status(); ed_cmd(0xC5); ed_wr(&z, 1); ed_str(n_root); r = ed_status(); }
    }
    wait_limit = 2000000UL;
    done((b >> 8) == 0xA5 || (b >> 8) == 0x5A ? 0 : NOANS);
    COMMW(4) = a; COMMW(6) = b; COMMW(8) = r; COMMW(10) = sys; COMMW(12) = fst;
}
static void c_info(int p)
{
    uint8_t r, inf[9], x;
    uint16_t n;
    uint32_t size = 0;
    ed_cmd(0xD0); ed_str(paths[p]);
    if (ed_rd(&r, 1, 0)) { done(NOANS); return; }
    if (!r) {
        if (ed_rd(inf, 9, 0) || ed_rd(&n, 2, 0)) { done(NOANS); return; }
        while (n--) if (ed_rd(&x, 1, 0)) { done(NOANS); return; }
        size = (uint32_t)inf[0] << 24 | (uint32_t)inf[1] << 16 | (uint32_t)inf[2] << 8 | inf[3];
    }
    done(r);
    COMML(8) = size;
}
static uint16_t rd512(uint8_t *d, int fast)
{
    uint8_t r;
    ed_cmd(0xCA); put32(512);
    if (ed_rd(&r, 1, 0)) return NOANS;
    if (r) return r;
    return ed_rd(d, 512, fast) ? NOANS : 0;
}
static void c_read(int fast, int check, uint32_t len)
{
    uint32_t n;
    uint16_t r = 0, bad = 0, i, hi, lo;
    uint32_t s = 0;                                              /* the file's sector */
    for (n = 0; n < len && !r; n += 512, s++) {
        r = rd512(buf, fast);
        if (r || !check) continue;
        hi = (uint16_t)((uint16_t)(s >> 8 & 3) << 12) ^ 0xD5A0; lo = (uint16_t)(s << 8);     /* (the first 512 KB's pattern) */
        for (i = 0; i < 256; i++) if (((uint16_t *)buf)[i] != ((uint16_t)(lo + i) ^ hi)) bad++;
    }
    done(r);
    COMMW(12) = bad;
}
/* krikzz's ed_halt_app: the MCU busy, then the go byte; it is done when SYSSTAT's strobe runs again with bit 1 clear */
static uint16_t ed_go(void)
{
    uint32_t n;
    uint16_t s;
    ED_SYS = 0x02;
    ED_DATA = 0;
    for (n = 0; n < HALT_LIMIT; n++) {
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
        if (s & 0x02) continue;
        return ed_status();
    }
    (void)ed_status();
    return 0xEE01;
}
/* what WRITE sends for a round: the same 1 KB, its first bytes the KB's number */
static void gen_fill(uint16_t round) { uint16_t i; for (i = 0; i < 1024; i++) gen[i] = (uint8_t)(i * 7 + (i >> 8) * 101 + round * 31); }
static void gen_num(uint16_t k) { gen[0] = (uint8_t)(k >> 8); gen[1] = (uint8_t)k; }

static uint16_t fwr(uint32_t len, int fast)
{
    uint16_t k = 0, n;
    uint8_t r;
    ed_cmd(0xCC); put32(len);
    while (len) {
        n = len > 1024 ? 1024 : (uint16_t)len;
        if (ed_rd(&r, 1, 0)) return NOANS;                       /* its answer before each KB */
        if (r) return r;
        gen_num(k++);
        if (fast && n >= 16) {
            const uint8_t *s = gen;
            vu8 *port = &ED_DATA;
            uint16_t c = (uint16_t)((n >> 4) - 1);
            __asm__ volatile("1:\n\t.rept 16\n\tmove.b (%0)+,(%1)\n\t.endr\n\tdbra %2,1b"
                             : "+a"(s), "+a"(port), "+d"(c) : : "memory", "cc");
            ed_wr(s, n & 15);
        } else ed_wr(gen, n);
        len -= n;
    }
    return ed_status();
}
static void c_back(uint32_t len, uint16_t round)
{
    uint32_t n;
    uint16_t r = 0, bad = 0, i;
    gen_fill(round);
    for (n = 0; n < len && !r; n += 512) {
        r = rd512(buf, 1);
        if (r) break;
        if (!(n & 1023)) gen_num((uint16_t)(n >> 10));
        for (i = 0; i < 512; i++) if (buf[i] != gen[(n & 1023) + i]) bad++;
    }
    done(r);
    COMMW(12) = bad;
}
static void c_count(uint32_t place)
{
    uint16_t r, i, ok = 0;
    uint32_t c = 0;
    r = rd512(buf, 0);
    if (!r) {
        for (i = 0; i < 8; i++) if (buf[i] != z_mark[i]) r = 0xEC;
        c = (uint32_t)buf[12] << 24 | (uint32_t)buf[13] << 16 | (uint32_t)buf[14] << 8 | buf[15];
    }
    if (!r) {
        gen_fill((uint16_t)(c + 1));                             /* the block: the mark, the count, then the filling */
        ed_cmd(0xCF); put32(place);
        r = ed_status();
    }
    if (!r) {
        const uint32_t n = c + 1;
        uint8_t a;
        for (i = 0; i < 8; i++) gen[i] = z_mark[i];
        for (; i < 12; i++) gen[i] = 0;
        gen[12] = (uint8_t)(n >> 24); gen[13] = (uint8_t)(n >> 16); gen[14] = (uint8_t)(n >> 8); gen[15] = (uint8_t)n;
        ed_cmd(0xCC); put32(512);
        if (ed_rd(&a, 1, 0)) r = NOANS;
        else if (a) r = a;
        else { ed_wr(gen, 512); r = ed_status(); }
    }
    if (!r) { ed_cmd(0xCF); put32(place); r = ed_status(); }
    if (!r) r = rd512(buf, 0);
    if (!r) for (i = 0, ok = 1; i < 512; i++) if (buf[i] != gen[i]) ok = 0;
    done(r);
    COMML(8) = c;
    COMMW(12) = ok;
}

/* n bytes one by one until none comes: how many did */
static uint16_t ed_some(uint8_t *d, uint16_t n) { uint16_t k; for (k = 0; k < n && !ed_rd(d + k, 1, 0); k++) ; return k; }
static void c_ask(uint8_t c, uint16_t n)
{
    uint16_t i, k;
    for (i = 0; i < 128; i++) buf[i] = 0;
    wait_limit = 300000UL;
    ed_cmd(c);
    k = ed_some(buf, n);
    done(k == n ? 0 : NOANS);
    COMMW(6) = k;
    wait_limit = 2000000UL;
}
static void c_path(int bare)
{
    uint16_t i, n = 0xFFFF, r = NOANS;
    uint8_t type = 0;
    for (i = 0; i < 128; i++) buf[i] = 0;
    ed_flush();
    wait_limit = 600000UL;
    ed_cmd(0x31);
    if (!bare) ed_wr(&type, 1);
    if (!ed_rd(&n, 2, 0)) {
        if (n && n <= 512 && !ed_rd(buf, n, 0)) r = 0;
    } else n = 0xFFFF;
    done(r);
    if (!r) r = ed_status(); else { ed_flush(); (void)ed_status(); }
    COMMW(6) = n;
    COMMW(8) = last_raw;
    if (!COMMW(2) && r) COMMW(2) = r;
    wait_limit = 2000000UL;
}

static void c_lend(uint32_t addr, uint16_t units, uint16_t frames)
{
    uint32_t w = 0;
    uint16_t r = 0, t1, t2, busy = 0, i, s;
    uint8_t v, last;
    ed_cmd(0xCB); put32(addr); put32((uint32_t)units << 12);
    ED_SYS = 0x02;
    ED_DATA = 0;
    t1 = ED_TIMER;
    RV_OFF();
    COMMW(14) = 0x474F;                                          /* 'GO' */
    while (COMMW(12) != 0x5244) if (++w > 200000UL) { r = 0xEE03; break; }
    last = *(vu8 *)0xC00008;
    for (w = 0; frames && !r && w < 4000000UL; w++) {            /* the counter goes back to 0 once a frame */
        v = *(vu8 *)0xC00008;
        if (v < last && last - v > 8) frames--;
        last = v;
    }
    COMMW(14) = 0x5354;                                          /* 'ST' */
    for (w = 0; COMMW(12) != 0x4F4B && w < 400000UL; w++)
        ;
    if (w == 400000UL) r = 0xEE04;
    COMMW(14) = 0;
    RV_ON();
    t2 = ED_TIMER;
    for (i = 0; i < 8; i++) { s = ED_SYS; if (s & 0x02) busy = 1; }
    for (w = 0; w < HALT_LIMIT; w++) {
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
        if (s & 0x02) continue;
        break;
    }
    if (w == HALT_LIMIT && !r) r = 0xEE01;
    i = ed_status();
    if (!r) r = i;
    done(r);
    COMMW(6) = busy;
    COMMW(8) = (uint16_t)(t2 - t1);
}

#ifdef MUSIC
/* ---- the music test ---------------------------------------------------------------------------------------------------
 * A game with a sound core in the FPGA streams its music: the MCU copies TUNE.BIN piece by piece into the cart's 512 KB SRAM
 * chip (the MCU's 0x1000000), a ring the core plays from.  Both SH2s keep off the cart while RV = 1; the slave by the
 * hand-shake of 0x1630 ('ST' -> its 'OK'; 'GO'), the master because it waits for COMM0 in SDRAM.
 *   0x1640 OPEN   the tune from its start, COMM8 bytes of it into the ring
 *   0x1641 PIECE  COMM2 KB more, the SH2s kept waiting until the copy is over (as the games do today)
 *   0x1642 PIECE  the same, but they run on as soon as the copy has begun; its end is looked for before the next command
 *          both: COMM4 = bytes put, COMM6 = the Genesis' lines the SH2s stood still
 *   0x1643 FILE   LOAD.BIN opened (COMM2 = 0) or the tune again at its place (COMM2 = 1): the MCU has one file at a time
 *   0x1644 CHUNK  32 KB of LOAD.BIN, chunk COMM2, to COMM8, the SH2s waiting: COMM6 = lines
 *   0x1645 LEND   512 KB of LOAD.BIN, from COMM2 x 512 KB, to COMM8, the SH2s running on: COMM4 = ms, COMM6 = lines still
 *   0x1646 CRC    the ring as it is against the parts of the tune that should be there, both sums by the MCU: COMM6 = 1 the
 *                 same, 2 not, 0 it does not say
 *   0x1647 CRC    the 2 MB at 0x800000 against LOAD.BIN the same way: with the sound core in the FPGA no CPU can read that chip */
#define RING_FCI 0x1000000UL
#define RING     0x80000UL
static uint32_t st_pos, st_w;           /* the tune's next byte, the ring's */
static uint8_t  st_busy;                /* a copy was started and not waited for */

static uint16_t vline(void)             /* the line the VDP draws (NTSC's counter: 0-EA, then E5-FF) */
{
    const uint16_t v = *(vu8 *)0xC00008;
    if (*(vu8 *)0xA10001 & 0x40) return v;
    return v > 0xEA ? v + 6 : v;
}
static uint16_t lines(uint16_t a)
{
    const uint16_t b = vline();
    return b >= a ? b - a : b + ((*(vu8 *)0xA10001 & 0x40) ? 313 : 262) - a;
}
static uint16_t halt(void)              /* the slave off the cart, RV = 1 */
{
    uint32_t w;
    COMMW(14) = 0x5354;
    for (w = 0; COMMW(12) != 0x4F4B; w++) if (w > 400000UL) return 0xEE04;
    RV_ON();
    return 0;
}
static void go_on(void) { RV_OFF(); COMMW(14) = 0x474F; }
static uint16_t copied(void)            /* the MCU's copy over? then its result */
{
    uint32_t n;
    uint16_t s;
    if (!st_busy) return 0;
    st_busy = 0;
    for (n = 0; n < HALT_LIMIT; n++) {
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
        if (s & 0x02) continue;
        return ed_status();
    }
    return 0xEE01;
}
static void copy(uint32_t to, uint32_t n)
{
    ed_cmd(0xCB); put32(to); put32(n);
    ED_SYS = 0x02;
    ED_DATA = 0;
    st_busy = 1;
}
static uint16_t open_file(int p, uint32_t at)
{
    uint8_t m = 1;
    uint16_t r;
    ed_cmd(0xCE); (void)ed_status();
    ed_cmd(0xC9); ed_wr(&m, 1); ed_str(paths[p]);
    r = ed_status();
    if (!r && at) { ed_cmd(0xCF); put32(at); r = ed_status(); }
    return r;
}
static void music(uint16_t c, uint16_t a2, uint32_t a8)
{
    uint16_t r, a = vline(), l = 0, x4 = 0;
    uint32_t n, sum[2] = { 0, 0 };
    r = halt();
    if (!r) r = copied();
    if (r) { }
    else if (c == 0x1640) {
        r = open_file(1, 0);
        for (st_pos = 0, st_w = 0; !r && st_w < a8; st_w += 8192, st_pos += 8192) { copy(RING_FCI + st_w, 8192); r = copied(); }
        st_w &= RING - 1;
    }
    else if (c == 0x1641 || c == 0x1642) {
        n = (uint32_t)a2 << 10;
        if (n > RING - st_w) n = RING - st_w;
        copy(RING_FCI + st_w, n);
        st_pos += n; st_w = (st_w + n) & (RING - 1);
        x4 = (uint16_t)n;
        if (c == 0x1641) r = copied();
    }
    else if (c == 0x1643) r = a2 ? open_file(1, st_pos) : open_file(0, 0);
    else if (c == 0x1644) {
        ed_cmd(0xCF); put32((uint32_t)a2 << 15);
        r = ed_status();
        if (!r) { copy(a8, 32768); r = copied(); }
    }
    else if (c == 0x1645) {
        ed_cmd(0xCF); put32((uint32_t)a2 << 19);
        r = ed_status();
        if (!r) {
            uint16_t f = 7;                                     /* 512 KB: about 101 ms */
            uint8_t v, last;
            const uint16_t t1 = ED_TIMER;
            copy(a8, 0x80000UL);
            go_on();
            l = lines(a);
            last = *(vu8 *)0xC00008;
            for (n = 0; f && n < 4000000UL; n++) { v = *(vu8 *)0xC00008; if (v < last && last - v > 8) f--; last = v; }
            a = vline();
            r = halt();
            x4 = copied();
            if (!r) r = x4;
            x4 = (uint16_t)(ED_TIMER - t1);
        }
    }
    else if (c == 0x1646 || c == 0x1647) {
        /* the ring's two parts: from its start up to the last piece, and the lap before that behind it */
        const int chip2 = c == 0x1647;
        const uint32_t from[2] = { chip2 ? 0x800000UL : RING_FCI, RING_FCI + st_w },
                       len[2] = { chip2 ? 0x200000UL : st_w, !chip2 && st_pos >= RING ? RING - st_w : 0 },
                       at[2] = { chip2 ? 0 : st_pos - st_w, st_pos - RING };
        uint16_t k, said = 0, same = 0;
        uint8_t q;
        wait_limit = 600000UL;
        r = open_file(chip2 ? 0 : 1, 0);
        for (k = 0; k < 2 && !r; k++) {
            if (!len[k]) continue;
            ed_cmd(0x1D); put32(from[k]); put32(len[k]); put32(0);
            ED_SYS = 0x02; ED_DATA = 0;
            for (n = 0; n < HALT_LIMIT / 8; n++) {
                uint16_t s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
                s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
                if (!(s & 0x02)) break;
            }
            if (ed_rd(&sum[0], 4, 0)) { said = 0; break; }
            ed_cmd(0xCF); put32(at[k]); r = ed_status();
            if (r) break;
            ed_cmd(0xD1); put32(len[k]); put32(0);
            if (ed_rd(&q, 1, 0) || q || ed_rd(&sum[1], 4, 0)) { said = 0; break; }
            said = 1;
            if (k == 0 || same != 2) same = sum[0] == sum[1] ? 1 : 2;
        }
        if (!said) ed_flush();
        wait_limit = 2000000UL;
        go_on();
        COMMW(2) = r; COMMW(4) = 0; COMMW(6) = said ? same : 0; COMML(8) = sum[0];
        return;
    }
    if (r == NOANS) ed_flush();
    go_on();
    COMMW(2) = r; COMMW(4) = x4; COMMW(6) = l + lines(a);
}
#endif

void sdx_dispatch(uint16_t c)
{
    const uint16_t a2 = COMMW(2), a12 = COMMW(12);
    const uint32_t a8 = COMML(8);
    const uint8_t h = (uint8_t)(c >> 8), l = (uint8_t)c;
    uint8_t m = (uint8_t)a2;
    __asm__ volatile("move.w #0x2700,%%sr" : : : "cc");
#ifdef MUSIC
    if ((c & 0xFFF0) == 0x1640) { music(c, a2, a8); COMMW(0) = 0; return; }
#endif
    if (h == 0x14) gen_fill(a2);
    RV_ON();
    t0 = ED_TIMER;
    if (h == 0x0D) c_init();
    else if (h == 0x0E) c_info(l);
    else if (h == 0x0F) { ed_cmd(0xC9); ed_wr(&m, 1); ed_str(paths[l]); done(ed_status()); }
    else if (h == 0x10) { ed_cmd(0xCE); done(ed_status()); }
    else if (h == 0x11) { ed_cmd(0xCF); put32(a8); done(ed_status()); }
    else if (h == 0x12) c_read(l & 1, l >> 4, a8);
    else if (h == 0x13) { ed_cmd(0xCB); put32(a8); put32((uint32_t)a12 << 12); done(ed_go()); }
    else if (h == 0x14) done(fwr(a8, l));
    else if (h == 0x15) c_back(a8, a2);
    else if (c == 0x1600) { ed_cmd(0xCD); put32(a8); put32((uint32_t)a12 << 12); done(ed_go()); }
    else if (c == 0x1601) { ed_cmd(0xD2); ed_str(n_dir); done(ed_status()); }
    else if (c == 0x1602) c_count(a8);
    else if (c == 0x1603) c_ask(0x26, 64);
    else if (c == 0x1604) c_ask(0x40, 4);
    else if (c == 0x1610 || c == 0x1611) c_path(l & 1);
    else if (c == 0x1630) c_lend(a8, a12, a2);
    else if ((c & 0xFFF0) == 0x1620) { uint16_t i; for (i = 0; i < 6; i++) COMMW(2 + i * 2) = ((uint16_t *)buf)[(l & 15) * 6 + i]; }
    if (COMMW(2) == NOANS && c < 0x1603) ed_flush();
    RV_OFF();
    COMMW(0) = 0;
}

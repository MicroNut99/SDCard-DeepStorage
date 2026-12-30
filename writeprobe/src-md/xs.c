/* xs.c - the write probe, the X series' 68000 side (29 Dec 2026): how fast does an X7 or X5 write its sdcard?
 *
 * The card's SPI port, the SD commands and FAT32 as in ../xseries/x5probe (src-md/xs.c, run on an X5), with the writes timed
 * in screen lines (63.6 us, NTSC) and nothing but the writing inside the timed part: the data is made beforehand, the
 * checks come after.
 *   0xA130E0  SPI data: a write clocks a byte (or a word, 16-bit mode) out and in; the read gives what came in
 *   0xA130E4  status: bit 0 the port ready
 *   0xA130E6  config: bit 0 = 1 the card not selected, bit 1 the 16-bit mode, bit 2 auto read
 *
 * RULES: every command runs with RV = 1 (0x12 switches it per sector) and interrupts off. With RV = 1 the cart is not at
 * 0x880000 and a read there never ends, so all of this file, code and constants, is in work RAM (the Makefile renames every
 * section into .data and stops the build if one is left). Every wait has a limit. The same file runs on a PC against a
 * pretend card (tools/hosttest_x.c, HOSTTEST), and on a Genesis with no 32X (../../xseries/x3probe, MDONLY: no RV, no COMM
 * registers, the words go through xs_comm[] in work RAM).
 *
 * Commands (COMM0; arguments in COMM2 / COMM8 / COMM12; answers in COMM2..COMM14, then COMM0 = 0):
 *   0x0D00 INIT   the card started in SPI mode
 *   0x0E00 MOUNT  the FAT32 volume, XWDATA.BIN (in /XWRITE/, the root or a top-level folder), its pieces on the card
 *   0x0E01 NAME   the card's own name (CID) and size (CSD)
 *   0x0Fmm READ   mm bits 0-3 the way (0 a byte at a time, 1 the 16-bit mode, 2 auto read as the X7 test's loop, 3 auto
 *                 read, 16 moves in a row, 5 the same straight into the cart's memory, bank 8), bit 4: every word checked;
 *                 COMM2 = KB
 *   0x10xx ZONE   every sector of the file's save zone looked at: ours?  COMM2 = how many
 *   0x11ww WRITE  COMM2 sectors of the zone from COMM12 on, way ww: bits 0-3 0 a byte at a time, 1 the 16-bit mode, the
 *                 ready bit waited for, 2 the 16-bit mode, 16 moves in a row; bit 4: one command for all of them (CMD25),
 *                 not one each (CMD24).  COMM8 = the round's number, which is in the data
 *   0x12mm GAME   read as 0x0F, RV = 0 between the sectors (the SH2s get the cart back)
 *   0x14kk SAVE   six bytes of bank 31's upper half at byte offset COMM2
 *   0x15kw SAVE   one byte COMM12 to it, w = 1 with the write bit
 *   0x1600 COUNT  the zone's sector 0: its run count read, one more written, read back
 *   0x16ww BACK   COMM2 sectors from COMM12 on read again (way 0) and compared with what round COMM8 wrote with way ww-1
 */
#include <stdint.h>

#ifdef HOSTTEST
void h_spi_w(uint16_t v); uint16_t h_spi_r(void); void h_cfg_w(uint16_t v); uint16_t h_ste_r(void);
uint8_t h_vcnt(void); void h_comm_w(int o, uint16_t v); uint16_t h_comm_r(int o);
#define SPI_W(v) h_spi_w(v)
#define SPI_R()  h_spi_r()
#define CFG_W(v) h_cfg_w(v)
#define STE_R()  h_ste_r()
#define VCNT_R() h_vcnt()
#define COMMW(o, v) h_comm_w(o, (uint16_t)(v))
#define COMMR(o) h_comm_r(o)
#define RV(v)    ((void)0)
#else
typedef volatile uint16_t vu16;
typedef volatile uint8_t vu8;
#define SPI_W(v) (*(vu16 *)0xA130E0 = (uint16_t)(v))
#define SPI_R()  (*(vu16 *)0xA130E0)
#define CFG_W(v) (*(vu16 *)0xA130E6 = (uint16_t)(v))
#define STE_R()  (*(vu16 *)0xA130E4)
#define VCNT_R() (*(vu8 *)0xC00008)
#ifdef MDONLY
uint16_t xs_comm[8];
#define COMMW(o, v) (xs_comm[(o) >> 1] = (uint16_t)(v))
#define COMMR(o) (xs_comm[(o) >> 1])
#define RV(v)    ((void)0)
#define CT0      0x8000                             /* CTRL0: P alone, no 32X here */
#else
#define COMMW(o, v) (*(vu16 *)(0xA15120 + (o)) = (uint16_t)(v))
#define COMMR(o) (*(vu16 *)(0xA15120 + (o)))
#define RV(v)    (*(vu8 *)0xA15107 = (v))
#define CT0      0xC000                             /* CTRL0: P + X */
#endif
#endif
#define COMML(o, v) do { uint32_t v_ = (v); COMMW(o, v_ >> 16); COMMW((o) + 2, v_); } while (0)

static uint16_t cfg = 1;
static uint8_t sec[512] __attribute__((aligned(2)));
static uint8_t out[512] __attribute__((aligned(2)));
static uint8_t sdhc;
static uint8_t last_r1;
static uint32_t fat_lba, data_lba, root_clu;
static uint8_t spc_shift;
static uint32_t f_clu, f_size;
#define MAXEXT 64
static struct { uint32_t lba, n; } ext[MAXEXT];     /* the file's pieces, in sectors */
static uint8_t next_;
/* names and marks: bytes in work RAM, never string literals */
#ifdef X3NAMES
static uint8_t n_data[11] = { 'X','3','W','D','A','T','A',' ','D','A','T' };
static uint8_t n_fold[11] = { 'X','3','S','P','E','E','D',' ',' ',' ',' ' };
#else
static uint8_t n_data[11] = { 'X','W','D','A','T','A',' ',' ','B','I','N' };
static uint8_t n_fold[11] = { 'X','W','R','I','T','E',' ',' ',' ',' ',' ' };
#endif
static uint8_t z_mark[8]  = { 'D','E','E','P','S','T','O','W' };
#define ZONE_SEC 4096u                              /* the zone starts after the 2 MB pattern */
#define ZONE_N   257u                               /* sector 0 the run count, 256 to write over */

/* time in screen lines: frames counted at the counter's return to 0 (it is looked at far more often than once a frame), 262
   lines each; the counter runs 0-EA, then E5-FF, so a place in a frame is right to 6 lines (0.4 ms) */
static uint16_t frames, t_first;
static uint8_t vlast;
static void tick(void) { uint8_t v = VCNT_R(); if (v < vlast && vlast - v > 8) frames++; vlast = v; }
static uint16_t vline(uint8_t v) { return v > 0xEA ? (uint16_t)(v + 6) : v; }
static void t_start(void) { frames = 0; vlast = VCNT_R(); t_first = vline(vlast); }
static uint32_t t_lines(void)
{
    uint32_t l;
    tick();
    l = ((uint32_t)frames << 8) + (uint32_t)(frames << 2) + (uint32_t)(frames << 1) + vline(vlast);     /* frames x 262 */
    return l > t_first ? l - t_first : 0;
}
static uint16_t cap(uint32_t v) { return v > 0xFFFF ? 0xFFFF : (uint16_t)v; }

static void ready(void) { uint16_t i; for (i = 0; i < 400 && !(STE_R() & 1); i++) ; }
static void cs(int on) { cfg = on ? (uint16_t)(cfg & ~1) : (uint16_t)(cfg | 1); CFG_W(cfg); }
static uint8_t spi(uint8_t b) { SPI_W(b); return (uint8_t)SPI_R(); }

/* a command; the card stays selected (the caller goes on, then cs(0)); its R1, bit 7 set = no answer */
static uint8_t cmd(uint8_t c, uint32_t arg, uint8_t crc)
{
    uint16_t i;
    uint8_t r = 0xFF;
    cs(1);
    spi(0xFF);
    spi((uint8_t)(0x40 | c));
    spi((uint8_t)(arg >> 24)); spi((uint8_t)(arg >> 16)); spi((uint8_t)(arg >> 8)); spi((uint8_t)arg);
    spi(crc);
    if (c == 12) spi(0xFF);                                  /* CMD12's stuff byte */
    for (i = 0; i < 1024 && ((r = spi(0xFF)) & 0x80); i++)
        ;
    return r;
}
static uint8_t cmd_off(uint8_t c, uint32_t arg, uint8_t crc) { uint8_t r = cmd(c, arg, crc); cs(0); spi(0xFF); return r; }
static uint32_t r32(void) { uint32_t v = spi(0xFF); v = v << 8 | spi(0xFF); v = v << 8 | spi(0xFF); return v << 8 | spi(0xFF); }

/* COMM2 = CMD0's R1 << 8 | CMD8's, COMM4 = CMD8's echo, COMM6 = ACMD41's R1 << 8 | tries, COMM8 = the OCR's top,
   COMM10 = the status before, COMM12 = the status after, COMM14 = 1 when a high-capacity card */
static void sd_init(void)
{
    uint16_t i, n = 0, st0 = STE_R();
    uint8_t r0, r8, ra = 0xFF;
    uint32_t r7 = 0, ocr = 0;
    cfg = 1; CFG_W(cfg);
    for (i = 0; i < 20; i++) spi(0xFF);                      /* 160 clocks with the card not selected */
    r0 = cmd_off(0, 0, 0x95);
    r8 = cmd(8, 0x1AA, 0x87);
    if (!(r8 & 0x84)) r7 = r32();
    cs(0); spi(0xFF);
    if (r0 == 1) {
        for (n = 0; n < 4000; n++) {
            if (cmd_off(55, 0, 0x65) & 0x80) break;          /* no answer: no use going on */
            ra = cmd_off(41, 0x40000000UL, 0x77);
            if (ra == 0 || (ra & 0x80)) break;
        }
        if (cmd(58, 0, 0xFD) == 0) ocr = r32();
        cs(0); spi(0xFF);
    }
    sdhc = (ocr & 0x40000000UL) ? 1 : 0;
    COMMW(2, r0 << 8 | r8);
    COMMW(4, r7);
    COMMW(6, ra << 8 | (n > 255 ? 255 : n));
    COMMW(8, ocr >> 16);
    COMMW(10, st0);
    COMMW(12, STE_R());
    COMMW(14, sdhc);
}

/* the token, then 512 bytes to d (words).  way: see the top.  0 = right */
static uint8_t rd_block(int way, uint16_t *p)
{
    uint16_t i;
    uint8_t t = 0xFF, *d = (uint8_t *)p;
    for (i = 0; i < 30000; i++) if ((t = spi(0xFF)) != 0xFF) break;
    if (t != 0xFE) return 0xD2;
    if (way >= 2) {
        cfg |= 6; CFG_W(cfg);
        (void)SPI_R();                                       /* the first read starts the mode */
#ifdef HOSTTEST
        for (i = 0; i < 256; i++) { uint16_t w = SPI_R(); d[i * 2] = (uint8_t)(w >> 8); d[i * 2 + 1] = (uint8_t)w; }
#else
        if (way == 2) {                                      /* the X7 test's loop: a move and a sum */
            static uint32_t keep;
            uint32_t sum = 0;
            for (i = 256; i; i--) { uint16_t w = SPI_R(); *p++ = w; sum += w; }
            keep += sum;
        } else {
            vu16 *port = (vu16 *)0xA130E0;
            i = 15;
            __asm__ volatile("1:\n\t.rept 16\n\tmove.w (%1),(%0)+\n\t.endr\n\tdbra %2,1b"
                             : "+a"(p), "+a"(port), "+d"(i) : : "memory", "cc");
        }
#endif
        cfg &= (uint16_t)~6; CFG_W(cfg);
    } else if (way == 1) {
        cfg |= 2; CFG_W(cfg);
        for (i = 0; i < 512; i += 2) {
            uint16_t w;
            SPI_W(0xFFFF);
            w = SPI_R();
            d[i] = (uint8_t)(w >> 8); d[i + 1] = (uint8_t)w;
        }
        cfg &= (uint16_t)~2; CFG_W(cfg);
        spi(0xFF); spi(0xFF);                                /* CRC */
    } else {
        for (i = 512; i; i--) { SPI_W(0xFF); *d++ = (uint8_t)SPI_R(); }
        spi(0xFF); spi(0xFF);
    }
    return 0;
}

static uint8_t read1(uint32_t lba, int way)
{
    uint8_t r;
    if ((last_r1 = cmd(17, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD7; }
    r = rd_block(way, (uint16_t *)sec);
    cs(0); spi(0xFF);
    return r;
}
static uint8_t rd_open(uint32_t lba)
{
    if ((last_r1 = cmd(18, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD1; }
    return 0;
}
/* the card's busy time (0 until it is ready again), at most about 2 s */
static void wait_free(void) { uint32_t i; for (i = 0; i < 300000 && spi(0xFF) != 0xFF; i++) if (!(i & 15)) tick(); }
static void rd_close(void) { cmd(12, 0, 0x61); wait_free(); cs(0); spi(0xFF); }

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | (uint32_t)le16(p + 2) << 16; }
static uint32_t clu_lba(uint32_t c) { return data_lba + ((c - 2) << spc_shift); }
static uint32_t fat_at;                                      /* the FAT sector in sec[] while a chain is followed */
static uint32_t fat_next(uint32_t c)
{
    uint32_t s = fat_lba + (c >> 7);
    if (s != fat_at) { fat_at = 0; if (read1(s, 0)) return 0x0FFFFFFF; fat_at = s; }
    return le32(&sec[(c & 127) << 2]) & 0x0FFFFFFF;
}
static int is_fat32(void) { return sec[0x52] == 'F' && sec[0x53] == 'A' && sec[0x54] == 'T' && le16(&sec[510]) == 0xAA55; }
static int name_is(const uint8_t *e, const uint8_t *n) { int i; for (i = 0; i < 11; i++) if (e[i] != n[i]) return 0; return 1; }

#define MAXDIRS 100
static uint32_t dirs[MAXDIRS];
static uint8_t ndirs;
/* a folder from cluster c, at most budget sectors: XWDATA.BIN; root: the folder XWRITE (returned) and the others */
static uint32_t scan_dir(uint32_t c, int root, uint16_t budget)
{
    uint32_t sub = 0;
    uint16_t k, i;
    while (c >= 2 && c < 0x0FFFFFF8) {
        for (k = 0; k < (1u << spc_shift); k++) {
            fat_at = 0;
            if (!budget-- || read1(clu_lba(c) + k, 0)) return sub;
            for (i = 0; i < 512; i += 32) {
                const uint8_t *e = &sec[i];
                uint32_t cl;
                if (e[0] == 0) return sub;
                if (e[0] == 0xE5 || e[11] == 0x0F) continue;
                cl = (uint32_t)le16(e + 20) << 16 | le16(e + 26);
                if (e[11] & 0x10) {
                    if (root && name_is(e, n_fold)) sub = cl;
                    else if (root && e[0] != '.' && ndirs < MAXDIRS) dirs[ndirs++] = cl;
                } else if (!(e[11] & 0x08) && !f_clu && name_is(e, n_data)) { f_clu = cl; f_size = le32(e + 28); }
            }
        }
        c = fat_next(c);
    }
    return sub;
}

/* COMM2 = error << 8 | 1 the file | 2 in /XWRITE/; COMM4 = sector 0's signature; COMM6 = sectors a cluster;
   COMM8 = the file's size; COMM12 = its pieces (0xFF: too many), COMM14 = the partition's type */
static void sd_mount(void)
{
    uint32_t part = 0, sub = 0, fs, c, left;
    uint8_t r, nf, spc = 0, err = 0, type = 0, over = 0;
    uint16_t sig = 0;
    int i;
    f_clu = f_size = 0; ndirs = 0; next_ = 0; fat_at = 0;
    r = read1(0, 0);
    if (r) err = r;
    else {
        sig = le16(&sec[510]);
        if (!is_fat32()) {
            type = sec[0x1C2];
            part = le32(&sec[0x1C6]);
            r = read1(part, 0);
            if (r) err = r;
        }
    }
    if (!err && !is_fat32()) err = 0xEE;
    if (!err) {
        spc = sec[0x0D];
        for (spc_shift = 0; (1u << spc_shift) < spc && spc_shift < 7; spc_shift++)
            ;
        fat_lba = part + le16(&sec[0x0E]);
        fs = le32(&sec[0x24]);
        data_lba = fat_lba;
        for (nf = sec[0x10]; nf; nf--) data_lba += fs;
        root_clu = le32(&sec[0x2C]);
        sub = scan_dir(root_clu, 1, 512);
        if (sub) { f_clu = 0; scan_dir(sub, 0, 256); }
        for (i = 0; i < ndirs && !f_clu; i++) scan_dir(dirs[i], 0, 64);
        fat_at = 0;
        left = (f_size + 511) >> 9;
        for (c = f_clu; left && c >= 2 && c < 0x0FFFFFF8; c = fat_next(c)) {
            uint32_t l = clu_lba(c), n = 1u << spc_shift;
            if (n > left) n = left;
            if (next_ && ext[next_ - 1].lba + ext[next_ - 1].n == l) ext[next_ - 1].n += n;
            else if (next_ < MAXEXT) { ext[next_].lba = l; ext[next_].n = n; next_++; }
            else { over = 1; break; }
            left -= n;
        }
    }
    COMMW(2, err << 8 | (f_clu ? 1 : 0) | (sub ? 2 : 0));
    COMMW(4, sig);
    COMMW(6, spc);
    COMML(8, f_size);
    COMMW(12, over ? 0xFF : next_);
    COMMW(14, type);
}

/* sector s of the file on the card; 0 = none.  *run: how many follow in a row */
static uint32_t file_lba(uint32_t s, uint32_t *run)
{
    int i;
    for (i = 0; i < next_; i++) {
        if (s < ext[i].n) { if (run) *run = ext[i].n - s; return ext[i].lba + s; }
        s -= ext[i].n;
    }
    return 0;
}

/* b against the pattern of the file's sector s: the wrong words; the first one's place and value kept */
static uint16_t w_at, w_got;
static uint16_t check_sec(uint32_t s, const uint8_t *b)
{
    uint16_t i, bad = 0, w, e, lo = (uint16_t)(s << 8), hi = (uint16_t)((uint16_t)(s >> 8) * 0x1F3Du) ^ 0xA5C3;
    for (i = 0; i < 256; i++) {
        w = (uint16_t)(b[i * 2] << 8 | b[i * 2 + 1]);
        e = (uint16_t)(lo + i) ^ hi;
        if (w != e) { if (!bad) { w_at = i; w_got = w; } bad++; }
    }
    return bad;
}

/* COMM2 = error << 8 | 1 all read, COMM4 = lines, COMM6 = the first wrong word's value, COMM8 = KB read,
   COMM10 = the first wrong word's place in its sector, COMM12 = wrong words */
static void sd_read(int way, int check, uint16_t kb, int game)
{
    uint32_t s = 0, n = (uint32_t)kb << 1, bad = 0, run = 0, lba, t;
    uint16_t at = 0, got = 0, b;
    uint8_t r = 0;
    uint16_t *d = (uint16_t *)sec;
#ifndef HOSTTEST
    if (way == 5) { *(vu16 *)0xA130F0 = CT0; *(vu16 *)0xA130F2 = 8; *(vu16 *)0xA130F0 = CT0 | 0x2000; }
#endif
    t_start();
    while (!r && s < n && (lba = file_lba(s, &run))) {
        r = rd_open(lba);
        while (!r && run-- && s < n) {
#ifndef HOSTTEST
            if (way == 5) d = (uint16_t *)(0x080000UL + (s << 9));
#endif
            r = rd_block(way, d);
            if (game) RV(0);
            if (r) break;
            if (check && way != 5 && (b = check_sec(s, sec))) { if (!bad) { at = w_at; got = w_got; } bad += b; }
            s++;
            tick();
            if (game) {                                       /* the SH2s have the cart for a moment */
                for (b = 0; b < 60; b++) (void)VCNT_R();
                RV(1);
            }
        }
        RV(1);
        rd_close();
        tick();
    }
    t = t_lines();
#ifndef HOSTTEST
    if (way == 5) {
        *(vu16 *)0xA130F0 = CT0;
        if (check) {
            uint32_t k;
            for (k = 0; k < s; k++) if ((b = check_sec(k, (const uint8_t *)(0x080000UL + (k << 9))))) { if (!bad) { at = w_at; got = w_got; } bad += b; }
        }
        *(vu16 *)0xA130F2 = 1;
    }
#endif
    COMMW(2, r << 8 | (s >= n ? 1 : 0));
    COMMW(4, cap(t));
    COMMW(6, got);
    COMMW(8, s >> 1);
    COMMW(10, at);
    COMML(12, bad);
}

/* the card's own words about itself: COMM2 = error << 8 | maker, COMM4 COMM6 COMM8 (high byte) = the name's five letters,
   COMM10 = its size in 512 KB units >> 10 (half gigabytes), COMM12 = the revision */
static uint8_t reg16(uint8_t c)
{
    uint16_t i;
    uint8_t t = 0xFF;
    if ((last_r1 = cmd(c, 0, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD9; }
    for (i = 0; i < 30000; i++) if ((t = spi(0xFF)) != 0xFF) break;
    for (i = 0; t == 0xFE && i < 18; i++) sec[i] = spi(0xFF);
    cs(0); spi(0xFF);
    return t == 0xFE ? 0 : 0xD2;
}
static void sd_name(void)
{
    uint8_t r = reg16(10), n[5], i;
    uint16_t maker = sec[0], rev = sec[8];
    uint32_t size = 0;
    for (i = 0; i < 5; i++) n[i] = sec[3 + i];
    if (!r) r = reg16(9);
    if (!r && sec[0] >> 6 == 1) size = ((uint32_t)(sec[7] & 0x3F) << 16 | (uint32_t)sec[8] << 8 | sec[9]) + 1;   /* 512 KB units */
    COMMW(2, r << 8 | (maker & 0xFF));
    COMMW(4, n[0] << 8 | n[1]);
    COMMW(6, n[2] << 8 | n[3]);
    COMMW(8, n[4] << 8);
    COMMW(10, size >> 10);
    COMMW(12, rev);
}

/* the save zone: each sector starts with DEEPSTOW and its own number (the PC made it so, and every write keeps it) */
static int zone_ours(uint16_t z)
{
    uint16_t i;
    for (i = 0; i < 8; i++) if (sec[i] != z_mark[i]) return 0;
    return sec[8] == (uint8_t)(z >> 8) && sec[9] == (uint8_t)z;
}
/* what round `count` writes with way `way`: the filling, the same in every sector, then the sector's own number.  Its bytes
   at 16-23 say which: words one after the other, so a word lost or doubled on the way shows in the check */
static void out_fill(uint32_t count, uint8_t way)
{
    uint16_t i;
    for (i = 0; i < 8; i++) out[i] = z_mark[i];
    out[10] = 0; out[11] = way;
    out[12] = (uint8_t)(count >> 24); out[13] = (uint8_t)(count >> 16); out[14] = (uint8_t)(count >> 8); out[15] = (uint8_t)count;
    for (i = 16; i < 512; i++) out[i] = (uint8_t)(i * 7 + (i >> 8) * 101 + (uint16_t)way * 13 + (uint16_t)count * 31);
}
static void out_num(uint16_t z) { out[8] = (uint8_t)(z >> 8); out[9] = (uint8_t)z; }
static uint16_t zone_diff(void) { uint16_t i, n = 0; for (i = 0; i < 512; i++) if (sec[i] != out[i]) n++; return n; }

static uint16_t w_late;                                      /* how many bytes past the block the card's answer came */
/* the block out[]: the token, 512 bytes, the CRC, the card's answer.  0 = it took it.  If the port lost words the card still
   waits for bytes: it is given them, so that it is a card again afterwards */
static uint8_t wr_block(int way, uint8_t token)
{
    uint16_t i;
    uint8_t r = 0xFF;
    spi(0xFF);
    spi(token);
    if (way == 0) {
        const uint8_t *s = out;
        for (i = 512; i; i--) SPI_W(*s++);
    } else {
        cfg |= 2; CFG_W(cfg);
#ifdef HOSTTEST
        for (i = 0; i < 512; i += 2) SPI_W(out[i] << 8 | out[i + 1]);
#else
        {
            const uint16_t *s = (const uint16_t *)out;
            if (way == 1) for (i = 256; i; i--) { SPI_W(*s++); ready(); }
            else {
                vu16 *port = (vu16 *)0xA130E0;
                i = 15;
                __asm__ volatile("1:\n\t.rept 16\n\tmove.w (%0)+,(%1)\n\t.endr\n\tdbra %2,1b"
                                 : "+a"(s), "+a"(port), "+d"(i) : : "memory", "cc");
            }
        }
#endif
        ready();
        cfg &= (uint16_t)~2; CFG_W(cfg);
    }
    spi(0xFF); spi(0xFF);
    for (i = 0; i < 1100; i++) {
        r = spi(0xFF) & 0x1F;
        if (r == 0x05 || r == 0x0B || r == 0x0D) break;
    }
    if (i > w_late) w_late = i;
    return r == 5 ? 0 : i == 1100 ? 0xE2 : (uint8_t)(0xA0 | r);
}

/* COMM2 = error << 8 | 1 all written, COMM4 = lines for all, COMM6 = lines of the slowest sector, COMM8 = lines the card was
   busy, COMM10 = sectors written, COMM12 = the last R1 << 8 | the card's error byte (CMD13), COMM14 = w_late */
static void sd_write(int way, int multi, uint16_t cnt, uint16_t first, uint32_t round)
{
    uint32_t lba, run = 0, t = 0, a, b, busy = 0, worst = 0;
    uint16_t k = 0, st = 0;
    uint8_t r = 0;
    w_late = 0;
    if (cnt + (uint32_t)first > ZONE_N || !first) r = 0xEF;
    if (!r) out_fill(round, (uint8_t)(way | (multi ? 16 : 0)));
    t_start();
    while (!r && k < cnt) {
        a = t_lines();
        lba = file_lba(ZONE_SEC + first + k, &run);
        if (!lba) { r = 0xEF; break; }
        if ((last_r1 = cmd(multi ? 25 : 24, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); r = 0xE1; break; }
        for (;;) {
            out_num((uint16_t)(first + k));
            r = wr_block(way, multi ? 0xFC : 0xFE);
            b = t_lines();
            wait_free();
            t = t_lines();
            busy += t - b;
            if (t - a > worst) worst = t - a;
            a = t;
            if (r) break;
            k++;
            if (!multi || k >= cnt || !--run) break;
        }
        if (multi) {                                          /* no more: the stop token, then the card's last work */
            b = t_lines();
            spi(0xFF); spi(0xFD); spi(0xFF);
            wait_free();
            t = t_lines();
            busy += t - b;
        }
        cs(0); spi(0xFF);
    }
    t = t_lines();
    if (r != 0xEF && r != 0xE1) { st = (uint16_t)(cmd(13, 0, 0x0D) << 8); st |= spi(0xFF); cs(0); spi(0xFF); if (st && !r) r = 0xE3; }
    else if (r == 0xE1) st = (uint16_t)(last_r1 << 8);
    COMMW(2, r << 8 | (k >= cnt ? 1 : 0));
    COMMW(4, cap(t));
    COMMW(6, cap(worst));
    COMMW(8, cap(busy));
    COMMW(10, k);
    COMMW(12, st);
    COMMW(14, w_late);
}

/* COMM2 = error << 8 | 1 all read, COMM4 = wrong bytes, COMM6 = the first wrong sector, COMM8 = its first wrong byte's place */
static void sd_back(int way, uint16_t cnt, uint16_t first, uint32_t round)
{
    uint16_t k, bad = 0, at = 0, in = 0, d, i;
    uint8_t r = 0;
    out_fill(round, (uint8_t)way);
    for (k = 0; k < cnt && !r; k++) {
        r = read1(file_lba(ZONE_SEC + first + k, 0), 0);
        out_num((uint16_t)(first + k));
        if (!r && (d = zone_diff())) {
            if (!bad) { at = (uint16_t)(first + k); for (i = 0; i < 512 && sec[i] == out[i]; i++) ; in = i; }
            bad = bad + d < bad ? 0xFFFF : (uint16_t)(bad + d);
        }
    }
    COMMW(2, r << 8 | (r ? 0 : 1));
    COMMW(4, bad);
    COMMW(6, at);
    COMMW(8, in);
}

/* COMM2 = error << 8 | how many of the zone's sectors carry their mark, COMM4 = the first that does not (all: ZONE_N) */
static void sd_zone(void)
{
    uint16_t z = 0;
    uint8_t r = 0;
    if (f_size < (ZONE_SEC + ZONE_N) * 512UL) r = 0xEF;
    for (; z < ZONE_N && !r; z++) {
        r = read1(file_lba(ZONE_SEC + z, 0), 0);
        if (!r && !zone_ours(z)) break;
    }
    COMMW(2, r << 8 | (z >= ZONE_N ? 1 : 0));
    COMMW(4, z);
}

/* the run count: COMM2 = error << 8 | 1 written and right, COMM8 = the count found */
static void sd_count(void)
{
    uint32_t lba = file_lba(ZONE_SEC, 0), count = 0;
    uint8_t r = read1(lba, 0), ok = 0;
    if (!r && !zone_ours(0)) r = 0xEC;
    if (!r) {
        count = (uint32_t)sec[12] << 24 | (uint32_t)sec[13] << 16 | (uint32_t)sec[14] << 8 | sec[15];
        out_fill(count + 1, 0xCC);
        out_num(0);
        if ((last_r1 = cmd(24, sdhc ? lba : lba << 9, 0xFF)) != 0) r = 0xE1;
        else { r = wr_block(0, 0xFE); wait_free(); }
        cs(0); spi(0xFF);
    }
    if (!r) r = read1(lba, 0);
    if (!r) ok = !zone_diff();
    COMMW(2, r << 8 | ok);
    COMML(8, count);
}

#ifndef HOSTTEST
/* the save memory: bank 31's upper 256 KB in window 1.  Odd bytes */
static vu8 *sv_on(uint16_t o, int w)
{
    *(vu16 *)0xA130F0 = CT0;
    *(vu16 *)0xA130F2 = 31;
    if (w) *(vu16 *)0xA130F0 = CT0 | 0x2000;
    return (vu8 *)(0x0C0001UL + ((uint32_t)o << 1));
}
static void sv_off(void) { *(vu16 *)0xA130F0 = CT0; *(vu16 *)0xA130F2 = 1; }
static void save_rd(uint16_t o)
{
    vu8 *p = sv_on(o, 0);
    uint16_t v[6], i;
    for (i = 0; i < 6; i++, p += 2) v[i] = *p;
    sv_off();
    for (i = 0; i < 6; i++) COMMW(2 + i * 2, v[i]);
}
static void save_wr(int w, uint16_t o, uint8_t b)
{
    vu8 *p = sv_on(o, w);
    uint16_t v;
    *p = b;
    p = sv_on(o, 0);
    v = *p;
    sv_off();
    COMMW(2, v);
}
#endif

void sdx_dispatch(uint16_t c)
{
    uint16_t a2 = COMMR(2), a12 = COMMR(12);
    uint32_t a8 = (uint32_t)COMMR(8) << 16 | COMMR(10);
    uint8_t h = (uint8_t)(c >> 8), l = (uint8_t)c;
#ifndef HOSTTEST
    __asm__ volatile("move.w #0x2700,%%sr" : : : "cc");
#endif
    RV(1);
    if (h == 0x0D) sd_init();
    else if (c == 0x0E00) sd_mount();
    else if (c == 0x0E01) sd_name();
    else if (h == 0x0F) sd_read(l & 15, l >> 4 & 1, a2, 0);
    else if (h == 0x10) sd_zone();
    else if (h == 0x11) sd_write(l & 15, l >> 4, a2, a12, a8);
    else if (h == 0x12) sd_read(l, 0, a2, 1);
    else if (c == 0x1600) sd_count();
    else if (h == 0x16) sd_back(l - 1, a2, a12, a8);
#ifndef HOSTTEST
    else if (h == 0x14) save_rd(a2);
    else if (h == 0x15) save_wr(l & 1, a2, (uint8_t)a12);
    else if (h == 0x13) { COMMW(2, STE_R()); COMMW(4, *(vu16 *)0xA130E6); COMMW(6, *(vu16 *)0xA130D4); }
#endif
    RV(0);
#if !defined HOSTTEST && !defined MDONLY
    *(vu16 *)0xA15120 = 0;
#endif
}

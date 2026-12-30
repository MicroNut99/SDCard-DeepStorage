/* xs.c - the Mega EverDrive X5 probe's 68000 side (29 Dec 2026).
 *
 * The X series has no MCU between the game and the sdcard: the card is on an SPI port of the cart, and the game speaks
 * the SD protocol and reads FAT32 itself. The registers below are krikzz's (extended_ssf-v2.txt, 22.09.2014, and his
 * ssf-ex sample) and were proven on an X7 (../x7sd). On the X5 nothing is known: this program asks.
 *   0xA130E0  SPI data: a write clocks a byte (or a word, 16-bit mode) out and in; the read gives what came in
 *   0xA130E4  status: bit 0 the port ready
 *   0xA130E6  config: bit 0 = 1 the card not selected, bit 1 the 16-bit mode, bit 2 auto read (each read gives a word
 *             and fetches the next; the first read is a dummy; the mode takes the sector's CRC itself)
 *
 * RULES: every command runs with RV = 1 (but 0x12, which switches it per sector) and interrupts off. With RV = 1 the
 * cart is not at 0x880000 and a read there never ends, so all of this file, code and constants, goes to work RAM (the
 * Makefile renames every section into .data and stops the build if one is left) and no string literal is used. Every
 * wait has a limit. The same file runs on a PC against a pretend card (tools/hosttest.c, HOSTTEST), and in the Genesis-only
 * X3 probe (../x3probe, MDONLY): there is no 32X there, so no RV and no COMM registers (0xA15100 is never touched); the
 * words go through xs_comm[] in work RAM.
 *
 * Commands (COMM0; arguments in COMM2 / COMM8 / COMM12; answers in COMM2..COMM14, then COMM0 = 0):
 *   0x0Dpp INIT   the card started in SPI mode, pp = 1: waiting for the status' ready bit after every byte
 *   0x0E01 SEC0   sector 0 alone
 *   0x0E00 MOUNT  the FAT32 volume, X5SDDATA.BIN (in /X5PROBE/, the root or a top-level folder), its pieces on the card
 *   0x0Fmm READ   mm bits 0-3 the way (0 a byte at a time, 1 the 16-bit mode, 2 auto read as the X7 test's loop, 3 auto
 *                 read, 16 moves in a row, 4 auto read with the ready bit waited for), bit 4: every word checked;
 *                 COMM2 = KB.  Timed when not checked
 *   0x10mm RAND   COMM2 single sectors from places far apart, each with its own CMD17, way mm
 *   0x11zz WRITE  the save zone at the file's end, half zz: its counter read, one more written (CMD24), read back; then
 *                 32 sectors written one by one and read back.  Only over sectors that carry the zone's mark
 *   0x12mm GAME   as 0x0F, RV = 0 between the sectors (the SH2s get the cart back)
 *   0x13rr REGS   three words from 0xA13000 + COMM2, with RV = rr, each read twice
 *   0x14kk SAVE   six bytes of save memory at byte offset COMM2; kk = 0 bank 31's upper half, 1 0x200001 (0xA130F1)
 *   0x15kw SAVE   one byte COMM12 to it, k the kind, w = 1 with the write bit
 *   0x1600 WHICH  the usual header: which of 0xA130F1, F3 .. FF show the save memory at 0x200001 when 1 is written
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
static uint8_t sdhc, polled;
static uint8_t last_tok, last_r1;
static uint32_t fat_lba, data_lba, root_clu;
static uint8_t spc_shift;
static uint32_t f_clu, f_size;
#define MAXEXT 64
static struct { uint32_t lba, n; } ext[MAXEXT];     /* the file's pieces, in sectors */
static uint8_t next_;
static uint16_t frames;
static uint8_t vlast;
/* names and marks: bytes in work RAM, never string literals */
#ifdef X3NAMES
static uint8_t n_data[11] = { 'X','3','S','D','D','A','T','A','D','A','T' };
static uint8_t n_fold[11] = { 'X','3','P','R','O','B','E',' ',' ',' ',' ' };
#else
static uint8_t n_data[11] = { 'X','5','S','D','D','A','T','A','B','I','N' };
static uint8_t n_fold[11] = { 'X','5','P','R','O','B','E',' ',' ',' ',' ' };
#endif
static uint8_t z_mark[8]  = { 'D','E','E','P','S','T','O','R' };
#define ZONE_SEC 4096u                              /* the zone starts after the 2 MB pattern: 2 x 64 sectors */

static void tick(void) { uint8_t v = VCNT_R(); if (v < vlast && vlast - v > 8) frames++; vlast = v; }   /* (the counter steps back by 5 once a frame) */
static void ready(void) { uint16_t i; for (i = 0; i < 400 && !(STE_R() & 1); i++) ; }
static void cs(int on) { cfg = on ? (uint16_t)(cfg & ~1) : (uint16_t)(cfg | 1); CFG_W(cfg); }
static uint8_t spi(uint8_t b) { SPI_W(b); if (polled) ready(); return (uint8_t)SPI_R(); }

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
static void sd_init(int poll)
{
    uint16_t i, n = 0, st0 = STE_R();
    uint8_t r0, r8, ra = 0xFF;
    uint32_t r7 = 0, ocr = 0;
    polled = (uint8_t)poll;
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

/* the token, then 512 bytes into sec.  way: see the top.  0 = right */
static uint8_t rd_block(int way)
{
    uint16_t i;
    uint8_t t = 0xFF;
    for (i = 0; i < 30000; i++) if ((t = spi(0xFF)) != 0xFF) break;
    last_tok = t;
    if (t != 0xFE) return 0xD2;
    if (way >= 2) {
        cfg |= 6; CFG_W(cfg);
        (void)SPI_R();                                       /* the first read starts the mode */
#ifdef HOSTTEST
        for (i = 0; i < 256; i++) { uint16_t w = SPI_R(); sec[i * 2] = (uint8_t)(w >> 8); sec[i * 2 + 1] = (uint8_t)w; }
#else
        {
            uint16_t *p = (uint16_t *)sec;
            if (way == 2) {                                  /* the X7 test's loop: a move and a sum */
                static uint32_t keep;
                uint32_t sum = 0;
                for (i = 256; i; i--) { uint16_t w = SPI_R(); *p++ = w; sum += w; }
                keep += sum;
            } else if (way == 3) {
                vu16 *port = (vu16 *)0xA130E0;
                i = 15;
                __asm__ volatile("1:\n\t.rept 16\n\tmove.w (%1),(%0)+\n\t.endr\n\tdbra %2,1b"
                                 : "+a"(p), "+a"(port), "+d"(i) : : "memory", "cc");
            } else
                for (i = 256; i; i--) { ready(); *p++ = SPI_R(); }
        }
#endif
        if (way == 4) ready();
        cfg &= (uint16_t)~6; CFG_W(cfg);
    } else if (way == 1) {
        cfg |= 2; CFG_W(cfg);
        for (i = 0; i < 512; i += 2) {
            uint16_t w;
            SPI_W(0xFFFF);
            if (polled) ready();
            w = SPI_R();
            sec[i] = (uint8_t)(w >> 8); sec[i + 1] = (uint8_t)w;
        }
        cfg &= (uint16_t)~2; CFG_W(cfg);
        spi(0xFF); spi(0xFF);                                /* CRC */
    } else {
        uint8_t *d = sec;
        for (i = 512; i; i--) { SPI_W(0xFF); if (polled) ready(); *d++ = (uint8_t)SPI_R(); }
        spi(0xFF); spi(0xFF);
    }
    return 0;
}

static uint8_t read1(uint32_t lba, int way)
{
    uint8_t r;
    if ((last_r1 = cmd(17, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD7; }
    r = rd_block(way);
    cs(0); spi(0xFF);
    return r;
}
static uint8_t rd_open(uint32_t lba)
{
    if ((last_r1 = cmd(18, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD1; }
    return 0;
}
static void wait_free(void) { uint32_t i; for (i = 0; i < 300000 && spi(0xFF) != 0xFF; i++) if (!(i & 15)) tick(); }
static void rd_close(void) { cmd(12, 0, 0x61); wait_free(); cs(0); spi(0xFF); }

/* one sector from out[] with CMD24.  0 = the card took it and its status afterwards is clean */
static uint8_t write1(uint32_t lba)
{
    uint16_t i;
    uint8_t r;
    if ((last_r1 = cmd(24, sdhc ? lba : lba << 9, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xE1; }
    spi(0xFF);
    spi(0xFE);
    for (i = 0; i < 512; i++) spi(out[i]);
    spi(0xFF); spi(0xFF);
    r = spi(0xFF);
    wait_free();
    cs(0); spi(0xFF);
    if ((r & 0x1F) != 5) return r ? r : 0xE2;
    r = cmd(13, 0, 0x0D);                                    /* SEND_STATUS: R1, then the error byte */
    i = spi(0xFF);
    cs(0); spi(0xFF);
    return (r | i) ? 0xE3 : 0;
}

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
/* a folder from cluster c, at most budget sectors: X5SDDATA.BIN; root: the folder X5PROBE (returned) and the others */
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

/* COMM2 = error << 8 | 1 the file | 2 in /X5PROBE/; COMM4 = sector 0's signature; COMM6 = sectors a cluster;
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

/* sec against the pattern of the file's sector s: the wrong words; the first one's place and value kept */
static uint16_t w_at, w_got;
static uint16_t check_sec(uint32_t s)
{
    uint16_t i, bad = 0, w, e, lo = (uint16_t)(s << 8), hi = (uint16_t)((uint16_t)(s >> 8) * 0x1F3Du) ^ 0xA5C3;
    for (i = 0; i < 256; i++) {
        w = (uint16_t)(sec[i * 2] << 8 | sec[i * 2 + 1]);
        e = (uint16_t)(lo + i) ^ hi;
        if (w != e) { if (!bad) { w_at = i; w_got = w; } bad++; }
    }
    return bad;
}

/* COMM2 = error << 8 | 1 all read, COMM4 = frames, COMM6 = the first wrong word's value, COMM8 = KB read,
   COMM10 = the first wrong word's place in its sector, COMM12 = wrong words */
static void sd_read(int way, int check, uint16_t kb, int game)
{
    uint32_t s = 0, n = (uint32_t)kb << 1, bad = 0, run = 0, lba;
    uint16_t at = 0, got = 0, b;
    uint8_t r = 0;
    frames = 0; vlast = VCNT_R();
    while (!r && s < n && (lba = file_lba(s, &run))) {
        r = rd_open(lba);
        while (!r && run-- && s < n) {
            r = rd_block(way);
            if (game) RV(0);
            if (r) break;
            if (check && (b = check_sec(s))) { if (!bad) { at = w_at; got = w_got; } bad += b; }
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
    COMMW(2, r << 8 | (s >= n ? 1 : 0));
    COMMW(4, frames);
    COMMW(6, got);
    COMMW(8, s >> 1);
    COMMW(10, at);
    COMML(12, bad);
}

/* COMM2 = error << 8 | 1, COMM4 = frames, COMM6 = sectors, COMM12 = wrong words.  (the check is in the time: about 6 ms) */
static void sd_random(int way, uint16_t cnt)
{
    uint32_t s = 5, bad = 0;
    uint16_t k;
    uint8_t r = 0;
    frames = 0; vlast = VCNT_R();
    for (k = 0; k < cnt && !r; k++) {
        r = read1(file_lba(s, 0), way);
        tick();
        if (!r) bad += (uint16_t)(sec[0] << 8 | sec[1]) != ((uint16_t)(s << 8) ^ (uint16_t)((uint16_t)(s >> 8) * 0x1F3Du) ^ 0xA5C3);
        s = (s + 1237) & 4095;
    }
    COMMW(2, r << 8 | (r ? 0 : 1));
    COMMW(4, frames);
    COMMW(6, k);
    COMML(12, bad);
}

/* the save zone: each sector starts with DEEPSTOR and its own number (the PC made it so).  z = the zone's sector */
static int zone_ours(uint16_t z)
{
    uint16_t i;
    for (i = 0; i < 8; i++) if (sec[i] != z_mark[i]) return 0;
    return sec[8] == 0 && sec[9] == z;
}
static void zone_make(uint16_t z, uint32_t count)
{
    uint16_t i;
    for (i = 0; i < 8; i++) out[i] = z_mark[i];
    out[8] = 0; out[9] = (uint8_t)z; out[10] = 0; out[11] = 0;
    out[12] = (uint8_t)(count >> 24); out[13] = (uint8_t)(count >> 16); out[14] = (uint8_t)(count >> 8); out[15] = (uint8_t)count;
    for (i = 16; i < 512; i++) out[i] = (uint8_t)(i * 7 + z * 13 + count * 31);
}
static uint16_t zone_diff(void) { uint16_t i, n = 0; for (i = 0; i < 512; i++) if (sec[i] != out[i]) n++; return n; }

/* COMM2 = error << 8 | how far (1 the zone is ours, 2 counter written, 4 it reads back, 8 the 32 sectors written, 16 they
   read back), COMM4 = frames for the 32, COMM8 = the counter found, COMM12 = wrong bytes, COMM14 = the R1 of the last command */
static void sd_write(int half)
{
    uint16_t z0 = half ? 64 : 0, k, wrong = 0, t = 0;
    uint32_t count = 0, lba;
    uint8_t r = 0, far = 0;
    if (f_size < (ZONE_SEC + 128) * 512UL || !(lba = file_lba(ZONE_SEC + z0, 0))) r = 0xEF;
    if (!r) r = read1(lba, 0);
    if (!r && !zone_ours(z0)) r = 0xEC;
    if (!r) {
        far = 1;
        count = (uint32_t)sec[12] << 24 | (uint32_t)sec[13] << 16 | (uint32_t)sec[14] << 8 | sec[15];
        zone_make(z0, count + 1);
        r = write1(lba);
    }
    if (!r) { far |= 2; r = read1(lba, 0); }
    if (!r) { wrong = zone_diff(); if (!wrong) far |= 4; }
    if (!r && !wrong) {
        for (k = 1; k <= 32 && !r; k++) {                     /* all of them ours? before the first is written */
            r = read1(file_lba(ZONE_SEC + z0 + k, 0), 0);
            if (!r && !zone_ours((uint16_t)(z0 + k))) r = 0xEC;
        }
        frames = 0; vlast = VCNT_R();
        for (k = 1; k <= 32 && !r; k++) {
            zone_make((uint16_t)(z0 + k), count + 1);
            tick();
            r = write1(file_lba(ZONE_SEC + z0 + k, 0));
            tick();
        }
        t = frames;
        if (!r) far |= 8;
        for (k = 1; k <= 32 && !r; k++) {
            r = read1(file_lba(ZONE_SEC + z0 + k, 0), 0);
            zone_make((uint16_t)(z0 + k), count + 1);
            if (!r) wrong += zone_diff();
        }
        if (!r && !wrong) far |= 16;
    }
    COMMW(2, r << 8 | far);
    COMMW(4, t);
    COMML(8, count);
    COMMW(12, wrong);
    COMMW(14, last_r1);
}

#ifndef HOSTTEST
static void regs(int rv, uint16_t o)
{
    vu16 *a = (vu16 *)(0xA13000UL + (o & 0xFE));
    uint16_t v[3], w[3], i;
    RV((uint8_t)rv);
    for (i = 0; i < 3; i++) { v[i] = a[i]; w[i] = a[i]; }
    RV(0);
    for (i = 0; i < 3; i++) { COMMW(2 + i * 4, v[i]); COMMW(4 + i * 4, w[i]); }
}
/* the save memory: kind 0 bank 31's upper 256 KB in window 1 (the extended mapper), 1 0x200001 with 0xA130F1 (the
   standard way).  Odd bytes */
static vu8 *sv_on(int kind, uint16_t o, int w)
{
    if (kind == 0) {
        *(vu16 *)0xA130F0 = CT0;
        *(vu16 *)0xA130F2 = 31;
        if (w) *(vu16 *)0xA130F0 = CT0 | 0x2000;
        return (vu8 *)(0x0C0001UL + ((uint32_t)o << 1));
    }
    *(vu8 *)0xA130F1 = w ? 1 : 3;
    return (vu8 *)(0x200001UL + ((uint32_t)o << 1));
}
static void sv_off(int kind)
{
    if (kind == 0) { *(vu16 *)0xA130F0 = CT0; *(vu16 *)0xA130F2 = 1; }
    else *(vu8 *)0xA130F1 = 0;
}
static void save_rd(int kind, uint16_t o)
{
    vu8 *p = sv_on(kind, o, 0);
    uint16_t v[6], i;
    for (i = 0; i < 6; i++, p += 2) v[i] = *p;
    sv_off(kind);
    for (i = 0; i < 6; i++) COMMW(2 + i * 2, v[i]);
}
static void save_wr(int kind, int w, uint16_t o, uint8_t b)
{
    vu8 *p = sv_on(kind, o, w);
    uint16_t v;
    *p = b;
    p = sv_on(kind, o, 0);
    v = *p;
    sv_off(kind);
    COMMW(2, v);
}
/* probe C, after its mark (X5) is at 0x200001: COMM2 bit n = 0xA130F1 + 2n brings it up with a 1, COMM4 the same bit = and
   takes it away again with a 0 */
static void which(void)
{
    vu8 *p = (vu8 *)0x200001UL, *r = (vu8 *)0xA130F1UL;
    uint16_t i, up = 0, down = 0;
    r[0] = 0;
    for (i = 0; i < 8; i++) {
        r[i * 2] = 1;
        if (p[0] == 0x58 && p[2] == 0x35) up |= (uint16_t)(1u << i);
        r[i * 2] = 0;
        if (!(p[0] == 0x58 && p[2] == 0x35)) down |= (uint16_t)(1u << i);
        r[0] = 0;
    }
    for (i = 1; i < 8; i++) r[i * 2] = (uint8_t)i;           /* (a cart with bank registers there: its banks again) */
    r[0] = 0;
    COMMW(2, up);
    COMMW(4, down);
}
#endif

void sdx_dispatch(uint16_t c)
{
    uint16_t a2 = COMMR(2), a12 = COMMR(12);
    uint8_t h = (uint8_t)(c >> 8), l = (uint8_t)c;
    (void)a12;
#ifndef HOSTTEST
    __asm__ volatile("move.w #0x2700,%%sr" : : : "cc");
#endif
    RV(1);
    if (h == 0x0D) sd_init(l);
    else if (c == 0x0E01) {
        uint8_t r = read1(0, 0);
        COMMW(2, r << 8 | last_r1);
        COMMW(4, last_tok);
        COMMW(6, le16(&sec[510]));
    }
    else if (h == 0x0E) sd_mount();
    else if (h == 0x0F) sd_read(l & 15, l >> 4 & 1, a2, 0);
    else if (h == 0x10) sd_random(l, a2);
    else if (h == 0x11) sd_write(l);
    else if (h == 0x12) sd_read(l, 0, a2, 1);
#ifndef HOSTTEST
    else if (h == 0x13) regs(l, a2);
    else if (h == 0x14) save_rd(l, a2);
    else if (h == 0x15) save_wr(l >> 4, l & 1, a2, (uint8_t)a12);
    else if (h == 0x16) which();
#endif
    RV(0);
#if !defined HOSTTEST && !defined MDONLY
    *(vu16 *)0xA15120 = 0;
#endif
}

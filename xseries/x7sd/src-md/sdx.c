/* sdx.c - the X7 SD card probe's 68000 side (22 Dec 2026).
 *
 * The Mega EverDrive X series has no MCU between the game and the SD card: the card is on an SPI port of the cart's
 * FPGA, and the game speaks the SD protocol and reads FAT32 itself.  The registers (krikzz's extended_ssf-v2.txt,
 * 22.09.2014, and his ssf-ex-sample):
 *   0xA130E0  SPI data: a write clocks a byte out and in; the read gives the byte in (16 bits in 16-bit mode)
 *   0xA130E4  status: bit 0 SPI ready, bit 14 card type (1 SDHC, 0 SD)
 *   0xA130E6  config (write only): bit 0 the card's chip select (1 = not selected), bit 1 16-bit mode,
 *             bit 2 auto read (with 16-bit mode: each read of 0xA130E0 gives the next word, no write needed)
 * With the 32X on, the 68000 reaches them with RV = 1 only (x7probe, run 7A07), so every command here runs with
 * RV = 1 and interrupts off, and NOTHING here may touch the cart: with RV = 1 the cart is not at 0x880000 and a read
 * there never ends (5D03 on the console).  So this file's code AND constants go to work RAM (the Makefile renames
 * every section into .data and stops the build if one is left), and no string literal is used.
 *
 * The same file builds on a PC against a pretend card (tools/hosttest.c, HOSTTEST) - the protocol and the FAT32 code
 * are run there on a real FAT32 image before any console run.
 *
 * Commands (COMM0 = 0x0Dnn..0x10nn; answers in COMM2..COMM14, then COMM0 = 0):
 *   0x0D00 INIT   the card started in SPI mode: CMD0, CMD8, ACMD41, CMD58
 *   0x0E01 SEC0   sector 0 alone: the read's error, R1, token, signature, partition
 *   0x0E00 MOUNT  the FAT32 volume; X7SDDATA.BIN (in the root or a top-level folder), the folder DOOM32XSD and in it
 *                 DIR.BIN and DOOM_II.WAD
 *   0x0F0m READ   X7SDDATA.BIN, m bit 0 = 0: its first 512 KB a byte at a time, 1: all of it (2 MB) in the 16-bit
 *                 auto-read mode; m bit 1 = 0: timed, the sum of its words; 1: every word against its pattern
 *   0x1000 READW  DOOM_II.WAD whole in the 16-bit mode: the time and the sum of its words
 */
#include <stdint.h>

#ifdef HOSTTEST
void h_spi_w(uint16_t v); uint16_t h_spi_r(void); void h_cfg_w(uint16_t v); uint16_t h_ste_r(void);
uint8_t h_vcnt(void); void h_comm_w(int o, uint16_t v); void h_comm_l(int o, uint32_t v);
#define SPI_W(v) h_spi_w(v)
#define SPI_R()  h_spi_r()
#define CFG_W(v) h_cfg_w(v)
#define STE_R()  h_ste_r()
#define VCNT_R() h_vcnt()
#define COMMW(o, v) h_comm_w(o, (uint16_t)(v))
#define COMML(o, v) h_comm_l(o, (uint32_t)(v))
#else
typedef volatile uint16_t vu16;
#define SPI_W(v) (*(vu16 *)0xA130E0 = (v))
#define SPI_R()  (*(vu16 *)0xA130E0)
#define CFG_W(v) (*(vu16 *)0xA130E6 = (v))
#define STE_R()  (*(vu16 *)0xA130E4)
#define VCNT_R() (*(volatile uint8_t *)0xC00008)
#define COMMW(o, v) (*(vu16 *)(0xA15120 + (o)) = (uint16_t)(v))
#define COMML(o, v) (*(volatile uint32_t *)(0xA15120 + (o)) = (uint32_t)(v))
#endif

static uint16_t cfg = 1;
static uint8_t sec[512] __attribute__((aligned(2)));
static uint8_t sdhc;
static uint8_t last_tok, last_r1;
/* the volume */
static uint32_t fat_lba, data_lba, root_clu;
static uint8_t spc_shift;
static uint32_t f_clu[3], f_size[3];   /* 0 X7SDDATA.BIN, 1 DIR.BIN, 2 DOOM_II.WAD */
static uint16_t frames;
static uint8_t vlast;
/* the 8.3 names, in work RAM (.data), never string literals (those would be read from the cart) */
static uint8_t n_data[11] = { 'X','7','S','D','D','A','T','A','B','I','N' };
static uint8_t n_dir[11]  = { 'D','I','R',' ',' ',' ',' ',' ','B','I','N' };
static uint8_t n_wad[11]  = { 'D','O','O','M','_','I','I',' ','W','A','D' };
static uint8_t n_fold[11] = { 'D','O','O','M','3','2','~','1',' ',' ',' ' };     /* DOOM32XSD's usual short name */
static uint8_t n_long[9]  = { 'D','O','O','M','3','2','X','S','D' };
static uint8_t lfn_at[9]  = { 1, 3, 5, 7, 9, 14, 16, 18, 20 };                   /* its letters in a long-name entry */

static void cs(int on) { cfg = on ? (uint16_t)(cfg & ~1) : (uint16_t)(cfg | 1); CFG_W(cfg); }
static uint8_t spi(uint8_t b) { SPI_W(b); return (uint8_t)SPI_R(); }
static void tick(void) { uint8_t v = VCNT_R(); if (v < vlast) frames++; vlast = v; }

/* a command; CS stays low (the caller reads the rest, then cs(0)); the R1 byte, 0xFF = no answer */
static uint8_t cmd(uint8_t c, uint32_t arg, uint8_t crc)
{
    uint16_t i;
    uint8_t r;
    cs(1);
    spi(0xFF);
    spi((uint8_t)(0x40 | c));
    spi((uint8_t)(arg >> 24)); spi((uint8_t)(arg >> 16)); spi((uint8_t)(arg >> 8)); spi((uint8_t)arg);
    spi(crc);
    for (i = 0, r = 0xFF; i < 2048 && (r = spi(0xFF)) == 0xFF; i++)
        ;
    return r;
}

static uint32_t r32(void) { uint32_t v = spi(0xFF); v = v << 8 | spi(0xFF); v = v << 8 | spi(0xFF); return v << 8 | spi(0xFF); }

static void sd_init(void)
{
    uint16_t i, n;
    uint8_t r0, r8, ra = 0xFF;
    uint32_t r7 = 0, ocr = 0;
    cfg = 1; CFG_W(cfg);
    for (i = 0; i < 20; i++) spi(0xFF);                      /* 160 clocks with the card not selected */
    r0 = cmd(0, 0, 0x95); cs(0); spi(0xFF);
    r8 = cmd(8, 0x1AA, 0x87);
    if (!(r8 & 0x04)) r7 = r32();
    cs(0); spi(0xFF);
    for (n = 0; n < 4000; n++) {
        cmd(55, 0, 0x65); cs(0); spi(0xFF);
        ra = cmd(41, 0x40000000UL, 0x77); cs(0); spi(0xFF);
        if (ra == 0) break;
    }
    if (cmd(58, 0, 0xFD) == 0) ocr = r32();
    cs(0); spi(0xFF);
    sdhc = (ocr & 0x40000000UL) ? 1 : 0;
    COMMW(2, r0 << 8 | r8);
    COMMW(4, r7);
    COMMW(6, ra << 8 | (n > 255 ? 255 : n));
    COMMW(8, ocr >> 16);
    COMMW(10, STE_R());
    COMMW(12, sdhc);
}

/* the data token, then 512 bytes into d: a byte at a time, or in the 16-bit auto-read mode (krikzz's diskReadFast:
   one read to start it, then 256 words; the CRC is taken by the mode itself) */
static uint32_t blk_sum;                 /* the sum of the block's 256 big-endian words, made while reading */
static uint8_t rd_block(uint8_t *d, int fast)
{
    uint16_t i;
    uint8_t t = 0xFF;
    uint32_t sum = 0;
    for (i = 0; i < 8192; i++) if ((t = spi(0xFF)) == 0xFE) break;
    last_tok = t;
    if (i == 8192) return 0xD2;
    if (fast) {
        cfg |= 6; CFG_W(cfg);
        (void)SPI_R();
#ifdef HOSTTEST
        for (i = 0; i < 256; i++) { uint16_t w = SPI_R(); *d++ = (uint8_t)(w >> 8); *d++ = (uint8_t)w; sum += w; }
#else
        {   /* the loop a game would use: a word from the port into RAM (sec is at an even address) */
            uint16_t *p = (uint16_t *)d;
            for (i = 256; i; i--) { uint16_t w = SPI_R(); *p++ = w; sum += w; }
        }
#endif
        cfg &= (uint16_t)~6; CFG_W(cfg);
    } else {
        for (i = 256; i; i--) {
            uint8_t hi, lo;
            SPI_W(0xFF); hi = (uint8_t)SPI_R();
            SPI_W(0xFF); lo = (uint8_t)SPI_R();
            *d++ = hi; *d++ = lo;
            sum += (uint16_t)(hi << 8 | lo);
        }
        spi(0xFF); spi(0xFF);                                 /* CRC */
    }
    blk_sum = sum;
    return 0;
}

/* one sector with CMD17 */
static uint8_t read1(uint32_t lba)
{
    uint8_t r;
    if (!sdhc) lba <<= 9;
    if ((last_r1 = cmd(17, lba, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD7; }
    r = rd_block(sec, 0);
    cs(0); spi(0xFF);
    return r;
}

/* sectors in a row with CMD18 ... CMD12 */
static uint8_t rd_open(uint32_t lba)
{
    if (!sdhc) lba <<= 9;
    if ((last_r1 = cmd(18, lba, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD1; }
    return 0;
}
/* CMD12, its stuff byte, then the card's busy time (it holds its output low) */
static void rd_close(void)
{
    uint16_t i;
    cmd(12, 0, 0x61);
    for (i = 0; i < 0xFFFF && spi(0xFF) != 0xFF; i++)
        ;
    cs(0); spi(0xFF);
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | (uint32_t)le16(p + 2) << 16; }
static uint32_t clu_lba(uint32_t c) { return data_lba + ((c - 2) << spc_shift); }
static uint32_t fat_next(uint32_t c)
{
    if (read1(fat_lba + (c >> 7))) return 0x0FFFFFFF;
    return le32(&sec[(c & 127) << 2]) & 0x0FFFFFFF;
}
static int is_fat32(void) { return sec[0x52] == 'F' && sec[0x53] == 'A' && sec[0x54] == 'T' && le16(&sec[510]) == 0xAA55; }
static int name_is(const uint8_t *e, const uint8_t *n11) { int i; for (i = 0; i < 11; i++) if (e[i] != n11[i]) return 0; return 1; }
static int lfn_is_folder(const uint8_t *e)
{
    int i;
    if ((e[0] & 0x3F) != 1) return 0;
    for (i = 0; i < 9; i++) if ((e[lfn_at[i]] & 0xDF) != (n_long[i] & 0xDF) && e[lfn_at[i]] != n_long[i]) return 0;
    return e[22] == 0 && e[23] == 0;
}

/* a folder from cluster c, at most budget sectors of it.  mode 1 the root: X7SDDATA.BIN, the folder DOOM32XSD (returned),
   the other folders into dirs[]; mode 0 DOOM32XSD: DIR.BIN, DOOM_II.WAD; mode 2 another folder: X7SDDATA.BIN */
#define MAXDIRS 40
static uint32_t dirs[MAXDIRS];
static uint8_t ndirs;
static uint32_t scan_dir(uint32_t c, int mode, uint16_t budget)
{
    uint32_t sub = 0;
    uint16_t k, i;
    int lfn_hit = 0;
    while (c >= 2 && c < 0x0FFFFFF8) {
        for (k = 0; k < (1u << spc_shift); k++) {
            if (!budget-- || read1(clu_lba(c) + k)) return sub;
            for (i = 0; i < 512; i += 32) {
                const uint8_t *e = &sec[i];
                uint32_t cl;
                if (e[0] == 0) return sub;
                if (e[0] == 0xE5) { lfn_hit = 0; continue; }
                if (e[11] == 0x0F) { if ((e[0] & 0x3F) == 1) lfn_hit = lfn_is_folder(e); continue; }
                cl = (uint32_t)le16(e + 20) << 16 | le16(e + 26);
                if (e[11] & 0x10) {
                    if (mode == 1 && (lfn_hit || name_is(e, n_fold))) sub = cl;
                    else if (mode == 1 && e[0] != '.' && ndirs < MAXDIRS) dirs[ndirs++] = cl;
                } else if (!(e[11] & 0x08)) {
                    if (mode != 0 && !f_clu[0] && name_is(e, n_data)) { f_clu[0] = cl; f_size[0] = le32(e + 28); }
                    if (mode == 0 && name_is(e, n_dir)) { f_clu[1] = cl; f_size[1] = le32(e + 28); }
                    if (mode == 0 && name_is(e, n_wad)) { f_clu[2] = cl; f_size[2] = le32(e + 28); }
                }
                lfn_hit = 0;
            }
        }
        c = fat_next(c);
    }
    return sub;
}

/* COMM2 = error << 8 | found (1 X7SDDATA.BIN, 2 DIR.BIN, 4 DOOM_II.WAD, 8 the folder); the error: a read's (D7 / D2),
   0xEE no FAT32 volume; COMM4 = sector 0's signature, COMM6 = sectors a cluster, COMM8 / COMM12 = the two sizes */
static void sd_mount(void)
{
    uint32_t part = 0, sub = 0, fs;
    uint8_t r, nf, spc = 0, err = 0;
    uint16_t sig = 0;
    int i;
    for (i = 0; i < 3; i++) f_clu[i] = f_size[i] = 0;
    ndirs = 0;
    r = read1(0);
    if (r) err = r;
    else {
        sig = le16(&sec[510]);
        if (!is_fat32()) {
            part = le32(&sec[0x1C6]);
            r = read1(part);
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
        if (sub) scan_dir(sub, 0, 256);
        for (i = 0; i < ndirs && !f_clu[0]; i++) scan_dir(dirs[i], 2, 64);
    }
    COMMW(2, err << 8 | (f_clu[0] ? 1 : 0) | (f_clu[1] ? 2 : 0) | (f_clu[2] ? 4 : 0) | (sub ? 8 : 0));
    COMMW(4, sig);
    COMMW(6, spc);
    COMML(8, f_size[0]);
    COMML(12, f_size[2]);
}

/* file f (at most max bytes of it), following its clusters.  check 0: timed - only the sum of its words, made while
   reading (whole sectors; the last one of an odd-sized file word by word); check 1: every word against the pattern.
   COMM2 = error << 8 | 1 when all was read, COMM4 = frames, COMM6 = the first wrong sector, COMM8 = bytes,
   COMM12 = the sum (check 0) or the wrong words (check 1) */
static void sd_read_file(int f, int fast, int check, uint32_t max)
{
    uint32_t c = f_clu[f], done = 0, bad = 0, firstbad = 0, sum = 0, len = f_size[f], idx = 0;
    uint8_t r = 0;
    if (len > max) len = max;
    frames = 0; vlast = VCNT_R();
    while (!r && done < len && c >= 2 && c < 0x0FFFFFF8) {
        uint16_t k;
        r = rd_open(clu_lba(c));
        for (k = 0; !r && k < (1u << spc_shift) && done < len; k++) {
            uint16_t i;
            r = rd_block(sec, fast);
            if (r) break;
            if (!check && done + 512 <= len) sum += blk_sum;
            else for (i = 0; i < 512 && done + i < len; i += 2, idx++) {
                uint16_t w = (uint16_t)(sec[i] << 8);
                if (done + i + 1 < len) w |= sec[i + 1];      /* (an odd length: nothing past the file's end) */
                sum += w;
                if (check && w != (uint16_t)((idx & 0xFFFF) ^ (uint16_t)((uint16_t)(idx >> 16) * 0x1F3Du) ^ 0xA5C3)) {
                    if (!bad) firstbad = done >> 9;
                    bad++;
                }
            }
            done += 512;
            tick();
        }
        rd_close();
        tick();
        if (!r) c = fat_next(c);
    }
    if (done > len) done = len;
    COMMW(2, r << 8 | (done >= len && len ? 1 : 0));
    COMMW(4, frames);
    COMMW(6, firstbad);
    COMML(8, done);
    COMML(12, check ? bad : sum);
}

void sdx_dispatch(uint16_t c)
{
#ifndef HOSTTEST
    __asm__ volatile("move.w #0x2700,%%sr\n\tmove.b #1,0xA15107" : : : "memory", "cc");
#endif
    if ((c >> 8) == 0x0D) sd_init();
    else if (c == 0x0E01) {
        uint8_t r = read1(0);
        COMMW(2, r << 8 | last_r1);
        COMMW(4, last_tok << 8);
        COMMW(6, le16(&sec[510]));
        COMMW(8, sec[0] << 8 | sec[1]);
        COMMW(10, sec[0x1C2] << 8 | sec[0x52]);
        COMML(12, le32(&sec[0x1C6]));
    }
    else if ((c >> 8) == 0x0E) sd_mount();
    else if ((c >> 8) == 0x0F)                  /* bit 0: the 16-bit mode; bit 1: the slow check of every word */
        sd_read_file(0, c & 1, (c >> 1) & 1, (c & 1) ? 0x200000UL : 0x80000UL);
    else if ((c >> 8) == 0x10) sd_read_file(2, 1, 0, 0x2000000UL);
#ifndef HOSTTEST
    __asm__ volatile("move.b #0,0xA15107" : : : "memory", "cc");
    *(vu16 *)0xA15120 = 0;
#endif
}

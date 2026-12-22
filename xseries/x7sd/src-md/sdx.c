/* sdx.c - the X7 SD card probe's 68000 side (22 Dec 2026).
 *
 * The Mega EverDrive X series has no MCU between the game and the SD card: the card is on an SPI port of the cart's
 * FPGA, and the game speaks the SD protocol and reads FAT32 itself.  The registers (krikzz's extended_ssf-v2.txt,
 * 22.09.2014, and his ssf-ex-sample):
 *   0xA130E0  SPI data: a write clocks a byte out and in; the read gives the byte in (16 bits in 16-bit mode)
 *   0xA130E4  status: bit 0 SPI ready, bit 14 card type (1 SDHC, 0 SD)
 *   0xA130E6  config (write only): bit 0 the card's chip select (1 = not selected), bit 1 16-bit mode,
 *             bit 2 auto read (with 16-bit mode: each read of 0xA130E0 gives the next word, no write needed)
 * With the 32X on, the 68000 reaches them with RV = 1 only (x7probe, run 7A07: 0x400D there, not at RV = 0), so every
 * command here runs with RV = 1 and interrupts off, from work RAM (Makefile: .text renamed .data), both SH2s
 * waiting in SDRAM.  The SD protocol and FAT32 below are written for this probe (the SD Association's simplified
 * specification, Microsoft's FAT32 layout), not copied.
 *
 * Commands (COMM0 = 0x0Dnn..0x10nn; answers in COMM2..COMM14, then COMM0 = 0):
 *   0x0D00 INIT   the card started in SPI mode: CMD0, CMD8, ACMD41, CMD58
 *   0x0E00 MOUNT  sector 0, the FAT32 volume, its root folder: X7SDDATA.BIN, the folder DOOM32XSD (long name) and in it
 *                 DIR.BIN and DOOM_II.WAD
 *   0x0F0m READ   X7SDDATA.BIN whole (at most 2 MB), m = 0 a byte at a time, 1 the 16-bit auto-read mode; every word
 *                 checked against its pattern; the time in frames (the VDP's line counter)
 *   0x1000 READW  DOOM_II.WAD whole in the 16-bit mode: the time and a sum of its words (to compare with the PC's)
 */
#include <stdint.h>

typedef volatile uint16_t vu16;
#define SPI   (*(vu16 *)0xA130E0)
#define STE   (*(vu16 *)0xA130E4)
#define CFG   (*(vu16 *)0xA130E6)
#define VCNT  (*(volatile uint8_t *)0xC00008)
#define COMMW(o) (*(vu16 *)(0xA15120 + (o)))
#define COMML(o) (*(volatile uint32_t *)(0xA15120 + (o)))

static uint16_t cfg = 1;
static uint8_t sec[512];
static uint8_t sdhc;
static uint8_t last_tok, last_r1;
/* the volume */
static uint32_t fat_lba, data_lba, root_clu;
static uint8_t spc_shift;
static uint32_t f_clu[3], f_size[3];   /* 0 X7SDDATA.BIN, 1 DIR.BIN, 2 DOOM_II.WAD */
static uint16_t frames;
static uint8_t vlast;

static void cs(int on) { cfg = on ? (uint16_t)(cfg & ~1) : (uint16_t)(cfg | 1); CFG = cfg; }
static uint8_t spi(uint8_t b) { SPI = b; return (uint8_t)SPI; }
static void tick(void) { uint8_t v = VCNT; if (v < vlast) frames++; vlast = v; }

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
    cfg = 1; CFG = cfg;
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
    COMMW(2) = (uint16_t)(r0 << 8 | r8);
    COMMW(4) = (uint16_t)r7;
    COMMW(6) = (uint16_t)(ra << 8 | (n > 255 ? 255 : n));
    COMMW(8) = (uint16_t)(ocr >> 16);
    COMMW(10) = STE;
    COMMW(12) = sdhc;
}

/* sectors from lba on with CMD18; each one handed to fn; 0 = right, else what failed */
typedef void (*secfn)(const uint8_t *s, int fast);
static uint8_t rd_open(uint32_t lba)
{
    if (!sdhc) lba <<= 9;
    if (cmd(18, lba, 0xFF) != 0) { cs(0); return 0xD1; }
    return 0;
}
static uint8_t rd_block(uint8_t *d, int fast)
{
    uint16_t i;
    uint8_t t = 0xFF;
    for (i = 0; i < 8192; i++) if ((t = spi(0xFF)) == 0xFE) break;
    last_tok = t;
    if (i == 8192) return 0xD2;
    if (fast) {
        uint16_t *w = (uint16_t *)d;
        cfg |= 6; CFG = cfg;
        (void)SPI;                                            /* the first read starts the transfer (krikzz's sample) */
        for (i = 0; i < 256; i++) *w++ = SPI;
        cfg &= ~6; CFG = cfg;
    } else {
        for (i = 0; i < 512; i++) *d++ = spi(0xFF);
        spi(0xFF); spi(0xFF);                                 /* CRC */
    }
    return 0;
}
/* CMD12, then the card's busy time (it holds its output low) before anything else */
static void rd_close(void)
{
    uint16_t i;
    cmd(12, 0, 0x61);
    for (i = 0; i < 0xFFFF && spi(0xFF) != 0xFF; i++)
        ;
    cs(0); spi(0xFF);
}

/* one sector with CMD17 (no stop command, no busy time after) */
static uint8_t read1(uint32_t lba)
{
    uint8_t r;
    if (!sdhc) lba <<= 9;
    if ((last_r1 = cmd(17, lba, 0xFF)) != 0) { cs(0); spi(0xFF); return 0xD7; }
    r = rd_block(sec, 0);
    cs(0); spi(0xFF);
    return r;
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | (uint32_t)le16(p + 2) << 16; }
static uint32_t clu_lba(uint32_t c) { return data_lba + ((c - 2) << spc_shift); }
static uint32_t fat_next(uint32_t c)
{
    if (read1(fat_lba + (c >> 7))) return 0x0FFFFFFF;
    return le32(&sec[(c & 127) << 2]) & 0x0FFFFFFF;
}

static int name_is(const uint8_t *e, const char *n11) { int i; for (i = 0; i < 11; i++) if (e[i] != (uint8_t)n11[i]) return 0; return 1; }

/* folder at cluster c (at most 64 of its clusters): the short names asked for (cluster, size); returns the cluster of
   the folder with the long name "DOOM32XSD"; the clusters of the other folders into dirs[] (for X7SDDATA.BIN, which may
   be beside the ROM rather than in the root) */
static uint32_t dirs[16];
static uint8_t ndirs;
static uint16_t scanned;
static uint32_t scan_dir(uint32_t c, int top)
{
    uint32_t sub = 0;
    int k, i, lfn_hit = 0, nclu = 0;
    while (c >= 2 && c < 0x0FFFFFF8 && nclu++ < 64) {
        for (k = 0; k < (1 << spc_shift); k++) {
            if (scanned >= 400 || read1(clu_lba(c) + k)) return sub;     /* (at most 400 sectors in all) */
            scanned++;
            for (i = 0; i < 512; i += 32) {
                const uint8_t *e = &sec[i];
                if (e[0] == 0) return sub;
                if (e[0] == 0xE5) { lfn_hit = 0; continue; }
                if (e[11] == 0x0F) {                          /* a long name's piece: the first one's 13 letters */
                    if ((e[0] & 0x3F) == 1)
                        lfn_hit = e[1] == 'D' && e[3] == 'O' && e[5] == 'O' && e[7] == 'M' && e[9] == '3' &&
                                  e[14] == '2' && e[16] == 'X' && e[18] == 'S' && e[20] == 'D' && e[22] == 0;
                    continue;
                }
                {
                    uint32_t cl = (uint32_t)le16(e + 20) << 16 | le16(e + 26);
                    if (top == 1 && lfn_hit && (e[11] & 0x10)) sub = cl;
                    else if (top == 1 && (e[11] & 0x10) && e[0] != '.' && ndirs < 16) dirs[ndirs++] = cl;
                    if (name_is(e, "X7SDDATABIN") && !f_clu[0]) { f_clu[0] = cl; f_size[0] = le32(e + 28); }
                    if (top == 0 && name_is(e, "DIR     BIN")) { f_clu[1] = cl; f_size[1] = le32(e + 28); }
                    if (top == 0 && name_is(e, "DOOM_II WAD")) { f_clu[2] = cl; f_size[2] = le32(e + 28); }
                }
                lfn_hit = 0;
            }
        }
        c = fat_next(c);
    }
    return sub;
}

static void sd_mount(void)
{
    uint32_t part = 0, sub;
    uint8_t r = read1(0);
    uint16_t sig = r ? 0 : le16(&sec[510]);
    int i;
    for (i = 0; i < 3; i++) f_clu[i] = f_size[i] = 0;
    COMMW(2) = (uint16_t)(r << 8);
    COMMW(4) = sig;
    if (r) return;
    if (!(sec[0x52] == 'F' && sec[0x53] == 'A' && sec[0x54] == 'T')) {
        part = le32(&sec[0x1C6]);
        if ((r = read1(part)) != 0) { COMMW(2) = (uint16_t)(r << 8 | 1); return; }
    }
    if (!(sec[0x52] == 'F' && sec[0x53] == 'A' && sec[0x54] == 'T')) { COMMW(2) = 0x00EE; return; }
    for (spc_shift = 0; (1 << spc_shift) < sec[0x0D] && spc_shift < 8; spc_shift++)
        ;
    fat_lba = part + le16(&sec[0x0E]);
    { uint32_t fs = le32(&sec[0x24]); uint8_t nf = sec[0x10]; data_lba = fat_lba; while (nf--) data_lba += fs; }
    root_clu = le32(&sec[0x2C]);
    {
        uint8_t spcb = sec[0x0D];
        ndirs = 0; scanned = 0;
        sub = scan_dir(root_clu, 1);
        if (sub) scan_dir(sub, 0);
        for (i = 0; i < ndirs && !f_clu[0]; i++) scan_dir(dirs[i], 2);
        COMMW(6) = (uint16_t)(spcb | (sub ? 0x100 : 0));
        COMMW(10) = scanned;
    }
    COMML(8) = f_size[0];
    COMML(12) = f_size[2];
    COMMW(2) = (uint16_t)(f_clu[0] ? 1 : 0) | (uint16_t)(f_size[1] ? 2 : 0) | (uint16_t)(f_clu[2] ? 4 : 0);
}

/* file f whole (at most max bytes), following its clusters; check = the pattern; the answer in COMM2.. */
static void sd_read_file(int f, int fast, int check, uint32_t max)
{
    uint32_t c = f_clu[f], done = 0, bad = 0, firstbad = 0xFFFFFFFFUL, sum = 0, len = f_size[f], idx = 0;
    uint8_t r = 0;
    if (len > max) len = max;
    frames = 0; vlast = VCNT;
    while (!r && done < len && c >= 2 && c < 0x0FFFFFF8) {
        int k;
        r = rd_open(clu_lba(c));
        for (k = 0; !r && k < (1 << spc_shift) && done < len; k++) {
            uint16_t i;
            r = rd_block(sec, fast);
            if (r) break;
            for (i = 0; i < 512 && done + i < len; i += 2, idx++) {
                uint16_t w = (uint16_t)(sec[i] << 8 | sec[i + 1]);
                sum += w;
                if (check && w != (uint16_t)((idx & 0xFFFF) ^ (uint16_t)((uint16_t)(idx >> 16) * 0x1F3Du) ^ 0xA5C3)) {
                    if (!bad) firstbad = idx << 1;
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
    COMMW(2) = (uint16_t)(r << 8 | (done >= len ? 1 : 0));
    COMMW(4) = frames;
    COMML(8) = done > len ? len : done;
    COMML(12) = check ? bad : sum;
    COMMW(6) = (uint16_t)(check ? (firstbad >> 9) : 0);
}

void sdx_dispatch(uint16_t c)
{
    __asm__ volatile("move.w #0x2700,%%sr\n\tmove.b #1,0xA15107" : : : "memory", "cc");
    switch (c >> 8) {
    case 0x0D: sd_init(); break;
    case 0x0E:
        if (c & 1) {                                          /* 0x0E01: sector 0 alone - the R1, the token, bytes */
            uint8_t r = read1(0);
            COMMW(2) = (uint16_t)(r << 8 | last_r1);
            COMMW(4) = (uint16_t)(last_tok << 8);
            COMMW(6) = le16(&sec[510]);
            COMMW(8) = (uint16_t)(sec[0] << 8 | sec[1]);
            COMMW(10) = (uint16_t)(sec[0x1C2] << 8 | sec[0x52]);
            COMML(12) = le32(&sec[0x1C6]);
        } else
            sd_mount();
        break;
    case 0x0F: sd_read_file(0, c & 1, 1, 0x200000UL); break;
    case 0x10: sd_read_file(2, 1, 0, 0x2000000UL); break;
    }
    __asm__ volatile("move.b #0,0xA15107" : : : "memory", "cc");
    COMMW(0) = 0;
}

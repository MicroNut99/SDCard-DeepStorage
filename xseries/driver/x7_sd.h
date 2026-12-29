/* x7_sd.h - a Mega EverDrive X series SD card reader (FAT32) for a 32X game's 68000, and a one-sector writer.
 *
 * STATUS: the registers, the start of the card, FAT32 and both read modes are the X7 SD probe's, proven on a console
 * (../x7sd, run 5D06: 202 KB/s, the data right). On an X5 the same registers, the fast loop (829 KB/s) and
 * CMD24 writes ran right too (../x5probe, run 5E05). This driver itself has run on a PC (hosttest.c) and in ares only so
 * far. An emulator run is never a console pass.
 *
 * The port: 0xA130E0 data (a write clocks a byte, a read gives the byte that came back), 0xA130E6 config: bit 0 the card
 * not selected, bits 1 + 2 the 16-bit auto-read mode (each read gives a word and fetches the next; the first is a dummy;
 * the mode takes a sector's CRC itself).
 *
 * RULES (each learned on the console):
 *  - on a 32X the port answers with RV = 1 only: the 68000's interrupts off, both SH2s waiting in SDRAM;
 *  - with RV = 1 a 68000 read of the cart (0x880000-0x9FFFFF) NEVER ENDS. So RV is 1 only inside the g_* functions: they
 *    and what they call (x_cs, x_spi, x_cmd, x_wsec, st_*, your sd_byte) are in work RAM (SD_ATTR), with no string, no
 *    const table, no library call. Watch .rodata.str*, and arrays the compiler finds nobody writes (they go to the
 *    cart). Check the LINKED program. Everything else here runs from the cart with RV = 0;
 *  - every wait has a limit.
 *
 * To use: define sd_folder ("/YOURFOLDER/", found in the root or in a folder of the root by its long name) and sd_byte
 * (below), park the SH2s, x_init(), x_mount(), x_find(x_dir, "NAME.EXT", 0) -> xn_clu / xn_size, x_calibrate(x_lba(xn_clu))
 * once on a file of 16 KB or more (picks the fastest loop that reads right), then xf_first = xn_clu; xe_n = 0;
 * x_read(pos, d, n). Release the SH2s between pieces.
 *
 * Writing: g_write() puts 512 bytes on a sector. Make the file on a PC, map its sectors with x_map(), and write only over
 * sectors that already carry your own magic; never touch the FAT.
 *
 * MIT (the protocol notes are krikzz's, extended_ssf-v2.txt).
 */
#include <stdint.h>
#ifndef HOSTTEST
typedef volatile uint16_t vu16;
#define SD_ATTR __attribute__((section(".data"), aligned(2), noinline))     /* in work RAM */
#define RV_ON(sr)  __asm__ volatile("move.w %%sr,%0\n\tmove.w #0x2700,%%sr\n\tmove.b #1,0xA15107" : "=d"(sr) : : "memory", "cc")
#define RV_OFF(sr) __asm__ volatile("move.b #0,0xA15107\n\tmove.w %0,%%sr" : : "d"(sr) : "memory", "cc")
#endif
extern char sd_folder[];
/* one byte to d (in work RAM too: SD_ATTR). The 32X's frame buffer drops a 0 written as a byte: write its word there */
static void sd_byte(uint8_t *d, uint8_t v);
extern uint8_t sd_calbuf[0x8000];       /* 32 KB for x_calibrate, free again after it */

#ifndef HOSTTEST
#define X_W(v)   (*(vu16 *)0xA130E0 = (uint16_t)(v))
#define X_R()    (*(vu16 *)0xA130E0)
#define X_CFG(v) (*(vu16 *)0xA130E6 = (uint16_t)(v))
#define X_CTRL0(v) (*(vu16 *)0xA130F0 = (uint16_t)(v))
#endif

#define X_EOC 0x0FFFFFF8UL
#define X_NEXT 12                       /* extents kept of the open file */

static uint16_t x_cfg = 1;
static uint8_t x_hc, x_fast;            /* a high-capacity card; the read loop (0 bytes .. 3 the fastest), x_calibrate */
static uint8_t x_spc;                   /* log2 of the sectors in a cluster */
static uint32_t x_fat, x_data, x_dir;   /* the FAT's and the data's first sector, the folder's first cluster */
/* the stream */
static uint8_t st_on, st_tok;           /* CMD18 running; inside a sector's data */
static uint16_t st_w;                   /* the next word of the sector (0-256) */
static uint32_t st_lba;                 /* the sector the stream is at */
static uint16_t x_held;                 /* the last word st_words1 took (x_read: a read that goes on at its second byte) */
/* the open file */
static uint32_t xf_first;               /* its first cluster */
static uint32_t xe_base, xe_next;       /* the file's sector where xe[0] starts; the cluster after the last extent */
static uint8_t xe_n;
static struct { uint32_t lba, n; } xe[X_NEXT];
/* the last name found */
static uint32_t xn_clu, xn_size;

static void x_cs(int on) SD_ATTR;
static uint8_t x_spi(uint8_t b) SD_ATTR;
static uint8_t x_cmd(uint8_t c, uint32_t arg, uint8_t crc) SD_ATTR;
static int x_init(void);
static void st_close(void) SD_ATTR;
static int st_need(void) SD_ATTR;
static int st_words(uint16_t *d, uint16_t n) SD_ATTR;
static int st_skip(uint16_t n) SD_ATTR;
static uint16_t st_shift(uint8_t *d, uint16_t n, uint16_t prev) SD_ATTR;
static uint16_t st_shift1(void) SD_ATTR;
static int st_seek(uint32_t lba, uint16_t w) SD_ATTR;
static uint32_t x_lba(uint32_t c);
static uint32_t x_fatnext(uint32_t c);
static uint16_t x_le16(const uint8_t *p);
static uint32_t x_le32(const uint8_t *p);
static char x_up(char c);
static int x_find(uint32_t c, const char *name, int folder);
static int xe_fill(uint32_t clu, uint32_t base);
static uint32_t x_map(uint32_t sec);
static int x_read(uint32_t pos, uint8_t *d, uint16_t n);
static int x_mount(void);
static void x_calibrate(uint32_t lba);
static int x_wsec(uint32_t lba, const uint16_t *src) SD_ATTR;
/* RV = 1 inside these only */
static uint8_t g_cmd(uint8_t c, uint32_t arg, uint8_t crc, uint8_t *resp) SD_ATTR;
static void g_idle(void) SD_ATTR;
static void g_close(void) SD_ATTR;
static int g_words(uint32_t lba, uint16_t w, uint16_t *d, uint16_t n) SD_ATTR;
static int g_bytes(uint32_t lba, uint16_t at, uint8_t *d, uint16_t n) SD_ATTR;
static int g_write(uint32_t lba, const uint16_t *src) SD_ATTR;

static void x_cs(int on) { x_cfg = on ? 0 : 1; X_CFG(x_cfg); }
static uint8_t x_spi(uint8_t b) { X_W(b); return (uint8_t)X_R(); }

/* a command; the card stays selected (the caller goes on, then x_cs(0)); its R1, 0xFF = no answer */
static uint8_t x_cmd(uint8_t c, uint32_t arg, uint8_t crc)
{
    uint16_t i;
    uint8_t r = 0xFF;
    x_cs(1);
    x_spi(0xFF);
    x_spi((uint8_t)(0x40 | c));
    x_spi((uint8_t)(arg >> 24)); x_spi((uint8_t)(arg >> 16)); x_spi((uint8_t)(arg >> 8)); x_spi((uint8_t)arg);
    x_spi(crc);
    if (c == 12)
        x_spi(0xFF);                    /* CMD12's stuff byte */
    for (i = 0; i < 1024 && ((r = x_spi(0xFF)) & 0x80); i++)
        ;
    return r;
}

/* the stream stopped: the auto-read mode off, CMD12, the card's busy time */
static void st_close(void)
{
    uint32_t i;
    if (!st_on)
        return;
    if (x_cfg & 6) { x_cfg &= (uint16_t)~6; X_CFG(x_cfg); }
    st_on = 0;
    st_tok = 0;
    x_cmd(12, 0, 0x61);
    for (i = 0; i < 200000 && x_spi(0xFF) != 0xFF; i++)
        ;
    x_cs(0); x_spi(0xFF);
}

/* at a word to read: past a sector's end (its CRC), the next one's token waited for.  0 = right */
static int st_need(void)
{
    uint32_t i;
    if (st_tok && st_w >= 256) {
        if (x_fast) { x_cfg &= (uint16_t)~6; X_CFG(x_cfg); }     /* (that mode has taken the CRC already) */
        else { x_spi(0xFF); x_spi(0xFF); }
        st_tok = 0; st_w = 0; st_lba++;
    }
    if (!st_tok) {
        for (i = 0; i < 60000 && x_spi(0xFF) != 0xFE; i++)
            ;
        if (i == 60000)
            return -1;
        st_tok = 1; st_w = 0;
        if (x_fast) { x_cfg |= 6; X_CFG(x_cfg); (void)X_R(); }   /* the first read starts the mode (krikzz's sample) */
    }
    return 0;
}

/* n words of the current sector into d */
static int st_words(uint16_t *d, uint16_t n)
{
    st_w += n;
#ifdef HOSTTEST
    if (x_fast) { while (n--) { uint16_t w = X_R(); *d++ = (uint16_t)(w >> 8 | w << 8); } return 0; }
#else
    if (x_fast >= 2) {
        volatile uint16_t *port = (volatile uint16_t *)0xA130E0;
        uint16_t k = n >> 4, t;
        if (k) {
            k--;
            if (x_fast == 3)
                __asm__ volatile("1:\n\t"
                    ".rept 16\n\tmove.w (%1),(%0)+\n\t.endr\n\t"
                    "dbra %2,1b" : "+a"(d), "+a"(port), "+d"(k) : : "memory", "cc");
            else
                __asm__ volatile("1:\n\t"
                    ".rept 16\n\tmove.w (%1),%3\n\tmove.w %3,(%0)+\n\t.endr\n\t"
                    "dbra %2,1b" : "+a"(d), "+a"(port), "+d"(k), "=&d"(t) : : "memory", "cc");
        }
        n &= 15;
        while (n--) *(volatile uint16_t *)d++ = *port;
        return 0;
    }
    if (x_fast) { while (n--) *(volatile uint16_t *)d++ = X_R(); return 0; }
#endif
    while (n--) {
        uint8_t hi = x_spi(0xFF), lo = x_spi(0xFF);
#ifdef HOSTTEST
        *d++ = (uint16_t)(hi | lo << 8);
#else
        *(volatile uint16_t *)d++ = (uint16_t)(hi << 8 | lo);
#endif
    }
    return 0;
}

static int st_skip(uint16_t n)
{
    st_w += n;
    if (x_fast) while (n--) (void)X_R();
    else while (n--) { x_spi(0xFF); x_spi(0xFF); }
    return 0;
}

/* n words to d, each one the low byte of the word before (prev) and the high byte of the next: a file read from an odd
   place.  The last word taken comes back */
static uint16_t st_shift(uint8_t *d, uint16_t n, uint16_t prev)
{
    st_w += n;
    while (n--) {
        uint16_t w;
        if (x_fast) w = X_R();
        else { w = (uint16_t)(x_spi(0xFF) << 8); w |= x_spi(0xFF); }
#ifdef HOSTTEST
        d[0] = (uint8_t)prev; d[1] = (uint8_t)(w >> 8);
#else
        *(volatile uint16_t *)d = (uint16_t)(prev << 8 | w >> 8);
#endif
        d += 2;
        prev = w;
    }
    return prev;
}

static uint16_t st_shift1(void)
{
    uint16_t w;
    st_w++;
    if (x_fast) return X_R();
    w = (uint16_t)(x_spi(0xFF) << 8);
    return (uint16_t)(w | x_spi(0xFF));
}

/* the stream at word w of sector lba: goes on when that is ahead and near, else CMD18 there */
static int st_seek(uint32_t lba, uint16_t w)
{
    if (st_on && st_tok && st_w >= 256 && lba > st_lba && st_need())
        goto fail;
    if (st_on && (lba < st_lba || lba - st_lba > 2 || (lba == st_lba && st_tok && st_w > w)))
        st_close();
    if (!st_on) {
        uint8_t r = x_cmd(18, x_hc ? lba : lba << 9, 0xFF);
        if (r) { x_cs(0); x_spi(0xFF); return -1; }
        st_on = 1; st_tok = 0; st_w = 0; st_lba = lba;
    }
    while (st_lba < lba) {
        if (st_need()) goto fail;
        if (st_lba < lba) { st_skip((uint16_t)(256 - st_w)); if (st_need()) goto fail; }
    }
    if (st_need()) goto fail;
    if (st_w < w) st_skip((uint16_t)(w - st_w));
    return 0;
fail:
    st_on = 1;
    st_close();
    return -1;
}

/* one sector written (CMD24) from src.  0 = the card took it */
static int x_wsec(uint32_t lba, const uint16_t *src)
{
    uint32_t i;
    uint8_t r;
    st_close();
    if (x_cmd(24, x_hc ? lba : lba << 9, 0xFF)) { x_cs(0); x_spi(0xFF); return -1; }
    x_spi(0xFF);
    x_spi(0xFE);
    for (i = 0; i < 256; i++) { x_spi((uint8_t)(src[i] >> 8)); x_spi((uint8_t)src[i]); }
    x_spi(0xFF); x_spi(0xFF);
    r = x_spi(0xFF);
    for (i = 0; i < 400000 && x_spi(0xFF) != 0xFF; i++)
        ;
    x_cs(0); x_spi(0xFF);
    return (r & 0x1F) == 5 && i < 400000 ? 0 : -1;
}

/* a command by itself, resp: 4 bytes after its R1 (when that is no error) */
static uint8_t g_cmd(uint8_t c, uint32_t arg, uint8_t crc, uint8_t *resp)
{
    uint16_t sr;
    uint8_t r, k;
    RV_ON(sr);
    r = x_cmd(c, arg, crc);
    if (resp && !(r & 0x84)) for (k = 0; k < 4; k++) resp[k] = x_spi(0xFF);
    x_cs(0); x_spi(0xFF);
    RV_OFF(sr);
    return r;
}

static void g_idle(void)
{
    uint16_t sr, i;
    RV_ON(sr);
    X_CTRL0(0xC000);                    /* P + X (32X mode), W off */
    x_cs(0);
    for (i = 0; i < 20; i++) x_spi(0xFF);
    RV_OFF(sr);
}

static void g_close(void)
{
    uint16_t sr;
    RV_ON(sr);
    st_close();
    RV_OFF(sr);
}

/* n words from word w of sector lba (inside that sector) */
static int g_words(uint32_t lba, uint16_t w, uint16_t *d, uint16_t n)
{
    uint16_t sr;
    int r;
    RV_ON(sr);
    r = st_seek(lba, w);
    if (!r) r = st_words(d, n);
    RV_OFF(sr);
    return r;
}

/* n bytes from byte at of sector lba (inside that sector) into d.  d even: whole words are written, a last odd byte alone.
   A file read from an odd place in pieces goes on without a new command: x_held keeps the word whose second byte is next */
static int g_bytes(uint32_t lba, uint16_t at, uint8_t *d, uint16_t n)
{
    uint16_t sr, w, k;
    int r = 0;
    RV_ON(sr);
    while (n && !r) {
        w = at >> 1;
        if (at & 1) {
            if (!(st_on && st_tok && st_lba == lba && st_w == w + 1)) {
                if ((r = st_seek(lba, w))) break;
                x_held = st_shift1();
            }
            if (!((uintptr_t)d & 1) && n > 2) {
                k = (uint16_t)((n - 1) >> 1);
                x_held = st_shift(d, k, x_held);
                k <<= 1;
                d += k; n -= k; at += k;
            }
            sd_byte(d++, (uint8_t)x_held);
            n--; at++;
        } else {
            if ((r = st_seek(lba, w))) break;
            k = n >> 1;
            if (k && !((uintptr_t)d & 1)) { st_words((uint16_t *)d, k); k <<= 1; d += k; n -= k; at += k; }
            if (n) { x_held = st_shift1(); sd_byte(d++, (uint8_t)(x_held >> 8)); n--; at++; }
        }
    }
    RV_OFF(sr);
    return r;
}

static int g_write(uint32_t lba, const uint16_t *src)
{
    uint16_t sr;
    int r;
    RV_ON(sr);
    r = x_wsec(lba, src);
    RV_OFF(sr);
    return r;
}

/* ---- from here on: from the cart, RV = 0 ---- */
static int x_init(void)
{
    uint16_t n;
    uint8_t r = 0xFF, o[4];
    st_on = 0;
    g_idle();
    for (n = 0; n < 8 && r != 1; n++) r = g_cmd(0, 0, 0x95, 0);
    if (r != 1)
        return -1;
    (void)g_cmd(8, 0x1AA, 0x87, o);
    for (n = 0; n < 6000; n++) {
        (void)g_cmd(55, 0, 0x65, 0);
        r = g_cmd(41, 0x40000000UL, 0x77, 0);
        if (r == 0) break;
    }
    if (r)
        return -1;
    o[0] = 0;
    (void)g_cmd(58, 0, 0xFD, o);
    x_hc = (o[0] & 0x40) ? 1 : 0;
    if (!x_hc) (void)g_cmd(16, 512, 0xFF, 0);
    return 0;
}

static uint16_t x_le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t x_le32(const uint8_t *p) { return (uint32_t)x_le16(p) | (uint32_t)x_le16(p + 2) << 16; }
static uint32_t x_lba(uint32_t c) { return x_data + ((c - 2) << x_spc); }
static char x_up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

static uint32_t x_fatnext(uint32_t c)
{
    uint16_t w[2];
    if (g_words(x_fat + (c >> 7), (uint16_t)((c & 127) << 1), w, 2))
        return 0x0FFFFFFF;
    return x_le32((uint8_t *)w) & 0x0FFFFFFF;
}

/* name (up to 26 letters, '/' or 0 at its end) in the folder at cluster c: xn_clu, xn_size; 0 = found.
   Its long name when it has one, else its 8.3 name */
static int x_find(uint32_t c, const char *name, int folder)
{
    uint16_t ew[16], i, s, n = 0, clusters = 0;
    uint8_t *e = (uint8_t *)ew;
    uint8_t lm = 0, ln = 0;             /* the long name matches so far; the piece expected next */
    while (name[n] && name[n] != '/') n++;
    while (c >= 2 && c < X_EOC && clusters++ < 64) {
        for (s = 0; s < (1u << x_spc); s++)
            for (i = 0; i < 16; i++) {
                if (g_words(x_lba(c) + s, (uint16_t)(i << 4), ew, 16))
                    return -1;
                if (e[0] == 0)
                    return 4;
                if (e[0] == 0xE5) { lm = 0; ln = 0; continue; }
                if (e[11] == 0x0F) {
                    uint8_t o = e[0] & 0x1F, k;
                    uint16_t p;
                    if (e[0] & 0x40) { lm = 1; ln = o; }
                    if (!o || o != ln) { lm = 0; ln = 0; continue; }
                    ln--;
                    p = (uint16_t)((o - 1) * 13);
                    for (k = 0; k < 13; k++, p++) {
                        uint8_t at = k < 5 ? (uint8_t)(1 + k * 2) : k < 11 ? (uint8_t)(14 + (k - 5) * 2) : (uint8_t)(28 + (k - 11) * 2);
                        char want = p < n ? x_up(name[p]) : 0;
                        if (p > n) break;
                        if (e[at + 1] || x_up((char)e[at]) != want) { lm = 0; break; }
                    }
                    if ((e[0] & 0x40) && p < n) lm = 0;         /* the name goes on past the last piece */
                    continue;
                }
                if (!(e[11] & 0x08) && ((e[11] & 0x10) != 0) == (folder != 0)) {
                    int hit = lm && !ln;
                    if (!hit) {
                        char f[13];
                        uint8_t k, q = 0;
                        for (k = 0; k < 8 && e[k] != ' '; k++) f[q++] = (char)e[k];
                        if (e[8] != ' ') { f[q++] = '.'; for (k = 8; k < 11 && e[k] != ' '; k++) f[q++] = (char)e[k]; }
                        hit = q == n;
                        for (k = 0; hit && k < q; k++) if (x_up(name[k]) != x_up(f[k])) hit = 0;
                    }
                    if (hit) {
                        xn_clu = (uint32_t)x_le16(e + 20) << 16 | x_le16(e + 26);
                        xn_size = x_le32(e + 28);
                        return 0;
                    }
                }
                lm = 0; ln = 0;
            }
        c = x_fatnext(c);
    }
    return 4;                           /* (FatFs' FR_NO_FILE) */
}

/* the extents from cluster clu (the file's sector base) on: runs of clusters that follow each other */
static int xe_fill(uint32_t clu, uint32_t base)
{
    uint32_t run = 1u << x_spc;
    xe_base = base;
    xe_n = 0;
    while (clu >= 2 && clu < X_EOC && xe_n < X_NEXT) {
        uint32_t next;
        xe[xe_n].lba = x_lba(clu);
        xe[xe_n].n = run;
        while ((next = x_fatnext(clu)) == clu + 1) { clu = next; xe[xe_n].n += run; }
        xe_n++;
        clu = next;
    }
    xe_next = clu;
    return xe_n ? 0 : -1;
}

/* the card's sector of the open file's sector sec; 0 = past its end */
static uint32_t x_map(uint32_t sec)
{
    uint8_t i;
    if (!xe_n || sec < xe_base)
        if (xe_fill(xf_first, 0)) return 0;
    for (;;) {
        uint32_t b = xe_base;
        for (i = 0; i < xe_n; i++) {
            if (sec - b < xe[i].n) return xe[i].lba + (sec - b);
            b += xe[i].n;
        }
        if (xe_next < 2 || xe_next >= X_EOC || xe_fill(xe_next, b)) { xe_n = 0; return 0; }
    }
}

/* n bytes of the open file from pos into d */
static int x_read(uint32_t pos, uint8_t *d, uint16_t n)
{
    while (n) {
        uint32_t l = x_map(pos >> 9);
        uint16_t at = (uint16_t)pos & 511, in = (uint16_t)(512 - at);
        if (!l) return -1;
        if (in > n) in = n;
        if (g_bytes(l, at, d, in)) return -1;
        pos += in; d += in; n -= in;
    }
    return 0;
}

/* the FAT32 volume and the folder (sd_folder's name) in its root, or in a folder of its root.  0 = found */
static int x_mount(void)
{
    uint16_t b[20];
    uint8_t *e = (uint8_t *)b, nf;
    uint32_t part = 0, fs, root, c;
    uint16_t s, i, tries = 0;
    int k;
    /* sector 0: a volume by itself, or an MBR whose first partition is one */
    for (k = 0; k < 2; k++) {
        if (g_words(part, 0x52 >> 1, b, 2)) return -2;
        if (e[0] == 'F' && e[1] == 'A' && e[2] == 'T') break;
        if (k) return -3;
        if (g_words(0, 0x1C6 >> 1, b, 2)) return -2;
        part = x_le32(e);
    }
    g_close();
    if (g_words(part, 0x0C >> 1, b, 18)) return -2;          /* 0x0C-0x2F */
    if (!e[1]) return -3;
    for (x_spc = 0; (1u << x_spc) < e[1] && x_spc < 7; x_spc++)
        ;
    x_fat = part + x_le16(e + 2);
    nf = e[4];
    fs = x_le32(e + 0x18);
    root = x_le32(e + 0x20);
    x_data = x_fat;
    while (nf--) x_data += fs;
    if (x_find(root, sd_folder + 1, 1) == 0) { x_dir = xn_clu; return 0; }
    /* each folder of the root (at most 40) */
    c = root;
    while (c >= 2 && c < X_EOC) {
        for (s = 0; s < (1u << x_spc); s++)
            for (i = 0; i < 16; i++) {
                if (g_words(x_lba(c) + s, (uint16_t)(i << 4), b, 16)) return -2;
                if (e[0] == 0) return -4;
                if (e[0] == 0xE5 || e[0] == '.' || e[11] == 0x0F || !(e[11] & 0x10)) continue;
                if (++tries > 40) return -4;
                if (x_find((uint32_t)x_le16(e + 20) << 16 | x_le16(e + 26), sd_folder + 1, 1) == 0) { x_dir = xn_clu; return 0; }
            }
        c = x_fatnext(c);
    }
    return -4;
}

/* the fastest read loop this cart and card do right: 32 sectors from lba read slowly, then with each loop, compared
   (in sd_calbuf) */
static void x_calibrate(uint32_t lba)
{
    uint16_t *a = (uint16_t *)sd_calbuf, *b = (uint16_t *)(sd_calbuf + 0x4000);
    uint16_t i, k;
    uint8_t f, ok;
    g_close();
    x_fast = 0;
    for (k = 0; k < 32; k++)
        if (g_words(lba + k, 0, a + (k << 8), 256)) return;
    for (f = 3; f; f--) {
        g_close();
        x_fast = f;
        ok = 1;
        for (i = 0; i < 0x2000; i++) b[i] = (uint16_t)~a[i];
        for (k = 0; ok && k < 32; k++)
            if (g_words(lba + k, 0, b + (k << 8), 256)) ok = 0;
        for (i = 0; ok && i < 0x2000; i++) if (a[i] != b[i]) ok = 0;
        if (ok) break;
    }
    g_close();
    if (!f) x_fast = 0;
}

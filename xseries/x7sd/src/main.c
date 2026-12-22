/* x7p - the Mega EverDrive X7 probe (22 Dec 2026): what a 4 MB 32X game built for the X series takes
 * for granted, asked on the console in one run (32X attached, no disc):
 *   1 REGISTERS  0xA130E4 / E6 (the X's I/O block: status, configuration) and the mapper's CTRL0 / CTRL1 / CTRL7
 *                as read back, with RV = 0 and RV = 1, before the probe writes any
 *   2 ROM        the 4 MB (banks 1-7 of a pattern) right for the 68000 and both SH2s with CTRL0 = P + X (0xC000);
 *                window 1 moved to bank 7
 *   3 WRITE      bank 6 written by the 68000 with W off (C000) and with W on (E000): the cart's PSRAM as a game
 *                writes data into its own ROM space; checked by the 68000 and both SH2s
 *   4 SAVE RAM   the upper 256 KB of bank 31, odd bytes: a mark and a run count at offsets 0 (where the game saves),
 *                0x3FFA (the end of the declared 32 KB) and 0xF800 (outside it), W off and W on.  Run, reset, run,
 *                power off, run: the counts must go up
 *   5 NO X       CTRL0 = 0x8000 (X off): do the SH2s still read the cart?  Last: it may stop the console
 * Every step is drawn before it runs; the photograph of the last screen says where a stop happened.
 * The frame (the screen, the 68000's command loop, the SH2s' rules) is the PRO probe's, ../../medpro/probe.
 */
#include <stdint.h>
#include "32x.h"
#include "font8x8.h"

#ifndef PACK_NONCE
#error "PACK_NONCE must be the number tools/pad_markers.py was given (build.sh does both)"
#endif
#define RAMCODE     __attribute__((section(".data.ram"), noinline))
#define WORDS       262144u

#define COMM_W(o)   (*(volatile uint16_t *)(0x20004020 + (o)))
#define COMM_L(o)   (*(volatile uint32_t *)(0x20004020 + (o)))

volatile uint32_t gTicks = 0;
volatile unsigned mars_pwdt_ovf_count = 0;
volatile unsigned mars_swdt_ovf_count = 0;
void pri_vbi_handler(void) { gTicks++; }

/* the slave's work, in SDRAM, read and written through the cache-through window */
typedef struct { uint32_t go, seq, window, seed, bad, first, got, done_seq;
                 uint32_t armed, reads, rbad, rfirst, rgot, windows; } Job;
static Job job_mem;
#define JOB ((volatile Job *)((uint32_t)&job_mem | 0x20000000u))

static inline uint16_t pat(uint32_t i, uint16_t seed)
{
    return (uint16_t)((i & 0xFFFF) ^ (((i >> 16) & 3) << 12) ^ seed);
}
static uint16_t seed_of(int bank) { return (uint16_t)((bank * 0x1F3D) ^ PACK_NONCE); }     /* the ROM's bank 1 */

static inline uint32_t sr_get(void) { uint32_t s; __asm__ volatile("stc sr,%0" : "=r"(s)); return s; }
static inline void sr_set(uint32_t s) { __asm__ volatile("ldc %0,sr" :: "r"(s)); }

/* ---- SDRAM code: runs while the 68000 may hold RV = 1 ---------------------------------------------------- */

RAMCODE static void verify_range(int window, uint16_t seed, uint32_t from, uint32_t to,
                                 uint32_t *bad, uint32_t *first, uint32_t *got)
{
    const volatile uint16_t *w = (const volatile uint16_t *)(0x22000000u + ((uint32_t)window << 19));
    uint32_t n = 0, f = 0xFFFFFFFFu, g = 0;
    for (uint32_t i = from; i < to; i++)
    {
        uint16_t v = w[i];
        uint16_t e = (uint16_t)((i & 0xFFFF) ^ (((i >> 16) & 3) << 12) ^ seed);
        if (v != e) { if (!n) { f = i * 2; g = v; } n++; }
    }
    *bad = n; *first = f; *got = g;
}

void sec_dma1_handler(void) { }

RAMCODE void secondary(void)
{
    sr_set(0xF0);                                   /* no interrupts: their handlers may be in the cart */
    for (;;)
    {
        if (JOB->go == 1)
        {
            uint32_t bad, first, got;
            verify_range((int)JOB->window, (uint16_t)JOB->seed, WORDS / 2, WORDS, &bad, &first, &got);
            JOB->bad = bad; JOB->first = first; JOB->got = got;
            JOB->done_seq = JOB->seq;
            JOB->go = 2;
        }
    }
}

/* a command to the 68000: arguments in COMM2 / COMM8 / COMM12, the command in COMM0; wait (here, in SDRAM, no
 * interrupts) until it is cleared.  0 = no answer in ~40 s. */
static uint16_t last_cmd;
RAMCODE static int md_park(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12)
{
    const uint32_t s = sr_get();
    uint32_t n = 0;
    int ok = 1;
    sr_set(s | 0xF0);
    while (COMM_W(0) != 0) if (++n > 50000000u) { ok = 0; break; }
    if (ok)
    {
        COMM_W(2) = a2; COMM_L(8) = a8; COMM_W(12) = a12;
        COMM_W(0) = cmd;
        n = 0;
        while (COMM_W(0) != 0) if (++n > 4000000000u) { ok = 0; break; }
    }
    sr_set(s);
    return ok;
}

/* ---- the screen ------------------------------------------------------------------------------------------ */

#define FB          ((volatile uint16_t *)&MARS_FRAMEBUFFER)
enum { C_BLACK, C_WHITE, C_RED, C_GREEN, C_YELLOW, C_GREY, C_BLUE, C_CYAN };

static void palette(void)
{
    static const uint16_t pal[8] = { 0x0000, 0x7FFF, 0x001F, 0x03E0, 0x03FF, 0x4210, 0x7C00, 0x7FE0 };
    volatile uint16_t *cram = (volatile uint16_t *)&MARS_CRAM;
    while ((MARS_VDP_FBCTL & MARS_VDP_PEN) == 0) { }
    for (int i = 0; i < 256; i++) cram[i] = (i < 8) ? pal[i] : 0;
}
static void line_table(void) { for (int i = 0; i < 256; i++) FB[i] = (uint16_t)(0x100 + (i < 224 ? i : 223) * 160); }
static void clear(void) { volatile uint16_t *p = FB + 0x100; for (int i = 0; i < 160 * 224; i++) p[i] = 0; }
static void text(int x, int y, const char *s, uint8_t c)
{
    for (; *s && x < 320; s++, x += 8)
    {
        int ch = (uint8_t)*s;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 127) ch = '?';
        const unsigned char *g = font8x8[ch - 32];
        for (int r = 0; r < 8; r++)
            for (int b = 0; b < 8; b += 2)
                FB[0x100 + (y + r) * 160 + ((x + b) >> 1)] =
                    (uint16_t)((((g[r] & (0x80 >> b)) ? c : 0) << 8) | ((g[r] & (0x40 >> b)) ? c : 0));
    }
}
static void flip(void)
{
    uint16_t cur = MARS_VDP_FBCTL & MARS_VDP_FS;
    MARS_VDP_FBCTL = (uint16_t)(cur ^ 1);
    while ((MARS_VDP_FBCTL & MARS_VDP_FS) == cur) { }
}

/* the screen is a list of lines kept here and drawn whole into both buffers */
#define NL 24
static char    L[NL][41];
static uint8_t LC[NL];

static void put(int row, uint8_t c, const char *s)
{
    int i = 0;
    if (row < 0 || row >= NL || (row == NL - 1 && c != C_YELLOW && c != C_RED)) return;
    for (; s[i] && i < 40; i++) L[row][i] = s[i];
    L[row][i] = 0;
    LC[row] = c;
}
static void show(void)
{
    for (int k = 0; k < 2; k++)
    {
        clear();
        for (int r = 0; r < NL; r++) if (L[r][0]) text(0, r * 9 + 4, L[r], LC[r]);
        flip();
    }
}

/* tiny formatting into a line */
typedef struct { char b[48]; int n; } Ln;
static void s_(Ln *l, const char *s) { while (*s && l->n < 40) l->b[l->n++] = *s++; l->b[l->n] = 0; }
static void h_(Ln *l, uint32_t v, int d) { char t[9]; for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[(v >> (4 * (d - 1 - i))) & 15]; t[d] = 0; s_(l, t); }
static void d_(Ln *l, uint32_t v) { char t[12]; int n = 0; char o[12]; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); for (int i = 0; i < n; i++) o[i] = t[n - 1 - i]; o[n] = 0; s_(l, o); }
static void z_(Ln *l) { l->n = 0; l->b[0] = 0; }

/* ---- the tests ------------------------------------------------------------------------------------------- */

static int row = 2;

static void stop_68k(void)
{
    Ln l; z_(&l); s_(&l, "68000 NO ANSWER, CMD "); h_(&l, last_cmd, 4);
    put(NL - 1, C_RED, l.b);
    show();
    for (;;) { }
}
static void md(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12)
{
    last_cmd = cmd;
    if (!md_park(cmd, a2, a8, a12)) stop_68k();
}

/* window w (cart 0x080000 x w) against a seed: the 68000 all of it, the master the first half, the slave the
 * second.  Returns the wrong words: bad68 / badsh2 */
static uint32_t bad68, badsh2, got68, at68;
static int check_window(int w, uint16_t seed)
{
    static uint32_t seq;
    md((uint16_t)(0x0800 | w), seed, 0, 0);
    bad68 = COMM_L(8); at68 = COMM_L(12); got68 = (uint16_t)COMM_W(2);
    JOB->window = (uint32_t)w; JOB->seed = seed; JOB->seq = ++seq; JOB->go = 1;
    uint32_t bm, fm, gm;
    verify_range(w, seed, 0, WORDS / 2, &bm, &fm, &gm);
    uint32_t t0 = gTicks;
    while (JOB->go != 2 && gTicks - t0 < 600) { }
    const uint32_t bs = (JOB->go == 2 && JOB->done_seq == seq) ? JOB->bad : WORDS / 2;
    JOB->go = 0;
    badsh2 = bm + bs;
    return bad68 != 0 || badsh2 != 0;
}
static void line_check(const char *what, int bad)
{
    Ln l; z_(&l); s_(&l, what);
    if (!bad) s_(&l, " RIGHT (68K + 2 SH2)");
    else { s_(&l, " WRONG 68K "); d_(&l, bad68); s_(&l, " SH2 "); d_(&l, badsh2); }
    put(row++, bad ? C_RED : C_GREEN, l.b);
    if (bad && bad68)
    {
        z_(&l); s_(&l, "  FIRST @"); h_(&l, at68, 5); s_(&l, " = "); h_(&l, got68, 4);
        put(row++, C_RED, l.b);
    }
}


int main(void)
{
    MARS_VDP_DISPMODE = MARS_224_LINES | MARS_VDP_MODE_256;
    palette();
    for (int i = 0; i < 2; i++) { line_table(); clear(); flip(); }
    const int ntsc = (MARS_VDP_DISPMODE & MARS_NTSC_FORMAT) != 0;
    {
        Ln l; z_(&l); s_(&l, "MEGA EVERDRIVE X7 SD CARD PROBE  "); h_(&l, PACK_NONCE, 4);
        put(0, C_YELLOW, l.b);
    }
    put(1, C_GREY, "NO MCU: THE GAME TALKS TO THE CARD (SPI)");
    md(0x0600, 0xC000, 0, 0);                               /* CTRL0 = P + X, as the game */

    /* 1: the card started in SPI mode */
    put(row, C_CYAN, "1 CARD INIT..."); show();
    md(0x0D00, 0, 0, 0);
    {
        const uint16_t r08 = (uint16_t)COMM_W(2), r7 = (uint16_t)COMM_W(4), a41 = (uint16_t)COMM_W(6);
        const uint16_t ocr = (uint16_t)COMM_W(8), ste = (uint16_t)COMM_W(10), hc = (uint16_t)COMM_W(12);
        const int ok = (r08 >> 8) == 1 && (a41 >> 8) == 0;
        Ln l; z_(&l); s_(&l, "1 CMD0 "); h_(&l, r08 >> 8, 2); s_(&l, " CMD8 "); h_(&l, r08 & 0xFF, 2); s_(&l, " "); h_(&l, r7, 4);
        s_(&l, " ACMD41 "); h_(&l, a41 >> 8, 2); s_(&l, "x"); d_(&l, a41 & 0xFF);
        put(row++, ok ? C_GREEN : C_RED, l.b);
        z_(&l); s_(&l, "  OCR "); h_(&l, ocr, 4); s_(&l, hc ? " SDHC" : " SD"); s_(&l, "  E4 "); h_(&l, ste, 4);
        put(row++, C_GREY, l.b);
    }

    /* 2a: sector 0 alone (5D03: 5D02 stayed on "2 FAT32..." on the console) */
    put(row, C_CYAN, "2 SECTOR 0..."); show();
    md(0x0E01, 0, 0, 0);
    {
        const uint16_t r = (uint16_t)COMM_W(2), tok = (uint16_t)COMM_W(4), sg = (uint16_t)COMM_W(6);
        const uint16_t b01 = (uint16_t)COMM_W(8), ty = (uint16_t)COMM_W(10);
        const uint32_t part = COMM_L(12);
        Ln l; z_(&l); s_(&l, "2 SEC0 ERR "); h_(&l, r >> 8, 2); s_(&l, " R1 "); h_(&l, r & 0xFF, 2); s_(&l, " TOK ");
        h_(&l, tok >> 8, 2); s_(&l, " SIG "); h_(&l, sg, 4);
        put(row++, (r >> 8) ? C_RED : C_GREEN, l.b);
        z_(&l); s_(&l, "  "); h_(&l, b01, 4); s_(&l, " TYPE "); h_(&l, ty >> 8, 2); s_(&l, " PART "); h_(&l, part, 8);
        put(row++, C_GREY, l.b);
    }
    /* 2: FAT32 and the files */
    put(row, C_CYAN, "2 FAT32..."); show();
    md(0x0E00, 0, 0, 0);
    const uint16_t found = (uint16_t)COMM_W(2), sig = (uint16_t)COMM_W(4), spc = (uint16_t)COMM_W(6);
    const uint32_t dsize = COMM_L(8), wsize = COMM_L(12);
    {
        const int err = found >> 8;
        Ln l; z_(&l); s_(&l, "2 FAT32 ");
        if (err == 0xEE) s_(&l, "VOLUME NOT FOUND");
        else if (err) { s_(&l, "READ ERROR "); h_(&l, err, 2); }
        else { s_(&l, "OK, CLUSTER "); d_(&l, spc / 2); s_(&l, " KB"); }
        s_(&l, " SIG "); h_(&l, sig, 4);
        put(row++, err ? C_RED : C_GREEN, l.b);
        z_(&l); s_(&l, "  X7SDDATA.BIN "); if (found & 1) { d_(&l, dsize); s_(&l, " BYTES"); } else s_(&l, "NOT FOUND");
        put(row++, (found & 1) ? C_GREEN : C_YELLOW, l.b);
        z_(&l); s_(&l, "  /DOOM32XSD/ "); s_(&l, (found & 8) ? "FOUND" : "NOT FOUND");
        if (found & 8) { s_(&l, (found & 2) ? ", DIR.BIN" : ", NO DIR.BIN"); s_(&l, (found & 4) ? ", DOOM_II.WAD" : ", NO DOOM_II"); }
        put(row++, (found & 14) == 14 ? C_GREEN : C_YELLOW, l.b);
        show();
    }

    /* 3: X7SDDATA.BIN read, timed with only a sum made on the way (5D05 on the console: 43 KB/s with every word
       checked by the 68000 while it read - half of that time was the check); the sum against the pattern's, worked
       out here.  A wrong sum: the file again, slowly, every word checked - where it goes wrong */
    if (found & 1) {
        for (int m = 0; m < 2; m++) {
            const uint32_t words = m ? 0x100000u : 0x40000u;
            uint32_t want = 0;
            for (uint32_t i = 0; i < words; i++) want += (uint16_t)((i & 0xFFFF) ^ (uint16_t)((i >> 16) * 0x1F3Du) ^ 0xA5C3);
            put(row, C_CYAN, m ? "3 READ 16-BIT MODE (10-30 S)..." : "3 READ BYTE MODE..."); show();
            md((uint16_t)(0x0F00 | m), 0, 0, 0);
            const uint16_t st = (uint16_t)COMM_W(2), fr = (uint16_t)COMM_W(4);
            const uint32_t n = COMM_L(8), sum = COMM_L(12);
            const uint32_t ms = (uint32_t)fr * (ntsc ? 1668u : 2000u) / 100u;
            const int ok = !(st >> 8) && (st & 1) && sum == want;
            Ln l; z_(&l); s_(&l, m ? "  16-BIT " : "3 BYTES  "); d_(&l, n / 1024); s_(&l, " KB "); d_(&l, ms); s_(&l, " MS = ");
            d_(&l, ms ? (n / 1024) * 1000u / ms : 0); s_(&l, " KB/S");
            put(row++, (st >> 8) ? C_RED : C_GREEN, l.b);
            z_(&l); s_(&l, "    DATA ");
            if (st >> 8) { s_(&l, "READ ERROR "); h_(&l, st >> 8, 2); }
            else if (!(st & 1)) s_(&l, "NOT ALL READ");
            else if (ok) s_(&l, "RIGHT (SUM)");
            else { s_(&l, "SUM "); h_(&l, sum, 8); s_(&l, " WANT "); h_(&l, want, 8); }
            put(row++, ok ? C_GREEN : C_RED, l.b);
            show();
            if (!ok && !(st >> 8)) {
                put(row, C_CYAN, "  CHECKING EVERY WORD (UP TO 60 S)..."); show();
                md((uint16_t)(0x0F02 | m), 0, 0, 0);
                z_(&l); s_(&l, "    "); d_(&l, COMM_L(12)); s_(&l, " WORDS WRONG FROM SECTOR "); d_(&l, (uint16_t)COMM_W(6));
                put(row++, C_RED, l.b);
                show();
            }
        }
    }

    /* 4: DOOM_II.WAD from /DOOM32XSD/ in the 16-bit mode: the time and its words' sum (the PC's in the README) */
    if (found & 4) {
        put(row, C_CYAN, "4 DOOM_II.WAD (10-30 S)..."); show();
        md(0x1000, 0, 0, 0);
        const uint16_t st = (uint16_t)COMM_W(2), fr = (uint16_t)COMM_W(4);
        const uint32_t n = COMM_L(8), sum = COMM_L(12);
        const uint32_t ms = (uint32_t)fr * (ntsc ? 1668u : 2000u) / 100u;
        Ln l; z_(&l); s_(&l, "4 DOOM_II "); d_(&l, n / 1024); s_(&l, " KB "); d_(&l, ms); s_(&l, " MS = ");
        d_(&l, ms ? (n / 1024) * 1000u / ms : 0); s_(&l, " KB/S");
        put(row++, (st >> 8) ? C_RED : C_GREEN, l.b);
        z_(&l); s_(&l, "    "); d_(&l, n); s_(&l, " OF "); d_(&l, wsize); s_(&l, " SUM "); h_(&l, sum, 8);
        if (st >> 8) { s_(&l, " ERROR "); h_(&l, st >> 8, 2); }
        put(row++, (st >> 8) || n != wsize ? C_RED : C_WHITE, l.b);
    }
    md(0x0601, 1, 0, 0);
    put(NL - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show();
    for (;;) { }
    return 0;
}

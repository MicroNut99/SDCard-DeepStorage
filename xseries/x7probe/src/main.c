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
        while (COMM_W(0) != 0) if (++n > 400000000u) { ok = 0; break; }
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
    {
        Ln l; z_(&l); s_(&l, "MEGA EVERDRIVE X7 PROBE  RUN "); h_(&l, PACK_NONCE, 4);
        put(0, C_YELLOW, l.b);
    }
    put(1, C_GREY, "SEGA SSF HEADER, 4 MB, 32 KB SAVE RAM");

    /* 1: the registers, before the probe writes any */
    put(row, C_CYAN, "1 REGISTERS..."); show();
    for (int rv = 0; rv < 2; rv++)
    {
        md((uint16_t)(0x0900 | rv), 0, 0, 0);
        Ln l; z_(&l); s_(&l, rv ? "  RV1 E4 " : "1 RV0 E4 ");
        h_(&l, (uint16_t)COMM_W(2), 4); s_(&l, " "); h_(&l, (uint16_t)COMM_W(4), 4);
        s_(&l, " E6 "); h_(&l, (uint16_t)COMM_W(6), 4);
        s_(&l, " F0 "); h_(&l, (uint16_t)COMM_W(8), 4);
        put(row++, C_WHITE, l.b);
        z_(&l); s_(&l, "        F2 "); h_(&l, (uint16_t)COMM_W(10), 4); s_(&l, " FE "); h_(&l, (uint16_t)COMM_W(12), 4);
        put(row++, C_GREY, l.b);
    }

    /* 2: the ROM as the game runs it: CTRL0 = P + X, every window its own bank */
    put(row, C_CYAN, "2 ROM BANKS 1-7..."); show();
    md(0x0600, 0xC000, 0, 0);
    {
        int first_bad = 0; uint32_t b68 = 0, bsh = 0;
        for (int w = 1; w <= 7; w++)
            if (check_window(w, seed_of(w))) { if (!first_bad) first_bad = w; b68 += bad68; bsh += badsh2; }
        Ln l; z_(&l);
        if (!first_bad) { s_(&l, "2 ROM 4 MB RIGHT (68K + 2 SH2)"); put(row++, C_GREEN, l.b); }
        else { s_(&l, "2 ROM WRONG FROM BANK "); d_(&l, first_bad); s_(&l, " 68K "); d_(&l, b68); s_(&l, " SH2 "); d_(&l, bsh); put(row++, C_RED, l.b); }
    }
    md(0x0601, 7, 0, 0);                                    /* window 1 = bank 7 */
    line_check("  WINDOW 1 = BANK 7:", check_window(1, seed_of(7)));
    md(0x0601, 1, 0, 0);

    /* 3: writing the ROM's PSRAM (a game's data into its ROM space): window 6 */
    put(row, C_CYAN, "3 WRITE BANK 6..."); show();
    {
        const uint16_t s1 = (uint16_t)(seed_of(6) ^ 0x5555), s2 = (uint16_t)(seed_of(6) ^ 0x0F0F);
        md(0x0706, s1, 0, 0);                               /* W off */
        const int took = !check_window(6, s1);
        const uint32_t w68 = bad68;
        const int kept = !check_window(6, seed_of(6));
        Ln l; z_(&l); s_(&l, "3 W OFF (C000): ");
        s_(&l, took ? "WRITTEN" : (kept ? "PROTECTED" : "PARTLY "));
        if (!took && !kept) { d_(&l, WORDS - w68); s_(&l, " WORDS"); }
        put(row++, kept ? C_GREEN : C_YELLOW, l.b);
        md(0x0C06, s2, 0, 0);                               /* P + X + W inside the 68000's command only */
        line_check("  W ON (E000):", check_window(6, s2));
    }

    /* 4: the battery SRAM (a game's saves), its odd bytes at three offsets: 0 (where the game saves), 0x3FFA (the
     * end of the 32 KB the header declares: 16 KB of odd bytes) and 0xF800 (outside it).  V2 (22 Dec 2026): after a
     * power-off, V1's mark at 0xF800 read B6 C3 EA B2 72 E2 - not kept */
    put(row, C_CYAN, "4 SAVE RAM..."); show();
    {
        static const uint16_t offs[3] = { 0x0000, 0x3FFA, 0xF800 };
        for (int k = 0; k < 3; k++)
        {
            const uint16_t o = offs[k];
            md(0x0A00, o, 0, 0);
            uint8_t b[6]; for (int i = 0; i < 6; i++) b[i] = (uint8_t)COMM_W(4 + 2 * i);
            const int marked = b[0] == 'X' && b[1] == '7';
            const uint32_t runs = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0;
            if (k == 0)
            {
                md(0x0B00, (uint16_t)(o + 5), 0, (uint16_t)(b[5] ^ 0xFF));   /* without W */
                const uint8_t nw = (uint8_t)COMM_W(2);
                if (nw != b[5]) put(row + 3, C_RED, "  W OFF: NOT PROTECTED");
            }
            const uint32_t n = runs + 1;
            const uint8_t want[5] = { 'X', '7', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)(b[5] + 1) };
            int okw = 1;
            for (int i = 0; i < 5; i++)
            {
                md(0x0B01, (uint16_t)(o + (i < 4 ? i : 5)), 0, want[i]);
                if ((uint8_t)COMM_W(2) != want[i]) okw = 0;
            }
            Ln l; z_(&l); s_(&l, k ? "  @" : "4 @"); h_(&l, o, 4); s_(&l, " ");
            for (int i = 0; i < 4; i++) { h_(&l, b[i], 2); s_(&l, " "); }
            if (marked) { s_(&l, "RUNS "); d_(&l, runs); } else s_(&l, "NO MARK");
            s_(&l, okw ? " -> " : " WRITE WRONG "); d_(&l, n);
            put(row++, !okw ? C_RED : marked ? C_GREEN : C_YELLOW, l.b);
        }
        if (!L[row][0]) put(row, C_GREY, "  W OFF: PROTECTED");
        row++;
    }
    md(0x0601, 1, 0, 0);
    md(0x0600, 0xC000, 0, 0);

    /* 5: CTRL0 without X (32X mode): does the 32X still read the cart?  Last, as it may stop the console */
    put(row, C_CYAN, "5 CTRL0 WITHOUT X (8000)..."); show();
    md(0x0600, 0x8000, 0, 0);
    line_check("5 NO X: BANK 1", check_window(1, seed_of(1)));
    md(0x0600, 0xC000, 0, 0);
    line_check("  X AGAIN: BANK 1", check_window(1, seed_of(1)));

    put(NL - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show();
    for (;;) { }
    return 0;
}

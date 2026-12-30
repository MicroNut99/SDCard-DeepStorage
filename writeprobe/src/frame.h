/* frame.h - what the two write probes share (from ../xseries/x5probe/src/main.c): the slave's work, commands to the 68000,
 * the screen, the checks of the cart's memory.  All three CPUs run from RAM (probe.ld, src-md/): no bank switch and no RV = 1
 * can take the program away.  Every wait has a limit. */
#include <stdint.h>
#include "32x.h"
#include "font8x8.h"
#ifndef PACK_NONCE
#error "PACK_NONCE must be the number tools/pad_markers.py was given (build.sh does both)"
#endif
#define WORDS       262144u

#define COMM_W(o)   (*(volatile uint16_t *)(0x20004020 + (o)))
#define COMM_L(o)   (*(volatile uint32_t *)(0x20004020 + (o)))

/* what crt0.s asks for; the probe keeps every interrupt off */
volatile unsigned mars_pwdt_ovf_count = 0;
volatile unsigned mars_swdt_ovf_count = 0;
void pri_vbi_handler(void) { }
void sec_dma1_handler(void) { }

/* the slave's work, in SDRAM, read and written through the cache-through window */
typedef struct { uint32_t go, seq, window, seed, bad, done_seq, stop, loops; } Job;
static Job job_mem;
#define JOB ((volatile Job *)((uint32_t)&job_mem | 0x20000000u))

static uint16_t seed_of(int bank) { return (uint16_t)((bank * 0x1F3D) ^ PACK_NONCE); }
static inline void sr_set(uint32_t s) { __asm__ volatile("ldc %0,sr" :: "r"(s)); }

/* words from..to of a cart window against its pattern: the wrong ones */
static uint32_t verify_range(int window, uint16_t seed, uint32_t from, uint32_t to)
{
    const volatile uint16_t *w = (const volatile uint16_t *)(0x22000000u + ((uint32_t)window << 19));
    uint32_t n = 0;
    for (uint32_t i = from; i < to; i++)
        if (w[i] != (uint16_t)((i & 0xFFFF) ^ (((i >> 16) & 3) << 12) ^ seed)) n++;
    return n;
}

void secondary(void)
{
    sr_set(0xF0);
    for (;;)
    {
        if (JOB->go == 1)                           /* half a window, once */
        {
            JOB->bad = verify_range((int)JOB->window, (uint16_t)JOB->seed, WORDS / 2, WORDS);
            JOB->done_seq = JOB->seq;
            JOB->go = 2;
        }
        else if (JOB->go == 3)                      /* 32 KB pieces of a window, over and over, until told to stop */
        {
            uint32_t bad = 0, loops = 0, at = 0;
            while (!JOB->stop)
            {
                bad += verify_range((int)JOB->window, (uint16_t)JOB->seed, at, at + 16384);
                at = (at + 16384) & (WORDS - 1);
                loops++;
                JOB->bad = bad; JOB->loops = loops;
            }
            JOB->go = 2;
        }
        else if (JOB->go == 4)                      /* the cart lent by the 68000 in the middle of a copy (ed.c 0x1630) */
        {
            const volatile uint16_t *w = (const volatile uint16_t *)(0x22000000u + (JOB->window << 19));
            const uint16_t seed = (uint16_t)JOB->seed;
            uint32_t bad = 0, n = 0, k = 0;
            while (!JOB->stop)
            {
                if (COMM_W(14) != 0x474F) continue;             /* 'GO' */
                COMM_W(12) = 0x5244;                            /* 'RD' */
                while (COMM_W(14) == 0x474F)
                {
                    for (int j = 0; j < 16; j++, k = (k + 1) & (WORDS - 1))
                        if (w[k] != (uint16_t)((k & 0xFFFF) ^ (((k >> 16) & 3) << 12) ^ seed)) bad++;
                    n += 16;
                }
                COMM_W(12) = 0x4F4B;                            /* 'OK' */
                while (COMM_W(14) == 0x5354) { }
                JOB->bad = bad; JOB->loops = n;
            }
            JOB->go = 2;
        }
    }
}

/* a command to the 68000: arguments in COMM2 / COMM8 / COMM12, the command in COMM0; wait until it is cleared.
 * 0 = no answer in about a minute */
static uint16_t last_cmd;
static int md_park(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12)
{
    uint32_t n = 0;
    while (COMM_W(0) != 0) if (++n > 10000000u) return 0;
    COMM_W(2) = a2; COMM_L(8) = a8; COMM_W(12) = a12;
    COMM_W(0) = cmd;
    n = 0;
    while (COMM_W(0) != 0) if (++n > 60000000u) return 0;
    return 1;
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

/* two pages of lines kept here; the shown one drawn whole into both buffers */
#define PG 24
#define NL (PG * 2)
static char    L[NL][41];
static uint8_t LC[NL];
static int     row = 1;

static void put(int r, uint8_t c, const char *s)
{
    int i = 0;
    if (r < 0 || r >= NL) return;
    for (; s[i] && i < 40; i++) L[r][i] = s[i];
    L[r][i] = 0;
    LC[r] = c;
}
static void show_page(int p)
{
    for (int k = 0; k < 2; k++)
    {
        clear();
        for (int r = 0; r < PG; r++) if (L[p * PG + r][0]) text(0, r * 9 + 4, L[p * PG + r], LC[p * PG + r]);
        flip();
    }
}
static void show(void) { show_page(row / PG); }
static void wait_frames(int n)
{
    while (n--)
    {
        while (MARS_VDP_FBCTL & MARS_VDP_VBLK) { }
        while (!(MARS_VDP_FBCTL & MARS_VDP_VBLK)) { }
    }
}
/* the next free line; a page's last line is kept for its foot */
static void line(uint8_t c, const char *s) { if (row % PG < PG - 1) put(row++, c, s); }

typedef struct { char b[48]; int n; } Ln;
static void s_(Ln *l, const char *s) { while (*s && l->n < 40) l->b[l->n++] = *s++; l->b[l->n] = 0; }
static void h_(Ln *l, uint32_t v, int d) { char t[9]; for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[(v >> (4 * (d - 1 - i))) & 15]; t[d] = 0; s_(l, t); }
static void d_(Ln *l, uint32_t v) { char t[12]; int n = 0; char o[12]; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); for (int i = 0; i < n; i++) o[i] = t[n - 1 - i]; o[n] = 0; s_(l, o); }
static void z_(Ln *l) { l->n = 0; l->b[0] = 0; }

static void step(const char *s)
{
    if (row % PG < PG - 1) put(row, C_CYAN, s);
    show();
}

/* ---- the tests ------------------------------------------------------------------------------------------- */

static void the_end(uint8_t c, const char *f1, const char *f2)
{
    put(PG - 1, c, f1);
    put(NL - 1, c, f2);
    for (;;) for (int p = 0; p < 2; p++) { show_page(p); wait_frames(480); }
}
static void md(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12)
{
    last_cmd = cmd;
    if (md_park(cmd, a2, a8, a12)) return;
    Ln l; z_(&l); s_(&l, "68000 NO ANSWER, CMD "); h_(&l, cmd, 4); 
    the_end(C_RED, l.b, l.b);
}

static uint32_t bad68, badsh2, got68, at68;
/* window w against a seed by both SH2s (half each) */
static uint32_t check_sh2(int w, uint16_t seed)
{
    static uint32_t seq;
    JOB->window = (uint32_t)w; JOB->seed = seed; JOB->seq = ++seq; JOB->go = 1;
    badsh2 = verify_range(w, seed, 0, WORDS / 2);
    uint32_t n = 0;
    while (JOB->go != 2 && ++n < 20000000u) { }
    badsh2 += (JOB->go == 2 && JOB->done_seq == seq) ? JOB->bad : WORDS / 2;
    JOB->go = 0;
    return badsh2;
}
static int check_window(int w, uint16_t seed)
{
    md((uint16_t)(0x0800 | w), seed, 0, 0);
    bad68 = COMM_L(8); at68 = COMM_L(12); got68 = COMM_W(2);
    check_sh2(w, seed);
    return bad68 != 0 || badsh2 != 0;
}
static void line_check(const char *what, int bad)
{
    Ln l; z_(&l); s_(&l, what);
    if (!bad) s_(&l, " RIGHT (3 CPUS)");
    else { s_(&l, " BAD "); d_(&l, bad68); s_(&l, "/"); d_(&l, badsh2); s_(&l, " @"); h_(&l, at68, 5); s_(&l, "="); h_(&l, got68, 4); }
    line(bad ? C_RED : C_GREEN, l.b);
}

static int ntsc;
static void open_screen(const char *name)
{
    sr_set(0xF0);                                           /* no interrupts: their handlers are in the cart */
    MARS_VDP_DISPMODE = MARS_224_LINES | MARS_VDP_MODE_256;
    palette();
    for (int i = 0; i < 2; i++) { line_table(); clear(); flip(); }
    ntsc = (MARS_VDP_DISPMODE & MARS_NTSC_FORMAT) != 0;
    { Ln l; z_(&l); s_(&l, name); h_(&l, PACK_NONCE, 4); put(0, C_YELLOW, l.b); put(PG, C_YELLOW, l.b); }
}
static void p_(Ln *l, int n) { while (l->n < n) s_(l, " "); }                       /* to column n */
static void r_(Ln *l, uint32_t v, int w) { uint32_t t = v; int n = 1; while (t > 9) { t /= 10; n++; } while (n++ < w) s_(l, " "); d_(l, v); }

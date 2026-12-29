/* x5probe - the Mega EverDrive X5 probe (29 Dec 2026): everything a 32X game wants to know about this cart, asked in one
 * run (32X attached, no disc).  Three builds from this one source, because the header picks the cart's mapper:
 *   A  "SEGA SSF"   the extended SSF mapper, as on the X7 (../x7probe, ../x7sd)
 *   B  "SEGA 32X"   the usual header: does the sdcard answer there too, and does the standard save RAM keep a save?
 *   C  "SEGA 32X"   the save RAM alone, read before the probe writes any register or memory.  B cannot tell whether a save
 *      survives on an X5: there a 1 written to 0xA130F3 brings up the save RAM too, so B's test 6 fills it first (run 5E06)
 * Page 1
 *   1 REGISTERS  0xA130D0-D4, E0-E4, E6-EA, F0-F4, FA-FE with RV = 1, E0-E4 with RV = 0, before the probe writes any
 *   2 ROM        the 4 MB as the cart started it, then with CTRL0 = 0xC000 (P + X); window 1 moved to bank 7
 *   3 CARD       the sdcard started in SPI mode, FAT32, X5SDDATA.BIN
 *   4 READ       five ways to read, each timed, then again with every word checked; 60 single sectors
 *   5 WRITE      a run counter and 16 KB written into the file's own save zone and read back
 * Page 2
 *   6 MEMORY     the ROM's memory written with W off and on; banks 8-13 (4 to 7 MB); the ROM afterwards
 *   7 SAVE RAM   marks and run counts at three offsets: which survive a power-off?
 *   8 NO X       CTRL0 without its 32X bit
 *   9 TOGETHER   an SH2 reading the cart while the 68000 reads the sdcard
 * Every step is drawn before it runs, so a photograph of the last screen says where a stop happened.  Page 1 is held
 * for a while before page 2's tests, which move the cart's memory about.  All three CPUs run from RAM (x5probe.ld,
 * src-md/xs.c): no bank test can take the program away.  Everything has a time limit.
 */
#include <stdint.h>
#include "32x.h"
#include "font8x8.h"

#ifndef PACK_NONCE
#error "PACK_NONCE must be the number tools/pad_markers.py was given (build.sh does both)"
#endif
#ifdef PROBE_C
#define SSF 0
#define NAME "X5 PROBE C (SAVE RAM)          RUN "
#elif defined PROBE_B
#define SSF 0
#define NAME "X5 PROBE B (SEGA 32X HEADER)  RUN "
#else
#define SSF 1
#define NAME "X5 PROBE A (SEGA SSF HEADER)  RUN "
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
    Ln l; z_(&l); s_(&l, "68000 NO ANSWER, CMD "); h_(&l, cmd, 4); s_(&l, " (2 PAGES)");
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
static uint32_t ms_of(uint32_t frames) { return frames * (ntsc ? 1668u : 2000u) / 100u; }

static void t_regs(void)
{
    static const uint8_t at[6] = { 0xD0, 0xE0, 0xE6, 0xF0, 0xFA, 0xE0 };
    step("1 REGISTERS...");
    for (int i = 0; i < 6; i++)
    {
        const int rv = i < 5;
        uint16_t v[6];
        md((uint16_t)(0x1300 | rv), at[i], 0, 0);
        for (int k = 0; k < 6; k++) v[k] = COMM_W(2 + 2 * k);
        Ln l; z_(&l); s_(&l, i == 0 ? "1 RV1 " : rv ? "  RV1 " : "  RV0 ");
        h_(&l, at[i], 2); s_(&l, ":");
        for (int k = 0; k < 3; k++) { s_(&l, " "); h_(&l, v[2 * k], 4); }
        int same = 1;
        for (int k = 0; k < 3; k++) if (v[2 * k] != v[2 * k + 1]) same = 0;
        if (!same) { s_(&l, " /"); for (int k = 0; k < 3; k++) { s_(&l, " "); h_(&l, v[2 * k + 1], 4); } }
        line(rv ? C_WHITE : C_GREY, l.b);
    }
}

static void t_rom(void)
{
    step("2 ROM AS STARTED...");
    int bad = 0;
    for (int w = 1; w <= 7; w++) if (check_sh2(w, seed_of(w)) && !bad) bad = w;
    Ln l; z_(&l);
    s_(&l, "2 ROM AS STARTED: ");
    if (!bad) s_(&l, "4 MB RIGHT"); else { s_(&l, "WRONG FROM BANK "); d_(&l, bad); }
    line(bad ? C_RED : C_GREEN, l.b);
    step("  CTRL0 = C000...");
    md(0x0600, 0xC000, 0, 0);
    bad = 0;
    uint32_t b68 = 0, bs = 0;
    for (int w = 1; w <= 7; w++) if (check_window(w, seed_of(w))) { if (!bad) bad = w; b68 += bad68; bs += badsh2; }
    z_(&l);
    if (!bad) s_(&l, "  CTRL0 = C000: 4 MB RIGHT (3 CPUS)");
    else { s_(&l, "  C000: BAD FROM BANK "); d_(&l, bad); s_(&l, " "); d_(&l, b68); s_(&l, "/"); d_(&l, bs); }
    line(bad ? C_RED : C_GREEN, l.b);
    step("  BANK SWITCH...");
    md(0x0601, 7, 0, 0);
    if (!check_sh2(1, seed_of(7))) line(C_GREEN, "  WINDOW 1 = BANK 7: SWITCHED");
    else if (!check_sh2(1, seed_of(1))) line(C_YELLOW, "  WINDOW 1 = BANK 7: STILL BANK 1");
    else line(C_RED, "  WINDOW 1 = BANK 7: SOMETHING ELSE");
    md(0x0601, 1, 0, 0);
}

static int card, polled;
static uint16_t found;
static int t_card(void)
{
    for (polled = 0; polled < 2 && !card; polled++)
    {
        step(polled ? "3 SDCARD, SLOWLY..." : "3 SDCARD...");
        md((uint16_t)(0x0D00 | polled), 0, 0, 0);
        const uint16_t r08 = COMM_W(2), r7 = COMM_W(4), a41 = COMM_W(6), ocr = COMM_W(8), s0 = COMM_W(10), s1 = COMM_W(12), hc = COMM_W(14);
        card = (r08 >> 8) == 1 && (a41 >> 8) == 0;
        Ln l; z_(&l); s_(&l, polled ? "3 SLOW CMD0 " : "3 CMD0 "); h_(&l, r08 >> 8, 2); s_(&l, " CMD8 "); h_(&l, r08 & 0xFF, 2); s_(&l, " "); h_(&l, r7, 4);
        s_(&l, " ACMD41 "); h_(&l, a41 >> 8, 2); s_(&l, "X"); d_(&l, a41 & 0xFF);
        line(card ? C_GREEN : C_RED, l.b);
        if (card || polled)
        {
            z_(&l); s_(&l, "  OCR "); h_(&l, ocr, 4); s_(&l, !card ? " NO CARD" : hc ? " SDHC" : " SD"); s_(&l, "  E4 "); h_(&l, s0, 4); s_(&l, " THEN "); h_(&l, s1, 4);
            line(C_GREY, l.b);
        }
    }
    if (!card) { line(C_RED, "  CARD TESTS SKIPPED"); return 0; }
    step("  SECTOR 0...");
    md(0x0E01, 0, 0, 0);
    {
        const uint16_t r = COMM_W(2), tok = COMM_W(4), sg = COMM_W(6);
        if (r >> 8)
        {
            Ln l; z_(&l); s_(&l, "  SECTOR 0 ERR "); h_(&l, r >> 8, 2); s_(&l, " R1 "); h_(&l, r & 0xFF, 2); s_(&l, " TOK "); h_(&l, tok, 2); s_(&l, " SIG "); h_(&l, sg, 4);
            line(C_RED, l.b);
        }
    }
    step("  FAT32...");
    md(0x0E00, 0, 0, 0);
    found = COMM_W(2);
    const uint16_t spc = COMM_W(6), pcs = COMM_W(12), type = COMM_W(14);
    const uint32_t size = COMM_L(8);
    Ln l; z_(&l); s_(&l, "  FAT32 ");
    if ((found >> 8) == 0xEE) { s_(&l, "NOT FOUND, TYPE "); h_(&l, type, 2); }
    else if (found >> 8) { s_(&l, "READ ERROR "); h_(&l, found >> 8, 2); }
    else { s_(&l, "OK, "); d_(&l, spc / 2); s_(&l, " KB CLUSTERS, TYPE "); h_(&l, type, 2); }
    line(found >> 8 ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  X5SDDATA.BIN ");
    if (found & 1) { d_(&l, size); s_(&l, ", "); d_(&l, pcs); s_(&l, pcs == 1 ? " PIECE" : " PIECES"); }
    else s_(&l, "NOT FOUND");
    line((found & 1) ? C_GREEN : C_RED, l.b);
    return found & 1;
}

static int best = 0;
static void t_read(void)
{
    static const char *const nm[5] = { "4 BYTES     ", "  16-BIT    ", "  AUTO (X7) ", "  AUTO FAST ", "  AUTO WAIT " };
    uint32_t topspeed = 0;
    int right = 0;
    for (int w = 0; w < 5; w++)
    {
        if (w == 4 && (right & 12)) break;          /* the waiting way: only when the others were wrong */
        const uint16_t kb = w ? 512 : 256;
        Ln l; z_(&l); s_(&l, nm[w]); s_(&l, "...");
        step(l.b);
        md((uint16_t)(0x0F00 | w), kb, 0, 0);
        const uint16_t st = COMM_W(2), kbr = COMM_W(8);
        const uint32_t ms = ms_of(COMM_W(4)), kbs = ms ? kbr * 1000u / ms : 0;
        z_(&l); s_(&l, nm[w]); d_(&l, kbs); s_(&l, " KB/S, ");
        if (st >> 8) { s_(&l, "ERROR "); h_(&l, st >> 8, 2); s_(&l, " AT "); d_(&l, kbr); s_(&l, " KB"); line(C_RED, l.b); continue; }
        s_(&l, "CHECKING...");
        step(l.b);
        md((uint16_t)(0x0F10 | w), kb, 0, 0);
        const uint16_t st2 = COMM_W(2), got = COMM_W(6), at = COMM_W(10);
        const uint32_t bad = COMM_L(12);
        const int ok = !(st2 >> 8) && (st2 & 1) && !bad;
        z_(&l); s_(&l, nm[w]); d_(&l, kbs); s_(&l, " KB/S, ");
        if (ok) { s_(&l, "ALL "); d_(&l, kb); s_(&l, " KB RIGHT"); }
        else if (st2 >> 8) { s_(&l, "ERROR "); h_(&l, st2 >> 8, 2); }
        else { d_(&l, bad); s_(&l, " BAD @"); h_(&l, at, 2); s_(&l, "="); h_(&l, got, 4); }
        line(ok ? C_GREEN : C_RED, l.b);
        if (ok) { right |= 1 << w; if (kbs >= topspeed) { topspeed = kbs; best = w; } }
    }
    step("  SINGLE SECTORS...");
    md((uint16_t)(0x1000 | best), 60, 0, 0);
    {
        const uint16_t st = COMM_W(2), n = COMM_W(6);
        const uint32_t t = n ? ms_of(COMM_W(4)) * 10u / n : 0, bad = COMM_L(12);
        Ln l; z_(&l); s_(&l, "  "); d_(&l, n); s_(&l, " FAR SECTORS: "); d_(&l, t / 10); s_(&l, "."); d_(&l, t % 10); s_(&l, " MS EACH");
        if (st >> 8) { s_(&l, " ERR "); h_(&l, st >> 8, 2); }
        if (bad) { s_(&l, " BAD "); d_(&l, bad); }
        line((st >> 8) || bad ? C_RED : C_GREEN, l.b);
    }
}

static void t_write(void)
{
    step("5 WRITE...");
    md((uint16_t)(0x1100 | !SSF), 0, 0, 0);
    const uint16_t st = COMM_W(2), fr = COMM_W(4), wrong = COMM_W(12), r1 = COMM_W(14);
    const uint32_t cnt = COMM_L(8);
    const uint8_t e = (uint8_t)(st >> 8), far = (uint8_t)st;
    Ln l; z_(&l);
    if (e == 0xEC) { line(C_RED, "5 WRITE: ZONE NOT OURS, NOTHING WRITTEN"); return; }
    if (e == 0xEF) { line(C_RED, "5 WRITE: NO SAVE ZONE IN THE FILE"); return; }
    s_(&l, "5 RUNS IN THE FILE: "); d_(&l, cnt); s_(&l, " -> "); d_(&l, cnt + 1);
    s_(&l, (far & 4) ? " WRITTEN" : " NOT WRITTEN");
    line((far & 4) ? C_GREEN : C_RED, l.b);
    z_(&l); s_(&l, "  16 KB WRITTEN: ");
    if (far & 16) { s_(&l, "RIGHT, "); d_(&l, ms_of(fr)); s_(&l, " MS"); }
    else { s_(&l, "ERR "); h_(&l, e, 2); s_(&l, " STEP "); h_(&l, far, 2); s_(&l, " R1 "); h_(&l, r1, 2); s_(&l, " BAD "); d_(&l, wrong); }
    line((far & 16) ? C_GREEN : C_RED, l.b);
}

static void t_memory(void)
{
    Ln l;
    step("6 WRITE BANK 6...");
    const uint16_t s1 = (uint16_t)(seed_of(6) ^ 0x5555), s2 = (uint16_t)(seed_of(6) ^ 0x0F0F);
    md(0x0706, s1, 0, 0);
    const int took = !check_sh2(6, s1), kept = !check_sh2(6, seed_of(6));
    line(kept ? C_GREEN : C_YELLOW, took ? "6 ROM WRITE, W OFF: WRITTEN" : kept ? "6 ROM WRITE, W OFF: PROTECTED" : "6 ROM WRITE, W OFF: PARTLY");
    md(0x0C06, s2, 0, 0);
    if (!check_window(6, s2)) line(C_GREEN, "  W ON: WRITTEN, RIGHT (3 CPUS)");
    else if (!check_sh2(6, seed_of(6))) line(C_YELLOW, "  W ON: STILL PROTECTED");
    else line_check("  W ON:", 1);
    if (!SSF) return;
    /* 4 to 7 MB: the banks above the ROM, filled one after the other, then read */
    for (int b = 8; b <= 13; b++)
    {
        z_(&l); s_(&l, "  FILLING BANK "); d_(&l, b); s_(&l, "...");
        step(l.b);
        md(0x0601, (uint16_t)b, 0, 0);
        md(0x0C01, seed_of(b), 0, 0);
    }
    step("  READING BANKS 8-13...");
    z_(&l); s_(&l, "  BANKS 8-13:");
    int good = 0;
    for (int b = 8; b <= 13; b++)
    {
        md(0x0601, (uint16_t)b, 0, 0);
        const int bad = check_window(1, seed_of(b));
        s_(&l, " "); d_(&l, b); s_(&l, bad ? "?" : "=OK"); good += !bad;
        if (l.n > 34 && b < 13) { line(good == b - 7 ? C_GREEN : C_RED, l.b); z_(&l); s_(&l, "            "); }
    }
    line(good == 6 ? C_GREEN : C_RED, l.b);
    md(0x0601, 1, 0, 0);
    step("  THE ROM AFTERWARDS...");
    int bad = 0;
    for (int w = 1; w <= 7; w++) if (check_sh2(w, w == 6 ? s2 : seed_of(w)) && !bad) bad = w;
    z_(&l); s_(&l, "  ROM AFTERWARDS: ");
    if (!bad) s_(&l, "UNTOUCHED (7 MB THERE)"); else { s_(&l, "BANK "); d_(&l, bad); s_(&l, " CHANGED"); }
    if (good != 6 && !bad) { z_(&l); s_(&l, "  ROM AFTERWARDS: UNTOUCHED"); }
    line(bad ? C_RED : C_GREEN, l.b);
    if (bad && check_sh2(2, seed_of(2))) md(0x0C02, seed_of(2), 0, 0);      /* the tests below read window 2 */
}

static void t_save(void)
{
    static const uint16_t offs[3] = { 0x0000, 0x3FFA, 0xF800 };
    const int kind = SSF ? 0 : 1;
    step("7 SAVE RAM...");
    line(C_GREY, SSF ? "7 SAVE RAM: BANK 31, UPPER HALF" : "7 SAVE RAM: 200001, BY A130F1");
    for (int k = 0; k < (SSF ? 3 : 2); k++)
    {
        const uint16_t o = offs[k];
        uint8_t b[6], c[6];
        md((uint16_t)(0x1400 | kind), o, 0, 0);
        for (int i = 0; i < 6; i++) b[i] = (uint8_t)COMM_W(2 + 2 * i);
        const int marked = b[0] == 'X' && b[1] == '5';
        const uint32_t runs = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0, n = runs + 1;
        const uint8_t want[6] = { 'X', '5', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)(n * 29), (uint8_t)~n };
        md((uint16_t)(0x1500 | kind << 4), (uint16_t)(o + 5), 0, (uint16_t)(b[5] ^ 0xFF));       /* without the write bit */
        const int prot = (uint8_t)COMM_W(2) == b[5];
        for (int i = 0; i < 6; i++) md((uint16_t)(0x1501 | kind << 4), (uint16_t)(o + i), 0, want[i]);
        md((uint16_t)(0x1400 | kind), o, 0, 0);
        int okw = 1;
        for (int i = 0; i < 6; i++) { c[i] = (uint8_t)COMM_W(2 + 2 * i); if (c[i] != want[i]) okw = 0; }
        Ln l; z_(&l); s_(&l, "  @"); h_(&l, o, 4); s_(&l, " ");
        for (int i = 0; i < 4; i++) h_(&l, b[i], 2);
        if (marked) { s_(&l, " RUNS "); d_(&l, runs); } else s_(&l, " NO MARK");
        if (okw) { s_(&l, " -> "); d_(&l, n); } else { s_(&l, " WR "); for (int i = 0; i < 4; i++) h_(&l, c[i], 2); }
        if (!prot) s_(&l, " W?");
        line(!okw ? C_RED : marked ? C_GREEN : C_YELLOW, l.b);
    }
    if (!SSF)
    {
        const int bad = check_window(4, seed_of(4));
        line_check("  THE ROM THERE AFTER:", bad);
    }
}

static void t_nox(void)
{
    step("8 CTRL0 = 8000...");
    md(0x0600, 0x8000, 0, 0);
    int bad = check_window(2, seed_of(2));
    md(0x0600, 0xC000, 0, 0);
    line_check("8 CTRL0 = 8000:", bad);
    bad = check_window(2, seed_of(2));
    if (bad) line_check("  C000 AGAIN:", bad);
}

static void t_together(void)
{
    step("9 SDCARD + SH2 ON THE CART...");
    JOB->window = 2; JOB->seed = seed_of(2); JOB->stop = 0; JOB->bad = 0; JOB->loops = 0; JOB->go = 3;
    md((uint16_t)(0x1200 | best), 512, 0, 0);
    const uint16_t st = COMM_W(2), kb = COMM_W(8);
    const uint32_t ms = ms_of(COMM_W(4));
    JOB->stop = 1;
    uint32_t n = 0;
    while (JOB->go != 2 && ++n < 20000000u) { }
    const uint32_t bad = JOB->bad, loops = JOB->loops;
    const int stuck = JOB->go != 2;
    JOB->go = 0;
    Ln l; z_(&l); s_(&l, "9 TOGETHER: SD "); d_(&l, ms ? kb * 1000u / ms : 0); s_(&l, ", SH2 "); d_(&l, ms ? loops * 32000u / ms : 0); s_(&l, " KB/S");
    line((st >> 8) || bad || stuck ? C_RED : C_GREEN, l.b);
    if ((st >> 8) || bad || stuck)
    {
        z_(&l); s_(&l, "  SD ERR "); h_(&l, st >> 8, 2); s_(&l, " SH2 BAD "); d_(&l, bad); if (stuck) s_(&l, " STUCK");
        line(C_RED, l.b);
    }
}

#ifdef PROBE_C
/* the mark: X 5, the count, the place's own number, the count turned over */
static void probe_c(void)
{
    static const uint16_t offs[4] = { 0x0000, 0x3FFA, 0x7FF0, 0xFFF0 };
    uint32_t cnt[4];
    line(C_GREY, "SAVE RAM AT 200001, BY A130F1");
    step("READING...");
    for (int k = 0; k < 4; k++)                             /* all of them read before the first is written */
    {
        uint8_t b[6];
        md(0x1410, offs[k], 0, 0);
        for (int i = 0; i < 6; i++) b[i] = (uint8_t)COMM_W(2 + 2 * i);
        const int marked = b[0] == 'X' && b[1] == '5' && b[4] == k && b[5] == (uint8_t)~b[3];
        cnt[k] = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0;
        Ln l; z_(&l); s_(&l, "  @"); h_(&l, offs[k], 4); s_(&l, " ");
        for (int i = 0; i < 6; i++) h_(&l, b[i], 2);
        if (marked) { s_(&l, " RUNS "); d_(&l, cnt[k]); } else s_(&l, " NO MARK");
        line(marked ? C_GREEN : C_YELLOW, l.b);
    }
    step("WRITING...");
    for (int k = 0; k < 4; k++)
    {
        const uint32_t n = cnt[k] + 1;
        const uint8_t want[6] = { 'X', '5', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)k, (uint8_t)~n };
        for (int i = 0; i < 6; i++) md(0x1511, (uint16_t)(offs[k] + i), 0, want[i]);
    }
    {
        Ln l; z_(&l); s_(&l, "WRITTEN, READ BACK:");
        int right = 0;
        for (int k = 0; k < 4; k++)
        {
            md(0x1410, offs[k], 0, 0);
            const int ok = (uint8_t)COMM_W(2) == 'X' && (uint8_t)COMM_W(4) == '5' && (uint8_t)COMM_W(10) == k && (uint8_t)COMM_W(8) == (uint8_t)(cnt[k] + 1);
            s_(&l, ok ? " OK" : " --"); right += ok;
        }
        line(right == 4 ? C_GREEN : C_YELLOW, l.b);
    }
    step("WHICH REGISTERS...");
    md(0x1600, 0, 0, 0);
    {
        const uint16_t up = COMM_W(2), down = COMM_W(4);
        Ln l; z_(&l); s_(&l, "SHOWN BY A 1 AT:");
        for (int i = 0; i < 8; i++) if (up >> i & 1) { s_(&l, " "); h_(&l, 0xF1 + 2 * i, 2); }
        line(C_WHITE, l.b);
        z_(&l); s_(&l, "GONE WITH A 0 AT:");
        for (int i = 0; i < 8; i++) if ((up & down) >> i & 1) { s_(&l, " "); h_(&l, 0xF1 + 2 * i, 2); }
        line(C_WHITE, l.b);
    }
    step("THE ROM...");
    line_check("THE ROM THERE AFTER:", check_window(4, seed_of(4)));
    put(PG - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show_page(0);
    for (;;) { }
}
#endif

int main(void)
{
    sr_set(0xF0);                                           /* no interrupts: their handlers are in the cart */
    MARS_VDP_DISPMODE = MARS_224_LINES | MARS_VDP_MODE_256;
    palette();
    for (int i = 0; i < 2; i++) { line_table(); clear(); flip(); }
    ntsc = (MARS_VDP_DISPMODE & MARS_NTSC_FORMAT) != 0;
    { Ln l; z_(&l); s_(&l, NAME); h_(&l, PACK_NONCE, 4); put(0, C_YELLOW, l.b); put(PG, C_YELLOW, l.b); }

#ifdef PROBE_C
    probe_c();
#endif
    t_regs();
    t_rom();
    const int file = t_card();
    if (file) { t_read(); t_write(); }
    for (int s = 10; s > 0; s--)
    {
        Ln l; z_(&l); s_(&l, "PAGE 1 - PHOTOGRAPH IT. PAGE 2 IN "); d_(&l, s);
        put(PG - 1, C_YELLOW, l.b);
        show_page(0);
        wait_frames(56);
    }
    row = PG + 1;
    t_memory();
    t_save();
    t_nox();
    if (file) t_together();
    the_end(C_YELLOW, "DONE - PAGE 1 OF 2 - PHOTOGRAPH BOTH", "DONE - PAGE 2 OF 2 - PHOTOGRAPH BOTH");
    return 0;
}

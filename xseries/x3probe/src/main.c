/* x3probe - the Mega EverDrive X3 probe for a Genesis with no 32X (30 Dec 2026).  The one X3 at hand is wired to the
 * motherboard of a Genesis model 2, where no 32X can sit between it and the console.  The sdcard is the 68000's business on the whole X series,
 * and with a 32X it is only spoken to with RV = 1, when the cart is on the 68000's bus as it is here: so this asks what
 * x5probe asked of the X5, line for line, less what needs an SH2.
 * Page 1
 *   1 REGISTERS  0xA130D0-D4, E0-E4, E6-EA, F0-F4, FA-FE, before the probe writes any
 *   2 ROM        the 4 MB as the cart started it, then with CTRL0 = 0x8000 (P); window 1 moved to bank 7
 *   3 CARD       the sdcard started in SPI mode, FAT32, X3SDDATA.DAT
 *   4 READ       five ways to read, each timed, then again with every word checked; 60 single sectors
 *   5 WRITE      a run counter and 16 KB written into the file's own save zone and read back
 * Page 2
 *   6 MEMORY     the ROM's memory written with W off and on; banks 8-13 (4 to 7 MB)
 *   7 BANK 31    does it take a write, how wide, and is it the memory of a lower bank?  What was there is put back
 *   8 X BIT      CTRL0 = 0xC000, as a 32X game sets it
 *     ROM AFTERWARDS
 *   9 COMPARED   the registers and the speeds beside the X5's own (../x5probe, runs 5E05-5E07, 29 Dec 2026)
 * The card's side is ../x5probe/src-md/xs.c, the same file.  All of it runs from work RAM.  Every wait has a limit, and
 * every step is drawn before it runs. */
#include <stdint.h>
#include "../../x5probe/src/font8x8.h"

#ifndef PACK_NONCE
#error "PACK_NONCE must be the number tools/pad_markers.py was given (build.sh does both)"
#endif

typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
#define VDATA   (*(vu16 *)0xC00000)
#define VDATAL  (*(vu32 *)0xC00000)
#define VCTRL   (*(vu16 *)0xC00004)
#define VCTRLL  (*(vu32 *)0xC00004)
#define CTRL(n) (((vu16 *)0xA130F0)[n])
#define P       0x8000
#define PX      0xC000
#define W       0x2000

extern uint16_t xs_comm[8];
void sdx_dispatch(uint16_t c);
#define CW(o)   (xs_comm[(o) >> 1])
#define CL(o)   ((uint32_t)CW(o) << 16 | CW((o) + 2))
static void md(uint16_t cmd, uint16_t a2) { CW(2) = a2; CW(12) = 0; sdx_dispatch(cmd); }

static uint16_t seed_of(uint16_t bank) { return (uint16_t)((uint16_t)(bank * 0x1F3Du) ^ PACK_NONCE); }

/* ---- the screen: plane A, 40 x 28; the font once for each colour ------------------------------------------ */

enum { C_BLACK, C_WHITE, C_RED, C_GREEN, C_YELLOW, C_GREY, C_CYAN, COLOURS };
#define PG 26
#define NL (PG * 2)
static char    L[NL][41];
static uint8_t LC[NL];
static int     row = 1;

static void vram(uint16_t a) { VCTRLL = 0x40000000UL | (uint32_t)(a & 0x3FFF) << 16 | (a >> 14); }
static void screen_init(void)
{
    static const uint16_t reg[] = { 0x8004, 0x8114, 0x8230, 0x8334, 0x8407, 0x8578, 0x8700, 0x8AFF, 0x8B00, 0x8C81, 0x8D3C, 0x8F02, 0x9001, 0x9100, 0x9200 };
    static const uint16_t pal[8] = { 0x000, 0xEEE, 0x22E, 0x0E0, 0x0EE, 0x888, 0xEE0, 0x000 };
    uint16_t i, r, c, b;
    for (i = 0; i < sizeof reg / 2; i++) VCTRL = reg[i];
    vram(0); for (i = 0; i < 16384; i++) VDATAL = 0;
    VCTRLL = 0xC0000000UL; for (i = 0; i < 64; i++) VDATA = i < 8 ? pal[i] : 0;
    VCTRLL = 0x40000010UL; VDATAL = 0;                       /* no scroll */
    vram(0);
    for (c = 0; c < COLOURS; c++) for (i = 0; i < 96; i++) for (r = 0; r < 8; r++)
    {
        uint32_t v = 0;
        for (b = 0; b < 8; b++) v = v << 4 | ((font8x8[i][r] & (0x80 >> b)) ? c : 0);
        VDATAL = v;
    }
    VCTRL = 0x8154;                                          /* display on, no interrupts */
}
static void draw(int y, const char *s, uint8_t c)
{
    int x, end = 0;
    vram((uint16_t)(0xC000 + (y + 1) * 128));
    for (x = 0; x < 40; x++)
    {
        int ch = end ? ' ' : (uint8_t)s[x];
        if (!ch) { end = 1; ch = ' '; }
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 127) ch = '?';
        VDATA = (uint16_t)(c * 96 + ch - 32);
    }
}
static void put(int r, uint8_t c, const char *s)
{
    int i = 0;
    if (r < 0 || r >= NL) return;
    for (; s[i] && i < 40; i++) L[r][i] = s[i];
    L[r][i] = 0;
    LC[r] = c;
}
static void show_page(int p) { for (int r = 0; r < PG; r++) draw(r, L[p * PG + r], LC[p * PG + r]); }
static void show(void) { show_page(row / PG); }
static void wait_frames(int n)
{
    while (n--)
    {
        uint32_t k;
        for (k = 0; k < 60000 && (VCTRL & 8); k++) { }
        for (k = 0; k < 60000 && !(VCTRL & 8); k++) { }
    }
}
/* the next free line; a page's last line is kept for its foot */
static void line(uint8_t c, const char *s) { if (row % PG < PG - 1) put(row++, c, s); }

typedef struct { char b[48]; int n; } Ln;
static void s_(Ln *l, const char *s) { while (*s && l->n < 40) l->b[l->n++] = *s++; l->b[l->n] = 0; }
static void h_(Ln *l, uint32_t v, int d) { char t[9]; for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[(v >> (4 * (d - 1 - i))) & 15]; t[d] = 0; s_(l, t); }
static void d_(Ln *l, uint32_t v) { char t[12]; int n = 0; char o[12]; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); for (int i = 0; i < n; i++) o[i] = t[n - 1 - i]; o[n] = 0; s_(l, o); }
static void w_(Ln *l, uint32_t v, int w) { uint32_t t = v; int n = 1; while (t >= 10) { t /= 10; n++; } while (n++ < w) s_(l, " "); d_(l, v); }
static void z_(Ln *l) { l->n = 0; l->b[0] = 0; }
static void step(const char *s) { if (row % PG < PG - 1) put(row, C_CYAN, s); show(); }

/* ---- the cart's memory: 512 KB windows, the pattern of pad_markers.py --------------------------------------- */

#define WIN(w) ((vu16 *)((uint32_t)(w) << 19))
static uint32_t bad_n, bad_at;
static uint16_t bad_got;
static uint32_t check(int w, uint16_t seed)
{
    vu16 *p = WIN(w);
    bad_n = 0; bad_at = 0xFFFFF; bad_got = 0;
    for (uint16_t q = 0; q < 4; q++)
    {
        const uint16_t s = (uint16_t)(seed ^ (q << 12));
        uint16_t i = 0;
        do
        {
            const uint16_t v = *p++;
            if (v != (uint16_t)(i ^ s)) { if (!bad_n++) { bad_at = ((uint32_t)q << 17) + ((uint32_t)i << 1); bad_got = v; } }
        } while (++i);
    }
    return bad_n;
}
static void fill(int w, uint16_t seed, uint16_t ctrl0)      /* W on only here */
{
    vu16 *p = WIN(w);
    CTRL(0) = ctrl0;
    for (uint16_t q = 0; q < 4; q++)
    {
        const uint16_t s = (uint16_t)(seed ^ (q << 12));
        uint16_t i = 0;
        do *p++ = (uint16_t)(i ^ s); while (++i);
    }
    CTRL(0) = P;
}
static void line_check(const char *what, uint32_t bad)
{
    Ln l; z_(&l); s_(&l, what);
    if (!bad) s_(&l, " RIGHT");
    else { s_(&l, " BAD "); d_(&l, bad_n); s_(&l, " @"); h_(&l, bad_at, 5); s_(&l, "="); h_(&l, bad_got, 4); }
    line(bad ? C_RED : C_GREEN, l.b);
}

/* ---- the tests -------------------------------------------------------------------------------------------- */

static int ntsc;
static uint32_t ms_of(uint32_t frames) { return frames * (ntsc ? 1669u : 2011u) / 100u; }

static uint16_t reg_e4, reg_e6;             /* for the comparison */
static uint32_t speed[5];
static uint32_t far10;                                      /* a far sector, in 0.1 ms */
static int wrote, seven;

static void t_regs(void)
{
    static const uint8_t at[5] = { 0xD0, 0xE0, 0xE6, 0xF0, 0xFA };
    step("1 REGISTERS...");
    for (int i = 0; i < 5; i++)
    {
        uint16_t v[6];
        md(0x1301, at[i]);
        for (int k = 0; k < 6; k++) v[k] = CW(2 + 2 * k);
        if (at[i] == 0xE0) reg_e4 = v[4];
        if (at[i] == 0xE6) reg_e6 = v[0];
        Ln l; z_(&l); s_(&l, i == 0 ? "1 " : "  ");
        h_(&l, at[i], 2); s_(&l, ":");
        for (int k = 0; k < 3; k++) { s_(&l, " "); h_(&l, v[2 * k], 4); }
        int same = 1;
        for (int k = 0; k < 3; k++) if (v[2 * k] != v[2 * k + 1]) same = 0;
        if (!same) { s_(&l, " /"); for (int k = 0; k < 3; k++) { s_(&l, " "); h_(&l, v[2 * k + 1], 4); } }
        line(C_WHITE, l.b);
    }
}

static void t_rom(void)
{
    int first = 0;
    Ln l;
    step("2 ROM AS STARTED...");
    for (int w = 1; w <= 7; w++) if (check(w, seed_of(w)) && !first) first = w;
    z_(&l); s_(&l, "2 ROM AS STARTED: ");
    if (!first) s_(&l, "4 MB RIGHT"); else { s_(&l, "WRONG FROM BANK "); d_(&l, first); }
    line(first ? C_RED : C_GREEN, l.b);
    step("  CTRL0 = 8000...");
    CTRL(0) = P;
    first = 0;
    for (int w = 1; w <= 7; w += 3) if (check(w, seed_of(w)) && !first) first = w;
    z_(&l); s_(&l, "  CTRL0 = 8000: ");
    if (!first) s_(&l, "BANKS 1 4 7 RIGHT"); else { s_(&l, "BAD FROM BANK "); d_(&l, first); }
    line(first ? C_RED : C_GREEN, l.b);
    step("  BANK SWITCH...");
    CTRL(1) = 7;
    if (!check(1, seed_of(7))) line(C_GREEN, "  WINDOW 1 = BANK 7: SWITCHED");
    else if (!check(1, seed_of(1))) line(C_YELLOW, "  WINDOW 1 = BANK 7: STILL BANK 1");
    else line(C_RED, "  WINDOW 1 = BANK 7: SOMETHING ELSE");
    CTRL(1) = 1;
}

static int t_card(void)
{
    int card = 0;
    for (int polled = 0; polled < 2 && !card; polled++)
    {
        step(polled ? "3 SDCARD, SLOWLY..." : "3 SDCARD...");
        md((uint16_t)(0x0D00 | polled), 0);
        const uint16_t r08 = CW(2), r7 = CW(4), a41 = CW(6), ocr = CW(8), s0 = CW(10), s1 = CW(12), hc = CW(14);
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
    md(0x0E01, 0);
    if (CW(2) >> 8)
    {
        Ln l; z_(&l); s_(&l, "  SECTOR 0 ERR "); h_(&l, CW(2) >> 8, 2); s_(&l, " R1 "); h_(&l, CW(2) & 0xFF, 2); s_(&l, " TOK "); h_(&l, CW(4), 2); s_(&l, " SIG "); h_(&l, CW(6), 4);
        line(C_RED, l.b);
    }
    step("  FAT32...");
    md(0x0E00, 0);
    const uint16_t found = CW(2), spc = CW(6), pcs = CW(12), type = CW(14);
    const uint32_t size = CL(8);
    Ln l; z_(&l); s_(&l, "  FAT32 ");
    if ((found >> 8) == 0xEE) { s_(&l, "NOT FOUND, TYPE "); h_(&l, type, 2); }
    else if (found >> 8) { s_(&l, "READ ERROR "); h_(&l, found >> 8, 2); }
    else { s_(&l, "OK, "); d_(&l, spc / 2); s_(&l, " KB CLUSTERS, TYPE "); h_(&l, type, 2); }
    line(found >> 8 ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  X3SDDATA.DAT ");
    if (found & 1) { d_(&l, size); s_(&l, ", "); d_(&l, pcs); s_(&l, pcs == 1 ? " PIECE" : " PIECES"); }
    else s_(&l, "NOT FOUND");
    line((found & 1) ? C_GREEN : C_RED, l.b);
    return found & 1;
}

static void t_read(void)
{
    static const char *const nm[5] = { "4 BYTES     ", "  16-BIT    ", "  AUTO (X7) ", "  AUTO FAST ", "  AUTO WAIT " };
    uint32_t topspeed = 0;
    int right = 0, best = 0;
    for (int w = 0; w < 5; w++)
    {
        if (w == 4 && (right & 12)) break;          /* the waiting way: only when the others were wrong */
        const uint16_t kb = w ? 512 : 256;
        Ln l; z_(&l); s_(&l, nm[w]); s_(&l, "...");
        step(l.b);
        md((uint16_t)(0x0F00 | w), kb);
        const uint16_t st = CW(2), kbr = CW(8);
        const uint32_t ms = ms_of(CW(4)), kbs = ms ? kbr * 1000u / ms : 0;
        z_(&l); s_(&l, nm[w]); d_(&l, kbs); s_(&l, " KB/S, ");
        if (st >> 8) { s_(&l, "ERROR "); h_(&l, st >> 8, 2); s_(&l, " AT "); d_(&l, kbr); s_(&l, " KB"); line(C_RED, l.b); continue; }
        s_(&l, "CHECKING...");
        step(l.b);
        md((uint16_t)(0x0F10 | w), kb);
        const uint16_t st2 = CW(2), got = CW(6), at = CW(10);
        const uint32_t bad = CL(12);
        const int ok = !(st2 >> 8) && (st2 & 1) && !bad;
        z_(&l); s_(&l, nm[w]); d_(&l, kbs); s_(&l, " KB/S, ");
        if (ok) { s_(&l, "ALL "); d_(&l, kb); s_(&l, " KB RIGHT"); }
        else if (st2 >> 8) { s_(&l, "ERROR "); h_(&l, st2 >> 8, 2); }
        else { d_(&l, bad); s_(&l, " BAD @"); h_(&l, at, 2); s_(&l, "="); h_(&l, got, 4); }
        line(ok ? C_GREEN : C_RED, l.b);
        if (ok) { right |= 1 << w; speed[w] = kbs; if (kbs >= topspeed) { topspeed = kbs; best = w; } }
    }
    step("  SINGLE SECTORS...");
    md((uint16_t)(0x1000 | best), 60);
    {
        const uint16_t st = CW(2), n = CW(6);
        const uint32_t t = n ? ms_of(CW(4)) * 10u / n : 0, bad = CL(12);
        Ln l; z_(&l); s_(&l, "  "); d_(&l, n); s_(&l, " FAR SECTORS: "); d_(&l, t / 10); s_(&l, "."); d_(&l, t % 10); s_(&l, " MS EACH");
        if (st >> 8) { s_(&l, " ERR "); h_(&l, st >> 8, 2); }
        if (bad) { s_(&l, " BAD "); d_(&l, bad); }
        line((st >> 8) || bad ? C_RED : C_GREEN, l.b);
        if (!(st >> 8) && !bad) far10 = t;
    }
}

static void t_write(void)
{
    step("5 WRITE...");
    md(0x1100, 0);
    const uint16_t st = CW(2), fr = CW(4), wrong = CW(12), r1 = CW(14);
    const uint32_t cnt = CL(8);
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
    wrote = (far & 20) == 20;
}

static uint16_t seed6;                                      /* bank 6's pattern after the write tests */
static void t_memory(void)
{
    Ln l;
    const uint16_t s1 = (uint16_t)(seed_of(6) ^ 0x5555), s2 = (uint16_t)(seed_of(6) ^ 0x0F0F);
    seed6 = seed_of(6);
    step("6 WRITE BANK 6...");
    fill(6, s1, P);
    const int kept = !check(6, seed_of(6)), took = kept ? 0 : !check(6, s1);
    line(kept ? C_GREEN : C_YELLOW, took ? "6 ROM WRITE, W OFF: WRITTEN" : kept ? "6 ROM WRITE, W OFF: PROTECTED" : "6 ROM WRITE, W OFF: PARTLY");
    if (took) seed6 = s1;
    fill(6, s2, P | W);
    if (!check(6, s2)) { line(C_GREEN, "  W ON: WRITTEN, RIGHT"); seed6 = s2; }
    else if (!check(6, seed6)) line(C_YELLOW, "  W ON: STILL PROTECTED");
    else { check(6, s2); line_check("  W ON:", 1); }
    /* 4 to 7 MB: the banks above the ROM, filled one after the other, then read.  Banks 14 and 15 are the menu's */
    for (int b = 8; b <= 13; b++)
    {
        z_(&l); s_(&l, "  FILLING BANK "); d_(&l, b); s_(&l, "...");
        step(l.b);
        CTRL(1) = (uint16_t)b;
        fill(1, seed_of(b), P | W);
    }
    step("  READING BANKS 8-13...");
    z_(&l); s_(&l, "  BANKS 8-13:");
    int good = 0;
    for (int b = 8; b <= 13; b++)
    {
        CTRL(1) = (uint16_t)b;
        const int bad = check(1, seed_of(b)) != 0;
        s_(&l, bad ? " ??" : " OK"); good += !bad;
    }
    line(good == 6 ? C_GREEN : C_RED, l.b);
    seven = good == 6;
    CTRL(1) = 1;
}

/* bank 31, the upper half: where the X5 and the X7 have their save chip.  An X3 is said to have none and to share the
 * ROM's memory: four words are changed there, looked for in every lower bank, and put back */
static void t_bank31(void)
{
    static const uint16_t mark[4] = { 0x5833, 0xA15E, 0x3C96, 0x0FF1 };
    vu16 *p = (vu16 *)(0x080000UL + 0x40000 + 0x1230);
    uint16_t was[4], got[4], low = 1, full = 1, again = 1;
    int at = -1, i;
    Ln l;
    step("7 BANK 31...");
    CTRL(1) = 31;
    for (i = 0; i < 4; i++) was[i] = p[i];
    CTRL(0) = P | W; for (i = 0; i < 4; i++) p[i] = mark[i]; CTRL(0) = P;
    for (i = 0; i < 4; i++)
    {
        got[i] = p[i];
        if (got[i] != mark[i]) full = 0;
        if ((uint8_t)got[i] != (uint8_t)mark[i]) low = 0;
    }
    if (low) for (int b = 0; b < 16 && at < 0; b++)
    {
        CTRL(1) = (uint16_t)b;
        for (int k = 0; k < 8 && at < 0; k++)
        {
            vu16 *q = (vu16 *)(0x080000UL + ((uint32_t)k << 16) + 0x1230);
            for (i = 0; i < 4 && (uint8_t)q[i] == (uint8_t)mark[i]; i++) { }
            if (i == 4) at = b << 3 | k;
        }
    }
    CTRL(1) = 31;
    CTRL(0) = P | W; for (i = 0; i < 4; i++) p[i] = was[i]; CTRL(0) = P;
    for (i = 0; i < 4; i++) if ((uint8_t)p[i] != (uint8_t)was[i]) again = 0;
    CTRL(1) = 1;
    z_(&l); s_(&l, "7 BANK 31 HAD"); for (i = 0; i < 4; i++) { s_(&l, " "); h_(&l, was[i], 4); }
    line(C_GREY, l.b);
    z_(&l); s_(&l, "  WROTE 5833.."); s_(&l, " GOT"); for (i = 0; i < 4; i++) { s_(&l, " "); h_(&l, got[i], 4); }
    line(C_GREY, l.b);
    line(low ? C_GREEN : C_YELLOW, full ? "  TAKES A WRITE, BOTH BYTES" : low ? "  TAKES A WRITE, ODD BYTES ONLY" : "  TAKES NO WRITE");
    if (low)
    {
        z_(&l);
        if (at < 0) s_(&l, "  NOT THE MEMORY OF BANKS 0-15");
        else { s_(&l, "  IS THE MEMORY OF BANK "); d_(&l, (uint32_t)at >> 3); s_(&l, " AT "); h_(&l, (uint32_t)(at & 7) << 16, 5); }
        line(at < 0 ? C_WHITE : C_YELLOW, l.b);
        line(again ? C_GREY : C_RED, again ? "  PUT BACK AS IT WAS" : "  NOT PUT BACK");
    }
}

static void t_x(void)
{
    step("8 CTRL0 = C000...");
    CTRL(0) = PX;
    uint32_t bad = check(2, seed_of(2));
    CTRL(0) = P;
    line_check("8 CTRL0 = C000 (32X BIT):", bad);
    bad = check(2, seed_of(2));
    if (bad) line_check("  8000 AGAIN:", bad);
    step("  THE ROM AFTERWARDS...");
    int first = 0;
    for (int w = 1; w <= 7; w++) if (check(w, w == 6 ? seed6 : seed_of(w)) && !first) first = w;
    Ln l; z_(&l); s_(&l, "  ROM AFTERWARDS: ");
    if (!first) s_(&l, "UNTOUCHED"); else { s_(&l, "BANK "); d_(&l, first); s_(&l, " CHANGED"); }
    line(first ? C_RED : C_GREEN, l.b);
}

/* is it the X5's hardware?  No register names the cart, so: the same answers and the same speeds.  Of a register only the
 * low byte counts (the high one can be the bus itself, which is another one with a 32X on it), and E0 is not asked: it
 * holds whatever the menu clocked in last.  E4 is what told the X5 (69) from the X7 (0D).  A speed counts within a tenth
 * (another sdcard); the speeds are nearly all the 68000's own, so they say how fast a game loads, not which cart it is.
 * xs.c is compiled as x5probe compiles it */
#ifndef X5_E4                                               /* (a test build gives other numbers) */
#define X5_E4 0x4069
#define X5_E6 0x2F01
#define X5_SPEED { 97, 107, 189, 829 }
#define X5_FAR 11
#endif
static int same_n, same_of;
static void cmp_reg(const char *what, uint16_t v, uint16_t x5, uint16_t x7)
{
    const int same = (uint8_t)v == (uint8_t)x5;
    Ln l; z_(&l); s_(&l, what); h_(&l, v, 4); s_(&l, "  X5 "); h_(&l, x5, 4);
    s_(&l, v == x5 ? "  SAME" : same ? "  LOW BYTE" : (uint8_t)v == (uint8_t)x7 && x7 ? "  AS X7" : "  DIFFERENT");
    line(same ? C_GREEN : C_YELLOW, l.b);
    same_n += same; same_of++;
}
static void cmp_num(const char *what, uint32_t v, uint32_t x5, int tenths)
{
    const uint32_t d = v > x5 ? v - x5 : x5 - v;
    const int same = v && (tenths ? d <= 3 : d * 10 <= x5);   /* (60 sectors: one frame is 0.28 ms) */
    Ln l; z_(&l); s_(&l, what);
    if (tenths) { d_(&l, v / 10); s_(&l, "."); d_(&l, v % 10); s_(&l, "  X5 "); d_(&l, x5 / 10); s_(&l, "."); d_(&l, x5 % 10); }
    else { w_(&l, v, 4); s_(&l, "  X5 "); w_(&l, x5, 4); }
    s_(&l, !v ? "  NONE" : same ? "  SAME" : v > x5 ? "  FASTER" : "  SLOWER");
    if (tenths && v && !same) { l.n -= 6; s_(&l, v > x5 ? "SLOWER" : "FASTER"); }
    line(same ? C_GREEN : C_YELLOW, l.b);
    same_n += same; same_of++;
}
static void t_compare(void)
{
    static const uint16_t x5[4] = X5_SPEED;
    static const char *const nm[4] = { "  BYTES     KB/S ", "  16-BIT    KB/S ", "  AUTO (X7) KB/S ", "  AUTO FAST KB/S " };
    line(C_WHITE, "9 COMPARED WITH THE X5");
    cmp_reg("  STATUS      E4 ", reg_e4, X5_E4, 0x400D);
    cmp_reg("  CONFIG      E6 ", reg_e6, X5_E6, 0);
    for (int i = 0; i < 4; i++) cmp_num(nm[i], speed[i], x5[i], 0);
    cmp_num("  FAR SECTOR  MS  ", far10, X5_FAR, 1);
    Ln l; z_(&l);
    same_of += 2; same_n += wrote + seven;
    s_(&l, "  WRITES A FILE: "); s_(&l, wrote ? "YES" : "NO"); s_(&l, "  7 MB: "); s_(&l, seven ? "YES" : "NO"); s_(&l, "  X5 YES");
    line(wrote && seven ? C_GREEN : C_YELLOW, l.b);
    z_(&l); s_(&l, same_n == same_of ? "  THE SAME AS THE X5: " : "  AS THE X5: "); d_(&l, same_n); s_(&l, " OF "); d_(&l, same_of);
    line(same_n == same_of ? C_GREEN : C_YELLOW, l.b);
}

int main(void)
{
    Ln l;
    ntsc = !(*(volatile uint8_t *)0xA10001 & 0x40);
    screen_init();
    z_(&l); s_(&l, "X3 PROBE (GENESIS ONLY)      RUN "); h_(&l, PACK_NONCE, 4);
    put(0, C_YELLOW, l.b); put(PG, C_YELLOW, l.b);
    t_regs();
    t_rom();
    if (t_card()) { t_read(); t_write(); }
    for (int s = 10; s > 0; s--)
    {
        z_(&l); s_(&l, "PAGE 1 OF 2. PAGE 2 IN "); d_(&l, s);
        put(PG - 1, C_YELLOW, l.b);
        show_page(0);
        wait_frames(56);
    }
    row = PG + 1;
    t_memory();
    t_bank31();
    t_x();
    t_compare();
    put(PG - 1, C_YELLOW, "DONE - PAGE 1 OF 2 - FILM BOTH PAGES");
    put(NL - 1, C_YELLOW, "DONE - PAGE 2 OF 2 - FILM BOTH PAGES");
    for (;;) for (int p = 1; p >= 0; p--) { show_page(p); wait_frames(480); }
}

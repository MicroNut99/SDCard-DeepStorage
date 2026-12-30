/* x3speed - the X5's and X7's speed test (../../writeprobe/src/main_x.c) for the X3, on a Genesis with no 32X (30 Dec 2026):
 * how fast it reads and writes its sdcard, by the same code (../../writeprobe/src-md/xs.c), so the numbers go beside theirs.
 *   1 CART   0xA130E4, the sdcard's own name and size, FAT32, X3WDATA.DAT
 *   2 READ   a byte at a time, the X7 test's loop, 16 moves in a row, the same straight into the cart's memory; each timed, then
 *            again with every word checked
 *   3 WRITE  32 KB with a command for each sector and 64 KB with one for all, each in three ways; read back; the slowest
 *   4 SAVE   512 bytes and 8 KB as a game would save them
 *   5 RUNS   a count in the file, one more each run
 *   6 SAVE RAM  bank 31 (on an X3 the end of bank 15): the count there beside the file's.  The header declares save RAM, as a
 *            game's does, so the cart's menu looks after it: is it kept over the reset button, and over the power switch?
 * The memory (7 MB) is x3probe's.  One page.  Every step is drawn before it runs. */
#include "mdframe.h"

static void p_(Ln *l, int n) { while (l->n < n) s_(l, " "); }
static void r_(Ln *l, uint32_t v, int w) { uint32_t t = v; int n = 1; while (t >= 10) { t /= 10; n++; } while (n++ < w) s_(l, " "); d_(l, v); }
static void m3(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12)
{
    CW(2) = a2; CW(8) = (uint16_t)(a8 >> 16); CW(10) = (uint16_t)a8; CW(12) = a12;
    sdx_dispatch(cmd);
}
static uint32_t ms10(uint32_t lines) { return lines * 636u / 1000u; }              /* tenths of a ms (a line is 63.6 us) */
static uint32_t kbs(uint32_t kb, uint32_t lines) { return lines ? kb * 1000u * 1000u / (lines * 636u / 10u) : 0; }
static void m_(Ln *l, uint32_t t) { d_(l, t / 10); s_(l, "."); d_(l, t % 10); }

static uint32_t count;                                                              /* the runs before this one */
#define SIZE 2228736u

static int t_card(void)
{
    step("1 CART...");
    m3(0x1300, 0, 0, 0);
    const uint16_t e4 = CW(2), e6 = CW(4);
    Ln l; z_(&l); s_(&l, "1 CART: E4 "); h_(&l, e4, 4); s_(&l, ", E6 "); h_(&l, e6, 4);
    s_(&l, e4 == 0x4079 ? " (AS THE X3)" : e4 == 0x4069 ? " (AS THE X5)" : e4 == 0x400D ? " (AS THE X7)" : " (NOT SEEN YET)");
    line(e4 == 0x4079 ? C_GREEN : C_YELLOW, l.b);
    if (!ntsc) line(C_RED, "  A 50 HZ CONSOLE: THE TIMES ARE WRONG");
    step("  SDCARD...");
    m3(0x0D00, 0, 0, 0);
    const uint16_t r08 = CW(2), a41 = CW(6), hc = CW(14);
    if ((r08 >> 8) != 1 || (a41 >> 8))
    {
        z_(&l); s_(&l, "  NO CARD: CMD0 "); h_(&l, r08 >> 8, 2); s_(&l, " CMD8 "); h_(&l, r08 & 0xFF, 2); s_(&l, " ACMD41 "); h_(&l, a41, 4);
        line(C_RED, l.b);
        return 0;
    }
    m3(0x0E01, 0, 0, 0);
    {
        const uint16_t r = CW(2), hg = CW(10);
        char n[6];
        n[0] = (char)(CW(4) >> 8); n[1] = (char)CW(4); n[2] = (char)(CW(6) >> 8); n[3] = (char)CW(6); n[4] = (char)(CW(8) >> 8); n[5] = 0;
        for (int i = 0; i < 5; i++) if (n[i] < 32 || n[i] > 126) n[i] = '?';
        z_(&l); s_(&l, "  SDCARD ");
        if (r >> 8) { s_(&l, "NAME: ERROR "); h_(&l, r >> 8, 2); }
        else { s_(&l, n); s_(&l, ", MAKER "); h_(&l, r & 0xFF, 2); s_(&l, ", "); d_(&l, hg / 2); s_(&l, hg & 1 ? ".5 GB" : " GB"); }
        s_(&l, hc ? ", SDHC" : ", SD");
        line(C_WHITE, l.b);
    }
    step("  FAT32...");
    m3(0x0E00, 0, 0, 0);
    const uint16_t f = CW(2), spc = CW(6), pcs = CW(12);
    const uint32_t size = CL(8);
    z_(&l);
    if (f >> 8) { s_(&l, "  FAT32: "); s_(&l, (f >> 8) == 0xEE ? "NOT FOUND" : "READ ERROR "); if ((f >> 8) != 0xEE) h_(&l, f >> 8, 2); line(C_RED, l.b); return 0; }
    if (!(f & 1)) { line(C_RED, "  X3WDATA.DAT NOT FOUND (IN X3SPEED)"); return 0; }
    s_(&l, "  X3WDATA.DAT "); d_(&l, size); s_(&l, ", "); d_(&l, pcs); s_(&l, pcs == 1 ? " PC, " : " PCS, "); d_(&l, spc / 2); s_(&l, " KB CL.");
    line(size == SIZE ? C_GREEN : C_RED, l.b);
    return size == SIZE;
}

static void t_read(void)
{
    static const char *const nm[4] = { "2 READ: BYTES", "  X7 TEST LOOP", "  16 IN A ROW", "  TO CART MEMORY" };
    static const uint8_t way[4] = { 0, 2, 3, 5 };
    for (int w = 0; w < 4; w++)
    {
        const uint16_t kb = w ? 512 : 256;
        Ln l; z_(&l); s_(&l, nm[w]); s_(&l, "...");
        step(l.b);
        m3((uint16_t)(0x0F00 | way[w]), kb, 0, 0);
        const uint16_t st = CW(2);
        const uint32_t v = kbs(CW(8), CW(4));
        uint16_t st2 = 0, at = 0, got = 0;
        uint32_t bad = 0;
        if (!(st >> 8))
        {
            m3((uint16_t)(0x0F10 | way[w]), kb, 0, 0);
            st2 = CW(2); got = CW(6); at = CW(10); bad = CL(12);
        }
        z_(&l); s_(&l, nm[w]); p_(&l, 22); r_(&l, v, 4); s_(&l, " KB/S ");
        const int ok = !(st >> 8) && !(st2 >> 8) && !bad;
        if (ok) s_(&l, "RIGHT");
        else if ((st | st2) >> 8) { s_(&l, "ERR "); h_(&l, (st | st2) >> 8, 2); }
        else { s_(&l, "BAD "); d_(&l, bad); }
        line(ok ? C_GREEN : C_RED, l.b);
        if (bad) { z_(&l); s_(&l, "    FIRST @"); h_(&l, at, 2); s_(&l, " = "); h_(&l, got, 4); line(C_RED, l.b); }
    }
}

/* n sectors from the zone's first on, way w (16: one command for all).  0 = right; the numbers of the write stay in R */
static struct { uint32_t lines, worst, busy, n, st, late, err, bad, at, in; } R;
static int wr(int w, int n)
{
    m3((uint16_t)(0x1100 | w), (uint16_t)n, count, 1);
    R.err = CW(2) >> 8; R.lines = CW(4); R.worst = CW(6); R.busy = CW(8); R.n = CW(10); R.st = CW(12); R.late = CW(14);
    m3((uint16_t)(0x1601 + w), (uint16_t)n, count, 1);
    R.bad = CW(4); R.at = CW(6); R.in = CW(8);
    if (!R.err && CW(2) >> 8) R.err = CW(2) >> 8;
    return R.err || R.bad;
}
static int bw = 0, bm = -1;                                                         /* the best way, one command each / for all */
static int t_write(void)
{
    static const char *const nm[3] = { "  BYTES", "  16-BIT", "  16 IN A ROW" };
    int wrong = 0;
    uint32_t top[2] = { 0, 0 }, busy[2] = { 0, 0 };
    Ln l;
    step("3 WRITE: CHECKING THE ZONE...");
    m3(0x1000, 0, 0, 0);
    if (CW(2) != 1)
    {
        z_(&l); s_(&l, "3 WRITE: ZONE NOT OURS (SECTOR "); d_(&l, CW(4)); s_(&l, " E"); h_(&l, CW(2) >> 8, 2); s_(&l, ")");
        line(C_RED, l.b); line(C_RED, "  NOTHING WRITTEN"); return 0;
    }
    m3(0x1600, 0, 0, 0);
    const uint16_t cst = CW(2);
    count = CL(8);
    for (int m = 0; m < 2; m++)
    {
        const int n = m ? 128 : 64;
        line(C_WHITE, m ? "  64 KB, ONE COMMAND FOR ALL:" : "3 WRITE 32 KB, A COMMAND A SECTOR:");
        for (int w = 0; w < 3; w++)
        {
            z_(&l); s_(&l, nm[w]); s_(&l, "..."); step(l.b);
            const int bad = wr(w | m << 4, n);
            const uint32_t v = kbs(R.n / 2, R.lines);
            z_(&l); s_(&l, nm[w]); p_(&l, 13); r_(&l, v, 4); s_(&l, " KB/S ");
            if (!bad) { s_(&l, "OK, MAX "); m_(&l, ms10(R.worst)); s_(&l, " MS"); }
            else if (R.err) { s_(&l, "ERR "); h_(&l, R.err, 2); s_(&l, " "); h_(&l, R.st, 4); s_(&l, " +"); d_(&l, R.late); }
            else { s_(&l, "BAD "); d_(&l, R.bad); s_(&l, " @"); d_(&l, R.at); s_(&l, "/"); d_(&l, R.in); s_(&l, " +"); d_(&l, R.late); }
            line(bad ? C_RED : C_GREEN, l.b);
            wrong |= bad;
            if (!bad && v >= top[m]) { top[m] = v; busy[m] = ms10(R.busy * 10u / (R.n ? R.n : 1)); if (m) bm = w | 16; else bw = w; }
        }
    }
    z_(&l); s_(&l, "  CARD BUSY A SECTOR: "); d_(&l, busy[0] / 100); s_(&l, "."); d_(&l, busy[0] / 10 % 10); d_(&l, busy[0] % 10);
    s_(&l, " / "); d_(&l, busy[1] / 100); s_(&l, "."); d_(&l, busy[1] / 10 % 10); d_(&l, busy[1] % 10); s_(&l, " MS");
    line(C_WHITE, l.b);
    step("4 A SAVE...");
    {
        const int b1 = wr(bw, 1); const uint32_t t1 = ms10(R.lines);
        const int b2 = wr(bw, 16); const uint32_t t2 = ms10(R.lines);
        const int b3 = bm >= 0 ? wr(bm, 16) : 0; const uint32_t t3 = ms10(R.lines);
        z_(&l); s_(&l, "4 SAVE 512 B "); m_(&l, t1); s_(&l, ", 8 KB "); m_(&l, t2); if (bm >= 0) { s_(&l, " / "); m_(&l, t3); } s_(&l, " MS");
        line(b1 || b2 || b3 ? C_RED : C_GREEN, l.b);
        wrong |= b1 || b2 || b3;
    }
    if (wrong && wr(0, 256)) line(C_RED, "  THE ZONE COULD NOT BE PUT RIGHT");         /* (its marks again, for the next run) */
    z_(&l); s_(&l, "5 RUNS IN THE FILE: "); d_(&l, count); s_(&l, " -> "); d_(&l, count + 1); s_(&l, cst == 1 ? " WRITTEN" : " NOT WRITTEN ");
    if (cst != 1) h_(&l, cst, 4);
    line(cst == 1 ? C_GREEN : C_RED, l.b);
    return cst == 1;
}

/* marks in bank 31: X W, the count, the place's number, the count turned over */
static void t_save(int file)
{
    static const uint16_t offs[3] = { 0x0000, 0x3FFA, 0xF800 };
    step("6 SAVE RAM...");
    line(C_WHITE, "6 SAVE RAM, BANK 31, 3 PLACES:");
    for (int k = 0; k < 3; k++)
    {
        uint8_t b[6];
        m3(0x1400, offs[k], 0, 0);
        for (int i = 0; i < 6; i++) b[i] = (uint8_t)CW(2 + 2 * i);
        const int marked = b[0] == 'X' && b[1] == 'W' && b[4] == k && b[5] == (uint8_t)~b[3];
        const uint32_t runs = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0, n = file ? count + 1 : runs + 1;
        const uint8_t want[6] = { 'X', 'W', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)k, (uint8_t)~n };
        for (int i = 0; i < 6; i++) m3(0x1501, (uint16_t)(offs[k] + i), 0, want[i]);
        m3(0x1400, offs[k], 0, 0);
        int ok = 1;
        for (int i = 0; i < 6; i++) if ((uint8_t)CW(2 + 2 * i) != want[i]) ok = 0;
        Ln l; z_(&l); s_(&l, "  @"); h_(&l, offs[k], 4); s_(&l, " "); for (int i = 0; i < 4; i++) h_(&l, b[i], 2);
        if (marked) { s_(&l, " RUNS "); d_(&l, runs); if (file) { s_(&l, " (FILE "); d_(&l, count); s_(&l, ")"); } } else s_(&l, " NO MARK");
        s_(&l, ok ? " -> " : " NOT WRITTEN"); if (ok) d_(&l, n);
        line(!ok ? C_RED : marked && (!file || runs == count) ? C_GREEN : C_YELLOW, l.b);
    }
}

int main(void)
{
    Ln l;
    ntsc = !(*(volatile uint8_t *)0xA10001 & 0x40);
    screen_init();
    z_(&l); s_(&l, "X3 SPEED (GENESIS ONLY)      RUN "); h_(&l, PACK_NONCE, 4); put(0, C_YELLOW, l.b);
    int file = t_card();
    if (file) { t_read(); file = t_write(); }
    t_save(file);
    put(PG - 1, C_YELLOW, "DONE - FILM THIS SCREEN");
    show_page(0);
    for (;;) { }
}

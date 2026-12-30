/* xwrite - how fast does a Mega EverDrive X7 or X5 write its sdcard?  (29 Dec 2026; 32X attached, no disc)
 * Page 1
 *   1 CART   which cart (0xA130E4), the sdcard's own name and size, FAT32, XWDATA.BIN
 *   2 READ   a byte at a time, the X7 test's loop (202 KB/s there), 16 moves in a row (829 KB/s on an X5: the X7's?), the
 *            same straight into the cart's memory; each timed, then again with every word checked
 *   3 WRITE  32 KB with a command for each sector and 64 KB with one command, each a byte at a time, in the 16-bit mode, and
 *            16 moves in a row; read back; the slowest sector
 *   4 SAVE   512 bytes and 8 KB as a game would save them
 *   5 RUNS   a count in the file, one more each run
 * Page 2
 *   6 MEMORY banks 8-27 (X7: 14 MB) or 8-13 (the others: 7 MB)
 *   7 SAVE RAM  bank 31: the count there beside the file's
 *   8 TOGETHER  an SH2 reading the cart while the 68000 reads the sdcard
 * Every step is drawn before it runs. */
#include "frame.h"

static uint32_t ms10(uint32_t lines) { return lines * 636u / 1000u; }              /* tenths of a ms (a line is 63.6 us) */
static uint32_t kbs(uint32_t kb, uint32_t lines) { return lines ? kb * 1000u * 1000u / (lines * 636u / 10u) : 0; }
static void m_(Ln *l, uint32_t t) { d_(l, t / 10); s_(l, "."); d_(l, t % 10); }

static int is_x7;
static uint32_t count;                                                              /* the runs before this one */

static int t_card(void)
{
    step("1 CART...");
    md(0x1300, 0, 0, 0);
    const uint16_t e4 = COMM_W(2), e6 = COMM_W(4);
    is_x7 = e4 == 0x400D;
    Ln l; z_(&l); s_(&l, "1 CART: E4 "); h_(&l, e4, 4); s_(&l, ", E6 "); h_(&l, e6, 4);
    s_(&l, is_x7 ? " (AS THE X7)" : e4 == 0x4069 ? " (AS THE X5)" : " (NOT SEEN YET)");
    line(is_x7 || e4 == 0x4069 ? C_GREEN : C_YELLOW, l.b);
    if (!ntsc) line(C_RED, "  A 50 HZ CONSOLE: THE TIMES ARE WRONG");
    step("  SDCARD...");
    md(0x0D00, 0, 0, 0);
    const uint16_t r08 = COMM_W(2), a41 = COMM_W(6), hc = COMM_W(14);
    if ((r08 >> 8) != 1 || (a41 >> 8))
    {
        z_(&l); s_(&l, "  NO CARD: CMD0 "); h_(&l, r08 >> 8, 2); s_(&l, " CMD8 "); h_(&l, r08 & 0xFF, 2); s_(&l, " ACMD41 "); h_(&l, a41, 4);
        line(C_RED, l.b);
        return 0;
    }
    md(0x0E01, 0, 0, 0);
    {
        const uint16_t r = COMM_W(2), hg = COMM_W(10);
        char n[6];
        n[0] = (char)(COMM_W(4) >> 8); n[1] = (char)COMM_W(4); n[2] = (char)(COMM_W(6) >> 8); n[3] = (char)COMM_W(6); n[4] = (char)(COMM_W(8) >> 8); n[5] = 0;
        for (int i = 0; i < 5; i++) if (n[i] < 32 || n[i] > 126) n[i] = '?';
        z_(&l); s_(&l, "  SDCARD "); 
        if (r >> 8) { s_(&l, "NAME: ERROR "); h_(&l, r >> 8, 2); }
        else { s_(&l, n); s_(&l, ", MAKER "); h_(&l, r & 0xFF, 2); s_(&l, ", "); d_(&l, hg / 2); s_(&l, hg & 1 ? ".5 GB" : " GB"); }
        s_(&l, hc ? ", SDHC" : ", SD");
        line(C_WHITE, l.b);
    }
    step("  FAT32...");
    md(0x0E00, 0, 0, 0);
    const uint16_t f = COMM_W(2), spc = COMM_W(6), pcs = COMM_W(12);
    const uint32_t size = COMM_L(8);
    z_(&l);
    if (f >> 8) { s_(&l, "  FAT32: "); s_(&l, (f >> 8) == 0xEE ? "NOT FOUND" : "READ ERROR "); if ((f >> 8) != 0xEE) h_(&l, f >> 8, 2); line(C_RED, l.b); return 0; }
    if (!(f & 1)) { line(C_RED, "  XWDATA.BIN NOT FOUND (IN XWRITE)"); return 0; }
    s_(&l, "  XWDATA.BIN "); d_(&l, size); s_(&l, ", "); d_(&l, pcs); s_(&l, pcs == 1 ? " PIECE, " : " PIECES, "); d_(&l, spc / 2); s_(&l, " KB CL.");
    line(size == 2228736 ? C_GREEN : C_RED, l.b);
    return size == 2228736;
}

static int best = 0;
static void t_read(void)
{
    static const char *const nm[4] = { "2 READ: BYTES", "  X7 TEST LOOP", "  16 IN A ROW", "  TO CART MEMORY" };
    static const uint8_t way[4] = { 0, 2, 3, 5 };
    uint32_t top = 0;
    for (int w = 0; w < 4; w++)
    {
        const uint16_t kb = w ? 512 : 256;
        Ln l; z_(&l); s_(&l, nm[w]); s_(&l, "...");
        step(l.b);
        md((uint16_t)(0x0F00 | way[w]), kb, 0, 0);
        const uint16_t st = COMM_W(2);
        const uint32_t v = kbs(COMM_W(8), COMM_W(4));
        uint16_t st2 = 0, at = 0, got = 0;
        uint32_t bad = 0;
        if (!(st >> 8))
        {
            md((uint16_t)(0x0F10 | way[w]), kb, 0, 0);
            st2 = COMM_W(2); got = COMM_W(6); at = COMM_W(10); bad = COMM_L(12);
        }
        z_(&l); s_(&l, nm[w]); p_(&l, 22); r_(&l, v, 4); s_(&l, " KB/S ");
        const int ok = !(st >> 8) && !(st2 >> 8) && !bad;
        if (ok) s_(&l, "RIGHT");
        else if ((st | st2) >> 8) { s_(&l, "ERR "); h_(&l, (st | st2) >> 8, 2); }
        else { s_(&l, "BAD "); d_(&l, bad); }
        line(ok ? C_GREEN : C_RED, l.b);
        if (bad) { z_(&l); s_(&l, "    FIRST @"); h_(&l, at, 2); s_(&l, " = "); h_(&l, got, 4); line(C_RED, l.b); }
        if (ok && w < 3 && v >= top) { top = v; best = way[w]; }
    }
}

/* n sectors from the zone's first on, way w (16: one command for all).  0 = right; the numbers of the write stay in W */
static struct { uint32_t lines, worst, busy, n, st, late, err, bad, at, in; } W;
static int wr(int w, int n)
{
    md((uint16_t)(0x1100 | w), (uint16_t)n, count, 1);
    W.err = COMM_W(2) >> 8; W.lines = COMM_W(4); W.worst = COMM_W(6); W.busy = COMM_W(8); W.n = COMM_W(10); W.st = COMM_W(12); W.late = COMM_W(14);
    md((uint16_t)(0x1601 + w), (uint16_t)n, count, 1);
    W.bad = COMM_W(4); W.at = COMM_W(6); W.in = COMM_W(8);
    if (!W.err && COMM_W(2) >> 8) W.err = COMM_W(2) >> 8;
    return W.err || W.bad;
}
static int bw = 0, bm = -1;                                                         /* the best way, one command each / for all */
static void t_write(void)
{
    static const char *const nm[3] = { "  BYTES", "  16-BIT", "  16 IN A ROW" };
    int wrong = 0;
    uint32_t top[2] = { 0, 0 }, busy[2] = { 0, 0 };
    Ln l;
    step("3 WRITE: CHECKING THE ZONE...");
    md(0x1000, 0, 0, 0);
    if (COMM_W(2) != 1)
    {
        z_(&l); s_(&l, "3 WRITE: ZONE NOT OURS (SECTOR "); d_(&l, COMM_W(4)); s_(&l, " E"); h_(&l, COMM_W(2) >> 8, 2); s_(&l, ")");
        line(C_RED, l.b); line(C_RED, "  NOTHING WRITTEN"); return;
    }
    md(0x1600, 0, 0, 0);
    const uint16_t cst = COMM_W(2);
    count = COMM_L(8);
    for (int m = 0; m < 2; m++)
    {
        const int n = m ? 128 : 64;
        line(C_WHITE, m ? "  64 KB, ONE COMMAND FOR ALL:" : "3 WRITE 32 KB, A COMMAND A SECTOR:");
        for (int w = 0; w < 3; w++)
        {
            z_(&l); s_(&l, nm[w]); s_(&l, "..."); step(l.b);
            const int bad = wr(w | m << 4, n);
            const uint32_t v = kbs(W.n / 2, W.lines);
            z_(&l); s_(&l, nm[w]); p_(&l, 13); r_(&l, v, 4); s_(&l, " KB/S ");
            if (!bad) { s_(&l, "OK, MAX "); m_(&l, ms10(W.worst)); s_(&l, " MS"); }
            else if (W.err) { s_(&l, "ERR "); h_(&l, W.err, 2); s_(&l, " "); h_(&l, W.st, 4); s_(&l, " +"); d_(&l, W.late); }
            else { s_(&l, "BAD "); d_(&l, W.bad); s_(&l, " @"); d_(&l, W.at); s_(&l, "/"); d_(&l, W.in); s_(&l, " +"); d_(&l, W.late); }
            line(bad ? C_RED : C_GREEN, l.b);
            wrong |= bad;
            if (!bad && v >= top[m]) { top[m] = v; busy[m] = ms10(W.busy * 10u / (W.n ? W.n : 1)); if (m) bm = w | 16; else bw = w; }
        }
    }
    z_(&l); s_(&l, "  CARD BUSY A SECTOR: "); d_(&l, busy[0] / 100); s_(&l, "."); d_(&l, busy[0] / 10 % 10); d_(&l, busy[0] % 10);
    s_(&l, " / "); d_(&l, busy[1] / 100); s_(&l, "."); d_(&l, busy[1] / 10 % 10); d_(&l, busy[1] % 10); s_(&l, " MS");
    line(C_WHITE, l.b);
    step("4 A SAVE...");
    {
        const int b1 = wr(bw, 1); const uint32_t t1 = ms10(W.lines);
        const int b2 = wr(bw, 16); const uint32_t t2 = ms10(W.lines);
        const int b3 = bm >= 0 ? wr(bm, 16) : 0; const uint32_t t3 = ms10(W.lines);
        z_(&l); s_(&l, "4 SAVE 512 B "); m_(&l, t1); s_(&l, ", 8 KB "); m_(&l, t2); if (bm >= 0) { s_(&l, " / "); m_(&l, t3); } s_(&l, " MS");
        line(b1 || b2 || b3 ? C_RED : C_GREEN, l.b);
        wrong |= b1 || b2 || b3;
    }
    if (wrong && wr(0, 256)) line(C_RED, "  THE ZONE COULD NOT BE PUT RIGHT");         /* (its marks again, for the next run) */
    z_(&l); s_(&l, "5 RUNS IN THE FILE: "); d_(&l, count); s_(&l, " -> "); d_(&l, count + 1); s_(&l, cst == 1 ? " WRITTEN" : " NOT WRITTEN ");
    if (cst != 1) h_(&l, cst, 4);
    line(cst == 1 ? C_GREEN : C_RED, l.b);
}

static void t_memory(void)
{
    const int top = is_x7 ? 27 : 13;
    Ln l;
    md(0x0600, 0xC000, 0, 0);
    for (int b = 8; b <= top; b++)
    {
        z_(&l); s_(&l, "6 FILLING BANK "); d_(&l, b); s_(&l, " OF "); d_(&l, top); s_(&l, "...");
        step(l.b);
        md(0x0601, (uint16_t)b, 0, 0);
        md(0x0C01, seed_of(b), 0, 0);
    }
    uint32_t wrong = 0;
    for (int b = 8; b <= top; b++)
    {
        z_(&l); s_(&l, "6 READING BANK "); d_(&l, b); s_(&l, " OF "); d_(&l, top); s_(&l, "...");
        step(l.b);
        md(0x0601, (uint16_t)b, 0, 0);
        if (check_window(1, seed_of(b))) wrong |= 1u << b;
    }
    md(0x0601, 1, 0, 0);
    z_(&l); s_(&l, "6 BANKS 8-"); d_(&l, top);
    if (!wrong) { s_(&l, ": ALL RIGHT, "); d_(&l, (top + 1) / 2); s_(&l, " MB (3 CPUS)"); line(C_GREEN, l.b); }
    else
    {
        s_(&l, " WRONG:");
        for (int b = 8; b <= top; b++) if (wrong >> b & 1) { if (l.n > 36) { line(C_RED, l.b); z_(&l); s_(&l, "   "); } s_(&l, " "); d_(&l, b); }
        line(C_RED, l.b);
    }
    step("  THE ROM AFTERWARDS...");
    int bad = 0;
    for (int w = 1; w <= 7; w++) if (check_sh2(w, seed_of(w)) && !bad) bad = w;
    z_(&l); s_(&l, "  ROM AFTERWARDS: "); if (!bad) s_(&l, "UNTOUCHED"); else { s_(&l, "BANK "); d_(&l, bad); s_(&l, " CHANGED"); }
    line(bad ? C_RED : C_GREEN, l.b);
}

/* marks in bank 31: X W, the count, the place's number, the count turned over */
static void t_save(int file)
{
    static const uint16_t offs[3] = { 0x0000, 0x3FFA, 0xF800 };
    step("7 SAVE RAM...");
    line(C_WHITE, "7 SAVE RAM, BANK 31, 3 PLACES:");
    for (int k = 0; k < 3; k++)
    {
        uint8_t b[6];
        md(0x1400, offs[k], 0, 0);
        for (int i = 0; i < 6; i++) b[i] = (uint8_t)COMM_W(2 + 2 * i);
        const int marked = b[0] == 'X' && b[1] == 'W' && b[4] == k && b[5] == (uint8_t)~b[3];
        const uint32_t runs = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0, n = file ? count + 1 : runs + 1;
        const uint8_t want[6] = { 'X', 'W', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)k, (uint8_t)~n };
        for (int i = 0; i < 6; i++) md(0x1501, (uint16_t)(offs[k] + i), 0, want[i]);
        md(0x1400, offs[k], 0, 0);
        int ok = 1;
        for (int i = 0; i < 6; i++) if ((uint8_t)COMM_W(2 + 2 * i) != want[i]) ok = 0;
        Ln l; z_(&l); s_(&l, "  @"); h_(&l, offs[k], 4); s_(&l, " "); for (int i = 0; i < 4; i++) h_(&l, b[i], 2);
        if (marked) { s_(&l, " RUNS "); d_(&l, runs); if (file) { s_(&l, " (FILE "); d_(&l, count); s_(&l, ")"); } } else s_(&l, " NO MARK");
        s_(&l, ok ? " -> " : " NOT WRITTEN"); if (ok) d_(&l, n);
        line(!ok ? C_RED : marked && (!file || runs == count) ? C_GREEN : C_YELLOW, l.b);
    }
}

static void t_together(void)
{
    step("8 SDCARD + SH2 ON THE CART...");
    JOB->window = 2; JOB->seed = seed_of(2); JOB->stop = 0; JOB->bad = 0; JOB->loops = 0; JOB->go = 3;
    md((uint16_t)(0x1200 | best), 512, 0, 0);
    const uint16_t st = COMM_W(2), kb = COMM_W(8);
    const uint32_t v = kbs(kb, COMM_W(4));
    JOB->stop = 1;
    uint32_t n = 0;
    while (JOB->go != 2 && ++n < 20000000u) { }
    const uint32_t bad = JOB->bad, loops = JOB->loops;
    JOB->go = 0;
    Ln l; z_(&l); s_(&l, "8 TOGETHER: SDCARD "); d_(&l, v); s_(&l, " KB/S");
    if (st >> 8) { s_(&l, " ERR "); h_(&l, st >> 8, 2); }
    line(st >> 8 ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  SH2 ON THE CART: "); d_(&l, bad); s_(&l, " BAD / "); d_(&l, loops * 16384u);
    line(bad ? C_YELLOW : C_GREEN, l.b);
}

int main(void)
{
    open_screen("X7 / X5 SDCARD WRITE TEST  RUN ");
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
    t_save(file);
    if (file) t_together();
    the_end(C_YELLOW, "DONE - PAGE 1 OF 2 - PHOTOGRAPH BOTH", "DONE - PAGE 2 OF 2 - PHOTOGRAPH BOTH");
    return 0;
}

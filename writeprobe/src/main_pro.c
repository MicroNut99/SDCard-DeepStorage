/* prowrite - how fast does the Mega EverDrive PRO write its sdcard for a game?  (29 Dec 2026; 32X attached, no disc)
 *   1 MCU    the cart's MCU, the card, PWDATA.BIN
 *   2 READ   for comparison: 2 MB by the MCU into the cart; 256 KB through the FIFO by the 68000 as measured before (157
 *            KB/s), and with 16 moves in a row
 *   3 WRITE BY THE 68000  through the FIFO into the file as it is: 512 bytes, 8 KB, 64 KB - opened + written + closed; both
 *            loops; ten saves of 8 KB, the slowest
 *   4 WRITE BY THE MCU    from the cart's memory (FWR_MEM): 8 KB to 2 MB
 *   5 A NEW FILE  made by the game, filled, 64 KB added at its end; a folder and a file in it
 *   6 RUNS   a count in the file, one more each run
 * Every step is drawn before it runs. The files written: PWDATA.BIN past its first 2 MB, NEWFILE.BIN and NEWDIR/A.BIN, all in
 * /PROWRITE/. */
#include "frame.h"

static uint16_t fseed(int b) { return (uint16_t)(0xD5A0 ^ ((b * 0x1F3D) & 0xFFFF)); }     /* PWDATA.BIN's first 2 MB */
static uint32_t count;
static uint16_t wseed(int b) { return (uint16_t)(((count + 1) * 0x35B7u + (uint32_t)b * 0x1F3Du) ^ PACK_NONCE ^ 0x5A5A); }
static uint32_t kbs(uint32_t kb, uint32_t ms) { return ms ? kb * 1000u / ms : 0; }
static uint16_t R, T;                                                               /* the last command's result, its ms */
static uint16_t ed(uint16_t cmd, uint16_t a2, uint32_t a8, uint16_t a12) { md(cmd, a2, a8, a12); R = COMM_W(2); T = COMM_W(4); return R; }
static void e_(Ln *l, uint16_t r) { s_(l, "ERR "); h_(l, r, r > 0xFF ? 4 : 2); }

static int t_card(void)
{
    step("1 MCU...");
    md(0x0D00, 0, 0, 0);
    const uint16_t r = COMM_W(2), a = COMM_W(4), b = COMM_W(6), d = COMM_W(8), sys = COMM_W(10), f = COMM_W(12);
    Ln l; z_(&l); s_(&l, "1 MCU "); h_(&l, a, 4); s_(&l, " "); h_(&l, b, 4); s_(&l, " SYS "); h_(&l, sys, 4); s_(&l, " "); h_(&l, f, 4);
    s_(&l, d ? " CARD " : " CARD OK"); if (d) h_(&l, d, 4);
    line(r || d ? C_RED : C_GREEN, l.b);
    if (r || d) { line(C_RED, "  NO MCU OR NO SDCARD: NOTHING TO TEST"); return 0; }
    step("  PWDATA.BIN...");
    ed(0x0E00, 0, 0, 0);
    const uint32_t size = COMM_L(8);
    z_(&l); s_(&l, "  /PROWRITE/PWDATA.BIN ");
    if (R) e_(&l, R); else d_(&l, size);
    line(!R && size == 4326400 ? C_GREEN : C_RED, l.b);
    return !R && size == 4326400;
}

/* banks first..first+n-1 against the seeds: 0 = right */
static int check(int first, int n, uint16_t (*seed)(int))
{
    int bad = 0;
    for (int k = 0; k < n; k++) { md(0x0601, (uint16_t)(first + k), 0, 0); if (check_window(1, seed(k))) bad++; }
    md(0x0601, 1, 0, 0);
    return bad;
}

static void t_read(void)
{
    Ln l;
    step("2 READ: 2 MB BY THE MCU...");
    ed(0x0F00, 1, 0, 0);
    if (R) { z_(&l); s_(&l, "2 READ: OPEN "); e_(&l, R); line(C_RED, l.b); return; }
    ed(0x1300, 0, 8u * 0x80000u, 512);
    {
        const uint16_t r = R, t = T;
        const int bad = r ? 1 : check(8, 4, fseed);
        z_(&l); s_(&l, "2 READ BY THE MCU 2 MB "); d_(&l, t); s_(&l, " MS "); if (r) e_(&l, r); else { d_(&l, kbs(2048, t)); s_(&l, bad ? " KB/S BAD" : " KB/S"); }
        line(bad ? C_RED : C_GREEN, l.b);
    }
    for (int w = 0; w < 2; w++)
    {
        const char *nm = w ? "  THE SAME, X16          " : "  BY THE 68000, 256 KB  ";
        step(nm);
        ed(0x1100, 0, 0, 0);
        ed((uint16_t)(0x1200 | w), 0, 0x40000, 0);
        const uint16_t r = R, t = T;
        ed(0x1100, 0, 0, 0);
        ed((uint16_t)(0x1210 | w), 0, 0x40000, 0);
        const uint16_t bad = COMM_W(12);
        z_(&l); s_(&l, nm);
        if (r || R) e_(&l, r ? r : R); else { d_(&l, kbs(256, t)); s_(&l, bad ? " KB/S BAD" : " KB/S RIGHT"); }
        line(r || R || bad ? C_RED : C_GREEN, l.b);
    }
    ed(0x1000, 0, 0, 0);
}

/* file p (0) opened as it is, len bytes written at place by the 68000, closed; then read back.  0 = right */
static uint16_t O, D, C;
static uint16_t round_;
static int save(uint32_t place, uint32_t len, int w)
{
    uint16_t r;
    round_++;
    r = ed(0x0F00, 3, 0, 0); O = T;
    if (!r) { r = ed(0x1100, 0, place, 0); O = (uint16_t)(O + T); }
    if (!r) { r = ed((uint16_t)(0x1400 | w), round_, len, 0); D = T; }
    if (!r) { r = ed(0x1000, 0, 0, 0); C = T; }
    if (!r) r = ed(0x0F00, 1, 0, 0);
    if (!r) r = ed(0x1100, 0, place, 0);
    if (!r) { r = ed(0x1501, round_, len, 0); if (!r && COMM_W(12)) r = 0xBAD; }
    ed(0x1000, 0, 0, 0);
    return r;
}
static void t_fifo(void)
{
    static const char *const nm[5] = { "  512 BYTES", "  8 KB", "  64 KB", "  8 KB X16", "  64 KB X16" };
    static const uint32_t len[5] = { 512, 8192, 65536, 8192, 65536 };
    Ln l;
    line(C_WHITE, "3 BY THE 68000, OPEN+WRITE+CLOSE:");
    for (int k = 0; k < 5; k++)
    {
        z_(&l); s_(&l, nm[k]); s_(&l, "..."); step(l.b);
        const int r = save(0x400000, len[k], k > 2);
        z_(&l); s_(&l, nm[k]); p_(&l, 12);
        if (r) { if (r == 0xBAD) s_(&l, "WRONG WHEN READ BACK"); else e_(&l, (uint16_t)r); }
        else
        {
            d_(&l, O); s_(&l, "+"); d_(&l, D); s_(&l, "+"); d_(&l, C); s_(&l, "="); d_(&l, O + D + C); s_(&l, " MS");
            if (len[k] > 512) { p_(&l, 29); r_(&l, kbs(len[k] >> 10, D), 4); s_(&l, " KB/S"); }
        }
        line(r ? C_RED : C_GREEN, l.b);
    }
    step("  TEN SAVES OF 8 KB...");
    uint32_t lo = 99999, hi = 0;
    int bad = 0;
    for (int k = 0; k < 10; k++)
    {
        if (save(0x400000u + (uint32_t)k * 8192u, 8192, 1)) bad++;
        const uint32_t t = (uint32_t)O + D + C;
        if (t < lo) lo = t;
        if (t > hi) hi = t;
    }
    z_(&l); s_(&l, "  TEN SAVES OF 8 KB: "); d_(&l, lo); s_(&l, " TO "); d_(&l, hi); s_(&l, " MS"); if (bad) { s_(&l, " BAD "); d_(&l, bad); }
    line(bad ? C_RED : C_GREEN, l.b);
}

static void t_bulk(void)
{
    static const uint16_t units[4] = { 2, 16, 128, 512 };                           /* x 4 KB */
    Ln l;
    step("4 BY THE MCU: FILLING BANKS 4-7...");
    for (int k = 0; k < 4; k++) md((uint16_t)(0x0C04 + k), wseed(k), 0, 0);
    uint16_t t[4] = { 0, 0, 0, 0 }, r = 0, cl = 0;
    int k;
    for (k = 0; k < 4 && !r; k++)
    {
        z_(&l); s_(&l, "4 BY THE MCU: "); d_(&l, units[k] * 4u); s_(&l, " KB..."); step(l.b);
        r = ed(0x0F00, 3, 0, 0);
        if (!r) r = ed(0x1100, 0, 0x200000, 0);
        if (!r) { r = ed(0x1600, 0, 4u * 0x80000u, units[k]); t[k] = T; }
        ed(0x1000, 0, 0, 0); cl = T;
        if (!r) r = R;
    }
    if (r)
    {
        z_(&l); s_(&l, "4 BY THE MCU: "); d_(&l, units[k - 1] * 4u); s_(&l, " KB "); e_(&l, r); line(C_RED, l.b);
        return;
    }
    step("  READ BACK...");
    ed(0x0F00, 1, 0, 0);
    ed(0x1100, 0, 0x200000, 0);
    r = ed(0x1300, 0, 8u * 0x80000u, 512);
    ed(0x1000, 0, 0, 0);
    const int bad = r ? 1 : check(8, 4, wseed);
    z_(&l); s_(&l, "4 BY THE MCU, FROM CART MEMORY:"); line(C_WHITE, l.b);
    z_(&l); s_(&l, "  8 KB "); d_(&l, t[0]); s_(&l, " MS, 64 KB "); d_(&l, t[1]); s_(&l, " MS, 512 KB "); d_(&l, t[2]); line(C_GREEN, l.b);
    z_(&l); s_(&l, "  2 MB "); d_(&l, t[3]); s_(&l, " MS = "); d_(&l, kbs(2048, t[3])); s_(&l, " KB/S "); s_(&l, bad ? "BAD" : "RIGHT"); s_(&l, ", CLOSE "); d_(&l, cl);
    line(bad ? C_RED : C_GREEN, l.b);
}

static void t_new(void)
{
    Ln l;
    step("5 A NEW FILE...");
    uint16_t r = ed(0x0F01, 0x0A, 0, 0), to = T, tw = 0, tc = 0;
    if (!r) { r = ed(0x1600, 0, 4u * 0x80000u, 128); tw = T; }
    if (!r) { r = ed(0x1000, 0, 0, 0); tc = T; } else ed(0x1000, 0, 0, 0);
    z_(&l); s_(&l, "5 A NEW FILE: ");
    if (r) { e_(&l, r); line(C_RED, l.b); return; }
    s_(&l, "512 KB "); d_(&l, to); s_(&l, "+"); d_(&l, tw); s_(&l, "+"); d_(&l, tc); s_(&l, " MS");
    line(C_GREEN, l.b);
    step("  64 KB MORE AT ITS END...");
    round_++;
    r = ed(0x0F01, 0x32, 0, 0);
    if (!r) { r = ed(0x1401, round_, 0x10000, 0); tw = T; }
    ed(0x1000, 0, 0, 0);
    if (!r) r = R;
    ed(0x0E01, 0, 0, 0);
    const uint32_t size = R ? 0 : COMM_L(8);
    int bad = 0;
    if (!r)
    {
        r = ed(0x0F01, 1, 0, 0);
        if (!r) r = ed(0x1300, 0, 8u * 0x80000u, 128);
        if (!r) { ed(0x1100, 0, 0x80000, 0); r = ed(0x1501, round_, 0x10000, 0); bad = COMM_W(12) != 0; }
        ed(0x1000, 0, 0, 0);
        if (!r) bad += check(8, 1, wseed);
    }
    z_(&l); s_(&l, "  64 KB MORE "); if (r) e_(&l, r); else { d_(&l, tw); s_(&l, " MS, SIZE "); d_(&l, size); s_(&l, bad ? " BAD" : size == 589824 ? " RIGHT" : " WRONG"); }
    line(r || bad || size != 589824 ? C_RED : C_GREEN, l.b);
    step("  A NEW FOLDER...");
    const uint16_t m = ed(0x1601, 0, 0, 0);
    round_++;
    r = ed(0x0F02, 0x0A, 0, 0);
    if (!r) r = ed(0x1401, round_, 512, 0);
    ed(0x1000, 0, 0, 0);
    if (!r) { r = ed(0x0F02, 1, 0, 0); if (!r) { r = ed(0x1501, round_, 512, 0); if (!r && COMM_W(12)) r = 0xBAD; } ed(0x1000, 0, 0, 0); }
    z_(&l); s_(&l, "  A NEW FOLDER "); h_(&l, m, m > 0xFF ? 4 : 2); s_(&l, ", A FILE IN IT "); if (r) e_(&l, r); else s_(&l, "RIGHT");
    line(r ? C_RED : C_GREEN, l.b);
}

int main(void)
{
    open_screen("EVERDRIVE PRO WRITE TEST   RUN ");
    md(0x0600, 0x8000, 0, 0);                                                       /* CTRL0: P only, W off */
    md(0x0601, 1, 0, 0);
    if (t_card())
    {
        step("6 THE RUN COUNT...");
        uint16_t r = ed(0x0F00, 3, 0, 0);
        if (!r) r = ed(0x1100, 0, 0x420000, 0);
        int ok = 0;
        if (!r) { r = ed(0x1602, 0, 0x420000, 0); count = COMM_L(8); ok = COMM_W(12) == 1; }
        ed(0x1000, 0, 0, 0);
        round_ = (uint16_t)(count * 40);
        t_read();
        t_fifo();
        t_bulk();
        t_new();
        Ln l; z_(&l); s_(&l, "6 RUNS IN THE FILE: "); d_(&l, count); s_(&l, " -> "); d_(&l, count + 1); s_(&l, ok ? " WRITTEN" : " NOT WRITTEN "); if (!ok) h_(&l, r, 4);
        line(ok ? C_GREEN : C_RED, l.b);
    }
    put(PG - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show_page(0);
    for (;;) { }
    return 0;
}

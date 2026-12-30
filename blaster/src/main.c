/* blaster - what a RetroStage Genesis / Sega Blaster (a flash cart with no sdcard, written by a programmer) gives a 32X game
 * (30 Dec 2026; 32X attached, no disc).  The ROM fills the cart: 16 MB, bank 0 the program, banks 1-31 a pattern each.
 *   1 BANKS     as started; Sega's mapper (0xA130F3-FF) with RV = 1 and with RV = 0; every window; all 31 banks for all three
 *               CPUs; bank 33
 *   2 SAVE RAM  0x200001 by 0xA130F1: marks at four places, a run count; its width
 *   3 FLASH     does the chip answer a game's commands?  Its ID and its own description (CFI).  Only asked, never written
 *   4 THE ROM AFTERWARDS
 * One page.  Every step is drawn before it runs.  All three CPUs run from RAM. */
#include "frame.h"

static uint16_t W[6];
static uint16_t w14;
static void got(void) { for (int i = 0; i < 6; i++) W[i] = COMM_W(2 + 2 * i); w14 = COMM_W(14); }
static void bank(int w, int b, int rv) { md((uint16_t)(0x0D00 | rv), (uint16_t)w, 0, (uint16_t)b); }
static void rd(uint32_t a, int f1) { md((uint16_t)(0x0E00 | f1), 0, a, 0); got(); }
static void wr(uint32_t a, int f1, uint16_t v) { md((uint16_t)(0x0F00 | f1), 0, a, v); }
static uint16_t pat(int b, uint32_t word) { return (uint16_t)((word & 0xFFFF) ^ (((word >> 16) & 3) << 12) ^ seed_of(b)); }
/* which bank a window shows, by its first words: 0 = none of 1-31 */
static int which(int w)
{
    const volatile uint16_t *p = (const volatile uint16_t *)(0x22000000u + ((uint32_t)w << 19));
    for (int b = 1; b < 32; b++) if (p[0] == pat(b, 0) && p[1] == pat(b, 1) && p[2] == pat(b, 2) && p[0x3FFFF] == pat(b, 0x3FFFF)) return b;
    return 0;
}

static int mapper;
static void t_banks(void)
{
    Ln l;
    step("1 AS STARTED...");
    int bad = 0;
    for (int w = 1; w <= 7; w++) if (check_sh2(w, seed_of(w)) && !bad) bad = w;
    z_(&l); s_(&l, "1 AS STARTED: ");
    if (!bad) s_(&l, "4 MB RIGHT"); else { s_(&l, "WINDOW "); d_(&l, bad); s_(&l, " SHOWS BANK "); d_(&l, which(bad)); }
    line(bad ? C_RED : C_GREEN, l.b);
    step("  BANK SWITCH...");
    bank(1, 9, 0); const int b0 = which(1);
    bank(1, 1, 1); bank(1, 9, 1); const int b1 = which(1);
    bank(1, 1, 1); const int b2 = which(1);
    mapper = b1 == 9 && b2 == 1;
    z_(&l); s_(&l, "  WINDOW 1 = BANK 9: "); s_(&l, mapper ? "SWITCHED" : "SHOWS BANK "); if (!mapper) d_(&l, b1);
    line(mapper ? C_GREEN : C_RED, l.b);
    z_(&l); s_(&l, "  WITH RV = 0: "); if (b0 == 9) s_(&l, "SWITCHED TOO"); else { s_(&l, "SHOWS BANK "); d_(&l, b0); }
    line(C_WHITE, l.b);
    if (mapper)
    {
        int moved = 0;
        for (int w = 2; w <= 7; w++) bank(w, 10 + w, 1);
        z_(&l); s_(&l, "  WINDOWS 2-7:");
        for (int w = 2; w <= 7; w++) { const int b = which(w); s_(&l, " "); d_(&l, b); moved += b == 10 + w; }
        s_(&l, moved == 6 ? " OK" : " (12-17?)");
        line(moved == 6 ? C_GREEN : C_YELLOW, l.b);
        for (int w = 2; w <= 7; w++) bank(w, w, 1);
        uint32_t wrong = 0;
        for (int b = 1; b < 32; b++)
        {
            z_(&l); s_(&l, "  READING BANK "); d_(&l, b); s_(&l, " OF 31..."); step(l.b);
            bank(1, b, 1);
            if (check_window(1, seed_of(b))) wrong |= 1u << b;
        }
        z_(&l);
        if (!wrong) { s_(&l, "  BANKS 1-31: ALL RIGHT, 16 MB (3 CPUS)"); line(C_GREEN, l.b); }
        else
        {
            s_(&l, "  WRONG BANKS:");
            for (int b = 1; b < 32; b++) if (wrong >> b & 1) { if (l.n > 36) { line(C_RED, l.b); z_(&l); s_(&l, "   "); } s_(&l, " "); d_(&l, b); }
            line(C_RED, l.b);
        }
        bank(1, 33, 1); const int m = which(1);
        z_(&l); s_(&l, "  BANK 33 SHOWS "); if (m) { s_(&l, "BANK "); d_(&l, m); } else { s_(&l, "SOMETHING ELSE: "); h_(&l, *(volatile uint16_t *)0x22080000, 4); }
        line(C_WHITE, l.b);
        bank(1, 1, 1);
    }
}

/* marks on the odd bytes: B L, the count, the place's number, the count turned over */
static void t_save(void)
{
    static const uint32_t offs[4] = { 0x0000, 0x3FFA, 0x7FF0, 0xFFF0 };
    uint32_t cnt[4];
    Ln l;
    step("2 SAVE RAM...");
    rd(0x200000, 0); const int rom0 = W[0] == pat(4, 0) && W[1] == pat(4, 1);
    rd(0x200000, 1); const int rom1 = W[0] == pat(4, 0) && W[1] == pat(4, 1);
    z_(&l); s_(&l, "2 SAVE RAM, A130F1 = 0: "); s_(&l, rom0 ? "ROM" : "NOT ROM"); s_(&l, ", 1: "); s_(&l, rom1 ? "ROM" : "RAM?");
    line(rom0 && !rom1 ? C_GREEN : C_YELLOW, l.b);
    for (int k = 0; k < 4; k++)                                 /* all of them read before the first is written */
    {
        rd(0x200000 + offs[k] * 2, 1);
        uint8_t b[6]; for (int i = 0; i < 6; i++) b[i] = (uint8_t)W[i];
        const int marked = b[0] == 'B' && b[1] == 'L' && b[4] == k && b[5] == (uint8_t)~b[3];
        cnt[k] = marked ? ((uint32_t)b[2] << 8 | b[3]) : 0;
        z_(&l); s_(&l, "  @"); h_(&l, offs[k], 4); s_(&l, " "); for (int i = 0; i < 6; i++) h_(&l, b[i], 2);
        if (marked) { s_(&l, " RUNS "); d_(&l, cnt[k]); } else s_(&l, " NO MARK");
        line(marked ? C_GREEN : C_YELLOW, l.b);
    }
    for (int k = 0; k < 4; k++)
    {
        const uint32_t n = cnt[k] + 1;
        const uint8_t want[6] = { 'B', 'L', (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)k, (uint8_t)~n };
        for (int i = 0; i < 6; i++) wr(0x200000 + (offs[k] + (uint32_t)i) * 2, 1, (uint16_t)(want[i] << 8 | want[i]));
    }
    int right = 0;
    z_(&l); s_(&l, "  WRITTEN, READ BACK:");
    for (int k = 0; k < 4; k++)
    {
        rd(0x200000 + offs[k] * 2, 1);
        const int ok = (uint8_t)W[0] == 'B' && (uint8_t)W[1] == 'L' && (uint8_t)W[3] == (uint8_t)(cnt[k] + 1) && (uint8_t)W[4] == k;
        s_(&l, ok ? " OK" : " --"); right += ok;
    }
    line(right >= 3 ? C_GREEN : C_RED, l.b);
    wr(0x200200, 1, 0xA53C); rd(0x200200, 1);
    z_(&l); s_(&l, "  WROTE A53C, READS "); h_(&l, W[0], 4);
    s_(&l, W[0] == 0xA53C ? ": BOTH BYTES" : (uint8_t)W[0] == 0x3C ? ": ODD BYTES" : W[0] >> 8 == 0xA5 ? ": EVEN BYTES" : ": NEITHER");
    line(C_WHITE, l.b);
}

static void t_flash(void)
{
    Ln l;
    int f1, ok = 0;
    step("3 ASKING THE FLASH CHIP...");
    for (f1 = 0; f1 < 2 && !ok; f1++)                           /* plain, then with the save RAM's switch on */
    {
        md((uint16_t)(0x1000 | f1), 0, 0, 0); got();
        ok = W[0] != pat(1, 0) || W[1] != pat(1, 1);
        if (ok) break;
    }
    if (!ok) { line(C_YELLOW, "3 FLASH: NO ANSWER, IT READS AS THE ROM"); return; }
    const uint16_t maker = W[0], dev = W[1], back = w14;
    md((uint16_t)(0x1000 | f1), 0x0E, 0, 0); got();
    z_(&l); s_(&l, "3 FLASH ID "); h_(&l, maker, 4); s_(&l, " "); h_(&l, dev, 4); s_(&l, " "); h_(&l, W[0], 4); s_(&l, " "); h_(&l, W[1], 4);
    s_(&l, f1 ? " (F1=1)" : "");
    line(C_GREEN, l.b);
    line(back && w14 ? C_GREEN : C_RED, back && w14 ? "  RESET: IT READS AS THE ROM AGAIN" : "  RESET: IT DOES NOT READ AS BEFORE");
    md((uint16_t)(0x1010 | f1), 0x10, 0, 0); got();
    if ((uint8_t)W[0] != 'Q' || (uint8_t)W[1] != 'R' || (uint8_t)W[2] != 'Y')
    {
        z_(&l); s_(&l, "  CFI: NO, "); for (int i = 0; i < 3; i++) { h_(&l, W[i], 4); s_(&l, " "); }
        line(C_YELLOW, l.b); return;
    }
    const uint16_t set = (uint16_t)((W[4] & 0xFF) << 8 | (W[3] & 0xFF));
    md((uint16_t)(0x1010 | f1), 0x27, 0, 0); got();
    const int sz = W[0] & 0xFF, buf = W[3] & 0xFF, regs = W[5] & 0xFF;
    z_(&l); s_(&l, "  CFI: SET "); h_(&l, set, 4); s_(&l, ", "); if (sz >= 20 && sz < 32) { d_(&l, 1u << (sz - 20)); s_(&l, " MB, "); } else { s_(&l, "SIZE "); d_(&l, sz); s_(&l, ", "); }
    s_(&l, "BUFFER "); if (buf < 12) d_(&l, buf ? 1u << buf : 0); else s_(&l, "?"); s_(&l, " B");
    line(C_WHITE, l.b);
    for (int r = 0; r < regs && r < 3; r++)
    {
        md((uint16_t)(0x1010 | f1), (uint16_t)(0x2D + 4 * r), 0, 0); got();
        z_(&l); s_(&l, "  "); d_(&l, ((W[1] & 0xFFu) << 8 | (W[0] & 0xFF)) + 1); s_(&l, " BLOCKS OF "); d_(&l, ((W[3] & 0xFFu) << 8 | (W[2] & 0xFF)) / 4); s_(&l, " KB");
        line(C_WHITE, l.b);
    }
}

int main(void)
{
    open_screen("GENESIS BLASTER PROBE      RUN ");
    t_banks();
    t_save();
    t_flash();
    step("4 THE ROM AFTERWARDS...");
    int bad = 0;
    for (int w = 1; w <= 7; w++) if (check_sh2(w, seed_of(w)) && !bad) bad = w;
    Ln l; z_(&l); s_(&l, "4 THE ROM AFTERWARDS: "); if (!bad) s_(&l, "RIGHT"); else { s_(&l, "BANK "); d_(&l, bad); s_(&l, " WRONG"); }
    line(bad ? C_RED : C_GREEN, l.b);
    put(PG - 1, C_YELLOW, "DONE - FILM THIS SCREEN");
    show_page(0);
    for (;;) { }
    return 0;
}

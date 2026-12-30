/* protest2 - two questions to a Mega EverDrive PRO  (29 Dec 2026; the stock core, 32X attached, no disc)
 * 1. Does it tell a game which file it was started from, and which firmware is it?
 * CMD_ROM_PATH (0x31) gave no answer in December 2026's probes on one PRO; krikzz's sample says it "require firmware v24.xxxx or
 * newer", and the probes had not noted the firmware.
 * 2. Can a game run on while the sdcard is read into the cart?  The cart's 16 MB are two chips, and by krikzz's RTL (dma.sv:
 *    req_rom0, req_rom1) the MCU's copy takes only the one it writes to; his SSF-FS counts on that on a Genesis.  Here an SH2 reads
 *    bank 1 (the first chip) while the MCU copies into bank 16 (the second), and for comparison into bank 8 (the first).
 *    December's probe (edsd, tests 6) only copied into the first chip: every word the SH2 read was wrong.
 * It reads /PROWRITE/PWDATA.BIN, the write test's file; nothing is written to the sdcard. */
#include "frame.h"

static uint8_t B[132];
static void bytes(void)
{
    for (int k = 0; k < 11; k++)
    {
        md((uint16_t)(0x1620 | k), 0, 0, 0);
        for (int i = 0; i < 6; i++) { const uint16_t w = COMM_W(2 + 2 * i); B[k * 12 + i * 2] = (uint8_t)(w >> 8); B[k * 12 + i * 2 + 1] = (uint8_t)w; }
    }
}
static uint16_t fseed(int b) { return (uint16_t)(0xD5A0 ^ ((b * 0x1F3D) & 0xFFFF)); }     /* PWDATA.BIN's first 2 MB */
/* 512 KB x 4 of the file into banks b..b+3 while the slave reads bank 1.  Two lines */
static void lend(int b, const char *what)
{
    Ln l;
    uint32_t ms = 0, sh = 0;
    uint16_t r, over = 0;
    step(what);
    md(0x0601, 1, 0, 0);
    COMM_W(14) = 0;
    JOB->window = 1; JOB->seed = seed_of(1); JOB->stop = 0; JOB->bad = 0; JOB->loops = 0; JOB->go = 4;
    md(0x0F00, 1, 0, 0);
    r = COMM_W(2);
    for (int k = 0; k < 4 && !r; k++)
    {
        md(0x1630, 4, (uint32_t)(b + k) * 0x80000u, 128);
        r = COMM_W(2); ms += COMM_W(4); sh += COMM_W(8); if (!COMM_W(6)) over++;
    }
    JOB->stop = 1;
    uint32_t n = 0;
    while (JOB->go != 2 && ++n < 20000000u) { }
    const uint32_t bad = JOB->bad, reads = JOB->loops;
    JOB->go = 0;
    md(0x1000, 0, 0, 0);
    int wrong = 0;
    if (!r) for (int k = 0; k < 4; k++) { md(0x0601, (uint16_t)(b + k), 0, 0); if (check_window(1, fseed(k))) wrong++; }
    md(0x0601, 1, 0, 0);
    z_(&l); s_(&l, what); 
    if (r) { s_(&l, "ERR "); h_(&l, r, 4); if (r == 4) s_(&l, " (NO PROWRITE)"); line(C_RED, l.b); return; }
    s_(&l, "2 MB "); d_(&l, ms); s_(&l, " MS "); s_(&l, wrong ? "BAD" : "RIGHT"); if (over) { s_(&l, " -"); d_(&l, over); }
    line(wrong ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  SH2 MEANWHILE "); d_(&l, bad); s_(&l, " BAD / "); d_(&l, reads); s_(&l, ", "); d_(&l, sh); s_(&l, " MS");
    line(bad ? C_YELLOW : C_GREEN, l.b);
}
static uint16_t w16(int o) { return (uint16_t)(B[o] << 8 | B[o + 1]); }

int main(void)
{
    Ln l;
    int answered = 0;
    open_screen("EVERDRIVE PRO, TEST 2      RUN ");
    md(0x0600, 0x8000, 0, 0);
    step("1 MCU...");
    md(0x0D00, 0, 0, 0);
    {
        const uint16_t r = COMM_W(2), a = COMM_W(4), b = COMM_W(6), d = COMM_W(8), sys = COMM_W(10);
        z_(&l); s_(&l, "1 MCU "); h_(&l, a, 4); s_(&l, " "); h_(&l, b, 4); s_(&l, " SYS "); h_(&l, sys, 4); s_(&l, d ? " CARD " : " CARD OK"); if (d) h_(&l, d, 4);
        line(r ? C_RED : C_GREEN, l.b);
        if (r) { line(C_RED, "  NO MCU: NOT A PRO?"); goto end; }
    }
    step("2 FIRMWARE...");
    md(0x1603, 0, 0, 0);
    {
        const uint16_t n = COMM_W(6);
        bytes();
        z_(&l); s_(&l, "2 FIRMWARE: ");
        if (n != 64) { s_(&l, "ONLY "); d_(&l, n); s_(&l, " BYTES CAME"); line(C_YELLOW, l.b); }
        else { s_(&l, "VERSION "); h_(&l, w16(44), 4); line(C_GREEN, l.b); }
        if (n >= 52)
        {
            const uint16_t d = w16(40), t = w16(42), ad = w16(36);
            z_(&l); s_(&l, "  DATE "); h_(&l, d, 4); s_(&l, " TIME "); h_(&l, t, 4); s_(&l, " = "); d_(&l, (d >> 9) + 1980); s_(&l, "-"); d_(&l, (d >> 5) & 15); s_(&l, "-"); d_(&l, d & 31);
            line(C_WHITE, l.b);
            z_(&l); s_(&l, "  HARDWARE "); h_(&l, w16(46), 4); s_(&l, " BOOT "); h_(&l, w16(48), 4); s_(&l, " ID "); h_(&l, B[50], 2); s_(&l, " MADE "); h_(&l, ad, 4);
            line(C_WHITE, l.b);
        }
    }
    step("3 STATUS2...");
    md(0x1604, 0, 0, 0);
    {
        const uint16_t n = COMM_W(6);
        bytes();
        z_(&l); s_(&l, "3 STATUS2 (FIRMWARE 24 ON): ");
        if (n == 4) { h_(&l, w16(0), 4); s_(&l, " "); h_(&l, w16(2), 4); } else { s_(&l, "NO, "); d_(&l, n); s_(&l, " BYTES"); }
        line(n == 4 ? C_GREEN : C_YELLOW, l.b);
    }
    for (int k = 0; k < 3; k++)
    {
        static const char *const nm[3] = { "4 ROM PATH, ", "5 AGAIN, ", "6 WITHOUT ITS TYPE BYTE, " };
        z_(&l); s_(&l, nm[k]); s_(&l, "ASKED..."); step(l.b);
        md((uint16_t)(k == 2 ? 0x1611 : 0x1610), 0, 0, 0);
        const uint16_t r = COMM_W(2), ms = COMM_W(4), n = COMM_W(6), st = COMM_W(8);
        z_(&l); s_(&l, nm[k]);
        if (n == 0xFFFF) { s_(&l, "NO ANSWER"); line(C_RED, l.b); z_(&l); s_(&l, "  IN "); d_(&l, ms); s_(&l, " MS, STATUS AFTER "); h_(&l, st, 4); line(C_GREY, l.b); continue; }
        s_(&l, "LENGTH "); d_(&l, n); s_(&l, ", STATUS "); h_(&l, st, 4);
        line(r ? C_RED : C_GREEN, l.b);
        bytes();
        for (int o = 0; o < 108 && o < n; o += 36)
        {
            z_(&l); s_(&l, "  ");
            for (int i = o; i < o + 36 && i < n && i < 128; i++) { char c[2] = { (char)(B[i] >= 32 && B[i] < 127 ? B[i] : '?'), 0 }; s_(&l, c); }
            line(C_WHITE, l.b);
        }
        if (!r) answered = 1;
        if (!r && k == 1) break;
    }
    line(answered ? C_GREEN : C_RED, answered ? "  ROM PATH WORKS" : "  ROM PATH DOES NOT WORK HERE");
    lend(16, "7 LOAD, CHIP 2: ");
    lend(8, "8 LOAD, CHIP 1: ");
end:
    put(PG - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show_page(0);
    for (;;) { }
    return 0;
}

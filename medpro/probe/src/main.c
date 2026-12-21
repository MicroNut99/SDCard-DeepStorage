/* edsd - can a 32X game read the Mega EverDrive PRO's SD card?  (16 Dec 2026)
 *
 * The questions of manuals/MegaEverDrivePro_SDCARD.md section 4.4, asked on the console in one run (no disc):
 *   1 REGISTERS  does krikzz's register block at 0xA130D0 answer the 68000 with the 32X on - with RV = 0, RV = 1?
 *                SYSSTAT read four times (0x55Ax, the strobe bit 3 toggling each read), FIFOSTAT, TIMER (1 ms) across
 *                a few vblanks
 *   2 MCU        does the MCU answer its status command (0xA5xx), is the card mounted, the ROM's path
 *   3 FILE       EDSDDATA.BIN (tools/make_data.py: 2 MB, a known pattern) in the ROM's folder or /EDSD/
 *   4 BULK       the file, 512 KB at a time, by the MCU straight into the cart's PSRAM (CMD_F_FRD_MEM, FCI address
 *                bank x 0x80000) into banks 4-7 while the 68000 waits in work RAM and both SH2s wait in SDRAM:
 *                the time, and the data checked by the 68000 and both SH2s; if it is not there, where it landed,
 *                and whether the write bit W was needed
 *   5 FIFO       256 KB through the FIFO into the 68000's RAM, 512 bytes a block (CMD_F_FRD), RV = 1 only inside a
 *                block: the time; then 64 KB checked
 *   6 SHARED     the bulk copy again (banks 8-11), but every 64 waits the 68000 lends the cart to the slave SH2
 *                (RV = 0), which reads bank 1 (the ROM's second 512 KB, a known pattern) until told to stop:
 *                does the copy survive, are the slave's reads right while the MCU writes the PSRAM?
 *   7 RV0 WAIT   only if test 1 found the registers readable with RV = 0: the copy (banks 12-15) with the 68000
 *                polling at RV = 0 and the slave reading the cart the whole time
 * Every step is drawn on the screen before it runs, so if the console stops, the photograph says where.
 *
 * The SH2 rules kept here (seen on the console in an earlier cart core): with RV = 1 the SH2s' cart reads are garbage, so while the
 * 68000 runs a command both SH2s wait in SDRAM code (.data) with interrupts off - the master in md(), the slave in
 * its loop.  Cart reads by an SH2 happen only when the 68000 is idle (RV = 0), or in test 6's lent windows.
 */
#include <stdint.h>
#include "32x.h"
#include "font8x8.h"

#ifndef PACK_NONCE
#error "PACK_NONCE must be the number tools/pad_markers.py was given (edsd/build.sh does both)"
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
static uint16_t fseed(int block) { return (uint16_t)(0xD5A0 ^ ((block * 0x1F3D) & 0xFFFF)); } /* EDSDDATA.BIN */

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
    uint32_t k = 0;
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
        if (JOB->armed && COMM_W(14) == 0x474F)    /* 'GO': the 68000 lends the cart (RV = 0) */
        {
            const volatile uint16_t *w = (const volatile uint16_t *)0x22080000u;     /* window 1 = bank 1 */
            const uint16_t seed = (uint16_t)JOB->seed;
            uint32_t reads = JOB->reads, rbad = JOB->rbad;
            COMM_W(12) = 0x5244;                    /* 'RD' */
            while (COMM_W(14) == 0x474F)
            {
                for (int j = 0; j < 16; j++, k = (k + 1) & (WORDS - 1))
                {
                    const uint16_t v = w[k];
                    if (v != (uint16_t)((k & 0xFFFF) ^ (((k >> 16) & 3) << 12) ^ seed))
                    {
                        if (!rbad) { JOB->rfirst = k * 2; JOB->rgot = v; }
                        rbad++;
                    }
                }
                reads += 16;
            }
            JOB->reads = reads; JOB->rbad = rbad; JOB->windows = JOB->windows + 1;
            COMM_W(12) = 0x4F4B;                    /* 'OK': no more reads */
            while (COMM_W(14) == 0x5354) { }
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

static int row = 2;                 /* (rows past NL - 2 are dropped: NL - 1 is DONE's) */
static int stopped;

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

static int sys_ok(uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{   /* 0x55Ax and the strobe (bit 3) different in each pair of reads */
    if (((a & 0xFFF0) != 0x55A0) || ((b & 0xFFF0) != 0x55A0) || ((c & 0xFFF0) != 0x55A0) || ((d & 0xFFF0) != 0x55A0)) return 0;
    return ((a ^ b) & 8) && ((b ^ c) & 8) && ((c ^ d) & 8);
}

/* both SH2s and the 68000 check a bank against a seed (window 1 = the bank).  0 = all right */
static uint32_t chk_bad68, chk_badsh2;
static int check_bank(int bank, uint16_t seed)
{
    static uint32_t seq;
    md(0x0601, (uint16_t)bank, 0, 0);
    md(0x0801, seed, 0, 0);
    const uint32_t bad68 = COMM_L(8);
    JOB->window = 1; JOB->seed = seed; JOB->seq = ++seq; JOB->go = 1;
    uint32_t badm, firstm, gotm;
    verify_range(1, seed, 0, WORDS / 2, &badm, &firstm, &gotm);
    uint32_t t0 = gTicks;
    while (JOB->go != 2 && gTicks - t0 < 600) { }
    const uint32_t bads = (JOB->go == 2 && JOB->done_seq == seq) ? JOB->bad : 0xFFFFFFFFu;
    JOB->go = 0;
    chk_bad68 = bad68; chk_badsh2 = badm + (bads == 0xFFFFFFFFu ? 0 : bads);
    return bad68 != 0 || badm != 0 || bads != 0;
}

/* which file block's pattern is at the start of bank b? -1 none */
static int landed(int bank)
{
    md(0x0601, (uint16_t)bank, 0, 0);
    const volatile uint16_t *w = (const volatile uint16_t *)0x22080000u;
    const uint16_t w0 = w[0], w1 = w[1];
    if ((uint16_t)(w0 ^ w1) != 1) return -1;
    for (int k = 0; k < 4; k++) if (fseed(k) == w0) return k;
    return -1;
}

static uint32_t kbps(uint32_t kb, uint32_t ms) { return ms ? (kb * 1000u) / ms : 0; }

/* the 2 MB into banks first..first+3, 512 KB a command; f = the 68000's flags.  Returns ms (0 = failed) */
static uint16_t bulk_err;
static uint32_t bulk_waits, bulk_lent;
static uint32_t bulk(int first, uint16_t f)
{
    uint32_t ms = 0;
    bulk_err = 0; bulk_waits = 0; bulk_lent = 0;
    for (int k = 0; k < 4; k++)
    {
        md((uint16_t)(0x0E00 | f), (uint16_t)(k * 8), (uint32_t)(first + k) * 0x80000u, 128);
        const uint16_t st = (uint16_t)COMM_W(2), t0 = (uint16_t)COMM_W(4), t1 = (uint16_t)COMM_W(6);
        bulk_waits += COMM_L(8); bulk_lent += (uint16_t)COMM_W(12);
        if (st) { bulk_err = st; return 0; }
        ms += (uint16_t)(t1 - t0);
    }
    return ms ? ms : 1;
}

static int check4(int first, int *bad_at)
{
    *bad_at = -1;
    uint32_t b68 = 0, bsh = 0;
    for (int k = 0; k < 4; k++)
    {
        if (check_bank(first + k, fseed(k)) && *bad_at < 0) *bad_at = first + k;
        b68 += chk_bad68; bsh += chk_badsh2;
    }
    chk_bad68 = b68; chk_badsh2 = bsh;
    return *bad_at >= 0;
}

static void line_ok(const char *what, int bad)
{
    Ln l; z_(&l); s_(&l, "  "); s_(&l, what); s_(&l, bad ? " WRONG 68K " : " RIGHT (68K + 2 SH2)");
    if (bad) { d_(&l, chk_bad68); s_(&l, " SH2 "); d_(&l, chk_badsh2); }
    put(row++, bad ? C_RED : C_GREEN, l.b);
}

int main(void)
{
    MARS_VDP_DISPMODE = MARS_224_LINES | MARS_VDP_MODE_256;
    palette();
    for (int i = 0; i < 2; i++) { line_table(); clear(); flip(); }
    const int ntsc = (MARS_VDP_DISPMODE & MARS_NTSC_FORMAT) != 0;
    {
        Ln l; z_(&l); s_(&l, "EVERDRIVE PRO SD CARD PROBE  RUN "); h_(&l, PACK_NONCE, 4);
        put(0, C_YELLOW, l.b);
    }
    JOB->armed = 0; COMM_W(14) = 0; COMM_W(12) = 0;
    put(row, C_CYAN, "1 REGISTERS..."); show();

    md(0x0600, 0x8000, 0, 0);                       /* CTRL0: P only, W off - as a launcher runs (edpack) */
    md(0x0601, 1, 0, 0);                            /* window 1 = bank 1 */

    /* 1: the registers with RV = 0 and RV = 1, twice, some vblanks apart */
    uint16_t R[2][2][6];
    uint32_t vb0 = 0, vb1 = 0;
    for (int pass = 0; pass < 2; pass++)
    {
        if (pass) { uint32_t t = gTicks; while (gTicks - t < 12) { } }
        for (int rv = 0; rv < 2; rv++)
        {
            md((uint16_t)(0x0900 | rv), 0, 0, 0);
            for (int i = 0; i < 6; i++) R[pass][rv][i] = (uint16_t)COMM_W(2 + 2 * i);
        }
        if (!pass) vb0 = gTicks; else vb1 = gTicks;
    }
    int regs_ok[2];
    for (int rv = 0; rv < 2; rv++)
    {
        regs_ok[rv] = sys_ok(R[0][rv][0], R[0][rv][1], R[0][rv][2], R[0][rv][3]);
        Ln l; z_(&l); s_(&l, rv ? "  RV1 SYS " : "1 RV0 SYS ");
        for (int i = 0; i < 4; i++) { h_(&l, R[0][rv][i], 4); s_(&l, " "); }
        s_(&l, "F "); h_(&l, R[0][rv][4], 4);
        put(row++, regs_ok[rv] ? C_GREEN : C_RED, l.b);
        z_(&l); s_(&l, "  TIMER "); h_(&l, R[0][rv][5], 4); s_(&l, "-"); h_(&l, R[1][rv][5], 4);
        s_(&l, " = "); d_(&l, (uint16_t)(R[1][rv][5] - R[0][rv][5])); s_(&l, " MS / "); d_(&l, vb1 - vb0);
        s_(&l, ntsc ? " VBL 60HZ" : " VBL 50HZ");
        put(row++, C_GREY, l.b);
    }

    /* 2: the MCU */
    put(row, C_CYAN, "2 MCU..."); show();
    md(0x0A00, 0, 0, 0);
    const uint16_t raw = (uint16_t)COMM_W(2), st1 = (uint16_t)COMM_W(4), dl = (uint16_t)COMM_W(6), di = (uint16_t)COMM_W(8);
    const uint16_t fl = (uint16_t)COMM_W(10), st2 = (uint16_t)COMM_W(12);
    /* V3: the console (5D16, 5D17) answered A505 then A505: the MCU is there.  STATUS's low byte is the result of the
     * LAST command (krikzz's ed_check_status after a command) - here one the EverDrive's menu sent before the probe
     * started, not ours.  So the MCU answers when the high byte is A5 (or 5A); st1 / st2 do not matter here. */
    (void)st1;
    const int st = ((raw >> 8) == 0xA5 || (raw >> 8) == 0x5A || (st2 >> 8) == 0xA5 || (st2 >> 8) == 0x5A) ? 0 : 1;
    {
        Ln l; z_(&l); s_(&l, "2 MCU STATUS "); h_(&l, raw, 4); s_(&l, " THEN "); h_(&l, st2, 4);
        s_(&l, " DIR "); h_(&l, dl, 4);
        if (dl && dl != 0xFFFF) { s_(&l, " INIT "); h_(&l, di, 4); }
        put(row++, st == 0 ? C_GREEN : C_RED, l.b);
        z_(&l); s_(&l, "  FLUSHED BEFORE "); d_(&l, fl >> 8); s_(&l, " AFTER "); d_(&l, fl & 0xFF); s_(&l, " BYTES");
        put(row++, C_GREY, l.b);
    }
    if (st != 0)
    {
        put(row++, C_RED, (raw == 0xFFFF && st2 == 0xFFFF) ? "  THE MCU DOES NOT ANSWER" : "  THE MCU'S STATUS IS NOT A5XX");
        stopped = 1;
    }
    else
    {
        md(0x0B00, 0, 0, 0);
        const uint16_t pl = (uint16_t)COMM_W(2), ps = (uint16_t)COMM_W(4), pf = (uint16_t)COMM_W(6);
        /* 3: the file */
        put(row, C_CYAN, "3 FILE..."); show();
        md(0x0C00, 0, 0, 0);
        const uint16_t which = (uint16_t)COMM_W(2), fr = (uint16_t)COMM_W(4);
        const uint32_t size = COMM_L(8);
        Ln l; z_(&l); s_(&l, "3 ROM PATH "); s_(&l, ps == 0 ? "OK" : "NOT GIVEN "); if (ps) h_(&l, ps, 3);
        if (pl < 0xFFFE) { s_(&l, " LEN "); d_(&l, pl); } else { s_(&l, " LEN "); h_(&l, pl, 4); }
        if (pf) { s_(&l, " LEFT "); d_(&l, pf); }
        put(row++, ps == 0 ? C_GREEN : C_YELLOW, l.b);
        if (!which)
        {
            z_(&l); s_(&l, "  EDSDDATA.BIN NOT FOUND ("); h_(&l, fr, 2); s_(&l, ")");
            put(row++, C_RED, l.b);
            put(row++, C_YELLOW, "  LOOKED IN THE ROM'S FOLDER, /EDSD/, /");
            stopped = 1;
        }
        else
        {
            char p[44]; int n = 0;
            for (int part = 0; part < 4 && n < 39; part++)
            {
                md((uint16_t)(0x0D00 | part), 0, 0, 0);
                for (int i = 0; i < 6 && n < 39; i++)
                {
                    const uint16_t w = (uint16_t)COMM_W(2 + 2 * i);
                    if (!(w >> 8)) { part = 9; break; } p[n++] = (char)(w >> 8);
                    if (!(w & 0xFF)) { part = 9; break; } p[n++] = (char)w;
                }
            }
            p[n] = 0;
            z_(&l); s_(&l, "  "); s_(&l, p); put(row++, C_WHITE, l.b);
            z_(&l); s_(&l, "  SIZE "); d_(&l, size); s_(&l, size == 0x200000 ? " OK" : " (WANT 2097152)");
            put(row++, size == 0x200000 ? C_GREEN : C_RED, l.b);
            if (size < 0x200000) stopped = 1;
        }
    }

    if (!stopped)
    {
        /* 4: bulk, the MCU into the PSRAM - its end is seen by SYSSTAT's strobe, so only if test 1 found it */
        uint32_t ms = 0;
        Ln l; z_(&l);
        if (!regs_ok[1]) put(row++, C_RED, "4 SKIPPED: SYSSTAT HAS NO STROBE AT RV1");
        else {
        put(row, C_CYAN, "4 BULK 2 MB TO BANKS 4-7..."); show();
        ms = bulk(4, 0);
        if (!ms) { s_(&l, "4 BULK FAILED "); h_(&l, bulk_err, 4); s_(&l, " WAITS "); d_(&l, bulk_waits); put(row++, C_RED, l.b); }
        else
        {
            s_(&l, "4 BULK 2048 KB "); d_(&l, ms); s_(&l, " MS = "); d_(&l, kbps(2048, ms)); s_(&l, " KB/S");
            put(row++, C_GREEN, l.b);
            int bad_at, w_needed = 0;
            const int bad = check4(4, &bad_at);
            line_ok("DATA", bad);
            if (bad)
            {   /* where did it go?  then: is W needed? */
                z_(&l); s_(&l, "  BANK "); d_(&l, bad_at); s_(&l, ": ");
                int found = -1;
                for (int b = 1; b <= 27 && found < 0; b++) if (landed(b) == 0) found = b;
                if (found >= 0) { s_(&l, "BLOCK 0 IS AT BANK "); d_(&l, found); }
                else s_(&l, "BLOCK 0 IN NO BANK");
                put(row++, C_YELLOW, l.b);
                put(row, C_CYAN, "  AGAIN WITH W ON..."); show();
                md(0x0600, 0xA000, 0, 0);
                ms = bulk(4, 0);
                md(0x0600, 0x8000, 0, 0);
                if (ms && !check4(4, &bad_at)) w_needed = 1;
                put(row++, w_needed ? C_YELLOW : C_RED, w_needed ? "  WITH W ON (CTRL0 A000): RIGHT" : "  WITH W ON: STILL WRONG");
            }
        }
        }
        show();

        /* 5: the FIFO into the 68000's RAM */
        put(row, C_CYAN, "5 FIFO 256 KB..."); show();
        md(0x0F00, 0, 0x40000, 0);
        {
            const uint16_t fst = (uint16_t)COMM_W(2), t0 = (uint16_t)COMM_W(4), t1 = (uint16_t)COMM_W(6);
            const uint32_t fb = COMM_L(8);
            const uint32_t fms = (uint16_t)(t1 - t0);
            z_(&l);
            if (fst) { s_(&l, "5 FIFO FAILED "); h_(&l, fst, 4); put(row++, C_RED, l.b); }
            else
            {
                s_(&l, "5 FIFO 256 KB "); d_(&l, fms); s_(&l, " MS = "); d_(&l, kbps(256, fms)); s_(&l, " KB/S");
                put(row++, C_GREEN, l.b);
                z_(&l); s_(&l, "  64 KB CHECKED: "); if (fb) { d_(&l, fb); s_(&l, " BYTES WRONG"); } else s_(&l, "RIGHT");
                put(row++, fb ? C_RED : C_GREEN, l.b);
            }
        }

        /* 6: bulk with the cart lent to the slave */
        if (!regs_ok[1]) put(row++, C_RED, "6, 7 SKIPPED: NO STROBE");
        else {
        /* V4: the control - the slave reads bank 1 in the same lent windows with no copy running */
        put(row, C_CYAN, "6 SLAVE ALONE..."); show();
        md(0x0601, 1, 0, 0);                        /* window 1 = bank 1: what the slave reads */
        JOB->seed = seed_of(1); JOB->reads = 0; JOB->rbad = 0; JOB->windows = 0; JOB->armed = 1;
        md(0x1100, 0, 0, 192);
        JOB->armed = 0;
        z_(&l); s_(&l, "6 SLAVE ALONE: READS "); d_(&l, JOB->reads); s_(&l, " WRONG "); d_(&l, JOB->rbad);
        put(row++, JOB->rbad ? C_RED : C_GREEN, l.b);
        if (JOB->rbad) { z_(&l); s_(&l, "  FIRST @"); h_(&l, JOB->rfirst, 5); s_(&l, " = "); h_(&l, JOB->rgot, 4); put(row++, C_RED, l.b); }
        put(row, C_CYAN, "6 BULK, SLAVE READS BETWEEN..."); show();
        JOB->seed = seed_of(1); JOB->reads = 0; JOB->rbad = 0; JOB->windows = 0; JOB->armed = 1;
        ms = bulk(8, 1);
        JOB->armed = 0;
        z_(&l);
        if (!ms) { s_(&l, "6 FAILED "); h_(&l, bulk_err, 4); put(row++, C_RED, l.b); }
        else { s_(&l, "6 BULK "); d_(&l, ms); s_(&l, " MS, LENT "); d_(&l, bulk_lent); s_(&l, " TIMES"); put(row++, C_GREEN, l.b); }
        z_(&l); s_(&l, "  SLAVE READS "); d_(&l, JOB->reads); s_(&l, " WRONG "); d_(&l, JOB->rbad);
        put(row++, JOB->rbad ? C_RED : C_GREEN, l.b);
        if (JOB->rbad) { z_(&l); s_(&l, "  FIRST @"); h_(&l, JOB->rfirst, 5); s_(&l, " = "); h_(&l, JOB->rgot, 4); put(row++, C_RED, l.b); }
        if (ms) { int bad_at; line_ok("DATA", check4(8, &bad_at)); }
        show();

        /* 7: the wait at RV = 0, only if the registers read there */
        if (regs_ok[0])
        {
            put(row, C_CYAN, "7 BULK, POLL AT RV0, SLAVE READS..."); show();
            md(0x0601, 1, 0, 0);
            JOB->seed = seed_of(1); JOB->reads = 0; JOB->rbad = 0; JOB->windows = 0; JOB->armed = 1;
            ms = bulk(12, 2);
            JOB->armed = 0;
            z_(&l);
            if (!ms) { s_(&l, "7 FAILED "); h_(&l, bulk_err, 4); put(row++, C_RED, l.b); }
            else { s_(&l, "7 BULK "); d_(&l, ms); s_(&l, " MS = "); d_(&l, kbps(2048, ms)); s_(&l, " KB/S"); put(row++, C_GREEN, l.b); }
            z_(&l); s_(&l, "  SLAVE READS "); d_(&l, JOB->reads); s_(&l, " WRONG "); d_(&l, JOB->rbad);
            put(row++, JOB->rbad ? C_RED : C_GREEN, l.b);
            if (ms) { int bad_at; line_ok("DATA", check4(12, &bad_at)); }
        }
        else put(row++, C_GREY, "7 SKIPPED: NO REGISTERS AT RV0");

        /* V4: one copy of 32 KB and one of 128 KB - what a single command costs (a stage's piece, a stream's chunk) */
        put(row, C_CYAN, "8 ONE COPY..."); show();
        {
            uint32_t m[2]; uint16_t e = 0;
            const uint16_t units[2] = { 8, 32 };
            for (int k = 0; k < 2; k++)
            {
                md(0x0E00, 0, 4u * 0x80000u, units[k]);
                if ((uint16_t)COMM_W(2)) e = (uint16_t)COMM_W(2);
                m[k] = (uint16_t)((uint16_t)COMM_W(6) - (uint16_t)COMM_W(4));
            }
            z_(&l);
            if (e) { s_(&l, "8 FAILED "); h_(&l, e, 4); put(row++, C_RED, l.b); }
            else { s_(&l, "8 ONE COPY: 32 KB "); d_(&l, m[0]); s_(&l, " MS, 128 KB "); d_(&l, m[1]); s_(&l, " MS"); put(row++, C_GREEN, l.b); }
        }
        }
        md(0x1000, 0, 0, 0);
    }
    md(0x0601, 1, 0, 0);
    put(NL - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show();
    for (;;) { }
    return 0;
}

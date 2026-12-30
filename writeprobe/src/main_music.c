/* trmusic1 - a game's music on a Mega EverDrive PRO: can it play on while everything loads, and can the game run on while the music
 * loads?  (29 Dec 2026.  32X attached, no disc; the FPGA sound core of ../rbf/kit7 beside the ROM as mega-pro.rbf.)
 *
 * The core plays TUNE.BIN (8-bit codes, stereo, 44,100 Hz: 88,200 bytes a second) from a ring in the cart's 512 KB SRAM chip,
 * where the cart's MCU copies it from the sdcard piece by piece.  Today both SH2s stand still for each whole copy.  The two
 * 8 MB chips the cart's memory is made of are not in use by such a copy, so:
 *   2  the way of today, for comparison: how long the SH2s stand still, the samples the core had to hold (0 = it never ran dry)
 *   3  the SH2s run on, reading the cart, while the MCU copies: is what they read right?  4: the same with pieces of 16 KB
 *   5  2 MB loaded into the first chip as a level is (32 KB at a time, the SH2s waiting) while the music plays from the ring
 *   6  2 MB into the second chip while the music plays and the SH2s read the first
 * Every copy is checked: the ring and the second chip against the file by the MCU's own sums, the first chip by the 68000 and both SH2s.
 * (V1, run 5E40, had the CPUs read the second chip: with the sound core they cannot - map_doomsfx.sv gives its pins to the core -
 * so its test 6 said DATA BAD whatever was there.) */
#include "frame.h"

#define FX(o)   (*(volatile uint16_t *)(0x22000000u + (o)))
static inline void fxb(int b) { (void)FX(0x3FFC00 + 2 * b); }
#define RP      FX(0x3FFE10)            /* the ring's word the core fetches next, / 4 */
#define HELD    FX(0x3FFE12)            /* the samples it held for an empty queue */

static uint16_t fseed(int b) { return (uint16_t)(0xD5A0 ^ ((b * 0x1F3D) & 0xFFFF)); }     /* LOAD.BIN */

/* a command that leaves COMM12 / COMM14 to the slave */
static uint16_t ask(uint16_t cmd, uint16_t a2, uint32_t a8)
{
    uint32_t n = 0;
    COMM_W(2) = a2; COMM_L(8) = a8;
    COMM_W(0) = cmd;
    while (COMM_W(0) != 0) if (++n > 60000000u) { last_cmd = cmd; md(cmd, 0, 0, 0); }
    return COMM_W(2);
}
static void reader(int on)
{
    if (on)
    {
        COMM_W(14) = 0;
        JOB->window = 1; JOB->seed = seed_of(1); JOB->stop = 0; JOB->bad = 0; JOB->loops = 0; JOB->go = 4;
        COMM_W(14) = 0x474F;
        return;
    }
    JOB->stop = 1;
    COMM_W(14) = 0x5354;
    uint32_t n = 0;
    while (COMM_W(12) != 0x4F4B && JOB->go != 2 && ++n < 4000000u) { }
    COMM_W(14) = 0;
    n = 0;
    while (JOB->go != 2 && ++n < 20000000u) { }
    JOB->go = 0;
}

static uint32_t mbad, mreads, mk;       /* the master's own reads of bank 1 */
static uint32_t fed, used, still, pieces, frames;
static uint16_t rp0, err;

/* the master reads bank 1 for n video frames */
static void play_frames(int n)
{
    const volatile uint16_t *w = (const volatile uint16_t *)0x22080000u;
    const uint16_t seed = seed_of(1);
    int in = (MARS_VDP_FBCTL & MARS_VDP_VBLK) != 0;
    while (n)
    {
        for (int j = 0; j < 32; j++, mk = (mk + 1) & (WORDS - 1))
            if (w[mk] != (uint16_t)((mk & 0xFFFF) ^ (((mk >> 16) & 3) << 12) ^ seed)) mbad++;
        mreads += 32;
        const int v = (MARS_VDP_FBCTL & MARS_VDP_VBLK) != 0;
        if (v && !in) { n--; frames++; }
        in = v;
    }
}
static uint32_t ahead(void)
{
    const uint16_t rp = RP;
    used += (uint32_t)(uint16_t)(rp - rp0) << 3;
    rp0 = rp;
    const uint32_t a = fed - used;
    if (a > 0x80000u) { err = 0xEE05; return 0; }               /* the core went past what the ring holds */
    return a;
}
/* as the game: after its frame a piece, two while less than 256 KB is ahead */
static void feed(int new_way, int kb)
{
    uint32_t a = ahead();
    for (int k = a < 0x40000 ? 2 : 1; k && !err; k--)
    {
        if (a > 0x80000 - 0x8000) return;
        const uint16_t r = ask((uint16_t)(new_way ? 0x1642 : 0x1641), (uint16_t)kb, 0);
        if (r) { err = r; return; }
        const uint32_t n = COMM_W(4);
        still += COMM_W(6); pieces++;
        fed += n; a += n;
        if (new_way && k > 1) play_frames(1);                   /* (the copy just begun first) */
    }
}
static int start(void)
{
    mbad = mreads = mk = used = still = pieces = frames = 0; rp0 = 0; err = 0;
    reader(1);
    err = ask(0x1640, 0, 0x60000);
    fed = 0x60000;
    if (err) return 0;
    fxb(0xD0); fxb(80); fxb(4);
    return 1;
}
static void clear_marks(void) { still = pieces = frames = 0; }

static uint32_t ms1000(void) { return frames ? (still * 3810u) / (frames * 1000u) : 0; }     /* a line 63.56 us, a frame 16.68 ms */

static int verdict_run = 1, verdict_load = 1, crc_said = 1;
static void stream(const char *what, int new_way, int kb)
{
    Ln l;
    step(what);
    int ok = start();
    for (int k = 0; k < 30 && ok && !err; k++) { play_frames(4); feed(new_way, kb); }
    clear_marks();
    for (int k = 0; k < 120 && ok && !err; k++) { play_frames(4); feed(new_way, kb); }        /* 8 seconds */
    const uint16_t held = HELD;
    const uint32_t ms = ms1000();
    fxb(0xE0);
    wait_frames(2);
    uint16_t sum = 0;
    if (ok && !err) { err = ask(0x1646, 0, 0); sum = COMM_W(6); }        /* the ring as it was played from */
    reader(0);
    const uint32_t bad = JOB->bad + mbad, reads = JOB->loops + mreads;
    z_(&l); s_(&l, what);
    if (err) { s_(&l, "ERR "); h_(&l, err, 4); line(C_RED, l.b); if (new_way) verdict_run = 0; return; }
    s_(&l, "HELD "); d_(&l, held); s_(&l, ", SUM "); s_(&l, sum == 1 ? "RIGHT" : sum == 2 ? "WRONG" : "NONE");
    line(held || sum == 2 ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  SH2S STILL "); d_(&l, ms); s_(&l, " MS A SECOND, "); d_(&l, pieces); s_(&l, " PIECES");
    line(C_WHITE, l.b);
    z_(&l); s_(&l, "  SH2S READ "); d_(&l, bad); s_(&l, " BAD / "); d_(&l, reads);
    line(bad ? C_RED : C_GREEN, l.b);
    if (new_way && kb == 8 && (held || bad || sum == 2)) verdict_run = 0;
    if (!sum) crc_said = 0;
}
static int right2mb(int b)
{
    int wrong = 0;
    for (int k = 0; k < 4; k++) { md(0x0601, (uint16_t)(b + k), 0, 0); if (check_window(1, fseed(k))) wrong++; }
    md(0x0601, 1, 0, 0);
    return !wrong;
}
/* 2 MB into the cart while the tune plays, nothing put into the ring meanwhile; then the tune goes on */
static void load(const char *what, int chip2)
{
    Ln l;
    step(what);
    const int ok = start();
    uint32_t ms = 0, ln = 0;
    uint16_t h0, h1;
    for (int k = 0; k < 60 && ok && !err; k++) { play_frames(4); feed(0, 8); }              /* 4 s: the ring full (as today: this test's answer is its own) */
    h0 = HELD;
    if (!err) err = ask(0x1643, 0, 0);
    if (!chip2)
        for (int c = 0; c < 64 && !err; c++) { err = ask(0x1644, (uint16_t)c, 0x400000u + ((uint32_t)c << 15)); ln += COMM_W(6); }
    else
        for (int c = 0; c < 4 && !err; c++) { err = ask(0x1645, (uint16_t)c, 0x800000u + ((uint32_t)c << 19)); ms += COMM_W(4); ln += COMM_W(6); }
    if (!chip2) ms = (ln * 6356u) / 100000u;
    if (!err) err = ask(0x1643, 1, 0);
    const uint32_t left = err ? 0 : ahead();
    for (int k = 0; k < 30 && !err; k++) { play_frames(4); feed(0, 8); }                    /* 2 s more */
    h1 = HELD;
    fxb(0xE0);
    uint16_t sum = 0;
    if (chip2 && !err) { err = ask(0x1647, 0, 0); sum = COMM_W(6); }     /* (the core has that chip: the MCU's word for it) */
    reader(0);
    const uint32_t bad = JOB->bad + mbad, reads = JOB->loops + mreads;
    const int good = !err && (chip2 ? sum == 1 : right2mb(8));
    z_(&l); s_(&l, what);
    if (err) { s_(&l, "ERR "); h_(&l, err, 4); line(C_RED, l.b); verdict_load = 0; return; }
    s_(&l, "HELD "); d_(&l, (uint32_t)(h1 - h0)); s_(&l, good ? ", DATA RIGHT" : ", DATA BAD");
    line(h1 != h0 || !good ? C_RED : C_GREEN, l.b);
    z_(&l); s_(&l, "  2 MB IN "); d_(&l, ms); s_(&l, " MS, MUSIC LEFT "); d_(&l, left >> 10); s_(&l, " KB");
    line(C_WHITE, l.b);
    z_(&l); s_(&l, "  SH2S READ "); d_(&l, bad); s_(&l, " BAD / "); d_(&l, reads);
    line(bad ? C_RED : C_GREEN, l.b);
    if (h1 != h0 || !good || bad) verdict_load = 0;
}

int main(void)
{
    Ln l;
    open_screen("TOMB RAIDER MUSIC TEST 2   RUN ");
    md(0x0600, 0x8000, 0, 0);
    step("1 CART...");
    md(0x0D00, 0, 0, 0);
    {
        const uint16_t r = COMM_W(2), d = COMM_W(8), m = FX(0x3FFE00), kit = FX(0x3FFE02);
        z_(&l); s_(&l, "1 SDCARD "); s_(&l, r ? "NO MCU" : d ? "NONE" : "OK"); s_(&l, ", SOUND CORE ");
        if (m == 0x5346) { s_(&l, "KIT "); d_(&l, kit); } else { s_(&l, "NONE "); h_(&l, m, 4); }
        const int bad = r || d || m != 0x5346 || kit < 7;
        line(bad ? C_RED : C_GREEN, l.b);
        if (m != 0x5346) line(C_RED, "  MEGA-PRO.RBF MUST BE BESIDE THE ROM");
        if (bad) goto end;
        for (int p = 0; p < 2; p++)
        {
            md((uint16_t)(0x0E00 | p), 0, 0, 0);
            if (COMM_W(2)) { line(C_RED, p ? "  NO /TRMUSIC/TUNE.BIN ON THE CARD" : "  NO /TRMUSIC/LOAD.BIN ON THE CARD"); goto end; }
        }
    }
    stream("2 AS TODAY: ", 0, 8);
    stream("3 GAME RUNS ON: ", 1, 8);
    stream("4 SAME, 16 KB: ", 1, 16);
    load("5 LEVEL LOADS: ", 0);
    load("6 SOUNDS LOAD: ", 1);
    row++;
    line(verdict_run ? C_GREEN : C_RED, verdict_run ? "GAME RUNS ON WHILE MUSIC LOADS: YES" : "GAME RUNS ON WHILE MUSIC LOADS: NO");
    line(verdict_load ? C_GREEN : C_RED, verdict_load ? "MUSIC PLAYS ON WHILE LEVELS LOAD: YES" : "MUSIC PLAYS ON WHILE LEVELS LOAD: NO");
end:
    put(PG - 1, C_YELLOW, "DONE - PHOTOGRAPH THIS SCREEN");
    show_page(0);
    for (;;) { }
    return 0;
}

/* probe.c - EverDrive-MD V3 (and its clones): can a program reach the SD card once the cart is in a game mode?
 *
 * Runs as EDMD/MDOS.BIN, which the cart's boot program loads from the SD card into work RAM at every start; nothing in
 * the cart is changed. Everything here runs from work RAM. It writes the cart's registers only, never a flash command,
 * never a sector of the card.
 *
 * The registers (seen in the menu's use of them; 16-bit): 0x80000 picks one, 0x80002 is its data, 0x80006 is not 0
 * while a byte is on its way.
 *   0  the card's SPI data
 *   1  SPI config: bit 0 the card not selected, bit 1 full speed, bit 2 16 bits, bit 3 auto-read
 *   3  which 1 MB of the flash is seen at 0x200000 (menu mode)
 *   4  the mode: 0 the menu; 1 Genesis and 32X, 3 SSF; the menu always adds 8 as it leaves
 *   7  the CPLD's version
 * Modes 2 (Master System) and 4 (CD BIOS) are not tried: they may change the console's bus under the program.
 */
#include <stdint.h>
#include "font8x8.h"
typedef volatile uint16_t vu16;
#define IDX    (*(vu16 *)0x080000)
#define DAT    (*(vu16 *)0x080002)
#define AUX    (*(vu16 *)0x080004)
#define BSY    (*(vu16 *)0x080006)
#define VDPD   (*(vu16 *)0xC00000)
#define VDPC   (*(vu16 *)0xC00004)
#define VDPCL  (*(volatile uint32_t *)0xC00004)
#define VCNT   (*(volatile uint8_t *)0xC00008)

/* ---- the screen: 40 x 28, plane A at 0xC000 ---- */
static int cx, cy;
static uint16_t attr;                       /* 0 white, 0x2000 green, 0x4000 red, 0x6000 yellow */
#define WHITE 0
#define GREEN 0x2000
#define RED   0x4000
#define YELL  0x6000
static void reg(int r, int v) { VDPC = (uint16_t)(0x8000 | r << 8 | v); }
static void vaddr(uint16_t a, int cram)
{
    VDPCL = (uint32_t)((cram ? 0xC000 : 0x4000) | (a & 0x3FFF)) << 16 | (uint32_t)(a >> 14);
}
static void video(void)
{
    static const uint8_t r[] = { 0x04, 0x44, 0x30, 0x00, 0x07, 0x78, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x81, 0x3F, 0x00, 0x02, 0x01, 0x00, 0x00 };
    static const uint16_t col[4] = { 0x0EEE, 0x00E0, 0x000E, 0x00EE };
    int i, y, x;
    if (*(volatile uint8_t *)0xA10001 & 0x0F) *(volatile uint32_t *)0xA14000 = 0x53454741UL;
    for (i = 0; i < 4000 && (VDPC & 2); i++) ;
    for (i = 0; i < 19; i++) reg(i, r[i]);
    vaddr(0, 0);
    for (i = 0; i < 0x8000; i++) VDPD = 0;
    vaddr(0, 1);
    for (i = 0; i < 64; i++) VDPD = (i & 15) == 1 ? col[(i >> 4) & 3] : 0;
    VDPCL = 0x40000010UL;                   /* the vertical scroll */
    for (i = 0; i < 40; i++) VDPD = 0;
    vaddr(32 * 32, 0);
    for (i = 0; i < 96; i++) for (y = 0; y < 8; y++) {
        uint32_t w = 0;
        for (x = 0; x < 8; x++) w = w << 4 | ((font8x8[i][y] >> (7 - x)) & 1);
        VDPD = (uint16_t)(w >> 16); VDPD = (uint16_t)w;
    }
}
static void at(int x, int y) { cx = x; cy = y; }
static void pc(char c)
{
    vaddr((uint16_t)(0xC000 + cy * 128 + cx * 2), 0);
    VDPD = (uint16_t)(attr | (uint8_t)c);
    cx++;
}
static void ps(const char *s) { while (*s) pc(*s++); }
static void ph(uint32_t v, int n) { while (n--) pc("0123456789ABCDEF"[(v >> (n * 4)) & 15]); }
static void pd(uint32_t v)
{
    char b[11]; int i = 0;
    do { b[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (i--) pc(b[i]);
}

/* ---- the cart ---- */
static uint16_t rget(int i) { IDX = (uint16_t)i; return DAT; }
static void rset(int i, uint16_t v) { IDX = (uint16_t)i; DAT = v; }
/* the registers answer: two values written to the SPI config (the card not selected in both) come back */
static int alive(void)
{
    uint16_t a, b, c;
    rset(1, 1); a = DAT;
    rset(1, 3); b = DAT;
    rset(1, 1); c = DAT;
    return (a & 15) == 1 && (b & 15) == 3 && (c & 15) == 1;
}

/* ---- the card ---- */
static uint16_t speed;                      /* 0 slow (to start the card), 2 full */
static uint8_t sdhc;
static uint8_t spi(uint8_t v)
{
    int i;
    DAT = v;
    for (i = 0; i < 400 && BSY; i++) ;
    return (uint8_t)DAT;
}
static void cs(int on) { rset(1, (uint16_t)(speed | (on ? 0 : 1))); IDX = 0; }
static uint8_t cmd(uint8_t c, uint32_t a, uint8_t crc)
{
    int i; uint8_t r = 0xFF;
    cs(1); spi(0xFF);
    spi((uint8_t)(0x40 | c)); spi((uint8_t)(a >> 24)); spi((uint8_t)(a >> 16)); spi((uint8_t)(a >> 8)); spi((uint8_t)a); spi(crc);
    if (c == 12) spi(0xFF);
    for (i = 0; i < 2048 && (r = spi(0xFF)) == 0xFF; i++) ;
    return r;
}
static void off(void) { cs(0); spi(0xFF); }
static uint8_t r0, r8, r41;
static int card(void)
{
    int i; uint8_t o = 0;
    speed = 0; cs(0);
    for (i = 0; i < 20; i++) spi(0xFF);
    cmd(12, 0, 0x61); off();                /* (the boot program may have left a read open) */
    for (i = 0; i < 8 && (r0 = cmd(0, 0, 0x95)) != 1; i++) off();
    off();
    if (r0 != 1) return 0;
    r8 = cmd(8, 0x1AA, 0x87);
    if (!(r8 & 4)) for (i = 0; i < 4; i++) spi(0xFF);
    off();
    for (i = 0; i < 6000; i++) {
        cmd(55, 0, 0x65); off();
        r41 = cmd(41, (r8 & 4) ? 0 : 0x40000000UL, 0x77); off();
        if (r41 == 0) break;
    }
    if (r41) return 0;
    if (cmd(58, 0, 0xFD) == 0) { o = spi(0xFF); spi(0xFF); spi(0xFF); spi(0xFF); }
    off();
    sdhc = (o & 0x40) ? 1 : 0;
    if (!sdhc) { cmd(16, 512, 0xFF); off(); }
    speed = 2;
    return 1;
}
static uint16_t sec[256];
static uint16_t frames;
static uint8_t vlast;
static void tick(void) { uint8_t v = VCNT; if (v < vlast) frames++; vlast = v; }
static uint32_t from;                       /* the first sector to read: the FAT, which is never blank */
/* n sectors in a row: their sum; 0 = read, 1 no answer, 2 no data */
static int rd(uint16_t n, int fast, uint32_t *sum)
{
    uint32_t s = 0; int r = 0; uint16_t i, k; uint8_t t = 0;
    frames = 0; vlast = VCNT;
    if (cmd(18, sdhc ? from : from << 9, 0xFF)) { off(); return 1; }
    for (; n && !r; n--) {
        for (k = 0; k < 30000 && (t = spi(0xFF)) != 0xFE; k++) ;
        if (t != 0xFE) { r = 2; break; }
        if (fast) {
            uint16_t *p = sec;
            rset(1, 14); IDX = 0;           /* selected, full speed, 16 bits, auto-read */
            (void)DAT;
            for (i = 256; i; i--) { uint16_t w = DAT; *p++ = w; s += w; }
            rset(1, speed); IDX = 0;
        } else {
            uint16_t *p = sec;
            for (i = 256; i; i--) { uint16_t w = (uint16_t)(spi(0xFF) << 8); w |= spi(0xFF); *p++ = w; s += w; }
            spi(0xFF); spi(0xFF);
        }
        tick();
    }
    cmd(12, 0, 0x61);
    for (k = 0; k < 60000 && spi(0xFF) != 0xFF; k++) ;
    off();
    *sum = s;
    return r;
}
static uint16_t le16(int o) { const uint8_t *b = (const uint8_t *)sec + o; return (uint16_t)(b[0] | b[1] << 8); }
/* the FAT of the first volume: from the partition table and the volume's first sector; sector 0 when there is none */
static void find_fat(void)
{
    uint32_t s, part = 0; int i;
    from = 0;
    for (i = 0; i < 2; i++) {
        const uint8_t *b = (const uint8_t *)sec;
        from = part;
        if (rd(1, 0, &s) || le16(510) != 0xAA55) { from = 0; return; }
        if ((b[0] == 0xEB || b[0] == 0xE9) && le16(11) == 512) { from = part + le16(14); return; }
        part = (uint32_t)le16(0x1C8) << 16 | le16(0x1C6);
    }
    from = 0;
}
static uint16_t hz;
static void kbs(uint16_t n) { pd(frames ? (uint32_t)n * hz / 2 / frames : 0); ps(" KB/S"); }

/* ---- the flash, by the game's addresses: 8 words at each place, seen from the menu mode, compared in the others ---- */
#define NP 16
static const uint32_t place[NP] = { 0x000000, 0x000100, 0x07FF00, 0x080000, 0x080010, 0x080100, 0x081000, 0x088000, 0x090000, 0x0A0000,
                                    0x0C0000, 0x0FFFF0, 0x100000, 0x200000, 0x300000, 0x3FFFF0 };
static uint16_t ref[NP][8];
static uint8_t blank[NP];
static void refs(void)
{
    int i, k;
    for (i = 0; i < NP; i++) {
        volatile uint16_t *p = (volatile uint16_t *)(0x200000UL | (place[i] & 0xFFFFF));
        rset(3, (uint16_t)(place[i] >> 20));
        blank[i] = 1;
        for (k = 0; k < 8; k++) { ref[i][k] = p[k]; if (ref[i][k] != ref[i][0]) blank[i] = 0; }
    }
    rset(3, 0);
}
/* + the game's bytes are there, - others, . nothing to compare (all one value in the flash) */
static void places(void)
{
    int i, k;
    char c[NP];
    for (i = 0; i < NP; i++) {
        volatile uint16_t *p = (volatile uint16_t *)place[i];
        c[i] = '+';
        for (k = 0; k < 8; k++) if (p[k] != ref[i][k]) c[i] = '-';
        if (blank[i] && c[i] == '+') c[i] = '.';
    }
    for (i = 0; i < NP; i++) { attr = c[i] == '+' ? GREEN : c[i] == '-' ? RED : WHITE; pc(c[i]); }
    attr = WHITE;
}
static void name(uint32_t a)
{
    int i;
    for (i = 0; i < 16; i++) { uint8_t b = *(volatile uint8_t *)(a + i); pc(b >= 32 && b < 127 ? (char)b : '.'); }
}
static void yes(int y) { attr = y ? GREEN : RED; ps(y ? "YES" : "NO "); attr = WHITE; }

static uint32_t base256;
static int have_card;
static uint16_t stuck;
static void mode(uint16_t m, int y)
{
    int i, a;
    uint32_t s = 0;
    at(0, y); ps("MODE "); ph(m, 2);
    if (stuck) { ps("  NOT TRIED: STUCK IN MODE "); ph(stuck, 2); return; }
    if (m & 2) for (i = 0; i < 8; i++) ((vu16 *)0xA13000)[i] = (uint16_t)i;      /* SSF: the banks in order, as the menu does */
    rset(4, m);
    a = alive();
    at(7, y); ps("  SD PORT: "); yes(a);
    if (a && have_card) {
        int r = rd(256, 1, &s);
        ps(" READ ");
        if (r || s != base256) { attr = RED; ps("BAD "); ph((uint32_t)r, 1); attr = WHITE; }
        else { attr = GREEN; ps("OK "); attr = WHITE; kbs(256); }
    }
    at(2, y + 1); ps("ROM "); places(); pc(' '); name(0x100);
    rset(4, 0);
    a = alive();
    at(2, y + 2); ps("BACK IN THE MENU MODE: "); yes(a);
    if (!a) {
        AUX = 2; rset(4, 0); a = alive();
        ps(" AGAIN: "); yes(a);
        if (!a) stuck = m;
    }
}

void faulted(void) { attr = RED; at(0, 27); ps("*** THE PROGRAM STOPPED ON AN ERROR"); }

void probe(void)
{
    uint32_t s1 = 0, s2 = 0;
    int r;
    *(vu16 *)0xA11100 = 0x0100; *(vu16 *)0xA11200 = 0x0100;     /* the Z80 stopped */
    video();
    hz = (*(volatile uint8_t *)0xA10001 & 0x40) ? 50 : 60;
    rset(4, 0); rset(3, 0); rset(1, 1); AUX = 2;                /* the menu's own first writes */
    attr = YELL; at(0, 0); ps("EVERDRIVE-MD V3 / CLONE SD PROBE E301"); attr = WHITE;
    at(0, 2); ps("CPLD "); ph(rget(7), 4); ps("  MODE "); ph(rget(4), 4); ps(hz == 50 ? "  50 HZ" : "  60 HZ");
    ps("  PORT "); yes(alive());
    at(0, 3); ps("CARD ");
    have_card = card();
    if (have_card) { attr = GREEN; ps("STARTED"); } else { attr = RED; ps("NO"); }
    attr = WHITE; ps("  "); ph(r0, 2); pc(' '); ph(r8, 2); pc(' '); ph(r41, 2); ps(sdhc ? "  SDHC" : "  SD");
    if (have_card) {
        find_fat(); ps("  AT "); ph(from, 6);
        at(0, 4); ps("BYTE BY BYTE ");
        r = rd(256, 0, &s1);
        if (r) { attr = RED; ps("ERROR "); ph((uint32_t)r, 1); attr = WHITE; } else { kbs(256); ps("  "); ph(s1, 8); }
        at(0, 5); ps("16-BIT MODE  ");
        r = rd(256, 1, &s2);
        if (r) { attr = RED; ps("ERROR "); ph((uint32_t)r, 1); attr = WHITE; } else { kbs(256); ps("  "); ph(s2, 8); }
        base256 = s1;
        at(0, 6); ps("THE SAME DATA BOTH WAYS: "); yes(!r && s1 == s2);
        at(0, 7); ps("16-BIT, 2 MB ");
        r = rd(4096, 1, &s2);
        if (r) { attr = RED; ps("ERROR "); ph((uint32_t)r, 1); attr = WHITE; } else { kbs(4096); ps("  "); ph(s2, 8); }
    }
    refs();
    at(0, 9); ps("LAST GAME IN THE FLASH: "); name(0x200100);
    mode(1, 11);
    mode(3, 15);
    mode(9, 19);                            /* last: the menu's own way out, which may not come back */
    attr = YELL; at(0, 23); ps("DONE - TAKE A PHOTO, THEN POWER OFF"); attr = WHITE;
    at(0, 25); ps("PUT YOUR OWN MDOS.BIN BACK ON THE CARD");
}

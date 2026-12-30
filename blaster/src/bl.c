/* bl.c - the Genesis Blaster probe's 68000 side (30 Dec 2026).  It runs with RV = 1 (the cart is on the 68000's bus and not
 * at 0x880000), so its code and every constant are in work RAM: the Makefile renames the sections and stops the build if one
 * is left in the cart.  Interrupts off, every wait with a limit, no string literal.
 *
 * Commands (COMM0; arguments in COMM2 / COMM8 / COMM12; answers in COMM2..COMM14, then COMM0 = 0):
 *   0x0Drr BANK   the byte COMM12 to Sega's mapper register 0xA130F1 + 2 x COMM2 (0 the save RAM's switch, 1-7 the 512 KB bank
 *                 in window 1-7), with RV = rr
 *   0x0Eff READ   six words of the cart from COMM8 (even, below 4 MB), 0xA130F1 = ff meanwhile, then 0
 *   0x0Fff STORE  the word COMM12 to COMM8, 0xA130F1 = ff meanwhile, then 0
 *   0x10mf FLASH  asks the flash chip, through window 1 (bank 1): m = 0 its ID (AA 55 90), m = 1 its own description (CFI, 98); six
 *                 words from word COMM2 on.  f = 0xA130F1 meanwhile.  Then reset (F0, FF, F0).  COMM14 = 1: the ROM reads as before.
 *                 Commands that only ask; no erase (80 .. 30 / 10, 20) and no program command (A0, 40, 25) is in this file
 */
#include <stdint.h>
typedef volatile uint16_t vu16;
typedef volatile uint8_t vu8;
#define COMMW(o, v) (*(vu16 *)(0xA15120 + (o)) = (uint16_t)(v))
#define COMMR(o) (*(vu16 *)(0xA15120 + (o)))
#define RV(v)    (*(vu8 *)0xA15107 = (v))
#define MAP(n)   (((vu8 *)0xA130F1)[(n) * 2])
#define WIN1     0x080000UL

static void pause(void) { uint16_t i; for (i = 0; i < 2000; i++) __asm__ volatile("nop"); }

/* a command byte on both halves of the bus: a 16-bit chip looks at the low one only, two 8-bit chips at theirs, and a board
   with the halves the other way round gets it too */
static void fcmd(uint32_t word, uint8_t c) { *(vu16 *)(WIN1 + (word << 1)) = (uint16_t)(c << 8 | c); }
static void freset(void) { fcmd(0, 0xF0); pause(); fcmd(0, 0xFF); pause(); fcmd(0, 0xF0); pause(); }

static void flash(int cfi, uint8_t f1, uint16_t from)
{
    vu16 *p = (vu16 *)WIN1;
    uint16_t was[8], v[6], i, same = 1;
    MAP(1) = 1;
    MAP(0) = f1;
    for (i = 0; i < 8; i++) was[i] = p[i];
    if (cfi) fcmd(0x55, 0x98);
    else { fcmd(0x555, 0xAA); fcmd(0x2AA, 0x55); fcmd(0x555, 0x90); }
    pause();
    for (i = 0; i < 6; i++) v[i] = p[from + i];
    freset();
    for (i = 0; i < 8; i++) if (p[i] != was[i]) same = 0;
    if (!same) { freset(); freset(); same = 1; for (i = 0; i < 8; i++) if (p[i] != was[i]) same = 0; }
    MAP(0) = 0;
    for (i = 0; i < 6; i++) COMMW(2 + i * 2, v[i]);
    COMMW(14, same);
}

void sdx_dispatch(uint16_t c)
{
    uint16_t a2 = COMMR(2), a12 = COMMR(12), v[6], i;
    uint32_t a8 = (uint32_t)COMMR(8) << 16 | COMMR(10);
    uint8_t h = (uint8_t)(c >> 8), l = (uint8_t)c;
    __asm__ volatile("move.w #0x2700,%%sr" : : : "cc");
    RV(1);
    if (h == 0x0D) { if (!l) RV(0); MAP(a2 & 7) = (uint8_t)a12; }
    else if (h == 0x0E) {
        vu16 *p = (vu16 *)a8;
        MAP(0) = l;
        for (i = 0; i < 6; i++) v[i] = p[i];
        MAP(0) = 0;
        for (i = 0; i < 6; i++) COMMW(2 + i * 2, v[i]);
    }
    else if (h == 0x0F) { MAP(0) = l; *(vu16 *)a8 = a12; MAP(0) = 0; }
    else if (h == 0x10) flash(l >> 4, l & 15, a2);
    RV(0);
    *(vu16 *)0xA15120 = 0;
}

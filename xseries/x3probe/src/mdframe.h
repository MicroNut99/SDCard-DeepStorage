/* mdframe.h - what the two X3 probes share: a Genesis' screen, the lines, the checks of the cart's memory.  No 32X, nothing
 * from the cart once the program is in work RAM, interrupts off, every wait with a limit */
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

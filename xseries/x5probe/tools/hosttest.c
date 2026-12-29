/* hosttest.c - src-md/xs.c run on a PC against a pretend SD card (SPI mode) backed by a disk image.
 *   cc -O1 -DHOSTTEST -o hosttest tools/hosttest.c && ./hosttest disk.img
 * The pretend card: CMD0, CMD8, CMD55 + ACMD41 (ready after a few tries), CMD58 (SDHC), CMD17, CMD18 ... CMD12 (with a
 * busy time after it), CMD24 (busy after the block), CMD13; a command at the wrong moment is reported.  The port: krikzz's notes - a write clocks a byte, a
 * read gives the byte that came back; with config bits 1 + 2 (16-bit auto read) every read gives the latched word and
 * fetches the next two bytes; with bit 1 alone a write clocks two bytes (as his notes read).  Not selected (config bit 0 set), the card sees nothing and the port reads 0xFF. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src-md/xs.c"

static FILE *img;
static uint16_t hcfg = 1, latch = 0xFFFF;
static uint8_t last_in = 0xFF;
static uint8_t cbuf[6]; static int cn = 0;
static uint8_t resp[16]; static int rn = 0, rp = 0;
static int acmd = 0, tries = 0, inited = 0, errors = 0;
static int stream = 0;          /* 0 none, 1 one block, 2 blocks until CMD12 */
static uint32_t lba; static int bpos = -3; static uint8_t blk[512];
static int busy = 0;
static int wr = 0, wn = 0; static uint8_t wb[514]; static unsigned nwrites = 0;    /* CMD24: 1 waiting for the token, 2 the block */
static uint16_t comm[8];
static unsigned long clocks = 0;

static void rq(const uint8_t *b, int n) { resp[0] = 0xFF; memcpy(resp + 1, b, n); rn = n + 1; rp = 0; }
static void load(void) { memset(blk, 0, 512); fseek(img, (long)lba * 512, SEEK_SET); if (fread(blk, 1, 512, img) != 512) { } }
static void command(void)
{
    uint8_t c = cbuf[0] & 0x3F;
    uint32_t a = (uint32_t)cbuf[1] << 24 | cbuf[2] << 16 | cbuf[3] << 8 | cbuf[4];
    uint8_t r1 = inited ? 0 : 1;
    if (stream == 2 && c != 12) { printf("*** CMD%d during a CMD18 stream\n", c); errors++; }
    if (c == 0) { inited = 0; uint8_t b[] = {1}; rq(b, 1); }
    else if (c == 8) { uint8_t b[] = {r1, 0, 0, 1, 0xAA}; rq(b, 5); }
    else if (c == 55) { acmd = 1; rq(&r1, 1); return; }
    else if (c == 41 && acmd) { if (++tries >= 4) inited = 1; r1 = inited ? 0 : 1; rq(&r1, 1); }
    else if (c == 58) { uint8_t b[] = {r1, 0xC0, 0xFF, 0x80, 0}; rq(b, 5); }
    else if (c == 17 || c == 18) {
        if (!inited) { printf("*** read before init\n"); errors++; }
        rq(&r1, 1); lba = a; stream = c == 17 ? 1 : 2; bpos = -3; load();
    }
    else if (c == 24) { if (!inited) { printf("*** write before init\n"); errors++; } rq(&r1, 1); lba = a; wr = 1; }
    else if (c == 13) { uint8_t b[] = {r1, 0}; rq(b, 2); }
    else if (c == 12) { uint8_t b[] = {0xFF, 0}; rq(b, 2); stream = 0; busy = 5; }
    else { uint8_t b[] = {4}; rq(b, 1); printf("*** unknown CMD%d\n", c); errors++; }
    acmd = 0;
}
static uint8_t clock_byte(uint8_t out)
{
    uint8_t in = 0xFF;
    clocks++;
    if (hcfg & 1) return 0xFF;
    if (rp < rn) in = resp[rp++];
    else if (busy) { busy--; in = 0; }
    else if (stream) {
        if (bpos < 0) in = 0xFF;                    /* the gap before the token */
        else if (bpos == 0) in = 0xFE;
        else if (bpos <= 512) in = blk[bpos - 1];
        else in = 0x55;                             /* CRC */
        if (++bpos == 515) { if (stream == 1) stream = 0; else { lba++; bpos = -3; load(); } }
    }
    if (wr == 1 && rp >= rn) { if (out == 0xFE) { wr = 2; wn = 0; } return in; }
    if (wr == 2) {
        wb[wn++] = out;
        if (wn == 514) { uint8_t b = 0xE5; wr = 0; nwrites++; fseek(img, (long)lba * 512, SEEK_SET); fwrite(wb, 1, 512, img); fflush(img); resp[0] = b; rn = 1; rp = 0; busy = 40; }
        return in;
    }
    if (cn || (out & 0xC0) == 0x40) { cbuf[cn++] = out; if (cn == 6) { cn = 0; command(); } }
    return in;
}
void h_spi_w(uint16_t v) { if ((hcfg & 6) == 6) { printf("*** write in auto-read mode\n"); errors++; }
    if ((hcfg & 6) == 2) { latch = (uint16_t)(clock_byte((uint8_t)(v >> 8)) << 8); latch |= clock_byte((uint8_t)v); return; }
    last_in = clock_byte((uint8_t)v);
}
uint16_t h_spi_r(void)
{
    if ((hcfg & 6) == 6) { uint16_t r = latch; uint8_t a = clock_byte(0xFF); latch = (uint16_t)(a << 8 | clock_byte(0xFF)); return r; }
    if ((hcfg & 6) == 2) return latch;
    return last_in;
}
void h_cfg_w(uint16_t v) { hcfg = v; }
uint16_t h_ste_r(void) { return 0x400D; }
uint8_t h_vcnt(void) { return (uint8_t)(clocks / 40); }      /* (a frame every 10,240 bytes: only so that it moves) */
void h_comm_w(int o, uint16_t v) { comm[o / 2] = v; }
uint16_t h_comm_r(int o) { return comm[o / 2]; }
static uint32_t cl(int o) { return (uint32_t)comm[o / 2] << 16 | comm[o / 2 + 1]; }

static int fails = 0;
static void want(const char *what, int ok) { if (!ok) { printf("*** %s\n", what); fails++; } }

int main(int argc, char **argv)
{
    int m, half;
    if (argc < 2 || !(img = fopen(argv[1], "r+b"))) { printf("hosttest <disk image>\n"); return 2; }
    for (m = 0; m < 2; m++) {                       /* with and without waiting for the ready bit */
        tries = 0; inited = 0;
        sdx_dispatch((uint16_t)(0x0D00 | m));
        printf("INIT%d cmd0/8 %04X r7 %04X acmd41 %04X ocr %04X e4 %04X sdhc %d\n", m, comm[1], comm[2], comm[3], comm[4], comm[5], comm[7]);
        want("init", comm[1] == 0x0101 && comm[2] == 0x01AA && comm[3] >> 8 == 0 && comm[7] == 1);
    }
    sdx_dispatch(0x0E01);
    printf("SEC0  err/r1 %04X tok %04X sig %04X\n", comm[1], comm[2], comm[3]);
    sdx_dispatch(0x0E00);
    printf("MOUNT err %02X found %X sig %04X spc %d size %u pieces %d type %02X\n", comm[1] >> 8, comm[1] & 15, comm[2], comm[3], cl(8), comm[6], comm[7]);
    want("mount", comm[1] >> 8 == 0 && (comm[1] & 1) && cl(8) == 2162688);
    for (m = 0; m < 0x15; m++) {
        if ((m & 15) > 4) continue;
        comm[1] = (m & 15) ? 512 : 256;
        sdx_dispatch((uint16_t)(0x0F00 | m));
        printf("READ%02X st %04X frames %d KB %d bad %u @%d=%04X\n", m, comm[1], comm[2], comm[4], cl(12), comm[5], comm[3]);
        want("read", comm[1] == 1 && cl(12) == 0);
    }
    comm[1] = 60; sdx_dispatch(0x1003);
    printf("RAND  st %04X frames %d n %d bad %u\n", comm[1], comm[2], comm[3], cl(12)); want("random", comm[1] == 1 && !cl(12) && comm[3] == 60);
    comm[1] = 512; sdx_dispatch(0x1203);
    printf("GAME  st %04X frames %d KB %d\n", comm[1], comm[2], comm[4]); want("game", comm[1] == 1 && comm[4] == 512);
    for (m = 0; m < 3; m++) for (half = 0; half < 2; half++) {
        sdx_dispatch((uint16_t)(0x1100 | half));
        printf("WRITE%d st %04X frames %d count %u bad %d\n", half, comm[1], comm[2], cl(8), comm[6]);
        want("write", comm[1] == 31 && (argc > 2 || cl(8) == (uint32_t)m));
    }
    comm[1] = 512; sdx_dispatch(0x0F13); want("the pattern after the writes", comm[1] == 1 && cl(12) == 0);
    want("2 x 3 x 33 writes", nwrites == 198);
    printf("pretend card: %d errors, %u writes; %d failures\n", errors, nwrites, fails);
    return errors != 0 || fails != 0;
}

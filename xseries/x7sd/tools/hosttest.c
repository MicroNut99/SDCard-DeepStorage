/* hosttest.c - src-md/sdx.c run on a PC against a pretend SD card (SPI mode) backed by a disk image.
 *   cc -O1 -DHOSTTEST -o hosttest tools/hosttest.c && ./hosttest disk.img
 * The pretend card: CMD0, CMD8, CMD55 + ACMD41 (ready after a few tries), CMD58 (SDHC), CMD17, CMD18 ... CMD12 (with a
 * busy time after it); a command at the wrong moment is reported.  The port: krikzz's notes - a write clocks a byte, a
 * read gives the byte that came back; with config bits 1 + 2 (16-bit auto read) every read gives the latched word and
 * fetches the next two bytes.  Not selected (config bit 0 set), the card sees nothing and the port reads 0xFF. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src-md/sdx.c"

static FILE *img;
static uint16_t hcfg = 1, latch = 0xFFFF;
static uint8_t last_in = 0xFF;
static uint8_t cbuf[6]; static int cn = 0;
static uint8_t resp[16]; static int rn = 0, rp = 0;
static int acmd = 0, tries = 0, inited = 0, errors = 0;
static int stream = 0;          /* 0 none, 1 one block, 2 blocks until CMD12 */
static uint32_t lba; static int bpos = -3; static uint8_t blk[512];
static int busy = 0;
static uint16_t comm[8];
static unsigned vc = 0;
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
    if (cn || (out & 0xC0) == 0x40) { cbuf[cn++] = out; if (cn == 6) { cn = 0; command(); } }
    return in;
}
void h_spi_w(uint16_t v) { if ((hcfg & 6) == 6) { printf("*** write in auto-read mode\n"); errors++; } last_in = clock_byte((uint8_t)v); }
uint16_t h_spi_r(void)
{
    if ((hcfg & 6) == 6) { uint16_t r = latch; uint8_t a = clock_byte(0xFF); latch = (uint16_t)(a << 8 | clock_byte(0xFF)); return r; }
    return last_in;
}
void h_cfg_w(uint16_t v) { hcfg = v; }
uint16_t h_ste_r(void) { return 0x400D; }
uint8_t h_vcnt(void) { return (uint8_t)(clocks / 40); }      /* (a frame every 10,240 bytes: only so that it moves) */
void h_comm_w(int o, uint16_t v) { comm[o / 2] = v; }
void h_comm_l(int o, uint32_t v) { comm[o / 2] = (uint16_t)(v >> 16); comm[o / 2 + 1] = (uint16_t)v; }
static uint32_t cl(int o) { return (uint32_t)comm[o / 2] << 16 | comm[o / 2 + 1]; }

int main(int argc, char **argv)
{
    if (argc < 2 || !(img = fopen(argv[1], "rb"))) { printf("hosttest <disk image>\n"); return 2; }
    sdx_dispatch(0x0D00);
    printf("INIT  cmd0/8 %04X r7 %04X acmd41 %04X ocr %04X sdhc %d\n", comm[1], comm[2], comm[3], comm[4], comm[6]);
    sdx_dispatch(0x0E01);
    printf("SEC0  err/r1 %04X tok %04X sig %04X type/fat %04X part %08X\n", comm[1], comm[2], comm[3], comm[5], cl(12));
    sdx_dispatch(0x0E00);
    printf("MOUNT err %02X found %X sig %04X spc %d data %u wad %u\n", comm[1] >> 8, comm[1] & 15, comm[2], comm[3], cl(8), cl(12));
    sdx_dispatch(0x0F00);
    printf("BYTES st %04X frames %d firstbad %d bytes %u bad %u\n", comm[1], comm[2], comm[3], cl(8), cl(12));
    sdx_dispatch(0x0F01);
    printf("16BIT st %04X frames %d firstbad %d bytes %u bad %u\n", comm[1], comm[2], comm[3], cl(8), cl(12));
    sdx_dispatch(0x1000);
    printf("WAD   st %04X frames %d bytes %u sum %08X\n", comm[1], comm[2], cl(8), cl(12));
    printf("pretend card: %d errors\n", errors);
    return errors != 0;
}

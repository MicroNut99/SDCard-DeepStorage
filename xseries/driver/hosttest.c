/* hosttest.c - x7_sd.h on a PC, against a pretend SDHC card over a real FAT32 image.
 *   cc -O1 -Wall -o /tmp/x7ht hosttest.c && /tmp/x7ht disk.img /FOLDER/ NAME.EXT the_same_file
 * The folder found, the file found, 30,000 reads at odd and even places, lengths and destinations - in runs that go on
 * and in jumps - each compared with the file, in the byte mode and the auto-read mode; the protocol checked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define HOSTTEST
#define SD_ATTR __attribute__((unused))
typedef volatile uint16_t vu16;
static FILE *img; static uint16_t hcfg = 1, latch; static uint8_t last_in = 0xFF, cb[6], resp[16], blk[512];
static int cn, rn, rp, acmd, tries, inited, stream, bpos, busy, errors; static uint32_t lba, cmds;
static void rq(const uint8_t *b, int n) { resp[0] = 0xFF; memcpy(resp + 1, b, n); rn = n + 1; rp = 0; }
static void load(void) { memset(blk, 0, 512); fseeko(img, (off_t)lba * 512, SEEK_SET); if (fread(blk, 1, 512, img)) {} }
static void bad(const char *s, int c) { if (errors++ < 10) printf("*** %s (CMD%d)\n", s, c); }
static void command(void)
{
    uint8_t c = cb[0] & 63, r1 = inited ? 0 : 1; uint32_t a = (uint32_t)cb[1] << 24 | cb[2] << 16 | cb[3] << 8 | cb[4];
    cmds++;
    if (stream && c != 12) bad("a command inside a stream", c);
    if (c == 0) { uint8_t b[] = {1}; inited = 0; rq(b, 1); }
    else if (c == 8) { uint8_t b[] = {r1, 0, 0, 1, 0xAA}; rq(b, 5); }
    else if (c == 55) { acmd = 1; rq(&r1, 1); return; }
    else if (c == 41 && acmd) { if (++tries > 3) inited = 1; r1 = !inited; rq(&r1, 1); }
    else if (c == 58) { uint8_t b[] = {r1, 0xC0, 0xFF, 0x80, 0}; rq(b, 5); }
    else if (c == 18) { if (!inited) bad("read before the start", c); rq(&r1, 1); lba = a; stream = 1; bpos = -3; load(); }
    else if (c == 12) { uint8_t b[] = {0xFF, 0}; rq(b, 2); stream = 0; busy = 5; }
    else bad("unknown", c);
    acmd = 0;
}
static uint8_t clk(uint8_t out)
{
    uint8_t in = 0xFF;
    if (hcfg & 1) return 0xFF;
    if (rp < rn) in = resp[rp++];
    else if (busy) { busy--; in = 0; }
    else if (stream) {
        in = bpos < 0 ? 0xFF : bpos == 0 ? 0xFE : bpos <= 512 ? blk[bpos - 1] : 0x55;
        if (++bpos == 515) { lba++; bpos = -3; load(); }
    }
    if (cn || (out & 0xC0) == 0x40) { cb[cn++] = out; if (cn == 6) { cn = 0; command(); } }
    return in;
}
static void X_W(uint16_t v) { if ((hcfg & 6) == 6) bad("a write in the auto-read mode", 0); last_in = clk((uint8_t)v); }
static uint16_t X_R(void)
{
    if ((hcfg & 6) == 6) { uint16_t r = latch; uint8_t h = clk(0xFF); latch = (uint16_t)(h << 8 | clk(0xFF)); return r; }
    return last_in;
}
static void X_CFG(uint16_t v) { hcfg = v; }
#define X_CTRL0(v) (void)0
#define RV_ON(sr) (void)(sr = 0)
#define RV_OFF(sr) (void)(sr)
char sd_folder[32];
uint8_t sd_calbuf[0x8000];
#include "x7_sd.h"
static void sd_byte(uint8_t *d, uint8_t v) { *d = v; }

int main(int ac, char **av)
{
    static uint8_t buf[1024 + 8]; uint8_t *ref; long n; FILE *f; int m, k, fails = 0;
    if (ac < 5 || !(img = fopen(av[1], "rb")) || !(f = fopen(av[4], "rb"))) return 2;
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); ref = malloc(n); if (fread(ref, 1, n, f) != (size_t)n) return 2;
    strncpy(sd_folder, av[2], 31);
    if (x_init()) { printf("no card\n"); return 1; }
    if ((k = x_mount())) { printf("mount %d\n", k); return 1; }
    if ((k = x_find(x_dir, "NOTTHERE.WAD", 0)) != 4) { printf("a file that is not there: %d\n", k); fails++; }
    if ((k = x_find(x_dir, av[3], 0)) || xn_size != (uint32_t)n) { printf("find %d size %u\n", k, xn_size); return 1; }
    x_calibrate(x_lba(xn_clu));
    printf("cluster %u, size %u, calibrated %d\n", xn_clu, xn_size, x_fast); if (x_fast != 3) fails++;
    for (m = 0; m < 2; m++) {
        uint32_t pos = 0, c0 = cmds, total = 0;
        g_close(); x_fast = m ? 3 : 0; xf_first = xn_clu; xe_n = 0; srand(5 + m);
        for (k = 0; k < 30000; k++) {
            uint16_t len = (rand() & 3) ? 512 : (uint16_t)(1 + rand() % 512); int o = !(rand() % 9), i;
            if (!(rand() % 40)) pos = (uint32_t)(((uint64_t)rand() * 7919) % n);
            if (pos >= n) pos = rand() & 1;
            if (pos + len > n) len = (uint16_t)(n - pos);
            memset(buf, 0xEE, sizeof buf);
            if (x_read(pos, buf + o, len)) { printf("read fails at %u\n", pos); fails++; break; }
            if (memcmp(buf + o, ref + pos, len) || buf[o + len] != 0xEE) {
                for (i = 0; i < len && buf[o + i] == ref[pos + i]; i++) ;
                printf("mode %d: wrong at %u + %d (len %u, d odd %d)\n", m, pos, i, len, o); if (++fails > 5) return 1;
            }
            pos += len; total += len;
        }
        printf("mode %d: %u bytes, %u commands\n", m, total, cmds - c0);
        if (x_read((uint32_t)n + 70000, buf, 2) == 0) { printf("a read far past the end answers\n"); fails++; }
    }
    g_close();
    printf("%d faults, %d protocol errors\n", fails, errors);
    return fails || errors;
}

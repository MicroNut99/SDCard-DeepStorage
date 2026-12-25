/* fx_cmds.c - the game's side of the sound core (fpga/mega-pro.rbf), as DOOM32X_SDFX uses it on an SH2.
 *
 * These are DOOM's own helper functions (its marssound.c), taken out so they stand alone: how a 32X game talks to the
 * core. The interface is fpga/model/doomsfx.h. MIT licence (as this repository).
 *
 * The SH2s cannot write the cart, so a command is a READ: a read of cart 0x3FFC00 + 2b sends the byte b. Read past the
 * cache (0x22000000 + the cart address), or the core never sees the read.
 */
#include <stdint.h>

#define FX_CART(o)  (*(volatile uint16_t *)(0x22000000 + (o)))
#define FX_VOICES   6

static uint16_t fx_pitch[FX_VOICES];
static int fx_kit = 0;

/* one command byte */
static void fx_b(int b) { (void)FX_CART(0x3FFC00 + 2 * b); }

/* is the core there?  Status word 0 is 'SF', word 1 its kit: 2 = effects, 3 = effects + the music voice.
   Without the .rbf these addresses read the cart's own memory, so ask once at the start and keep the answer. */
static int fx_probe(void)
{
    fx_kit = FX_CART(0x3FFE00) == 0x5346 ? FX_CART(0x3FFE02) : 0;
    return fx_kit >= 2 && fx_kit < 16;
}

/* status word 2: bits 0-5 the voices that play, bit 8 the music plays */
static int fx_status(void) { return FX_CART(0x3FFE04); }

/* DOOM's stereo separation (0 left - 128 centre - 255 right) and volume (0-255) as the core's left / right (0-127) */
static void fx_lr(int sep, int vol, int *l, int *r)
{
    int v = vol >> 1;
    if (sep >= 255) { *l = *r = v; return; }
    *l = (v * (2 * (256 - sep) > 256 ? 256 : 2 * (256 - sep))) >> 8;
    *r = (v * (2 * sep > 256 ? 256 : 2 * sep)) >> 8;
}

/* far-off sounds are duller: the low-pass amount from the volume */
static int fx_muffle(int vol) { return vol >= 160 ? 0 : (160 - vol) >> 1; }

/* start sound id (1-127: its place in SFXBANK.BIN) on voice src (1-6). freq: its rate in Hz, 0 = 11,025 */
static void fx_play(int src, int id, int sep, int vol, int freq)
{
    int l, r, v = src - 1, p;
    if (v < 0 || v >= FX_VOICES || id <= 0 || id > 127) return;
    p = freq ? (freq * 1024) / 11025 : 1024;        /* 1024 = the sound's own pitch */
    if (p < 1) p = 1;
    if (p > 16383) p = 16383;
    fx_pitch[v] = (uint16_t)p;
    fx_lr(sep, vol, &l, &r);
    fx_b(0x80 | v); fx_b(id); fx_b(l); fx_b(r); fx_b(p >> 7); fx_b(p & 127); fx_b(fx_muffle(vol)); fx_b(48);  /* 48: reverb send */
}

/* a playing voice moved: new volumes, the same pitch */
static void fx_update(int src, int sep, int vol)
{
    int l, r, v = src - 1, p;
    if (v < 0 || v >= FX_VOICES) return;
    p = fx_pitch[v];
    fx_lr(sep, vol, &l, &r);
    fx_b(0x90 | v); fx_b(l); fx_b(r); fx_b(p >> 7); fx_b(p & 127); fx_b(fx_muffle(vol)); fx_b(48);
}

static void fx_stop(int src) { if (src >= 1 && src <= FX_VOICES) fx_b(0xA0 | (src - 1)); }
static void fx_alloff(void) { fx_b(0xC0); }

/* the room's echo: size 0-127 (the delay), mix 0-127 (how much of it is heard). DOOM sets it from the sector the player
   is in: open sky = 127 / 24; indoors = the ceiling's height / 4 + 2 x the sector's lines, mix 16 + size / 3 */
static void fx_room(int size, int mix) { fx_b(0xB0); fx_b(size); fx_b(mix); }

/* ---- the music voice (kit 3) --------------------------------------------------------------------------------
   The track is a MUSnn.BIN file (fpga/tools/make_music.py). The 68000 has the EverDrive's MCU copy it to the second
   PSRAM at cart 0xA00000 (src/sd_fs.c sd_music) - so:
     1. fx_music_off()                 the voice must not read the chip while the MCU writes it
     2. ask the 68000 for the copy     both SH2s wait in SDRAM meanwhile
     3. fx_music_on(vol, loop)         it plays from the start */
static void fx_music_off(void) { fx_b(0xE0); }
static void fx_music_on(int vol, int loop) { fx_b(0xD0); fx_b(vol & 127); fx_b(loop ? 1 : 0); }
static void fx_music_vol(int vol) { fx_b(0xF0); fx_b(vol & 127); }
static int  fx_music_playing(void) { return fx_kit >= 3 && (fx_status() & 0x100) != 0; }

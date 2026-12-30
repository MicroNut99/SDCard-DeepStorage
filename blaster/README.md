# blaster - RetroStage's Genesis / Sega Blaster

A flash cart with **no sdcard**: a game is written to it on a PC (RetroStage's RetroBlaster programmer). By its shop page 16 MB of ROM with the
SSF2 mapper above 4 MB, and 32 KB of save RAM with a battery. So it is not deep storage as the other carts here are. The
question is what it gives a 32X game, and whether a running game could use its flash chip as storage.

**Not run on a console yet** (30 Dec 2026).

    bash build.sh      -> out/BLASTER1.BIN, 16 MB (BANKS=16: 8 MB, BANKS=8: 4 MB)

**Run:** write it to the cart (it replaces what is there), 32X attached, no disc. About two minutes, one page, no buttons. Then switch
off, wait, switch on: the second run shows whether the battery kept the marks.

| Line | Asks |
|---|---|
| `1 AS STARTED` | the first 4 MB, read by both SH2s |
| `WINDOW 1 = BANK 9`, `WITH RV = 0` | Sega's mapper (`0xA130F3`-`FF`, a byte each) with RV = 1, and whether a game could switch without RV |
| `WINDOWS 2-7`, `BANKS 1-31`, `BANK 33` | every window moves; all 16 MB for the 68000 and both SH2s; what lies above |
| `2 SAVE RAM` | `0x200001` by `0xA130F1`: four places read before any is written, a run count, which bytes of the word are there |
| `3 FLASH ID`, `CFI` | the chip's ID and its own description, asked by the 68000 through window 1. `NO ANSWER`: the board does not let a game's writes through |
| `4 THE ROM AFTERWARDS` | the first 4 MB again |

**How it is made safe:** the only flash commands in it ask or reset (`90`, `98`, `F0`, `FF`); no erase or program command is in `src/bl.c`. All three
CPUs run from RAM, every wait has a limit.

**Before the console:** in ares (its standard 32X board, 16 MB): DONE with and without a flash chip that answers (a test model, not in
the emulator's repository, which would have reported any erase or program command: none came), and the marks kept over a restart.

The start-up, the screen and the 68000's loop are [../writeprobe](../writeprobe/README.md)'s; Chilly Willy's start-up code under his licence
([LICENSE-ChillyWilly.md](../writeprobe/LICENSE-ChillyWilly.md)).

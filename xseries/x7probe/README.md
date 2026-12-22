# x7probe - the Mega EverDrive X7 probe

One run on the console answers what a 4 MB 32X game built for the X series takes for granted (src/main.c, first
comment). It is the PRO probe's frame (`../../medpro/probe`): the screen, the 68000's command loop in work RAM, both
SH2s waiting in SDRAM while the 68000 holds RV = 1.

    bash build.sh        -> out/X7PROBE.32X (4 MB: the probe in bank 0, banks 1-7 a pattern)

**Run:** copy `X7PROBE.32X` to the X7's SD card; start it from the menu with the 32X attached, no disc. Photograph
the screen when it says DONE. Then press reset (back to the menu), start it again, photograph; then power off, power
on, start it once more, photograph. Test 4's run count must read 1, 2, 3.

## The screen

| Line | Means |
|---|---|
| `1 RV0 E4 .... .... E6 .... F0 ....`, `F2 .... FE ....` (and RV1) | the I/O block's status (read twice) and configuration words, and the mapper's CTRL0 / CTRL1 / CTRL7 as read back, with RV = 0 and 1, before the probe writes any. Read only: the data register 0xA130E2 is never read |
| `2 ROM 4 MB RIGHT (68K + 2 SH2)` | banks 1-7 checked by the 68000 and both SH2s with CTRL0 = 0xC000 (P + X) |
| `WINDOW 1 = BANK 7: RIGHT` | CTRL1 moves window 1 |
| `3 W OFF (C000): PROTECTED / WRITTEN` | the 68000 wrote bank 6 with W off: is the PSRAM write-protected? |
| `W ON (E000): RIGHT` | the same with W on, inside the 68000's command only; checked by the 68000 and both SH2s |
| `4 SRAM xx xx xx xx xx xx RUNS n` / `NO MARK` | six bytes of the battery SRAM (bank 31's upper 256 KB, odd bytes, offset 0xF800). `NO MARK` on the first run |
| `W OFF: PROTECTED / WRITTEN` | a store without W |
| `W ON: WRITTEN, READ BACK RIGHT - RUN n` | the mark and the count written with W, read back |
| `5 NO X: BANK 1 RIGHT` / `X AGAIN` | CTRL0 = 0x8000 (X off): do the SH2s still read the cart? Last, as it may stop the console |

A red line at the bottom, `68000 NO ANSWER, CMD xxxx`, means the 68000 stopped in that command.

## In ares (not a console result)

ares models the PRO, not the X series: all lines green there (22 Dec 2026). With W left on between commands, ares
stopped the master SH2 at its next read of its own code, so the probe turns W on only inside one 68000 command.

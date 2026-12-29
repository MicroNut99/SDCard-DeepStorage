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
| `4 @oooo xx xx xx xx RUNS n -> n+1` / `NO MARK` (three lines) | the battery SRAM (bank 31's upper 256 KB, odd bytes) at offsets 0, 0x3FFA, 0xF800: what was there, and the count written with W and read back. `NO MARK` on the first run |
| `W OFF: PROTECTED` | a store without W changed nothing |
| `5 NO X: BANK 1 RIGHT` / `X AGAIN` | CTRL0 = 0x8000 (X off): do the SH2s still read the cart? Last, as it may stop the console |

A red line at the bottom, `68000 NO ANSWER, CMD xxxx`, means the 68000 stopped in that command.

## In ares (not a console result)

ares models the PRO, not the X series: all lines green there (22 Dec 2026). With W left on between commands, ares
stopped the master SH2 at its next read of its own code, so the probe turns W on only inside one 68000 command.

## On the console: X7, run 7A07 (22 Dec 2026, the owner's video, first run)

Every test green, DONE reached:
- 1: RV = 1: `E4 400D 400D`, `E6 0001`, CTRL0 / CTRL1 / CTRL7 read back `0000`. RV = 0: `3439 3639 3B39 3A39 3C39 13FC`,
  not the cart's registers (with RV = 0 the 68000 sees the 32X's view of the cart there). So the X7's I/O block
  answers with RV = 1 only; its status `0x40xx` (an SDHC card) as the sources say; the mapper registers read as 0.
- 2: the 4 MB right for the 68000 and both SH2s with CTRL0 = 0xC000; CTRL1 moves window 1.
- 3: the PSRAM is write-protected with W off; with W on (inside one 68000 command) the bank is written and read right
  by all three CPUs.
- 4: the SRAM read `FF` x 6 (empty), protected without W, written and read back with W: run 1.
- 5: CTRL0 without X: the SH2s still read the cart right.

The second run (the owner's next video, 22 Dec 2026): every test green again; test 4 read `58 37 00 01 FF 00`
("X7", count 1, and the first run's test byte `FF` -> `00`): **the SRAM kept the first run's bytes**, and this run
wrote RUN 2.

The third run, after the power was off: every test green, but test 4 read `B6 C3 EA B2 72 E2`, NO MARK - **the bytes at
offset 0xF800 were not kept through the power-off.** 0xF800 is outside the 32 KB the header declares (32 KB of odd
bytes from 0x200001 is 16 KB: offsets 0-0x3FFF), so it says nothing yet about the declared area, where a game saves.
Run 7A08 (X7PROBE2.32X) marks three offsets - 0 (where a game saves), 0x3FFA (the end of the declared area), 0xF800
(outside) - each line `@offset bytes RUNS n -> n+1`.

Run 7A08 (22 Dec 2026, the owner's videos): first run every test green, all three offsets `FF FF FF FF`, NO MARK,
written and read back (`-> 1`). Then the power off and on, the probe started again from the menu: every test green,
but **all three offsets lost their marks** - `@0000 59 77 F1 17`, `@3FFA FC 11 9B B2`, `@F800 46 C3 4B B1`, NO MARK.

**Result: on the X7, with this header (`SEGA SSF`, 4 MB, `RA` 0x200001-0x207FFF), the odd bytes of bank 31's upper
256 KB keep their contents through a reset but not through a power-off** - not even inside the declared 32 KB. After the
power-off they read as uninitialised memory (neither `FF` nor the run's bytes), so the menu did not load a save file
into them either. The Sega CD's backup RAM (where there is a Sega CD), a file on the card, or the X7's standard save RAM
(not probed here) are the other places. **Not tried (29 Dec 2026, the owner's point):** the instructed way to save, the
reset button and the menu *before* the power goes off. The menu writes saves to the card then, and may do so for this area
too: the notes of 7A08 name only the power-off. Measured on one X7 with one SD card.

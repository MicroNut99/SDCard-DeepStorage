#!/bin/bash
# x7probe/build.sh - the Mega EverDrive X7 probe (run from the EverDrive's menu, 32X attached, no disc)
#   bash build.sh                 -> out/X7PROBE.32X (4 MB: the probe in bank 0, a pattern in banks 1-7)
#   NONCE=0x5A5A bash build.sh    a chosen nonce (default: from the clock); it shows top right on screen
#   ROOTDIR= / SEGA_TOOLCHAIN=    the toolchain (sh-elf and m68k-elf under it, ldscripts/)
# What it answers: src/main.c's first comment.  README.md says how to read the screen.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
if [ -n "${SEGA_TOOLCHAIN:-}" ]; then ROOTDIR="$SEGA_TOOLCHAIN"; fi
ROOTDIR="${ROOTDIR:-/opt/toolchains/sega}"
[ -x "$ROOTDIR/sh-elf/bin/sh-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFF )))}"
[ "$NONCE" != 0x0000 ] || NONCE=0x1234
make -C "$HERE" clean > /dev/null
make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE"
mkdir -p "$HERE/out"
python3 "$HERE/tools/pad_markers.py" "$HERE/x7p.32x" "$NONCE" "$HERE/out/X7PROBE.32X" 7
make -C "$HERE" clean > /dev/null
ls -l "$HERE/out/"

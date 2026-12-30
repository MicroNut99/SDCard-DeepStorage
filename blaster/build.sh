#!/bin/bash
# blaster/build.sh - the probe for RetroStage's Genesis / Sega Blaster: out/BLASTER1.BIN, 16 MB, to be written by the RetroBlaster
#   NONCE=0x5E70 bash build.sh    a chosen run number; BANKS=16 for an 8 MB cart, 8 for 4 MB
set -e
cd "$(dirname "$0")"
ROOTDIR="${SEGA_TOOLCHAIN:-${ROOTDIR:-/opt/toolchains/sega}}"
[ -x "$ROOTDIR/sh-elf/bin/sh-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFE )))}"
mkdir -p out build; make clean > /dev/null
make ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" build/probe.32x
python3 tools/make_rom.py build/probe.32x "$NONCE" out/BLASTER1.BIN "${BANKS:-32}"

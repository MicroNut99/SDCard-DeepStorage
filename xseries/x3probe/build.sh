#!/bin/bash
# x3probe/build.sh - the Mega EverDrive X3 probe for a Genesis with no 32X: one ROM and its data file, for one folder on the card
#   bash build.sh              -> out/X3PROBE/X3PROBE.BIN (4 MB), X3SDDATA.DAT
#   NONCE=0x5E50 bash build.sh    a chosen run number; it is on the screen's first line
#   ROOTDIR= / SEGA_TOOLCHAIN=    the toolchain (m68k-elf under it)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOTDIR="${SEGA_TOOLCHAIN:-${ROOTDIR:-/opt/toolchains/sega}}"
[ -x "$ROOTDIR/m68k-elf/bin/m68k-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFE )))}"
[ $((NONCE)) -ne 0 ] || NONCE=0x1234
O="$HERE/out/X3PROBE"; mkdir -p "$O"
make -C "$HERE" clean > /dev/null
make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE"
python3 "$HERE/../x5probe/tools/pad_markers.py" "$HERE/build/x3probe.bin" "$NONCE" "$O/X3PROBE.BIN" 7
python3 "$HERE/../x5probe/tools/make_data.py" "$O/X3SDDATA.DAT"
ls -l "$O/"

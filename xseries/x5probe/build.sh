#!/bin/bash
# x5probe/build.sh - the Mega EverDrive X5 probe: three ROMs and their data file, for one folder on the sdcard
#   bash build.sh                 -> out/X5PROBE/X5PROBEA.32X, B, C (4 MB each), X5SDDATA.BIN
#   ONLY=C bash build.sh          one of them
#   NONCE=0x5A5A bash build.sh    a chosen run number for A (B and C get the next two); it is on the screen's first line
#   ROOTDIR= / SEGA_TOOLCHAIN=    the toolchain (sh-elf and m68k-elf under it)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
if [ -n "${SEGA_TOOLCHAIN:-}" ]; then ROOTDIR="$SEGA_TOOLCHAIN"; fi
ROOTDIR="${ROOTDIR:-/opt/toolchains/sega}"
[ -x "$ROOTDIR/sh-elf/bin/sh-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFE )))}"
[ $((NONCE)) -ne 0 ] || NONCE=0x1234
O="$HERE/out/X5PROBE"
mkdir -p "$O"
for P in A B C; do
  if [ -n "${ONLY:-}" ] && [ "$ONLY" != $P ]; then NONCE=$(printf '0x%04X' $(( (NONCE + 1) & 0xFFFF ))); continue; fi
  make -C "$HERE" clean > /dev/null
  make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" PROBE=$P
  python3 "$HERE/tools/pad_markers.py" "$HERE/x5probe.32x" "$NONCE" "$O/X5PROBE$P.32X" 7
  cp "$HERE/x5probe.elf" "$HERE/out/x5probe$P.elf"; cp "$HERE/src-md/m68k.elf" "$HERE/out/m68k$P.elf"
  NONCE=$(printf '0x%04X' $(( (NONCE + 1) & 0xFFFF )))
done
make -C "$HERE" clean > /dev/null
python3 "$HERE/tools/make_data.py" "$O/X5SDDATA.BIN"
ls -l "$O/"

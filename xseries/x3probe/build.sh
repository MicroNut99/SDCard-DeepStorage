#!/bin/bash
# x3probe/build.sh - the Mega EverDrive X3 probes for a Genesis with no 32X: a ROM and its data file each, for one folder on the card
#   bash build.sh              -> out/X3PROBE/X3PROBE.BIN (4 MB), X3SDDATA.DAT
#   ROM=speed bash build.sh    -> out/X3SPEED/X3SPEED.BIN (4 MB), X3WDATA.DAT
#   SRAM=0                     (speed) no save RAM in the header: ares runs a SEGA SSF ROM as an EverDrive's only without it
#   NONCE=0x5E50 bash build.sh    a chosen run number; it is on the screen's first line
#   ROOTDIR= / SEGA_TOOLCHAIN=    the toolchain (m68k-elf under it)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOTDIR="${SEGA_TOOLCHAIN:-${ROOTDIR:-/opt/toolchains/sega}}"
[ -x "$ROOTDIR/m68k-elf/bin/m68k-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFE )))}"
[ $((NONCE)) -ne 0 ] || NONCE=0x1234
ROM="${ROM:-main}"; [ $ROM = speed ] && N=X3SPEED || N=X3PROBE
O="$HERE/out/$N"; mkdir -p "$O"
make -C "$HERE" clean > /dev/null
make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" ROM=$ROM SRAM="${SRAM:-1}"
python3 "$HERE/../x5probe/tools/pad_markers.py" "$HERE/build/x3probe.bin" "$NONCE" "$O/$N.BIN" 7
if [ $ROM = speed ]; then python3 "$HERE/../../writeprobe/tools/make_data.py" x "$O/X3WDATA.DAT"
else python3 "$HERE/../x5probe/tools/make_data.py" "$O/X3SDDATA.DAT"; fi
ls -l "$O/"

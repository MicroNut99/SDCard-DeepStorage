#!/bin/bash
# writeprobe/build.sh - the sdcard write probes: for the X7 / X5 and for the PRO, each a folder for the sdcard's root
#   bash build.sh                 -> out/XWRITE/XWRITE1.32X + XWDATA.BIN, out/PROWRITE/PROWRITE1.32X + PWDATA.BIN
#   ONLY=x | ONLY=pro             one of them
#   ONLY=path                     out/PROTEST2.32X alone: does the PRO tell a game its own path, and which firmware is it?
#   ONLY=music                    out/TRMUSIC/: a game's music played while the cart loads (src/main_music.c), with ../rbf/kit7's core
#   V=2                           the number in the ROMs' names
#   NONCE=0x5A5A                  a chosen run number (the PRO's is one more); it is on the screen's first line
#   ROOTDIR= / SEGA_TOOLCHAIN=    the toolchain (sh-elf and m68k-elf under it)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
if [ -n "${SEGA_TOOLCHAIN:-}" ]; then ROOTDIR="$SEGA_TOOLCHAIN"; fi
ROOTDIR="${ROOTDIR:-/opt/toolchains/sega}"
[ -x "$ROOTDIR/sh-elf/bin/sh-elf-gcc" ] || { echo "*** no toolchain at $ROOTDIR (set ROOTDIR= or SEGA_TOOLCHAIN=)"; exit 1; }
NONCE="${NONCE:-$(printf '0x%04X' $(( $(date +%s) & 0xFFFE )))}"
[ $((NONCE)) -ne 0 ] || NONCE=0x1234
V="${V:-1}"
if [ "${ONLY:-}" = path ]; then
  V=2; mkdir -p "$HERE/out"; make -C "$HERE" clean > /dev/null
  make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" CART=path
  python3 "$HERE/tools/pad_markers.py" "$HERE/probe.32x" "$NONCE" "$HERE/out/PROTEST$V.32X" 1
  make -C "$HERE" clean > /dev/null; ls -l "$HERE/out/PROTEST$V.32X"; exit 0
fi
if [ "${ONLY:-}" = music ]; then
  O="$HERE/out/TRMUSIC"; mkdir -p "$O"; make -C "$HERE" clean > /dev/null
  make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" CART=music
  python3 "$HERE/tools/pad_markers.py" "$HERE/probe.32x" "$NONCE" "$O/TRMUSIC$V.32X" 7
  cp "$HERE/probe.elf" "$HERE/out/probe_music.elf"; cp "$HERE/src-md/m68k.elf" "$HERE/out/m68k_music.elf"
  make -C "$HERE" clean > /dev/null
  python3 "$HERE/tools/make_data.py" load "$O/LOAD.BIN"
  python3 "$HERE/tools/make_tune.py" "$O/TUNE.BIN"
  cp -f "$HERE/../rbf/kit7/mega-pro.rbf" "$O/mega-pro.rbf"; ls -l "$O/"; exit 0
fi
for C in x pro; do
  if [ $C = x ]; then O="$HERE/out/XWRITE"; R=XWRITE$V.32X; D=XWDATA.BIN; else O="$HERE/out/PROWRITE"; R=PROWRITE$V.32X; D=PWDATA.BIN; NONCE=$(printf '0x%04X' $((NONCE + 1))); fi
  [ -z "${ONLY:-}" ] || [ "$ONLY" = $C ] || continue
  mkdir -p "$O"
  make -C "$HERE" clean > /dev/null
  make -C "$HERE" ROOTDIR="$ROOTDIR" PACK_NONCE="$NONCE" CART=$C
  python3 "$HERE/tools/pad_markers.py" "$HERE/probe.32x" "$NONCE" "$O/$R" 7
  cp "$HERE/probe.elf" "$HERE/out/probe_$C.elf"; cp "$HERE/src-md/m68k.elf" "$HERE/out/m68k_$C.elf"
  make -C "$HERE" clean > /dev/null
  python3 "$HERE/tools/make_data.py" $C "$O/$D"
  ls -l "$O/"
done

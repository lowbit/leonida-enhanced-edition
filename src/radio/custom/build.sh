#!/bin/bash
# build.sh <game folder> <output folder>, from src/: radiocustom.elf for one version of the game. Needs the PS5 payload
# SDK (PS5_PAYLOAD_SDK) and nasm.
set -e
GAME=$1 OUT=$2
cave() {   # assembly source, name of the string
  nasm $(python3 game_addr.py "$GAME" --nasm) -f bin -o "$OUT/$1.bin" "radio/custom/$1.asm"
  printf '#define %s "%s"\n' "$2" "$(xxd -p "$OUT/$1.bin" | tr -d '\n')" > "$OUT/$1.h"
}
cave offcave OFF_CAVE
cave skipcave SKIP_CAVE
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -Wall -Wextra -O2 -I. -I"$GAME" -I"$OUT" -o "$OUT/radiocustom.elf" radio/custom/radiocustom.c

#!/bin/bash
# build.sh <game folder> <output folder>, from src/: the radio's code that runs in the game, for one version of it.
#   ri.c   -> <out>/ri_cave.h      radio inject code (own memory block 0xE802600; station bitmap 0xE802C00)
#   icon.c -> <out>/ri_iconhook.h  one-shot image + texture helper thread at RI_ICONHOOK (RADIO-INJECT.md sec. 7)
set -e
GAME=$1 OUT=$2
FLAGS="-Os -ffreestanding -fpie -fvisibility=hidden -mno-red-zone -fno-asynchronous-unwind-tables -fno-stack-protector
  -fno-builtin -fno-math-errno -fno-jump-tables -fno-tree-vectorize -mno-avx -fcf-protection=none"
part() {   # source, link script, header, array name
  gcc $FLAGS -c "radioinject/$1.c" -o "$OUT/$1.o"
  ld -T "radioinject/$2" $(python3 game_addr.py "$GAME" --ld) -o "$OUT/$1.elf" "$OUT/$1.o"
  objcopy -O binary -j .text "$OUT/$1.elf" "$OUT/$1.bin"
  python3 -c "import sys; b=open('$OUT/$1.bin','rb').read(); print('/* radioinject/$1.c, build.sh */\n#define $4_LEN %d\nstatic const char $4_HEX[] = \"%s\";' % (len(b), b.hex()))" > "$OUT/$3"
}
part ri link.ld ri_cave.h RI_CAVE
part icon icon.ld ri_iconhook.h RI_ICONHOOK

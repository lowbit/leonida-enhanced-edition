#!/bin/bash
# build.sh <game folder> <output folder>, from src/: the radio's code that runs in the game, for one version of it.
#   ri.c   -> <out>/ri_cave.h      radio inject code (own memory block 0xE802600; station bitmap 0xE802C00)
set -e
GAME=$1 OUT=$2
FLAGS="-Os -ffreestanding -fpie -fvisibility=hidden -mno-red-zone -fno-asynchronous-unwind-tables -fno-stack-protector
  -fno-builtin -fno-math-errno -fno-jump-tables -fno-tree-vectorize -mno-avx -fcf-protection=none"
gcc $FLAGS -c radioinject/ri.c -o "$OUT/ri.o"
ld -T radioinject/link.ld $(python3 game_addr.py "$GAME" --ld) -o "$OUT/ri.elf" "$OUT/ri.o"
objcopy -O binary -j .text "$OUT/ri.elf" "$OUT/ri.bin"
python3 -c "b=open('$OUT/ri.bin','rb').read(); print('/* radioinject/ri.c, build.sh */\n#define RI_CAVE_LEN %d\nstatic const char RI_CAVE_HEX[] = \"%s\";' % (len(b), b.hex()))" > "$OUT/ri_cave.h"

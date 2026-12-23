#!/bin/bash
# tests/run.sh [game/<version> ...], from anywhere: compiles and runs the host tests for each version of the game (all
# without an argument). A test that says "needs: X" near its top is skipped where the version leaves X out: a part
# (HAS_... 0) or a patch group (LEFT_OUT). One that says "with: <folder>" is linked with the library there (inc/, src/).
# NEW_ELF and OLD_ELF, when set, are the unpacked eboots of 01.003.001 and 01.002.001 for the two tests that compare with
# them (test_game_build, test_colorfilter). CC and CFLAGS can be given too.
cd "$(dirname "$0")/.." || exit 1
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
bad=0 ran=0 skipped=0
[ $# = 0 ] && set -- game/*
for game in "$@"; do
  version=$(basename "$game")
  case $version in 01.003.001) elfs=("$NEW_ELF" "$OLD_ELF");; 01.002.001) elfs=("$OLD_ELF" "$NEW_ELF");; esac
  for t in tests/test_*.c; do
    name=$(basename "$t" .c) args=() why=
    with=$(sed -n 's/.*with: \([^ ]*\) .*/\1/p' "$t")
    for need in $(sed -n 's/.*needs: \([A-Za-z0-9_ ]*\).*/\1/p' "$t"); do
      case $need in HAS_*) pattern="^#define $need 0";; *) pattern=" $need\[\] = LEFT_OUT;";; esac
      grep -q "$pattern" "$game"/data_*.h && why="$why $need"
    done
    if [ -n "$why" ]; then echo "skip $version $name: not in this build:$why"; skipped=$((skipped + 1)); continue; fi
    case $name in test_game_build|test_colorfilter) [ -n "$NEW_ELF" ] && [ -n "$OLD_ELF" ] && args=("${elfs[@]}");; esac
    ran=$((ran + 1))
    if ${CC:-cc} -std=c11 -Wall -Wextra -Werror -O2 $CFLAGS -I. -Itests/inc -I"$game" "$t" ${with:+-I$with/inc -I$with/src $with/src/*/*.c} -o "$out/$name" -lm >"$out/log" 2>&1 && "$out/$name" "${args[@]}" >>"$out/log" 2>&1
    then echo "ok   $version $name: $(tail -1 "$out/log")"
    else echo "FAIL $version $name"; cat "$out/log"; bad=1; fi
  done
done
echo "$ran host tests run, $skipped skipped, failed: $bad"
exit $bad

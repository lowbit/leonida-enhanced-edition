# Leonida 2.1.1 for GTA VI 01.003.001

This build is for GTA VI 01.003.001 only, tested on `PPSA38500`. Players on
01.002.001 stay on 1.2.0.

Both versions have the same title ID. Before applying changes, Leonida compares
three unmodified portions of the game code with the bytes in
[`game_build.h`](../game_build.h). All three must match. The title IDs
`PPSA01547` and `PPSA29660` (listed there too) are accepted only through the
same check; a user confirmed 2.0.0 on `PPSA01547`, `PPSA29660` is not tested. The radio player and the Custom station tool
run the check too before they write to the game.

## State

[`PORTED`](../patches.h) lists every setting group this build applies. All
of them were applied and read back on the console with 01.003.001, except the
PS5 Pro presets and PSSR auto exposure (no PS5 Pro to test on). What was seen
working in the game is the README's Tested column. Not checked: Gyro aim with
the controller moved, First person FOV values, and the game's own hidden
settings rows.

New in 2.1 and seen working on the console: Weather and Time of Day, the Water sun fix (all four shaders found), Menu
Music, the cash steps at an ATM and in BuckMe, the Cash Keypad, No clothing, Gore dead bodies, Dismemberment at 100, No Motion Blur and No depth
of field switched live, and Smooth steering's plain stick while hot-wiring.
The Weather fix released a stuck pin after 24 game hours, with the clock pushed forward in steps. Explosion
dismemberment only has its byte checked: no explosion close to a person was seen.

The settings tab has a row for every option: 48 rows in eight sections,
132 label keys. [tabrows.py](tabrows.py) adds 28 rows to the
relocated 1.2.0 data, gives the seven Gyro rows one description each and No Motion Blur a new one.
Weather and Time of Day are own rows ([world_rows.h](../world_rows.h)):
the two game settings their 1.2.0 versions borrowed stay untouched.

The [new memory map](caves.map) covers this build. External mod overlaps
reported by `--compat` apply only to the [old map](../caves.map) of 01.002.001.

Other mods use the same gaps at the end of the code. Before writing, a group whose place holds another mod's code is
left out, and the player is told which one. While the game runs, [cave_guard.h](../cave_guard.h) looks once a second
and takes Leonida's hooks out when a mod switched on later wrote over the code they jump to. The tab's own code and Freecam
run from the own memory block, and 120 Hz and the block's loader from a gap the known CheatRunner cheats leave free.

## Offline checks

Run from the repository root in a Linux build environment with Python 3,
NASM and a C compiler. The optional `--compiled` comparison requires GCC and
binutils matching the project build image.

```sh
python3 -B src/check_caves.py --report
python3 -B src/port/check_asm.py --compiled
for test in src/tests/test_*.c; do
    output="/tmp/$(basename "$test" .c)"
    cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc "$test" -o "$output" && "$output" || exit 1
done
```

For a local comparison, supply the two ELF extracts in **new, old** order.
Use the original scan of the 1.2.0 source for the layout check. Its line
numbers belong to that tag. Keep the game files and scan outside this repository.

```sh
/tmp/test_game_build /path/to/01.003.001/eboot.elf /path/to/01.002.001/eboot.elf
git show v1.2.0:src/patches.h | python3 -B src/port/layout.py - /path/to/sites.csv --verify src/patches.h
python3 -B src/port/check_live.py /path/to/01.003.001/eboot.elf
```

`check_live.py` decodes every code line a LEONIDA row switches while the game runs (with objdump) and checks that
no thread stopped at an instruction boundary can be left inside a changed instruction, in either direction. It checks
the hooks cave_guard.h takes out the same way. Add a
group to its `LIVE` table when a row starts switching it live.

After a change to the rows in `tabrows.py`, the same command with `--write src/patches.h` instead of `--verify`
puts the tab data, the row defines and the row list pointer into patches.h and then verifies them.

The tab's data holds pointers into the game, written for the address the game loads at up to firmware 13
(0x400000). From firmware 14 it loads somewhere else on every start, so [tab_base.h](../tab_base.h) adds the difference
to exactly those pointers when a line is written. [tab_pointers.py](tab_pointers.py) works out where they are from
patches.h; `make` checks that `tab_pointers.h` still matches. After a change to the tab's data, run it with `--write`.

The comparison covers 136 candidate rows, six pacing rows and two alternate
vignette rows. Of those, 134 have original bytes in the target file. The
remaining 10 expect zero-filled padding at the end of the code segment.
Only a live check can confirm that padding. Some options share addresses,
so the row count includes repeats. The assembly check compares rebuilt bytes
with the header, including some disabled features. These tests cannot confirm
game behavior.

The ten deferred settings that use the shared block, the colour filter,
Dismemberment, the World rows' hook and the cash screens' hook have a separate check. Of 191 rows, 35
have file bytes and 156 expect runtime storage. The ATM and colour filter tests
use simulated data. Confirm the installed executable matches the offline
extract before relying on these comparisons.

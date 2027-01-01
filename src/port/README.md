# One Leonida for several versions of GTA VI

This build is for GTA VI 01.003.001 and 01.002.001, both tested on `PPSA38500`.

Both versions have the same title ID. Before applying changes, Leonida compares
three unmodified portions of the game code with the bytes in
`game/<version>/build.h`. All three must match. The title IDs
`PPSA01547` and `PPSA29660` ([`game_build.h`](../game_build.h)) are accepted only through the
same check; a user confirmed 2.0.0 on `PPSA01547`, `PPSA29660` is not tested. The radio player and the Custom station tool
run the check too before they write to the game.

## How the versions fit together

`main.c` runs once, whatever the version: lock, log, waiting for the game, the version check. It hands the game to the core
for that version. A core is `vipatch.c` with everything it includes, compiled once per folder in `src/game/`:

| File in `game/<version>/` | What is in it |
|---|---|
| `build.h` | version, `GAME_READY`, the three code windows |
| `shared.h` | addresses the frame and several parts use |
| `data_code.h`, `data_tab.h`, `data_world.h`, `data_radio.h`, `data_clothes.h`, `data_cash.h` | one part each: its addresses, the values that differ between versions, its patch lines |
| `data_log.h` | what only the log reads: frame counter, criminal profiles. `HAS_DATA_LOOK 1` in `data_code.h` marks a version the maintainers cannot run: there [`look.h`](../look.h) compares every place before the first write, and [`safe_start.h`](../safe_start.h) leaves everything but the tabs and the Close game fix off after a start that crashed |
| `caves.map` | who owns which bytes of the free text and bss tails. The own memory block is the same in every version: [`src/caves.map`](../caves.map) |
| `asm/<name>.asm` | only where a cave's code differs from `src/asm/<name>.asm` |

Every address of the game has a name there. The C code includes the headers; assembly, link scripts and checks get the
same names from [`game_addr.py`](../game_addr.py). A version leaves something out like this:

- a patch group: `= LEFT_OUT`. Its setting is off, the line in settings.txt stays.
- a whole part: `#define HAS_... 0`. Its code is not compiled, [`left_out.h`](../left_out.h) stands in for it.
- a row of the LEONIDA tabs: `#define NO_ROW_<key> 1` in any header of the folder, the key as in `NEEDS` of
  [tabrows.py](tabrows.py), then `layout.py --write` (below). A row without its code is named by `layout.py`, and refused
  once `GAME_READY` is 1. A text that is not true for a version goes in `TEXTS` there.

`GAME_READY 0` in `build.h` keeps the whole version switched off, however much of it is filled in: the game is left alone
and the player is told which versions the build is for. It becomes 1 in a test build, and for good once every part is in and tested. The release
workflow stops when the versions with a 1 are not the ones in the README's first bold sentence, or when the text for Payload Manager
([pldmgr_catalog.py](../../.github/scripts/pldmgr_catalog.py)) does not name them ([check_release.py](check_release.py)).

**A test build for a few people needs no tag.** Every `v*` tag makes a release that GitHub shows as the latest one, and Payload
Manager offers it to everybody who added the source. So build the file with `build/build.sh`, give it a name that says what it is
(`leonida-ee-3.0.0-test1.elf`) and send it with its SHA-256 directly, for example as a zip in the issue the testers answer in. The
first line of `payload.log` has the build's number, which tells a test file from the release.

An address nobody has looked up is simply not in the folder: whatever needs it does not build. Never put a zero or the
other version's value there. `check_caves.py` refuses

- a zero, and a number the other version has: the same name with the same value, or the same address under any name or in
  a patch line. A number that really is the same says "same in every version" in its comment;
- an address not written as `0x...u`, or as a sum. The headers hold numbers in four forms only: a `#define`, an enum value,
  a patch line `{0x<rva>, <length>, "<original>", "<new>"}` and bytes in a `uint8_t` array. Constants, macros with arguments
  and enum values without a number are refused, and so is a patch line written in another way;
- a real group with as many lines as `LEFT_OUT` has: the code would take it for a left-out one;
- a part that is on while all its groups are `LEFT_OUT`;
- an address of the game in the shared code. There, a hex number that is none is a run of set bits (a size, a mask) or is
  written with all 8 digits (a hash, a float), and a decimal one is divisible by 100.

The number of lines of a group may differ between versions, the code counts them (`N_LINES`). The groups it takes apart
by line number have a fixed shape, checked by the `SHAPE` lines in [`patches.h`](../patches.h).

No check sees a wrong address that looks right and has no original bytes, or a wrong small number (an offset in an
object, a register): those are compared by hand in both programs.

## State

For 01.003.001 this build applies every setting group of [`patches.h`](../patches.h). All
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

The two settings tabs have a row for every option: LEONIDA 49 rows in eight sections, LEONIDA PLAY 20 in six,
194 label keys. [layout.py](layout.py) makes the tabs of every
version from 1.2.0's one, its code included ([tab_list.asm](../asm/tab_list.asm), which puts the tabs in, and [row_field.asm](../asm/row_field.asm) for the rows with a picture beside their text, `PICTURES` in tabrows.py, are new); [tabrows.py](tabrows.py) adds 49 rows to the relocated data, gives the seven Gyro rows one description each and No Motion Blur a new one.
Weather and Time of Day are own rows ([world_rows.h](../world_rows.h)):
the two game settings their 1.2.0 versions borrowed stay untouched.

External mod overlaps are known for 01.002.001 only (`check_caves.py --compat`).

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
python3 -B src/port/check_base.py
bash src/tests/run.sh
```

All of them take every version, or the folders given (`src/game/01.003.001`). A test for a part a version leaves out is
skipped there.

`check_base.py` makes sure that nothing depends on where the console loads the game: up to firmware 13.60 that is always
0x400000, from 14.00 on another place at each start. Code may hold distances only. The tab's tables do hold pointers;
`g_names_ptrs` in `data_tab.h` lists them, and [tab_base.h](../tab_base.h) moves them to where the game is. A new pointer in the
tab gets into that list by `layout.py --write`. Anything else that looks like an address stops the build. It needs objdump.

For a comparison with the game itself, supply the unpacked eboots. **This is a fixed step before every release**: `make` and
GitHub cannot see wrong original bytes. The layout check needs the original scan of the 1.2.0
source; its line numbers belong to that tag. Keep the game files and the scan outside this repository.

```sh
NEW_ELF=/path/to/01.003.001/eboot.elf OLD_ELF=/path/to/01.002.001/eboot.elf bash src/tests/run.sh
for v in 01.003.001 01.002.001; do
  git show v1.2.0:src/patches.h | python3 -B src/port/layout.py - /path/to/sites.csv --verify src/game/$v/data_tab.h
done
python3 -B src/port/check_live.py src/game/01.003.001 /path/to/01.003.001/eboot.elf
```

`check_live.py` decodes every code line a LEONIDA row switches while the game runs (with objdump) and checks that
no thread stopped at an instruction boundary can be left inside a changed instruction, in either direction. It checks
the hooks cave_guard.h takes out the same way. Add a
group to its `LIVE` table when a row starts switching it live.

After a change to the rows in `tabrows.py`, the same command with `--write` instead of `--verify`
puts the tab data, the list of its pointers, the tab's code lines and the row defines into that file and then verifies them.
The game's Restore All and Restore Default set a row to 0 or off, or to what `DEFAULTS` there says. That is the game as it is without Leonida,
not what a new settings.txt has: a row that is on by default also goes into the list in `test_restore.c`, which looks at every row.

`test_game_build` compares every original byte of a version's patch lines with that version's file and expects zeros for lines
in free places; only the running game can confirm those. It also shows that each file is taken for its own version and
for no other. The assembly check compares rebuilt bytes with the lines. These tests cannot confirm game behavior. The ATM
and colour filter tests use simulated data. Confirm the installed executable matches the offline extract before relying on
these comparisons.

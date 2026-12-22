# Radio parts

`leonida-ee.elf` embeds two radio payloads and two in-game caves. All of them are built from this repository by
`make` (see `src/Makefile`), once per version of the game that has the radio (`HAS_RADIO 1` in its `data_radio.h`), into
`obj/<version>/`; nothing generated is committed.

| Built file | From | Header |
|---|---|---|
| `vi-radio.elf` (player: playlist, decoders, speaker service) | `radio/player`, `radio/svc`, `radio/CMakeLists.txt`, OnionHEN libraries in `third_party/onionhen` | `vi_radio_elf.h` |
| `radiocustom.elf` (Custom clone station, legacy `tv.txt` mode) | `radio/custom/build.sh` (nasm + SDK) | `radiocustom_elf.h` |
| radio inject cave | `radioinject/ri.c`, `radioinject/build.sh` (host gcc, ld, objcopy) | `ri_cave.h` |
| wheel icon hook | `radioinject/icon.c`, `radioinject/build.sh` | `ri_iconhook.h` |

`python3 fnv.py --header obj/<version>/vi_radio_elf.h obj/<version>/radiocustom_elf.h` prints size and FNV-1a 32 of the two ELFs; the payload log
shows the same value when it starts the player.

Checked on 2026-12-16: with VI-Patch 1.9.5's sources (before the rename) and the OnionHEN tree mounted at the path
ZiZc3's build used (`/home/chad/ps5/wallpaper/onionHEN`), this build, then on PS5 Payload SDK v0.42, gave both ELFs
byte for byte as VI-Patch committed them, and the two caves as committed. Our build mounts the checkout at `/src`, and
that path is part of the player (DT_RUNPATH and one `__FILE__` string), so the bytes differ from VI-Patch's. The image
now uses SDK v0.50, so the SDK code linked into both ELFs differs too.

Decoders in `radio/third_party/`: dr_flac / dr_mp3 / dr_wav (public domain or MIT-0) and stb_vorbis (public domain
or MIT); playlist cover images (`cover.png`, `cover.jpg`) with stb_image (public domain or MIT).

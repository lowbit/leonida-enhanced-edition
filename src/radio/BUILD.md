# Radio parts

`leonida-ee.elf` embeds the radio player and two in-game caves. All of them are built from this repository by `make`
(see `src/Makefile`) into `obj/`; nothing generated is committed.

| Built file | From | Header |
|---|---|---|
| `obj/vi-radio.elf`: the player (playlist, decoders), one for every version of the game | `radio/player`, `radio/third_party`, `player.h`, `phys_mem.h`, `proc_list.h` | `vi_radio_elf.h`, in `player.c` |
| `obj/<version>/`: radio inject cave | `radioinject/ri.c`, `radioinject/build.sh` (host gcc, ld, objcopy) | `ri_cave.h` |
| `obj/<version>/`: wheel icon hook | `radioinject/icon.c`, `radioinject/build.sh` | `ri_iconhook.h` |

The player is a process of its own. `player.c` starts it on the home screen, once, and it stays for every start of GTA VI;
it gets the addresses of the running version with the `attach` message (`radio/player/vi_radio.c` lists the messages).

`python3 fnv.py --header obj/vi_radio_elf.h` prints size and FNV-1a 32 of the player; the payload log shows the same value
when it starts the player.

Decoders in `radio/third_party/`: dr_flac / dr_mp3 / dr_wav (public domain or MIT-0) and stb_vorbis (public domain
or MIT); playlist cover images (`cover.png`, `cover.jpg`) with stb_image (public domain or MIT).

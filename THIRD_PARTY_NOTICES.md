# Third-party notices

Leonida Enhanced Edition contains, links or follows code and methods from the projects below. Each keeps its own
licence; the licence texts are in the files or folders named.

| What | Origin | Licence | Where it is used | Licence text |
|---|---|---|---|---|
| 120 Hz video-out method | [PS Patch System](https://github.com/illusionyy/ps-patch-system) by illusionyy | Apache-2.0 | `src/hz120/hzopen.asm` and the 120 Hz code in `src/vipatch.c` port its method | https://www.apache.org/licenses/LICENSE-2.0 |
| FOV and Ultrawide projection method | [Broadside-RT](https://github.com/Kemerd/Broadside-RT) (formerly VIctory-NVIDIA-RT) by Kemerd | GPL-3.0 | `src/asm/fov.asm`, `src/asm/uw_fov.asm` and their bytes in `src/patches.h` are derived from it | the GPL-3.0 text in `third_party/GPL-3.0.txt` |
| Gyro camera method | [Gyro4All](https://github.com/gfgerard/Gyro4All) by gfgerard | MIT | `src/gyro/` follows its method | the Gyro4All repository |
| Smooth steering | [GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control) by Diner0l, commit ccdcbcb | MIT | `src/asm/smooth_steer.asm` and its bytes in `src/patches.h` are a port of its steering code | `third_party/smooth-control/LICENSE` |
| Water sun fix | [GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix) by Diner0l, version 1.0.0 | GPL-3.0-or-later | `src/water_sun.h` is a port of it: the shader signatures, the replacement bytes, the search and the write order | the GPL-3.0 text in `third_party/GPL-3.0.txt` |
| FPS counter | [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) by Swordpdf | GPL-3.0 | `src/asm/fps_counter.asm` follows its patch "Built-in FPS counter": the switch, the place of the wrong numbers and the frame times to use instead | the GPL-3.0 text in `third_party/GPL-3.0.txt` |
| Prone | [VIVR](https://github.com/thenayr/vivr) by thenayr | GPL-3.0 | `src/asm/prone.asm` follows its prone patch: the place in the stance function, the double tap and its two times | the GPL-3.0 text in `third_party/GPL-3.0.txt` |
| Prone | [ProneRestored-VI](https://github.com/ItsReaperGirl/ProneRestored-VI) by ItsReaperGirl | GPL-3.0 | its finding what keeps a lying player from aiming in the game's code; `src/asm/prone_aim.asm` has none of its code | the GPL-3.0 text in `third_party/GPL-3.0.txt` |
| ATM cash steps | [hq-cash-control](https://github.com/Amirreza-HQ/hq-cash-control) by Amirreza-HQ, commit 3fc2822 (1.1.7) | MIT | `src/asm/cash_pad.asm`, `src/cash.h` and `src/cash_picker.h` follow its pad hook, its ATM and BuckMe picker fields | `third_party/hq-cash-control/LICENSE` |
| No Workout | [No-Workout](https://github.com/reallydrained/No-Workout) by reallydrained, cut from [OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) by jamesst20 | MIT | `src/workout.h` follows its way: the timers of strength and cardio in the script's record are moved ahead, levels are left alone. The steps to that record are known from [gta6-phone-menu](https://github.com/gabeparra/gta6-phone-menu) by gabeparra | `third_party/no-workout/LICENSE` |
| No clothing, gore rows | [VI-Patch](https://github.com/ZiZc3/VI-Patch) 1.9.5 by ZiZc3 | No licence file | `src/undress/` follows its No clothing 2.2; `gGD`, `gEXD`, `gDM` in `src/game/<version>/data_code.h` and `src/asm/gore_cut.asm` port its gore patches | none |
| Secure connection of the update check | [BearSSL](https://bearssl.org) 0.6 by Thomas Pornin | MIT | `src/update_check.c` uses it, linked into the payload | `third_party/bearssl/LICENSE` |
| dr_flac, dr_mp3, dr_wav | [dr_libs](https://github.com/mackron/dr_libs) by David Reid (mackron) | Public domain or MIT-0 | Radio player decoders, `src/radio/third_party/` | end of each file |
| stb_vorbis, stb_image | [stb](https://github.com/nothings/stb) by Sean Barrett | Public domain or MIT | Radio player: OGG decoder, cover images, `src/radio/third_party/` | end of each file |
| PS5 Payload SDK (crt, libc, stubs, headers) | [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) v0.50, its crt from commit `dfcd88c` | GPL-3.0 or later; files in `include/freebsd` BSD | Toolchain; its crt and libc objects are linked into every ELF | the SDK repository |

Methods credited without code taken: the 120 Hz timing idea from [Swordpdf/ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)
(GPL-3.0), and from it too that a row can show names through an option list the game does not use, and which lists those are;
frame-rate, resolution and motion blur research by [HSgod](https://github.com/HSgod/ps5-fpsunlocker-gta6).
The Close game fix byte comes from [Eizovoid/gta-vi-ps5-patches](https://github.com/Eizovoid/gta-vi-ps5-patches). The place
Uncensored changes was found by ZiZc3 (VI-Patch), and clearing only the two bits it needs is exploitizm's idea. The
idea for No Yellow Tint, to take the game's color temperature and tint, is keiranross's (nofilter). The
people who wrote or found something in VI-Patch and in Leonida Enhanced Edition are named in the
[credits of the 1.2.0 README](https://github.com/lowbit/leonida-enhanced-edition/blob/v1.2.0/README.md#credits). Thank you
all.

Run Anywhere: that an area's movement profile makes the walk, and the names of the slow ones, come from Sprint Indoors by Daniel210191 in
[Kerosene](https://github.com/ACDevkit/Kerosene) (MIT). The code is our own.

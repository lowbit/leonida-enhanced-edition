# Third-party notices

Leonida Enhanced Edition contains, links or follows code and methods from the projects below. Each keeps its own
licence; the licence texts are in the files or folders named.

| What | Origin | Licence | Where it is used | Licence text |
|---|---|---|---|---|
| libonion_proc, libonion_platform, libonion_elfldr, libNineS, i18n catalog, PS5 stubs | [OnionHEN](https://github.com/aydencharles/onionHEN) by aydencharles, commit 570dc82 | GPL-3.0 | Linked into the radio player (`vi-radio.elf`), which the payload embeds | `third_party/onionhen/LICENSE` |
| cJSON | [cJSON](https://github.com/DaveGamble/cJSON) by Dave Gamble, as shipped in OnionHEN | MIT | Part of libonion_platform | header of `third_party/onionhen/third_party/cjson/cJSON.cpp` |
| 120 Hz video-out method | [PS Patch System](https://github.com/illusionyy/ps-patch-system) by illusionyy | Apache-2.0 | `src/hz120/hzopen.asm` and the 120 Hz code in `src/vipatch.c` port its method | https://www.apache.org/licenses/LICENSE-2.0 |
| FOV and Ultrawide projection method | [Broadside-RT](https://github.com/Kemerd/Broadside-RT) (formerly VIctory-NVIDIA-RT) by Kemerd | GPL-3.0 | `src/asm/fov.asm`, `src/asm/uw_fov.asm` and their bytes in `src/patches.h` are derived from it | the GPL-3.0 text in `third_party/onionhen/LICENSE` |
| Gyro camera method | [Gyro4All](https://github.com/gfgerard/Gyro4All) by gfgerard | MIT | `src/gyro/` follows its method | the Gyro4All repository |
| Smooth steering | [GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control) by Diner0l, commit ccdcbcb | MIT | `src/asm/smooth_steer.asm` and its bytes in `src/patches.h` are a port of its steering code | `third_party/smooth-control/LICENSE` |
| Water sun fix | [GTA6-Water-Sun-Fix](https://github.com/Diner0l/GTA6-Water-Sun-Fix) by Diner0l, version 1.0.0 | GPL-3.0-or-later | `src/water_sun.h` is a port of it: the shader signatures, the replacement bytes, the search and the write order | the GPL-3.0 text in `third_party/onionhen/LICENSE` |
| ATM cash steps | [hq-cash-control](https://github.com/Amirreza-HQ/hq-cash-control) by Amirreza-HQ, commit 3fc2822 (1.1.7) | MIT | `src/asm/cash_pad.asm`, `src/cash.h` and `src/cash_picker.h` follow its pad hook, its ATM and BuckMe picker fields | `third_party/hq-cash-control/LICENSE` |
| No clothing, gore rows | [VI-Patch](https://github.com/ZiZc3/VI-Patch) 1.9.5 by ZiZc3 | No licence file | `src/undress/` follows its No clothing 2.2; `gGD`, `gEXD`, `gDM` in `src/game/<version>/data_code.h` and `src/asm/gore_cut.asm` port its gore patches | none |
| Secure connection of the update check | [BearSSL](https://bearssl.org) 0.6 by Thomas Pornin | MIT | `src/update_check.c` uses it, linked into the payload | `third_party/bearssl/LICENSE` |
| dr_flac, dr_mp3, dr_wav | [dr_libs](https://github.com/mackron/dr_libs) by David Reid (mackron) | Public domain or MIT-0 | Radio player decoders, `src/radio/third_party/` | end of each file |
| stb_vorbis, stb_image | [stb](https://github.com/nothings/stb) by Sean Barrett | Public domain or MIT | Radio player: OGG decoder, cover images, `src/radio/third_party/` | end of each file |
| PS5 Payload SDK (crt, libc, stubs, headers) | [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) v0.50 | GPL-3.0 or later; files in `include/freebsd` BSD | Toolchain; its crt and libc objects are linked into every ELF | the SDK repository |

Methods credited without code taken: the 120 Hz timing idea from [Swordpdf/ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)
(GPL-3.0); frame-rate, resolution and motion blur research by [HSgod](https://github.com/HSgod/ps5-fpsunlocker-gta6).
The Close game fix byte comes from [Eizovoid/gta-vi-ps5-patches](https://github.com/Eizovoid/gta-vi-ps5-patches). The place
Uncensored changes was found by ZiZc3 (VI-Patch), and clearing only the two bits it needs is exploitizm's idea. The
people who wrote or found something in VI-Patch and in Leonida Enhanced Edition are named in the
[credits of the 1.2.0 README](https://github.com/lowbit/leonida-enhanced-edition/blob/v1.2.0/README.md#credits). Thank you
all.

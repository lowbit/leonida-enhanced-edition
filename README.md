# Leonida Enhanced Edition

A payload that patches Grand Theft Auto VI on a jailbroken PS5 while the game runs: higher frame rate, 120 Hz,
weather and rain fixes, a radio station with your own music, extra camera and picture options, and a settings tab
in the game's own menu.

Leonida Enhanced Edition is a maintained continuation of [VI-Patch](https://github.com/ZiZc3/VI-Patch) by ZiZc3,
based on VI-Patch 1.9.5 and keeping its history. It adds the fixes from pull requests that were waiting upstream,
leaves out a few features (see "Changes from VI-Patch 1.9.5"), and builds every file it ships from this repository.

**Game version: GTA VI `PPSA38500` version 01.002.001 only.** Every patch checks the game's original bytes before it
writes anything; on any other version the patches are skipped and the log says so.

## Install

Use [PS5 Payload Manager](https://github.com/itsPLK/ps5-payload-manager) by itsPLK (the Y2JB autoloader bundles it):

1. Download `leonida-ee.elf` from the [latest release](https://github.com/lowbit/leonida-enhanced-edition/releases/latest).
   The release lists its SHA-256.
2. In Payload Manager, upload `leonida-ee.elf` and add it to the autoload list, after kstuff.
3. If VI-Patch is in your autoload list, take it out. Only one of the two can run (they use the same lock port and
   patch the same bytes); the second one to start reports that another copy is running and exits.
4. Reboot: autoload then starts Leonida Enhanced. Or, without a reboot, kill `vi-patch.elf` in Payload Manager and
   load `leonida-ee.elf` from there. VI-Patch's radio player (listed as `payload.elf`) can stay running: Leonida
   Enhanced stops it when GTA VI starts.
5. Start GTA VI. A notification lists how many patches went in.

Or add this source in Payload Manager (Settings, Manage Sources) to install and update it from there:
`https://github.com/lowbit/leonida-enhanced-edition/releases/latest/download/payloads.json`

Any other ELF loader works too: send `leonida-ee.elf` to it before you start the game. The payload stays running
and patches the game again at every start. An update only takes effect after the old payload process has ended
(a reboot, or killing it in Payload Manager).

## Settings

The payload keeps its files in `/data/leonida-ee/`:

- `settings.txt`: one line per patch, `name=1` on, `name=0` off. Read again every time GTA VI starts. Missing lines
  are added with their default. Lines of features Leonida Enhanced does not have are left alone and ignored.
- `fov.txt`, `freecam.txt`, `gyro.txt`, `colorfilter.txt`, `store.txt` and the row files (`gyrorows.txt`,
  `fpfovrow.txt`, `radiovol.txt`, `fovrow.txt`, `wxrow.init`, `tdrow.init`): written by the payload, explained in their
  own comment lines.
- `migrated.txt` (what the takeover from VI-Patch did), `migrate-retry.txt` (steps still to retry) and `wxrow.pin`
  (the Weather row's pin across a payload restart): the payload's own, leave them alone.
- `radio/`: music for the Custom station (MP3, FLAC, OGG, WAV). One folder level of playlists, each with an optional
  `cover.png` or `cover.jpg`. A folder called `radio` on a USB drive or on PS5 extended storage works too.
- `payload.log`: this session's log, every line with the time in the time zone named in its first line (the payload
  may only see UTC). `payload.log.1` is the session before.

**Coming from VI-Patch:** when `/data/vi-patch/vipatch.txt` exists and `/data/leonida-ee/migrated.txt` does not, the
payload copies VI-Patch's settings files over (`vipatch.txt` becomes `settings.txt`) and moves its `radio/` folder
(one rename, nothing is copied twice). A file that already exists in `/data/leonida-ee/` is never overwritten, except a
file whose copy failed, which is replaced when the copy is tried again. In the copied `settings.txt`, `Close game fix`
is turned on (VI-Patch wrote it as off by default); features Leonida Enhanced does not have are listed in a
notification if they were on. The log lists each step and a notification says it
happened. If a step fails, it is tried again at the next start; `migrated.txt` is written only once everything went
over, and stops the takeover from running again.

`/data/vi-patch/` is never deleted. It gets a `MOVED-TO-LEONIDA-EE.txt` note that says what happened. Delete the old
folder only when that note says you can: if anything is still only there (your music, when `/data/leonida-ee/radio`
already had files, a file that could not be copied, or a VI-Patch file not copied because Leonida Enhanced already
had its own), the note lists it.

Most options can also be changed in the game: **Settings > LEONIDA** (needs "Unlock hidden settings", on by default).

**Web settings (before you start the game):** while the payload runs, open `http://<PS5 IP>:1986/` in a browser on
the same network, or use the **Leonida Enhanced Edition** tile on the home screen. The page switches the mods that must
be set **before GTA VI starts** (applied at the next game start; locked while the game runs), edits the Offline Store
text (`store.txt`), which applies within a second, and can **start GTA VI**. Mods that have their own row in the game's
settings (Settings > LEONIDA) are set there.

The home screen tile is added automatically when the payload starts and the tile is missing (tried up to three times,
15 s apart). **Remove home screen shortcut** on the page removes it and keeps it off until **Add to home screen**. When the payload is deleted in Payload
Manager while it runs, the payload notices within about 30 s and removes the tile itself (Payload Manager has no
uninstall hook, so a tile left from a payload deleted while it was not running stays: remove it with the PS5's own
Delete on the tile, or with the page button before you delete the payload).

API: `GET /api/settings` (the before-start patches, values, `live`), `POST /api/settings` with
`{"name":"60 FPS","value":1}` (409 while the game runs, 403 `in_game` for a patch switched in the game),
`GET /api/files` / `POST /api/files` with `{"store":"text"}` (at most 8 lines of 120 bytes),
`GET /api/status` (version, `game_running`, `shortcut`, `ip`, `port`), `GET`/`POST /api/shortcut`
(`{"action":"install"|"remove"}`), `POST /api/launch`. Requests from other sites (cross-origin) are refused.

Default `settings.txt`:

```ini
60 FPS=1
40 FPS=0
1080p=0
720p=0
First person=0
No Vignette=0
No depth of field=0
No lens flare=0
No Motion Blur=0
No Bloom=0
No Camera Shake=0
Freecam=0
Gyro aim=0
120 Hz=1
Custom radio=0
Skip intro logos=0
Weather fix=1
Rain fix=1
Close game fix=1
Remote Play vibration fix=0
PS5 preset on PS5 Pro with PSSR=0
PS5 preset on PS5 Pro with TAA=0
PSSR auto exposure=0
No Dark Edges=0
No criminal profile=0
Offline Store notice=0
Allow recording everywhere=0
Smooth steering=0
ATM cash steps=0
Unlock hidden settings=1
Ultrawide 21:9=0
Ultrawide 32:9=0
FOV=1
```

## Features

"Tested" is the result of the console tests of this release on a base PS5 (FW 13.00): "Yes (console)" when the
feature was seen working in the game, "Partly" with what was not covered, "Not yet" when it was not tried.

| Feature | Key (default) | What it does | Tested |
|---|---|---|---|
| 60 FPS | `60 FPS` (on) | Removes the 30 fps cap. | Yes (console; frame time read back, pacing on a TV not judged) |
| 40 FPS | `40 FPS` (off) | A steady 40 fps; needs 120 Hz output. When 120 Hz does not come on (120 Hz off, a 60 Hz screen, or the payload loaded after GTA started), 40 FPS is left out and the game keeps its own 30. Use 60 FPS or 40 FPS, not both. | Partly: applied with 120 Hz on and the frame time read back; left out as described with 120 Hz off and after a late load; a screen without 120 Hz not tried; how it feels on a TV not judged yet |
| 120 Hz | `120 Hz` (on) | The payload switches the video output to 120 Hz itself, so 60 fps frames are paced evenly. The screen must support 120 Hz, and the payload must be running before GTA starts. | Yes (console); with HDR on not tested yet |
| 1080p / 720p | `1080p`, `720p` (off) | Render at 1080p or 720p instead of 1440p, for a steadier frame rate. Use one. | Partly: 720p applied (log only); 1080p not tested |
| PS5 Pro preset (TAA / PSSR) | (off) | The base PS5 graphics preset on a PS5 Pro, for more fps. Use one. | Not yet (needs a PS5 Pro) |
| PSSR auto exposure | (off) | PS5 Pro with PSSR: less sky flashing when driving fast. Does nothing on a base PS5. | Not yet (needs a PS5 Pro; bytes checked on a base PS5) |
| Weather fix | `Weather fix` (on) | The weather follows the story chapter's season, as the game intends, instead of staying stuck. The payload also clears weather locks that scripts leave behind (an expired timed hold at once, a pinned weather after a save or a whole in-game day), never the weather you pick in the LEONIDA tab. | Partly: story season and the LEONIDA Weather row tested; clearing a script's leftover weather (expired hold, after a save, after a whole in-game day) not seen in this build's tests |
| Rain fix | `Rain fix` (on) | Rain days and Shower weather get their rain clouds back, so rain falls at the strength the game sets. | Partly: the 24 weather types change in memory and Rain rains; Shower and a season rain day not watched |
| Close game fix | `Close game fix` (on) | Closing the game from the PS menu after loading a save no longer hangs with CE-108255-1. | Yes (console) |
| Remote Play vibration fix | (off) | Controller vibration works over Remote Play. | Yes |
| First person | (off) | R3 + D-pad Right switches between first and third person. | Partly: on foot; in a car and with weapons not tried |
| Freecam | (off) | R3 + D-pad Left: a free camera; speed kept in `freecam.txt`. | Yes (console) |
| Gyro aim | (off) | Aim by turning the controller while aiming with L2 and a weapon up. Rows in Settings > LEONIDA > Camera. | Yes |
| FOV and First Person FOV | `FOV` (on) | Turns the FOV patch on (applied when the game starts). Third-person and first-person field of view are then set in the game and change live. | Partly: third-person FOV yes; First Person FOV row kept over a restart, zoom not checked |
| Ultrawide 21:9 / 32:9 | (off) | For ultrawide monitors set to stretch. Third-person FOV is off while it is on. | Yes |
| Unlock hidden settings | (on) | The game's hidden settings rows (first-person camera, aim and look) and the LEONIDA tab. Left out, with a notification, when another mod already uses the memory the tab's tables go into (LPZ-Framegen writes there). | Partly: the LEONIDA tab yes; the game's own hidden rows not checked |
| Color filter | tab rows | Eleven color looks, Settings > LEONIDA > Picture ([screenshots](images/color-filter)). | Partly: 11 of 11 presets found, three seen in game; cutscenes not checked |
| No Vignette, No Dark Edges, No depth of field, No lens flare, No Bloom, No Motion Blur, No Camera Shake | (off) | Picture options; most can be switched live in the LEONIDA tab. | Yes |
| Skip intro logos | (off) | Skips the Rockstar logo movie. | Yes (console) |
| No criminal profile | (off) | Crimes no longer lower the criminal profile. | Yes |
| Offline Store notice | (off) | Offline only: Store in the pause menu shows the text of `store.txt` instead of an empty page and a network error, and its dot is hidden ([screenshots of the dot](images/store)). | Yes (console) |
| Allow recording everywhere | (off) | The game never pauses PS5 recording or blocks screenshots. | Partly: no recording pause on the Store page; cutscenes not checked |
| Smooth steering | (off) | In a vehicle, small stick movements steer more gently; full lock is unchanged. On foot nothing changes. If PS Patch System already loaded Diner0l's XML, the payload leaves it in place, unless another mod has overwritten its memory. | Yes (console; a road drive in a car with turns, curve read back while driving, stock on foot, the XML kept or taken over); bikes, boats and aircraft not tried yet |
| ATM cash steps | (off) | At an ATM the amount moves in fixed steps instead of speeding up: D-pad Left / Right $1, L1 / R1 $100, L2 / R2 $1,000; hold a button to repeat at a steady pace. The ATM text names the keys (English game text only). Only the amount you pick changes; the game does the transaction. The payload can take up to about 10 s to find an ATM's first amount screen; until then the game's own steps apply. Not together with HQ Cash Control (the payload leaves the ATM to it when it runs). | Yes (console; withdraw and deposit to an exact amount, stops at the balance, the cash and $10, pause and PS menus over it, a save load, a payload restart and kill); not with HQ Cash Control or ps5-mvfg running, nor with a physical DualSense (Remote Play only) |
| Custom radio | `Custom radio` (off) | A Custom station with your music from `radio/`. In the wheel: R2 / L2 next and previous song, L3 next folder; L3 + D-pad Right / Left anytime. Needs Unlock hidden settings for song names and covers. | Partly: cars, a bike, the wheel, skips, playlists, payload restarts; passenger seat, playlist covers, a station list rebuild, aircraft and the Mud Club not tried |

The file `src/PPSA38500.xml` holds most of the same patches for
[PS Patch System](https://github.com/illusionyy/ps-patch-system) (copy it to `/data/user/patches/xml_prospero/`). Not
in it: 120 Hz, Rain fix, Custom radio, Unlock hidden settings, the FOV rows, Color filter, Offline Store notice,
Smooth steering, ATM cash steps, and the Weather fix's clearing of leftover weather. Without the payload's 120 Hz, 40 FPS from the XML runs at 20 on a
60 Hz output. The XML was not tried on the console for this release. Use the XML or the payload, not both.

## Known limits

- Only GTA VI `PPSA38500` version 01.002.001. On any other version the patches are skipped.
- Load the payload before you start GTA VI (autoload does that). Loaded after the game has started, it cannot turn
  on 120 Hz (so 40 FPS is left out too), and the Close game fix comes too late: Close Game can then end in
  CE-108255-1, so save first. A notification says so when this happens.
- The first time the radio wheel opens in a game, Custom can show The Vault's icon; the Custom icon is there from the
  next opening. Name, song line and hints are right from the start.
- A LEONIDA row's new value reaches the payload when you leave the settings menu, and a weather change takes effect
  once the pause menu is closed.
- While the Weather row is set, it wins over a weather a mission asks for. Set the row back to 0 for missions.
- The Offline Store notice page closes with Cross only.

## Changes from VI-Patch 1.9.5

- Added from pull requests to VI-Patch: the Custom icon crash fix (#240), Custom's wheel label in non-English games
  (#223), the radio starting with music only in playlist folders (#228), the Remote Play vibration fix (#239), gyro
  aim only while aiming (#202), PSSR auto exposure (#275), Color filter without flashes in cutscenes (#237), and cave
  map rows for gta6-blinker (#244) and gta6-carnames (#249).
- From VI-Patch issues, adapted from ShuaBlue's patches (he is the commit author): #278, #269, #276, #277: the Radio
  Volume row keeps quick presses, the wheel names the station with one folder and with the radio off, cover art is
  asked for again when the wheel opens, R2 / L2 and the live song name work in a passenger seat.
- Remote Play vibration fix: also patches the second place the game computes the vibration flag (0x8386047).
- Custom radio no longer skips songs or falls back to another station when the game stops its hidden station: the
  payload puts the station's state back and keeps vehicles on Custom. Tested by forcing the stop. When the game locks
  or hides the station, Custom is put back on the wheel.
- The radio wheel's hint says that L3 switches playlist and which playlist plays.
- Custom radio's wheel label and song line come back after the game rebuilds its text, and two players no longer
  overlap at a song change (Custom was 4 to 8 dB louder for a second). Both were tested on VI-Patch builds of ours in
  December; the text rebuild did not occur in this release's tests.
- Rain fix (new): rain days and Shower weather get their rain clouds back, so rain falls at the strength the game sets.
- Weather fix: the payload clears expired weather holds and releases weather pins that scripts leave behind (from
  our gta6weather payload). The weather you pick in the LEONIDA tab stays, also across a payload restart.
- Offline Store notice (new, off by default) and Allow recording everywhere (new, off by default).
- No criminal profile: VI-Patch's line that forced the tier function to Professional is gone (that function also
  answers 25 other callers). Instead every store of the profile score is clamped at 0 (crimes, a script setting the
  score, a save being loaded), so an old save with a lower profile is Professional as soon as it loads.
- Close game fix is on by default, and a copied VI-Patch setting of 0 is turned on.
- 120 Hz and 40 FPS: when 120 Hz cannot come on (120 Hz off, a 60 Hz screen, or the payload loaded after the game
  started), 40 FPS is left out instead of running at 20, and a notification says why.
- A payload restart while the game runs no longer stalls for a minute, leaves the LEONIDA tab out, or loses Custom's
  name, song line and icon.
- Custom radio, the Offline Store notice, gyro aim and four colour filters need a memory block the payload makes in
  the game; when making it fails (seen once in 13 launches in testing), it now tries again for about 30 s instead of
  leaving them out for that game, and says so if it gives up. The give-up path was not forced on the console.
- Freecam: a button held while leaving Freecam stays hidden from the game until released (leaving on foot used to
  open the map, and R2 or L2 held in a car used to drive off).
- The LEONIDA tab writes its tables only into empty memory or its own, never over another mod's data.
- The log keeps the previous session (`payload.log.1`) and has a time on every line.
- Left out: Mandy / Vicky replaces Lucia, No clothing, Uncensored, Gore dead bodies, Dismemberment, Explosion
  dismemberment, Weather fix Classic, and the optional ShellCore 120 Hz hook. Three rows of the LEONIDA tab that
  belonged to them still show as "Unused" and do nothing.

## Building

Everything that ships is built from this repository, in Docker:

```
build/build.sh
```

It builds the image from `build/Dockerfile` (Ubuntu 26.04, clang 18, PS5 Payload SDK v0.42) and runs `make` in
`src/`: the radio player against the OnionHEN libraries in `third_party/onionhen`, the Custom station tool, the
in-game radio caves, the payload, and the cave map check (`src/check_caves.py`). Output: `src/leonida-ee.elf`. Pushing
a `v*` tag runs the same build on GitHub and attaches the ELF and its SHA-256 to the release.

`src/patches.h` (the patch bytes) and `src/iconpick2.h` are kept by hand: no generator for them is public. Some
comments in `src/` name design notes and tools (`RADIO-SYSTEM.md`, `OWNTAB.md` and others) that are the original
author's own and were never published.

Every push and pull request runs `src/check_caves.py` and the host tests in `src/tests/` on GitHub
(`.github/workflows/check.yml`).
`src/caves.map` records which bytes of the game's free areas each patch owns, and those of other GTA VI mods.

## Credits

Leonida Enhanced Edition is VI-Patch's work carried on. Everyone below wrote or found something that is still in it.

- **[ZiZc3](https://github.com/ZiZc3)**: VI-Patch, the payload and most of the patches in it.
- **[Criminal](https://github.com/TheaCriminal)**: 60 FPS, Unlock FPS, the frame-time fix and the PS5 Pro presets
  (with Raul).
- **[HSgod](https://github.com/HSgod/ps5-fpsunlocker-gta6)**: research on the 30 fps cap and the render resolution,
  and the 120 Hz route.
- **[SoftCastleCode](https://github.com/SoftCastleCode)**: Freecam, the payload's own memory block, Color filter,
  the Custom icon crash fix and bringing in the Remote Play vibration fix.
- **[idarius](https://github.com/idarius)** and **[TaPiOn-](https://github.com/TaPiOn-)**: the findings behind the
  Weather fix.
- **[Eizovoid](https://github.com/Eizovoid/gta-vi-ps5-patches)**: the Close game fix.
- **[brianbri6](https://github.com/brianbri6)** and **[VibePorter](https://github.com/VibePorter)**: the Remote Play
  vibration fix.
- **[OverkillLabs3](https://github.com/OverkillLabs3)**: the research and patch behind No Dark Edges.
- **[FranLMSP](https://github.com/FranLMSP)**: separate gyro sensitivity for X and Y.
- **[S01anum](https://github.com/S01anum)**: gyro aim only while aiming.
- **[dilalej](https://github.com/dilalej)**: Custom radio fixes for non-English games and playlist-only folders,
  and reviews.
- **[Maksio2019](https://github.com/Maksio2019)**: PSSR auto exposure.
- **[haki6661](https://github.com/haki6661)**: cave map rows for gta6-blinker and gta6-carnames.
- **[ShuaBlue](https://github.com/ShuaBlue)**: Custom radio fixes: the Radio Volume row keeps quick presses, the
  wheel names the station with one folder and with the radio off, cover art is asked for again when the wheel opens,
  R2 / L2 and the live song name work in a passenger seat.
- **[lowbit](https://github.com/lowbit)**: Custom radio's song name, skip, live broadcast, loudness and stereo, the
  Rain fix, Offline Store notice, Allow recording everywhere, and this continuation.
- **[illusionyy / PS Patch System](https://github.com/illusionyy/ps-patch-system)** (Apache-2.0): the patch loader
  the XML is for, and the 120 Hz video-out method the payload ports.
- **[Swordpdf](https://github.com/Swordpdf/ps5-mvfg)**: the 120 Hz timing.
- **[Kemerd / Broadside-RT](https://github.com/Kemerd/Broadside-RT)** (GPL-3.0): the projection method of the FOV
  and Ultrawide patches.
- **[Diner0l / GTA6-Car-Smooth-Control](https://github.com/Diner0l/GTA6-Car-Smooth-Control)** (MIT): Smooth steering.
- **[Amirreza-HQ / hq-cash-control](https://github.com/Amirreza-HQ/hq-cash-control)** (MIT): the ATM picker research and
  step method behind ATM cash steps.
- **[gfgerard / Gyro4All](https://github.com/gfgerard/Gyro4All)** (MIT): the camera method behind gyro aim.
- **[aydencharles / OnionHEN](https://github.com/aydencharles/onionHEN)** (GPL-3.0): the process and loader
  libraries the radio player is built on (`third_party/onionhen`).
- **[mackron / dr_libs](https://github.com/mackron/dr_libs)** and **Sean Barrett / stb_vorbis, stb_image** (public domain): the
  MP3, FLAC, WAV and OGG decoders and the cover images.
- bystritskiy: the idea for playlist covers.
- **[xyzroe](https://github.com/xyzroe)**: the web settings page and web server on port 1986.

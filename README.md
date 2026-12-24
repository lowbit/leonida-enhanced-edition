# Leonida Enhanced Edition

A payload that patches Grand Theft Auto VI on a jailbroken PS5 while the game runs: a higher frame rate with 120 Hz output, weather and
rain fixes, a radio station with your own music, camera and picture options, and a LEONIDA tab in the game's
settings. Focused on fixes and quality of life.

**For GTA VI version 01.003.001, and 01.002.001 as a test version.** Leonida checks the game first: on any other version, or
when another mod changed the code it checks, it changes nothing and says so in a notification.

- **01.003.001:** tested on `PPSA38500`. A user confirmed that `PPSA01547` works too; `PPSA29660` is not tested.
- **01.002.001 is a test version:** nobody has confirmed yet that it works. See [GTA VI 01.002.001](#gta-vi-01002001).

**PS5 Pro:** a user confirmed that Leonida 2.1 works on a PS5 Pro with firmware 13.60 and GTA VI 01.003.001.

**Firmware:** tested on 13.00. A user confirmed 13.60. 2.1.1 and newer are made for 14.00 to 14.22 as well. A user's log
from 14.00 shows that 2.1.1 starts there, but without the LEONIDA tab. This version should have the tab, but nobody has
confirmed that yet. If you are on one of those, please open an issue and say whether **Settings > LEONIDA** is there, with the log.
Firmware 14.23 and newer is not supported yet.

**Video:** [Leonida Enhanced Edition 2.0.0 on YouTube](https://youtu.be/Dk9AVzvFB3M) (80 s, every main feature)

![Rain fix off and on](images/screens/rain-fix.jpg)

<table>
<tr><td><img src="images/screens/leonida-tab.jpg" alt="The LEONIDA tab"></td><td><img src="images/screens/custom-radio.jpg" alt="Custom radio"></td></tr>
<tr><td><img src="images/screens/color-filters.jpg" alt="Color filters"></td><td><img src="images/screens/atm-cash-steps.jpg" alt="ATM cash steps"></td></tr>
</table>

## Install

1. Download `leonida-ee.elf` from the [latest release](https://github.com/lowbit/leonida-enhanced-edition/releases/latest)
   (the release lists its SHA-256).
2. In [PS5 Payload Manager](https://github.com/itsPLK/ps5-payload-manager), upload it and add it to the autoload list
   after kstuff. Or add this source (Settings, Manage Sources) to install and update it from there:
   `https://github.com/lowbit/leonida-enhanced-edition/releases/latest/download/payloads.json`
3. Take any other GTA VI patch payload out of autoload: only one can run.
4. Reboot, or load it from Payload Manager, then start GTA VI. A notification says how many patches went in.

Load it before GTA VI starts (autoload does that). Loaded later, 120 Hz, 40 FPS and Uncensored stay off and the Close
game fix comes too late. When a message says that Uncensored is not on this time, close GTA before a save loads and start it again,
or the save loses its items.

Updating while GTA VI runs: restart the game, or parts of the old version stay in it.

## Settings

- Set everything in the game: **Settings > LEONIDA**. Every option has a row. Rows that work live switch at once; the
  others say that they apply at the next game start. Your choices are saved in `/data/leonida-ee/`, so
  there is no need to edit any file. One exception: with Unlock Hidden Settings off the tab is gone from the next start, and
  `Unlock hidden settings=1` in settings.txt (or Custom radio on) brings it back.
- Weather and Time of Day are not saved: they start at 0 in every game.
- Custom radio music: `/data/leonida-ee/radio/` (MP3, FLAC, OGG, WAV). Subfolders are playlists, each with an optional
  `cover.png` or `cover.jpg`. A `radio` folder on a USB drive or extended storage works too.
- Custom radio needs its own player. Leonida starts it on the home screen, while no other game or app is open, before it says "ready".
  It then stays for every start of the game. If you switch Custom radio on in the game, or load Leonida while the game runs, close the
  game and wait for the message that Custom radio is ready. New songs are found at the next start of the game.
- Do not run HQ Cash Control together with Cash Steps: both would step the amount.
- Log: `/data/leonida-ee/payload.log`. The five logs before it are `payload.log.1` to `payload.log.5`.

## Update check

Each time Leonida is loaded, it asks GitHub on the home screen for the number of the newest release. If that is newer than yours, a
notification says so. When GitHub cannot be reached, Leonida asks again later, always on the home screen. The date of the console has to
be right, or the check finds nothing. The Update Check row in **Settings > LEONIDA** switches it off, from the next time Leonida is
loaded.

Leonida never sends anything about you, your saves or your game. The only thing it looks up is whether GitHub has a newer version.
GitHub sees your internet address, as every website does.

## GTA VI 01.002.001

This is a test version. Back up your save first. If something is wrong, please open an issue and add the log.

- Cash Steps and Cash Keypad are not in it yet. If you had the ATM cash steps of 1.2.0 on, a notification says so and your setting
  is kept.
- Weather Fix also puts the season right when the game left the wrong one in your save.
- Play for 90 seconds after every start of the game. If the game ends sooner, Leonida takes it for a crash: at the next start only the
  LEONIDA tab and the Close game fix are on, and a notification says so. Your settings are kept and count again at the start after
  that. If one option makes the game crash at the start, switch that option on and off once in the tab, then it stays off.
  If the game crashes while you do that, set the option to 0 in `/data/leonida-ee/settings.txt`.
- Uncensored is off in such a start too, and a message says so. Close GTA before a save loads and start it again, or the save loses
  its items. Closing the game because this message asks for it does not count as a crash, but only once: play for 90 seconds
  after the next start.
- Leonida saves a copy of a part of the game's menus as `/data/leonida-ee/ui-module-01.002.001.bin` (4.7 MB). It is needed to bring
  the cash options to this version. You can delete it.
- Coming from 1.2.0: take 1.2.0 out of autoload and restart the console before you start the game. To go back, take this version out
  and use [1.2.0](https://github.com/lowbit/leonida-enhanced-edition/releases/tag/v1.2.0) again (Payload Manager source:
  `https://github.com/lowbit/leonida-enhanced-edition/releases/download/v1.2.0/payloads.json`). Never run 1.2.0 on 01.003.001.

## Features

| Feature | Default | What it does | Tested |
|---|---|---|---|
| 60 FPS | on | Removes the 30 fps cap. On a base PS5 at 1440p the game then runs at about 30 to 40 fps (measured); for a steady rate use 40 FPS. | Yes |
| 40 FPS | off | A steady 40 fps. Needs 120 Hz. Use 60 FPS or 40 FPS, not both. | Yes |
| 120 Hz | on | Switches the video output to 120 Hz so frames are paced evenly; needed for 40 FPS. The screen must support it. | Yes |
| 1080p / 720p | off | Renders at a lower resolution for a higher frame rate. With 60 FPS on, one spot ran at 33 fps at 1440p, 44 at 1080p and 55 at 720p (measured). | Yes |
| PS5 Pro preset (TAA / PSSR) | off | The base PS5 graphics preset on a PS5 Pro, for more fps. | Not yet |
| PSSR auto exposure | off | PS5 Pro with PSSR: less sky flashing when driving fast. | Not yet |
| Weather fix | on | Covers a weather edge case that the main game does not: weather that a mission left stuck. For rain, use Rain Fix. | Yes |
| Rain fix | on | Rain days really rain. Without it the forecast says rain but the sky and roads stay dry, because the season rain types have no rain clouds. The 01.003 game update did not fix this. | Yes |
| Water Sun Fix | off | The sun's path on water dims when clouds cover the sun. It can take about half a minute to show after you switch it on. | Yes |
| Weather | 0 | Pick one of 17 kinds of weather, 0 = the game's own. A mission's weather goes first, and your pick returns after it. | Yes |
| Time of Day | 0 | 1 to 23 sets the clock to that hour at once, 0 leaves it alone. It also changes the clock during a mission, and saves keep the new time. | Yes |
| Close game fix | on for 01.002.001, off for 01.003.001 | Close Game after loading a save no longer hangs with CE-108255-1. GTA VI 01.003.001 closed without it in every test, so it is off there. A setting you already have stays as it is. | Yes |
| Remote Play vibration fix | off | Controller vibration over Remote Play. | Partly |
| First person | off | R3 + D-pad Right switches first and third person. | Yes |
| Freecam | off | R3 + D-pad Left: a free camera. | Yes |
| Gyro aim | off | Hold L2 on foot and turn the controller to aim. | Partly |
| FOV | on | Third and first person field of view, both live in the tab. | Yes (third person) |
| Ultrawide 21:9 / 32:9 | off | For ultrawide monitors set to stretch. | Yes |
| Unlock hidden settings | on | The LEONIDA tab and the game's hidden settings rows. The game saves what you change in its own hidden rows, and you cannot see them any more without Leonida. | Yes (the tab) |
| Color filter | off | Eleven color looks, with a strength row. | Yes |
| No Vignette, No lens flare, No Bloom | off | Picture options, switched live in the tab. | Yes |
| No Dark Edges, No depth of field, No Motion Blur, No Camera Shake | off | Picture options, switched live in the tab. The blur behind the radio wheel stays. | Yes |
| Skip intro logos | off | Skips the Rockstar logo movie. | Yes |
| Update Check | on | Says after the jailbreak when a newer Leonida is out. It only looks, it installs nothing. See [Update check](#update-check). | Not yet |
| No criminal profile | off | Crimes no longer push your criminal profile below zero. A bad reputation is set back to zero when a save loads, and the next save keeps that for good. A good one can still drop to zero. | Yes |
| Gore Dead Bodies | off | Limbs can still be shot off long after someone died. The game stops that after 10 seconds. | Yes |
| Dismemberment | 0 | Chance in percent that a bullet takes a limb or the head off. 0 = the game's own chance, 100 = every hit. | Yes (at 100) |
| Explosion Dismemberment | off | An explosion close to someone takes arms, legs and the head off. | Not yet |
| No Clothing | off | R3 + D-pad Up takes Jason's or Lucia's clothes off and puts them back on. | Yes |
| Uncensored | off | Only for the AU/NZ copy of the game (`PPSA38500`): brings back the three items it hides, Coke Baggie, Vitality Manifestick and Pure Manifestick. A Coke Baggie has the game's own effect: it fills your stamina, halves its loss for 30 seconds and costs a quarter of your full health. It works for Jason and Lucia. Its own animation does not play in this copy of the game, so the animation of the pills is used. Its picture is missing too, so Leonida brings its own. The two Manifesticks are not tested yet. Applies from the next start of the game. Loading a save with it off removes the ones you have. That is also so without Leonida, with a version before 2.2, or when settings.txt was lost. | Yes on 01.003.001 (Coke Baggie), not yet on 01.002.001 |
| Offline Store notice | off | Offline only: Store shows your text from `store.txt` instead of an empty page and a network error. | Yes |
| Allow recording everywhere | off | The game never pauses PS5 recording or blocks screenshots. | Yes |
| Smooth steering | off | Small stick movements steer more gently in vehicles. Hot-wiring gets the normal stick. | Yes |
| Cash Steps (was ATM cash steps) | off | Fixed amount steps with D-pad Left / Right, L1 / R1 and L2 / R2: $1, $100 and $1,000 at an ATM, $100, $1,000 and $10,000 in BuckMe. | Yes |
| Cash Keypad | off | Needs Cash Steps. Triangle at an ATM opens the number pad: type the amount you want. An amount the ATM does not allow changes nothing. | Yes |
| Custom radio | off | A Custom station with your own music, at a steady level. In the radio wheel: R2 / L2 skip, L3 next playlist. | Yes |
| Menu Music | 0 | Sound in the pause menu and on the map: 0 = the game's menu music, 1 = off, 2 = your radio plays on (silent if it was off). | Yes |

Limits of Menu Music on 2 (radio):

- Picked while the menu is open, it starts the next time you open the menu.
- After Photo Studio or the PS button it is silent until you close the menu.
- A new radio volume counts once you close the menu.

"Tested" is for `PPSA38500` 01.003.001 on a base PS5 (FW 13.00). On 01.002.001 nothing of 2.2.0 is confirmed yet. Yes: seen working or measured in the game. Partly:
switched on and checked in the game's memory or the log, not seen on screen.

## Building

`build/build.sh` builds everything in Docker; the output is `src/leonida-ee.elf`. Pushing a `v*` tag builds the
release on GitHub with the ELF and its SHA-256.

## Thanks

Thanks to everyone who contributed to Leonida Enhanced Edition. Third-party code and its licences:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

# Leonida Enhanced Edition

A payload that patches Grand Theft Auto VI on a jailbroken PS5 while the game runs: a higher frame rate with 120 Hz output, weather and
rain fixes, a radio station with your own music, other looks for Jason and Lucia, camera and picture options, and two LEONIDA tabs in
the game's settings. Focused on fixes and quality of life.

**For GTA VI versions 01.003.001 and 01.002.001.** Leonida checks the game first: on any other version, or
when another mod changed the code it checks, it changes nothing and says so in a notification.

- **01.003.001:** tested on `PPSA38500` and `PPSA01547`. What is new in 3.3.0 and 3.4.0 was tested on `PPSA01547` only. `PPSA29660` is not tested.
- **01.002.001:** tested on `PPSA38500` too, and a user played a test build on it for about 4 hours, on a PS5 Pro with
  firmware 14.00. See [GTA VI 01.002.001](#gta-vi-01002001).

**PS5 Pro:** users confirmed that Leonida works on a PS5 Pro with GTA VI 01.003.001, on firmware 13.60 and 14.42.

**Firmware:** tested on 13.00. Users confirmed 5.02, 11.20, 13.60, 14.00, 14.23 and 14.42, and with a test build 11.60. Leonida is also made for
14.10 to 14.22 and 14.40, not tested yet. If something is wrong there, please open an issue and add the log. On any other firmware
above 14.23 it does not start, and no message comes.

**PS Store and disc copies are not supported.** Such a copy is encrypted, and from firmware 14 on the PS5 also locks the code of the
game: it can run, but nothing can read or change it. Leonida works by changing that code in memory while you play. When it finds a
locked copy, it changes nothing and says so in a notification about half a minute after the game has started. A few simple changes may
be possible on these copies, but most of the options here would be missing, so there is no plan to support them. You need a dumped
copy (fpkg) of 01.003.001 or 01.002.001.

**Video:** [Leonida Enhanced Edition 2.0.0 on YouTube](https://youtu.be/Dk9AVzvFB3M) (80 s, the main features of that version)

![Rain fix off and on](images/screens/rain-fix.jpg)

<table>
<tr><td><img src="images/screens/leonida-tab.jpg" alt="The LEONIDA tab with the picture of a color filter"></td><td><img src="images/screens/leonida-play-tab.jpg" alt="The LEONIDA PLAY tab with the picture of a look"></td></tr>
<tr><td><img src="images/screens/color-filters.jpg" alt="Color filters"></td><td><img src="images/screens/custom-radio.jpg" alt="Custom radio"></td></tr>
<tr><td colspan="2" align="center"><img src="images/screens/atm-cash-steps.jpg" alt="ATM cash steps" width="50%"></td></tr>
</table>

## Install

1. Download `leonida-ee.elf` from the [latest release](https://github.com/lowbit/leonida-enhanced-edition/releases/latest)
   (the release lists its SHA-256).
2. In [PS5 Payload Manager](https://github.com/itsPLK/ps5-payload-manager), upload it and add it to the autoload list
   after kstuff. Or add this source (Settings, Manage Sources) to install and update it from there:
   `https://github.com/lowbit/leonida-enhanced-edition/releases/latest/download/payloads.json`
3. Take any other GTA VI patch payload out of autoload: most cannot run together with Leonida. [OpenLeonidaMenu](#openleonidamenu) and
   [ViceTuner](#vicetuner) can.
4. Reboot, or load it from Payload Manager, then start GTA VI. A notification says how many patches went in.

Load it before GTA VI starts (autoload does that). Loaded later, 120 Hz, 40 FPS and Uncensored stay off and the Close
game fix comes too late. Loaded again in a running game, rows that count from the next start,
such as Frame Rate and Resolution, stay as they are in that game, and a message says so if you have changed one
(only the log says it for 120 Hz, and for 40 FPS when 120 Hz is not on in that game). If a message says that Uncensored is not on this time, close GTA before a save loads and start it
again, or the save loses its items.

Updating while GTA VI runs with an older Leonida in it: close the game and start it again, or parts of the old version stay in it.
The same goes for loading an older Leonida over a newer one.

## Settings

- Set everything in the game. Leonida has two tabs in **Settings**, and every option has a row in one of them:
  - **LEONIDA**: frame rate, picture, camera, gyro aim, ultrawide, weather, steering, radio and system.
  - **LEONIDA PLAY**: the looks of Jason and Lucia, No Clothing, Freecam, Prone, gore, rules such as No Workout, cash and map markers.
- Color Filter, Jason's Look and Lucia's Look show a picture of the chosen setting beside their text. It changes with the setting.
- Most rows work at once; the others say that they apply from the next game start. Your choices are saved in
  `/data/leonida-ee/`, so there is no need to edit any file. One exception: with Unlock Hidden Settings off both tabs are gone from
  the next start, and `Unlock hidden settings=1` in settings.txt (or Custom Radio on) brings them back.
- Restore All and Restore Default stay grey in both tabs. Set a row back by hand, the defaults are in the tables below.
- Weather and Time of Day are not saved: they start at Story and 0 in every game.
- Custom radio music: `/data/leonida-ee/radio/` (MP3, FLAC, OGG, WAV). Subfolders are playlists, each with an optional
  `cover.png` or `cover.jpg`. A `radio` folder on a USB drive or extended storage works too.
- Custom radio needs its own player, which Leonida starts on the home screen, while no game or app is open. If you switch Custom radio
  on in the game, or load Leonida while the game runs, close the game and wait for the message that Custom radio is ready.
  New songs are found at the next start of the game.
- Do not run HQ Cash Control together with Cash Steps. When Leonida sees it, it leaves the cash screens to it until GTA VI is
  started again.
- Log: `/data/leonida-ee/payload.log`. The five logs before it are `payload.log.1` to `payload.log.5`.

## Update check

Each time Leonida is loaded, it asks GitHub whether there is a newer version, and a notification says so if there is one. It asks on
the home screen only, never in a game. The date of the console has to be right, or the check finds nothing. The Update Check row in
**Settings > LEONIDA** switches it off, from the next time Leonida is loaded.

Leonida never sends anything about you, your saves or your game.

## GTA VI 01.002.001

Only for people who still play 01.002.001. On 01.003.001 you can skip this.

- Every option is in, Cash Steps and Cash Keypad too. If something is wrong, please open an issue and add the log.
- If the game crashes right after its start, the next start has everything off except the LEONIDA tabs and the Close game fix. After
  that your options are back on. If you think one of them caused it, switch it on and then off in its tab during that start, and it
  stays off.
- Coming from 1.2.0: take 1.2.0 out of autoload and restart the console first.

## Features

The rows are in the order of the two tabs. A row switches live unless it says "from the next game start".

### Tab LEONIDA

| Row | Default | What it does | Tested |
|---|---|---|---|
| **Performance** | | | |
| Frame Rate | 1 | 0 = 30 FPS (the game's own), 1 = 60 FPS, 2 = 40 FPS. 60 takes the 30 fps cap away: on a base PS5 at 1440p the game then runs at about 30 to 40 fps (measured). 40 is the steady one, with Resolution on 1080p. At 1440p a base PS5 or a Slim makes only about 30, and Leonida says so once. 40 FPS needs 120 Hz. From the next game start. | Yes |
| 120 Hz | on | Switches the video output to 120 Hz so frames are paced evenly; needed for 40 FPS. With Frame Rate on 0 the screen stays at 60 Hz. The screen must support it. From the next game start. | Yes |
| VRR Low FPS | off | For a TV with VRR, with Frame Rate 1 (60 FPS) and 120 Hz on: drops below 36 FPS look more even. It does not give more FPS. The PS5 needs two settings for it, see below this table. | Yes |
| Resolution | 0 | 0 = 1440p (the game's own), 1 = 1080p, 2 = 720p. A lower one gives a higher frame rate. With 60 FPS on, one spot ran at 33 fps at 1440p, 44 at 1080p and 55 at 720p (measured). From the next game start. | Yes |
| PS5 Pro Preset | 0 | Shows on a PS5 Pro only: the graphics preset of the base PS5, for more fps. 1 = with PSSR, 2 = with TAA. From the next game start. | Not yet |
| PSSR Auto Exposure | off | Shows on a PS5 Pro only, for PSSR: less sky flashing when driving fast. From the next game start. | Not yet |
| FPS Counter | off | The game's own hidden counter at the bottom of the screen: FPS and CPU, the average of each half second. CPU is the FPS the game's main thread alone would reach. If it is above FPS, the graphics or the frame limit hold the game back. GPU shows a dash: the game's own number for it is the frame limit most of the time. | Yes |
| **Picture** | | | |
| Color Filter | 0 | Eighteen color looks, with a picture of each. The last seven are new in 3.3.0: Vivid, Deep Black, Teal and Orange, Faded 80s, Sepia, Clear Day and San Andreas PS2 (the warm orange picture of the PS2 game; its glow stays out while No Bloom is on). | Yes |
| Filter Strength | 0 | 0 = each filter at its own strength, 1 to 10 = 10 to 100 %. | Yes |
| No Vignette, No Dark Edges, No Depth of Field, No Lens Flare, No Motion Blur, No Bloom | off | Each takes that effect out of the picture. The blur behind the radio wheel stays. | Yes |
| No Heat Haze | off | No shimmering air over hot roads and in the distance on hot days. | Yes |
| No Yellow Tint | off | Takes the yellow-green tint out of hot summer days with a clear or hazy sky. Rain, storms, dark clouds, mist and normal sunny weather keep the game's colors. | Yes |
| **Camera** | | | |
| Third Person FOV | 0 | Field of view. 0 = the game's own, 14 = 100 %, each step 5 %, up to 400 %. Not used while Ultrawide is on. | Yes |
| First Person | off | R3 + D-pad Right switches first and third person. From the next game start. | Yes |
| First Person Sights | off | In first person the game remembers whether you aimed down the sights: press R3 once while you aim, and every L2 after that uses the sights until you press R3 again. On foot only. Works with red dots too, scopes stay as they are. | Yes |
| First Person FOV | 0 | The same steps as Third Person FOV, on top of the game's own setting. | Not yet |
| Camera Distance | 100 | How far the camera stands behind you on foot, in percent of the game's own distance: 70 to 200, 100 = the game's own. The camera still comes closer at walls. It does not count while a weapon is up, in first person and in Freecam. | Yes |
| Vehicle Camera Distance | 100 | The same for vehicles. Boats and aircraft should follow it too, that is not tried yet. | Yes (car and motorcycle) |
| Gyro Aim and its six rows | off | Hold L2 on foot and turn the controller to aim. The rows below it set third and first person, speed and direction. | Partly |
| Better Aim | off | On foot with L2 held and the weapon up, the right stick turns the camera directly, and the game's own stick handling for aiming is left out: a round dead zone, one curve, no sideways drift. Third and first person, also together with Gyro Aim. The rows below set how it feels; `stickaim.txt` has a few more numbers. | Partly |
| ADS Sensitivity Preset | 2 | 1 Slow, 2 Medium, 3 Fast: sets all the rows below. 0 = your own numbers. | Partly |
| ADS Look Horizontal Speed, ADS Look Vertical Speed | 20 | 5 to 100 percent: how quickly the view turns with the stick pushed all the way, 2.5 degrees per second for each percent. | Partly |
| ADS Turning Horizontal Boost, ADS Turning Vertical Boost | 50, 20 | 0 to 100, added to the speed while the stick is pushed all the way. ADS Turning Boost Ramp Time (0 to 100 hundredths of a second) is the time until it is whole. | Partly |
| Look Dampening Time | 5 | 0 to 50 hundredths of a second until the view turns at the expected speed, for small adjustments by tapping the stick. 0 = off. | Partly |
| Look Input Curve | 1 | 0 = linear, 1 = exponential: small stick movements have less effect. | Partly |
| Tweak Zone Aiming, Tweak Zone, Tweak Offset | 0, 60, 10 | 1 = on: small stick movements move the aim itself, and it goes back with the stick, for small corrections. Tweak Zone: 0 to 100 percent of the stick's way behind the deadzone in which they do. Tweak Offset: how far, 10 = 1 degree. | Not yet |
| Right Stick Deadzone | 5 | 0 to 50 percent of the stick's way that is ignored. | Partly |
| No Camera Shake | off | No shaking when shooting, from explosions and while driving fast. | Yes |
| **Screen** | | | |
| Ultrawide | 0 | 1 = 21:9, 2 = 32:9, for ultrawide monitors set to stretch. | Yes |
| **Weather** | | | |
| Weather | Story | Pick a weather by name, see [the list](#weather). Story = the game's own. The sky changes over about 20 seconds. A mission's weather goes first, and your pick returns after it. | Yes |
| Time of Day | 0 | 1 to 23 sets the clock to that hour at once, 0 leaves it alone. It also changes the clock during a mission, and saves keep the new time. | Yes |
| Weather Fix | on | Covers a weather edge case that the main game does not: weather that a mission left stuck. For rain, use Rain Fix. While another mod menu is in the game it leaves a held weather alone. | Yes |
| Rain Fix | on | Rain days really rain, under a dark, cloudy sky. Without it the forecast says rain but the sky and roads stay dry, because the season rain types have no rain clouds. The 01.003 game update did not fix this. | Yes |
| Water Sun Fix | off | The sun's path on water dims when clouds cover the sun. It can take about half a minute to show after you switch it on. | Yes |
| **Driving** | | | |
| Smooth Steering | off | Small stick movements steer more gently in vehicles. Hot-wiring gets the normal stick. | Yes |
| **Radio** | | | |
| Custom Radio | off | A Custom station with your own music, at a steady level. In the radio wheel: R2 / L2 skip, L3 next playlist. It shows its own picture there, or the cover of the playlist. Long titles take two lines. From the next game start. | Yes |
| Radio Volume | 10 | How loud the Custom station is, 10 = 100 %. | Yes |
| Menu Music | 0 | Sound in the pause menu and on the map: 0 = the game's menu music, 1 = off, 2 = your radio plays on (silent if it was off). | Yes |
| **System** | | | |
| Skip Intro Logos | off | Skips the Rockstar logo movie. From the next game start. | Yes |
| Close Game Fix | on for 01.002.001, off for 01.003.001 | Close Game after loading a save no longer hangs with CE-108255-1. GTA VI 01.003.001 closed without it in every test. A setting you already have stays as it is. From the next game start. | Yes |
| Remote Play Vibration Fix | off | Controller vibration over Remote Play. | Partly |
| Allow Recording Everywhere | off | The game never pauses PS5 recording or blocks screenshots. | Yes |
| Offline Store Notice | off | Offline only: Store shows your text from `store.txt` instead of an empty page and a network error. | Yes |
| Unlock Hidden Settings | on | The two LEONIDA tabs and the game's hidden settings rows. The game saves what you change in its own hidden rows, and you cannot see them any more without Leonida. | Yes (the LEONIDA tabs) |
| Update Check | on | Says after the jailbreak when a newer Leonida is out. It installs nothing. Switched off, it stops from the next time Leonida is loaded. See [Update check](#update-check). | Yes |
| On / Off Messages | on | The message when you switch something, such as Freecam or a row in the tab. Off: only `payload.log` has it. Problems, updates and what changes from the next game start are always shown. | Yes |

VRR Low FPS, what to set:

- On the PS5, before you start the game: Settings > Screen and Video > Video Output, **VRR** on Automatic and **Apply to Unsupported Games** on.
- In Leonida: Frame Rate on 1 (60 FPS), 120 Hz on, VRR Low FPS on. 40 FPS does not need it. Without VRR it does nothing.
- It starts after about half a minute of play, sometimes later, because it first measures whether VRR really runs. `payload.log` then says `Screen: variable`.
- The Hz number of the TV can stay at 119 or 120 the whole time. It did on the LG TV it was tested on, and 30 to 35 FPS were clearly smoother there all the same.
- Some TVs flicker in dark scenes with VRR or go black for a moment. If yours does, switch Apply to Unsupported Games off again.

Limits of Menu Music on 2 (radio):

- Picked while the menu is open, it starts the next time you open the menu.
- After Photo Studio or the PS button it is silent until you close the menu.
- A new radio volume counts once you close the menu.

### Tab LEONIDA PLAY

| Row | Default | What it does | Tested |
|---|---|---|---|
| **Looks** | | | |
| Jason's Look (experimental) | 0 | 1 = Cal, 2 = Brian, 3 = Kent Paul, 4 = Raul, 5 = Donnie, 6 = Dre'Quan, 7 = Boobie, 8 = Skunk Ape, 9 = Kirk: Jason looks like that man. See [Looks](#looks). | Yes |
| Lucia's Look (experimental) | 0 | 1 = Mandy, 2 = Vicki, 3 = Andrea, 4 = Roxy, 5 = Bae-Luxe: Lucia looks like that woman. See [Looks](#looks). | Yes |
| No Clothing | off | R3 + D-pad Up takes Jason's or Lucia's clothes off and puts them back on. | Yes |
| **Advanced Looks** | | | |
| Jason's Hair (experimental) | 0 | 1 = his own, 2 = Cal, 3 = Brian, 4 = Kent Paul, 5 = Raul, 6 = Donnie, 7 = Dre'Quan, 8 = Boobie, 9 = Skunk Ape, 10 = Kirk: only the hair, in its own color. Kirk has none, so 10 makes Jason bald. 0 = as Jason's Look says. | Yes |
| Jason's Beard (experimental) | 0 | 1 = his own, 2 = Cal, 3 = Brian, 4 = Kent Paul, 5 = Raul, 6 = Donnie, 7 = Dre'Quan, 8 = Boobie, 9 = Skunk Ape: only the beard, in its own color. Kent Paul has none, so 4 takes Jason's away. 0 = as Jason's Look says. | Yes |
| Lucia's Hair (experimental) | 0 | 1 = her own, 2 = Mandy, 3 = Vicki, 4 = Andrea, 5 = Roxy, 6 = Bae-Luxe: only the hair, in its own color. 0 = as Lucia's Look says. | Yes |
| **Action** | | | |
| Freecam | off | R3 + D-pad Left: a free camera. The right stick follows the game's own setting Inverted Controls: Look. | Yes |
| Prone | off | Press the crouch button of your control scheme twice (Circle, or L3 with Classic) on foot to lie down and crawl. One press of crouch or Jump gets you up to a crouch, two presses of crouch to your feet. You can aim and shoot a pistol or a machine pistol while lying; let go of aim before you get up. With every other weapon, such as rifles and the Vom Feuer VF5 SMG, and with a scope, aiming or shooting gets you up to a crouch. Not in first person: you cannot lie down in it, and switching it on while you lie gets you up to a crouch. It works only where you can crouch. | Yes |
| **Gore** | | | |
| Gore Dead Bodies | off | Limbs can still be shot off long after someone died. The game stops that after 10 seconds. | Yes |
| Dismemberment | 0 | Chance in percent that a bullet takes a limb or the head off. 0 = the game's own chance, 100 = every hit. | Yes (at 100) |
| Explosion Dismemberment | off | An explosion close to someone takes arms, legs and the head off. | Not yet |
| **Rules** | | | |
| No Criminal Profile | off | Crimes no longer push your criminal profile below zero. A bad reputation is set back to zero when a save loads, and the next save keeps that for good. A good one can still drop to zero. From the next game start. | Yes |
| Lock Criminal Profile | off | Your criminal profile stays where it is, for Jason and for Lucia: crimes no longer lower it, good deeds and time no longer raise it. The story can still set it, and a save you load brings its own. What needs a better or a worse profile waits until you switch this off. The stages below the worst profile still wear off after a while. The game may still show its notice for a crime. Works at once. With No Criminal Profile on as well, it stays where it is and never goes below zero. | Yes (crimes) |
| No Relationship Loss | off | Losses no longer lower the relationship of Jason and Lucia. The story and the game's own limits still can. The game still shows its broken heart when a loss is held back. | Yes |
| No Workout | off | Jason and Lucia no longer lose strength and cardio when they skip the gym. Training still counts, and what they have lost already does not come back. If you take Leonida away while this is on, your save keeps the pause until the next training, for a year of game time at most. | Yes |
| No Rubber Banding | off | In a race, opponents behind you get no help to catch up, and those ahead of you no longer slow down to wait: a race can get harder too. They drive as fast as their cars can go. When all your opponents are through and you still drive, you usually have 60 seconds to finish: that is the game's own rule, but it comes up more often when nobody waits. Works during a race, for free races and some races of the story. The others have their own rules and stay as they are, and so do chases. Nothing of it is in your save. | Yes (free races; story races not yet) |
| Uncensored | off | Only for the AU/NZ copy of the game (`PPSA38500`): brings back the three items it hides, for Jason and Lucia: Coke Baggie, Vitality Manifestick and Pure Manifestick. A Coke Baggie has the game's own effect: it fills your stamina, which then drains half as fast for 30 seconds, and it costs a quarter of your full health. It uses the animation of the smelling salts, because its own is not in this copy. Basic Beach and The Lock Box sell both Manifesticks for $5 each. What they do is [below](#manifesticks). The pictures of all three are Leonida's own. Applies from the next start of the game. Loading a save while it is not on removes the ones you have, also without Leonida. Its row in the menu shows in the AU/NZ copy only. | Yes |
| **Money and Map** | | | |
| Cash Steps | off | Fixed amount steps with D-pad Left / Right, L1 / R1 and L2 / R2: $1, $100 and $1,000 at an ATM, $100, $1,000 and $10,000 in BuckMe. | Yes |
| Cash Keypad | off | Needs Cash Steps. Triangle at an ATM opens the number pad: type the amount you want. An amount the ATM does not allow changes nothing. | Yes |
| More Map Markers | off | Up to 60 markers of your own on the map instead of 10. Saves keep them, also without Leonida. With this off, new ones work again once fewer than 10 are left. It goes off by itself if the game runs short of map icons. | Yes |

"Tested" is for 01.003.001 on a base PS5 (FW 13.00): on `PPSA01547` since 3.3.0, on `PPSA38500` up to 3.2.0. 01.002.001 got a shorter test on the same console, without the options that are new since 3.1.0. Yes: seen working or measured in the game.
Partly: switched on and checked in the game's memory or the log, not seen on screen.

### Looks

One row changes a character: Jason's Look for him, Lucia's Look for her. It brings everything that belongs to that person: face, eyes, brows, hair,
beard, hair color, skin tone, build and height, and for ten of them the way they walk. Clothes and voice stay as they are for now, and so does the
story.

![Jason's nine looks and Lucia's five, with their names](images/screens/looks.jpg)

**How it works:** for the game Jason and Lucia stay Jason and Lucia. Leonida only changes what is drawn on them. An older way was to swap the whole
model. The game then has another person in that place, and because clothes, scenes and saves belong to the model, clothes could go missing and parts of
the other person could end up in the save. With the looks the save has nothing of it, and Off brings the game's own back.

- **When you see it:** after you load a save. Another outfit can show a part of it sooner, but not the walk. It is the same when you switch it off.
- **Your save:** nothing of it goes into your save. Back up your save first all the same.
- **Build and height:** heavy, thin or strong, taller or shorter, as that person is. While a look is on you do not see how trained Jason or Lucia are. The
  training itself goes on, and it shows again once the look is off.
- **Walk:** ten of them walk in their own way. You see it well with Donnie and the Skunk Ape, with Cal and Bae-Luxe the difference is small. Kent Paul
  and Kirk walk like Jason, Mandy and Vicki like Lucia. Running, aiming and sneaking stay as they are for everybody.
- **Skunk Ape:** has fur all over the body, and it comes through the clothes.
- **Kirk:** has no hair and no beard.
- **Vicki:** has her tattoos.
- **Advanced Looks:** you do not need these three rows to change a character. They are only for mixing, such as Jason's own face with Raul's hair, or Brian's
  face with Jason's hair. At 0 they follow the look. They work with the looks off too.

Known limits of the looks:

- Vicki's tattoos are the only ones that come along. Jason and Lucia keep their own with every look.
- The hair on Jason's legs keeps its light color.
- With Kent Paul's beard on Jason's own face, a faint shadow stays where the beard was.
- With the Skunk Ape's beard on another face, Jason's lashes can change their color a little.
- Under some hats and masks they have their own hair, in the other person's color. With Kirk, Jason's hair shows there.
- What you choose at the barber is kept, but you see it only once the row is off again. If Jason shaves at a mirror while a look is on, the other man's
  beard stays.
- One set of Jason's clothes has a head of its own. In that one he has his own face, hair and beard, with the other man's eyes, brows and lashes.
- A few passers-by and side characters share their brows and lashes with Jason, so they get those of the look too. Off puts that back.
- In a few outfits the height stays that of Jason or Lucia.
- Five side characters share a piece with Jason or Lucia that says how trained they are, so they can get the build of the look too. Off puts that back.
- Now and then a passer-by can walk like the look too. That ends when you switch the look off and load.
- Scenes that use another model of Jason or Lucia do not change.

### OpenLeonidaMenu

[OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) and Leonida can run in the same game. Tested on 01.003.001 with its version 0.4.1
and everything in Leonida on that can be on together, Uncensored too. 0.4 worked as well, with Uncensored off, and 0.5.1 in a short test with Leonida 3.3.0.

- Load Leonida first, as always, and the menu when you are in story mode.
- Both use R3 + D-pad Right and R3 + D-pad Left. If you use First Person or Freecam, choose other buttons in the menu's own Settings:
  "Open menu: left button" on L1 (then L1 + R3 opens it), and R3 + D-pad Down for the quick wheel. Leonida's buttons cannot be changed.
- Pick the weather in one of the two.
- On 01.002.001 this is not tested. The game has less memory left there, so the menu may say that it could not be loaded.

### ViceTuner

[ViceTuner](https://github.com/HSgod/ViceTuner) and Leonida can run in the same game when each option is on in only one of them. Tested on the console with
ViceTuner 2.4.4, 01.003.001 and ViceTuner loaded first: its frame rate, the same rate in both, and different rates. Leonida first is not tested.

- **Load order:** both before GTA VI starts, ViceTuner first.
- **Better Aim:** set `atw=0` in ViceTuner. Its `atw` guesses the camera from the stick as the game would turn it, and the aim jitters with both on.
- **Frame rate and 120 Hz belong together: take both from the same one.** ViceTuner always sets a frame rate.
  - ViceTuner's: put Frame Rate on 0 (30 FPS) in Leonida. It then leaves 120 Hz alone too.
  - Leonida's: set `fps` in ViceTuner to the same number as in Leonida, `refresh_hz=60` and `fg=0`.
  - Different rates in the two are not a good idea: Leonida then leaves the frame rate and 120 Hz to ViceTuner and says so, but when Leonida was first,
    ViceTuner may say that the game's bytes do not match and do nothing, or 120 Hz stays off.
- **On in only one of the two:** resolution (`res_pct=0` turns it off in ViceTuner), field of view, motion blur off, No Dark Edges (`sky_fix`), Skip Intro Logos, Weather Fix, and
  the color looks.
- The rest of both does not meet. If something was left out, `payload.log` says which option and why.

You make a mod yourself? [COMPATIBILITY.md](COMPATIBILITY.md) has every place in the game that Leonida uses, and what to leave alone so that both run.

### Limits

- FGNG changes the same places in the game as Leonida: use only one of them. More about other mods: [COMPATIBILITY.md](COMPATIBILITY.md#known-mods).
- 60 markers of your own on the map are the most the game has room for.
- Custom radio: right after the game has started, the picture in the wheel can be missing the first times you open it. When Leonida is loaded
  again in a running game, Custom is silent for about 10 seconds.

### Weather

- **Sky:** Sunny, Clouds, Summer haze, Overcast, Fog, Thick fog.
- **Rain:** Drizzle, Light rain, Rain, Heavy rain.
- **Storms:** Rain and thunder, Thunderstorm, Hurricane. Thunderstorm has the heaviest rain.
- Rain, Heavy rain and the storms have a closed sky here. In the game's own the clouds leave gaps, and the sun comes out for minutes.
- Light rain can take a few minutes until it begins. That is how the game makes it.
- Summer haze is yellow-green in the game too. No Yellow Tint takes that out.

### Manifesticks

- In the kiosk, scroll down: the list shows three things at first, and the two sticks are the last ones.
- The game has no room for a price of the Pure Manifestick, so it takes the place of one part no shop is known to sell: an aerial mount for the Shifter. While
  Uncensored is on, that part has no price. If the log says "Pure stays out", only the Vitality Manifestick is sold.
- A stick is 12 puffs. Each one costs some health, a whole stick about a quarter of your full health.
- Each puff of Vitality gives back some stamina. Smoked to the end, it makes your stamina and focus bars longer. Pure does that for focus only.

## Building

`build/build.sh` builds everything in Docker; the output is `src/leonida-ee.elf`. Pushing a `v*` tag builds the
release on GitHub with the ELF and its SHA-256.

## Thanks

Thanks to everyone who contributed to Leonida Enhanced Edition. Third-party code and its licences:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The idea for No Rubber Banding comes from [Honest Races](https://github.com/utachiwana/gta6-honest-races) by utachiwana, a mod for the PC. Its notes on how the game
keeps a race close were a great help.

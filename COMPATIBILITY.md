# Leonida and other mods

For authors of GTA VI mods on the PS5: what Leonida 3.4.0 uses in the game, so that your mod can run beside it.
Looking for one address? Search this page for it, the full lists are at the end.

Need a place that is in use here? Open an issue, Leonida can often move.

- All addresses are offsets from where the console loads the game's `eboot.bin`. Add `0x400000` for the address in the file.
- Leonida knows two versions of the game: 01.003.001 and 01.002.001.
- The tables are made from the source and checked against it on every push.

## In short

1. **Compare before you write.** If a place holds neither the game's bytes nor yours, leave it alone.
2. **One owner for each thing.** Frame rate and 120 Hz belong together. So do resolution, field of view, the weather, and the look of Jason and Lucia.
3. **Keep out of `0xE800000` to `0xE840000`.** That is Leonida's own memory.
4. **Call on.** If you take a pointer that a function sits in, call what was there before.
5. **Never put back "original" bytes blindly** when your mod ends or an option goes off. Do it only while your own bytes are still there.

## What Leonida does when it meets another mod

- **It finds other bytes in a place:** that one option stays out, everything else goes in. A message says how many were left out, and
  `/data/leonida-ee/payload.log` has the option and the address.
- **It finds exactly the bytes it wants:** fine, it goes on. Two mods may write the same bytes.
- **Another mod holds the frame rate:** Leonida leaves the frame rate and 120 Hz to it and says so.
- **Its code in the free space of the game is written over later:** it looks once a second and takes its own hooks out. Code that the game runs in every
  frame can crash before that.
- **01.002.001 only:** when more than six options find other bytes, it changes nothing at all.
- **An option is switched off, or Leonida ends:** it puts bytes back only where its own still are. When it ends it puts nothing back, its changes stay until the game closes.

It knows the version of the game by these bytes. Change one of them before Leonida has looked, and it does nothing:

<!-- made by compat_page.py: windows -->
|  | 01.003.001 | 01.002.001 |
| --- | --- | --- |
| 16 bytes at each | `0x421AF88`, `0x14CA532`, `0x5D32E7A` | `0x43667B8`, `0x151AF42`, `0x5E2983A` |
<!-- end -->

## Load order

- Leonida is loaded before GTA VI starts. It writes most places in the first second, and 120 Hz and Uncensored before the game's own code runs.
- Its own memory and everything in it comes later, around the main menu. Until then those places in the game still have the game's bytes, so a mod that writes
  there first gets the place.
- For a place both want, the first one keeps it.
- Leonida stops the game with `SIGSTOP` for a moment when it changes code, and lets it go on with `SIGCONT`. One `SIGCONT` wakes the game for everybody: do
  not count on it standing still for long.
- The game has only a few MB of memory left. If your mod takes a lot of it from the game, take it after Leonida's 256 KB are there, or use shared
  memory of your own process.

**Is Leonida there?** From about the main menu on, the 8 bytes at `0xE83F208` are `BKLEONDA`. Before that: its process is called `leonida-ee.elf`.
What the player has switched on is in `/data/leonida-ee/settings.txt`, one `name=1` or `name=0` in each line. `Camera distance` and `Vehicle camera distance` have a percentage there, 0 = the game's own. Please only read it.

## Places in the game's code

An option changes its places only while it is on. Some go in and out while you play, others count from the next start of the game.

<!-- made by compat_page.py: places -->
| Option | On by default | 01.003.001 | 01.002.001 |
| --- | --- | --- | --- |
| Own memory block | **yes**, for a moment | `0x8389FC2` | `0x8412402` |
| Frame Rate 1 (60 FPS) | **yes** | `0x3D1DD04`, `0x3D1DDA6`, `0x3FC24F1`, `0x409E2A1`, `0xAB01FE0` | `0x3F73E51`, `0x3F73EF3`, `0x40D2BE1`, `0x41EC831`, `0xABAB4A0` |
| Frame Rate 2 (40 FPS) |  | `0x3D1DD04`, `0x3D1DD0A`, `0x3D1DDA6`, `0x3FC24D8`, `0x3FC24F1`, `0x409E2A1`, `0xAB01FE0` | `0x3F73E51`, `0x3F73E57`, `0x3F73EF3`, `0x40D2BC8`, `0x40D2BE1`, `0x41EC831`, `0xABAB4A0` |
| 120 Hz | **yes** | `0x402DFB5`, `0x43581AE`, `0x43581C8`, `0x8491431`, `0x84915CE`, `0x84915E8`, `0x849703C`, `0x8497057`, `0xA346AF8` (pointer) | `0x417C785`, `0x44A326E`, `0x44A3288`, `0x851C681`, `0x851C81E`, `0x851C838`, `0x852228C`, `0x85222A7`, `0xA3EAA00` (pointer) |
| Resolution |  | `0x61F98E0` | `0x62EADC0` |
| PS5 Pro Preset 1 (PSSR) |  | 22 places, in the full list | 22 places, in the full list |
| PS5 Pro Preset 2 (TAA) |  | 44 places, in the full list | 44 places, in the full list |
| PSSR Auto Exposure |  | `0x61F5AE0` | `0x62E6FC0` |
| FPS Counter |  | `0x194DF72` | `0x1751E92` |
| Color Filter |  | `0x973266` | `0xA72810` |
| No Vignette |  | `0x9730CE`, `0x9730F5` | `0xA722B0`, `0xA724CE` |
| No Dark Edges |  | `0x63CD689`, `0x63CD6A4`, `0x63CD6B2`, `0x63CD76E`, `0x63CD77C` | `0x64B7466`, `0x64B7481`, `0x64B748F`, `0x64B754B`, `0x64B7559` |
| No Depth of Field |  | `0x36F0BC0`, `0x36F0E3F`, `0x36F2D42`, `0x36F8143` | `0x38398D0`, `0x3839B50`, `0x383BA3E`, `0x3840E31` |
| No Lens Flare |  | `0x97323F`, `0x973250`, `0x973D83`, `0x973D9D` | `0xA727E9`, `0xA727FA`, `0xA72FF4`, `0xA7300E` |
| No Motion Blur |  | `0x63D20F6` | `0x64BBF36` |
| No Bloom |  | `0x97323F`, `0x973250`, `0x97420C` | `0xA727E9`, `0xA727FA`, `0xA732BA` |
| No Heat Haze |  | `0x36EF1EF`, `0x633C716` | `0x3837EFF`, `0x642AB86` |
| No Yellow Tint |  | `0x14C0E60` | `0x14EFCAB` |
| Third and First Person FOV | **yes** | `0x979C75`, `0x97C0AB`, `0x97C1A0`, `0x173A35C` | `0xA78625`, `0xA7A35B`, `0xA7A44C`, `0x196C03C` |
| First Person |  | `0x4A84D03` | `0x4BBE045` |
| First Person Sights |  | `0xC4FBD4` | `0x1086726` |
| Camera Distance, Vehicle Camera Distance |  | `0x111AF6D`, `0x111B047` | `0xF26E9D`, `0xF26F77` |
| Gyro Aim, Better Aim |  | `0x8389FC2` | `0x8412402` |
| Better Aim: turning in the first person sights |  | `0x1E89EAD`, `0x4A9A888` | none |
| No Camera Shake |  | `0xCAACC0`, `0x452B081`, `0x452B6F4` | `0xEC6C40`, `0x467BFA1`, `0x467C614` |
| Ultrawide |  | `0x97C05C`, `0x173A35C` | `0xA7A30C`, `0x196C03C` |
| Weather, Time of Day |  | `0x14CB4D5` | `0x151BF2C` |
| Weather Fix | **yes** | none | `0x151BF25` |
| Smooth Steering |  | `0x838A8F9` | `0x8412D39` |
| Custom Radio |  | `0x5466EE`, `0x547689`, `0x5CC5F0`, `0xF9C0B0`, `0x118538E`, `0x1185B85`, `0x69F31C2`, `0xA2AD0B0` (pointer) | `0x604A00`, `0x6D9D0E`, `0x6DACB9`, `0xE4397C`, `0xE4416B`, `0x1B482B0`, `0x6AD1382`, `0xA350FC0` (pointer) |
| Menu Music |  | `0x6CE164`, `0x18998BF`, `0x47FB2F8`, `0x48005B5`, `0x6596E50`, `0x65B857E` | `0x7E6541`, `0x164218F`, `0x4945A3C`, `0x494A6F5`, `0x667FEF0`, `0x66A0242` |
| Skip Intro Logos |  | `0x432C793`, `0x432C7A0` | `0x4477F43`, `0x4477F50` |
| Close Game Fix | on 01.002.001 | `0x64885D2` | `0x65743B2` |
| Remote Play Vibration Fix |  | `0x43902CF`, `0x82F7D77` | `0x44DAF4F`, `0x8386047` |
| Allow Recording Everywhere |  | `0x8521FB8`, `0x8CC1CA1`, `0x8CC1CE0` | `0x85AEAC8`, `0x8D56151`, `0x8D56190` |
| Offline Store Notice |  | `0x50A7309`, `0x6B3F19B`, `0x8259DAA`, `0x8B8C9A8` | `0x51C7A09`, `0x6C21D6B`, `0x82E906A`, `0x8C21398` |
| The two LEONIDA tabs | **yes** | `0x1E19C40`, `0x50B18CD`, `0x519E170`, `0x51C878A`, `0xAAEF598`, `0xAAEF5B8` | `0x1F6B340`, `0x51D207E`, `0x52BF070`, `0x52E964A`, `0xAB98A5C`, `0xAB98A7C` |
| Pictures beside rows of the tabs | with the tabs | `0x2398293`, `0x3430E02`, `0x3431501` | `0x222DBD2`, `0x222E2D1`, `0x240A343` |
| Own pictures (tabs, Custom Radio, Uncensored) | with the tabs | `0x1B0BBE4`, `0x1FE7499`, `0x37154D6` | `0x1EDFC19`, `0x2402FD6`, `0x31B1963` |
| Looks, hair and beard of Jason and Lucia |  | `0x5B2391A`, `0x5B2400E` | `0x5C2BABA`, `0x5C2C1AE` |
| No Clothing |  | `0x5B2F359`, `0x6AD4AC8`, `0x6AD6598`, `0x6B98F24`, `0x8386FDF` | `0x5C38F59`, `0x6BB2A98`, `0x6BB4568`, `0x6C7C244`, `0x840F87F` |
| Freecam |  | `0x97B89C`, `0x8386FD3` | `0xA79B4C`, `0x840F873` |
| Prone |  | `0xF40A86`, `0xFA75D2`, `0xFA7620`, `0x2E0B2D5`, `0x3014DB5`, `0x573BE66`, `0x573C1CD` | `0xB643C2`, `0xB64410`, `0x101F632`, `0x2850D35`, `0x2DC2A75`, `0x5842536`, `0x58428A4` |
| Gore Dead Bodies |  | `0x5F3CCCE` | `0x603702E` |
| Dismemberment |  | `0x4FD01E0`, `0x4FD06F5` | `0x50F36DA`, `0x50F3BB8` |
| Explosion Dismemberment |  | `0x5C84D90` | `0x5D7A657` |
| No Criminal Profile |  | `0x5D3353C`, `0x64CAA63`, `0x6BC8B1A`, `0x6BCCB8A` | `0x5E29B10`, `0x65B5823`, `0x6CADD7A`, `0x6CB1ABA` |
| Lock Criminal Profile |  | `0x5D3336B` | `0x5E29975` |
| No Relationship Loss |  | `0x6BC8DC7`, `0x6BC99B1` | `0x6CAE027`, `0x6CAEC11` |
| Uncensored |  | `0x26BBCF5`, `0x55BF873`, `0x6C4F8E6`, `0x6C5BF67`, `0x6C5C858`, `0x6C71905`, `0x6C71C05`, `0x83F26A4` | `0x28B0355`, `0x56C8943`, `0x6D34646`, `0x6D40C77`, `0x6D41A50`, `0x6D562D5`, `0x6D565D5`, `0x847B8A4` |
| Cash Steps |  | `0xDD9A4D`, `0xA346878` (pointer) | `0xF9A6E1`, `0xA3EA780` (pointer) |
| Cash Keypad |  | `0xD17775` | `0xE8FEC5` |
| More Map Markers |  | `0x50E9AA7` | `0x520AB81` |
<!-- end -->

- Field of view: the hooks are there with both rows at 0 too. `FOV=0` in `settings.txt` leaves them out.
- Rain Fix (on by default), No Workout, No Rubber Banding, Water Sun Fix and VRR Low FPS change data only, see [below](#data-of-the-game).
- Water Sun Fix changes four of the game's water shaders in the memory of the graphics chip. It finds them by their bytes.
- Close Game Fix is off by default on 01.003.001.

### Pointers

<!-- made by compat_page.py: slots -->
| Pointer | Option | 01.003.001 | 01.002.001 |
| --- | --- | --- | --- |
| import slot of sceVideoOutOpen | 120 Hz | `0xA346AF8` | `0xA3EAA00` |
| import slot of scePadReadState | Cash Steps | `0xA346878` | `0xA3EA780` |
| vehicle radio, "must it leave its station" | Custom Radio | `0xA2AD0B0` | `0xA350FC0` |
<!-- end -->

- `scePadReadState`: Cash Steps goes in on top of what it finds and calls it. Do the same and both work.
- `sceVideoOutOpen`: Leonida takes it only when it holds the system's own function.
- Sound: Leonida leaves the pointer to the function that makes a sound's samples alone and sits inside that function. You can take the pointer if you call the game's
  function. If the pointer leads to something else inside the game, Custom Radio stays off.

## Memory

- **Own block:** `0xE800000` to `0xE840000`, 256 KB. All of it is Leonida's, also what looks empty: its new code goes there.
- **Free space at the end of the game's code and data:** the parts in this table are Leonida's.

<!-- made by compat_page.py: free places -->
| Where | Option | 01.003.001 | 01.002.001 |
| --- | --- | --- | --- |
| code | First Person | `0x8EC92E0` to `0x8EC9380` | `0x8F692E0` to `0x8F69380` |
| code | Ultrawide | `0x8ECA220` to `0x8ECA26C` | `0x8F6A220` to `0x8F6A26C` |
| code | Third and First Person FOV | `0x8ECA270` to `0x8ECA39E`, `0x8ECBFA8` to `0x8ECBFF8` | `0x8F6A270` to `0x8F6A39E`, `0x8F6BFA8` to `0x8F6BFF8` |
| code | 120 Hz | `0x8ECA400` to `0x8ECA4F0` | `0x8F6BE00` to `0x8F6BEF0` |
| code | Own memory block | `0x8ECA500` to `0x8ECA580` | `0x8F69380` to `0x8F69400` |
| code | No Criminal Profile | `0x8ECAB60` to `0x8ECABBA` | `0x8F6AB60` to `0x8F6ABBA` |
| code | Custom Radio | `0x8ECB700` to `0x8ECB744`, `0x8ECB780` to `0x8ECB880` | none |
| code | No Bloom | `0x8ECBF00` to `0x8ECBF5A` | `0x8F6BF00` to `0x8F6BF5A` |
| code | Weather Fix | none | `0x8F6A400` to `0x8F6A5FA` |
| data | Own memory block | `0xE6E1E00` to `0xE6E1E18` | `0xE7C5500` to `0xE7C5518` |
| data | The two LEONIDA tabs | `0xE6E1F00` to `0xE6E1FD0`, `0xE6E3020` to `0xE6E30F0`, `0xE6E3380` to `0xE6E3450`, `0xE6E3500` to `0xE6E3BE8`, `0xE6E3F20` to `0xE6E3F30` | `0xE7C5600` to `0xE7C56D0`, `0xE7C7020` to `0xE7C70F0`, `0xE7C7380` to `0xE7C7450`, `0xE7C7500` to `0xE7C7BE8` |
| data | Custom Radio | `0xE6E2000` to `0xE6E2B00`, `0xE6E2CC0` to `0xE6E2F60`, `0xE6E3180` to `0xE6E3200` | `0xE7C6000` to `0xE7C6B00`, `0xE7C6CC0` to `0xE7C6F60`, `0xE7C7180` to `0xE7C7200` |
| data | Freecam | `0xE6E3E00` to `0xE6E3E80` | `0xE7C7E00` to `0xE7C7E80` |
| data | 120 Hz | `0xE6E3E80` to `0xE6E3EC0` | `0xE7C7E80` to `0xE7C7EC0` |
| data | Third and First Person FOV | `0xE6E3F80` to `0xE6E3F90` | `0xE7C7F80` to `0xE7C7F90` |
| data | Weather Fix | none | `0xE7C7F00` to `0xE7C7F08` |
<!-- end -->

**Free to use.** Everything that is not on this page, and in the free space of the game these parts:

<!-- made by compat_page.py: gaps -->
| Free of Leonida, 128 bytes or more | 01.003.001 | 01.002.001 |
| --- | --- | --- |
| Code | `0x8EC9380` to `0x8ECA220`<br>`0x8ECA580` to `0x8ECAB60`<br>`0x8ECABBA` to `0x8ECB700`<br>`0x8ECB880` to `0x8ECBF00` | `0x8F69400` to `0x8F6A220`<br>`0x8F6A5FA` to `0x8F6AB60`<br>`0x8F6ABBA` to `0x8F6BE00` |
| Data | `0xE6E1E18` to `0xE6E1F00`<br>`0xE6E2B00` to `0xE6E2CC0`<br>`0xE6E2F60` to `0xE6E3020`<br>`0xE6E30F0` to `0xE6E3180`<br>`0xE6E3200` to `0xE6E3380`<br>`0xE6E3450` to `0xE6E3500`<br>`0xE6E3BE8` to `0xE6E3E00` | `0xE7C5518` to `0xE7C5600`<br>`0xE7C56D0` to `0xE7C6000`<br>`0xE7C6B00` to `0xE7C6CC0`<br>`0xE7C6F60` to `0xE7C7020`<br>`0xE7C70F0` to `0xE7C7180`<br>`0xE7C7200` to `0xE7C7380`<br>`0xE7C7450` to `0xE7C7500`<br>`0xE7C7BE8` to `0xE7C7E00` |
<!-- end -->

Other mods use some of that space too. On 01.003.001 ViceTuner has `0x8ECB400` to `0x8ECB700`. [`src/game/01.002.001/caves.map`](src/game/01.002.001/caves.map) lists
what we know of others on 01.002.001. So look for zeros first in these parts too.

## Data of the game

These are written while the option is on. Reading them is always fine.

<!-- made by compat_page.py: data -->
| Data | Option | 01.003.001 | 01.002.001 | More |
| --- | --- | --- | --- | --- |
| Frame time and frame lock | Frame Rate, 120 Hz, VRR Low FPS | `0xE2DA8A0`, `0xE6D8228` | `0xE3BE220`, `0xE7BBB08` | VRR Low FPS changes the lock while you play |
| Weather: running change, hold, locked type, season | Weather, Weather Fix | `0xD6B2770`, `0xD6B2780`, `0xD6B2788`, `0xD6B278C`, `0xD6B2B08` | `0xD796D30`, `0xD796D40`, `0xD796D48`, `0xD796D4C`, `0xD7970C8` | Weather Fix only ends what a mission left behind, or puts a wrong season right |
| Weather types (the table is behind this) | Rain Fix, Weather | `0xD6B2440` | `0xD796A00` | the cloud record of a type, for storms its rain too |
| Slot for a color look (timecycle modifier) | Color Filter | `0xD6B8084`, `0xD6B8088`, `0xD6B808C` | `0xD79C5A4`, `0xD79C5A8`, `0xD79C5AC` | and the values of one empty modifier. While the game uses the slot itself, Leonida steps aside |
| Color temperature and tint | No Yellow Tint | `0xD6B7E58`, `0xD6B7E5C` | `0xD79C378`, `0xD79C37C` | in every picture, on hot dry days only |
| Records of body pieces | Jason's Look, Lucia's Look | `0xE47C1C0` | `0xE55FB00` | only pieces of Jason and Lucia: face, eyes, brows, skin |
| Body presets and sets of clothes | Jason's Look, Lucia's Look | `0xE599868`, `0xE47C230` | `0xE67D168`, `0xE55FB70` | build and height |
| Movement files | Jason's Look, Lucia's Look | `0xC343E20` | `0xC3DEDC0` | walk and idle |
| What scripts save (training timers in it) | No Workout | `0xC2A5C30` | `0xC3420D0` | strength and cardio of both, looked at every 5 s |
| Cars that drive a route (how many, the table behind it) | No Rubber Banding | `0xC91FE24` | `0xCA04844` | the block for speed and grip of a race's opponents, ten times a second in a race; ours has `LEE` at `+0x29` of the block |
| Shops and prices | Uncensored | `0xDC0B800`, `0xDC0C460` | `0xDCEF3D0`, `0xDCF0030` | two items more, one price moved |
| Item list | Uncensored | `0xDC09F40` | `0xDCEDB10` | the pictures of three items |
| Radio stations | Custom Radio | `0xDC08A10` | `0xDCEC6C0` | one hidden station becomes Custom |
| The game's own counter | FPS Counter | `0xAF06CD0` | `0xAFAD140` | two bytes |
| Option lists of the settings menu | The two LEONIDA tabs | `0xE685038` | `0xE768928` | list 0x6D126853 is ours, with its ten old entries first |
| Camera and controller 1 | Freecam | `0xD7427B0`, `0xDF7FCB0` | `0xD826970`, `0xE063630` | only while you fly |
<!-- end -->

Most of these are pointers to a list or a table, and what Leonida changes is in there. Time of Day sets the clock with the game's own function.

## Settings menu, buttons, ports, files

- Leonida has two tabs in the game's Settings. For a tab of your own take another page number, and hook the menu somewhere else than at
  the places of "The two LEONIDA tabs" above.

<!-- made by compat_page.py: tabs -->
| Tab | Page number | Key of the tab |
| --- | --- | --- |
| LEONIDA | `0xF2C8EDFE` | `0x1146C434` |
| LEONIDA PLAY | `0x86481735` | `0x4B3E629F` |
<!-- end -->

- Its texts have keys that start with `vip_` or `leonida_`. Its option list has the number `0x6D126853`, its pictures the names `0x4C454F00` to `0x4C454F07`.
- **Buttons:** R3 + D-pad Right (First Person), Left (Freecam), Up (No Clothing), and crouch twice (Prone). Each only while its option is on. R3 + D-pad Down is free.

<!-- made by compat_page.py: ports -->
| UDP port on 127.0.0.1 | What |
| --- | --- |
| 47991 | held while Leonida runs, by VI-Patch too: only one of the two starts |
| 9112 | commands for the radio player |
| 9118 | held by the one radio player that runs |
<!-- end -->

- Leonida has no web page and opens no port to the network.
- `/data/leonida-ee/` is its folder. Please write nothing there.

<!-- made by compat_page.py: files -->
Files there: `clothes.txt`, `colorfilter.txt`, `dismemberment.txt`, `fov.txt`, `fpfovrow.txt`, `freecam.txt`, `gyro.txt`, `gyrorows.txt`, `migrate-retry.txt`, `migrated.txt`, `payload.log`, `radiovol.txt`, `settings.txt`, `starting.txt`, `stickaim.txt`, `store.txt`, `told-40fps.txt`, and the folder `radio/`.
<!-- end -->

<details>
<summary>The numbers of the rows in the two tabs, with the address of each value</summary>

<!-- made by compat_page.py: rows -->
```
 0  0xE80F200  vip_no_vignette
 1  0xE80F204  vip_no_dark_edges
 2  0xE80F208  vip_no_dof
 3  0xE80F20C  vip_no_lens_flare
 5  0xE80F214  vip_ultrawide
 6  0xE80F218  vip_skip_logos
 7  0xE80F21C  vip_no_motion_blur
 8  0xE80F220  vip_no_bloom
 9  0xE80F224  vip_fp_fov
10  0xE80F228  vip_radio_vol
11  0xE80F22C  vip_gyro
12  0xE80F230  vip_gyro_tp
13  0xE80F234  vip_gyro_fp
14  0xE80F238  vip_gyro_sens
15  0xE80F23C  vip_color_filter
16  0xE80F240  vip_filter_strength
17  0xE80F244  vip_no_cam_shake
18  0xE80F248  vip_gyro_sens_y
19  0xE80F24C  vip_gyro_inv_x
20  0xE80F250  vip_gyro_inv_y
23  0xE80F25C  vip_frame_rate
24  0xE80F260  vip_120hz
25  0xE80F264  vip_resolution
26  0xE80F268  vip_pro_preset
27  0xE80F26C  vip_pssr_exposure
28  0xE80F270  vip_tp_fov
29  0xE80F274  vip_first_person
30  0xE80F278  vip_freecam
31  0xE80F27C  vip_weather_fix
32  0xE80F280  vip_rain_fix
33  0xE80F284  vip_no_criminal_profile
34  0xE80F288  vip_atm_steps
35  0xE80F28C  vip_smooth_steering
36  0xE80F290  vip_custom_radio
37  0xE80F294  vip_close_game_fix
38  0xE80F298  vip_rp_vibration
39  0xE80F29C  vip_allow_recording
40  0xE80F2A0  vip_store_notice
41  0xE80F2A4  vip_hidden_settings
42  0xE80F2A8  vip_no_clothing
43  0xE80F2AC  vip_gore_bodies
44  0xE80F2B0  vip_dismemberment
45  0xE80F2B4  vip_explosion_gore
46  0xE80F2B8  vip_weather
47  0xE80F2BC  vip_time_of_day
48  0xE80F2C0  vip_jason_look
49  0xE80F2C4  vip_water_sun
50  0xE80F2C8  vip_menu_music
51  0xE80F2CC  vip_cash_keypad
52  0xE80F2D0  vip_au_items
53  0xE80F2D4  vip_update_check
54  0xE80F2D8  vip_no_heat_haze
55  0xE80F2DC  vip_fps_counter
56  0xE80F2E0  vip_no_yellow_tint
57  0xE80F2E4  vip_lucia_look
58  0xE80F2E8  vip_prone
59  0xE80F2EC  vip_no_workout
60  0xE80F2F0  vip_no_relationship_loss
61  0xE80F2F4  vip_more_map_markers
62  0xE80F2F8  vip_fp_sights
63  0xE80F2FC  vip_messages
64  0xE80F300  vip_jason_hair
65  0xE80F304  vip_jason_beard
66  0xE80F308  vip_lucia_hair
67  0xE80F30C  vip_vrr_low_fps
68  0xE80F310  vip_no_rubber_banding
69  0xE80F314  vip_lock_criminal_profile
71  0xE80F31C  vip_camera_distance
72  0xE80F320  vip_vehicle_camera_distance
75  0xE80F32C  vip_stick_aim
78  0xE80F338  vip_ads_speed_x
79  0xE80F33C  vip_ads_speed_y
80  0xE80F340  vip_ads_boost_x
81  0xE80F344  vip_ads_boost_y
82  0xE80F348  vip_ads_ramp
83  0xE80F34C  vip_look_dampening
84  0xE80F350  vip_look_curve
85  0xE80F354  vip_right_deadzone
86  0xE80F358  vip_aim_preset
87  0xE80F35C  vip_tweak_aiming
88  0xE80F360  vip_tweak_zone
89  0xE80F364  vip_tweak_offset
```
<!-- end -->

</details>

## What breaks

- **The same address with other bytes.** The second one does not get in, or the game jumps into the middle of something.
- **Frame rate from one mod, 120 Hz from the other.** The game then works out the wrong number of refreshes for a picture and the rate does not hold.
- **Two mods that steer the weather.** They undo each other. This is Weather, Weather Fix and Rain Fix here. While another mod holds the sound pointer,
  as OpenLeonidaMenu does, Weather Fix leaves a locked weather alone, because it may be the player's own.
- **Swapping the whole player model while a look is on.** Jason's Look and Lucia's Look change the body pieces of Jason and Lucia. With another model in their place the
  pieces no longer belong to the person. Use one of the two.
- **"Original" bytes at the end.** If your mod writes back what it once read, and Leonida came in between, the game loses half of an option and can crash.

## Known mods

"Tested" means that both ran in the same game on our console. Everything else here is only read in the source.
Last look at new versions: 29 December 2026.

### ViceTuner

[ViceTuner](https://github.com/HSgod/ViceTuner), **tested: 2.4.4** (the newest one) on 01.003.001, with ViceTuner loaded first: its own frame rate, the same rate
in both, and different rates. Not tested: Leonida first, 01.002.001, its frame generation and its VRR help.

Its own code and data touch nothing of Leonida. If the game's `libc.prx` has no room, its frame generation goes into the free space of the game and looks for empty bytes there itself.

| ViceTuner | Leonida | In both |
| --- | --- | --- |
| `fps`, always on | Frame Rate | the same bytes when the rate is the same |
| `refresh_hz=auto` | 120 Hz | both want `sceVideoOutOpen`, the first one gets it |
| `res_pct` | Resolution | same place, other bytes |
| `fov_scale` | Field of view | one shared place, other bytes |
| `motion_blur=0` | No Motion Blur | same place, other bytes |
| `sky_fix` | No Dark Edges | the same bytes on 01.002.001, others on 01.003.001 |
| `skip_intro` | Skip Intro Logos | the same bytes |
| `weather_fix` | Weather Fix | no shared place, but both set the season |
| looks | Color Filter | no shared place, both are seen on top of each other |

**Its check at the start.** Before it does anything, ViceTuner looks at the two places of the frame rate and stops with "eboot bytes do not match" when they
are not as it expects. We ran that check of 2.4.4 on a PC with Leonida's bytes in place:

| Leonida was first with | ViceTuner on 01.003.001 | ViceTuner on 01.002.001 |
| --- | --- | --- |
| 60 FPS | goes on only with `fps=60` | goes on |
| 40 FPS | goes on only with `fps=40` | stops with every rate, because of the frame lock byte beside it |

With ViceTuner first there is no such problem. What players should set: [README](README.md#vicetuner).

### OpenLeonidaMenu

[OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu), **tested: 0.4.1 and 0.5.1** (a short test) on 01.003.001, with the menu loaded in story mode after
Leonida, 0.4.1 also before it. 0.6.1 is **not tested yet**. Its five hooks are where they were in 0.5.1, and none of them is at a place of Leonida.

- Both use the controller pointer, and each calls the other. It holds the sound pointer, Leonida sits inside the function behind it.
- Since 0.5.0 it keeps itself in shared memory, so it takes nothing of the few MB the game has left.
- Both use R3 + D-pad Right and Left. The menu's can be changed in its settings.
- Weather, clock, field of view, clothes and model are in both: use each in one of them.
- Not tested on 01.002.001.

A menu made from it has the same hooks. If it adds a `CodeHook` of its own, look its place up in the list below. The two of the full menu are free of Leonida.

### Others

None of these was tested together with Leonida.

| Mod | Beside Leonida |
| --- | --- |
| [VI-Patch](https://github.com/ZiZc3/VI-Patch) | No. Leonida comes from it and uses the same places. It does not start while VI-Patch runs. |
| [FGNG](https://github.com/Swordpdf/ps5-fgng) 1.0.0 | No. Both use the free data at the end of the game, the same three places of the settings menu, and the frame rate. |
| [LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen) 2.0 | 01.002.001 only. Same places: frame rate, resolution, field of view, motion blur. Part of its data is where Custom Radio has its own. |
| [HQ Cash Control](https://github.com/Amirreza-HQ/hq-cash-control) 1.1.8 | Instead of Cash Steps. When Leonida sees its hook, it leaves the cash screens to it until the next start of the game. |
| GTA VI cheats of [HEN-Cheats-Collection](https://github.com/TeeKay87/HEN-Cheats-Collection) | 01.003.001: their switches are at `0xE6E2020` to `0xE6E2102` and their main code at `0x8ECB000` to `0x8ECB787`, both on top of Custom Radio. 01.002.001: some write over First Person, field of view, 120 Hz and the loader of the own block. |

## Every place, for a search

`n` is the number of bytes. Code in Leonida's own memory is not listed, and a jump into it can end at another address there than in this list.

<details>
<summary>01.003.001</summary>

<!-- made by compat_page.py: all of 01.003.001 -->
```
address     n  the game                                    Leonida                                     option
0xF36F7     4  d405f10d                                    3c1db009                                    PS5 Pro Preset 2 (TAA)
0xF373A     4  9105f10d                                    f91cb009                                    PS5 Pro Preset 2 (TAA)
0xF70CE     4  fdcbf00d                                    65e3af09                                    PS5 Pro Preset 2 (TAA)
0xF711D     4  aecbf00d                                    16e3af09                                    PS5 Pro Preset 2 (TAA)
0xF72BE     4  0dcaf00d                                    75e1af09                                    PS5 Pro Preset 2 (TAA)
0xF72FF     4  ccc9f00d                                    34e1af09                                    PS5 Pro Preset 2 (TAA)
0xFBC7C     4  4f80f00d                                    b797af09                                    PS5 Pro Preset 2 (TAA)
0x5466EE    7  4c8bbd60fdffff                              e9bdb92b0e9090                              Custom Radio
0x547689    7  4c8bbd60fdffff                              e952aa2b0e9090                              Custom Radio
0x5CC5F0    8  e04881ecc0030000                            e0e90a60230e9090                            Custom Radio
0x6CE164    5  0fb6440f20                                  e9e75f150e                                  Menu Music
0x7D147C    4  4f28830d                                    b73f4209                                    PS5 Pro Preset 2 (TAA)
0x7D4B93    4  38f1820d                                    a0084209                                    PS5 Pro Preset 2 (TAA)
0x7F02CE    4  fd39810d                                    65514009                                    PS5 Pro Preset 2 (TAA)
0x9730CE    1  84                                          80                                          No Vignette
0x9730F5    1  84                                          80                                          No Vignette
0x97323F    9  c4c17a1086f4010000                          c4e17a1005f0584b09                          No Lens Flare, No Bloom
0x973250    6  0f87250b0000                                e9260b000090                                No Lens Flare, No Bloom
0x973266    7  803d1f4ed40c01                              e995dee80d9090                              Color Filter
0x973D83    4  2c5e924b                                    94ade917                                    No Lens Flare
0x973D9D    4  2c5e924b                                    94ade917                                    No Lens Flare
0x97420C    5  e89f95ed02                                  e8ef7c5508                                  No Bloom
0x979C75    7  f605d88bdc0c04                              e9140655086690                              Third and First Person FOV
0x97B89C    7  4c8db580f1ffff                              e985cae90d9090                              Freecam
0x97C05C    8  c5fa100dd4c1d50d                            e9e5e154080f1f00                            Ultrawide
0x97C0AB    8  c5fa1085d0f1ffff                            e9c0e154080f1f00                            Third and First Person FOV
0x97C1A0    8  c5fb1085d0f1ffff                            e9d5e054080f1f00                            Third and First Person FOV
0xC4FBD4    7  488b05f536af0c                              e927bebc0d6690                              First Person Sights
0xCAACC0    4  c5f057c9                                    c3909090                                    No Camera Shake
0xD17775    5  e8d65a7301                                  e8864ab00d                                  Cash Keypad
0xDD9A4D    5  e8ce040000                                  e8ae25a40d                                  Cash Steps
0xF40A86    5  e805c9c6ff                                  e885c58d0d                                  Prone
0xF9B98A    4  4283060d                                    aa9ac508                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0xF9C0B0    7  554889e5415653                              e9bb60860d9090                              Custom Radio
0xFA75D2    5  e8b95dc0ff                                  e8295a870d                                  Prone
0xFA7620    5  e8cb370000                                  e8db5d870d                                  Prone
0x111AF6D   5  c5f8594310                                  e98e0d700d                                  Camera Distance, Vehicle Camera Distance
0x111B047   8  c5f8298d60ffffff                            e9040e700d909090                            Camera Distance, Vehicle Camera Distance
0x118538E   7  4c8ba548efffff                              e96dcc670d9090                              Custom Radio
0x1185B85  12  488b44d740488b9068030000                    e976c6670d90909090909090                    Custom Radio
0x14C0E60   8  c5fa1005f06f1f0c                            e99ba3350d909090                            No Yellow Tint
0x14CB4D5   6  0f848d070000                                e926cf340d90                                Weather, Time of Day
0x173A35C   8  c5fa118bdc060000                            e960ff78070f1f00                            Third and First Person FOV
0x173A35C   8  c5fa118bdc060000                            e9bffe78070f1f00                            Ultrawide
0x18998BF   7  803d5ac5e10c00                              e9bca7f80c9090                              Menu Music
0x194DF72   7  488d05678d5b09                              e989aaec0c9090                              FPS Counter
0x1A65733   4  99e5590c                                    01fd1808                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x1B0BBE4   5  e82749ffff                                  e817d4d00c                                  Own pictures (tabs, Custom Radio, Uncensored)
0x1E19C40   8  554889e541574156                            e9bbeb9f0c909090                            The two LEONIDA tabs
0x1E89EAD   6  498b064c89f7                                e9ced3990c90                                Better Aim: turning in the first person sights
0x1FE7499   5  e862119f04                                  e8881b830c                                  Own pictures (tabs, Custom Radio, Uncensored)
0x2398293   5  e858348c06                                  e8d8ce480c                                  Pictures beside rows of the tabs
0x26BBCF5   5  e8c66ec6fd                                  e80ea3150c                                  Uncensored
0x287C982   4  4973780b                                    b18a3707                                    PS5 Pro Preset 2 (TAA)
0x299AF77   4  548d660b                                    bca42507                                    PS5 Pro Preset 2 (TAA)
0x2E0B2D5   5  e8c60234fe                                  e8a61ea10b                                  Prone
0x3014DB5   5  e8e66713fe                                  e8b683800b                                  Prone
0x3430E02   5  e889010000                                  e8f9423f0b                                  Pictures beside rows of the tabs
0x3431501   5  e88afaffff                                  e8123c3f0b                                  Pictures beside rows of the tabs
0x343D004   4  c76cbc0a                                    2f847b06                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x36EF1EF   5  e8bc7cac02                                  b800000000                                  No Heat Haze
0x36F0BC0   2  0f84                                        0f81                                        No Depth of Field
0x36F0E3F   1  74                                          71                                          No Depth of Field
0x36F2D42   2  0f84                                        0f81                                        No Depth of Field
0x36F8143   6  0f8448020000                                0f8140020000                                No Depth of Field
0x370F503   4  c8478f0a                                    305f4e06                                    PS5 Pro Preset 2 (TAA)
0x370F557   4  74478f0a                                    dc5e4e06                                    PS5 Pro Preset 2 (TAA)
0x370F6B9   4  12468f0a                                    7a5d4e06                                    PS5 Pro Preset 2 (TAA)
0x37154D6   5  e815635405                                  e8b73b100b                                  Own pictures (tabs, Custom Radio, Uncensored)
0x3C977BB   4  10c5360a                                    78dcf505                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3D1BA9D   4  2f822e0a                                    9799ed05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3D1BD90   4  3c7f2e0a                                    a496ed05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3D1DD04   6  8b831c0e0000                                b82800000090                                Frame Rate 2 (40 FPS)
0x3D1DD04   6  8b831c0e0000                                b83c00000090                                Frame Rate 1 (60 FPS)
0x3D1DD0A   7  c60517a59b0aff                              c60517a59b0a03                              Frame Rate 2 (40 FPS)
0x3D1DDA6   8  c5fa11053242de06                            9090909090909090                            Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
0x3FC24D8   7  c605495d710aff                              c605495d710a03                              Frame Rate 2 (40 FPS)
0x3FC24F1   7  418b8604020000                              b8280000006690                              Frame Rate 2 (40 FPS)
0x3FC24F1   7  418b8604020000                              b83c0000006690                              Frame Rate 1 (60 FPS)
0x402DFB5   5  e8f698e904                                  e8cfc4e904                                  120 Hz
0x40706A2   4  2a36f909                                    924db805                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x409E2A1   8  c5fa1105373da606                            9090909090909090                            Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
0x432C793   9  cccccccccccccccccc                          c7470801000000eb0f                          Skip Intro Logos
0x432C7A0  16  e94be8ffffcccccccccccccccccccccc            817f04a45f0e057502ebe8e940e8ffff            Skip Intro Logos
0x43581AE   1  3c                                          78                                          120 Hz
0x43581C8   1  3d                                          79                                          120 Hz
0x43596FD   4  cfa5ca09                                    37bd8905                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x43902CF   2  20c8                                        b001                                        Remote Play Vibration Fix
0x445195D   4  6f23bb09                                    d73a7a05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x44530A0   4  2c0cbb09                                    94237a05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x452B081   6  c4c172594e30                                e9f105000090                                No Camera Shake
0x452B6F4   5  c5fa594730                                  e90f060000                                  No Camera Shake
0x47FB2F8   7  803d21abeb0900                              eb339090909090                              Menu Music
0x48005B5   7  803d6458eb0900                              e9c10000009090                              Menu Music
0x4A84D03  19  80bbd8000000018b83980000000f84500d0000      e9d84544049090909090909090909090909090      First Person
0x4A9A888   9  c4c17b1086001c0000                          e973c9d80990909090                          Better Aim: turning in the first person sights
0x4FD01E0   6  0f8689010000                                e91b1e840990                                Dismemberment
0x4FD06F5   4  48214d80                                    0f1f4000                                    Dismemberment
0x50A7309   1  75                                          eb                                          Offline Store Notice
0x50B18CD   7  498b45004c89ef                              e87e6f76096690                              The two LEONIDA tabs
0x50E9AA7   3  83ff0a                                      83ff3c                                      More Map Markers
0x519E170   5  e8dbfba003                                  e80ba86709                                  The two LEONIDA tabs
0x51C878A   2  b102                                        b100                                        The two LEONIDA tabs
0x55BF873   5  e8c8e6abfc                                  e8f8ca2609                                  Uncensored
0x573BE66   5  e835f7a0fb                                  e825130e09                                  Prone
0x573C1CD   5  e8cef3a0fb                                  e8be0f0e09                                  Prone
0x5B2391A   5  e811318afa                                  e8e1a6cf08                                  Looks, hair and beard of Jason and Lucia
0x5B2400E   5  e81dceffff                                  e85da1cf08                                  Looks, hair and beard of Jason and Lucia
0x5B2F359   6  0f84ac000000                                e9b74cce0890                                No Clothing
0x5C84D90   1  73                                          eb                                          Explosion Dismemberment
0x5D3336B   8  c5f2588344010000                            e99085ae08909090                            Lock Criminal Profile
0x5D3353C   8  c5fa118b44010000                            e95f761903909090                            No Criminal Profile
0x5F3CCCE   4  10270000                                    ffffff7f                                    Gore Dead Bodies
0x61F4A15   4  b6f2e007                                    1e0aa003                                    PS5 Pro Preset 2 (TAA)
0x61F4AAD   4  1ef2e007                                    8609a003                                    PS5 Pro Preset 2 (TAA)
0x61F528A   4  41eae007                                    a901a003                                    PS5 Pro Preset 2 (TAA)
0x61F57B8   4  13e5e007                                    7bfc9f03                                    PS5 Pro Preset 2 (TAA)
0x61F5AE0   7  c745b801000000                              c745b803000000                              PSSR Auto Exposure
0x61F98E0  21  c4e27918051b099e03c5f8138790000000c3cccccc  c787900000000000003fc787940000000000003fc3  Resolution
0x61F98E0  21  c4e27918051b099e03c5f8138790000000c3cccccc  c78790000000abaaaa3ec78794000000abaaaa3ec3  Resolution
0x6300FD0   4  fb2cd007                                    63448f03                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x633C716   5  e895a7e7ff                                  b800000000                                  No Heat Haze
0x633D30C   4  bf69cc07                                    27818b03                                    PS5 Pro Preset 2 (TAA)
0x63C6BEC   4  dfd0c307                                    47e88203                                    PS5 Pro Preset 2 (TAA)
0x63C7260   4  6bcac307                                    d3e18203                                    PS5 Pro Preset 2 (TAA)
0x63CD689   8  c5f810054f842e07                            c5f81005dffc8003                            No Dark Edges
0x63CD6A4   8  c5fa100550842e07                            c5fa1005947d8203                            No Dark Edges
0x63CD6B2   9  c5f8c60545842e074c                          c5f8c605857d82034c                          No Dark Edges
0x63CD76E   8  c5fa1005de832e07                            c5fa1005ca7c8203                            No Dark Edges
0x63CD77C   9  c5f8c605d3832e074c                          c5f8c605bb7c82034c                          No Dark Edges
0x63D20F6   6  8a8028050000                                c7c000000000                                No Motion Blur
0x64885D2   1  20                                          01                                          Close Game Fix
0x64CAA63   8  c5fa118044010000                            e91801a002909090                            No Criminal Profile
0x6596E50   5  be01000000                                  e96bd22808                                  Menu Music
0x65B857E   9  c4c17a598fd40f0000                          e97dba260890909090                          Menu Music
0x69F31C2   6  f7b964090000                                e959efe00790                                Custom Radio
0x6AD4AC8   5  e833bb80fc                                  e88206d407                                  No Clothing
0x6AD6598   5  e863a080fc                                  e8b2ebd307                                  No Clothing
0x6B3F19B   4  71add5fa                                    6144cc07                                    Offline Store Notice
0x6B98F24   5  e9c78046f9                                  e9dfbac707                                  No Clothing
0x6BC8B1A  13  c5fa104308c5fa118044010000                  e9412030029090909090909090                  No Criminal Profile
0x6BC8DC7   8  418b8c2488010000                            e9742ac507909090                            No Relationship Loss
0x6BC99B1   6  8b997c010000                                e94a1ec50790                                No Relationship Loss
0x6BCCB8A   7  48638048010000                              31c00f1f440000                              No Criminal Profile
0x6C4F8E6   5  e855173bf9                                  e81567bc07                                  Uncensored
0x6C5BF67   5  e8d4503af9                                  e894a0bb07                                  Uncensored
0x6C5C858   5  e993473af9                                  e93b98bb07                                  Uncensored
0x6C71905   5  e886e9b1fc                                  e836aabb07                                  Uncensored
0x6C71C05   5  e886e6b1fc                                  e836a7bb07                                  Uncensored
0x6E71037   4  942c1907                                    fc43d802                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8259DAA   4  c2aee4fc                                    92935a06                                    Offline Store Notice
0x82F7D77   2  20c8                                        b001                                        Remote Play Vibration Fix
0x8386FD3   7  488b3deea3bf05                              e9281049069090                              Freecam
0x8386FDF   7  80bf5c04000000                              e91cd048069090                              No Clothing
0x8389FC2   7  83bbb005000000                              e93905b4009090                              Own memory block
0x8389FC2   7  83bbb005000000                              e9396047069090                              Gyro Aim, Better Aim
0x838A8F9   5  c578134338                                  e9028e4706                                  Smooth Steering
0x83A09B3   4  1833c605                                    804a8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A09D0   4  fb32c605                                    634a8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A0A90   4  3b32c605                                    a3498501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A0AAD   4  1e32c605                                    86498501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A2435   4  9618c605                                    fe2f8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A2452   4  7918c605                                    e12f8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A2516   4  b517c605                                    1d2f8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83A2533   4  9817c605                                    002f8501                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x83F26A4   8  89f981c900100000                            89f981e1fffdfbff                            Uncensored
0x8491431   5  e84a64a300                                  e87c90a300                                  120 Hz
0x84915CE   1  3c                                          78                                          120 Hz
0x84915E8   1  3d                                          79                                          120 Hz
0x849182B   4  a024b705                                    083c7601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x849703C   1  3c                                          78                                          120 Hz
0x8497057   1  3d                                          79                                          120 Hz
0x8521FB8   2  89c7                                        eb4d                                        Allow Recording Everywhere
0x8ADB778   4  54855205                                    bc9c1101                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8B8C9A8   4  447a6dfa                                    5467c705                                    Offline Store Notice
0x8CC1CA1   1  75                                          eb                                          Allow Recording Everywhere
0x8CC1CE0   1  75                                          eb                                          Allow Recording Everywhere
0xA2AD0B0   8  a pointer                                   a pointer to our code                       Custom Radio
0xA346878   8  a pointer                                   a pointer to our code                       Cash Steps
0xA346AF8   8  a pointer                                   a pointer to our code                       120 Hz
0xAAEF598   4  f118b18c                                    00000000                                    The two LEONIDA tabs
0xAAEF5B8   4  f118b18c                                    00000000                                    The two LEONIDA tabs
0xAB01FE0   4  8988083d                                    3ec3ae39                                    Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
```
<!-- end -->

</details>

<details>
<summary>01.002.001</summary>

<!-- made by compat_page.py: all of 01.002.001 -->
```
address     n  the game                                    Leonida                                     option
0xF3447     4  0442ff0d                                    8c37ba09                                    PS5 Pro Preset 2 (TAA)
0xF348A     4  c141ff0d                                    4937ba09                                    PS5 Pro Preset 2 (TAA)
0xF6E24     4  2708ff0d                                    affdb909                                    PS5 Pro Preset 2 (TAA)
0xF6E73     4  d807ff0d                                    60fdb909                                    PS5 Pro Preset 2 (TAA)
0xF7014     4  3706ff0d                                    bffbb909                                    PS5 Pro Preset 2 (TAA)
0xF7055     4  f605ff0d                                    7efbb909                                    PS5 Pro Preset 2 (TAA)
0xFB9C9     4  82bcfe0d                                    0ab2b909                                    PS5 Pro Preset 2 (TAA)
0x356285    4  c613d90d                                    4e099409                                    PS5 Pro Preset 2 (TAA)
0x604A00    8  e04881ecc0030000                            e0e9fadb1f0e9090                            Custom Radio
0x6D9D0E    7  4c8ba560fdffff                              e99d83120e9090                              Custom Radio
0x6DACB9    7  4c8ba560fdffff                              e92274120e9090                              Custom Radio
0x7E6541    5  0fb6440f20                                  e90adc030e                                  Menu Music
0xA722B0    1  85                                          81                                          No Vignette
0xA724CE    1  85                                          81                                          No Vignette
0xA727E9    9  c4c17a1086f4010000                          c4e17a100576a34509                          No Lens Flare, No Bloom
0xA727FA    6  0f87ec070000                                e9ed07000090                                No Lens Flare, No Bloom
0xA72810    7  803d959dd20c01                              e9ebe8d80d9090                              Color Filter
0xA72FF4    4  2c5e924b                                    94ade917                                    No Lens Flare
0xA7300E    4  2c5e924b                                    94ade917                                    No Lens Flare
0xA732BA    5  e811c7f002                                  e8418c4f08                                  No Bloom
0xA78625    7  f605e8e3da0c04                              e9641c4f086690                              Third and First Person FOV
0xA79B4C    7  4c8db580f1ffff                              e9d5e7d90d9090                              Freecam
0xA7A30C    8  c5fa100d0418d40d                            e935ff4e080f1f00                            Ultrawide
0xA7A35B    8  c5fa1085d0f1ffff                            e910ff4e080f1f00                            Third and First Person FOV
0xA7A44C    8  c5fb1085d0f1ffff                            e929fe4e080f1f00                            Third and First Person FOV
0xB643C2    5  e869ae0a00                                  e8398ccb0d                                  Prone
0xB64410    5  e88ba2ffff                                  e8eb8fcb0d                                  Prone
0xE4397C    7  4c8ba548efffff                              e97fe69b0d9090                              Custom Radio
0xE4416B   12  488b44d740488b9068030000                    e990e09b0d90909090909090                    Custom Radio
0xE8FEC5    5  e8d6806d01                                  e836c3980d                                  Cash Keypad
0xEC6C40    4  c5f057c9                                    c3909090                                    No Camera Shake
0xF26E9D    5  c5f8594310                                  e95e4e8f0d                                  Camera Distance, Vehicle Camera Distance
0xF26F77    8  c5f8298d60ffffff                            e9d44e8f0d909090                            Camera Distance, Vehicle Camera Distance
0xF9A6E1    5  e87a040000                                  e81a19880d                                  Cash Steps
0x101F632   5  e8f9fbbeff                                  e8d9d97f0d                                  Prone
0x1071014   4  3866070d                                    c05bc208                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x1086726   7  488b05630d7a0c                              e9d552790d6690                              First Person Sights
0x14960F2   4  5915c50c                                    e10a8008                                    PS5 Pro Preset 2 (TAA)
0x14997A6   4  a5dec40c                                    2dd47f08                                    PS5 Pro Preset 2 (TAA)
0x14EFCAB   8  c5fa1005c5c62a0c                            e950b5320d909090                            No Yellow Tint
0x151BF25   7  833dd464ab0900                              e9d6e4a407cccc                              Weather Fix
0x151BF2C   6  0f8403090000                                e9cfc42f0d90                                Weather, Time of Day
0x164218F   7  803d6a75150d00                              e9ec1e1e0d9090                              Menu Music
0x1751E92   7  488d05b7b28509                              e9696b0c0d9090                              FPS Counter
0x196C03C   8  c5fa118bdc060000                            e980e25f070f1f00                            Third and First Person FOV
0x196C03C   8  c5fa118bdc060000                            e9dfe15f070f1f00                            Ultrawide
0x1B482B0   7  554889e5415653                              e9bb9ecb0c9090                              Custom Radio
0x1C96653   4  f90f450c                                    81050008                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x1EDFC19   5  e8f26fbd04                                  e80894930c                                  Own pictures (tabs, Custom Radio, Uncensored)
0x1F6B340   8  554889e541574156                            e9bbd48a0c909090                            The two LEONIDA tabs
0x222DBD2   5  e889010000                                  e829755f0c                                  Pictures beside rows of the tabs
0x222E2D1   5  e88afaffff                                  e8426e5f0c                                  Pictures beside rows of the tabs
0x2402FD6   5  e835de8e06                                  e8b760410c                                  Own pictures (tabs, Custom Radio, Uncensored)
0x240A343   5  e8c8698e06                                  e828ae410c                                  Pictures beside rows of the tabs
0x2850D35   5  e816ada9fe                                  e836c4fc0b                                  Prone
0x28B0355   5  e86667cdfd                                  e8ae5cf60b                                  Uncensored
0x2993532   4  1941750b                                    a1363007                                    PS5 Pro Preset 2 (TAA)
0x2AFC167   4  e4b45e0b                                    6caa1907                                    PS5 Pro Preset 2 (TAA)
0x2DC2A75   5  e8d68f52fe                                  e806a7a50b                                  Prone
0x31B1963   5  e8485dadfe                                  e89876660b                                  Own pictures (tabs, Custom Radio, Uncensored)
0x3509C44   4  07dabd0a                                    8fcf7806                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3837EFF   5  e8ec19a702                                  b800000000                                  No Heat Haze
0x38398D0   2  0f84                                        0f81                                        No Depth of Field
0x3839B50   1  74                                          71                                          No Depth of Field
0x383BA3E   2  0f84                                        0f81                                        No Depth of Field
0x3840E31   6  0f8448020000                                0f8140020000                                No Depth of Field
0x385824A   4  01f4880a                                    89e94306                                    PS5 Pro Preset 2 (TAA)
0x385829E   4  adf3880a                                    35e94306                                    PS5 Pro Preset 2 (TAA)
0x38583DC   4  6ff2880a                                    f7e74306                                    PS5 Pro Preset 2 (TAA)
0x38E6ABD   4  8f0b800a                                    17013b06                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3E0FB6B   4  e07a2d0a                                    6870e805                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3F71EE0   4  6c57170a                                    f44cd205                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x3F73E51   6  8b831c0e0000                                b82800000090                                Frame Rate 2 (40 FPS)
0x3F73E51   6  8b831c0e0000                                b83c00000090                                Frame Rate 1 (60 FPS)
0x3F73E57   7  c605aa7c840aff                              c605aa7c840a03                              Frame Rate 2 (40 FPS)
0x3F73EF3   8  c5fa1105a575c306                            9090909090909090                            Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
0x40D2BC8   7  c605398f6e0aff                              c605398f6e0a03                              Frame Rate 2 (40 FPS)
0x40D2BE1   7  418b8604020000                              b8280000006690                              Frame Rate 2 (40 FPS)
0x40D2BE1   7  418b8604020000                              b83c0000006690                              Frame Rate 1 (60 FPS)
0x417C785   5  e836b1de04                                  e8fff6de04                                  120 Hz
0x41C5882   4  ca1df209                                    5213ad05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x41EC831   8  c5fa110567ec9b06                            9090909090909090                            Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
0x4477F43   9  cccccccccccccccccc                          c7470801000000eb0f                          Skip Intro Logos
0x4477F50  16  e94be8ffffcccccccccccccccccccccc            817f04a45f0e057502ebe8e940e8ffff            Skip Intro Logos
0x44A326E   1  3c                                          78                                          120 Hz
0x44A3288   1  3d                                          79                                          120 Hz
0x44A46E3   4  692fc409                                    f1247f05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x44DAF4F   2  20c8                                        b001                                        Remote Play Vibration Fix
0x459BCAD   4  9fb9b409                                    27af6f05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x459D560   4  eca0b409                                    74966f05                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x467BFA1   6  c4c172594e30                                e9f105000090                                No Camera Shake
0x467C614   5  c5fa594730                                  e90f060000                                  No Camera Shake
0x4945A3C   7  803dbd3ce50900                              eb339090909090                              Menu Music
0x494A6F5   7  803d04f0e40900                              e9c10000009090                              Menu Music
0x4BBE045  19  80bbd4000000018b83980000000f84f60c0000      e996b23a049090909090909090909090909090      First Person
0x50F36DA   6  0f867b010000                                e921e9710990                                Dismemberment
0x50F3BB8   4  48214d80                                    0f1f4000                                    Dismemberment
0x51C7A09   1  75                                          eb                                          Offline Store Notice
0x51D207E   7  498b45004c89ef                              e8cd6764096690                              The two LEONIDA tabs
0x520AB81   3  83ff0a                                      83ff3c                                      More Map Markers
0x52BF070   5  e8cb399803                                  e80b995509                                  The two LEONIDA tabs
0x52E964A   2  b102                                        b100                                        The two LEONIDA tabs
0x56C8943   5  e87815a1fc                                  e8283a1609                                  Uncensored
0x5842536   5  e81595aafb                                  e855acfd08                                  Prone
0x58428A4   5  e8a791aafb                                  e8e7a8fd08                                  Prone
0x5C2BABA   5  e8f12380fa                                  e84125bf08                                  Looks, hair and beard of Jason and Lucia
0x5C2C1AE   5  e81dceffff                                  e8bd1fbf08                                  Looks, hair and beard of Jason and Lucia
0x5C38F59   6  0f84ac000000                                e9b7b0bd0890                                No Clothing
0x5D7A657   1  73                                          eb                                          Explosion Dismemberment
0x5E29975   9  c4c172588644010000                          e9861f9f0890909090                          Lock Criminal Profile
0x5E29B10   9  c4c17a118e44010000                          e98b10140390909090                          No Criminal Profile
0x603702E   4  10270000                                    ffffff7f                                    Gore Dead Bodies
0x62E5EF5   4  5617e007                                    de0c9b03                                    PS5 Pro Preset 2 (TAA)
0x62E5F8D   4  be16e007                                    460c9b03                                    PS5 Pro Preset 2 (TAA)
0x62E676A   4  e10ee007                                    69049b03                                    PS5 Pro Preset 2 (TAA)
0x62E6C98   4  b309e007                                    3bff9a03                                    PS5 Pro Preset 2 (TAA)
0x62E6FC0   7  c745b801000000                              c745b803000000                              PSSR Auto Exposure
0x62EADC0  21  c4e2791805230c9903c5f8138790000000c3cccccc  c787900000000000003fc787940000000000003fc3  Resolution
0x62EADC0  21  c4e2791805230c9903c5f8138790000000c3cccccc  c78790000000abaaaa3ec78794000000abaaaa3ec3  Resolution
0x63EF6B0   4  9b7fcf07                                    23758a03                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x642AB86   5  e865ede7ff                                  b800000000                                  No Heat Haze
0x642B77C   4  cfbecb07                                    57b48603                                    PS5 Pro Preset 2 (TAA)
0x64B09CC   4  7f6cc307                                    07627e03                                    PS5 Pro Preset 2 (TAA)
0x64B1040   4  0b66c307                                    935b7e03                                    PS5 Pro Preset 2 (TAA)
0x64B7466   8  c5f81005fe2b2e07                            c5f81005e2767c03                            No Dark Edges
0x64B7481   8  c5fa1005ff2b2e07                            c5fa100557f77d03                            No Dark Edges
0x64B748F   9  c5f8c605f42b2e074c                          c5f8c60548f77d034c                          No Dark Edges
0x64B754B   8  c5fa10058d2b2e07                            c5fa10058df67d03                            No Dark Edges
0x64B7559   9  c5f8c605822b2e074c                          c5f8c6057ef67d034c                          No Dark Edges
0x64BBF36   6  8a8028050000                                c7c000000000                                No Motion Blur
0x65743B2   1  20                                          01                                          Close Game Fix
0x65B5823   8  c5fa118044010000                            e958539b02909090                            No Criminal Profile
0x667FEF0   5  be01000000                                  e9cb411a08                                  Menu Music
0x66A0242   9  c4c17a598fd40f0000                          e9b93d180890909090                          Menu Music
0x6AD1382   6  f7b964090000                                e9990dd30790                                Custom Radio
0x6BB2A98   5  e8139adffb                                  e8b226c607                                  No Clothing
0x6BB4568   5  e8437fdffb                                  e8e20bc607                                  No Clothing
0x6C21D6B   4  810aa2fa                                    9118be07                                    Offline Store Notice
0x6C7C244   5  e9b74d38f9                                  e9bf87b907                                  No Clothing
0x6CADD7A  13  c5fa104308c5fa118044010000                  e9e1cd2b029090909090909090                  No Criminal Profile
0x6CAE027   8  418b8c2488010000                            e914d8b607909090                            No Relationship Loss
0x6CAEC11   6  8b997c010000                                e9eacbb60790                                No Relationship Loss
0x6CB1ABA   7  48638048010000                              31c00f1f440000                              No Criminal Profile
0x6D34646   5  e805ca2cf9                                  e8b519ae07                                  Uncensored
0x6D40C77   5  e8d4032cf9                                  e88453ad07                                  Uncensored
0x6D41A50   5  e9abf52bf9                                  e94346ad07                                  Uncensored
0x6D562D5   5  e8962ab5fc                                  e86660ad07                                  Uncensored
0x6D565D5   5  e89627b5fc                                  e8665dad07                                  Uncensored
0x6F56C17   4  340a1907                                    bcffd302                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x82E906A   4  02c3edfc                                    d2a05106                                    Offline Store Notice
0x8386047   2  20c8                                        b001                                        Remote Play Vibration Fix
0x840F873   7  488b3dce54c505                              e9888740069090                              Freecam
0x840F87F   7  80bf5c04000000                              e97c4740069090                              No Clothing
0x8412402   7  83bbb005000000                              e9796fb5009090                              Own memory block
0x8412402   7  83bbb005000000                              e9f9db3e069090                              Gyro Aim, Better Aim
0x8412D39   5  c578134338                                  e9c2093f06                                  Smooth Steering
0x8428DE8   4  63e8cb05                                    ebdd8601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8428E05   4  46e8cb05                                    cedd8601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8428EC5   4  86e7cb05                                    0edd8601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8428EE2   4  69e7cb05                                    f1dc8601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x842A875   4  d6cdcb05                                    5ec38601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x842A892   4  b9cdcb05                                    41c38601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x842A956   4  f5cccb05                                    7dc28601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x842A973   4  d8cccb05                                    60c28601                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x847B8A4   8  89f981c900100000                            89f981e1fffdfbff                            Uncensored
0x851C681   5  e80ab2a400                                  e82cf8a400                                  120 Hz
0x851C81E   1  3c                                          78                                          120 Hz
0x851C838   1  3d                                          79                                          120 Hz
0x851CA7B   4  d0abbc05                                    58a17701                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x852228C   1  3c                                          78                                          120 Hz
0x85222A7   1  3d                                          79                                          120 Hz
0x85AEAC8   2  89c7                                        eb4d                                        Allow Recording Everywhere
0x8B6EAB8   4  948b5705                                    1c811201                                    PS5 Pro Preset 1 (PSSR), PS5 Pro Preset 2 (TAA)
0x8C21398   4  74cd38fa                                    641dbe05                                    Offline Store Notice
0x8D56151   1  75                                          eb                                          Allow Recording Everywhere
0x8D56190   1  75                                          eb                                          Allow Recording Everywhere
0xA350FC0   8  a pointer                                   a pointer to our code                       Custom Radio
0xA3EA780   8  a pointer                                   a pointer to our code                       Cash Steps
0xA3EAA00   8  a pointer                                   a pointer to our code                       120 Hz
0xAB98A5C   4  f118b18c                                    00000000                                    The two LEONIDA tabs
0xAB98A7C   4  f118b18c                                    00000000                                    The two LEONIDA tabs
0xABAB4A0   4  8988083d                                    3ec3ae39                                    Frame Rate 1 (60 FPS), Frame Rate 2 (40 FPS)
```
<!-- end -->

</details>

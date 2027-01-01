"""LEONIDA tab rows added in 2.0.0: one row for every option, so nobody needs settings.txt.

layout.py relocates the v1.2.0 tab data for one version of the game and then calls extend() here; --verify compares that
version's data_tab.h with the result, --write puts it there. extend() works on the relocated records only and never on the
game's data:

* the label area at LABELS (lookup list, text objects, their shared vtable, strings) is built again from the 1.2.0
  labels still in use plus the new ones, with the 1.2.0 texts unchanged; it grows past the old 0xE808000 end;
* the row list leaves the BSS tail (24 slots) for ROW_LIST in the own block;
* two 1.2.0 rows change section (Radio Volume to Radio, Skip Intro Logos to System), First Person FOV its place in its own, and the seven Gyro rows get
  one description each instead of a shared one, No Motion Blur a true one and the two filter rows theirs for the new looks (RETEXT, MORE);
* the new rows' title records (TITLES), row objects (after the labels) and u32 values (slots from 23) are added;
* a second tab, LEONIDA PLAY, stands beside the first one (TAB_HEADS): a header more for asm/tab_list.asm, and a page number in the rows' records;
* some rows show a picture beside their text (PICTURES): they answer the game's picture field with a name of ours, through a class each
  (ROW_CLASSES) whose two functions are asm/row_field.asm;
* the rows a version leaves out go: record, object, texts. Every row keeps its place for the title record and its value,
  so the defines are the same with and without it, and vipatch.c's row_here() finds nothing there.

Record formats (decoded from the 1.2.0 data, notes/ee200-tabrows.md): a title record is 20 u32 words {page, page,
section label, section priority, title label = joaat(key), description label, kind 0 bool / 1 uint / 2 list, option list, 0, row
priority, min, max, step, whole number min, max, 0...}; a row object is 104 bytes of links the game's menu code follows to the value and the
title record; sections sort by priority (high first), rows inside a section by row priority.
"""
import struct

BASE = 0x400000
HEAD = 0xE806040                  # the 1.2.0 tab's header
ACCESSOR = 0xE806070              # vtable the game asks a row's metadata through (1.2.0 record)
LABELS = 0xE806400                # label area start (the lookup cave reads the list here)
TITLES = 0xE80D000                # new title records, 80 bytes each, behind the labels and the row objects
TABS = 0xE80F000                  # the headers of our tabs (TAB_HEADS below), read by asm/tab_list.asm
CONTEXT = 0xE80F100               # what the game's row-add function gets, 0xC0 bytes
COUNTER = 0xE80F1C0               # label lookups, for debugging
VALUES = 0xE80F200                # u32 row values, slot n at VALUES + 4 n (slots 4, 21 and 22 are inert)
ROW_CLASSES = 0xE80F400           # the classes of the rows with a picture, 0x20 each: three functions, the picture's name
ROW_FIELD = 0xE825000             # asm/row_field.asm: the first two of those functions, the second 0x10 on
ROW_LIST = 0xE805C00              # new row list: in the free gap 0xE805BD0..0xE806040
TAB_END = 0xE810000               # end of the tab's own-block reservation (caves.map, TAB_HI in vipatch.c)
SLOTS = 128                       # row values there is room for
PICTURE_NAMES = 0x4C454F00        # asm/row_pic.asm: up to eight names, in no program and no list of the game's
OLD_LABELS = (0xE806400, 0xE806800, 0xE806C00, 0xE807000, 0xE807400, 0xE807800)
CHUNK = 1024                      # line size for the label area


def joaat(s):
    h = 0
    for c in s.encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


# The two tabs: how the game looks, sounds and is controlled, and what you can do in it. A row is in the tab whose page number its record has.
PAGE = 0xF2C8EDFE                 # LEONIDA, as in 1.2.0. The 1.2.0 rows are all in it (tab_other_build in vipatch.c knows a Leonida by them)
PLAY = joaat("leonida_page_play")
# (page number, key of the tab, key of its title, title). The first one's are 1.2.0's.
TAB_HEADS = ((PAGE, joaat("vipatch"), "vip_tab", "LEONIDA"), (PLAY, joaat("leonida_play"), "leonida_tab_play", "LEONIDA PLAY"))
# section: (label hash = joaat("vip_sec_<name>"), text, priority in its tab, the tab's page). Picture, Camera, Screen and Radio are 1.2.0 labels.
SECTIONS = {name: (joaat("vip_sec_" + name), text, prio, page) for page, sections in (
    (PAGE, (("performance", "Performance", 10), ("aim", "Aim", 9), ("picture", "Picture", 8), ("camera", "Camera", 7), ("screen", "Screen", 6),
            ("weather", "Weather", 5), ("driving", "Driving", 3), ("radio", "Radio", 2), ("system", "System", 1))),
    (PLAY, (("looks", "Looks", 10), ("advanced_looks", "Advanced Looks", 9), ("action", "Action", 8), ("gore", "Gore", 7), ("rules", "Rules", 6),
            ("money", "Money and Map", 5))),
) for name, text, prio in sections}
# The rows with a picture for each of their settings, in the order of rowpic.h RP_ROWS; at most eight. The pictures: src/rowpics/<row without vip_>/<setting>.jpg
PICTURES = ("vip_color_filter", "vip_jason_look", "vip_lucia_look")
# 1.2.0 rows that move or change their place in the section: title hash -> (section, row priority)
MOVED = {
    0x948A2432: ("radio", 0x3E5),   # Radio Volume, was Experimental
    0xF456E802: ("system", 0x3E2),  # Skip Intro Logos, was Game Start
    joaat("vip_fp_fov"): ("camera", 0x3E0),   # one up, for the two camera distances behind it
}
# 1.2.0 rows that get their own description: title hash -> (description key, text). In 1.2.0 the seven Gyro rows
# shared one text (label 0x7F70E965), which started "(off by default)" even on a row that showed On. No Motion Blur's
# text said the game's own setting only lowers the blur; at 0 it removes it.
RETEXT = {
    0xA9D5ACF6: ("vip_gyro_aim_desc", "Hold L2 on foot and turn the controller to aim. The Gyro rows below set where "
                 "it works, how fast it turns and which way."),
    0x94EE7B37: ("vip_gyro_tp_desc", "Gyro aim works in third person."),
    0x69E0111F: ("vip_gyro_fp_desc", "Gyro aim works in first person, also when aiming down sights (R3)."),
    0x9C011DBD: ("vip_gyro_sens_desc", "How fast gyro aim turns left and right. 10 = 1:1 (1 to 30)."),
    0xDE138BE8: ("vip_gyro_sens_y_desc", "How fast gyro aim turns up and down. 10 = 1:1 (1 to 30)."),
    0x06B41B53: ("vip_gyro_inv_x_desc", "Turning the controller left or right moves the aim the other way."),
    0x3B948517: ("vip_gyro_inv_y_desc", "Tilting the controller up or down moves the aim the other way."),
    0x875C11E4: ("vip_no_motion_blur_text", "Removes the motion blur when you drive fast or turn the camera. The game's "
                 "Motion Blur Strength keeps its value and counts again when this is off."),
    0x24619EA2: ("vip_color_filter_text", "0 Off, 1 Vice Neon, 2 Miami Pink, 3 Mexico Filter, 4 Golden Hour, 5 Synthwave, 6 Noir, 7 Old Film, "
                 "8 Night Vision, 9 Bleach, 10 Cold Blue, 11 Matrix, 12 Vivid, 13 Deep Black, 14 Teal and Orange, "
                 "15 Faded 80s, 16 Sepia, 17 Clear Day, 18 San Andreas PS2."),
    0x9CE56C7B: ("vip_filter_strength_text", "0 = each filter at its own strength, 1-10 = 10-100 %. Filters 1 to 11 are by SoftCastleCode."),
}
# 1.2.0 rows with more values than they had: title hash -> the highest one
MORE = {0x24619EA2: 18}           # Color Filter: colorlooks.h
# 1.2.0 labels nothing shows any more: Experimental and Game Start (sections now empty), the old Radio row and
# Car Only row with their descriptions (no row since 1.2.0), the shared Gyro text and the old ones of No Motion Blur and the two filter rows
# (RETEXT). The inert rows 4, 21 and 22 keep their Unused labels.
DROPPED = {0x4EFABB6A, 0xDB978DFC, 0x3D69EFD6, 0x10F5829C, 0x0FDCBE8C, 0x57A7FFE2, 0x7F70E965, 0x1654789A, 0x1CA0320B, 0x3A8A5696}

MARKERS = 60                      # More Map Markers: the same number as in the versions' gMK (check_asm.py), 60 at most: the room in the game's list
NEXT = " Applies from the next game start."
# The new rows: (slot, key, title, description, section, row priority, max or 0 for on/off). The slot numbers the
# OWNTOG_TITLE_n / OWNTOG_VAL_n defines and the value slot. Free: 70, 73, 74, 76, 77 and 90 to 127. The section says which tab. Order inside a section: priority, high first.
ROWS = [
    (23, "vip_frame_rate", "Frame Rate",
     "0 = 30 FPS (the game), 1 = 60 FPS, 2 = 40 FPS (needs 120 Hz). Without a PS5 Pro, 40 FPS only holds at 1080p." + NEXT, "performance", 0x3E9, 2),
    (24, "vip_120hz", "120 Hz",
     "Switches the video output to 120 Hz so frames are paced evenly. The TV must support it. 40 FPS needs it. "
     "With Frame Rate 0 (30 FPS) the screen stays at 60 Hz." + NEXT,
     "performance", 0x3E8, 0),
    (67, "vip_vrr_low_fps", "VRR Low FPS",
     "For a TV with VRR, with Frame Rate 1 (60 FPS) and 120 Hz on: drops below 36 FPS can look more even. "
     "Set the PS5 first: Screen and Video > Video Output > VRR Automatic, Apply to Unsupported Games on. "
     "Without VRR it does nothing. 40 FPS does not need it.", "performance", 0x3E7, 0),
    (25, "vip_resolution", "Resolution",
     "0 = 1440p (the game), 1 = 1080p, 2 = 720p. A lower resolution keeps the frame rate steadier. Without a PS5 Pro, 40 FPS only holds at 1080p." + NEXT,
     "performance", 0x3E6, 2),
    (26, "vip_pro_preset", "PS5 Pro Preset",
     "PS5 Pro only: the base PS5 graphics preset, for more FPS. 0 = Off, 1 = with PSSR, 2 = with TAA." + NEXT,
     "performance", 0x3E5, 2),
    (27, "vip_pssr_exposure", "PSSR Auto Exposure",
     "PS5 Pro with PSSR only: less sky flashing when you drive fast." + NEXT, "performance", 0x3E4, 0),
    (55, "vip_fps_counter", "FPS Counter",
     "The game's own counter at the bottom of the screen, the average of each half second. CPU is the FPS its main thread alone would reach: "
     "if that is above FPS, the graphics or the frame limit hold it back. GPU has no number.", "performance", 0x3E3, 0),
    (54, "vip_no_heat_haze", "No Heat Haze",
     "No shimmering air over hot roads and in the distance on hot days.", "picture", 0x3DF, 0),
    (56, "vip_no_yellow_tint", "No Yellow Tint",
     "Takes the yellow-green tint out of hot summer days with a clear or hazy sky. "
     "All other weather stays the same.", "picture", 0x3DE, 0),
    (28, "vip_tp_fov", "Third Person FOV",
     "0 = Off: the game's own view. 1-74 widens or narrows it: 14 = 100 %, each step 5 % "
     "(35 % to 400 %). The value is also saved in fov.txt. Not used while Ultrawide is on.", "camera", 0x3E3, 74),
    (71, "vip_camera_distance", "Camera Distance",
     "How far the camera stands behind you on foot, in percent of the game's own distance: 70 to 200, 100 = the game's own. "
     "Not while a weapon is up, in first person or in Freecam.", "camera", 0x3DF, 200),
    (72, "vip_vehicle_camera_distance", "Vehicle Camera Distance",
     "The same in vehicles, in percent of the game's own distance: 70 to 200, 100 = the game's own. Not while a "
     "weapon is up, in first person or in Freecam.", "camera", 0x3DE, 200),
    (29, "vip_first_person", "First Person",
     "R3 + D-pad Right switches between first and third person." + NEXT, "camera", 0x3E2, 0),
    (62, "vip_fp_sights", "First Person Sights",
     "In first person, press R3 once while you aim: every L2 after that uses the sights until you press R3 again. On foot only. Works with "
     "red dots too, scopes stay as they are.", "camera", 0x3E1, 0),
    (75, "vip_stick_aim", "Better Aim",
     "Hold L2 on foot: the right stick turns the camera directly, and the game's own stick handling for aiming is left out. The rows below set how it feels.",
     "aim", 0x3E0, 0),
    (86, "vip_aim_preset", "ADS Sensitivity Preset",
     "1 = Slow, 2 = Medium (default), 3 = Fast. Sets all the rows below. 0 = Custom, your own numbers.", "aim", 0x3DF, 3),
    (78, "vip_ads_speed_x", "ADS Look Horizontal Speed",
     "How quickly your view rotates left and right while aiming, in percent.", "aim", 0x3DE, 100),
    (79, "vip_ads_speed_y", "ADS Look Vertical Speed",
     "How quickly your view rotates up and down while aiming, in percent.", "aim", 0x3DD, 100),
    (80, "vip_ads_boost_x", "ADS Turning Horizontal Boost",
     "Added to the horizontal speed at full stick. 0 = off.", "aim", 0x3DC, 100),
    (81, "vip_ads_boost_y", "ADS Turning Vertical Boost",
     "Added to the vertical speed at full stick. 0 = off.", "aim", 0x3DB, 100),
    (82, "vip_ads_ramp", "ADS Turning Boost Ramp Time",
     "The time it takes to reach the boost speed. 20 = 0.20 seconds. 0 = instantly.", "aim", 0x3DA, 100),
    (83, "vip_look_dampening", "Look Dampening Time",
     "The time it takes to reach the full look speed. Allows small adjustments by tapping the stick. 20 = 0.20 seconds. 0 = off.", "aim", 0x3D9, 50),
    (84, "vip_look_curve", "Look Input Curve",
     "0 = Linear. 1 = Exponential: small stick movements have less effect, for more precision.", "aim", 0x3D8, 1),
    (85, "vip_right_deadzone", "Right Stick Deadzone",
     "How far the stick moves before it does anything, in percent.", "aim", 0x3D7, 50),
    (87, "vip_tweak_aiming", "Tweak Zone Aiming",
     "1 = On: tiny right stick movements make small adjustments to your aim. 0 = Off.", "aim", 0x3D6, 1),
    (88, "vip_tweak_zone", "Tweak Zone",
     "How much of the stick's area tweaks your aim, in percent. 0 = only the deadzone.", "aim", 0x3D5, 100),
    (89, "vip_tweak_offset", "Tweak Offset",
     "How far the Tweak Zone can move your aim. 10 = 1.0, 100 = 10.0. 0 = no tweaking.", "aim", 0x3D4, 100),
    (30, "vip_freecam", "Freecam",
     "R3 + D-pad Left: a free camera you fly with the sticks. R3 + D-pad Left again to go back. "
     "The right stick follows the game's Inverted Controls setting.", "action", 0x3D5, 0),
    (58, "vip_prone", "Prone",
     "Press crouch twice (Circle, or L3 with Classic controls) on foot to lie down and crawl. One press of crouch or Jump gets you up to a crouch. "
     "You can aim a pistol or machine pistol while lying. With other weapons you crouch. Not in first person.", "action", 0x3D4, 0),
    (31, "vip_weather_fix", "Weather Fix",
     "Covers a weather edge case that the main game does not: weather that a mission left stuck. For rain, use Rain Fix.", "weather", 0x3E8, 0),
    (32, "vip_rain_fix", "Rain Fix",
     "Rain days and showers get their rain clouds back, so rain falls at the strength the game sets.", "weather", 0x3E7, 0),
    (49, "vip_water_sun", "Water Sun Fix",
     "The sun's path on water dims when clouds cover the sun. Under a clear sky nothing changes.", "weather", 0x3E4, 0),
    (33, "vip_no_criminal_profile", "No Criminal Profile",
     "Crimes no longer push your criminal profile below zero. A bad reputation is set back to zero when your save loads, and "
     "the next save keeps that for good. A good one can still drop to zero." + NEXT, "rules", 0x3E6, 0),
    (69, "vip_lock_criminal_profile", "Lock Criminal Profile",
     "Your criminal profile stays where it is, for Jason and for Lucia: crimes no longer lower it, good deeds and time no longer raise it. "
     "The story can still set it, and a save you load brings its own.", "rules", 0x3E5, 0),
    (34, "vip_atm_steps", "Cash Steps",
     "Amounts move in fixed steps with D-pad Left / Right, L1 / R1 and L2 / R2: $1, $100 and $1,000 at an ATM, $100, "
     "$1,000 and $10,000 in BuckMe.",
     "money", 0x3E5, 0),
    (51, "vip_cash_keypad", "Cash Keypad",
     "With Cash Steps on, Triangle at an ATM opens the number pad: type the amount you want. An amount the ATM does not "
     "allow changes nothing.", "money", 0x3E3, 0),
    (35, "vip_smooth_steering", "Smooth Steering",
     "Softer steering for small stick movements in vehicles. Full lock stays the same.", "driving", 0x3E8, 0),
    (36, "vip_custom_radio", "Custom Radio",
     "Plays your own music on the Custom station (files in /data/leonida-ee/radio)." + NEXT, "radio", 0x3E6, 0),
    (37, "vip_close_game_fix", "Close Game Fix",
     "Closing the game from the PS5 menu after loading a save no longer ends in error CE-108255-1." + NEXT,
     "system", 0x3E1, 0),
    (38, "vip_rp_vibration", "Remote Play Vibration Fix",
     "Controller vibration works over Remote Play.", "system", 0x3E0, 0),
    (39, "vip_allow_recording", "Allow Recording Everywhere",
     "The game never pauses PS5 recording or blocks screenshots.", "system", 0x3DF, 0),
    (40, "vip_store_notice", "Offline Store Notice",
     "Hides the Store dot, and the Store shows a short notice instead of a network error (text in "
     "/data/leonida-ee/store.txt).", "system", 0x3DE, 0),
    (42, "vip_no_clothing", "No Clothing",
     "R3 + D-pad Up, on foot or driving: Jason or Lucia takes the clothes off, and the same again puts them "
     "back on. Hats, glasses, jewellery, bags and gear stay on. Saves keep the clothes.", "looks", 0x3DC, 0),
    (52, "vip_au_items", "Uncensored",
     "Only for the AU/NZ copy of the game: brings back the Coke Baggie and the Vitality and Pure Manifestick. Basic Beach and "
     "The Lock Box sell both sticks for $5 each. Loading a save with this off removes the ones you have." + NEXT, "rules", 0x3D8, 0),
    (60, "vip_no_relationship_loss", "No Relationship Loss",
     "Losses no longer lower the relationship of Jason and Lucia. The story and the game's own limits still can. "
     "The game still shows its broken heart when a loss is held back.", "rules", 0x3E2, 0),
    (59, "vip_no_workout", "No Workout",
     "Jason and Lucia no longer lose strength and cardio when they skip the gym. Training still counts. What they have lost already does "
     "not come back.", "rules", 0x3E0, 0),
    (68, "vip_no_rubber_banding", "No Rubber Banding",
     "In a race, opponents behind you get no help to catch up, and those ahead of you no longer slow down to wait. They drive as fast as their "
     "cars can go. In some races of the story too. Works during a race.", "rules", 0x3DF, 0),
    (48, "vip_jason_look", "Jason's Look",
     "0 = Off, 1 = Cal, 2 = Brian, 3 = Kent Paul, 4 = Raul, 5 = Donnie, 6 = Dre'Quan, 7 = Boobie, 8 = Skunk Ape, 9 = Kirk. "
     "Gives Jason that face, hair, beard, skin, build, height and walk. Kent Paul, Kirk: Jason's walk. Seen after a load. Not in your save.", "looks", 0x3E1, 9),
    (57, "vip_lucia_look", "Lucia's Look",
     "0 = Off, 1 = Mandy, 2 = Vicki, 3 = Andrea, 4 = Roxy, 5 = Bae-Luxe. "
     "Gives Lucia that face, hair, build, height and walk, with the skin to match, and Vicki's tattoos. Mandy, Vicki: Lucia's walk. Seen after a load. Not in your save.", "looks", 0x3E0, 5),
    (64, "vip_jason_hair", "Jason's Hair",
     "0 = as Jason's Look says, 1 = his own, 2 = Cal, 3 = Brian, 4 = Kent Paul, 5 = Raul, 6 = Donnie, 7 = Dre'Quan, 8 = Boobie, 9 = Skunk Ape, 10 = Kirk. "
     "Only to mix, a look brings its own. Works alone too. Kirk has none. Seen after a load or a change of clothes.", "advanced_looks", 0x3E8, 10),
    (65, "vip_jason_beard", "Jason's Beard",
     "0 = as Jason's Look says, 1 = his own, 2 = Cal, 3 = Brian, 4 = Kent Paul, 5 = Raul, 6 = Donnie, 7 = Dre'Quan, 8 = Boobie, 9 = Skunk Ape. "
     "Only to mix, a look brings its own. Works alone too. Kent Paul has none. Seen after a load or a change of clothes.",
     "advanced_looks", 0x3E7, 9),
    (66, "vip_lucia_hair", "Lucia's Hair",
     "0 = as Lucia's Look says, 1 = her own, 2 = Mandy, 3 = Vicki, 4 = Andrea, 5 = Roxy, 6 = Bae-Luxe. "
     "Only to mix, a look brings its own. Works alone too. Seen after a load or a change of clothes.", "advanced_looks", 0x3E6, 6),
    (61, "vip_more_map_markers", "More Map Markers",
     f"Up to {MARKERS} markers of your own on the map instead of 10. Saves keep them, also without Leonida. With this off, new ones work "
     "again once fewer than 10 are left.", "money", 0x3E1, 0),
    (43, "vip_gore_bodies", "Gore Dead Bodies",
     "Limbs can still be shot off long after someone died. The game stops that after 10 seconds.", "gore", 0x3DB, 0),
    (44, "vip_dismemberment", "Dismemberment",
     "Chance in percent that a bullet takes a limb or the head off, whole arms and legs too. 0 = the game's own chance, "
     "100 = every hit.", "gore", 0x3DA, 100),
    (45, "vip_explosion_gore", "Explosion Dismemberment",
     "An explosion close to someone takes arms, legs and the head off.", "gore", 0x3D9, 0),
    (50, "vip_menu_music", "Menu Music",
     "What you hear in the pause menu and on the map. 0 = Game: its menu music, 1 = Off, 2 = Radio: your radio plays "
     "on, from the next time you open the menu. Silent if it was off.", "radio", 0x3E4, 2),
    (41, "vip_hidden_settings", "Unlock Hidden Settings",
     "The game's hidden settings and both LEONIDA tabs. Off: they are gone from the next game start (Custom Radio on "
     "keeps the tabs). To get them back, set Unlock hidden settings=1 in /data/leonida-ee/settings.txt.",
     "system", 0x3DD, 0),
    (63, "vip_messages", "On / Off Messages",
     "The message when you switch something: Freecam, a row in a LEONIDA tab. Off: no message, only the log has it. Problems, updates and "
     "what changes from the next game start are always shown.", "system", 0x3DB, 0),
    (53, "vip_update_check", "Update Check",
     "Tells you after the jailbreak when a newer Leonida is out. It only looks, it installs nothing.", "system", 0x3DC, 0),
    # Not settings: 0 in every new game (src/world_rows.h).
    (46, "vip_weather", "Weather",
     "Stays until you pick Story or close the game. Story is the game's own weather. A mission's weather goes first, yours comes back "
     "after it. Thunderstorm has the heaviest rain.", "weather", 0x3EB, 13),
    (47, "vip_time_of_day", "Time of Day",
     "1-23 sets the clock to that hour of the same day at once, during a mission too. An earlier hour turns the clock "
     "back. Time keeps running, and saves keep the new time. 0 = leave the clock alone.", "weather", 0x3EA, 23),
]

# Rows with a number that does not begin at 0 or go up by 1: the row's key -> (the lowest one, the step)
RANGES = {"vip_ads_speed_x": (5, 5), "vip_ads_speed_y": (5, 5), "vip_ads_boost_x": (0, 5), "vip_ads_boost_y": (0, 5), "vip_ads_ramp": (0, 5),
          "vip_look_dampening": (0, 5), "vip_tweak_zone": (0, 5), "vip_tweak_offset": (0, 5), "vip_camera_distance": (70, 10), "vip_vehicle_camera_distance": (70, 10)}

# Rows that show a name instead of their number: the row's key -> the game's option list the row uses, that list's own keys, and the names,
# option 0 up. weather_names.h puts a longer list of ours in its place. The game asks the list too (here for the colors of the icons in shop
# lists), so its options keep their keys and our labels have those; the options behind them have keys of our own (row key _10, _11, ...).
LISTS = {
    "vip_weather": (0x6D126853, (0x3EE7FD18, 0x2C1D9043, 0xE15BD158, 0x3D5DFBCB, 0x1BB37A9B, 0x68292FDC, 0x4A995F1D, 0x7E01B79A, 0x24403D9D,
                                 0xF4C2B832), ("Story", "Sunny", "Clouds", "Summer haze", "Overcast", "Fog", "Thick fog", "Drizzle", "Light rain",
                                 "Rain", "Heavy rain", "Rain and thunder", "Thunderstorm", "Hurricane")),
}

# Texts that are not true for every version: version -> {key of the row: description}. 01.002.001 does not put a wrong
# season right by itself, so Weather Fix does it there.
TEXTS = {
    "01.002.001": {
        "vip_weather_fix": "Puts the season right when the game left the wrong one in your save, and ends weather that a mission "
                           "left stuck. For rain, use Rain Fix.",
    },
}
# Every row, by the key its title hash is made of, and what it needs of a version's folder (patch groups, HAS_... parts).
NEEDS = {
    "vip_no_vignette": "g3", "vip_no_dark_edges": "gD", "vip_no_dof": "g4", "vip_no_lens_flare": "gL",
    "vip_no_motion_blur": "gMB", "vip_no_bloom": "gNB", "vip_no_heat_haze": "gHH", "vip_no_yellow_tint": "gYT", "vip_fps_counter": "gFP", "vip_color_filter": "gCFS", "vip_filter_strength": "gCFS",
    "vip_ultrawide": "gW21 gW32", "vip_fp_fov": "gV", "vip_tp_fov": "gV", "vip_camera_distance": "gCD", "vip_vehicle_camera_distance": "gCD", "vip_no_cam_shake": "gCS",
    "vip_first_person": "g2", "vip_fp_sights": "gSI", "vip_freecam": "gFC", "vip_prone": "gPRN",
    "vip_gyro": "gGY", "vip_gyro_tp": "gGY", "vip_gyro_fp": "gGY", "vip_gyro_sens": "gGY", "vip_gyro_sens_y": "gGY",
    "vip_gyro_inv_x": "gGY", "vip_gyro_inv_y": "gGY", "vip_stick_aim": "gGY", "vip_aim_preset": "gGY", "vip_ads_speed_x": "gGY", "vip_ads_speed_y": "gGY", "vip_ads_boost_x": "gGY", "vip_ads_boost_y": "gGY",
    "vip_ads_ramp": "gGY", "vip_look_dampening": "gGY", "vip_look_curve": "gGY", "vip_right_deadzone": "gGY",
    "vip_tweak_aiming": "gGY", "vip_tweak_zone": "gGY", "vip_tweak_offset": "gGY",
    "vip_frame_rate": "g0 g40", "vip_120hz": "gHZ", "vip_vrr_low_fps": "gHZ", "vip_resolution": "g1 g720", "vip_pro_preset": "gPS gPT",
    "vip_pssr_exposure": "gPAE",
    "vip_weather": "HAS_WORLD gWR", "vip_time_of_day": "HAS_WORLD gWR", "vip_weather_fix": "HAS_WORLD",
    "vip_rain_fix": "HAS_WORLD", "vip_no_workout": "HAS_WORLD", "vip_no_rubber_banding": "HAS_WORLD", "vip_jason_look": "HAS_WORLD", "vip_lucia_look": "HAS_WORLD", "vip_jason_hair": "HAS_WORLD", "vip_jason_beard": "HAS_WORLD", "vip_lucia_hair": "HAS_WORLD", "vip_water_sun": "HAS_WORLD",
    "vip_no_criminal_profile": "gNCP", "vip_lock_criminal_profile": "gPH", "vip_no_relationship_loss": "gRL", "vip_more_map_markers": "gMK", "vip_atm_steps": "HAS_CASH gCA", "vip_cash_keypad": "HAS_CASH gCAK",
    "vip_no_clothing": "HAS_CLOTHES gNC", "vip_au_items": "gUC", "vip_gore_bodies": "gGD", "vip_dismemberment": "gDM", "vip_explosion_gore": "gEXD",
    "vip_smooth_steering": "gSS",
    "vip_custom_radio": "HAS_RADIO gCRG", "vip_radio_vol": "HAS_RADIO gCRG", "vip_menu_music": "gMM gMR",
    "vip_skip_logos": "g5", "vip_close_game_fix": "gX", "vip_rp_vibration": "gRPV", "vip_allow_recording": "gAR",
    "vip_store_notice": "gSN", "vip_hidden_settings": "g_names",
    "vip_update_check": "", "vip_messages": "",
}


class Mem:
    """Read access across the relocated records (address -> bytearray)."""
    def __init__(self, data):
        self.data = data

    def rd(self, a, n):
        for b, d in self.data.items():
            if b <= a and a + n <= b + len(d):
                return bytes(d[a - b:a - b + n])
        raise ValueError(f"tab data: {a:#x}..{a + n:#x} is not in one record")

    def q(self, a):
        return struct.unpack("<Q", self.rd(a, 8))[0]

    def cstr(self, a):
        out = bytearray()
        while True:
            c = self.rd(a + len(out), 1)
            if c == b"\0":
                return out.decode("ascii")
            out += c


def text_ok(s):
    if not s.isascii() or "~" in s or "—" in s or len(s) > 260:
        raise ValueError(f"label text not plain ASCII, has a game text token or is too long: {s!r}")
    return s


def old_labels(mem):
    count = mem.q(LABELS)
    out = []
    for i in range(count):
        h = mem.q(LABELS + 8 + 16 * i)
        obj = mem.q(LABELS + 16 + 16 * i) - BASE
        out.append((h, mem.cstr(mem.q(obj + 8) - BASE)))
    return out, mem.q(LABELS + 16) - BASE          # the first object: its vtable is the shared one


def label_area(labels, vtable):
    """List {u64 count, {u64 hash, u64 object}...}, objects {u64 vtable, u64 text}, the vtable, the strings.
    Returns it with the addresses of its pointers."""
    n = len(labels)
    objs = LABELS + 8 + 16 * n
    vt = objs + 16 * n
    strings = vt + len(vtable)
    area = bytearray(struct.pack("<Q", n))
    pool, where = bytearray(), {}
    for h, s in labels:
        if s not in where:
            where[s] = strings + len(pool)
            pool += s.encode("ascii") + b"\0"
    for i, (h, s) in enumerate(labels):
        area += struct.pack("<QQ", h, BASE + objs + 16 * i)
    for h, s in labels:
        area += struct.pack("<QQ", BASE + vt, BASE + where[s])
    area += vtable + pool
    return area, {LABELS + 16 + 16 * i for i in range(n)} | set(range(objs, strings, 8))


def title_record(sec, title, desc, order, maxv, options=0, least=0, step=1):
    label, _, prio, page = SECTIONS[sec]
    w = [page, page, label, prio, title, desc, 1 if maxv else 0, 0, 0, order, least, maxv, step if maxv else 0] + [0] * 7
    if options:                                    # kind 2: the list's option texts; its range is in the words for whole numbers too
        w[6], w[7], w[14] = 2, options, maxv
    return bytearray(struct.pack("<20I", *w))


def row_class(key):
    """Where the class of a row's record is, by its key"""
    return ROW_CLASSES + 0x20 * PICTURES.index(key) if key in PICTURES else ACCESSOR


def row_object(at, value, title_at, uint, vtable, key):
    o = bytearray(104)
    struct.pack_into("<QQQQQQ", o, 0, BASE + at + 0x18, 0, BASE + value, vtable, BASE + at + 0x28, BASE + at + 0x58)
    struct.pack_into("<IBBHH", o, 0x40, joaat(key + "_row"), 6 if uint else 0, 0, 1, 0xFFFF)
    struct.pack_into("<QQ", o, 0x58, BASE + row_class(key), BASE + title_at)
    return o


ROW_POINTERS = (0, 0x10, 0x18, 0x20, 0x28, 0x58, 0x60)   # of a row object, as row_object() writes them


def extend(data, pointers, old_list, left_out, texts):
    """Apply the 2.0.0 rows to the relocated v1.2.0 tab records in place. pointers: the addresses of the 8-byte pointers in
    them, kept in step. old_list: the 1.2.0 row list's place, left_out: keys of the rows this version does not have, texts:
    its own descriptions.
    Returns the new defines as (prefix, hex) pairs in layout.py's DEFINE form."""
    if not left_out <= NEEDS.keys():
        raise ValueError(f"no such row: {', '.join(sorted(left_out - NEEDS.keys()))}")

    def drop(at):
        pointers.difference_update(range(at, at + len(data.pop(at)), 8))

    mem = Mem(data)
    labels, first_obj = old_labels(mem)
    vtable = mem.rd(mem.q(first_obj) - BASE, 64)
    rows_old = []
    for i in range(24):
        p = mem.q(old_list + 8 * i)
        if not p:
            break
        rows_old.append(p - BASE)
    if len(rows_old) != 20:
        raise ValueError("expected the 20 visible 1.2.0 rows")
    game_vt = mem.q(rows_old[0] + 0x18)
    known_ids = {struct.unpack("<I", mem.rd(o + 0x40, 4))[0] for o in rows_old}
    hashes = {h for h, s in labels}

    # 1.2.0 rows that move section or get their own description
    moved, retexted, titles = 0, 0, {}
    for o in rows_old:
        rec = mem.q(o + 0x60) - BASE
        w = list(struct.unpack("<20I", mem.rd(rec, 80)))
        before = list(w)
        if w[4] in MOVED:
            sec, order = MOVED[w[4]]
            w[2], w[3], w[9] = SECTIONS[sec][0], SECTIONS[sec][2], order
            if w[0] != SECTIONS[sec][3]:
                raise ValueError(f"1.2.0 row {w[4]:#x}: the 1.2.0 rows stay in the first tab")
            moved += 1
        elif w[2] not in {s[0] for s in SECTIONS.values()} or w[3] != next(s[2] for s in SECTIONS.values() if s[0] == w[2]):
            raise ValueError(f"1.2.0 row {w[4]:#x} is in a section this table does not keep")
        if w[4] in RETEXT:
            w[5] = joaat(RETEXT[w[4]][0])
            retexted += 1
        if w[4] in MORE:
            w[11] = MORE[w[4]]
        titles[w[4]] = (o, rec, w[5])
        if w != before:
            for b, d in data.items():
                if b <= rec < b + len(d):
                    d[rec - b:rec - b + 80] = struct.pack("<20I", *w)
    if moved != len(MOVED) or retexted != len(RETEXT):
        raise ValueError("a moved or retexted 1.2.0 row was not found")
    if {joaat(k) for k in NEEDS} != titles.keys() | {joaat(r[1]) for r in ROWS}:
        raise ValueError("NEEDS does not name exactly the rows there are")

    # the rows with a picture: a class each, and 1.2.0's rows among them point to theirs
    if len(PICTURES) > 8 or not set(PICTURES) <= NEEDS.keys():
        raise ValueError("PICTURES: eight rows at most, by the names they have in NEEDS")
    for i, key in enumerate(PICTURES):
        at = row_class(key)
        data[at] = bytearray(struct.pack("<QQQI4x", BASE + ROW_FIELD, BASE + ROW_FIELD + 0x10, mem.q(ACCESSOR + 16), PICTURE_NAMES + i))
        pointers.update(at + 8 * k for k in range(3))
        if joaat(key) in titles:
            field = titles[joaat(key)][0] + 0x58
            line = next(b for b, d in data.items() if b <= field < b + len(d))
            struct.pack_into("<Q", data[line], field - line, BASE + at)

    # our tabs: 1.2.0's header, and the same with the other one's page number, key and title
    head = bytes(data[HEAD])
    if struct.unpack_from("<3I", head, 0x18) != (PAGE, joaat("vipatch"), joaat("vip_tab")):
        raise ValueError("expected the header of 1.2.0's tab")
    drop(HEAD)
    data[TABS] = bytearray(b"".join(head[:0x18] + struct.pack("<3I", page, tab, joaat(title)) + head[0x24:] for page, tab, title, _ in TAB_HEADS) + bytes(len(head)))
    pointers.update(TABS + len(head) * i for i in range(len(TAB_HEADS)))

    # 1.2.0 rows this version leaves out
    hidden = set()
    for th in {joaat(k) for k in left_out} & titles.keys():
        o, rec, dh = titles[th]
        drop(o)
        drop(rec)
        rows_old.remove(o)
        hidden |= {th, dh}

    # labels: the 1.2.0 ones still shown, then sections, the new 1.2.0 row descriptions and the new rows
    new = [(h, s) for h, s in labels if h not in DROPPED | hidden]
    if len(new) != len(labels) - len(DROPPED | hidden & hashes):
        raise ValueError("a dropped label is not in the 1.2.0 list")
    for h, s, *_ in SECTIONS.values():
        if h not in hashes:
            new.append((h, text_ok(s)))
        elif dict(labels)[h] != s:
            raise ValueError(f"section label {h:#x} text changed")
    for key, text in RETEXT.values():
        h = joaat(key)
        if h in hashes or any(h == x for x, _ in new):
            raise ValueError(f"label hash {h:#x} of {key} is taken")
        if h not in hidden:
            new.append((h, text_ok(text)))
    for _, _, key, text in TAB_HEADS[1:]:
        new.append((joaat(key), text_ok(text)))
    defines, records, objects, row_list = [], [], [], [BASE + o for o in rows_old]
    for n, (slot, key, title, desc, sec, order, maxv) in enumerate(ROWS):
        th, dh = joaat(key), joaat(key + "_desc")
        rid = joaat(key + "_row")
        for h in (th, dh):
            if h in hashes or any(h == x for x, _ in new):
                raise ValueError(f"label hash {h:#x} of {key} is taken")
        if rid in known_ids or not rid:
            raise ValueError(f"row id of {key} is taken")
        known_ids.add(rid)
        rec_at = TITLES + 80 * n
        value = VALUES + 4 * slot
        defines.append((f"#define OWNTOG_TITLE_{slot} ", f"{rec_at + 0x10:X}"))
        defines.append((f"#define OWNTOG_VAL_{slot} ", f"{value:X}"))
        if key in left_out:
            continue
        new += [(th, text_ok(title)), (dh, text_ok(texts.get(key, desc)))]
        options, game_keys, names = LISTS.get(key, (0, (), ()))
        if options and len(names) != maxv + 1:
            raise ValueError(f"{key}: a name for each of its values")
        for i, name in enumerate(names):
            h = game_keys[i] if i < len(game_keys) else joaat(f"{key}_{i}")
            if h in hashes or any(h == x for x, _ in new):
                raise ValueError(f"label hash {h:#x} of {key} option {i} is taken")
            new.append((h, text_ok(name)))
        records.append((rec_at, title_record(sec, th, dh, order, maxv, options, *RANGES.get(key, ()))))
        objects.append((key, value, rec_at, maxv))
    if len({r[0] for r in ROWS}) != len(ROWS) or min(r[0] for r in ROWS) <= 22 or max(r[0] for r in ROWS) >= SLOTS:
        raise ValueError("row slots must be unique, above the inert slots 21 and 22, and below SLOTS")

    # every label a visible row shows is in the list, and no two rows of a section share a priority
    have = {h for h, _ in new}
    seen = set()
    shown = [struct.unpack("<20I", mem.rd(mem.q(o + 0x60) - BASE, 80)) for o in rows_old] + \
            [struct.unpack("<20I", r) for _, r in records]
    for w in shown:
        if not {w[2], w[4], w[5]} <= have:
            raise ValueError(f"row {w[4]:#x} shows a label that is not in the list")
        if (w[2], w[9]) in seen:
            raise ValueError(f"row {w[4]:#x}: two rows of one section share priority {w[9]:#x}")
        seen.add((w[2], w[9]))

    area, area_pointers = label_area(new, vtable)
    obj_at = (LABELS + len(area) + 0x3F) & ~0x3F
    for i, (key, value, rec_at, maxv) in enumerate(objects):
        at = obj_at + 104 * i
        data[at] = row_object(at, value, rec_at, maxv != 0, game_vt, key)
        pointers.update(at + o for o in ROW_POINTERS)
        row_list.append(BASE + at)
    end = obj_at + 104 * len(objects)
    # The labels' space runs out first: a row takes about 0x128 bytes there (texts, label entries, row object).
    if end > TITLES:
        raise ValueError(f"no label space left: labels and row objects end at {end:#x}, the title records start at "
                         f"{TITLES:#x}. Shorten descriptions or move TITLES up")
    if TITLES + 80 * len(ROWS) > TABS or VALUES + 4 * SLOTS > TAB_END or ROW_LIST + 8 * (len(row_list) + 1) > 0xE806040:
        raise ValueError(f"tab data does not fit (titles to {TITLES + 80 * len(ROWS):#x}, list to "
                         f"{ROW_LIST + 8 * (len(row_list) + 1):#x}, limits {TABS:#x}, 0xe806040)")

    for a in OLD_LABELS + (old_list,):
        drop(a)
    pointers |= area_pointers
    for o in range(0, len(area), CHUNK):
        data[LABELS + o] = area[o:o + CHUNK]
    for at, rec in records:
        data[at] = rec
    data[ROW_LIST] = bytearray(struct.pack(f"<{len(row_list) + 1}Q", *row_list, 0))
    pointers.update(ROW_LIST + 8 * i for i in range(len(row_list)))
    return defines

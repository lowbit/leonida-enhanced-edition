"""LEONIDA tab rows added in 2.0.0: one row for every option, so nobody needs settings.txt.

layout.py relocates the v1.2.0 tab data for one version of the game and then calls extend() here; --verify compares that
version's data_tab.h with the result, --write puts it there. extend() works on the relocated records only and never on the
game's data:

* the label area at LABELS (lookup list, text objects, their shared vtable, strings) is built again from the 1.2.0
  labels still in use plus the new ones, with the 1.2.0 texts unchanged; it grows past the old 0xE808000 end;
* the row list leaves the BSS tail (24 slots) for ROW_LIST in the own block;
* two 1.2.0 rows change section (Radio Volume to Radio, Skip Intro Logos to System), and the seven Gyro rows get
  one description each instead of a shared one, and No Motion Blur a true one (RETEXT);
* the new rows' title records (TITLES), row objects (after the labels) and u32 values (slots from 23) are added;
* the rows a version leaves out go: record, object, texts. Every row keeps its place for the title record and its value,
  so the defines are the same with and without it, and vipatch.c's row_here() finds nothing there.

Record formats (decoded from the 1.2.0 data, notes/ee200-tabrows.md): a title record is 20 u32 words {page, page,
section label, section priority, title label = joaat(key), description label, kind 0 bool / 1 uint, 0, 0, row
priority, min, max, step, 0...}; a row object is 104 bytes of links the game's menu code follows to the value and the
title record; sections sort by priority (high first), rows inside a section by row priority.
"""
import struct

BASE = 0x400000
PAGE = 0xF2C8EDFE                 # the LEONIDA tab's page word in every title record
ACCESSOR = 0xE806070              # vtable the game asks a row's metadata through (1.2.0 record)
LABELS = 0xE806400                # label area start (the lookup cave reads the list here)
TITLES = 0xE80A000                # new title records, 80 bytes each, after the labels and row objects
ROW_LIST = 0xE805C00              # new row list: in the free gap 0xE805BD0..0xE806040
TAB_END = 0xE80B000               # end of the tab's own-block reservation (caves.map, TAB_HI in vipatch.c)
SLOTS = 64                        # row values there is room for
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


# section: (label hash = joaat("vip_sec_<name>"), text, priority). Picture, Camera, Screen and Radio are 1.2.0 labels;
# World is the 1.2.0 World section's label.
SECTIONS = {name: (joaat("vip_sec_" + name), text, prio) for name, text, prio in (
    ("performance", "Performance", 10), ("picture", "Picture", 8), ("camera", "Camera", 7), ("screen", "Screen", 6),
    ("world", "World", 5), ("driving", "Driving", 4), ("radio", "Radio", 3), ("system", "System", 2))}
# 1.2.0 rows that move: title hash -> (section, row priority)
MOVED = {
    0x948A2432: ("radio", 0x3E5),   # Radio Volume, was Experimental
    0xF456E802: ("system", 0x3E2),  # Skip Intro Logos, was Game Start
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
}
# 1.2.0 labels nothing shows any more: Experimental and Game Start (sections now empty), the old Radio row and
# Car Only row with their descriptions (no row since 1.2.0), the shared Gyro text and No Motion Blur's old one
# (RETEXT). The inert rows 4, 21 and 22 keep their Unused labels.
DROPPED = {0x4EFABB6A, 0xDB978DFC, 0x3D69EFD6, 0x10F5829C, 0x0FDCBE8C, 0x57A7FFE2, 0x7F70E965, 0x1654789A}

NEXT = " Applies the next time you start the game."
# The new rows: (slot, key, title, description, section, row priority, max or 0 for on/off). The slot numbers the
# OWNTOG_TITLE_n / OWNTOG_VAL_n defines and the value slot. Order inside a section: priority, high first.
ROWS = [
    (23, "vip_frame_rate", "Frame Rate",
     "0 = 30 FPS (the game), 1 = 60 FPS, 2 = 40 FPS (needs 120 Hz)." + NEXT, "performance", 0x3E8, 2),
    (24, "vip_120hz", "120 Hz",
     "Switches the video output to 120 Hz so frames are paced evenly. The TV must support it. 40 FPS needs it. "
     "With Frame Rate 0 the output stays at 60 Hz." + NEXT,
     "performance", 0x3E7, 0),
    (25, "vip_resolution", "Resolution",
     "0 = 1440p (the game), 1 = 1080p, 2 = 720p. A lower resolution keeps the frame rate steadier." + NEXT,
     "performance", 0x3E6, 2),
    (26, "vip_pro_preset", "PS5 Pro Preset",
     "PS5 Pro only: the base PS5 graphics preset, for more FPS. 0 = Off, 1 = with PSSR, 2 = with TAA." + NEXT,
     "performance", 0x3E5, 2),
    (27, "vip_pssr_exposure", "PSSR Auto Exposure",
     "PS5 Pro with PSSR only: less sky flashing when you drive fast." + NEXT, "performance", 0x3E4, 0),
    (28, "vip_tp_fov", "Third Person FOV",
     "0 = Off: the game's own view. 1-74 widens or narrows the third-person view: 14 = 100 %, each step 5 % "
     "(35 % to 400 %). The value is also saved in fov.txt. Not used while Ultrawide is on.", "camera", 0x3E2, 74),
    (29, "vip_first_person", "First Person",
     "R3 + D-pad Right switches between first and third person." + NEXT, "camera", 0x3DE, 0),
    (30, "vip_freecam", "Freecam",
     "R3 + D-pad Left: a free camera you fly with the sticks. R3 + D-pad Left again to go back.", "camera", 0x3D5, 0),
    (31, "vip_weather_fix", "Weather Fix",
     "Covers a weather edge case that the main game does not: weather that a mission left stuck. For rain, use Rain Fix.", "world", 0x3E8, 0),
    (32, "vip_rain_fix", "Rain Fix",
     "Rain days and showers get their rain clouds back, so rain falls at the strength the game sets.", "world", 0x3E7, 0),
    (49, "vip_water_sun", "Water Sun Fix",
     "The sun's path on water dims when clouds cover the sun. Under a clear sky nothing changes.", "world", 0x3E4, 0),
    (33, "vip_no_criminal_profile", "No Criminal Profile",
     "Crimes no longer push your criminal profile below zero. A bad reputation is set back to zero when your save loads, and "
     "the next save keeps that for good. A good one can still drop to zero." + NEXT, "world", 0x3E6, 0),
    (34, "vip_atm_steps", "Cash Steps",
     "Amounts move in fixed steps with D-pad Left / Right, L1 / R1 and L2 / R2: $1, $100 and $1,000 at an ATM, $100, "
     "$1,000 and $10,000 in BuckMe.",
     "world", 0x3E5, 0),
    (51, "vip_cash_keypad", "Cash Keypad",
     "With Cash Steps on, Triangle at an ATM opens the number pad: type the amount you want. An amount the ATM does not "
     "allow changes nothing.", "world", 0x3E3, 0),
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
     "Hold R3 and press D-pad Up, on foot or driving: Jason or Lucia takes the clothes off, and the same again puts them "
     "back on. Hats, glasses, jewellery, bags and gear stay on. Saves keep the clothes.", "world", 0x3DC, 0),
    (52, "vip_au_items", "Uncensored",
     "Only for the AU/NZ copy of the game: brings back the Coke Baggie and the Vitality and Pure Manifestick. Basic Beach and "
     "The Lock Box sell both sticks for $5 each. Loading a save with this off removes the ones you have." + NEXT, "world", 0x3D8, 0),
    (43, "vip_gore_bodies", "Gore Dead Bodies",
     "Limbs can still be shot off long after someone died. The game stops that after 10 seconds.", "world", 0x3DB, 0),
    (44, "vip_dismemberment", "Dismemberment",
     "Chance in percent that a bullet takes a limb or the head off, whole arms and legs too. 0 = the game's own chance, "
     "100 = every hit.", "world", 0x3DA, 100),
    (45, "vip_explosion_gore", "Explosion Dismemberment",
     "An explosion close to someone takes arms, legs and the head off.", "world", 0x3D9, 0),
    (50, "vip_menu_music", "Menu Music",
     "What you hear in the pause menu and on the map. 0 = Game: its menu music, 1 = Off, 2 = Radio: your radio plays "
     "on, from the next time you open the menu. Silent if it was off.", "radio", 0x3E4, 2),
    (41, "vip_hidden_settings", "Unlock Hidden Settings",
     "The game's hidden settings and this LEONIDA tab. Off: both are gone from the next game start (Custom Radio on "
     "keeps the tab). To get them back, set Unlock hidden settings=1 in /data/leonida-ee/settings.txt.",
     "system", 0x3DD, 0),
    (53, "vip_update_check", "Update Check",
     "Tells you after the jailbreak when a newer Leonida is out. It only looks, it installs nothing.", "system", 0x3DC, 0),
    # Not settings: 0 in every new game (src/world_rows.h).
    (46, "vip_weather", "Weather",
     "0 = the game's weather. 1 Sunny, 2 Clear, 3 Scattered clouds, 4 Clouds, 5 Overcast, 6 Haze, 7 Misty, 8 Fog, "
     "9 Drizzle, 10 Showers, 11 Rain, 12 Heavy rain, 13 Thunderstorm, 14 Tropical storm, 15 Hurricane, 16 Hail, "
     "17 Sandstorm. A mission's weather goes first.", "world", 0x3EB, 17),
    (47, "vip_time_of_day", "Time of Day",
     "1-23 sets the clock to that hour of the same day at once, during a mission too. An earlier hour turns the clock "
     "back. Time keeps running, and saves keep the new time. 0 = leave the clock alone.", "world", 0x3EA, 23),
]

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
    "vip_no_motion_blur": "gMB", "vip_no_bloom": "gNB", "vip_color_filter": "gCFS", "vip_filter_strength": "gCFS",
    "vip_ultrawide": "gW21 gW32", "vip_fp_fov": "gV", "vip_tp_fov": "gV", "vip_no_cam_shake": "gCS",
    "vip_first_person": "g2", "vip_freecam": "gFC",
    "vip_gyro": "gGY", "vip_gyro_tp": "gGY", "vip_gyro_fp": "gGY", "vip_gyro_sens": "gGY", "vip_gyro_sens_y": "gGY",
    "vip_gyro_inv_x": "gGY", "vip_gyro_inv_y": "gGY",
    "vip_frame_rate": "g0 g40", "vip_120hz": "gHZ", "vip_resolution": "g1 g720", "vip_pro_preset": "gPS gPT",
    "vip_pssr_exposure": "gPAE",
    "vip_weather": "HAS_WORLD gWR", "vip_time_of_day": "HAS_WORLD gWR", "vip_weather_fix": "HAS_WORLD",
    "vip_rain_fix": "HAS_WORLD", "vip_water_sun": "HAS_WORLD",
    "vip_no_criminal_profile": "gNCP", "vip_atm_steps": "HAS_CASH gCA", "vip_cash_keypad": "HAS_CASH gCAK",
    "vip_no_clothing": "HAS_CLOTHES gNC", "vip_au_items": "gUC", "vip_gore_bodies": "gGD", "vip_dismemberment": "gDM", "vip_explosion_gore": "gEXD",
    "vip_smooth_steering": "gSS",
    "vip_custom_radio": "HAS_RADIO gCRG", "vip_radio_vol": "HAS_RADIO gCRG", "vip_menu_music": "gMM gMR",
    "vip_skip_logos": "g5", "vip_close_game_fix": "gX", "vip_rp_vibration": "gRPV", "vip_allow_recording": "gAR",
    "vip_store_notice": "gSN", "vip_hidden_settings": "g_names",
    "vip_update_check": "",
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


def title_record(sec, prio, title, desc, order, maxv):
    w = [PAGE, PAGE, sec, prio, title, desc, 1 if maxv else 0, 0, 0, order, 0, maxv, 1 if maxv else 0] + [0] * 7
    return bytearray(struct.pack("<20I", *w))


def row_object(at, value, title_at, uint, vtable, row_id):
    o = bytearray(104)
    struct.pack_into("<QQQQQQ", o, 0, BASE + at + 0x18, 0, BASE + value, vtable, BASE + at + 0x28, BASE + at + 0x58)
    struct.pack_into("<IBBHH", o, 0x40, row_id, 6 if uint else 0, 0, 1, 0xFFFF)
    struct.pack_into("<QQ", o, 0x58, BASE + ACCESSOR, BASE + title_at)
    return o


ROW_POINTERS = (0, 0x10, 0x18, 0x20, 0x28, 0x58, 0x60)   # of a row object, as row_object() writes them


def extend(data, pointers, values, old_list, left_out, texts):
    """Apply the 2.0.0 rows to the relocated v1.2.0 tab records in place. pointers: the addresses of the 8-byte pointers in
    them, kept in step. values: the row values' place, old_list: the 1.2.0 row list's, left_out: keys of the rows this
    version does not have, texts: its own descriptions.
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
            moved += 1
        elif w[2] not in {s[0] for s in SECTIONS.values()} or w[3] != next(s[2] for s in SECTIONS.values() if s[0] == w[2]):
            raise ValueError(f"1.2.0 row {w[4]:#x} is in a section this table does not keep")
        if w[4] in RETEXT:
            w[5] = joaat(RETEXT[w[4]][0])
            retexted += 1
        titles[w[4]] = (o, rec, w[5])
        if w != before:
            for b, d in data.items():
                if b <= rec < b + len(d):
                    d[rec - b:rec - b + 80] = struct.pack("<20I", *w)
    if moved != len(MOVED) or retexted != len(RETEXT):
        raise ValueError("a moved or retexted 1.2.0 row was not found")
    if {joaat(k) for k in NEEDS} != titles.keys() | {joaat(r[1]) for r in ROWS}:
        raise ValueError("NEEDS does not name exactly the rows there are")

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
    for key, (h, s, prio) in SECTIONS.items():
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
        value = values + 4 * slot
        defines.append((f"#define OWNTOG_TITLE_{slot} ", f"{rec_at + 0x10:X}"))
        defines.append((f"#define OWNTOG_VAL_{slot} ", f"{value:X}"))
        if key in left_out:
            continue
        new += [(th, text_ok(title)), (dh, text_ok(texts.get(key, desc)))]
        records.append((rec_at, title_record(SECTIONS[sec][0], SECTIONS[sec][2], th, dh, order, maxv)))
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
        data[at] = row_object(at, value, rec_at, maxv != 0, game_vt, joaat(key + "_row"))
        pointers.update(at + o for o in ROW_POINTERS)
        row_list.append(BASE + at)
    end = obj_at + 104 * len(objects)
    # The labels' space runs out first: a row takes about 0x128 bytes there (texts, label entries, row object).
    if end > TITLES:
        raise ValueError(f"no label space left: labels and row objects end at {end:#x}, the title records start at "
                         f"{TITLES:#x}. Shorten descriptions or move TITLES up")
    if TITLES + 80 * len(ROWS) > TAB_END or ROW_LIST + 8 * (len(row_list) + 1) > 0xE806040:
        raise ValueError(f"tab data does not fit (titles to {TITLES + 80 * len(ROWS):#x}, list to "
                         f"{ROW_LIST + 8 * (len(row_list) + 1):#x}, limits {TAB_END:#x}, 0xe806040)")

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

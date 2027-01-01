#!/usr/bin/env python3
"""The tables of COMPATIBILITY.md, made from the source, so that the page for the authors of other mods cannot get old.

  python3 -B src/tests/compat_page.py            compare the page with the source, exit 1 when they differ
  python3 -B src/tests/compat_page.py --write    write the tables into the page

Between a line `<!-- made by compat_page.py: <name> -->` and the next `<!-- end -->` the page is ours, the rest is written by hand.
A new patch group needs its option in OPTIONS here, a new pointer slot its line in SLOTS: without it this stops.
Not in src/port/: everything there is part of the build number, and this changes nothing in the ELF.
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(HERE), str(HERE / "port")]
import check_caves                                  # noqa: E402
import tabrows                                      # noqa: E402
from game_addr import addresses                     # noqa: E402

PAGE = HERE.parent / "COMPATIBILITY.md"
VERSIONS = ("01.003.001", "01.002.001")
OWN = check_caves.OWN
MANY = 12                                           # more places than this: only their number is in the short table

# The options as the player sees them, and their patch groups. The order is that of the two tabs.
OPTIONS = (
    ("Frame Rate 1 (60 FPS)", "g0"), ("Frame Rate 2 (40 FPS)", "g40"), ("120 Hz", "gHZ gHZ1 gHZK"), ("Resolution", "g1 g720"),
    ("PS5 Pro Preset 1 (PSSR)", "gPS"), ("PS5 Pro Preset 2 (TAA)", "gPT"), ("PSSR Auto Exposure", "gPAE"), ("FPS Counter", "gFP"),
    ("Color Filter", "gCFS"), ("No Vignette", "g3"), ("No Dark Edges", "gD"), ("No Depth of Field", "g4"), ("No Lens Flare", "gL"),
    ("No Motion Blur", "gMB"), ("No Bloom", "gNB gL"), ("No Heat Haze", "gHH"), ("No Yellow Tint", "gYT"),
    ("Third and First Person FOV", "gV"), ("First Person", "g2"), ("First Person Sights", "gSI"), ("Camera Distance, Vehicle Camera Distance", "gCD"), ("Gyro Aim", "gGY"),
    ("No Camera Shake", "gCS"), ("Ultrawide", "gW21 gW32"), ("Weather, Time of Day", "gWR"), ("Weather Fix", "gSE"),
    ("Smooth Steering", "gSS"), ("Custom Radio", "gCRG"), ("Menu Music", "gMM gMR"), ("Skip Intro Logos", "g5"),
    ("Close Game Fix", "gX"), ("Remote Play Vibration Fix", "gRPV"), ("Allow Recording Everywhere", "gAR"),
    ("Offline Store Notice", "gSN"), ("The two LEONIDA tabs", "g_names"), ("Pictures beside rows of the tabs", "gRP"),
    ("Own pictures (tabs, Custom Radio, Uncensored)", "gBP"),
    ("Looks, hair and beard of Jason and Lucia", "gLH"), ("No Clothing", "gNC gNP"), ("Freecam", "gFC"), ("Photo Studio Free Camera", "gPF"), ("Photo Studio Autofocus", "gPA"), ("Prone", "gPRN"),
    ("Gore Dead Bodies", "gGD"), ("Dismemberment", "gDM"), ("Explosion Dismemberment", "gEXD"), ("No Criminal Profile", "gNCP"),
    ("Lock Criminal Profile", "gPH"),
    ("No Relationship Loss", "gRL"), ("Uncensored", "gUC gSTK gBG"), ("Cash Steps", "gCA gCAL"), ("Cash Keypad", "gCAK"),
    ("More Map Markers", "gMK"),
)
ALTERNATE = {"g3_xml"}                              # the same places as another group, only compared with
WITH_THE_TABS = {"gRP", "gBP"}                      # in as soon as a tab shows a picture
SETTING_OF = {"gSE": "Weather fix"}                 # a group without a setting of its own that follows one without lines
BLOCK = "Own memory block"
# Owners in caves.map whose option has another name in the tabs
OWNERS = {"Photo Studio autofocus": "Photo Studio Autofocus", "Photo Studio free camera": "Photo Studio Free Camera", "Ultrawide 21:9": "Ultrawide", "Ultrawide 32:9": "Ultrawide", "FOV": "Third and First Person FOV", "First person": "First Person",
          "Unlock hidden settings": "The two LEONIDA tabs", "Custom radio": "Custom Radio", "Weather fix": "Weather Fix",
          "No criminal profile": "No Criminal Profile", "Own block loader": BLOCK}
# Pointers in the game's data that lead to code of ours: the name in game/<version>/, the option, what it is
SLOTS = (("HZ_GOT", "120 Hz", "import slot of sceVideoOutOpen"), ("CA_GOT", "Cash Steps", "import slot of scePadReadState"),
         ("RI_STAY_SLOT", "Custom Radio", "vehicle radio, \"must it leave its station\""))
# Data of the game we write: what it is, the names of its places, the option, more about it
DATA = (
    ("Frame time and frame lock", "FRAME_US FRAMELOCK", "Frame Rate, 120 Hz, VRR Low FPS", "VRR Low FPS changes the lock while you play"),
    ("Weather: running change, hold, locked type, season", "WF_TARGET WR_CMD WF_HOLD WF_PINNED WF_ACTIVE", "Weather, Weather Fix",
     "Weather Fix only ends what a mission left behind, or puts a wrong season right"),
    ("Weather types (the table is behind this)", "WX_TYPES", "Rain Fix, Weather", "the cloud record of a type, for storms its rain too"),
    ("Slot for a color look (timecycle modifier)", "CF_OV_IDX CF_OV_STR CF_OV_ON", "Color Filter",
     "and the values of one empty modifier. While the game uses the slot itself, Leonida steps aside"),
    ("Color temperature and tint", "YT_TEMP YT_TINT", "No Yellow Tint", "in every picture, on hot dry days only"),
    ("Records of body pieces", "FACE_LISTS", "Jason's Look, Lucia's Look", "only pieces of Jason and Lucia: face, eyes, brows, skin"),
    ("Body presets and sets of clothes", "BODY_PRESETS BODY_CLOTHES", "Jason's Look, Lucia's Look", "build and height"),
    ("Movement files", "WALK_MOTIONS", "Jason's Look, Lucia's Look", "walk and idle"),
    ("What scripts save (training timers in it)", "GYM_SAVES", "No Workout", "strength and cardio of both, looked at every 5 s"),
    ("Cars that drive a route (how many, the table behind it)", "RACE_TABLE", "No Rubber Banding",
     "the block for speed and grip of a race's opponents, ten times a second in a race; ours has `LEE` at `+0x29` of the block"),
    ("Shops and prices", "SP_SHOPS SP_PRICES", "Uncensored", "two items more, one price moved"),
    ("Item list", "BP_ITEMS", "Uncensored", "the pictures of three items"),
    ("Radio stations", "RADIO_OBJECT", "Custom Radio", "one hidden station becomes Custom"),
    ("The game's own counter", "FP_ON", "FPS Counter", "two bytes"),
    ("Option lists of the settings menu", "LISTS_ROOT", "The two LEONIDA tabs", "list 0x6D126853 is ours, with its ten old entries first"),
    ("Camera and controller 1", "FC_GCAM PAD0", "Freecam", "only while you fly"),
)


def table(head, rows):
    return ["| " + " | ".join(r) + " |" for r in (head, ["---"] * len(head), *rows)]


def at(a):
    return f"`0x{a:X}`"


def read(name):
    return (HERE / name).read_text(encoding="utf-8")


def bytes_of(text, name):
    """A `static const uint8_t name[..] = { .. }` of the shared code."""
    return bytes(int(b, 16) for b in re.findall(r"0x(\w\w)", re.search(rf"\b{name}\[\w+\] = \{{(.*?)\}};", text, re.S)[1]))


def jump(site, to):
    return b"\xe9" + (to - site - 5 & 0xFFFFFFFF).to_bytes(4, "little")


class Game:
    """One version: its names, its patch lines outside our own places, and the places the payload writes without a patch line."""
    def __init__(self, version):
        self.folder = HERE / "game" / version
        self.names = addresses(self.folder)
        text = "".join(re.sub(r"/\*.*?\*/", "", p.read_text(encoding="utf-8"), flags=re.S) for p in sorted(self.folder.glob("*.h")))
        self.groups = {name: [(int(a, 16), bytes.fromhex(o), bytes.fromhex(n)) for a, _, o, n in
                              re.findall(r'\{0x(\w+),\s*(\d+),\s*"(\w+)",\s*"(\w+)"\}', body or "")]
                       for name, body in re.findall(r"struct pline (\w+)\[\w*\] = (?:LEFT_OUT|\{(.*?)\n\});", text, re.S)}
        named = {g for _, groups in OPTIONS for g in groups.split()} | ALTERNATE
        if named != self.groups.keys():
            sys.exit(f"compat_page: {version}: OPTIONS and the patch groups differ: {', '.join(sorted(named ^ self.groups.keys()))}")
        slots = {n for n in self.names if re.search(r"_(GOT|SLOT)$", n)}
        if slots != {s[0] for s in SLOTS}:
            sys.exit(f"compat_page: {version}: SLOTS and the slots of the headers differ: {', '.join(sorted(slots ^ {s[0] for s in SLOTS}))}")
        self.limits = check_caves.zones(self.folder)
        self.sites = {option: [line for g in groups.split() for line in self.groups[g] if not check_caves.zone_of(line[0], self.limits)]
                      for option, groups in OPTIONS}
        # No Bloom shares only the last lines of No Lens Flare's group
        lens = int(re.search(r"^#define LENS_LINES (\d+)", read("patches.h"), re.M)[1])
        self.sites["No Bloom"] = [s for s in self.sites["No Bloom"] if s not in self.groups["gL"][:lens]]
        hook, core = read("radio_hook.h"), read("vipatch.c")
        start, word = bytes_of(hook, "RH_START"), int(re.search(r"define RH_WORD\s+(0x\w+)", hook)[1], 16)
        cave = int(re.search(r"define RI_CAVE\s+(0x\w+)u", hook)[1], 16)
        a = self.names["RI_GENF"] + word
        self.sites["Custom Radio"].append((a, start[word:], start[word:word + 1] + jump(a + 1, cave) + b"\x90\x90"))
        a = self.names["OL_SITE"]
        self.sites[BLOCK] = [(a, bytes_of(core, "OL_ORIG"), jump(a, self.names["OL_CAVE"]) + b"\x90\x90")]
        rows, errs = check_caves.load_map(self.folder)
        if errs:
            sys.exit("compat_page: " + "; ".join(errs))
        self.caves = [r for r in rows if not r["ext"]]


GAMES = [Game(v) for v in VERSIONS]


def defaults():
    """The groups that are on without a word from the player."""
    rows = re.findall(r'\{\s*"([^"]+)"\s*,\s*(\w+)\s*,\s*(?:LINES|PAYLOAD_DATA)\((\w+)\)\s*\}', read("patches.h"))
    on = {name: d for name, d, _ in rows if d != "0"}
    return {**{arr: on[name] for name, _, arr in rows if name in on}, **{g: on[s] for g, s in SETTING_OF.items() if s in on}}


def by_default(groups):
    on = defaults()
    states = {on.get(g) for g in groups.split() if g in on}
    if "HAS_CLOSE_HANG" in states:
        return "on 01.002.001"
    if set(groups.split()) & WITH_THE_TABS:
        return "with the tabs"
    return "**yes**" if states else ""


def windows():
    """The game's own bytes that tell Leonida which version it is."""
    found = [re.findall(r"\{(0x\w+), \{", (g.folder / "build.h").read_text(encoding="utf-8")) for g in GAMES]
    return table(("", *VERSIONS), [("16 bytes at each", *(", ".join(at(int(a, 16)) for a in f) for f in found))])


def places():
    """The short table: one line for each option."""
    rows = [(BLOCK, "**yes**, for a moment", *(", ".join(at(a) for a, *_ in g.sites[BLOCK]) for g in GAMES))]
    for option, groups in OPTIONS:
        cells = []
        for g in GAMES:
            found = sorted({(a, len(o)) for a, o, _ in g.sites[option]})
            cell = f"{len(found)} places, in the full list" if len(found) > MANY else ", ".join(at(a) for a, n in found)
            slots = [f"{at(g.names[name])} (pointer)" for name, of, _ in SLOTS if of == option]
            cells.append(", ".join(filter(None, [cell, *slots])) or "none")
        rows.append((option, by_default(groups), *cells))
    return table(("Option", "On by default", *VERSIONS), rows)


def slots():
    return table(("Pointer", "Option", *VERSIONS),
                 [(what, option, *(at(g.names[name]) for g in GAMES)) for name, option, what in SLOTS])


def full(g):
    """Every place of one version in the order of the addresses, for a search."""
    merged = {}
    for option in g.sites:
        for line in g.sites[option]:
            names = merged.setdefault(line, [])
            if option not in names:
                names.append(option)
    lines = [(a, len(o), o.hex(), n.hex(), ", ".join(names)) for (a, o, n), names in merged.items()]
    lines += [(g.names[name], 8, "a pointer", "a pointer to our code", option) for name, option, _ in SLOTS]
    return ["```", f"{'address':<10} {'n':>2}  {'the game':<42}  {'Leonida':<42}  option",
            *(f"0x{a:<8X} {n:>2}  {o:<42}  {new:<42}  {names}" for a, n, o, new, names in sorted(lines)), "```"]


def free_places():
    """Our code and state in the zeros at the end of the game's code and data, by owner."""
    found = {}                                      # (zone, option) -> for each version its places, each once
    for i, g in enumerate(GAMES):
        for r in g.caves:
            if r["zone"] != "own":
                option = OWNERS.get(r["owner"], r["owner"])
                found.setdefault((r["zone"], option), [{}, {}])[i][f"{at(r['start'])} to {at(r['end'])}"] = 1
    return table(("Where", "Option", *VERSIONS), [("code" if zone == "text" else "data", option, *(", ".join(c) or "none" for c in cells))
                                                  for (zone, option), cells in sorted(found.items(), key=lambda f: f[0][0], reverse=True)])


def gaps():
    rows = []
    for zone, what in (("text", "Code"), ("bss", "Data")):
        cells = []
        for g in GAMES:
            (at_, end), found = g.limits[zone], []
            for s, e in sorted((r["start"], r["end"]) for r in g.caves if r["zone"] == zone) + [(end, end)]:
                if s - at_ >= 0x80:
                    found.append(f"{at(at_)} to {at(s)}")
                at_ = max(at_, e)
            cells.append("<br>".join(found))
        rows.append((what, *cells))
    return table(("Free of Leonida, 128 bytes or more", *VERSIONS), rows)


def data():
    rows = []
    for what, names, option, more in DATA:
        for g in GAMES:
            if missing := [n for n in names.split() if n not in g.names]:
                sys.exit(f"compat_page: DATA: {g.folder.name} has no {', '.join(missing)}")
        rows.append((what, option, *(", ".join(at(g.names[n]) for n in names.split()) for g in GAMES), more))
    return table(("Data", "Option", *VERSIONS, "More"), rows)


def tabs():
    return table(("Tab", "Page number", "Key of the tab"),
                 [(title, f"`0x{page:08X}`", f"`0x{key:08X}`") for page, key, _, title in tabrows.TAB_HEADS])


def rows_of_tabs():
    """Row numbers: the 1.2.0 rows are named by the code that reads them, the others by tabrows.py."""
    titles = {}
    for name in ("vipatch.c", "radio_runtime.h"):
        text = read(name)
        titles.update((int(n), key) for n, key in re.findall(r'OWNTOG_TITLE_(\d+)[^\n]*?"(vip_\w+)"', text))
        for n, key in re.findall(r"row_here\((\w+), joaat_l\(\"(vip_\w+)\"\)\)", text):
            if alias := re.search(rf"#define {n}\s+OWNTOG_TITLE_(\d+)", text):
                titles[int(alias[1])] = key
        for list_, keys in re.findall(r"GYR_TITLE\[GYR_N\] = \{([^}]*)\}.*?GYR_KEY\[GYR_N\] = \{([^}]*)\}", text, re.S):
            titles.update(zip((int(n) for n in re.findall(r"TITLE_(\d+)", list_)), re.findall(r'"(\w+)"', keys)))
    titles.update((row[0], row[1]) for row in tabrows.ROWS)
    if set(titles.values()) != tabrows.NEEDS.keys():
        sys.exit(f"compat_page: rows without a number: {', '.join(sorted(tabrows.NEEDS.keys() ^ set(titles.values())))}")
    return ["```"] + [f"{n:>2}  0x{tabrows.VALUES + 4 * n:X}  {titles[n]}" for n in sorted(titles)] + ["```"]


def ports():
    return table(("UDP port on 127.0.0.1", "What"),
                 [(re.search(rf"^#define {name}\s+(\d+)", read(file), re.M)[1], what) for file, name, what in (
                     ("main.c", "LOCK_PORT", "held while Leonida runs, by VI-Patch too: only one of the two starts"),
                     ("player.h", "PLAYER_CTL_PORT", "commands for the radio player"),
                     ("player.h", "PLAYER_LOCK_PORT", "held by the one radio player that runs"))])


def files():
    found = set()
    for p in [*HERE.glob("*.h"), *HERE.glob("*.c")]:
        found |= set(re.findall(r'(?:DIR_ )"/([\w-]+\.(?:txt|log))"', p.read_text(encoding="utf-8")))
    return ["Files there: " + ", ".join(f"`{f}`" for f in sorted(found)) + ", and the folder `radio/`."]


PARTS = {"windows": windows, "places": places, "slots": slots, "free places": free_places, "gaps": gaps, "data": data, "tabs": tabs, "rows": rows_of_tabs, "ports": ports,
         "files": files, **{f"all of {v}": (lambda g=g: full(g)) for v, g in zip(VERSIONS, GAMES)}}
PART = re.compile(r"(<!-- made by compat_page\.py: ([^\n]+?) -->\n)(?:(?!<!-- made).)*?(<!-- end -->)", re.S)


def main():
    page = PAGE.read_text(encoding="utf-8")
    named = [m[2] for m in PART.finditer(page)]
    if sorted(named) != sorted(PARTS):
        sys.exit(f"compat_page: COMPATIBILITY.md has {', '.join(named)}, it needs each of {', '.join(PARTS)} once")
    version = re.search(r'^#define VERSION\s+"([^"]+)"', read("leonida.h"), re.M)[1]
    want = PART.sub(lambda m: m[1] + "\n".join(PARTS[m[2]]()) + "\n" + m[3], page)
    want = re.sub(r"what Leonida \S+ uses", f"what Leonida {version} uses", want)
    if "--write" in sys.argv:
        PAGE.write_text(want, encoding="utf-8", newline="\n")
    elif want != page:
        sys.exit("compat_page: COMPATIBILITY.md is not what the source says. Run: python3 -B src/tests/compat_page.py --write")
    print(f"compat page: {len(PARTS)} tables, " + ", ".join(f"{len(set().union(*g.sites.values()))} places in {v}" for v, g in zip(VERSIONS, GAMES)))


if __name__ == "__main__":
    main()

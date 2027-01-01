"""Compare the assembly sources, assembled with a version's addresses, with the bytes in its folder.

  python3 port/check_asm.py [game/<version> ...] [--compiled]

A cave whose code differs in one version has its source in game/<version>/asm/ under the same name; every other version
uses the one in asm/. Groups a version leaves out (LEFT_OUT) are skipped."""

import argparse
import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

SRC = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SRC))
import game_addr
from check_caves import games, zones

ROW = re.compile(r'\{(0x[\da-f]+),\s*(\d+),\s*"[\da-f]+",\s*"([\da-f]+)"\}')


def headers(folder):
    """All headers of a version, for the patch lines and byte arrays in them."""
    return "\n".join(p.read_text(encoding="utf-8") for p in sorted(Path(folder).glob("*.h")))


def body(header, group):
    """What stands between the braces of a patch group, None = left out in this version."""
    m = re.search(rf"struct pline {group}\[\] = (LEFT_OUT;|\{{(.*?)\}};)", header, re.S)
    if not m:
        raise SystemExit(f"no group {group}")
    return m[2]


def source_of(folder, name):
    own = Path(folder) / f"{name}.asm"
    return own if own.exists() else SRC / f"{name}.asm"


def check_gyro(tmp, header, link):
    """Reproduce the three sections with the project's build image toolchain."""
    gyro = SRC / "gyro"
    subprocess.run(["nasm", "-f", "elf64", "-o", "stub.o", gyro / "stub.asm"], cwd=tmp, check=True)
    subprocess.run(["gcc", "-c", "-ffreestanding", "-fPIC", "-mno-red-zone",
                    "-fno-asynchronous-unwind-tables", "-fno-math-errno", "-Os",
                    gyro / "gyro.c", "-o", "gyro.o"], cwd=tmp, check=True)
    subprocess.run(["ld", "-T", gyro / "link.ld", *link, "-o", "gyro.elf", "stub.o", "gyro.o"], cwd=tmp, check=True)
    rows = ROW.findall(body(header, "gGY"))
    for section, indices in [(".rodata", [0]), (".text", [1, 2, 3]), (".text2", [4])]:
        subprocess.run(["objcopy", "-O", "binary", "-j", section, "gyro.elf", "section.bin"], cwd=tmp, check=True)
        expected = b"".join(bytes.fromhex(rows[i][2]) for i in indices)
        if (tmp / "section.bin").read_bytes() != expected:
            raise SystemExit(f"gyro {section} differs from gGY")
    print("gyro: all three sections match gGY")


def check_linked(tmp, header, link_options, name, group, entries, *flags):
    """<name>/<name>.c with its stub.asm and link.ld: the linked code, and the jumps and calls of the group's last lines into it."""
    src = SRC / name
    subprocess.run(["nasm", "-f", "elf64", *flags, "-o", f"{name}_stub.o", src / "stub.asm"], cwd=tmp, check=True)
    subprocess.run(["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Os", "-ffreestanding", "-fpie",
                    "-fvisibility=hidden", "-mno-red-zone", "-fno-asynchronous-unwind-tables", "-fno-stack-protector",
                    "-fno-builtin", "-fno-jump-tables", "-fno-tree-vectorize", "-mno-avx", "-fcf-protection=none", *flags,
                    "-c", src / f"{name}.c", "-o", f"{name}.o"], cwd=tmp, check=True)
    link = tmp / f"{name}.ld"
    link.write_text((src / "link.ld").read_text(encoding="utf-8").replace("stub.o", f"{name}_stub.o"), encoding="utf-8")
    subprocess.run(["ld", "-T", link, *link_options, "-o", f"{name}.elf", f"{name}_stub.o", f"{name}.o"], cwd=tmp, check=True)
    subprocess.run(["objcopy", "-O", "binary", "-j", ".text", f"{name}.elf", f"{name}.bin"], cwd=tmp, check=True)
    names = subprocess.run(["nm", f"{name}.elf"], cwd=tmp, check=True, capture_output=True, text=True).stdout
    at = {f[2]: int(f[0], 16) for f in map(str.split, names.splitlines()) if len(f) == 3}
    rows = ROW.findall(body(header, group))
    if (tmp / f"{name}.bin").read_bytes() != b"".join(bytes.fromhex(r[2]) for r in rows[:-len(entries)]):
        raise SystemExit(f"{name}.c differs from {group}")
    for (site, _, code), entry in zip(rows[-len(entries):], entries):
        if int(site, 16) + 5 + int.from_bytes(bytes.fromhex(code)[1:5], "little", signed=True) != at[entry]:
            raise SystemExit(f"{group}: the site {site} does not lead to {entry}")
    print(f"{name}: code and jumps match {group}")


def check_calls(header, group):
    """The calls behind a group's code: each leads to one of the code's functions, and that one hands on to the function the game called there."""
    (at, _, _, code), *calls = re.findall(r'\{(0x[\da-f]+),\s*(\d+),\s*"([\da-f]+)",\s*"([\da-f]+)"\}', body(header, group))
    base, code = int(at, 16), bytes.fromhex(code)
    to = lambda site, b: site + 5 + int.from_bytes(b[1:5], "little", signed=True)
    for site, _, old, new in calls:
        entry, old = to(int(site, 16), bytes.fromhex(new)) - base, to(int(site, 16), bytes.fromhex(old))
        jump = code.find(b"\xc3\xe9", entry) + 1 if entry == 0 or 0 < entry < len(code) and code[entry - 1] == 0xCC else 0
        if not jump or to(base + jump, code[jump:]) != old:
            raise SystemExit(f"{group}: the call at {site} does not lead to the code for the function it called")


def check_freecam(header):
    """Freecam's two jumps: the pad's leads to the start of the cave, the camera's to cam_hook, which moves whenever the code in front of it changes."""
    lines = body(header, "gFC")
    if lines is None:
        return
    (at, _, code), *sites = ROW.findall(lines)
    cam = bytes.fromhex(code).index(bytes.fromhex("c35056488d35")) + 1      # behind a ret: push rax, push rsi, lea rsi
    for (site, _, new), entry in zip(sites, (0, cam), strict=True):
        if int(site, 16) + 5 + int.from_bytes(bytes.fromhex(new)[1:5], "little", signed=True) != int(at, 16) + entry:
            raise SystemExit(f"gFC: the jump at {site} does not lead to its hook in the cave")


def check_fps_counter(header):
    """The FPS counter's jumps: the site's leads to the start of the cave, and its last jump to the way out of the game's update."""
    lines = body(header, "gFP")
    if lines is None:
        return
    (at, _, code), (site, _, new) = ROW.findall(lines)
    at, code = int(at, 16), bytes.fromhex(code)
    to = lambda a, b: a + 5 + int.from_bytes(b[1:5], "little", signed=True)
    named = {n: int(v, 16) for n, v in re.findall(r"#define (FP_EXIT)\s+(0x[0-9A-F]+)u", header)}
    if to(int(site, 16), bytes.fromhex(new)) != at or to(at + len(code) - 5, code[-5:]) != named["FP_EXIT"]:
        raise SystemExit("gFP: a jump does not lead where it should")


def check_prone(header):
    """Prone's calls: the game's lead to what the named address says, ours to the start of the cave or to the entry of the aim cave."""
    lines = body(header, "gPRN")
    if lines is None:
        return
    named = {n: int(v, 16) for n, v in re.findall(r"#define (P[RA]_\w+)\s+(0x[0-9A-F]+)u", header)}
    rows = {int(a, 16): (old, new) for a, old, new in re.findall(r'\{(0x[\da-f]+),\s*\d+,\s*"([\da-f]+)",\s*"([\da-f]+)"\}', lines)}
    cave, aim = (at for at, (old, _) in rows.items() if not old.strip("0"))
    sites = {"PR_SITE": ("PR_WAS", cave), "PA_LIFT": ("PA_ASK", aim), "PA_USE": ("PA_ASK", aim + 0x10),
             "PA_CLIPS": ("PA_WALK", aim + 0x190), "PA_CLIPS2": ("PA_WALK", aim + 0x190), "PA_SWEEPS": ("PA_WALK", aim + 0x170), "PA_SWEEPS2": ("PA_WALK", aim + 0x180)}
    to = lambda at, code: at + 5 + int.from_bytes(bytes.fromhex(code)[1:], "little", signed=True) if len(code) == 10 and code[:2] == "e8" else None
    if rows.keys() != {cave, aim, *(named[s] for s in sites)}:
        raise SystemExit("gPRN: its lines are not the two caves and the seven calls")
    for name, (was, entry) in sites.items():
        old, new = rows[named[name]]
        if to(named[name], old) != named[was] or to(named[name], new) != entry:
            raise SystemExit(f"gPRN: the call at {name} does not lead where it should")


def check_relationship(header):
    """The two sites of No Relationship Loss: each leads to its own entry of the cave, and that one goes back behind its site."""
    lines = body(header, "gRL")
    if lines is None:
        return
    (at, _, code), event, mod = ROW.findall(lines)
    at, code = int(at, 16), bytes.fromhex(code)
    to = lambda a, b: a + 5 + int.from_bytes(b[1:5], "little", signed=True)
    ends = len(code[:0x40].rstrip(b"\xCC")) - 5, len(code) - 5
    for (site, size, new), entry, end in zip((event, mod), (0, 0x40), ends):
        site = int(site, 16)
        if to(site, bytes.fromhex(new)) != at + entry or code[end] != 0xE9 or to(at + end, code[end:]) != site + int(size):
            raise SystemExit(f"gRL: the jump at {site:#x} or the one back does not lead where it should")


def check_profile_hold(header):
    """The site of Lock Criminal Profile leads to its cave, and the cave does the site's own instruction last and goes back behind it."""
    lines = body(header, "gPH")
    if lines is None:
        return
    (at, size, code), (site, taken, new) = ROW.findall(lines)
    old = re.search(rf'\{{{site}, \d+, "([0-9a-f]+)"', lines)[1]
    at, site, taken, code, new = int(at, 16), int(site, 16), int(taken), bytes.fromhex(code), bytes.fromhex(new)
    to = lambda a, b: a + 5 + int.from_bytes(b[1:5], "little", signed=True)
    end = len(code) - 5
    if to(site, new) != at or code[end] != 0xE9 or to(at + end, code[end:]) != site + taken or code[end - taken:end].hex() != old:
        raise SystemExit("gPH: the jump there or back does not lead where it should, or the game's own instruction is not the last one")


def check_camera_distance(header):
    """Both sites of Camera Distance lead to its cave, each to its own way in, where the site's own instruction comes first; one way out for each, back behind it."""
    lines = body(header, "gCD")
    if lines is None:
        return
    (at, size, code), *sites = ROW.findall(lines)
    at, code = int(at, 16), bytes.fromhex(code)
    to = lambda a, b: a + 5 + int.from_bytes(b[1:5], "little", signed=True)
    for (site, taken, new), way, length in zip(sites, (0, 0x150), (5, 8), strict=True):
        old = re.search(rf'\{{{site}, \d+, "([0-9a-f]+)"', lines)[1]
        site, taken, new = int(site, 16), int(taken), bytes.fromhex(new)
        outs = [i for i in range(len(code) - 4) if code[i] == 0xE9 and to(at + i, code[i:]) == site + taken]
        if to(site, new) != at + way or taken != length or code[way:way + taken].hex() != old or len(outs) != 1:
            raise SystemExit("gCD: a jump there or back does not lead where it should, or the game's own instruction is not the first one")


def check_markers(header):
    """More Map Markers: the number in the code is the one the row's text names, and the game's list has room for it."""
    import tabrows
    for _, _, new in ROW.findall(body(header, "gMK") or ""):
        if new != f"83ff{tabrows.MARKERS:02x}" or not 10 < tabrows.MARKERS <= 60:
            raise SystemExit(f"gMK: {new} is not tabrows.py's {tabrows.MARKERS} markers, or more than 60")


# Ways into a group's code that are not at the start of one of its lines. None: checked one by one, in check_freecam and check_linked.
ENTRIES = {"gFC": None, "gNC": None, "gBG": None, "gBP": None, "gW21": (0x26,), "gW32": (0x26,), "gV": (0x0A, 0x1E, 0x51),
           "gMR": (0x80, 0xC0, 0x150), "gSTK": (0x30,), "gHZ1": (0x29,), "gRP": (0x18, 0x70), "gRL": (0x40,), "gLH": (0x170,), "gPRN": (0x10, 0x170, 0x180, 0x190), "gCD": (0x150,)}


def check_sites(folder, header):
    """Every jump and call that a line puts into the game's code: if it leads to where our code goes, it leads to a way into code of its own group."""
    places, wrong, seen = zones(folder), [], 0
    for group in re.findall(r"struct pline (\w+)\[\] = \{", header):
        rows = [(int(a, 16), bytes.fromhex(new)) for a, _, new in ROW.findall(body(header, group) or "")]
        for site, new in rows:
            if any(lo <= site < hi for lo, hi in (places["own"], places["text"])):
                continue
            for i in range(len(new) - 4):
                if new[i] not in (0xE8, 0xE9) and not (i and new[i - 1] == 0x0F and 0x80 <= new[i] < 0x90):
                    continue
                to = site + i + 5 + int.from_bytes(new[i + 1:i + 5], "little", signed=True)
                if not any(lo <= to < hi for lo, hi in (places["own"], places["text"])):
                    continue
                seen += 1
                at = [to - a for a, code in rows if a <= to < a + len(code)]
                if not at or at[0] and ENTRIES.get(group, ()) is not None and at[0] not in ENTRIES.get(group, ()):
                    wrong.append(f"{group}: the jump at {site + i:#x} leads to {to:#x}, " + (f"{at[0]:#x} into its code, no way in" if at else "none of its code is there"))
    if wrong:
        raise SystemExit("\n".join(wrong))
    return seen


def check_asm(folder, compiled=False):
    header, nasm, checked = headers(folder), game_addr.nasm(folder), 0
    # A number is the line's place in its group, or its address. Store and station code use several ranges. Padding between them is
    # compared here but is never part of the individual patch lines.
    specs = [
        ("gV", [0], "asm/fov"),
        ("gV", [1], "asm/fov_fp"),
        ("gFC", [0], "asm/freecam"),
        ("gWR", [0], "asm/weather_req"),
        ("gLH", [0], "asm/looks_hair"),
        ("gYT", [0], "asm/yellow_tint"),
        ("gPRN", [0], "asm/prone"),
        ("gPRN", [2], "asm/prone_aim"),
        ("gRL", [0], "asm/relationship"),
        ("gPH", [0], "asm/profile_hold"),
        ("gCD", [0], "asm/camera_distance"),
        ("gSI", [0], "asm/sights"),
        ("gFP", [0], "asm/fps_counter"),
        ("gSE", [0], "asm/season"),
        ("g_names", [0xE818850], "asm/tab_list"),
        ("g_names", [0xE825000], "asm/row_field"),
        ("gRP", [0], "asm/row_pic"),
        ("gNCP", [0], "asm/profile_clamp_set"),
        ("gNCP", [1], "asm/profile_clamp_load"),
        ("gNCP", [2], "asm/profile_lock"),
        ("gHZ", [0], "hz120/hzopen"),
        ("gHZ1", [0], "hz120/hzkeep"),
        ("gSN", [0, 1, 2], "asm/store_notice"),
        ("gCRG", [0, 2, 3, 6, 8, 10], "asm/radio_station"),
        ("gSS", [0], "asm/smooth_steer"),
        ("gCA", [0], "asm/cash_pad"),
        ("gCAL", [0], "asm/cash_alloc"),
        ("gCAK", [0], "asm/cash_keypad"),
        ("gCFS", [0], "asm/cf_apply_own"),
        ("gNP", [0], "asm/outfit_photo"),
        ("gPF", [0], "asm/photo_free"),
        ("gPF", [2], "asm/photo_scene"),
        ("gPA", [0], "asm/photo_focus"),
        ("gDM", [0], "asm/gore_cut"),
        ("gMR", [0], "asm/menu_radio"),
        ("gSTK", [0], "asm/stick_ask"),
        ("gW21", [0], "asm/uw_fov"),
        ("gW32", [0], "asm/uw_fov"),
    ]
    aspects = {"gW21": "0x40155555", "gW32": "0x40638e39"}
    with TemporaryDirectory() as tmp:
        for group, indices, name in specs:
            lines = body(header, group)
            if lines is None:
                continue
            checked += 1
            rows = {k: r for i, r in enumerate(ROW.findall(lines)) for k in (i, int(r[0], 16))}
            base = int(rows[indices[0]][0], 16)
            expected = bytearray()
            for i in indices:
                address, length, data = rows[i]
                offset = int(address, 16) - base
                if len(data) != 2 * int(length) or not len(expected) <= offset < 0x40000:
                    raise SystemExit(f"{group}[{i}]: invalid length or offset")
                expected.extend(bytes(offset - len(expected)))
                expected.extend(bytes.fromhex(data))
            flags = ["-DTARGET=" + aspects[group]] if group in aspects else []
            out = Path(tmp) / f"{group}-{indices[0]}.bin"
            subprocess.run(["nasm", "-f", "bin", *nasm, *flags, "-o", out, source_of(folder, name)], check=True)
            if out.read_bytes() != expected:
                raise SystemExit(f"{name}.asm differs from {group} at {base:#x}")
        sites = check_sites(folder, header)
        check_calls(header, "gSTK")
        check_freecam(header)
        check_fps_counter(header)
        check_prone(header)
        check_relationship(header)
        check_profile_hold(header)
        check_camera_distance(header)
        check_markers(header)
        # code the payload writes itself: the loader in shared.h, the radio's two in data_radio.h
        blobs = [("asm/ownload", bytes.fromhex(re.search(r'char OL_HEX\[\] = "([0-9a-f]+)"', header)[1]))]
        if len(blobs[0][1]) > 128:
            raise SystemExit("ownload: larger than its reservation")
        for name, symbol in [("asm/blank2", "RI_BLANK_CODE"), ("asm/ri_stay", "RI_STAY_CODE")]:
            m = re.search(rf"uint8_t {symbol}\[\d+\] = \{{(.*?)\}};", header, re.S)
            if m:
                blobs.append((name, bytes(int(b, 16) for b in re.findall(r"0x[\da-fA-F]+", m[1]))))
        for name, expected in blobs:
            out = Path(tmp) / "blob.bin"
            subprocess.run(["nasm", "-f", "bin", *nasm, "-o", out, source_of(folder, name)], check=True)
            if out.read_bytes() != expected:
                raise SystemExit(f"{name}.asm differs from the bytes in {folder}")
        if compiled:
            link = game_addr.ld(folder)
            if body(header, "gGY") is not None:
                check_gyro(Path(tmp), header, link)
            if body(header, "gNC") is not None:
                check_linked(Path(tmp), header, link, "undress", "gNC", ("guard_entry", "pad_entry", "tick", "script_capture", "script_capture"))
            check_linked(Path(tmp), header, link, "baggie", "gBG", ("ask_entry", "ask_entry", "started", "event_entry"))
            check_linked(Path(tmp), header, link, "bagpic", "gBP", ("draw_entry", "request_entry", "wrap_entry"))
    print(f"assembly {Path(folder).name}: {checked + len(blobs)} outputs match embedded bytes, {sites} jumps lead into their code")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiled", action="store_true", help="also compare the C parts (gyro, undress, baggie, bagpic), which depend on the compiler")
    parser.add_argument("folders", nargs="*", type=Path)
    args = parser.parse_args()
    for folder in args.folders or games():
        check_asm(folder, args.compiled)

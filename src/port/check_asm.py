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
from check_caves import games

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


def check_asm(folder, compiled=False):
    header, nasm, checked = headers(folder), game_addr.nasm(folder), 0
    # Store and station code use several ranges. Padding between them is
    # compared here but is never part of the individual patch lines.
    specs = [
        ("gV", [0], "asm/fov"),
        ("gV", [1], "asm/fov_fp"),
        ("gFC", [0], "asm/freecam"),
        ("gWR", [0], "asm/weather_req"),
        ("gSE", [0], "asm/season"),
        ("gNCP", [0], "asm/profile_clamp_set"),
        ("gNCP", [1], "asm/profile_clamp_load"),
        ("gNCP", [2], "asm/profile_lock"),
        ("gHZ", [0], "hz120/hzopen"),
        ("gSN", [0, 1, 2], "asm/store_notice"),
        ("gCRG", [0, 2, 3, 6, 8, 10], "asm/radio_station"),
        ("gSS", [0], "asm/smooth_steer"),
        ("gCA", [0], "asm/cash_pad"),
        ("gCAL", [0], "asm/cash_alloc"),
        ("gCAK", [0], "asm/cash_keypad"),
        ("gCFS", [0], "asm/cf_apply_own"),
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
            rows = ROW.findall(lines)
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
        check_calls(header, "gSTK")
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
    print(f"assembly {Path(folder).name}: {checked + len(blobs)} outputs match embedded bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiled", action="store_true", help="also compare the C parts (gyro, undress, baggie, bagpic), which depend on the compiler")
    parser.add_argument("folders", nargs="*", type=Path)
    args = parser.parse_args()
    for folder in args.folders or games():
        check_asm(folder, args.compiled)

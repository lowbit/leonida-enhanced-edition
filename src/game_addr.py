#!/usr/bin/env python3
"""The named addresses of one version of the game: every `#define NAME 0x...u` in the headers of game/<version>/.

  python3 game_addr.py game/<version> --nasm    as -D options for nasm
  python3 game_addr.py game/<version> --ld      as --defsym options for ld

The assembly files, the link scripts and the checks take the addresses from here, the C code includes the headers. A name
the folder does not have stays undefined there, so whatever needs it does not build.
"""
import re
import sys
from pathlib import Path

DEFINE = re.compile(r"^#define\s+(\w+)\s+(0x[0-9A-Fa-f]+)u\b", re.M)
ANY_DEFINE = re.compile(r"\s*#\s*define\s+(\w+)\s+(.+)")
ENUM_VALUE = re.compile(r"\b([A-Za-z_]\w*)\s*=\s*(0[xX][0-9A-Fa-f]+|\d+)\s*(?=[,}]|$)")
LINE = re.compile(r"\{\s*(0[xX][0-9A-Fa-f]+|\d+)[uU]?\s*,\s*\d+\s*,\s*\"")
NUMBER = re.compile(r"(?:0[xX][0-9A-Fa-f]+|\d+)")
SAME = "same in every version"
OWN = range(0xE800000, 0xE840000)   # the own memory block: ours, the same place in every version
ADDRESS = 0x1000                    # from here on a number is an address of the game


def addresses(folder):
    out = {}
    for path in sorted(Path(folder).glob("*.h")):
        for name, value in DEFINE.findall(path.read_text(encoding="utf-8")):
            if name in out:
                raise SystemExit(f"{path}: {name} is defined twice")
            out[name] = int(value, 16)
    return out


def numbers(folder, errs):
    """(where, name, value) for every number a version's folder gives, however it is written: #define, enum and the RVA
    of a patch line. Numbers marked as the same in every version are left out. Bad spelling goes to errs."""
    for path in sorted(Path(folder).glob("*.h")):
        for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if SAME in line:
                continue
            code = re.sub(r"/\*.*?(\*/|$)|//.*", "", line)
            where = f"{Path(folder).name}/{path.name}:{n}"
            m = ANY_DEFINE.match(code)
            if m:
                name, text = m[1], m[2].strip()
                if text.startswith('"') or name == "GAME_CORE":
                    continue
                if name.startswith("HAS_") or name == "GAME_READY":
                    if text not in ("0", "1"):
                        errs.append(f"{where}: {name} is 0 or 1")
                    continue
                bare = text.strip("() ").rstrip("uUlL")
                if not NUMBER.fullmatch(bare):
                    errs.append(f"{where}: {name}: write the number itself, not {text}")
                    continue
                value = int(bare, 0)
                if value >= ADDRESS and not re.fullmatch(r"0x[0-9A-Fa-f]+u", text):
                    errs.append(f"{where}: {name}: write an address as {value:#x}u, or the assembly and the checks do not see it")
                yield where, name, value
                continue
            for name, value in ENUM_VALUE.findall(code):
                yield where, name, int(value, 0)
            for value in LINE.findall(code):
                yield where, None, int(value, 0)


def suspicious(folders):
    """What a half-filled folder looks like: a zero, a value another version has (under the same name, or an address under
    any name or in a patch line), a part switched on without a single line. An address of the game never stays the same
    between two versions; a number that does says so in its comment ("same in every version")."""
    errs, by_name, by_address = [], {}, {}
    for folder in folders:
        version = Path(folder).name
        for where, name, value in numbers(folder, errs):
            if value in OWN:
                continue
            what = f"{where}: {name or 'patch line'} {value:#x}"
            if not value or not name and value < ADDRESS:
                errs.append(f"{what}: not an address")
                continue
            others = [by_name.setdefault((name, value), version)] if name else []
            if value >= ADDRESS:
                others.append(by_address.setdefault(value, version))
            other = next((o for o in others if o != version), None)
            if other:
                errs.append(f"{what}: the value of {other}")
        for path in sorted(Path(folder).glob("data_*.h")):
            text = path.read_text(encoding="utf-8")
            groups = re.findall(r"^static const struct pline \w+\[\] = (LEFT_OUT)?", text, re.M)
            if re.search(r"^#define HAS_\w+ 1\b", text, re.M) and all(groups):
                errs.append(f"{version}/{path.name}: the part is on, but every group in it is LEFT_OUT")
    return errs


def nasm(folder):
    return [f"-D{name}={value:#x}" for name, value in addresses(folder).items()]


def ld(folder):
    return [f"--defsym={name}={value:#x}" for name, value in addresses(folder).items()]


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[2] not in ("--nasm", "--ld"):
        raise SystemExit(__doc__)
    print(" ".join((nasm if sys.argv[2] == "--nasm" else ld)(sys.argv[1])))

#!/usr/bin/env python3
"""Check every use of the game's free areas against the cave maps (caves.map explains them), for every version, and that
no version's folder holds a zero or another version's value and the shared code no address of the game at all.

  python3 check_caves.py [game/<version> ...]   check, exit 1 on any problem
  python3 check_caves.py --report               also print the free gaps of each zone
  python3 check_caves.py --compat               also list which of our mods overlap other projects' known ranges
"""
import os
import re
import sys
from pathlib import Path

from game_addr import addresses, numbers, suspicious

HERE = os.path.dirname(os.path.abspath(__file__))
OWN = (0xE800000, 0xE840000)
SKIP_DIRS = {"third_party", "obj", "game", "tests"}


def games():
    return sorted(Path(HERE, "game").iterdir(), reverse=True)


def zones(folder):
    a = addresses(folder)
    return {"text": (a["TEXT_TAIL_LO"], a["TEXT_TAIL_HI"]), "bss": (a["BSS_TAIL_LO"], a["BSS_TAIL_HI"]), "own": OWN}


def zone_of(a, zones):
    for z, (lo, hi) in zones.items():
        if lo <= a < hi:
            return z
    return None


def load_map(folder):
    """The version's own map plus the shared one of the own block."""
    limits = zones(folder)
    rows, errs = [], []
    for path in (Path(folder, "caves.map"), Path(HERE, "caves.map")):
        read_map(path, os.path.relpath(path, HERE), limits, rows, errs)
    overlaps(rows, errs)
    return rows, errs


def read_map(path, label, zones, rows, errs):
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.split("#", 1)[0] if line.lstrip().startswith("#") else line
        if not line.strip():
            continue
        f = [c.strip() for c in line.rstrip("\n").split("|")]
        if len(f) < 4:
            errs.append(f"{label}:{n}: expected 'zone | start | end | owner | excl | note'")
            continue
        zone, s, e, owner = f[0], int(f[1], 16), int(f[2], 16), f[3]
        excl = f[4] if len(f) > 4 else ""
        tags = excl.split()
        r = dict(zone=zone, start=s, end=e, owner=owner, where=f"{label}:{n}",
                 ext="ext" in tags, excl=" ".join(x for x in tags if x != "ext"))
        lo, hi = zones.get(zone, (0, 0))
        if zone not in zones:
            errs.append(f"{r['where']}: unknown zone {zone!r}")
        elif not (lo <= s < e <= hi):
            errs.append(f"{r['where']}: {s:#x}..{e:#x} is not inside the {zone} zone {lo:#x}..{hi:#x}")
        rows.append(r)


def overlaps(rows, errs):
    for i, a in enumerate(rows):
        for b in rows[i + 1:]:
            if a["start"] < b["end"] and b["start"] < a["end"]:
                if a["ext"] or b["ext"]:            # another project's range: listed by --compat, never an error
                    continue
                if a["excl"] and a["excl"] == b["excl"] and a["owner"] != b["owner"]:
                    continue
                errs.append(f"{b['where']}: {b['owner']} {b['start']:#x}..{b['end']:#x} overlaps "
                            f"{a['owner']} {a['start']:#x}..{a['end']:#x} ({a['where']})")


def src_files():
    """The sources every version is built from."""
    for root, dirs, files in os.walk(HERE):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for fn in files:
            if fn.endswith((".c", ".h", ".asm", ".ld")):
                yield os.path.join(root, fn)


def uses_lines(path, zones):
    """(addr, size, owner, where) for every patch line in a zone, owner from the GROUPS table."""
    groups = open(os.path.join(HERE, "patches.h"), encoding="utf-8").read()
    owner_of = {arr: name for name, arr in re.findall(r'\{\s*"([^"]+)"\s*,\s*\d+\s*,\s*LINES\((\w+)\)\s*\}', groups)}
    out, arr, rel = [], None, os.path.relpath(path, HERE)
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        m = re.match(r"\s*static const struct pline (\w+)\[\]", line)
        if m:
            arr = m.group(1)
        for a, ln in re.findall(r"\{\s*(0x[0-9a-fA-F]+)\s*,\s*(\d+)\s*,\s*\"", line):
            a = int(a, 16)
            if zone_of(a, zones):
                out.append((a, int(ln), owner_of.get(arr), f"{rel}:{n}"))
    return out


RX_DEF = re.compile(r"^\s*(?:#define|%define)\s+(\w+)\s+(0x[0-9a-fA-F]+)u?\b")
RX_LD = re.compile(r"^\s*\.\s*=\s*(0x[0-9a-fA-F]+)\s*;")
RX_RVA = re.compile(r"(\d+)\s*B at RVA\s*(0x[0-9a-fA-F]+)")


def uses_generic(path, zones):
    out, rel = [], os.path.relpath(path, HERE)
    for n, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
        if "caves:ignore" in line:          # an address only compared against (e.g. an old payload's), never used
            continue
        for rx, size_of in ((RX_DEF, None), (RX_LD, None)):
            m = rx.match(line)
            if m:
                a = int(m.groups()[-1], 16)
                if zone_of(a, zones):
                    out.append((a, 1, None, f"{rel}:{n}"))
        for sz, a in RX_RVA.findall(line):
            a = int(a, 16)
            if zone_of(a, zones):
                out.append((a, int(sz), None, f"{rel}:{n}"))
    return out


def check(rows, uses):
    errs = []
    for a, size, owner, where in uses:
        e = a + size
        inside = [r for r in rows if not r["ext"] and r["start"] <= a and e <= r["end"]]
        if not inside:
            errs.append(f"{where}: {a:#x}..{e:#x} ({owner or 'no owner'}) is not inside any caves.map reservation")
        elif owner and not any(r["owner"].lower() == owner.lower() for r in inside):
            errs.append(f"{where}: {owner} writes {a:#x}..{e:#x}, reserved for "
                        + ", ".join(sorted({r['owner'] for r in inside})))
    return errs


def report(rows, zones):
    for z, (lo, hi) in zones.items():
        iv = sorted((r["start"], r["end"]) for r in rows if r["zone"] == z and not r["ext"])
        used, cur, gaps = 0, lo, []
        for s, e in iv:
            if s > cur:
                gaps.append((cur, s))
            used += max(0, e - max(s, cur))
            cur = max(cur, e)
        if cur < hi:
            gaps.append((cur, hi))
        tot = hi - lo
        print(f"{z}: {lo:#x}..{hi:#x}  {tot} B, reserved {used} B, free {tot - used} B")
        for s, e in sorted(gaps, key=lambda g: g[1] - g[0], reverse=True):
            if e - s >= 16:
                print(f"    free {s:#x}..{e:#x}  {e - s} B")


def compat(rows):
    ours = [r for r in rows if not r["ext"]]
    seen = []
    for x in (r for r in rows if r["ext"]):
        if x["owner"] in seen:
            continue
        seen.append(x["owner"])
        hit = sorted({o["owner"] for o in ours for y in rows if y["ext"] and y["owner"] == x["owner"]
                      and o["start"] < y["end"] and y["start"] < o["end"]})
        print(f"{x['owner']}: " + (", ".join(hit) or "no clash"))


COMMENT = {
    ".asm": re.compile(r";[^\n]*"),
    "": re.compile(r"'(?:\\.|[^'\\\n])+'|\"(?:\\.|[^\"\\\n])*\"|/\*.*?\*/|//[^\n]*", re.S),   # and what is in quotes
}
LITERAL = re.compile(r"(?<![\w.])(0[xX][0-9a-fA-F]+|[1-9]\d*)[uUlL]*(?![\w.])")


def misplaced(folders):
    """Shared sources: an address of the game belongs in game/<version>/, under a name. Refused are a number one of the
    folders has as an address, and any hex number that could be one: below the own block, not a run of set bits (a size or
    a mask), not written with all 8 digits (a hash or a float)."""
    known = {}
    for folder in folders:
        for where, name, value in numbers(folder, []):
            if value >= 0x10000 and not OWN[0] <= value < OWN[1]:
                known.setdefault(value, f"{name or 'a patch line'} of {folder.name}")
    errs = []
    for path in src_files():
        text = Path(path).read_text(encoding="utf-8")
        code = COMMENT[".asm" if path.endswith(".asm") else ""].sub(lambda m: "\n" * m[0].count("\n") + " ", text)
        for n, line in enumerate(code.split("\n"), 1):
            for literal in LITERAL.findall(line):
                a = int(literal, 0)
                bits = f"{a:b}".rstrip("0")
                could_be = literal[1:2] in "xX" and 0x10000 <= a < OWN[0] and "0" in bits and len(literal) != 10
                if a in known or could_be:
                    errs.append(f"{os.path.relpath(path, HERE)}:{n}: {literal} looks like an address of the game"
                                + (f" ({known[a]})" if a in known else "") + ": give it a name in game/<version>/")
    return errs


def check_game(folder):
    limits = zones(folder)
    rows, errs = load_map(folder)
    uses = [u for p in src_files() for u in uses_generic(p, limits)]
    for p in sorted(folder.glob("*.h")):
        uses += uses_lines(p, limits) + uses_generic(p, limits)
    errs += check(rows, uses)
    if "--report" in sys.argv:
        print(folder.name)
        report(rows, limits)
    if "--compat" in sys.argv:
        print(folder.name)
        compat(rows)
    print(f"caves {folder.name}: {len(rows)} reservations, {len(uses)} uses checked, {len(errs)} problem(s)",
          file=sys.stderr if errs else sys.stdout)
    return errs


def main():
    folders = [Path(a) for a in sys.argv[1:] if not a.startswith("--")] or games()
    errs = misplaced(games()) + suspicious(games())
    for folder in folders:
        errs += check_game(folder)
    for e in errs:
        print("caves:", e, file=sys.stderr)
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main())

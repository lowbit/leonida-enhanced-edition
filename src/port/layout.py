"""Build, write and check a version's LEONIDA tab data from that of v1.2.0, offline only.

Usage: python3 -B src/port/layout.py OLD_PATCHES_H SITES_CSV (--verify | --write) game/<version>/data_tab.h
Use - for OLD_PATCHES_H to read the source from git show v1.2.0:src/patches.h.

v1.2.0 ran on 01.002.001. Its tab (records, code and sites in g_names) is the source for every version: our own places
move to PLACES, what points into the game stays for 01.002.001 and goes through GAME for 01.003.001, and tabrows.py adds
the rows, texts and labels of 2.0.0 and later. --write puts the result into the header (comments and the order of its
code lines stay) and then verifies it; --verify compares every line of g_names, its list of pointers, and the row defines.

The records hold pointers, written for an eboot at BASE. The console picks another base at each start from firmware 14.00
on, so g_names_ptrs lists every one of them and tab_base.h moves them along. The code holds no address, only distances.

A version's folder leaves a row out with one line in any of its headers, `#define NO_ROW_<key> 1`, the key as in
tabrows.NEEDS. A row that is in the tab although its patch lines are not is named here, and refused when the version is
ready (GAME_READY 1).
"""
import argparse
import csv
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from check_caves import check, load_map
import game_addr
import tabrows

BASE = tabrows.BASE
OWNER = "Unlock hidden settings"
LINE = re.compile(r'\{(0x[\da-f]+),\s*(\d+),\s*"([\da-f]+)",\s*"([\da-f]+)"\}')
POINTERS = re.compile(r"^static const uint32_t g_names_ptrs\[\] = \{\n(.*?)\};\n", re.M | re.S)
DEFINE = re.compile(r'^(#define OWNTOG_(?:TITLE|VAL)_\d+\s+)0x([A-F0-9]+)u', re.M)
# Hash the 57 source records, not line numbers or the other features in 1.2.0's patches.h.
ORIGINAL = "0fc9b367a509044682f51cc785b0b0768d98ad52117f4306d305bfbd98b0ef1d"


class Places(NamedTuple):
    """Where the parts of the tab that are not at one place in every version go."""
    tail: int      # what is added to a place in the bss tail (row objects of 1.2.0)
    inert: int     # row objects 21 and 22, which nothing lists any more


PLACES = {"01.003.001": Places(-0xE4000, 0xE6E1F00), "01.002.001": Places(0, 0xE7C5600)}
# What the tab uses of the game: 01.002.001 -> 01.003.001. Only these were checked. A scan of a different build can have
# identical old RVAs and still resolve to unrelated globals.
GAME = {
    # data records: the function returning 10, two vtables, the settings globals
    0x1A1C230: 0x14437D0,
    0xA0CCF00: 0xA0288E0, 0xA291370: 0xA1ED290,
    0xE556850: 0xE472F20,
    0xE5606C8: 0xE47CDC0, 0xE5606D8: 0xE47CDD0, 0xE5606E8: 0xE47CDE0,
    0xE5606F8: 0xE47CDF0, 0xE560708: 0xE47CE00, 0xE560718: 0xE47CE10,
    0xE75A7F0: 0xE676EF8, 0xE75A800: 0xE676F08,
    0xE799350: 0xE6B5A70, 0xE799358: 0xE6B5A78, 0xE79935C: 0xE6B5A7C,
    0xE799360: 0xE6B5A80, 0xE799380: 0xE6B5AA0, 0xE799384: 0xE6B5AA4,
    0xE79938C: 0xE6B5AAC, 0xE7C4668: 0xE6E0F28,
    # sites: hidden rows shown, text lookup, tab list, rows of a page
    0x52E964A: 0x51C878A, 0x1F6B340: 0x1E19C40, 0x51D207E: 0x50B18CD, 0x52BF070: 0x519E170,
    # called or used by the tab's code: rest of the text lookup, allocate, construct, tab vtable, add a tab, the call the
    # rows' site had, add a row
    0x1F6B348: 0x1E19C48, 0x6B700: 0x15666C0, 0xAB31A0: 0xAF1FD0, 0xA0DD8C0: 0xA0392A0, 0x21C6600: 0x1F8E580,
    0x8C42A40: 0x8BADD50, 0x52C0010: 0x519F100,
}
# The ones with a name in data_tab.h, for asm/tab_list.asm and test_tabs.c: name -> 01.002.001.
NAMES = {"TAB_SITE": 0x51D207E, "TAB_ROWS_SITE": 0x52BF070, "TAB_ALL_ROWS": 0x8C42A40, "TAB_ADD_ROW": 0x52C0010, "TAB_ALLOC": 0x6B700,
         "TAB_MAKE": 0xAB31A0, "TAB_CLASS": 0xA0DD8C0, "TAB_ADD": 0x21C6600, "TAB_FIELD_PAGE": 0xE799360, "TAB_FIELD_TITLE": 0xE799380,
         "TAB_FIELD_FIXED": 0xE79938C}
FIELDS = tabrows.ACCESSOR + 0x20   # the fields a row answers: {pointer to the field's number, its place in the title record}, 0 = the end
TAB_LIST = 0xE818850   # asm/tab_list.asm in place of 1.2.0's code for its one tab
# 1.2.0's code lines and in each the 32-bit distances to somewhere else: (offset, offset of the next instruction).
CODE = {
    0x52E964A: (),                                                      # shows the rows the game hides
    0x8F6B880: ((0x03, 0x07), (0x2C, 0x30), (0x3A, 0x3E)),              # text lookup: our labels first
    0x1F6B340: ((1, 5),),
    0x8F6954C: ((0x13, 0x17),),                                         # a row's metadata by the game's field number
    0x8F6B954: ((0x02, 0x06), (0x09, 0x0D), (0x17, 0x1B), (0x1E, 0x22), (0x2D, 0x31), (0x32, 0x36)),   # the rows
    0x51D207E: ((1, 5),),
    0x52BF070: ((1, 5),),
}
# The first code line shows every row the game hides. Two on the Display page have no name in the game: their page word
# goes to 0, so no page lists them.
NAMELESS = {"01.003.001": (0xAAEF598, 0xAAEF5B8), "01.002.001": (0xAB98A5C, 0xAB98A7C)}
NAMELESS_PAGE = struct.pack("<I", 0x8CB118F1)
OLD_LIST = 0xE7C72C0   # 1.2.0's row list, replaced by tabrows.ROW_LIST


def move(rva, places):
    """Our place in this version for one of ours in 1.2.0."""
    for lo, hi, to in (
            (0x9EC8EC0, 0x9ECC000, 0xE804EC0),
            # The tab's code, in the eboot's text tail in 1.2.0, is in the own block, where no other mod writes.
            (0x8F6954C, 0x8F6957D, 0xE818940), (0x8F6B880, 0x8F6B8CF, 0xE818800),
            (0x8F6B8D0, 0x8F6B8D1, TAB_LIST), (0x8F6B954, 0x8F6B992, 0xE818980),
            (0xE7C5600, 0xE7C56D0, places.inert), (0xE7C7D00, 0xE7C7D5C, tabrows.VALUES),
            (0xE7C7200, OLD_LIST, tabrows.CONTEXT), (0xE7C7010, 0xE7C7014, tabrows.COUNTER),
            (0xE7C6000, 0xE7C8000, 0xE7C6000 + places.tail)):
        if lo <= rva < hi:
            return to + rva - lo
    raise ValueError(f"unexpected tab address {rva:#x}")


def ours(rva):
    return any(lo <= rva < hi for lo, hi in ((0x9EC8EC0, 0x9ECC000), (0x8F692DC, 0x8F6C000), (0xE7C54E8, 0xE7C8000)))


def game(rva, version):
    if rva not in GAME:
        raise ValueError(f"unverified game address {rva:#x}")
    return rva if version == "01.002.001" else GAME[rva]


def pointer_slots(data):
    """Addresses of the 64-bit VAs in the original records, by field.

    A numeric range check alone also matches four label hashes and the padded
    tail of 'Unused'. The label pairs and their objects span several lines.
    """
    slots = {0x9ECA040, 0x9ECA070, 0x9ECA078, 0x9ECA080, 0xE7C7200, 0xE7C7208}
    slots.update(range(0x9ECA090, 0x9ECA1A0, 16))   # 17 (global, offset) entries
    slots.update(range(0x9ECA410, 0x9ECA8D8, 16))   # 77 (hash, object) entries
    slots.update(range(0x9ECA8D8, 0x9ECADE8, 8))    # 77 (vtable, text) objects and shared vtable
    slots.update(range(0xE7C72C0, 0xE7C7378, 8))    # 23 objects followed by a null
    for rva, buf in data.items():
        if len(buf) == 104:
            slots.update(rva + off for off in (0, 16, 24, 32, 40, 88, 96))
    return slots


def references(sites):
    refs = {}
    with Path(sites).open(encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            if row["file"] == "patches.h" and row["kind"] == "ptr" and row["label"].startswith(OWNER + " data "):
                at = int(row["label"].split()[-1], 16)
                if at in refs:
                    raise ValueError(f"duplicate tab pointer at {at:#x}")
                refs[at] = row
    return refs


def omit_world_labels(data):
    """Remove the World, Weather and Time of Day keys from the lookup list.

    Keys cross a record boundary. Leave all referenced objects, vtables and
    strings at their relocated addresses, including the unused objects.
    """
    addresses = (0x9ECA400, 0x9ECA800)
    buf = data[addresses[0]] + data[addresses[1]]
    count = struct.unpack_from("<Q", buf)[0]
    skip = {0x0EFB93B8, 0x98C00BC0, 0x310C31DC, 0xB801F56C, 0x5204A190}
    if count != 77 or len(buf) != 2048:
        raise ValueError("unexpected label list layout")
    entries = [buf[i:i + 16] for i in range(8, 8 + count * 16, 16)]
    keys = [struct.unpack_from("<Q", e)[0] for e in entries]
    if len(set(keys)) != count or not skip.issubset(keys):
        raise ValueError("unexpected World labels")
    kept = b"".join(e for k, e in zip(keys, entries) if k not in skip)
    struct.pack_into("<Q", buf, 0, count - len(skip))
    buf[8:8 + count * 16] = kept + bytes(16 * len(skip))
    data[addresses[0]], data[addresses[1]] = buf[:1024], buf[1024:]


def omit_fixed_field(data, pointers, version):
    """Take the field "this row cannot be restored" out of the table of fields our rows answer.

    1.2.0's rows had it, so the game left Restore All and Restore Default grey, and would have passed our rows over. It is the
    last one in the table, which ends at the first entry without a pointer.
    """
    at = FIELDS + 16 * 16
    line = next(a for a, buf in data.items() if a <= at and at + 32 <= a + len(buf))
    entry, end = struct.unpack_from("<QQ", data[line], at - line), struct.unpack_from("<QQ", data[line], at - line + 16)
    if entry != (BASE + game(NAMES["TAB_FIELD_FIXED"], version), 76) or any(end):
        raise ValueError("the last field of the tab's rows is not the one that fixes them")
    data[line][at - line:at - line + 16] = bytes(16)
    pointers.remove(at)


def source_lines(source):
    """The lines of 1.2.0's g_names, address -> bytes: the tab's data records (checked), and all others."""
    data, other = {}, {}
    for addr, length, orig, value in LINE.findall(source.partition("g_names[] = {")[2].partition("};")[0]):
        addr, length = int(addr, 16), int(length)
        is_data = 0x9EC8EC0 <= addr < 0x9ECC000 or 0xE7C54E8 <= addr < 0xE7C8000
        lines = data if is_data else other
        if addr in lines or len(value) != length * 2 or is_data and orig != "00" * length:
            raise ValueError(f"invalid v1.2.0 record at {addr:#x}")
        lines[addr] = bytearray.fromhex(value)
    digest = hashlib.sha256()
    for addr, buf in sorted(data.items()):
        digest.update(struct.pack("<II", addr, len(buf)) + buf)
    if digest.hexdigest() != ORIGINAL:
        raise ValueError("expected the unmodified v1.2.0 tab data")
    return data, other


def relocate_code(lines, version):
    """The tab's code and sites, address -> bytes."""
    places, out = PLACES[version], {}
    for addr, distances in CODE.items():
        to = move(addr, places) if ours(addr) else game(addr, version)
        buf = bytearray(lines[addr])
        for at, after in distances:
            target = addr + after + struct.unpack_from("<i", buf, at)[0]
            target = (tabrows.ROW_LIST if target == OLD_LIST else move(target, places) if ours(target)
                      else game(target, version))
            struct.pack_into("<i", buf, at, target - (to + after))
        out[to] = buf
    return out | {addr: bytearray(4) for addr in NAMELESS[version]}


def relocate(source, sites, folder):
    """The expected g_names lines (tab data, code), pointers and row defines of the version in folder."""
    version, text = folder.name, "\n".join(p.read_text(encoding="utf-8") for p in sorted(folder.glob("*.h")))
    places = PLACES[version]
    reservations, errors = load_map(folder)
    data, other = source_lines(source)

    refs = references(sites)
    slots = pointer_slots(data)
    pointers = {move(at, places) for at in slots}
    false_matches = {0x9ECA428, 0x9ECA548, 0x9ECA6D8, 0x9ECA7E8, 0x9ECB180}
    if refs.keys() != slots | false_matches:
        raise ValueError("scan does not match the v1.2.0 tab fields")

    uses = []
    for addr, buf in data.items():
        for offset in range(0, len(buf) - 7, 8):
            at = addr + offset
            if at not in slots:
                continue
            slots.remove(at)
            ref = refs[at]
            old = struct.unpack_from("<Q", buf, offset)[0] - BASE
            if old != int(ref["old_rva"], 16):
                raise ValueError(f"stale pointer at {at:#x}")
            if ref["region"].endswith("-tail"):
                new = move(old, places)
                uses.append((new, 1, OWNER, f"pointer at {at:#x}"))
            else:
                new = game(old, version)
                if int(ref["new_rva"], 16) != GAME[old] or ref["status"] not in ("found-same", "found-data", "found-data-1ref"):
                    raise ValueError(f"unverified game target at {at:#x}")
            struct.pack_into("<Q", buf, offset, BASE + new)
    if slots:
        raise ValueError(f"unhandled tab pointer fields {sorted(slots)}")
    omit_world_labels(data)
    # The three retired features have no action. Leave their storage out
    # of the null-terminated list without renumbering live value slots.
    rows = struct.unpack("<24Q", data[OLD_LIST])
    if rows[-1] or len(set(rows[:-1])) != 23 or 0 in rows[:-1]:
        raise ValueError("unexpected settings row list")
    kept = [row for i, row in enumerate(rows[:-1]) if i not in (4, 21, 22)]
    data[OLD_LIST][:] = struct.pack("<20Q32x", *kept)

    defines = [(name, f"{move(int(value, 16), places):X}") for name, value in DEFINE.findall(source)]
    if len(defines) != 42:
        raise ValueError("expected the v1.2.0 title and value defines")
    data = {move(addr, places): buf for addr, buf in data.items()}
    left_out = set(re.findall(r"^#define NO_ROW_(\w+) 1\b", text, re.M))
    omit_fixed_field(data, pointers, version)
    defines += tabrows.extend(data, pointers, move(OLD_LIST, places), left_out, tabrows.TEXTS.get(version, {}))
    check_pointers(data, pointers)
    code = relocate_code(other, version)
    for at, name in ((TAB_LIST, "tab_list"), (tabrows.ROW_FIELD, "row_field")):
        code[at] = subprocess.run(["nasm", "-f", "bin", *game_addr.nasm(folder), "-o", "/dev/stdout", HERE.parent / f"asm/{name}.asm"],
                                  check=True, capture_output=True).stdout
    errors += [f"{name} is not {game(old, version):#x}" for name, old in NAMES.items()
               if not re.search(rf"^#define {name}\s+0x{game(old, version):X}u", text, re.M)]
    for addr, buf in [*data.items(), *code.items()]:
        if addr >= min(places.inert, 0xE800000):   # the sites are in the game
            uses.append((addr, len(buf), OWNER, f"record {addr:#x}"))
    for prefix, value in defines:
        uses.append((int(value, 16), 4, OWNER, prefix.strip()))
    uses.append((tabrows.COUNTER, 4, OWNER, "label lookup counter"))
    uses.append((tabrows.CONTEXT, 0xC0, OWNER, "row-add context"))
    spans = sorted((a, n, what) for a, n, _, what in uses if not what.startswith(("pointer", "#define OWNTOG_TITLE")))
    errors += [f"{b[2]} at {b[0]:#x} runs into {a[2]}" for a, b in zip(spans, spans[1:])
               if a[0] + a[1] > b[0] and {a[2], b[2]} != {"row-add context", f"record {tabrows.CONTEXT:#x}"}]
    errors.extend(check(reservations, uses))
    if errors:
        raise ValueError("\n".join(errors))

    absent = [f"{key} ({', '.join(out)})" for key, needs in tabrows.NEEDS.items() if key not in left_out
              and (out := [n for n in needs.split() if re.search(rf"\b{n}\[\] = LEFT_OUT;|^#define {n} 0\b", text, re.M)])]
    if absent and re.search(r"^#define GAME_READY\s+1\b", text, re.M):
        raise ValueError(f"{version} is ready, but rows of its tab have no code: {'; '.join(absent)}")
    return data, code, sorted(pointers), sorted(defines), absent, len(tabrows.NEEDS) - len(left_out)


def check_pointers(data, pointers):
    """Every listed word is an address, and every word that could be one is listed or a key of the label list."""
    count = struct.unpack_from("<Q", data[tabrows.LABELS])[0]
    keys = {tabrows.LABELS + 8 + 16 * i for i in range(count)}
    could_be = {addr + o for addr, buf in data.items() for o in range(0, len(buf) - 7, 8)
                if BASE <= struct.unpack_from("<Q", buf, o)[0] < BASE + 0xE840000}
    if not pointers <= could_be or could_be - pointers - keys:
        raise ValueError(f"tab pointers: {sorted(map(hex, pointers ^ (could_be - keys)))}")


def pointer_list(pointers):
    """The body of g_names_ptrs."""
    return "".join("  " + " ".join(f"{a:#x}," for a in pointers[i:i + 12]) + "\n" for i in range(0, len(pointers), 12))


def g_names(header):
    """Start and end of the group's body in the header."""
    start = header.index("g_names[] = {") + len("g_names[] = {")
    return start, header.index("};", start)


def verify(header, data, code, pointers, defines):
    start, stop = g_names(header)
    zero = {a: "00" * len(b) for a, b in data.items()}
    zero |= {a: "00" * len(b) for a, b in code.items() if a >= 0xE800000}
    zero |= {a: NAMELESS_PAGE.hex() for a, b in code.items() if not any(b)}
    want = {a: (len(b), zero.get(a), b.hex()) for a, b in (data | code).items()}
    # the original bytes of a site are the game's: test_game_build compares them with the file
    got = [(int(a, 16), (int(n), orig if int(a, 16) in zero else None, new)) for a, n, orig, new in LINE.findall(header[start:stop])]
    if len(got) != header[start:stop].count("{0x") or len(got) != len(want) or dict(got) != want:
        wrong = sorted({a for a, _ in set(got) ^ set(want.items())})
        raise SystemExit(f"tab: these lines are not what 1.2.0's tab and tabrows.py give: {', '.join(map(hex, wrong)) or 'one twice'}")
    listed = POINTERS.search(header)
    if not listed or listed[1] != pointer_list(pointers):
        raise SystemExit("tab: g_names_ptrs is not the list of the tab's pointers")
    if sorted(DEFINE.findall(header)) != defines:
        raise SystemExit("tab: the row defines are not what 1.2.0's tab and tabrows.py give")


TAB_NOTE = "LEONIDA tab data (tab 1, own rows): v1.2.0 port + 2.0.0 rows, written by src/port/layout.py --write"


def write(header, data, code, pointers, defines):
    """The header with its tab records, tab code, list of pointers and row defines replaced by the expected ones. The records go first in
    g_names: data before the code and sites that read it. The code lines have to be there, with the game's own bytes."""
    start, stop = g_names(header)
    note = f"  /* {TAB_NOTE} */"
    keep = []
    for line in header[start:stop].split("\n")[1:]:
        m = LINE.search(line)
        if m and int(m[1], 16) in code:
            new = code[int(m[1], 16)]
            old = m[3] if len(new) == int(m[2]) else "00" * len(new)   # our own code has got longer or shorter
            line = line.replace(m[0], f'{{{m[1]}, {len(new)}, "{old}", "{new.hex()}"}}')
        elif m or line == note:
            continue
        keep.append(line)
    records = [f'  {{{a:#x}, {len(b)}, "{"00" * len(b)}", "{b.hex()}"}},' for a, b in sorted(data.items(), key=lambda r: f"{r[0]:#x}")]
    out = header[:start] + "\n".join(["", note, *records, *keep]) + header[stop:]
    out = POINTERS.sub(f"static const uint32_t g_names_ptrs[] = {{\n{pointer_list(pointers)}}};\n", out)
    missing = []
    for prefix, value in defines:
        out, n = re.subn(rf"^{re.escape(prefix)}0x[0-9A-F]+u", f"{prefix}0x{value}u", out, flags=re.M)
        if not n:
            missing.append((prefix, value))
    if missing:
        last = list(DEFINE.finditer(out))[-1]
        eol = out.index("\n", last.end()) + 1
        out = out[:eol] + "".join(f"{p}0x{v}u\n" for p, v in missing) + out[eol:]
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("old_patches", type=Path)
    parser.add_argument("sites", type=Path)
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--verify", type=Path)
    output.add_argument("--write", type=Path)
    args = parser.parse_args()
    source = sys.stdin.read() if args.old_patches == Path("-") else args.old_patches.read_text(encoding="utf-8")
    path = (args.write or args.verify).resolve()
    data, code, pointers, defines, absent, rows = relocate(source, args.sites, path.parent)
    if args.write:
        path.write_text(write(path.read_text(encoding="utf-8"), data, code, pointers, defines), encoding="utf-8", newline="\n")
    verify(path.read_text(encoding="utf-8"), data, code, pointers, defines)
    if absent:
        print(f"{path.parent.name}: rows whose code is still missing: {'; '.join(absent)}")
    print(f"{path.parent.name} tab: {len(data)} records with {len(pointers)} pointers and {len(code)} code lines as built from v1.2.0, {rows} rows, "
          f"{len(defines)} defines")

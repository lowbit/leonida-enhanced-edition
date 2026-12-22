"""Check and relocate v1.2.0 LEONIDA tab data for 01.003.001, offline only.

Usage: python3 -B src/port/layout.py OLD_PATCHES_H SITES_CSV [--verify DATA_TAB_H | --write DATA_TAB_H | --emit]
Use - for OLD_PATCHES_H to read the source from git show v1.2.0:src/patches.h.
The expected tab data is the relocated v1.2.0 data with the 2.0.0 rows of
tabrows.py applied. --verify compares a header's tab records, row defines and
row list pointer with it; --write puts them into the header (all other lines
stay). --emit prints a copy of the v1.2.0 header with ONLY the tab's tail data
and row defines relocated, without the 2.0.0 rows. The game sites and
instructions still need separate work.
"""
import argparse
import csv
import hashlib
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from check_caves import check, load_map, zones
import tabrows

TARGET = HERE.parent / "game" / "01.003.001"
TARGET_ZONES = zones(TARGET)
BASE = 0x400000
OWNER = "Unlock hidden settings"
LINE = re.compile(r'\{(0x[\da-f]+),\s*(\d+),\s*"([\da-f]+)",\s*"([\da-f]+)"\}')
DEFINE = re.compile(r'^(#define (?:OWNTOG_(?:TITLE|VAL)_\d+|OWN_VAL_[A-F0-9]{8})\s+)0x([A-F0-9]+)u', re.M)
# Hash the 57 source records, not line numbers or the other features in 1.2.0's patches.h.
ORIGINAL = "0fc9b367a509044682f51cc785b0b0768d98ad52117f4306d305bfbd98b0ef1d"
# Only these game targets were checked for this build. A scan of a different
# build can have identical old RVAs and still resolve to unrelated globals.
GAME_TARGETS = {
    0x1A1C230: 0x14437D0,
    0xA0CCF00: 0xA0288E0, 0xA291370: 0xA1ED290,
    0xE556850: 0xE472F20,
    0xE5606C8: 0xE47CDC0, 0xE5606D8: 0xE47CDD0, 0xE5606E8: 0xE47CDE0,
    0xE5606F8: 0xE47CDF0, 0xE560708: 0xE47CE00, 0xE560718: 0xE47CE10,
    0xE75A7F0: 0xE676EF8, 0xE75A800: 0xE676F08,
    0xE799350: 0xE6B5A70, 0xE799358: 0xE6B5A78, 0xE79935C: 0xE6B5A7C,
    0xE799360: 0xE6B5A80, 0xE799380: 0xE6B5AA0, 0xE799384: 0xE6B5AA4,
    0xE79938C: 0xE6B5AAC, 0xE7C4668: 0xE6E0F28,
}


def move(rva):
    if 0x9EC8EC0 <= rva < 0x9ECC000:
        return 0xE804EC0 + rva - 0x9EC8EC0
    if 0xE7C5600 <= rva < 0xE7C56D0:
        return 0xE6E1F00 + rva - 0xE7C5600
    if 0xE7C6000 <= rva < 0xE7C8000:
        return rva - 0xE4000
    # The tab's code, in the eboot's text tail in 1.2.0, is in the own block, where no other mod writes.
    if 0x8F6954C <= rva < 0x8F6957D:
        return 0xE818940 + rva - 0x8F6954C
    if 0x8F6B880 <= rva < 0x8F6B992:
        return 0xE818800 + rva - 0x8F6B880
    if 0x8F692DC <= rva < 0x8F6C000:
        return rva - 0xA0000
    raise ValueError(f"unexpected tab address {rva:#x}")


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


def relocate(source, sites):
    """Return a partial header for comparison, without writing to either input."""
    reservations, errors = load_map(TARGET)
    before, sep, tail = source.partition("g_names[] = {")
    body, end, after = tail.partition("};")
    data = {}
    for match in LINE.finditer(body):
        addr, length, orig, value = match.groups()
        addr, length = int(addr, 16), int(length)
        if 0x9EC8EC0 <= addr < 0x9ECC000 or 0xE7C54E8 <= addr < 0xE7C8000:
            if addr in data or orig != "00" * length or len(value) != length * 2:
                raise ValueError(f"invalid v1.2.0 record at {addr:#x}")
            data[addr] = bytearray.fromhex(value)
    digest = hashlib.sha256()
    for addr, buf in sorted(data.items()):
        digest.update(struct.pack("<II", addr, len(buf)) + buf)
    if digest.hexdigest() != ORIGINAL:
        raise ValueError("expected the unmodified v1.2.0 tab data")

    refs = references(sites)
    slots = pointer_slots(data)
    false_matches = {0x9ECA428, 0x9ECA548, 0x9ECA6D8, 0x9ECA7E8, 0x9ECB180}
    if refs.keys() != slots | false_matches:
        raise ValueError("scan does not match the v1.2.0 tab fields")

    uses = []
    for addr, buf in data.items():
        uses.append((move(addr), len(buf), OWNER, f"record {addr:#x}"))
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
                new = move(old)
                uses.append((new, 1, OWNER, f"pointer at {at:#x}"))
            else:
                # The function returning 10, the two vtables and the settings globals.
                new = int(ref["new_rva"], 16)
                if new != GAME_TARGETS.get(old) or ref["status"] not in ("found-same", "found-data", "found-data-1ref"):
                    raise ValueError(f"unverified game target at {at:#x}")
            struct.pack_into("<Q", buf, offset, BASE + new)
    if slots:
        raise ValueError(f"unhandled tab pointer fields {sorted(slots)}")
    omit_world_labels(data)
    # The three retired features have no action. Leave their storage out
    # of the null-terminated list without renumbering live value slots.
    listing = data[0xE7C72C0]
    rows = struct.unpack("<24Q", listing)
    if rows[-1] or len(set(rows[:-1])) != 23 or 0 in rows[:-1]:
        raise ValueError("unexpected settings row list")
    kept = [row for i, row in enumerate(rows[:-1]) if i not in (4, 21, 22)]
    listing[:] = struct.pack("<20Q32x", *kept)

    def line(match):
        addr = int(match[1], 16)
        if addr not in data:
            return match[0]
        return f'{{{move(addr):#x}, {match[2]}, "{match[3]}", "{data[addr].hex()}"}}'

    def define(match):
        addr = move(int(match[2], 16))
        uses.append((addr, 4, OWNER, match[1].strip()))
        return f"{match[1]}0x{addr:X}u"

    after, count = DEFINE.subn(define, after)
    if count != 65:
        raise ValueError("expected the v1.2.0 title and value defines")
    emitted = before + sep + LINE.sub(line, body) + end + after
    data = {move(addr): buf for addr, buf in data.items()}
    added = tabrows.extend(data)
    uses = [u for u in uses if not u[3].startswith("record ")]
    for addr, buf in data.items():
        uses.append((addr, len(buf), OWNER, f"record {addr:#x}"))
    for prefix, value in added:
        uses.append((int(value, 16), 4, OWNER, prefix.strip()))
    errors.extend(check(reservations, uses))
    if errors:
        raise ValueError("\n".join(errors))
    records = sorted((f"{a:#x}", str(len(d)), "00" * len(d), d.hex()) for a, d in data.items())
    return emitted, records, sorted(DEFINE.findall(emitted) + added)


def in_tab(addr):
    return any(lo <= addr < hi for lo, hi in (TARGET_ZONES["bss"], (0xE804EC0, tabrows.TAB_END)))


def row_cave(header):
    body = header.partition("g_names[] = {")[2].partition("};")[0]
    found = [m for m in LINE.finditer(body) if int(m[1], 16) == tabrows.ROW_CAVE]
    if len(found) != 1:
        raise ValueError("expected one row-add cave line in g_names")
    return found[0]


def tab_data(header):
    body = header.partition("g_names[] = {")[2].partition("};")[0]
    records = [m.groups() for m in LINE.finditer(body) if in_tab(int(m[1], 16))]
    target = tabrows.row_list_target(bytes.fromhex(row_cave(header)[4]))
    return sorted(records), sorted(DEFINE.findall(header)), target


TAB_NOTE = "LEONIDA tab data (tab 1, own rows): v1.2.0 port + 2.0.0 rows, written by src/port/layout.py --write"


def write(header, records, defines):
    """The header with its g_names tab records, row defines and row-add cave replaced by the expected ones.
    The tab records go first in g_names, where the 1.2.0 port's first tab record was: data before the caves and
    hooks that read it."""
    start = header.index("g_names[] = {") + len("g_names[] = {")
    stop = header.index("};", start)
    body = header[start:stop]
    lines = body.split("\n")
    first = next(i for i, l in enumerate(lines) if (m := LINE.search(l)) and in_tab(int(m[1], 16)))
    keep = [l for l in lines if not ((m := LINE.search(l)) and in_tab(int(m[1], 16))) and "generated by runs/owntab" not in l
            and TAB_NOTE not in l]
    first = sum(1 for l in lines[:first] if l in keep)
    tab = [f"  /* {TAB_NOTE} */"]
    tab += [f'  {{{a}, {n}, "{o}", "{v}"}},' for a, n, o, v in records]
    body = "\n".join(keep[:first] + tab + keep[first:])
    cave = row_cave(header[:start] + body + header[stop:])
    old = cave[0]
    new = old.replace(cave[4], tabrows.row_cave_bytes(bytes.fromhex(cave[4])).hex())
    body = body.replace(old, new, 1)
    out = header[:start] + body + header[stop:]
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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("old_patches", type=Path)
    parser.add_argument("sites", type=Path)
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--emit", action="store_true")
    output.add_argument("--verify", type=Path)
    output.add_argument("--write", type=Path)
    args = parser.parse_args()
    source = sys.stdin.read() if args.old_patches == Path("-") else args.old_patches.read_text(encoding="utf-8")
    emitted, records, defines = relocate(source, args.sites)
    expected = (records, defines, tabrows.ROW_LIST)
    if args.write:
        text = args.write.read_text(encoding="utf-8")
        args.write.write_text(write(text, records, defines), encoding="utf-8", newline="\n")
        args.verify = args.write
    if args.verify:
        got = tab_data(args.verify.read_text(encoding="utf-8"))
        for what, a, b in zip(("tab records", "row defines", "row list pointer"), got, expected):
            if a != b:
                raise SystemExit(f"{args.verify}: {what} do not match the relocation plus the 2.0.0 rows")
    if args.emit:
        sys.stdout.buffer.write(emitted.encode("utf-8"))
    else:
        rows = 20 + len(tabrows.ROWS)
        print(f"01.003.001 tab data: 446 v1.2.0 source pointers checked, {len(records)} records, {rows} visible rows, "
              f"{len(defines)} defines, row list at {tabrows.ROW_LIST:#x}.")

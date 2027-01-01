"""Check the code lines the LEONIDA rows switch while the game runs, against the
executable of a version. Groups that version leaves out are skipped.

Usage: python3 -B src/port/check_live.py game/<version> EBOOT_ELF

The rows write them with the game's threads stopped (vipatch.c live_write, uw_tick, the colour filter hook), so a
thread can still be stopped at any instruction boundary inside the instructions a line touches. A line is live safe
when both hold:
  on (game bytes -> ours): the game's instructions it touches are one instruction, or our bytes keep exactly the
     same instruction boundaries (an immediate, a displacement, a rel32, a jcc into another jcc);
  off (ours -> game bytes): every boundary inside our bytes that a thread can reach (by falling through, none after
     an unconditional jmp or ret, or by a branch in our bytes) is also a boundary of the game's bytes.
The same holds for the sites cave_guard.h takes out when another mod writes over the text tail: every line of any
group that jumps or calls into it.
Lines whose original bytes are all zero are caves: written before anything jumps there, never put back live. Every
branch out of a cave into a site must land on an instruction start of both the game's bytes and ours (a thread still
in a cave when its site goes back returns into the game's bytes).
Needs objdump (binutils, in the build image).
"""
import re
import struct
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

SRC = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SRC))
from check_asm import body, headers
from check_caves import zones

ROW = re.compile(r'\{(0x[\da-f]+),\s*(\d+),\s*"([\da-f]+)",\s*"([\da-f]+)"\}')
# Every group a LEONIDA row switches while the game runs (TOG and the live OROWS in vipatch.c, uw_tick's Ultrawide
# lines, the colour filter's hook) with the line indexes the row writes (None: all). gV: the FOV caves return into the
# Ultrawide site uw_tick switches, and line 5 is that site in FOV's form (uw_tick moves its rel32).
LIVE = {
    "g3": None, "g3_xml": None, "gD": None, "g4": None, "gL": None, "gMB": None, "gNB": None, "gHH": None, "gYT": None, "gFP": None, "gCS": None,
    "gGY": None, "gRPV": None, "gAR": None, "gSS": None, "gFC": None, "gPRN": None, "gSI": None, "gRL": None, "gPH": None, "gCD": None, "gMK": None, "gSN": None, "gCFS": None, "gCAL": None, "gCAK": None, "gW21": None,
    "gV": [0, 1, 5], "gGD": None, "gEXD": None, "gDM": None, "gNC": None, "gNP": None, "gPF": None, "gPA": None, "gWR": None, "gLH": None, "gSE": None, "gMM": None, "gMR": None,
    "gBG": None, "gBP": None, "gRP": None, "gSTK": None,
}

def to_tail(rva, new, tail):
    """cave_guard.h site_to_tail"""
    return (len(new) >= 5 and new[0] in (0xE8, 0xE9) and not tail[0] <= rva < tail[1]
            and tail[0] <= rva + 5 + struct.unpack_from("<i", new, 1)[0] < tail[1])


def groups(header, tail):
    """LIVE plus the guard's sites (the caves of such a group come along for the check of their way back)."""
    out = {g: (i, True) for g, i in LIVE.items() if body(header, g) is not None}
    for m in re.finditer(r"struct pline (\w+)\[\] = \{(.*?)\n\};", header, re.S):
        rows = ROW.findall(m[2])
        sites = [i for i, r in enumerate(rows) if to_tail(int(r[0], 16), bytes.fromhex(r[3]), tail)]
        if m[1] not in LIVE and sites:
            out[m[1]] = (sites + [i for i, r in enumerate(rows) if set(r[2]) == {"0"}], False)
    return out


def segments(elf):
    phoff, = struct.unpack_from("<Q", elf, 0x20)
    phnum, = struct.unpack_from("<H", elf, 0x38)
    out = []
    for i in range(phnum):
        kind, _, off, vaddr, _, filesz, _, _ = struct.unpack_from("<IIQQQQQQ", elf, phoff + 56 * i)
        if kind == 1:
            out.append((vaddr, off, filesz))
    return out


def read(elf, segs, rva, n):
    for vaddr, off, size in segs:
        if vaddr <= rva and rva + n <= vaddr + size:
            return elf[off + rva - vaddr:off + rva - vaddr + n]
    raise SystemExit(f"live: {rva:#x} is not in the executable")


def decode(tmp, code, vma):
    """[(address, length, mnemonic, direct branch target or None)] by objdump."""
    path = Path(tmp) / "code.bin"
    path.write_bytes(code)
    out = subprocess.run(["objdump", "-D", "-z", "-b", "binary", "-m", "i386:x86-64", "-w", f"--adjust-vma={vma:#x}",
                          str(path)], check=True, capture_output=True, text=True).stdout
    insns = []
    for line in out.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\t((?:[0-9a-f]{2} )+)\s*\t?(\S*)\s*(\S*)", line)
        if m:
            target = int(m[4], 16) if m[3].startswith(("j", "call")) and re.fullmatch(r"0x[0-9a-f]+", m[4]) else None
            insns.append((int(m[1], 16), len(m[2].split()), m[3], target))
    return insns


def clean(insns, start, end):
    """No (bad) or .byte inside [start, end): objdump decoded every byte as an instruction."""
    return not any(start <= a < end and (mnem == "(bad)" or mnem.startswith(".byte")) for a, _, mnem, _ in insns)


def boundaries(insns, start, end):
    return {a - start for a, _, _, _ in insns if start <= a < end} | {end - start}


def containing(tmp, elf, segs, rva, n):
    """Start and end of the game's instructions under [rva, rva + n). Three decodes from different points before the
    line must agree (x86 decoding falls into step after a few instructions)."""
    found = set()
    for back in (96, 64, 48):
        insns = decode(tmp, read(elf, segs, rva - back, back + n + 32), rva - back)
        start = max(a for a, _, _, _ in insns if a <= rva)
        end = min(a + k for a, k, _, _ in insns if a + k >= rva + n)
        if not clean(insns, start, end):
            raise SystemExit(f"live: the game's bytes at {rva:#x} do not decode")
        found.add((start, end, frozenset(a for a, _, _, _ in insns if start <= a < end)))
    if len(found) != 1:
        raise SystemExit(f"live: the instructions at {rva:#x} decode differently from different starting points")
    start, end, _ = found.pop()
    return start, end


def check(folder, elf_path):
    elf = Path(elf_path).read_bytes()
    segs = segments(elf)
    header = headers(folder)
    bad, sites, caves = [], [], []
    with TemporaryDirectory() as tmp:
        for group, (indexes, on_live) in groups(header, zones(folder)["text"]).items():
            lines = body(header, group)
            rows = ROW.findall(lines)
            if len(rows) != lines.count("{0x"):
                raise SystemExit(f"live: {group}: a line is not in the {{0x.., n, \"orig\", \"new\"}} form")
            for i, (addr, length, orig, new) in enumerate(rows):
                if indexes is not None and i not in indexes:
                    continue
                rva, n = int(addr, 16), int(length)
                if set(orig) == {"0"}:
                    caves.append((f"{group}[{i}]", rva, bytes.fromhex(new)))
                    continue
                if read(elf, segs, rva, n).hex() != orig:
                    bad.append(f"{group}[{i}] {rva:#x}: original bytes differ from the executable")
                    continue
                start, end = containing(tmp, elf, segs, rva, n)
                game = read(elf, segs, start, end - start)
                ours = game[:rva - start] + bytes.fromhex(new) + game[rva - start + n:]
                g = decode(tmp, game, start)
                o = decode(tmp, ours, start)
                if not clean(o, start, end) or sum(k for a, k, _, _ in o if a < end) != end - start:
                    bad.append(f"{group}[{i}] {rva:#x}: our bytes do not decode to whole instructions ending where the "
                               f"game's do")
                    continue
                gb, ob = boundaries(g, start, end), boundaries(o, start, end)
                sites.append((start, end, gb & ob))
                inner = gb - {0, end - start}
                if on_live and inner and gb != ob:
                    bad.append(f"{group}[{i}] {rva:#x}: on: the line covers {len(inner) + 1} game instructions and "
                               f"changes their boundaries {sorted(gb)} -> {sorted(ob)}")
                reach, live = set(), True
                for a, k, mnem, target in o:
                    if live and a > start:
                        reach.add(a - start)
                    if target is not None and start < target < end:
                        reach.add(target - start)
                    if mnem.startswith("jmp") or mnem.startswith("ret"):
                        live = False
                if not reach <= gb:
                    bad.append(f"{group}[{i}] {rva:#x}: off: a thread can stop at {sorted(reach - gb)} inside our "
                               f"bytes, not a game instruction start {sorted(gb)}")
        for name, rva, code in caves:
            for a, k, mnem, target in decode(tmp, code, rva):
                for start, end, both in sites:
                    if target is not None and start < target < end and target - start not in both:
                        bad.append(f"{name}: {a:#x} {mnem} goes to {target:#x}, inside the site {start:#x}..{end:#x} "
                                   f"but not on an instruction start of both the game's bytes and ours")
    for line in bad:
        print("live:", line, file=sys.stderr)
    print(f"live {Path(folder).name}: {len(sites)} site lines and {len(caves)} caves the rows switch while the game runs checked, "
          f"{len(bad)} problem(s)", file=sys.stderr if bad else sys.stdout)
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    sys.exit(check(sys.argv[1], sys.argv[2]))

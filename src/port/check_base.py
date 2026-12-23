"""Nothing Leonida writes may depend on where the console loads the game (from firmware 14.00 on that differs at each start).

  python3 port/check_base.py [game/<version> ...]

* The words in g_names_ptrs, and no others, hold addresses: tab_base.h moves these along. Any other 8-byte word of the tab
  or of another patch line that could be an address is refused, unless it is a key of the tab's label list.
  At places that are not a multiple of 8 a word is refused when it leads to our own places or to one the tab uses.
* Code holds distances only: every number in it that could be an address is refused, unless KNOWN says what it is. That
  includes the code the payload writes itself and what make built from radioinject/.
* In the shared C code only tab_base.h reads a line's new bytes and knows the place the tab's tables are written for.

Needs objdump (binutils, in the build image). layout.py makes g_names_ptrs from the tab's structure."""
import re
import struct
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

SRC = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(SRC), str(SRC / "port")]
import game_addr
import tabrows
from check_asm import ROW, headers
from check_caves import COMMENT, LITERAL, OWN, games, src_files

BASE = tabrows.BASE
SMALLEST = 0x100000              # below it only the addresses with a name are looked for
# Numbers in the code that could be addresses by their size, and are none.
KNOWN = {
    0x050E5FA4: "the name of a loading screen state (Skip Intro Logos)",
    0x011CFBC6: "a season's name", 0x01612DBB: "a story flag's name", 0x02580000: "600 frames in the upper half (season.asm)",
    0x00572BD4: "the hash of a name (fov_fp.asm)",
    0x05E47CA6: "undress.c's list of names, read as code", 0x0DBA8E88: "the same list, across two names",
    0x098967FF: "0.1 s in ticks of the processor's clock (baggie/real.h HOLD_TICKS)",
}
GROUP = re.compile(r"struct pline (\w+)\[\] = \{(.*?)\n\};", re.S)
HEX = re.compile(r'\b(\w+_HEX)(?:\[\] =)? "([0-9a-f]+)"')
BYTES = re.compile(r"uint8_t (\w+)\[\d*\] = \{([^}]*)\}")
INSN = re.compile(r"\s*([0-9a-f]+):\t(?:[0-9a-f]{2} )+\s*\t?(.*)")
BRANCH = re.compile(r"(?:[\w.]+ )*(?:j\w+|call|loop\w*|xbegin)\s+0x[0-9a-f]+$")
NUMBER = re.compile(r"0x[0-9a-f]+")


def could_be(value):
    """An address in the game or the own block, as the console has it at BASE or counted from the eboot's start."""
    return SMALLEST <= value < BASE + OWN[1]


def is_base(value):
    """BASE itself, added or taken away. Its bits look like a mask."""
    return value in (BASE, (1 << 64) - BASE, (1 << 32) - BASE)


def numbers(tmp, code, at):
    """(address, instruction, number) of everything in the code that is not a distance."""
    path = Path(tmp) / "code.bin"
    path.write_bytes(code)
    out = subprocess.run(["objdump", "-D", "-z", "-w", "-M", "intel", "-b", "binary", "-m", "i386:x86-64",
                          f"--adjust-vma={at:#x}", str(path)], check=True, capture_output=True, text=True).stdout
    for line in out.splitlines():
        m = INSN.match(line)
        if m:
            text = m[2].split("#")[0].strip()
            if not BRANCH.match(text):
                for n in NUMBER.findall(re.sub(r"\[rip[^]]*\]", "", text)):
                    yield int(m[1], 16), text, int(n, 16)


def joined(rows):
    """Lines that follow each other are one piece: an instruction can go across."""
    out = []
    for at, data in sorted(rows):
        if out and out[-1][0] + len(out[-1][1]) == at:
            out[-1][1].extend(data)
        else:
            out.append((at, bytearray(data)))
    return out


def label_keys(tab):
    count = struct.unpack_from("<Q", tab[tabrows.LABELS])[0]
    return {tabrows.LABELS + 8 + 16 * i for i in range(count)}


def check(folder):
    text, names = headers(folder), game_addr.addresses(folder)
    groups = {g: [(int(a, 16), bytes.fromhex(new)) for a, _, new in ROW.findall(lines)] for g, lines in GROUP.findall(text)}
    listed = [int(a, 16) for a in NUMBER.findall(game_addr.POINTERS.search(text)[1])]
    pointers, tab, errs, moved = set(listed), dict(groups["g_names"]), [], 0
    if listed != sorted(pointers):
        errs.append("g_names_ptrs is not sorted, or names a word twice")
    keys = label_keys(tab)
    tables = {at for at, data in tab.items() if at >= names["BSS_TAIL_LO"] and not 0xE818000 <= at < 0xE819000}   # 0xE818xxx: its code
    targets = {struct.unpack_from("<Q", data, p - at)[0] - BASE for at, data in tab.items() for p in pointers if at <= p <= at + len(data) - 8}
    code = []
    for group, rows in groups.items():
        for at, data in joined(rows):
            for o in range(len(data) - 7):
                to = struct.unpack_from("<Q", data, o)[0] - BASE
                if (at + o) % 8 and (names["BSS_TAIL_LO"] <= to < names["BSS_TAIL_HI"] or OWN[0] <= to < OWN[1] or to in targets
                                     or group == "g_names" and (at + o) % 4 == 0 and at in tables and 0 <= to < OWN[1]):
                    errs.append(f"{group}: {at + o:#x} holds {to + BASE:#x}: an address at a place that is not a multiple of 8")
        for at, data in rows:
            for o in range(-at % 8, len(data) - 7, 8) if at >= names["TEXT_TAIL_HI"] else ():   # data and our own block
                value, = struct.unpack_from("<Q", data, o)
                if at + o in pointers:
                    moved += 1
                    if group != "g_names" or not BASE <= value < BASE + OWN[1]:
                        errs.append(f"{group}: {at + o:#x} is in g_names_ptrs, but {value:#x} is no address")
                elif BASE <= value < BASE + OWN[1] and at + o not in keys:
                    errs.append(f"{group}: {at + o:#x} holds {value:#x}: an address that is not in g_names_ptrs")
        code += [(group, at, data) for at, data in joined(r for r in rows if group != "g_names" or r[0] not in tables)]
    if moved != len(listed):
        errs.append(f"g_names_ptrs names {len(listed) - moved} places that are in no patch line")
    built = SRC / "obj" / Path(folder).name
    more = text + "\n".join((built / f).read_text(encoding="utf-8") for f in ("ri_cave.h", "ri_iconhook.h") if (built / f).exists())
    code += [(name, 0, bytes.fromhex(h)) for name, h in HEX.findall(more)]
    code += [(name, 0, bytes(int(b, 16) for b in re.findall(r"0x[\da-fA-F]+", h))) for name, h in BYTES.findall(text)]
    small = {v for v in names.values() if game_addr.ADDRESS <= v < SMALLEST}
    with TemporaryDirectory() as tmp:
        for name, at, data in code:
            for where, insn, n in numbers(tmp, data, at):
                run = "0" not in f"{n:b}".rstrip("0")        # a mask or a size
                if is_base(n) or not run and n not in KNOWN and (could_be(n) or n in small):
                    errs.append(f"{name}: {where:#x}: {insn}: {n:#x} could be an address. Code may hold distances only")
    print(f"base {Path(folder).name}: {moved} pointers in the tab's tables, {len(code)} pieces of code without an address, {len(errs)} problem(s)",
          file=sys.stderr if errs else sys.stdout)
    return errs


def shared():
    """The shared C code: one place that knows TAB_BASE and reads new_, and no address as the console has it."""
    errs = []
    for path in map(Path, src_files()):
        if path.name == "tab_base.h" or path.suffix not in (".c", ".h"):
            continue
        text = COMMENT[""].sub(lambda m: "\n" * m[0].count("\n") + " ", path.read_text(encoding="utf-8"))
        for n, line in enumerate(text.split("\n"), 1):
            if re.search(r"(?:\.|->)new_\b", line):
                errs.append(f"{path.name}:{n}: read a line's new bytes with line_new (tab_base.h)")
            for literal in LITERAL.findall(line):
                a = int(literal, 0)
                if a == BASE or OWN[1] <= a < BASE + OWN[1] and len(literal) != 10:   # all 8 digits: a hash
                    errs.append(f"{path.name}:{n}: {literal}: the game is not at the same place on every console")
    return errs


if __name__ == "__main__":
    problems = shared()
    for f in [Path(a) for a in sys.argv[1:]] or games():
        problems += check(f)
    for p in problems:
        print("base:", p, file=sys.stderr)
    sys.exit(1 if problems else 0)

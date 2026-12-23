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
COMMENT = re.compile(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*', re.S)   # a string, kept, or a comment
DIRECTIVE = re.compile(r"^[ \t]*#(?:\\\n|[^\n])*", re.M)
ENUM = re.compile(r"\benum\b[^{;]*\{([^}]*)\}")
GROUP = re.compile(r"\bstruct\s+pline\s+(\w+)\s*\[\w*\]\s*=\s*(?:LEFT_OUT\b|\{(.*?)\}\s*;)", re.S)
LINE = re.compile(r"\{\s*(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\s*,\s*(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\s*,\s*\"")
TIDY_LINE = re.compile(r'\{0x[0-9a-f]+,\s*\d+,\s*"[0-9a-f]+",\s*"[0-9a-f]+"\}')   # as check_asm, check_live and layout read it
WINDOWS = re.compile(r"\bstruct\s+game_window\s+\w+\s*\[\w*\]\s*=\s*\{(.*?)\}\s*;", re.S)
WINDOW = re.compile(r"\{\s*(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\s*,\s*\{[^}]*\}\s*\}")
BYTES = re.compile(r"\buint8_t\s+\w+\s*\[\w*\]\s*=\s*\{([^}]*)\}")
POINTERS = re.compile(r"\bstatic const uint32_t g_names_ptrs\[\] = \{((?:\s*0x[0-9a-f]+,)+)\s*\};")   # check_base.py reads it
LITERAL = re.compile(r"(?<![\w.])\d[\w.]*")
NUMBER = re.compile(r"(?:0[xX][0-9A-Fa-f]+|\d+)")
SAME = "same in every version"
OWN = range(0xE800000, 0xE840000)   # the own memory block: ours, the same place in every version
HERE = Path(__file__).resolve().parent
ADDRESS = 0x1000                    # from here on a number is an address of the game


def addresses(folder):
    out = {}
    for path in sorted(Path(folder).glob("*.h")):
        for name, value in DEFINE.findall(path.read_text(encoding="utf-8")):
            if name in out:
                raise SystemExit(f"{path}: {name} is defined twice")
            out[name] = int(value, 16)
    return out


def blank(text):
    return re.sub(r"[^\n]", " ", text)


def plain(text):
    """A bare number, also in brackets or with a suffix; None = something else."""
    bare = text.strip("() \t\n").rstrip("uUlL")
    return int(bare, 0) if NUMBER.fullmatch(bare) else None


class Header:
    """One header of a version's folder: what is taken out of `code` has been read, comments are gone, line breaks stay."""
    def __init__(self, path):
        text = Path(path).read_text(encoding="utf-8")
        self.same = {n for n, line in enumerate(text.splitlines(), 1) if SAME in line}
        self.code = COMMENT.sub(lambda m: m[0] if m[0][0] == '"' else blank(m[0]), text)

    def take(self, pattern):
        found = list(pattern.finditer(self.code))
        self.code = pattern.sub(lambda m: blank(m[0]), self.code)
        return found

    def line(self, at):
        return self.code.count("\n", 0, at) + 1


def groups(header, errs=None, label=""):
    """(name, [(line number, rva, length)]) of every patch group, no lines = LEFT_OUT."""
    for m in header.take(GROUP):
        lines = [(header.line(m.start(2) + x.start(1)), int(x[1], 0), int(x[2], 0)) for x in LINE.finditer(m[2] or "")]
        if errs is not None and m[2] is not None:
            where = f"{label}:{header.line(m.start())}: {m[1]}"
            if not len(lines) == len(TIDY_LINE.findall(m[2])) == re.sub(r'"[^"\n]*"', "", m[2]).count("{") > 0:
                errs.append(f"{where}: write every line as {{0x<rva>, <length>, \"<original>\", \"<new>\"}}, small hex digits, no suffix")
            if len(lines) == left_out_lines():
                errs.append(f"{where}: {len(lines)} lines are what LEFT_OUT has: change its length in pline.h")
        yield m[1], lines


def left_out_lines():
    return re.search(r"^#define LEFT_OUT (.*(?:\\\n.*)*)", (HERE / "pline.h").read_text(encoding="utf-8"), re.M)[1].count("NO_LINE")


def numbers(folder, errs):
    """(where, name, value) for every number a version's folder gives: #define, enum, the RVA of a patch line or a code
    window. Numbers marked as the same in every version are left out. A number written in any other way goes to errs."""
    for path in sorted(Path(folder).glob("*.h")):
        label, header = f"{Path(folder).name}/{path.name}", Header(path)
        found = []   # (line number, name, value)
        for m in header.take(DIRECTIVE):
            n, code = header.line(m.start()), m[0].replace("\\\n", " ")
            where = f"{label}:{n}"
            if re.match(r"\s*#\s*define\s+\w+\(", code):
                errs.append(f"{where}: no macros with arguments here")
            d = ANY_DEFINE.match(code)
            if not d or n in header.same:
                continue
            name, text = d[1], d[2].strip()
            if text.startswith('"') or name == "GAME_CORE":
                continue
            if name.startswith(("HAS_", "NO_ROW_")) or name == "GAME_READY":
                if text not in ("0", "1"):
                    errs.append(f"{where}: {name} is 0 or 1")
                continue
            value = plain(text)
            if value is None:
                errs.append(f"{where}: {name}: write the number itself, not {text}")
                continue
            if value >= ADDRESS and not re.fullmatch(r"0x[0-9A-Fa-f]+u", text):
                errs.append(f"{where}: {name}: write an address as {value:#x}u, or the assembly and the checks do not see it")
            found.append((n, name, value))
        for m in header.take(ENUM):
            at = m.start(1)
            for entry in m[1].split(","):
                name, _, text = map(str.strip, entry.partition("="))
                n = header.line(at + len(entry) - len(entry.lstrip()))
                at += len(entry) + 1
                if not name:
                    continue
                value = plain(text)
                if value is None:
                    errs.append(f"{label}:{n}: {name}: give it its own plain number")
                else:
                    found.append((n, name, value))
        for name, lines in groups(header, errs, label):
            found += [(n, None, rva) for n, rva, _ in lines]
        for m in header.take(WINDOWS):
            rows = list(WINDOW.finditer(m[1]))
            if len(rows) * 2 != m[1].count("{"):
                errs.append(f"{label}:{header.line(m.start())}: a code window is {{rva, {{16 bytes}}}}")
            found += [(header.line(m.start(1) + w.start(1)), None, int(w[1], 0)) for w in rows]
        for m in header.take(BYTES):
            if any((plain(b) or 0) > 0xFF or b.strip() and plain(b) is None for b in m[1].split(",")):
                errs.append(f"{label}:{header.line(m.start())}: only bytes in a byte array")
        header.take(POINTERS)
        header.take(re.compile(r'"[^"\n]*"'))
        for m in header.take(LITERAL):
            errs.append(f"{label}:{header.line(m.start())}: {m[0]}: a number here is a #define, a value in an enum or a patch line")
        for n, name, value in found:
            if n not in header.same:
                yield f"{label}:{n}", name, value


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
            if re.search(r"^#define HAS_\w+ 1\b", text, re.M) and not any(lines for _, lines in groups(Header(path))):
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

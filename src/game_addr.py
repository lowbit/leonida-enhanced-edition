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


def addresses(folder):
    out = {}
    for path in sorted(Path(folder).glob("*.h")):
        for name, value in DEFINE.findall(path.read_text(encoding="utf-8")):
            if name in out:
                raise SystemExit(f"{path}: {name} is defined twice")
            out[name] = int(value, 16)
    return out


def nasm(folder):
    return [f"-D{name}={value:#x}" for name, value in addresses(folder).items()]


def ld(folder):
    return [f"--defsym={name}={value:#x}" for name, value in addresses(folder).items()]


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[2] not in ("--nasm", "--ld"):
        raise SystemExit(__doc__)
    print(" ".join((nasm if sys.argv[2] == "--nasm" else ld)(sys.argv[1])))

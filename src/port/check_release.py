#!/usr/bin/env python3
"""Do the versions this build is ready for (GAME_READY 1 in game/<version>/build.h) and the ones the README and the Payload
Manager text (.github/scripts/pldmgr_catalog.py) promise agree?
Run by the release workflow before it builds: a version switched on for a test build and forgotten, or a finished one left
switched off, stops the release. Not part of make: a test build may well differ from the README."""
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SRC.parent / ".github/scripts"))
from pldmgr_catalog import description  # noqa: E402

VERSION = re.compile(r"\b\d\d\.\d{3}\.\d{3}\b")


def main():
    ready = {f.parent.name for f in SRC.glob("game/*/build.h") if re.search(r"^#define GAME_READY +1\b", f.read_text(encoding="utf-8"), re.M)}
    line = re.search(r"^\*\*For GTA VI[^*]*\*\*", (SRC.parent / "README.md").read_text(encoding="utf-8"), re.M)
    if not line:
        return "README.md: the sentence **For GTA VI version ... only.** is gone"
    told = set(VERSION.findall(line[0]))
    tag = "v" + re.search(r'^#define VERSION +"(.*)"', (SRC / "leonida.h").read_text(encoding="utf-8"), re.M)[1]
    catalog = set(VERSION.findall(description(tag)))
    print("ready:", *sorted(ready), "| README:", *sorted(told), "| Payload Manager:", *sorted(catalog))
    return None if ready and ready == told == catalog else "GAME_READY, the README's first sentence and the Payload Manager text name different versions"


if __name__ == "__main__":
    sys.exit(main())

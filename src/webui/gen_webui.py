#!/usr/bin/env python3
"""Generate src/webui_gen.h (gzipped settings web UI) from README.md.

Usage: python3 gen_webui.py <README.md> <index.html template> <out webui_gen.h>

The README is the single source of truth: the keys come from the ```ini block
after "Default `settings.txt`", descriptions from the Features table and the
info panel from "## Known limits". A new mod documented there shows up in the
UI without touching this script.
"""
import base64
import gzip
import os
import json
import re
import sys

WARN_CUES = ("Use one", "not both", "needs", "Needs", "only", "Only", "must",
             "Not yet", "Partly", "crash", "CE-", "Does nothing", "not tried",
             "left out", "disabled when")

# A setting is "live" (may be changed while GTA VI runs) only when its README
# description or tested text says so. Conservative: no cue = not live.
LIVE_RE = re.compile(r"\b(switch(ed)?|chang(e|ed|es)|toggl(e|ed))\s+live\b|"
                     r"\blive in the LEONIDA tab\b|\bwhile (playing|the game runs)\b", re.I)
# Explicit overrides where the README wording is ambiguous or shared by a row
# covering several keys. key -> True/False.
#  - "No ..." picture options: the row says "most can be switched live"; all of
#    them are LEONIDA tab rows, so they are treated as live (the server still
#    re-applies them at the next start).
#  - "Unlock hidden settings" mentions the LEONIDA tab but only installs it at
#    game start, so it is not live.
#  - "120 Hz" must be on before GTA starts.
#  - "FOV": the patch goes in at game start, so it is not live.
LIVE_OVERRIDES = {
    "Unlock hidden settings": False,
    "120 Hz": False,
    "FOV": False,
}

# The web page is for mods that must be set BEFORE GTA VI starts. Patches that have their own
# ON/OFF row in the game (Settings > LEONIDA, the TOG[] table in src/vipatch.c) are switched
# there and are left out of the page, its metadata and the server's list completely
# (src/tests/test_gen_webui.py checks this set against TOG[]).
IN_GAME = (
    "No Vignette", "No Dark Edges", "No depth of field", "No lens flare", "No Motion Blur",
    "No Bloom", "No Camera Shake", "Gyro aim", "Skip intro logos",
)

CATEGORIES = (
    ("Performance", ("fps", "hz", "1080p", "720p", "ps5 preset", "ps5 pro", "pssr")),
    ("Camera", ("first person", "freecam", "gyro", "fov", "ultrawide")),
    ("Picture", ("no ", "color filter")),
    ("Gameplay", ("weather", "rain", "close game", "vibration", "criminal",
                  "recording", "steering", "store", "skip intro", "unlock")),
    ("Audio", ("radio",)),
)
CATEGORY_ORDER = [c for c, _ in CATEGORIES] + ["Other"]
STOP = {"on", "with", "the", "and", "off", "for", "fix"}


class GenError(Exception):
    pass


def strip_md(text):
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = text.replace("`", "").replace("**", "")
    text = re.sub(r"\(\s*\)", "", text)
    return re.sub(r"\s+", " ", text).strip()


def parse_ini(md):
    m = re.search(r"Default `?settings\.txt`?:?\s*\n+```ini\n(.*?)\n```", md, re.S)
    if not m:
        m = re.search(r"```ini\n(.*?)\n```", md, re.S)
    if not m:
        raise GenError("Default settings.txt ```ini block not found")
    keys = []
    for line in m.group(1).splitlines():
        line = line.strip()
        if not line or line.startswith(("#", ";")) or "=" not in line:
            continue
        k, v = line.split("=", 1)
        keys.append((k.strip(), 1 if v.strip() == "1" else 0))
    if not keys:
        raise GenError("ini block is empty")
    return keys


def parse_table(md):
    lines = md.splitlines()
    for i, line in enumerate(lines):
        cells = [c.strip().lower() for c in line.strip().strip("|").split("|")]
        if line.lstrip().startswith("|") and cells[:1] == ["feature"] and len(cells) >= 4:
            rows = []
            for row in lines[i + 2:]:
                if not row.lstrip().startswith("|"):
                    break
                c = [x.strip() for x in row.strip().strip("|").split("|")]
                c += [""] * (4 - len(c))
                rows.append({"feature": c[0], "key": c[1], "desc": c[2],
                             "tested": c[3]})
            if rows:
                return rows
    raise GenError("Features table (| Feature | Key (default) | ...) not found")


def parse_limits(md):
    m = re.search(r"^## Known limits\s*\n(.*?)(?=^## |\Z)", md, re.S | re.M)
    if not m:
        return []
    items, cur = [], None
    for line in m.group(1).splitlines():
        if line.startswith("- "):
            cur = [line[2:]]
            items.append(cur)
        elif cur is not None and line.strip():
            cur.append(line.strip())
    return [strip_md(" ".join(i)) for i in items]


def tokens(s):
    return {t for t in re.findall(r"[a-z0-9:]+", s.lower()) if len(t) > 1 and t not in STOP}


def match_rows(keys, rows):
    """Map key -> row index. Exact backtick key, then name parts, then token overlap."""
    found = {}
    names = [k for k, _ in keys]
    for idx, r in enumerate(rows):
        for bk in re.findall(r"`([^`]+)`", r["key"]):
            if bk in names and bk not in found:
                found[bk] = idx
    for idx, r in enumerate(rows):
        feat = re.sub(r"\(.*?\)", "", r["feature"]).strip()
        parts = [p.strip() for p in re.split(r" / |,", feat) if p.strip()]
        for k in names:
            if k in found:
                continue
            kl = k.lower()
            if kl == feat.lower() or any(kl == p.lower() for p in parts):
                found[k] = idx
    for idx, r in enumerate(rows):
        fl = r["feature"].lower()
        for k in names:
            if k not in found and re.search(r"(^|[^a-z0-9])" + re.escape(k.lower()) + r"($|[^a-z0-9])", fl):
                found[k] = idx
    for k in names:
        if k in found:
            continue
        kt = tokens(k)
        best, score = None, 1
        for idx, r in enumerate(rows):
            s = len(kt & tokens(r["feature"]))
            if s > score:
                best, score = idx, s
        if best is not None:
            found[k] = best
    return found


def warnings_of(*texts):
    out = []
    for t in texts:
        for sent in re.split(r"(?<=[.!?])\s+", t):
            sent = sent.strip()
            if sent and any(c in sent for c in WARN_CUES) and sent not in out:
                out.append(sent)
    return out


def is_live(key, *texts):
    if key in LIVE_OVERRIDES:
        return LIVE_OVERRIDES[key]
    return any(LIVE_RE.search(t or "") for t in texts)


RISK_CUES = ("crash", "CE-", "Use one", "not both")


def tested_level(tested, risk):
    """Stripe level of a card: always one of ok / partly / untested / risk."""
    if risk:
        return "risk"
    t = tested.strip().lower()
    if t.startswith("yes"):
        return "ok"
    if t.startswith("partly"):
        return "partly"
    return "untested"


def category_of(key, feature):
    s = (key + " " + feature).lower()
    for cat, cues in CATEGORIES:
        for cue in cues:
            if cue == "no ":
                if key.lower().startswith("no ") and "criminal" not in s:
                    return cat
            elif cue in s:
                return cat
    return "Other"


def build_meta(md):
    keys = parse_ini(md)
    rows = parse_table(md)
    found = match_rows(keys, rows)
    settings = []
    in_game = {k.lower() for k in IN_GAME}
    for key, default in keys:
        if key.lower() in in_game:
            continue
        r = rows[found[key]] if key in found else None
        desc = strip_md(r["desc"]) if r else ""
        tested = strip_md(r["tested"]) if r else ""
        feature = strip_md(r["feature"]) if r else ""
        settings.append({
            "key": key, "default": default, "title": key, "feature": feature,
            "description": desc, "tested": tested,
            "warnings": warnings_of(desc, tested),
            "category": category_of(key, feature) if r else "Other",
            "live": is_live(key, desc, tested),
        })
        settings[-1]["risk"] = any(c in w for w in settings[-1]["warnings"] for c in RISK_CUES)
        settings[-1]["level"] = tested_level(tested, settings[-1]["risk"])
    return {"categories": CATEGORY_ORDER, "settings": settings,
            "limits": parse_limits(md)}


ICON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "images", "icon-pm.png")


def favicon_uri(path=ICON):
    """The author's logo (images/icon-pm.png, 128x128) as a data URI, embedded in the page (no extra request)."""
    with open(path, "rb") as f:
        png = f.read()
    if png[:8] != b"\x89PNG\r\n\x1a\n":
        raise GenError("%s is not a PNG" % path)
    return "data:image/png;base64," + base64.b64encode(png).decode("ascii")


def render(meta, template, favicon=None):
    if "/*__META__*/" not in template:
        raise GenError("template has no /*__META__*/ placeholder")
    if "/*__FAVICON__*/" in template:
        template = template.replace("/*__FAVICON__*/", favicon if favicon is not None else favicon_uri(), 1)
    js = json.dumps(meta, ensure_ascii=False, separators=(",", ":"), sort_keys=True)
    js = js.replace("</", "<\\/")
    return template.replace("/*__META__*/", js, 1)


def c_esc(s):
    """C string literal; non-printable/non-ASCII bytes as octal escapes."""
    out = []
    for b in s.encode("utf-8"):
        c = chr(b)
        if c in '"\\':
            out.append("\\" + c)
        elif 32 <= b < 127 and c != "?":
            out.append(c)
        else:
            out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def to_header(html, live=(), in_game=IN_GAME):
    gz = gzip.compress(html.encode("utf-8"), compresslevel=9, mtime=0)
    out = ["/* Generated by src/webui/gen_webui.py from README.md. Do not edit. */",
           "#pragma once", "#define WEBUI_HTML_GZ 1",
           "static const unsigned char WEBUI_HTML[] = {"]
    for i in range(0, len(gz), 16):
        out.append("  " + ",".join("0x%02x" % b for b in gz[i:i + 16]) + ",")
    out.append("};")
    out.append("static const unsigned int WEBUI_HTML_LEN = %d;" % len(gz))
    out.append("/* settings.txt keys that may be changed while the game runs. */")
    out.append("static const char *const WEBUI_LIVE[] = {")
    for k in live:
        out.append("  " + c_esc(k) + ",")
    out.append("  0 /* sentinel */")
    out.append("};")
    out.append("static const unsigned WEBUI_LIVE_N = %d;" % len(live))
    out.append("/* settings.txt keys switched in the game (Settings > LEONIDA): not on the page, refused by the API. */")
    out.append("static const char *const WEBUI_INGAME[] = {")
    for k in in_game:
        out.append("  " + c_esc(k) + ",")
    out.append("  0 /* sentinel */")
    out.append("};")
    out.append("static const unsigned WEBUI_INGAME_N = %d;" % len(in_game))
    return "\n".join(out) + "\n"


def main(argv):
    if len(argv) != 4:
        print("usage: gen_webui.py <README.md> <index.html> <out webui_gen.h>", file=sys.stderr)
        return 1
    try:
        with open(argv[1], encoding="utf-8") as f:
            md = f.read()
        with open(argv[2], encoding="utf-8") as f:
            tpl = f.read()
        meta = build_meta(md)
        live = [x["key"] for x in meta["settings"] if x["live"]]
        header = to_header(render(meta, tpl), live)
    except (GenError, OSError) as e:
        print("gen_webui: error: %s" % e, file=sys.stderr)
        return 1
    with open(argv[3], "w", encoding="utf-8", newline="\n") as f:
        f.write(header)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

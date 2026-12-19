#!/usr/bin/env python3
"""Tests for src/webui/gen_webui.py against the real README.md (stdlib only)."""
import gzip
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "src", "webui"))
import gen_webui as g  # noqa: E402

README = os.path.join(ROOT, "README.md")
TPL = os.path.join(ROOT, "src", "webui", "index.html")
GEN = os.path.join(ROOT, "src", "webui", "gen_webui.py")


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def unpack(header):
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", header))
    n = int(re.search(r"WEBUI_HTML_LEN = (\d+);", header).group(1))
    assert n == len(data)
    return gzip.decompress(data).decode("utf-8")


class Gen(unittest.TestCase):
    def setUp(self):
        self.md = read(README)
        self.meta = g.build_meta(self.md)
        self.by = {s["key"]: s for s in self.meta["settings"]}

    def test_all_ini_keys_in_order(self):
        ig = {k.lower() for k in g.IN_GAME}
        keys = [k for k, _ in g.parse_ini(self.md) if k.lower() not in ig]
        self.assertEqual([s["key"] for s in self.meta["settings"]], keys)
        self.assertGreater(len(keys), 20)

    def test_known_rows(self):
        self.assertEqual(self.by["60 FPS"]["default"], 1)
        self.assertIn("30 fps", self.by["60 FPS"]["description"])
        self.assertIn("Use one.", self.by["720p"]["warnings"])
        self.assertTrue(self.by["PS5 preset on PS5 Pro with TAA"]["description"])
        self.assertTrue(self.by["Ultrawide 32:9"]["description"])
        self.assertEqual(self.by["No criminal profile"]["category"], "Gameplay")
        self.assertEqual(self.by["FOV"]["category"], "Camera")
        self.assertEqual(self.by["Custom radio"]["category"], "Audio")
        self.assertEqual(self.by["120 Hz"]["category"], "Performance")
        self.assertNotIn("`", self.by["Freecam"]["description"])

    def test_every_key_described(self):
        for s in self.meta["settings"]:
            self.assertTrue(s["description"], s["key"])

    def test_limits(self):
        self.assertTrue(self.meta["limits"])
        self.assertIn("PPSA38500", self.meta["limits"][0])

    def test_new_mod_appears(self):
        md = self.md.replace("FOV=1\n```", "FOV=1\nTurbo boost=0\n```", 1)
        md = md.replace("| Custom radio |",
                        "| Turbo boost | `Turbo boost` (off) | Faster cars. Needs a PS5 Pro. | Not yet |\n| Custom radio |", 1)
        md = md.replace("FOV=1\nTurbo", "FOV=1\nMystery key=1\nTurbo", 1)
        by = {s["key"]: s for s in g.build_meta(md)["settings"]}
        self.assertEqual(by["Turbo boost"]["description"], "Faster cars. Needs a PS5 Pro.")
        self.assertIn("Needs a PS5 Pro.", by["Turbo boost"]["warnings"])
        self.assertIn("Not yet", by["Turbo boost"]["warnings"])
        self.assertEqual(by["Mystery key"]["category"], "Other")
        self.assertEqual(by["Mystery key"]["description"], "")

    def test_missing_blocks_fail(self):
        with self.assertRaises(g.GenError):
            g.build_meta(self.md.replace("```ini", "```txt"))
        with self.assertRaises(g.GenError):
            g.build_meta(self.md.replace("| Feature |", "| Thing |"))

    def test_cli_deterministic_and_failing(self):
        with tempfile.TemporaryDirectory() as d:
            outs = []
            for i in range(2):
                o = os.path.join(d, "h%d.h" % i)
                subprocess.run([sys.executable, "-I", GEN, README, TPL, o], check=True)
                outs.append(read(o))
            self.assertEqual(outs[0], outs[1])
            self.assertIn("#define WEBUI_HTML_GZ 1", outs[0])
            self.assertIn("static const unsigned char WEBUI_HTML[]", outs[0])
            html = unpack(outs[0])
            self.assertNotIn("/*__META__*/", html)
            self.assertIn("Close game fix", html)
            self.assertIn("WEBUI_LIVE[]", outs[0])
            bad = os.path.join(d, "bad.md")
            with open(bad, "w") as f:
                f.write("# nothing\n")
            r = subprocess.run([sys.executable, "-I", GEN, bad, TPL, os.path.join(d, "x.h")],
                               capture_output=True)
            self.assertEqual(r.returncode, 1)

    def test_live_detection(self):
        for k in ("FOV", "60 FPS", "120 Hz", "Unlock hidden settings", "Custom radio", "ATM cash steps"):
            self.assertFalse(self.by[k]["live"], k)
        self.assertTrue(g.is_live("X", "It can be changed live."))
        self.assertFalse(g.is_live("X", "Applied at game start."))

    def test_in_game_mods_left_out(self):
        """Every patch with an ON/OFF row in the game (TOG[] in vipatch.c) is in IN_GAME and nowhere on the page."""
        src = read(os.path.join(ROOT, "src", "vipatch.c"))
        tog = src[src.index("static const struct vtog TOG[] = {"):]
        tog = tog[:tog.index("};")]
        names = re.findall(r'OWNTOG_VAL_\d+,[^"]*"([^"]+)"', tog)
        self.assertEqual(len(names), 9)
        self.assertEqual(sorted(n.lower() for n in names), sorted(k.lower() for k in g.IN_GAME))
        ini = [k.lower() for k, _ in g.parse_ini(self.md)]
        for k in g.IN_GAME:
            self.assertIn(k.lower(), ini, k)          # still a settings.txt key, only not on the page
            self.assertNotIn(k, self.by)
        html = g.render(self.meta, read(TPL))
        for k in g.IN_GAME:
            self.assertNotIn('"key":"%s"' % k, html)
        h = g.to_header("x", [])
        self.assertIn("static const char *const WEBUI_INGAME[] = {", h)

        self.assertIn('  "Gyro aim",', h)
        self.assertIn("static const unsigned WEBUI_INGAME_N = 9;", h)


    def test_favicon_and_inline_editors(self):
        html = g.render(self.meta, read(TPL))
        self.assertNotIn("/*__FAVICON__*/", html)
        m = re.search(r'<link rel="icon" type="image/png" href="data:image/png;base64,([A-Za-z0-9+/=]+)">', html)
        self.assertTrue(m)
        import base64
        with open(os.path.join(ROOT, "images", "icon-pm.png"), "rb") as f:
            self.assertEqual(base64.b64decode(m.group(1)), f.read())
        self.assertNotIn('id="files"', html)            # no separate Files block any more
        self.assertNotIn('if(k=="FOV")', html)          # third person FOV is set in the game, no web editor
        self.assertNotIn('id="fov"', html)
        self.assertIn('if(k=="Offline Store notice")', html)  # store.txt inside the Offline Store notice card
        self.assertIn("Offline Store notice", [s["key"] for s in self.meta["settings"]])
        self.assertIn("FOV", [s["key"] for s in self.meta["settings"]])
    def test_atm_cash_steps_present(self):
        self.assertIn("ATM cash steps", self.by)
        self.assertTrue(self.by["ATM cash steps"]["description"])

    def test_live_array_in_header(self):
        meta = g.build_meta(self.md)
        live = [s["key"] for s in meta["settings"] if s["live"]]
        h = g.to_header("x", live)
        self.assertIn("static const char *const WEBUI_LIVE[] = {", h)
        self.assertEqual(live, [])
        self.assertIn("static const unsigned WEBUI_LIVE_N = %d;" % len(live), h)
        self.assertIn("  0 /* sentinel */", g.to_header("x", []))
        self.assertEqual(g.c_esc('a"b\\c?'), '"a\\"b\\\\c\\077"')

    def test_missing_ini_exit1(self):
        with tempfile.TemporaryDirectory() as d:
            bad = os.path.join(d, "r.md")
            with open(bad, "w", encoding="utf-8") as f:
                f.write(read(README).replace("```ini", "```txt"))
            r = subprocess.run([sys.executable, "-I", GEN, bad, TPL, os.path.join(d, "x.h")],
                               capture_output=True)
            self.assertEqual(r.returncode, 1)

    def test_every_card_has_stripe_level(self):
        meta = g.build_meta(self.md)
        for st in meta["settings"]:
            self.assertIn(st["level"], ("ok", "partly", "untested", "risk"), st["key"])
            if st["tested"].lower().startswith("yes") and not st["risk"]:
                self.assertEqual(st["level"], "ok", st["key"])
        tpl = read(TPL)
        self.assertIn('class="n lv-', tpl)
        for lv in ("ok", "partly", "untested", "risk"):
            self.assertIn(".n.lv-" + lv + "{", tpl)

    def test_tile_icon_from_logo(self):
        mk = os.path.join(os.path.dirname(GEN), "mk_icon0.py")
        logo = os.path.join(os.path.dirname(GEN), "..", "..", "images", "icon-pm.png")
        with tempfile.TemporaryDirectory() as d:
            outs = []
            for n in ("a.png", "b.png"):
                o = os.path.join(d, n)
                subprocess.run([sys.executable, "-I", mk, logo, o], check=True)
                outs.append(open(o, "rb").read())
            self.assertEqual(outs[0], outs[1])                       # deterministic
            self.assertEqual(outs[0][16:24], b"\0\0\2\0\0\0\2\0")    # 512 x 512

    def test_template_small(self):
        self.assertLess(os.path.getsize(TPL), 40000)
        self.assertNotRegex(read(TPL), r"src=\"https?:|<link[^>]*href=\"https?:")   # no external resources (a plain link is fine)


if __name__ == "__main__":
    unittest.main()

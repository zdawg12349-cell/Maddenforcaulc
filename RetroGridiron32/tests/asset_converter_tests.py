#!/usr/bin/env python3
"""Tests for tools/asset_converter.py (run by "make test", or directly).

Covers the stdlib PNG reader against every colour type and filter it claims to
support, RGB565 packing, teams.json validation, the font sheet round trip, the
image command's colour key, the preview sheet, and that the generated include
files in src/ match the assets."""

import contextlib
import copy
import io
import json
import os
import shutil
import struct
import sys
import tempfile
import unittest
import zlib

sys.dont_write_bytecode = True   # keep tools/ free of __pycache__
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tools"))
import asset_converter as ac   # noqa: E402


def encode_png(path, width, height, ctype, rows, filters=(0,), palette=None, trns=None, interlace=0, depth=8):
    """Minimal PNG encoder used to produce test inputs. rows hold raw sample
    bytes per pixel; filters are applied row by row, cycling through the list."""
    bpp = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw, prev = bytearray(), bytearray(width * bpp)
    for y, row in enumerate(rows):
        line = bytearray(b"".join(bytes(p) for p in row))
        f = filters[y % len(filters)]
        out = bytearray(len(line))
        for i in range(len(line)):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            pred = [0, a, b, (a + b) >> 1, ac._paeth(a, b, c)][f]
            out[i] = (line[i] - pred) & 0xFF
        raw.append(f)
        raw += out
        prev = line

    def chunk(kind, payload):
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)

    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, ctype, 0, 0, interlace))
    if palette is not None:
        data += chunk(b"PLTE", b"".join(bytes(c) for c in palette))
    if trns is not None:
        data += chunk(b"tRNS", bytes(trns))
    data += chunk(b"IDAT", zlib.compress(bytes(raw)))
    data += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(data)


class Tmp(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp(prefix="rg32-assets-")

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def path(self, name):
        return os.path.join(self.dir, name)


class PngTests(Tmp):
    W, H = 7, 5

    def pixels(self):
        return [[((x * 37 + y * 11) & 0xFF, (x * 5 + y * 71) & 0xFF, (x * y * 13 + 3) & 0xFF, (x * 40 + y) & 0xFF)
                 for x in range(self.W)] for y in range(self.H)]

    def test_rgba_every_filter(self):
        px = self.pixels()
        encode_png(self.path("a.png"), self.W, self.H, 6, px, filters=(0, 1, 2, 3, 4))
        w, h, rows = ac.read_png(self.path("a.png"))
        self.assertEqual((w, h), (self.W, self.H))
        self.assertEqual(rows, [[tuple(p) for p in r] for r in px])

    def test_rgb_grey_greyalpha(self):
        px = self.pixels()
        encode_png(self.path("rgb.png"), self.W, self.H, 2, [[p[:3] for p in r] for r in px], filters=(4, 3, 2, 1, 0))
        rows = ac.read_png(self.path("rgb.png"))[2]
        self.assertEqual(rows, [[p[:3] + (255,) for p in r] for r in px])
        encode_png(self.path("g.png"), self.W, self.H, 0, [[(p[0],) for p in r] for r in px], filters=(1, 4))
        rows = ac.read_png(self.path("g.png"))[2]
        self.assertEqual(rows, [[(p[0], p[0], p[0], 255) for p in r] for r in px])
        encode_png(self.path("ga.png"), self.W, self.H, 4, [[(p[0], p[3]) for p in r] for r in px], filters=(2, 3))
        rows = ac.read_png(self.path("ga.png"))[2]
        self.assertEqual(rows, [[(p[0], p[0], p[0], p[3]) for p in r] for r in px])

    def test_palette_with_transparency(self):
        pal = [(255, 0, 255), (10, 20, 30), (200, 100, 50)]
        idx = [[((x + y) % 3,) for x in range(self.W)] for y in range(self.H)]
        encode_png(self.path("p.png"), self.W, self.H, 3, idx, palette=pal, trns=[0])
        rows = ac.read_png(self.path("p.png"))[2]
        for y in range(self.H):
            for x in range(self.W):
                i = idx[y][x][0]
                self.assertEqual(rows[y][x], pal[i] + ((0 if i == 0 else 255),))

    def test_writer_round_trip(self):
        img = [[(x * 30, y * 40, (x ^ y) * 9) for x in range(self.W)] for y in range(self.H)]
        ac.write_png(self.path("w.png"), self.W, self.H, img)
        rows = ac.read_png(self.path("w.png"))[2]
        self.assertEqual(rows, [[p + (255,) for p in r] for r in img])

    def test_rejects_bad_files(self):
        with open(self.path("x.png"), "wb") as f:
            f.write(b"GIF89a not a png")
        with self.assertRaisesRegex(ac.AssetError, "not a PNG"):
            ac.read_png(self.path("x.png"))
        ac.write_png(self.path("c.png"), 2, 2, [[(1, 2, 3)] * 2] * 2)
        good = open(self.path("c.png"), "rb").read()
        data = bytearray(good)
        data[42] ^= 0xFF                                   # inside the IDAT payload
        open(self.path("c.png"), "wb").write(data)
        with self.assertRaisesRegex(ac.AssetError, "damaged"):
            ac.read_png(self.path("c.png"))
        open(self.path("t.png"), "wb").write(good[:30])    # cut inside IHDR
        with self.assertRaisesRegex(ac.AssetError, "truncated"):
            ac.read_png(self.path("t.png"))
        open(self.path("n.png"), "wb").write(good[:8])     # signature only
        with self.assertRaisesRegex(ac.AssetError, "missing PNG header"):
            ac.read_png(self.path("n.png"))
        encode_png(self.path("i.png"), 2, 2, 2, [[(0, 0, 0)] * 2] * 2, interlace=1)
        with self.assertRaisesRegex(ac.AssetError, "unsupported"):
            ac.read_png(self.path("i.png"))


class PpmTests(Tmp):
    def test_ppm_to_png(self):
        px = bytes((x * 9 + y) & 0xFF for y in range(3) for x in range(4 * 3))
        os.makedirs(self.path("in"))
        with open(self.path("in/a.ppm"), "wb") as f:
            f.write(b"P6\n# made by a test\n4 3\n255\n" + px)
        w, h, rows = ac.read_ppm(self.path("in/a.ppm"))
        self.assertEqual((w, h), (4, 3))
        self.assertEqual(rows[2][3], tuple(px[(2 * 4 + 3) * 3:(2 * 4 + 3) * 3 + 3]))
        self.assertEqual(ac.convert_screenshots(self.path("in"), self.path("out"), 2), ["a.ppm"])
        w2, h2, big = ac.read_png(self.path("out/a.png"))
        self.assertEqual((w2, h2), (8, 6))
        for y in range(6):
            for x in range(8):
                self.assertEqual(big[y][x][:3], rows[y // 2][x // 2])

    def test_bad_ppm(self):
        for name, data, msg in (("p3.ppm", b"P3\n1 1\n255\n0 0 0\n", "binary PPM"),
                                ("deep.ppm", b"P6\n1 1\n65535\n\0\0\0\0\0\0", "8-bit"),
                                ("short.ppm", b"P6\n2 2\n255\n\0\0\0", "truncated PPM pixel"),
                                ("hdr.ppm", b"P6\n2", "truncated PPM header")):
            with open(self.path(name), "wb") as f:
                f.write(data)
            with self.assertRaisesRegex(ac.AssetError, msg):
                ac.read_ppm(self.path(name))
        os.makedirs(self.path("empty"))
        with self.assertRaisesRegex(ac.AssetError, "no .ppm"):
            ac.convert_screenshots(self.path("empty"), self.path("o"), 1)


class Rgb565Tests(unittest.TestCase):
    def test_packing_matches_common_h(self):
        self.assertEqual(ac.rgb565(0, 0, 0), 0x0000)
        self.assertEqual(ac.rgb565(255, 255, 255), 0xFFFF)
        self.assertEqual(ac.rgb565(255, 0, 0), 0xF800)
        self.assertEqual(ac.rgb565(0, 255, 0), 0x07E0)
        self.assertEqual(ac.rgb565(0, 0, 255), 0x001F)
        # values from the compiled team table (Boston primary, Las Vegas secondary)
        self.assertEqual(ac.rgb565(20, 34, 86), 0x110A)
        self.assertEqual(ac.rgb565(220, 180, 60), 0xDDA7)


class TeamTests(Tmp):
    def doc(self):
        with open(ac.TEAMS_JSON, "r", encoding="utf-8") as f:
            return json.load(f)

    def load(self, doc):
        p = self.path("teams.json")
        with open(p, "w", encoding="utf-8") as f:
            json.dump(doc, f)
        return ac.load_teams(p)

    def test_real_league(self):
        confs, divs, teams = ac.load_teams()
        self.assertEqual(len(teams), 32)
        self.assertEqual(len({t["abbr"] for t in teams}), 32)
        for i, t in enumerate(teams):           # index = conf*16 + div*4 + slot
            self.assertEqual(confs[i // 16]["name"], t["conference"])
            self.assertEqual(divs[(i // 4) % 4], t["division"])
        self.assertEqual(teams[0]["abbr"], "BOS")
        self.assertEqual(teams[31]["abbr"], "PHX")

    def test_order_follows_divisions_not_file_order(self):
        doc = self.doc()
        doc["teams"].reverse()
        _, _, teams = self.load(doc)
        _, _, ref = ac.load_teams()
        # reversing the file reverses each division's slot order, but division blocks stay put
        for blk in range(8):
            self.assertEqual([t["abbr"] for t in teams[blk * 4:blk * 4 + 4]],
                             list(reversed([t["abbr"] for t in ref[blk * 4:blk * 4 + 4]])))

    def test_validation_errors(self):
        base = self.doc()
        cases = [
            (lambda d: d["teams"].pop(), "exactly 32"),
            (lambda d: d["teams"][1].update(abbr="BOS"), "already used"),
            (lambda d: d["teams"][1].update(name="IRONCLADS"), "already used"),
            (lambda d: d["teams"][0].update(primary="#12345"), "colour"),
            (lambda d: d["teams"][0].update(primary="#GG0000"), "bad colour"),
            (lambda d: d["teams"][0].update(secondary=d["teams"][0]["primary"]), "too similar"),
            (lambda d: d["teams"][0].update(emblem="circle"), "emblem"),
            (lambda d: d["teams"][0].update(offense="WISHBONE"), "offense"),
            (lambda d: d["teams"][0].update(defense="46"), "defense"),
            (lambda d: d["teams"][0].update(strength=4), "strength"),
            (lambda d: d["teams"][0].update(strength=True), "strength"),
            (lambda d: d["teams"][0].update(white_helmet=1), "white_helmet"),
            (lambda d: d["teams"][0].update(city="boston"), "upper-case"),
            (lambda d: d["teams"][0].update(city="TOO LONG A CITY"), "upper-case"),
            (lambda d: d["teams"][0].update(name="I{RON}"), "font"),
            (lambda d: d["teams"][0].update(abbr="B0S"), "letters"),
            (lambda d: d["teams"][0].pop("accent"), "missing accent"),
            (lambda d: d["teams"][0].update(division="CENTRAL"), "unknown division"),
            (lambda d: d["teams"][0].update(division="EAST"), "NORTH has 3 teams"),
            (lambda d: d["teams"][0].update(conference="NATIONAL"), "unknown conference"),
            (lambda d: d["divisions"].pop(), "4 divisions"),
            (lambda d: d["conferences"][0].pop("abbr"), "abbr"),
        ]
        for mutate, msg in cases:
            d = copy.deepcopy(base)
            mutate(d)
            with self.assertRaisesRegex(ac.AssetError, msg):
                self.load(d)
        with open(self.path("bad.json"), "w") as f:
            f.write("{ not json")
        with self.assertRaisesRegex(ac.AssetError, "invalid JSON"):
            ac.load_teams(self.path("bad.json"))
        with self.assertRaises(ac.AssetError):
            ac.load_teams(self.path("missing.json"))

    def test_generated_rows(self):
        confs, divs, teams = ac.load_teams()
        text = ac.generate_teams_inc(confs, divs, teams)
        self.assertIn('{"BOSTON", "IRONCLADS", "BOS", C(20, 34, 86), C(176, 184, 196), C(230, 230, 236), '
                      '2, OS_WEST_COAST, DS_COVER2, 0, 0, 2, 0},', text)
        self.assertIn('static const char* const kDivName[4] = {"NORTH", "EAST", "SOUTH", "WEST"};', text)
        self.assertEqual(text.count("OS_"), 32)


class FontTests(Tmp):
    def test_sheet_round_trip(self):
        glyphs = ac.load_font()
        self.assertEqual(len(glyphs), len(ac.FONT_ORDER))
        self.assertEqual(glyphs[ord("0") - 32], [0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E])
        self.assertEqual(glyphs[-1], [0x04] * 7)                       # the bar
        ac.render_font_png(glyphs, self.path("f.png"))
        self.assertEqual(ac.load_font(self.path("f.png")), glyphs)

    def test_edits_are_read(self):
        glyphs = ac.load_font()
        glyphs[ord("A") - 32] = [0x1F, 0, 0x1F, 0, 0x1F, 0, 0x1F]
        ac.render_font_png(glyphs, self.path("f.png"))
        self.assertEqual(ac.load_font(self.path("f.png"))[ord("A") - 32], [0x1F, 0, 0x1F, 0, 0x1F, 0, 0x1F])
        self.assertIn("{0x1F, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x1F}, // A", ac.generate_font_inc(glyphs))

    def test_bad_sheets(self):
        ac.write_png(self.path("small.png"), 10, 10, [[(255, 255, 255)] * 10] * 10)
        with self.assertRaisesRegex(ac.AssetError, "must be"):
            ac.load_font(self.path("small.png"))
        glyphs = ac.load_font()
        ac.render_font_png(glyphs, self.path("f.png"))
        w, h, rows = ac.read_png(self.path("f.png"))
        img = [[p[:3] for p in r] for r in rows]
        img[0][0] = (0, 0, 0)                                          # a pixel in the space glyph
        ac.write_png(self.path("sp.png"), w, h, img)
        with self.assertRaisesRegex(ac.AssetError, "space"):
            ac.load_font(self.path("sp.png"))
        img[0][0] = (255, 255, 255)
        img[1][ac.FONT_CELL_W + 1] = (128, 128, 128)                   # ambiguous grey in '!'
        ac.write_png(self.path("grey.png"), w, h, img)
        with self.assertRaisesRegex(ac.AssetError, "neither dark nor light"):
            ac.load_font(self.path("grey.png"))


def quiet(fn, *args):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        return fn(*args), out.getvalue() + err.getvalue()


class ImageAndPreviewTests(Tmp):
    def test_image_command(self):
        rows = [[(255, 0, 0, 255), (0, 0, 0, 0), (255, 0, 255, 255)],
                [(0, 255, 0, 255), (0, 0, 255, 128), (8, 4, 8, 255)]]
        encode_png(self.path("s.png"), 3, 2, 6, rows)
        self.assertEqual(quiet(ac.main, ["image", self.path("s.png"), self.path("s.h"), "--name", "spr"])[0], 0)
        text = open(self.path("s.h")).read()
        self.assertIn("#define SPR_W 3", text)
        self.assertIn("#define SPR_KEY 0xF81F", text)
        self.assertIn("asset_converter.py image s.png s.h --name spr --key FF00FF", text)
        body = text[text.index("{") + 1:text.index("}")]
        vals = [int(v, 16) for v in body.replace(",", " ").split()]
        # opaque magenta is nudged off the key so it never turns transparent
        self.assertEqual(vals, [0xF800, 0xF81F, 0xF81F ^ 0x20, 0x07E0, 0x001F, 0x0821])
        self.assertEqual(quiet(ac.main, ["image", self.path("s.png"), self.path("k.h"), "--name", "k", "--key", "00FF00"])[0], 0)
        self.assertIn("#define K_KEY 0x07E0", open(self.path("k.h")).read())
        code, msg = quiet(ac.main, ["image", self.path("s.png"), self.path("b.h"), "--name", "9bad"])
        self.assertEqual(code, 1)
        self.assertIn("C identifier", msg)
        self.assertFalse(os.path.exists(self.path("b.h")))

    def test_preview(self):
        self.assertEqual(quiet(ac.main, ["preview", self.path("p.png"), "--scale", "1"])[0], 0)
        w, h, rows = ac.read_png(self.path("p.png"))
        self.assertEqual((w, h), (250, 14 * 32 + 4))
        # Boston's primary swatch shows the colour as the calculator stores it
        self.assertEqual(rows[2][5][:3], (20 & 0xF8, 34 & 0xFC, 86 & 0xF8))
        self.assertEqual(rows[1][5][:3], (120, 124, 136))       # frame row above the swatch


class GeneratedFilesTests(unittest.TestCase):
    def test_check_command(self):
        code, out = quiet(ac.main, ["check"])
        self.assertEqual(code, 0, out)
        self.assertNotIn("STALE", out)

    def test_checked_in_files_are_current(self):
        for path, text in ac.generated_files():
            with open(path, "r", encoding="utf-8") as f:
                self.assertEqual(f.read(), text, "%s is stale: run make assets" % path)


if __name__ == "__main__":
    runner = unittest.TextTestRunner(stream=open(os.devnull, "w"), verbosity=0)
    result = runner.run(unittest.defaultTestLoader.loadTestsFromModule(sys.modules[__name__]))
    for what, items in (("FAIL", result.failures), ("ERROR", result.errors)):
        for test, trace in items:
            print("%s %s\n%s" % (what, test.id(), trace))
    ok = result.wasSuccessful()
    print("%-24s %3d tests  %5s checks  %s" % ("asset_converter", result.testsRun, "-", "ok" if ok else "FAILED"))
    sys.exit(0 if ok else 1)

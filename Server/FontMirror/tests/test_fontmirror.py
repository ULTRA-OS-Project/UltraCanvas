"""The font mirror's builder, on a small google/fonts tree made from the
repository's own bundled fonts (media/fonts): the licence policy, the files
refused, the content-addressed layout, the signature, a rebuild that changes
nothing, pruning, verification, and the METADATA.pb and font readers.

    cd Server/FontMirror && python3 -m unittest discover -s tests
"""

from __future__ import annotations

import io
import json
import shutil
import struct
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

from fontmirror import __main__ as cli
from fontmirror import build, fontfile, previews, textproto
from fontmirror.signing import SigningKey, verify_signature

REPO = Path(__file__).resolve().parents[3]
FONTS = REPO / "media" / "fonts"
COMMIT = "0123456789abcdef0123456789abcdef01234567"


def metadata(name, license_name, files, category="SANS_SERIF", extra=""):
    fonts = "".join(
        'fonts {\n  name: "%s"\n  style: "%s"\n  weight: %d\n  filename: "%s"\n'
        '  post_script_name: "%s"\n  full_name: "%s"\n}\n'
        % (name, style, weight, filename, filename.split(".")[0], "%s %s" % (name, style))
        for filename, style, weight in files)
    return ('name: "%s"\ndesigner: "Someone, Someone Else"\nlicense: "%s"\ncategory: "%s"\n'
            'date_added: "2020-01-02"\n%ssubsets: "latin"\nsubsets: "menu"\n%s'
            % (name, license_name, category, fonts, extra))


class MirrorTreeCase(unittest.TestCase):
    """A google/fonts tree with three good families and the bad ones."""

    def setUp(self):
        self.temp = Path(tempfile.mkdtemp(prefix="fontmirror-test-"))
        self.source = self.temp / "fonts"
        self.out = self.temp / "mirror"

        def family(folder, name, license_name, files, texts=(), extra="", category="SANS_SERIF"):
            path = self.source / folder
            path.mkdir(parents=True)
            entries = []
            for target, source, style, weight in files:
                if isinstance(source, bytes):
                    (path / target).write_bytes(source)
                elif source is not None:
                    shutil.copyfile(FONTS / source, path / target)
                entries.append((target, style, weight))
            (path / "METADATA.pb").write_text(metadata(name, license_name, entries, category, extra), encoding="utf-8")
            for text in texts:
                (path / text).write_text("%s for %s\n" % (text, name), encoding="utf-8")
            return path

        inter = family("ofl/inter", "Inter", "OFL",
                       [("Inter[opsz,wght].ttf", "Inter-Variable.ttf", "normal", 400)],
                       texts=["OFL.txt"],
                       extra='axes {\n  tag: "wght"\n  min_value: 100.0\n  max_value: 900.0\n}\n'
                             'source {\n  repository_url: "https://github.com/rsms/inter"\n}\n')
        (inter / "DESCRIPTION.en_us.html").write_text(
            "<p>Inter is a <b>typeface</b> &amp; more.</p><p>Second   paragraph.</p>", encoding="utf-8")
        family("ufl/ubuntu", "Ubuntu", "UFL",
               [("Ubuntu-Bold.ttf", "Ubuntu-B.ttf", "normal", 700),
                ("Ubuntu-Regular.ttf", "Ubuntu-R.ttf", "normal", 400),
                ("Ubuntu-Italic.ttf", "Ubuntu-RI.ttf", "italic", 400)],
               texts=["UFL.txt", "TRADEMARKS.txt"])
        family("apache/manrope", "Manrope", "APACHE2",
               [("Manrope[wght].ttf", "Manrope-Variable.ttf", "normal", 400)],
               texts=["LICENSE.txt", "NOTICE"], category="DISPLAY")

        # Left out, each for its own reason.
        family("ofl/nolicence", "No Licence", "OFL", [("NoLicence-Regular.ttf", "Ubuntu-R.ttf", "normal", 400)])
        family("ofl/mislabelled", "Mislabelled", "APACHE2",
               [("Mislabelled-Regular.ttf", "Ubuntu-R.ttf", "normal", 400)], texts=["OFL.txt"])
        family("ofl/htmlpage", "Html Page", "OFL",
               [("HtmlPage-Regular.ttf", b"<html><body>404</body></html>", "normal", 400)], texts=["OFL.txt"])
        family("ofl/webfont", "Web Font", "OFL",
               [("WebFont-Regular.ttf", b"wOF2" + b"\0" * 64, "normal", 400)], texts=["OFL.txt"])
        family("ofl/woffname", "Woff Name", "OFL",
               [("WoffName-Regular.woff2", "Ubuntu-R.ttf", "normal", 400)], texts=["OFL.txt"])
        family("ofl/missing", "Missing", "OFL", [("Missing-Regular.ttf", None, "normal", 400)], texts=["OFL.txt"])
        family("ofl/cutoff", "Cut Off", "OFL",
               [("CutOff-Regular.ttf", (FONTS / "Ubuntu-R.ttf").read_bytes()[:4000], "normal", 400)],
               texts=["OFL.txt"])
        family("ofl/unwanted", "Unwanted", "OFL",
               [("Unwanted-Regular.ttf", "Ubuntu-R.ttf", "normal", 400)], texts=["OFL.txt"])
        self.key = SigningKey.generate()

    def tearDown(self):
        shutil.rmtree(self.temp, ignore_errors=True)

    def build(self, **overrides):
        options = build.BuildOptions(source=self.source, out=self.out, commit=COMMIT,
                                     exclude=("ofl/unwanted",), signing_key=self.key,
                                     generated_at="2026-12-05T00:00:00Z")
        for name, value in overrides.items():
            setattr(options, name, value)
        return build.build_mirror(options)

    def catalog(self):
        return json.loads((self.out / "catalog.json").read_bytes())


class BuildTest(MirrorTreeCase):

    def test_families_and_refusals(self):
        report = self.build()
        catalog = self.catalog()
        self.assertEqual(catalog["format"], build.CATALOG_FORMAT)
        self.assertEqual(catalog["schemaVersion"], 1)
        self.assertEqual(catalog["sources"][0]["commit"], COMMIT)
        self.assertEqual([f["name"] for f in catalog["families"]], ["Inter", "Manrope", "Ubuntu"])
        self.assertEqual(catalog["licenses"], ["Apache-2.0", "OFL-1.1", "UFL-1.0"])
        self.assertEqual(report.families, 3)
        self.assertEqual(report.files, 5)
        self.assertTrue(report.signed)

        reasons = dict(report.skipped)
        self.assertIn("no licence text", reasons["ofl/nolicence"])
        self.assertIn("does not match the folder", reasons["ofl/mislabelled"])
        self.assertIn("not a TrueType or OpenType font", reasons["ofl/htmlpage"])
        self.assertIn("WOFF2", reasons["ofl/webfont"])
        self.assertIn("not a .ttf", reasons["ofl/woffname"])
        self.assertIn("is missing", reasons["ofl/missing"])
        self.assertIn("past the end of the file", reasons["ofl/cutoff"])
        self.assertIn("excluded", reasons["ofl/unwanted"])
        self.assertEqual(len(reasons), 8)

    def test_family_record(self):
        self.build()
        families = {f["id"]: f for f in self.catalog()["families"]}
        inter = families["inter"]
        self.assertEqual(inter["license"], "OFL-1.1")
        self.assertEqual(inter["category"], ["sans-serif"])
        self.assertEqual(inter["designers"], ["Someone", "Someone Else"])
        self.assertEqual(inter["subsets"], ["latin"])            # "menu" is Google's own
        self.assertEqual(inter["dateAdded"], "2020-01-02")
        self.assertTrue(inter["variable"])
        self.assertEqual(inter["axes"], [{"tag": "wght", "min": 100.0, "max": 900.0}])
        self.assertEqual(inter["repository"], "https://github.com/rsms/inter")
        self.assertEqual(inter["description"], "Inter is a typeface & more.\n\nSecond paragraph.")
        self.assertEqual(inter["upstream"], "https://github.com/google/fonts/tree/%s/ofl/inter" % COMMIT)
        file = inter["files"][0]
        self.assertEqual(file["name"], "Inter[opsz,wght].ttf")
        self.assertEqual(file["outlines"], "TrueType")
        self.assertEqual(file["upstreamUrl"], "https://raw.githubusercontent.com/google/fonts/%s/ofl/inter/"
                                              "Inter%%5Bopsz%%2Cwght%%5D.ttf" % COMMIT)
        self.assertEqual(file["path"], "files/%s/%s.ttf" % (file["sha256"][:2], file["sha256"]))
        self.assertEqual((self.out / file["path"]).read_bytes(), (FONTS / "Inter-Variable.ttf").read_bytes())

        ubuntu = families["ubuntu"]
        self.assertEqual(ubuntu["license"], "UFL-1.0")
        self.assertFalse(ubuntu["variable"])
        self.assertEqual([f["weight"] for f in ubuntu["files"]], [700, 400, 400])
        self.assertEqual([l["name"] for l in ubuntu["licenseFiles"]], ["UFL.txt", "TRADEMARKS.txt"])
        self.assertEqual(ubuntu["size"], sum(f["size"] for f in ubuntu["files"]))

        manrope = families["manrope"]
        self.assertEqual(manrope["license"], "Apache-2.0")
        self.assertEqual(manrope["category"], ["display"])
        self.assertEqual([l["name"] for l in manrope["licenseFiles"]], ["LICENSE.txt", "NOTICE"])
        for entry in manrope["licenseFiles"]:
            self.assertEqual((self.out / entry["path"]).read_text(encoding="utf-8"),
                             "%s for Manrope\n" % entry["name"])

    def test_signature(self):
        self.build()
        body = (self.out / "catalog.json").read_bytes()
        signature = (self.out / "catalog.json.sig").read_text(encoding="ascii")
        self.assertEqual(len(signature.strip()), 128)
        self.assertTrue(verify_signature(body, signature, self.key.public_hex))
        self.assertFalse(verify_signature(body + b" ", signature, self.key.public_hex))
        self.assertFalse(verify_signature(body, signature, SigningKey.generate().public_hex))
        self.assertEqual(build.verify_mirror(self.out, self.key.public_hex), [])

    def test_unsigned_build_has_no_stale_signature(self):
        self.build()
        self.build(signing_key=None)
        self.assertFalse((self.out / "catalog.json.sig").exists())
        self.assertIn("catalog.json.sig is missing", build.verify_mirror(self.out, self.key.public_hex))

    def test_rebuild_changes_nothing(self):
        self.build()
        first = (self.out / "catalog.json").read_bytes()
        report = self.build()
        self.assertEqual(report.new_files, 0)
        self.assertEqual((self.out / "catalog.json").read_bytes(), first)
        leftovers = [p for p in self.out.rglob(".part-*")]
        self.assertEqual(leftovers, [])

    def test_verify_finds_damage(self):
        self.build()
        family = self.catalog()["families"][0]
        damaged = self.out / family["files"][0]["path"]
        damaged.write_bytes(damaged.read_bytes()[:-1] + b"!")
        (self.out / family["licenseFiles"][0]["path"]).unlink()
        problems = build.verify_mirror(self.out, None)
        self.assertEqual(len(problems), 2)
        self.assertTrue(any("does not match its hash" in p for p in problems))
        self.assertTrue(any("is missing" in p for p in problems))

    def test_one_family_and_prune(self):
        self.build()
        ubuntu = [f for f in self.catalog()["families"] if f["id"] == "ubuntu"][0]
        ubuntu_files = [f["path"] for f in ubuntu["files"]]
        self.assertTrue(all((self.out / path).is_file() for path in ubuntu_files))
        report = self.build(families=("inter",), prune=True)
        self.assertEqual([f["id"] for f in self.catalog()["families"]], ["inter"])
        self.assertGreater(report.pruned, 0)
        self.assertEqual(build.verify_mirror(self.out, self.key.public_hex), [])
        remaining = {p.relative_to(self.out).as_posix() for p in self.out.rglob("*") if p.is_file()}
        catalog = self.catalog()
        named = {f["path"] for fam in catalog["families"] for f in fam["files"] + fam["licenseFiles"]}
        named |= {fam["preview"]["path"] for fam in catalog["families"] if fam["preview"]}
        self.assertEqual(remaining - {"catalog.json", "catalog.json.sig"}, named)
        self.assertFalse(any((self.out / path).exists() for path in ubuntu_files))

    def test_unknown_commit_is_refused(self):
        with self.assertRaises(ValueError):
            self.build(commit="not-a-commit")

    @unittest.skipUnless(previews.available(), "Pillow is not installed")
    def test_previews(self):
        report = self.build()
        self.assertEqual(report.previews, 3)
        for family in self.catalog()["families"]:
            preview = family["preview"]
            self.assertEqual(preview["text"], family["name"])
            self.assertEqual(preview["height"], previews.LOGICAL_HEIGHT)
            png = (self.out / preview["path"]).read_bytes()
            self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
            width, height = struct.unpack(">II", png[16:24])
            self.assertEqual(height, previews.LOGICAL_HEIGHT * previews.SCALE)
            self.assertEqual((width + previews.SCALE - 1) // previews.SCALE, preview["width"])

    def test_without_previews(self):
        self.build(with_previews=False)
        self.assertTrue(all(f["preview"] is None for f in self.catalog()["families"]))
        self.assertFalse((self.out / "previews").exists())


class CommandLineTest(MirrorTreeCase):

    def run_cli(self, *argv):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = cli.main(list(argv))
        return code, out.getvalue() + err.getvalue()

    def test_build_needs_a_key_or_unsigned(self):
        code, text = self.run_cli("build", "--source", str(self.source), "--out", str(self.out), "--commit", COMMIT)
        self.assertEqual(code, 2)
        self.assertIn("no signing key", text)
        self.assertFalse((self.out / "catalog.json").exists())

    def test_build_and_verify(self):
        seed = self.temp / "seed"
        seed.write_text(self.key.seed_hex, encoding="ascii")
        report = self.temp / "report.json"
        code, text = self.run_cli("build", "--source", str(self.source), "--out", str(self.out), "--commit", COMMIT,
                                  "--seed-file", str(seed), "--no-previews", "--report", str(report),
                                  "--exclude", str(self.temp / "no-such-file"))
        self.assertEqual(code, 0, text)
        self.assertIn("4 families", text)          # nothing excluded with an empty exclude file
        self.assertTrue(json.loads(report.read_text(encoding="utf-8"))["signed"])
        code, text = self.run_cli("verify", "--out", str(self.out), "--public-key", self.key.public_hex)
        self.assertEqual(code, 0, text)
        code, text = self.run_cli("verify", "--out", str(self.out), "--public-key", SigningKey.generate().public_hex)
        self.assertEqual(code, 1)


class TextProtoTest(unittest.TestCase):

    def test_fields(self):
        message = textproto.parse(
            '# a comment\n'
            'name: "S\\303\\270rensen" designer: "A" "B"\n'
            'weight: 400 ratio: 1.5 negative: -2 flag: true category: SANS_SERIF\n'
            'fonts { filename: "a.ttf" }\n'
            'fonts: { filename: "b.ttf" nested < x: 1 > }\n'
            'subsets: "latin" subsets: "greek"\n'
            'list: [1, 2, 3]\n'
            'quote: "say \\"hi\\"\\n" hex: "\\x41" unicode: "\\u00e9"\n')
        self.assertEqual(textproto.first(message, "name"), "Sørensen")
        self.assertEqual(textproto.first(message, "designer"), "AB")
        self.assertEqual(textproto.first(message, "weight"), 400)
        self.assertEqual(textproto.first(message, "ratio"), 1.5)
        self.assertEqual(textproto.first(message, "negative"), -2)
        self.assertIs(textproto.first(message, "flag"), True)
        self.assertEqual(textproto.first(message, "category"), "SANS_SERIF")
        self.assertEqual([textproto.first(f, "filename") for f in message["fonts"]], ["a.ttf", "b.ttf"])
        self.assertEqual(textproto.first(textproto.first(message["fonts"][1], "nested"), "x"), 1)
        self.assertEqual(textproto.all_of(message, "subsets"), ["latin", "greek"])
        self.assertEqual(textproto.all_of(message, "list"), [1, 2, 3])
        self.assertEqual(textproto.first(message, "quote"), 'say "hi"\n')
        self.assertEqual(textproto.first(message, "hex"), "A")
        self.assertEqual(textproto.first(message, "unicode"), "é")
        self.assertIsNone(textproto.first(message, "absent"))
        self.assertEqual(textproto.all_of(message, "absent"), [])

    def test_errors(self):
        for text in ('fonts { name: "x"', 'name: "unterminated', 'name: {', '"value without a name"',
                     'name: "\\q"', 'name: "\\377"'):
            with self.assertRaises(textproto.TextProtoError, msg=text):
                textproto.parse(text)


class FontFileTest(unittest.TestCase):

    def test_a_truetype_font(self):
        data = (FONTS / "Ubuntu-R.ttf").read_bytes()
        info = fontfile.inspect_font(data)
        self.assertEqual(info.outlines, "TrueType")
        self.assertFalse(info.collection)
        self.assertFalse(info.variable)
        covered = fontfile.codepoints(data, info)
        self.assertIn(ord("A"), covered)
        self.assertIn(0x00E9, covered)       # é
        self.assertNotIn(0x0E01, covered)    # Thai ko kai
        self.assertTrue(fontfile.inspect_font((FONTS / "Inter-Variable.ttf").read_bytes()).variable)

    def test_a_collection(self):
        one = (FONTS / "Ubuntu-R.ttf").read_bytes()
        # A collection of one face: the header, then the face at offset 16.
        collection = b"ttcf" + struct.pack(">HHII", 1, 0, 1, 16) + one
        info = fontfile.inspect_font(collection)
        self.assertTrue(info.collection)
        self.assertEqual(info.face_count, 1)

    def test_refused(self):
        refused = {
            "html": b"<html><body>Not found</body></html>",
            "woff": b"wOFF" + b"\0" * 60,
            "woff2": b"wOF2" + b"\0" * 60,
            "type1": b"%!PS-AdobeFont-1.0",
            "empty": b"",
            "cut": (FONTS / "Ubuntu-R.ttf").read_bytes()[:300],
            "collection cut": b"ttcf\0\1\0\0\0\0\0\5",
        }
        for name, data in refused.items():
            with self.assertRaises(fontfile.FontFileError, msg=name):
                fontfile.inspect_font(data)


class PreviewTextTest(unittest.TestCase):

    def test_name_when_covered(self):
        self.assertEqual(previews.preview_text("Noto Sans", {ord(c) for c in "NotoSan"}), "Noto Sans")

    def test_own_letters_when_not(self):
        thai = set(range(0x0E01, 0x0E2F)) | {ord("1")}
        self.assertEqual(previews.preview_text("Noto Sans Thai", thai), "".join(chr(c) for c in range(0x0E01, 0x0E09)))

    def test_name_when_nothing_better(self):
        self.assertEqual(previews.preview_text("Symbols", {0x2600, 0x2601}), "Symbols")


if __name__ == "__main__":
    unittest.main()

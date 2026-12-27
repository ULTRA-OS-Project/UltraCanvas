#!/usr/bin/env python3
"""What scripts/locale_bundle.py packages for one application, and the rule
it stands for: a package that carries one application carries its
translations alone, never the whole media/locale folder. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does.
"""
import io
import json
import re
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import locale_bundle  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent.parent


def write(path: Path, data: dict):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data), encoding="utf-8")


class SmallLocale(unittest.TestCase):
    """Two languages, three applications, two base sets."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.locale = Path(self.tmp.name) / "locale"
        for lang in ("en", "de"):
            write(self.locale / lang / "Standard.json", {"OK": "OK"})
            write(self.locale / lang / "Mail.json", {"@bases": ["Communication"], "Inbox": "Inbox"})
            write(self.locale / lang / "Paint.json", {"@bases": ["Image"], "Brush": "Brush"})
            write(self.locale / lang / "Feedback.json", {"Send": "Send"})
            write(self.locale / lang / "base" / "Communication.json", {"Reply": "Reply"})
            write(self.locale / lang / "base" / "Image.json", {"Crop": "Crop"})

    def tearDown(self):
        self.tmp.cleanup()

    def names(self, apps, sets=()):
        return sorted(p.as_posix() for p in locale_bundle.needed_files(self.locale, apps, sets))

    def test_an_application_gets_its_set_its_bases_and_the_standard_set(self):
        self.assertEqual(self.names(["Mail"]), [
            "de/Mail.json", "de/Standard.json", "de/base/Communication.json",
            "en/Mail.json", "en/Standard.json", "en/base/Communication.json"])

    def test_a_companion_brings_its_own_bases(self):
        self.assertIn("en/base/Image.json", self.names(["Mail", "Paint"]))

    def test_an_added_set_brings_no_bases(self):
        # UltraLocalisation::Load reads the "@bases" of the application's
        # catalogue only, not of a set added with AddSet.
        names = self.names(["Mail"], ["Paint"])
        self.assertIn("en/Paint.json", names)
        self.assertNotIn("en/base/Image.json", names)

    def run_main(self, *argv):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = locale_bundle.main(["--locale", str(self.locale), *argv])
        return code, out.getvalue() + err.getvalue()

    def test_a_copy_passes_the_check_and_another_application_does_not(self):
        bundle = Path(self.tmp.name) / "bundle"
        self.assertEqual(self.run_main("--app", "Mail", "--out", str(bundle))[0], 0)
        self.assertFalse((bundle / "en" / "Paint.json").exists())
        self.assertEqual(self.run_main("--app", "Mail", "--check", str(bundle))[0], 0)
        code, text = self.run_main("--app", "Paint", "--check", str(bundle))
        self.assertEqual(code, 1)
        self.assertIn("Mail.json is not read by Paint", text)

    def test_the_whole_folder_fails_the_check(self):
        code, text = self.run_main("--app", "Mail", "--check", str(self.locale))
        self.assertEqual(code, 1)
        self.assertIn("Paint.json is not read", text)


class TheRepository(unittest.TestCase):

    def test_added_sets_match_what_the_applications_add(self):
        """Every AddSet("<Set>") in Apps/<App>/main.cpp - a call, or a loop
        over a list of names - is in ADDED_SETS under that application."""
        call = re.compile(r'AddSet\("([^"]+)"\)')
        loop = re.compile(r'for\s*\([^:]*:\s*\{([^}]*)\}\s*\)\s*\n?\s*(?:UltraCanvas::)?UltraLocalisation::AddSet\(')
        by_folder = {name.replace("-", ""): name for name in locale_bundle.ADDED_SETS}
        for main in sorted((ROOT / "Apps").glob("*/main.cpp")):
            text = main.read_text(encoding="utf-8", errors="replace")
            added = set(call.findall(text))
            for names in loop.findall(text):
                added |= set(re.findall(r'"([^"]+)"', names))
            if not added:
                continue
            app = by_folder.get(main.parent.name)
            self.assertIsNotNone(app, f"{main.relative_to(ROOT)} adds {sorted(added)}: "
                                      f"name them in ADDED_SETS (scripts/locale_bundle.py)")
            self.assertEqual(added - set(locale_bundle.ADDED_SETS[app]), set(),
                             f"{main.relative_to(ROOT)} adds sets ADDED_SETS['{app}'] lacks")

    def test_no_build_file_copies_the_whole_locale_folder(self):
        """A bundle gets its translations from ultracanvas_bundle_locale()
        (cmake/UltraCanvasLocale.cmake) or an assets.txt line 'locale <App>',
        never media/locale whole. A path into it (media/locale/<lang>/...)
        or a folder a program is told to read is fine."""
        whole = re.compile(r'media/locale(?=[\s)]|$)')
        found = []
        for path in sorted(ROOT.glob("**/CMakeLists.txt")) + sorted((ROOT / "cmake").glob("*.cmake")):
            if any(part in ("build", "third_party", "node_modules") or part.startswith("build-")
                   for part in path.relative_to(ROOT).parts):
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
                if whole.search(line.split("#", 1)[0]):
                    found.append(f"{path.relative_to(ROOT)}:{number}: {line.strip()}")
        for path in sorted((ROOT / "Apps").glob("*/android/assets.txt")):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                entry = line.split("#", 1)[0].strip()
                if entry == "media/locale" or entry.startswith("media/locale/"):
                    found.append(f"{path.relative_to(ROOT)}:{number}: {entry}")
        self.assertEqual(found, [], "use ultracanvas_bundle_locale() or 'locale <App>' instead")

    def test_chatcube_gets_its_own_catalogues_only(self):
        names = {p.name for p in locale_bundle.needed_files(locale_bundle.LOCALE, ["ChatCube"])}
        self.assertEqual(names, {"ChatCube.json", "Standard.json"})


if __name__ == "__main__":
    unittest.main()

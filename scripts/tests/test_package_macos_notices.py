#!/usr/bin/env python3
"""package-macos.sh: every app bundle carries THIRD_PARTY_LICENSES.md, and an
app cut out of the suite (UltraCanvasStart, a store package) keeps it, though
its Docs/ and most of its media/ go. build_app_bundle and the start of
build_standalone_app are taken out of the script and run in bash with stand-ins
for what needs a Mac, so none is needed. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent.parent / "package-macos.sh"
NOTICES = "THIRD_PARTY_LICENSES.md"

# What build_app_bundle calls and this test does not look at.
STAND_INS = """
find_built_exe() { echo "$SCRIPT_DIR/build/$1"; }
app_without_latex() { true; }
ultranet_plugins_of() { true; }
copy_media() { mkdir -p "$1/fonts" "$1/videos"; }
generate_icns() { true; }
generate_plist() { true; }
write_app_entitlements() { true; }
bundle_dylibs() { true; }
strip_binaries() { true; }
install_name_tool() { true; }
"""


def function(name):
    found = re.search(rf"^{name}\(\) \{{\n.*?^\}}\n", SCRIPT.read_text(encoding="utf-8"), re.M | re.S)
    assert found, f"{name} is not in package-macos.sh"
    return found.group(0)


class Notices(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        for name in (NOTICES, "Docs/README.md", "media/fonts/Sans.ttf", "build/Texter"):
            file = self.root / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(f"{name}\n", encoding="utf-8")
        (self.root / "build/Texter").chmod(0o755)

    def run_bash(self, *lines):
        program = "\n".join((
            "set -e -o pipefail", f'SCRIPT_DIR="{self.root}"', 'BUILD_DIR="$SCRIPT_DIR/build"',
            'SUITE_DIR="$SCRIPT_DIR/dist/UltraCanvas"', 'SHARED_FW="$SUITE_DIR/Frameworks"',
            'APP_FW_REF="@executable_path/../../../Frameworks"', "VERSION=1.2.3",
            "BUILT_APPS=()", STAND_INS) + lines)
        return subprocess.run(["bash", "-c", program], text=True, capture_output=True, timeout=60)

    def bundle(self):
        return self.run_bash(function("build_app_bundle"),
                             'build_app_bundle Texter Texter org.ultraos.texter icon.png category ""')

    def test_a_bundle_carries_the_notices(self):
        run = self.bundle()
        self.assertEqual(run.returncode, 0, run.stderr)
        carried = self.root / "dist/UltraCanvas/Texter.app/Contents/Resources" / NOTICES
        self.assertEqual(carried.read_text(encoding="utf-8"), f"{NOTICES}\n")

    def test_no_bundle_without_the_notices(self):
        (self.root / NOTICES).unlink()
        self.assertNotEqual(self.bundle().returncode, 0)

    def test_an_app_on_its_own_keeps_them(self):
        self.assertEqual(self.bundle().returncode, 0)
        # Up to the closure over its dylibs, which only a Mac can read.
        start = function("build_standalone_app").split("    # The closure:")
        self.assertEqual(len(start), 2, "build_standalone_app has no closure comment to cut at")
        run = self.run_bash(start[0] + "}", 'build_standalone_app Texter "$SCRIPT_DIR/alone" fonts')
        self.assertEqual(run.returncode, 0, run.stderr)
        resources = self.root / "alone/Texter.app/Contents/Resources"
        self.assertEqual({entry.name for entry in resources.iterdir()}, {NOTICES, "media"})
        self.assertEqual({entry.name for entry in (resources / "media").iterdir()}, {"fonts"})


if __name__ == "__main__":
    unittest.main()

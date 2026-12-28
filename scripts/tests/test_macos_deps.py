#!/usr/bin/env python3
"""scripts/macos-deps.sh when it only downloads: vcpkg ends such a run with
success whatever is missing, so the script has to read which source is, or CI
saves an incomplete cache as a complete one. Run with stand-ins for vcpkg, git,
uname and the seeding script - nothing is downloaded and no Mac is needed:

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does on every change under
scripts/tests.
"""
import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "macos-deps.sh"
COMMIT = re.search(r"^VCPKG_COMMIT=([0-9a-f]{40})", SCRIPT.read_text(encoding="utf-8"), re.M).group(1)

# How each port ends in a run that builds nothing (from a CI log).
STOPPED = """CMake Error at scripts/cmake/vcpkg_execute_required_process.cmake:23 (message):
  This command cannot be executed in Download Mode.

  Halting portfile execution.
"""
BLOCKED = """pixman-pixman-pixman-0.46.4.tar.gz.4957.part: error: download from https://gitlab.freedesktop.org/pixman had an unexpected hash
CMake Error at scripts/cmake/vcpkg_download_distfile.cmake:134 (message):
  Download failed, halting portfile.
"""
NO_GIT = """CMake Error at scripts/cmake/vcpkg_execute_required_process.cmake:112 (message):
    Command failed: /usr/bin/git fetch https://aomedia.googlesource.com/aom 10aece4157eb79315da205f39e19bf6ab3ee30d0 --depth 1 -n
    Working Directory: /w/buildtrees/aom/src
    Error code: 128
"""


def building(port, how, features=""):
    return (f"Building {port}{features}:arm64-osx-ultracanvas@1.2.3#1...\n{how}\n"
            f"Downloaded sources for {port}{features}:arm64-osx-ultracanvas@1.2.3#1\n")


class OnlyDownloads(unittest.TestCase):
    def run_script(self, log, status=0, **settings):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "log").write_text(log)
            stand_ins = {
                "bin/uname": 'case "$1" in -s) echo Darwin ;; *) echo arm64 ;; esac',
                "bin/git": f"echo {COMMIT}",
                "bin/python3": f'printf "%s\\n" "$@" > "{root}/seeded"; exit 1',
                "vcpkg/vcpkg": f'cat "{root}/log"; exit {status}',
            }
            for name, text in stand_ins.items():
                path = root / name
                path.parent.mkdir(exist_ok=True)
                path.write_text(f"#!/bin/sh\n{text}\n")
                path.chmod(0o755)
            environment = {k: v for k, v in os.environ.items()
                           if k not in ("MACOSX_DEPLOYMENT_TARGET", "UC_MACOS_ARCH", "VCPKG_DOWNLOADS",
                                        "X_VCPKG_ASSET_SOURCES", "UC_VCPKG_KEEP_GOING")}
            environment.update(PATH=f"{root}/bin:{os.environ['PATH']}", UC_VCPKG_ROOT=f"{root}/vcpkg",
                               UC_DEPS_INSTALL_ROOT=f"{root}/installed", UC_VCPKG_ONLY_DOWNLOADS="1", **settings)
            done = subprocess.run(["bash", str(SCRIPT)], env=environment, capture_output=True, text=True, timeout=60)
            self.seeded = (root / "seeded").read_text().replace(str(root), "ROOT").split("\n")
            return done

    def test_a_complete_run_succeeds(self):
        done = self.run_script(building("zlib", STOPPED) + building("cairo", STOPPED, "[core,x11]"))
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("macos-deps: every source downloaded", done.stderr)

    def test_a_missing_source_fails_the_run_and_is_named(self):
        done = self.run_script(building("zlib", STOPPED) + building("pixman", BLOCKED) + building("cairo", STOPPED))
        self.assertEqual(done.returncode, 1)
        self.assertIn("not every source downloaded, missing: pixman \n", done.stderr)
        self.assertNotIn("every source downloaded\n", done.stderr)

    def test_a_source_taken_with_git_counts_too(self):
        done = self.run_script(building("aom", NO_GIT, "[core]") + building("pixman", BLOCKED) + building("zbar", STOPPED))
        self.assertEqual(done.returncode, 1)
        self.assertIn("missing: aom pixman \n", done.stderr)

    def test_a_failure_of_vcpkg_itself_still_fails(self):
        self.assertEqual(self.run_script(building("zlib", STOPPED), status=1).returncode, 1)

    def test_the_mirrors_fill_the_asset_cache_when_there_is_one(self):
        self.run_script("", X_VCPKG_ASSET_SOURCES="clear;x-azurl,file:///w/.vcpkg/asset-cache/,,readwrite")
        self.assertIn("vcpkg_seed_gnu_sources.py", self.seeded[0])
        self.assertEqual(self.seeded[self.seeded.index("--asset-cache") + 1], "/w/.vcpkg/asset-cache/")
        self.assertNotIn("--downloads", self.seeded)

    def test_the_mirrors_fill_the_downloads_folder_otherwise(self):
        self.run_script("", X_VCPKG_ASSET_SOURCES="clear;x-azurl,https://cache.example.com/,,read")
        self.assertEqual(self.seeded[self.seeded.index("--downloads") + 1], "ROOT/vcpkg/downloads")
        self.run_script("", VCPKG_DOWNLOADS="/elsewhere")
        self.assertEqual(self.seeded[self.seeded.index("--downloads") + 1], "/elsewhere")


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""The sysroot scripts try again when only downloads failed (vcpkg-install.sh).

Runs each script - iOS and Android - with a vcpkg of its own, whose output is
what vcpkg printed on pull request #1622: gitlab.freedesktop.org refused
pixman's source with a 429, and cairo could not be built without it. The iOS
script gets a uname and an xcrun too, the Android script an NDK.
"""

import os
import pathlib
import subprocess
import tempfile
import unittest

SCRIPTS = pathlib.Path(__file__).resolve().parents[1]
TRIPLET = "arm64-ios-simulator-ultracanvas"

REFUSED = f"""\
Building pixman:{TRIPLET}@0.46.4#1...
Attempt 1 of 3, retrying download.
error: curl operation failed with response code 429.
CMake Error at scripts/cmake/vcpkg_download_distfile.cmake:134 (message):
  Download failed, halting portfile.
error: building pixman:{TRIPLET} failed with: BUILD_FAILED
Building cairo[core,fontconfig]:{TRIPLET}@1.18.6...
error: building cairo:{TRIPLET} failed with: CASCADED_DUE_TO_MISSING_DEPENDENCIES
"""
BROKEN = f"""\
Building zlib:{TRIPLET}@1.3.1...
CMake Error at scripts/cmake/vcpkg_execute_build_process.cmake:134 (message):
error: building zlib:{TRIPLET} failed with: BUILD_FAILED
"""


class IosCase(unittest.TestCase):
    script = ["ios-bootstrap-sysroot.sh", "simulator"]
    sysroot = "UC_IOS_SYSROOT"
    triplet = TRIPLET

    def bootstrap(self, *runs: str) -> tuple[int, int, str, str]:
        """Exit status, vcpkg's runs, stdout and stderr, when vcpkg prints and
        fails with each of `runs` in turn and succeeds after them."""
        with tempfile.TemporaryDirectory() as tmp:
            home = pathlib.Path(tmp)
            tools, vcpkg = home / "tools", home / "vcpkg"
            tools.mkdir()
            vcpkg.mkdir()
            for i, text in enumerate(runs, 1):
                (home / f"run{i}").write_text(text, encoding="utf-8")
            for path, body in (
                    (tools / "uname", 'case "$1" in -m) echo arm64 ;; *) echo Darwin ;; esac'),
                    (tools / "xcrun", "echo /sdk"),
                    (vcpkg / "vcpkg", f"""\
echo run >> "{home}/runs"
n=$(wc -l < "{home}/runs" | tr -d ' ')
if [ -f "{home}/run$n" ]; then cat "{home}/run$n"; exit 1; fi
mkdir -p "{home}/sysroot/{self.triplet}/lib/pkgconfig\"""")):
                path.write_text(f"#!/bin/sh\n{body}\n", encoding="utf-8")
                path.chmod(0o755)
            ndk = home / "ndk"
            (ndk / "build/cmake").mkdir(parents=True)
            (ndk / "build/cmake/android.toolchain.cmake").touch()
            env = {**os.environ, "PATH": f"{tools}{os.pathsep}{os.environ['PATH']}", "VCPKG_ROOT": str(vcpkg),
                   self.sysroot: str(home / "sysroot"), "ANDROID_NDK_HOME": str(ndk),
                   "UC_NET_ATTEMPTS": "3", "UC_NET_RETRY_DELAY": "0"}
            done = subprocess.run(["bash", str(SCRIPTS / self.script[0]), *self.script[1:]], env=env, capture_output=True, text=True, timeout=60)
            return done.returncode, len((home / "runs").read_text().splitlines()), done.stdout, done.stderr

    def test_a_refused_download_is_asked_for_again(self):
        status, runs, out, err = self.bootstrap(REFUSED, REFUSED)
        self.assertEqual((status, runs), (0, 3), err)
        self.assertIn(f"/sysroot/{self.triplet}\n", out)

    def test_one_that_stays_refused_ends_the_run_and_is_named(self):
        status, runs, _, err = self.bootstrap(*[REFUSED] * 5)
        self.assertEqual((status, runs), (1, 3))
        self.assertIn("ports that failed to build: pixman", err)

    def test_a_library_that_does_not_compile_is_not_built_again(self):
        for output in (BROKEN, REFUSED + BROKEN, BROKEN + REFUSED):
            status, runs, _, err = self.bootstrap(output)
            self.assertEqual((status, runs), (1, 1))
            self.assertIn("zlib", err)

    def test_nothing_is_repeated_when_all_is_well(self):
        self.assertEqual(self.bootstrap()[:2], (0, 1))

    def test_stdout_is_the_scripts_own(self):
        self.assertNotIn("Building", self.bootstrap(REFUSED)[2])


class AndroidCase(IosCase):
    script = ["android-bootstrap-sysroot.sh", "arm64-v8a"]
    sysroot = "UC_ANDROID_SYSROOT"
    triplet = "arm64-android"


if __name__ == "__main__":
    unittest.main()

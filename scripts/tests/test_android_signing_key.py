#!/usr/bin/env python3
"""The Android signing key: scripts/android-make-signing-key.sh writes a key
the packaging script can read and never a second one, and the workflows give
it to main's builds alone. Needs openssl. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import base64
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SCRIPT = ROOT / "scripts" / "android-make-signing-key.sh"
ANDROID = (ROOT / ".github/workflows/android-build.yml").read_text(encoding="utf-8")
BUILD = (ROOT / ".github/workflows/build.yml").read_text(encoding="utf-8")


def make(folder):
    return subprocess.run(["bash", str(SCRIPT), str(folder)], capture_output=True, text=True)


@unittest.skipUnless(shutil.which("openssl"), "openssl not found")
class MakeKey(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)

    def test_key_opens_with_its_password_and_is_not_printed(self):
        folder = self.tmp / "key"
        run = make(folder)
        self.assertEqual(run.returncode, 0, run.stderr)
        keystore = (folder / "ANDROID_KEYSTORE.txt").read_text()
        password = (folder / "ANDROID_KEYSTORE_PASSWORD.txt").read_text()
        self.assertNotIn(password, run.stdout + run.stderr)
        self.assertNotIn(keystore, run.stdout + run.stderr)
        self.assertEqual((folder / "ANDROID_KEYSTORE.txt").stat().st_mode & 0o077, 0)
        p12 = self.tmp / "key.p12"
        p12.write_bytes(base64.b64decode(keystore, validate=True))
        read = subprocess.run(["openssl", "pkcs12", "-in", str(p12), "-nodes",
                               "-passin", f"pass:{password}"], capture_output=True, text=True)
        self.assertEqual(read.returncode, 0, read.stderr)
        self.assertEqual(read.stdout.count("BEGIN PRIVATE KEY"), 1)
        self.assertEqual(read.stdout.count("BEGIN CERTIFICATE"), 1)
        # The two public files are that certificate's, and nothing secret.
        certificate = (folder / "certificate.pem").read_text()
        self.assertIn(certificate.strip(), read.stdout)
        self.assertNotIn("PRIVATE", certificate)
        fingerprint = (folder / "fingerprint.txt").read_text().strip()
        self.assertRegex(fingerprint, r"^([0-9A-F]{2}:){31}[0-9A-F]{2}$")
        self.assertIn(fingerprint, run.stdout)

    def test_an_existing_folder_is_left_alone(self):
        folder = self.tmp / "key"
        folder.mkdir()
        self.assertNotEqual(make(folder).returncode, 0)
        self.assertEqual(list(folder.iterdir()), [])

    def test_never_inside_a_repository(self):
        subprocess.run(["git", "init", "-q", str(self.tmp)], check=True)
        run = make(self.tmp / "key")
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("git repository", run.stderr)
        self.assertFalse((self.tmp / "key").exists())


class Workflows(unittest.TestCase):
    def test_only_main_gets_the_key(self):
        """Every use of the two secrets is the main-only expression, or a
        question whether they are set."""
        uses = [line.strip() for line in ANDROID.splitlines() if "secrets.ANDROID_" in line]
        given = [u for u in uses if not u.startswith("HAVE_KEY:")]
        # Each packaging step gets both.
        self.assertEqual(len(given), 2 * ANDROID.count("scripts/android-package-apk.sh --abi"))
        for use in given:
            name = use.split(":")[0]
            self.assertEqual(use, f"{name}: ${{{{ github.ref == 'refs/heads/main' "
                                  f"&& secrets.{name} || '' }}}}")

    def test_the_release_attaches_what_the_run_uploads(self):
        """Each APK the publish job downloads is an artifact a building job
        uploads for arm64-v8a, and the packaging README names it."""
        publish = ANDROID.split("  publish-apks:\n")[1].split("\n  # The demo, run")[0]
        apps = re.findall(r"name: (\w+)-arm64-v8a$", publish, re.M)
        self.assertEqual(sorted(apps), ["ChatCube", "MobilePC", "QRreader", "UltraAlbum"])
        readme = (ROOT / "UltraCanvas/OS/Android/packaging/README.md").read_text(encoding="utf-8")
        for app in apps:
            self.assertIn(f"          name: {app}-${{{{ matrix.abi }}}}\n", ANDROID)
            manifest = (ROOT / f"Apps/{app}/android/AndroidManifest.xml").read_text(encoding="utf-8")
            package = re.search(r'package="([^"]+)"', manifest).group(1)
            self.assertIn(f"| `{app}-Android-arm64.apk` | {app} | `{package}` |", readme)

    def test_no_emulator_runs_for_a_release(self):
        """A release's run builds arm64-v8a alone: an emulator job, which
        installs the x86_64 APK, would find none and turn the run red."""
        jobs = re.findall(r"^  (emulator[\w-]*):\n(.*?)^    runs-on:", ANDROID, re.M | re.S)
        self.assertGreaterEqual(len(jobs), 5)
        for name, head in jobs:
            condition = re.search(r"^    if: (.*)$", head, re.M).group(1)
            self.assertIn("!inputs.release", condition, name)

    def test_the_release_starts_a_run_with_inputs_it_has(self):
        call = re.search(r"gh workflow run android-build\.yml.*\\\n(.*)", BUILD)
        self.assertIsNotNone(call)
        inputs = ANDROID.split("  workflow_dispatch:\n    inputs:\n")[1].split("  schedule:")[0]
        for name in re.findall(r"-f (\w+)=", call.group(1)):
            self.assertRegex(inputs, rf"(?m)^      {name}:$")


if __name__ == "__main__":
    unittest.main()

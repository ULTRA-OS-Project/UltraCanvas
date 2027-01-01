#!/usr/bin/env python3
"""What scripts/upload-sdk-website.sh leaves on the server: the archives with
their SHA256SUMS, LATEST and each platform's LATEST-<OS>-<arch>, which
UltraCanvasStart offers a newer SDK by. The script runs as it is; a stand-in
sftp does its batches on a local folder. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "upload-sdk-website.sh"

# The commands the script's batches use. As sftp -b does, it echoes each, ends
# at the first that fails without a leading '-', and refuses to rename over a
# file that is there.
SFTP = r'''#!{python}
import os, shlex, shutil, sys
for line in open(sys.argv[sys.argv.index("-b") + 1]):
    print("sftp> " + line, end="")
    may_fail = line.startswith("-")
    command, *args = shlex.split(line.lstrip("-"))
    try:
        if command in ("put", "get"):
            shutil.copyfile(*args)
        elif command == "rm":
            os.remove(args[0])
        elif command == "mkdir":
            os.mkdir(args[0])
        elif command == "rename":
            if os.path.exists(args[1]):
                raise OSError("Failure")
            os.rename(*args)
        elif command == "ls":
            for name in sorted(os.listdir(args[-1])):
                print(os.path.join(args[-1], name))
        else:
            sys.exit("not in the stand-in: " + line)
    except OSError as e:
        print(e, file=sys.stderr)
        if not may_fail:
            sys.exit(1)
'''

ALL = ("Linux-x86_64.tar.xz", "Linux-arm64.tar.xz", "Windows-x86_64.zip", "Windows-arm64.zip")
MAC = ("MacOS-arm64.tar.gz",)


@unittest.skipIf(os.name == "nt" or not shutil.which("sha256sum"), "needs bash and sha256sum")
class Upload(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.pub = self.root / "pub"
        self.pub.mkdir()
        (self.root / "bin").mkdir()
        sftp = self.root / "bin" / "sftp"
        sftp.write_text(SFTP.replace("{python}", sys.executable))
        sftp.chmod(0o755)

    def script(self, *args, code=0):
        done = subprocess.run(
            ["bash", str(SCRIPT), *map(str, args)], capture_output=True, text=True,
            env={**os.environ, "PATH": f"{self.root / 'bin'}{os.pathsep}{os.environ['PATH']}",
                 "ULTRAOS_SFTP_HOST": "host", "ULTRAOS_SFTP_USER": "user", "ULTRAOS_SFTP_DIR": f"{self.pub}/",
                 "ULTRAOS_SFTP_KEY": "key", "ULTRAOS_SFTP_KNOWN_HOSTS": "host"})
        self.assertEqual(done.returncode, code, done.stdout + done.stderr)
        return done.stdout + done.stderr

    def upload(self, version, platforms=ALL, *options):
        archives = self.root / f"archives-{len(list(self.root.iterdir()))}"
        archives.mkdir()
        for platform in platforms:
            name, _, kind = platform.partition(".")
            system, arch = name.split("-")
            (archives / f"UltraCanvas-SDK-{system}-{version}-{arch}.{kind}").write_text(f"{version} {platform}")
        return self.script(*options, archives, version)

    def latest(self):
        """What each LATEST file on the server names."""
        self.assertEqual([p.name for p in self.pub.rglob("*.part")], [])
        return {p.name.removeprefix("LATEST").removeprefix("-"): p.read_text().strip()
                for p in self.pub.glob("LATEST*")}

    def listed(self, version):
        return [line.split()[1] for line in (self.pub / version / "SHA256SUMS").read_text().splitlines()]

    def test_each_platform_has_the_newest_version_that_has_its_archive(self):
        self.upload("0.9.9")
        self.upload("0.9.9", MAC, "--keep-latest")
        everything = {"": "0.9.9", "Linux-x86_64": "0.9.9", "Linux-arm64": "0.9.9", "Windows-x86_64": "0.9.9",
                      "Windows-arm64": "0.9.9", "MacOS-arm64": "0.9.9"}
        self.assertEqual(self.latest(), everything)
        self.assertEqual(len(self.listed("0.9.9")), 5)
        # A version without a macOS archive leaves the Macs' where it is.
        self.upload("0.9.10")
        self.assertEqual(self.latest(), {**{p: "0.9.10" for p in everything}, "MacOS-arm64": "0.9.9"})

    def test_an_older_version_moves_nothing_back(self):
        self.upload("0.9.10")
        out = self.upload("0.9.9")
        self.assertIn("LATEST stays 0.9.10: it is newer than 0.9.9", out)
        self.assertEqual(set(self.latest().values()), {"0.9.10"})
        # But is the newest for a platform that had none (the macOS run of
        # 0.9.9 ending after 0.9.10 came out).
        self.upload("0.9.9", MAC, "--keep-latest")
        self.assertEqual((self.latest()["MacOS-arm64"], self.latest()[""]), ("0.9.9", "0.9.10"))

    def test_archives_added_to_a_version_leave_latest_alone(self):
        self.upload("0.9.9")
        self.upload("0.9.10", MAC, "--keep-latest")
        self.assertEqual((self.latest()["MacOS-arm64"], self.latest()[""]), ("0.9.10", "0.9.9"))

    def test_going_back_takes_every_platform_away_from_the_bad_version(self):
        self.upload("0.9.8", ALL + MAC)
        self.upload("0.9.9")
        self.upload("0.9.10", ALL + MAC)
        # 0.9.9 has no macOS archive: a Mac is offered none, not the bad one.
        out = self.script("--latest", "0.9.9")
        self.assertIn("LATEST-MacOS-arm64", out)
        self.assertEqual(self.latest(), {p: "0.9.9" for p in ("", "Linux-x86_64", "Linux-arm64",
                                                              "Windows-x86_64", "Windows-arm64")})
        self.script("--latest", "0.9.8")
        self.assertEqual((self.latest()["MacOS-arm64"], set(self.latest().values())), ("0.9.8", {"0.9.8"}))
        # An older one of a platform the version lacks is as good as it was.
        self.script("--latest", "0.9.9")
        self.assertEqual((self.latest()["MacOS-arm64"], self.latest()[""]), ("0.9.8", "0.9.9"))

    def test_only_a_version_that_is_there_can_be_the_newest(self):
        self.assertIn("upload 0.9.9 first", self.script("--latest", "0.9.9", code=1))
        self.assertEqual(self.latest(), {})

    def test_an_application_keeps_its_own_latest(self):
        installers = self.root / "installers"
        installers.mkdir()
        for version in ("0.10.9", "0.10.8"):
            (installers / f"UltraMail-Setup-Windows-{version}-x86_64.exe").write_text(version)
            self.script("--app", "UltraMail", installers, version)
        app = self.pub / "apps" / "UltraMail"
        self.assertEqual((app / "LATEST").read_text(), "0.10.9\n")
        self.assertEqual((app / "UltraMail-Setup-Windows-x86_64.exe").read_text(), "0.10.9")
        self.assertEqual(self.latest(), {})


if __name__ == "__main__":
    unittest.main()

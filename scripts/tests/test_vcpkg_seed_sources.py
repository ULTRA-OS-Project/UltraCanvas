#!/usr/bin/env python3
"""What scripts/vcpkg_seed_gnu_sources.py puts in place for vcpkg: the archive
gitlab.freedesktop.org would send, made from a tag on a git mirror, when it is
the file the port's SHA512 stands for - and nothing otherwise. The mirrors are
repositories made here; nothing is downloaded. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does on every change under
scripts/tests.
"""
import contextlib
import hashlib
import importlib.util
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().parent.parent / "vcpkg_seed_gnu_sources.py"
spec = importlib.util.spec_from_file_location("vcpkg_seed_gnu_sources", SCRIPT)
seed = importlib.util.module_from_spec(spec)
sys.modules["vcpkg_seed_gnu_sources"] = seed
spec.loader.exec_module(seed)

# As vcpkg's freetype port has it: the tag is made from the version.
PORTFILE = """string(REPLACE "." "-" VERSION_HYPHEN "${VERSION}")

vcpkg_from_gitlab(
    GITLAB_URL https://gitlab.freedesktop.org/
    OUT_SOURCE_PATH SOURCE_PATH
    REPO freetype/freetype
    REF "VER-${VERSION_HYPHEN}"
    SHA512  @SHA512@
    HEAD_REF master
    PATCHES
        fix-exports.patch
        ${SUBPIXEL_RENDERING_PATCH}
)
"""
NAME = "gitlab.freedesktop.org/freetype/freetype"
FILE = "freetype-freetype-VER-2-14-3.tar.gz"


def git(repo, *arguments, **options):
    environment = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1",
                       GIT_COMMITTER_DATE="2026-01-02T03:04:05Z", GIT_AUTHOR_DATE="2026-01-02T03:04:05Z")
    return subprocess.run(["git", "-C", str(repo), "-c", "user.name=t", "-c", "user.email=t@example.com",
                           *arguments], env=environment, check=True, capture_output=True, **options).stdout


class SeedFromGitMirrors(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.mirror = self.repository("mirror", "int right;\n")
        self.other = self.repository("other", "int changed;\n")
        # What GitLab sends: `git archive` of the tag through GNU gzip.
        tar = git(self.mirror, "archive", "--format=tar", "--prefix=freetype-VER-2-14-3/", "VER-2-14-3")
        self.archive = subprocess.run([seed.gnu_gzip(), "-n"], input=tar, capture_output=True, check=True).stdout
        self.sha512 = hashlib.sha512(self.archive).hexdigest()
        port = self.root / "vcpkg/ports/freetype"
        port.mkdir(parents=True)
        (port / "vcpkg.json").write_text(json.dumps({"name": "freetype", "version": "2.14.3"}))
        (port / "portfile.cmake").write_text(PORTFILE.replace("@SHA512@", self.sha512))
        (self.root / "manifest").mkdir()
        (self.root / "manifest/vcpkg.json").write_text(json.dumps({"dependencies": ["freetype"]}))

    def repository(self, name, text):
        repo = self.root / name
        repo.mkdir()
        git(repo, "init", "-q")
        (repo / "a.c").write_text(text)
        git(repo, "add", "a.c")
        git(repo, "commit", "-q", "-m", "one")
        git(repo, "tag", "-a", "-m", "release", "VER-2-14-3")
        return repo

    def run_script(self, mirrors, *place, gzips=None):
        """Runs the script with these mirrors for freetype; its messages."""
        arguments = ["seed", "--vcpkg-root", str(self.root / "vcpkg"), "--manifest", str(self.root / "manifest"),
                     *(place or ("--downloads", str(self.root / "downloads")))]
        said = io.StringIO()
        with mock.patch.object(seed, "GIT_MIRRORS", {NAME: [str(m) for m in mirrors]}), \
                mock.patch.object(seed, "GZIPS", gzips or seed.GZIPS), \
                mock.patch.object(sys, "argv", arguments), contextlib.redirect_stderr(said):
            self.assertEqual(seed.main(), 0)
        return said.getvalue()

    def files(self, folder):
        return sorted(p.name for p in (self.root / folder).iterdir())

    def test_the_archive_lands_in_the_downloads_folder_under_vcpkgs_name(self):
        said = self.run_script([self.mirror])
        self.assertIn("refs/tags/VER-2-14-3", said)
        self.assertEqual(self.files("downloads"), [FILE])
        self.assertEqual((self.root / "downloads" / FILE).read_bytes(), self.archive)

    def test_an_asset_cache_gets_it_under_its_hash(self):
        self.run_script([self.mirror], "--asset-cache", str(self.root / "assets"))
        self.assertEqual(self.files("assets"), [self.sha512])

    def test_a_mirror_with_other_contents_or_none_is_passed_over(self):
        said = self.run_script([self.other, self.root / "nowhere", self.mirror])
        self.assertIn("gave another file", said)
        self.assertIn("nowhere refs/tags/VER-2-14-3 failed", said)
        self.assertEqual((self.root / "downloads" / FILE).read_bytes(), self.archive)

    def test_nothing_is_left_behind_when_no_mirror_has_it(self):
        said = self.run_script([self.other, self.root / "nowhere"])
        self.assertIn("no mirror had it; vcpkg will try itself", said)
        self.assertEqual(self.files("downloads"), [])

    def test_what_is_there_is_not_fetched_again_and_a_wrong_file_is(self):
        self.run_script([self.mirror])
        self.assertIn("already there", self.run_script([self.root / "nowhere"]))
        (self.root / "downloads" / FILE).write_text("<html>please prove you are human</html>")
        self.run_script([self.mirror])
        self.assertEqual((self.root / "downloads" / FILE).read_bytes(), self.archive)

    def test_without_gnu_gzip_it_is_left_to_vcpkg(self):
        apple = self.root / "apple-gzip"
        apple.write_text("#!/bin/sh\necho 'Apple gzip 479.140.2'\n")
        apple.chmod(0o755)
        said = self.run_script([self.mirror], gzips=[str(apple), str(self.root / "no-such-gzip")])
        self.assertIn("needs GNU gzip", said)
        self.assertEqual(self.files("downloads"), [])

    def test_a_gitlab_repository_without_mirrors_is_left_to_vcpkg(self):
        with mock.patch.object(seed, "GIT_MIRRORS", {}):
            self.assertEqual(seed.gitlab_archives(self.root / "vcpkg/ports/freetype"), [])


if __name__ == "__main__":
    unittest.main()

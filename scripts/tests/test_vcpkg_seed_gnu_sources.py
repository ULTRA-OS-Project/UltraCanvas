#!/usr/bin/env python3
"""What scripts/vcpkg_seed_gnu_sources.py reads from a port: a GNU archive's
mirrors, and a gitlab.freedesktop.org archive's GitHub mirrors under the file
name vcpkg_from_gitlab gives it; and where it puts what they send: nothing is
downloaded here. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does.
"""
import contextlib
import hashlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import vcpkg_seed_gnu_sources as seed  # noqa: E402

SHA = "c3b6b0cc4b428c9c647ab2148386901dfd315273b68051940e8fea6010d46fdd2913467c3ef58be0d499b8e2ef5a0f1a4cc5e739756155587f4f7dff08ef9695"
FREETYPE = f'''
string(REPLACE "." "-" VERSION_HYPHEN "${{VERSION}}")

vcpkg_from_gitlab(
    GITLAB_URL https://gitlab.freedesktop.org/
    OUT_SOURCE_PATH SOURCE_PATH
    REPO freetype/freetype
    REF "VER-${{VERSION_HYPHEN}}"
    SHA512  {SHA}
    HEAD_REF master
    PATCHES
        fix-exports.patch
)
'''


class GitLabMirrors(unittest.TestCase):

    def port(self, name, version, portfile):
        directory = Path(self.tmp.name) / name
        directory.mkdir()
        (directory / "vcpkg.json").write_text(json.dumps({"name": name, "version": version}))
        (directory / "portfile.cmake").write_text(portfile)
        return directory

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def test_freetype_comes_from_github_first_under_vcpkgs_file_name(self):
        found = seed.gitlab_archives(self.port("freetype", "2.14.3", FREETYPE))
        self.assertEqual(found, [(
            "freetype-freetype-VER-2-14-3.tar.gz", SHA,
            ["https://github.com/freetype/freetype/archive/VER-2-14-3.tar.gz",
             "https://gitlab.freedesktop.org/freetype/freetype/-/archive/VER-2-14-3/freetype-VER-2-14-3.tar.gz"])])

    def test_fontconfig_whose_ref_is_the_version(self):
        portfile = (FREETYPE.replace("freetype/freetype", "fontconfig/fontconfig")
                    .replace('REF "VER-${VERSION_HYPHEN}"', "REF ${VERSION}"))
        found = seed.gitlab_archives(self.port("fontconfig", "2.17.1", portfile))
        self.assertEqual([(f, u[0]) for f, _, u in found], [(
            "fontconfig-fontconfig-2.17.1.tar.gz",
            "https://github.com/fontconfig/fontconfig/archive/2.17.1.tar.gz")])

    def test_pixman_has_two_copies_before_gitlab(self):
        portfile = (FREETYPE.replace("freetype/freetype", "pixman/pixman")
                    .replace('REF "VER-${VERSION_HYPHEN}"', 'REF "pixman-${VERSION}"'))
        found = seed.gitlab_archives(self.port("pixman", "0.46.4", portfile))
        self.assertEqual(found, [(
            "pixman-pixman-pixman-0.46.4.tar.gz", SHA,
            ["https://github.com/NoMercy-CI-Mirrors/pixman/archive/pixman-0.46.4.tar.gz",
             "https://github.com/sailfishos-mirror/pixman/archive/pixman-0.46.4.tar.gz",
             "https://gitlab.freedesktop.org/pixman/pixman/-/archive/pixman-0.46.4/pixman-pixman-0.46.4.tar.gz"])])

    def test_a_mirror_keeps_the_repositorys_name(self):
        # GitHub names the archive's folder after the repository: under
        # another name it is another file.
        for repository, mirrors in seed.GITLAB_MIRRORS.items():
            for mirror in mirrors:
                self.assertEqual(mirror.split("/")[1], repository.split("/")[1])

    def test_a_repository_without_a_known_mirror_is_left_to_vcpkg(self):
        portfile = FREETYPE.replace("freetype/freetype", "cairo/cairo")
        self.assertEqual(seed.gitlab_archives(self.port("cairo", "1.18.4", portfile)), [])

    def test_another_gitlab_host_is_left_to_vcpkg(self):
        portfile = FREETYPE.replace("gitlab.freedesktop.org", "gitlab.gnome.org")
        self.assertEqual(seed.gitlab_archives(self.port("freetype", "2.14.3", portfile)), [])


class WhereTheArchivesGo(unittest.TestCase):
    ARCHIVE = b"freetype's archive"

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.sha512 = hashlib.sha512(self.ARCHIVE).hexdigest()
        port = self.root / "vcpkg/ports/freetype"
        port.mkdir(parents=True)
        (port / "vcpkg.json").write_text(json.dumps({"name": "freetype", "version": "2.14.3"}))
        (port / "portfile.cmake").write_text(FREETYPE.replace(SHA, self.sha512))
        (self.root / "vcpkg.json").write_text(json.dumps({"dependencies": ["freetype"]}))

    def run_script(self, option, answers):
        """The script with a server that has these answers by host; the files left."""
        def fetch(url, target):
            answer = answers.get(url.split("/")[2])
            if answer is None:
                raise OSError(url)
            Path(target).write_bytes(answer)

        arguments = ["seed", "--vcpkg-root", str(self.root / "vcpkg"), "--manifest", str(self.root),
                     option, str(self.root / "place")]
        with mock.patch.object(seed, "fetch", fetch), mock.patch.object(sys, "argv", arguments), \
                contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(seed.main(), 0)
        return {p.name: p.read_bytes() for p in (self.root / "place").iterdir()}

    def test_the_downloads_folder_has_them_by_file_name(self):
        self.assertEqual(self.run_script("--downloads", {"github.com": self.ARCHIVE}),
                         {"freetype-freetype-VER-2-14-3.tar.gz": self.ARCHIVE})

    def test_an_asset_cache_has_them_by_hash(self):
        self.assertEqual(self.run_script("--asset-cache", {"github.com": self.ARCHIVE}), {self.sha512: self.ARCHIVE})

    def test_a_page_in_the_archives_place_is_not_kept(self):
        page = b"<html>please prove you are human</html>"
        self.assertEqual(self.run_script("--asset-cache", {"gitlab.freedesktop.org": page}), {})
        self.assertEqual(self.run_script("--asset-cache", {"github.com": page, "gitlab.freedesktop.org": self.ARCHIVE}),
                         {self.sha512: self.ARCHIVE})


if __name__ == "__main__":
    unittest.main()

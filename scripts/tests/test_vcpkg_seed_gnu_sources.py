#!/usr/bin/env python3
"""What scripts/vcpkg_seed_gnu_sources.py reads from a port: a GNU archive's
mirrors, and a gitlab.freedesktop.org archive's GitHub mirror under the file
name vcpkg_from_gitlab gives it. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does.
"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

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

    def test_a_repository_without_a_known_mirror_is_left_to_vcpkg(self):
        portfile = FREETYPE.replace("freetype/freetype", "pixman/pixman")
        self.assertEqual(seed.gitlab_archives(self.port("pixman", "0.46.4", portfile)), [])

    def test_another_gitlab_host_is_left_to_vcpkg(self):
        portfile = FREETYPE.replace("gitlab.freedesktop.org", "gitlab.gnome.org")
        self.assertEqual(seed.gitlab_archives(self.port("freetype", "2.14.3", portfile)), [])


if __name__ == "__main__":
    unittest.main()

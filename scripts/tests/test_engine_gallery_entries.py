#!/usr/bin/env python3
"""The gallery entries made of a release's engine archives."""

import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "engine_gallery_entries.py"


def entries(*names):
    with tempfile.TemporaryDirectory() as folder:
        for name in names:
            (pathlib.Path(folder) / name).write_bytes(name.encode())
        run = subprocess.run([sys.executable, str(SCRIPT), "--dir", folder, "--url-base", "https://example.org/r/"],
                             capture_output=True, text=True, check=True)
        return json.loads(run.stdout)


class EngineGalleryEntries(unittest.TestCase):
    def test_first_build_has_the_engines_version_only(self):
        made = entries("sd-server-master-1352-400a530-r1-win-x64-vulkan.zip",
                       "sd-server-master-1352-400a530-r1-macos-arm64-metal.tar.gz")
        self.assertEqual(made["version"], "master-1352-400a530")
        self.assertEqual([b["platform"] for b in made["bundles"]], ["macos-arm64", "win-x64"])
        self.assertEqual(made["bundles"][0]["minOs"], "13.3")
        for bundle in made["bundles"]:
            self.assertNotIn("version", bundle)

    def test_a_rebuild_has_a_version_of_its_own(self):
        made = entries("sd-server-master-1352-400a530-r2-linux-x64-vulkan.tar.gz")
        self.assertEqual(made["version"], "master-1352-400a530")
        bundle = made["bundles"][0]
        self.assertEqual(bundle["version"], "master-1352-400a530-r2")
        self.assertEqual(bundle["url"],
                         "https://example.org/r/sd-server-master-1352-400a530-r2-linux-x64-vulkan.tar.gz")
        self.assertEqual(bundle["size"], len("sd-server-master-1352-400a530-r2-linux-x64-vulkan.tar.gz"))


if __name__ == "__main__":
    unittest.main()

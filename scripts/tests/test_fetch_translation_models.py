"""scripts/fetch_translation_models.py: the list it reads from the engine, the
copy it makes for a further address, and asking one address after another."""

import contextlib
import hashlib
import io
import os
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir))
import fetch_translation_models as models  # noqa: E402


def entry(name, remote, content):
    return name, remote, len(content), hashlib.sha256(content).hexdigest()


class FetchTranslationModelsTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = pathlib.Path(folder.name)
        self.server = self.folder / "server"
        self.server.mkdir()
        (self.server / "1.bin").write_bytes(b"model")
        (self.server / "2.spm").write_bytes(b"words")
        self.list = {"de-en": [entry("model.bin", "1.bin", b"model"), entry("vocab.spm", "2.spm", b"words")]}

    def test_reads_the_engine_s_own_list(self):
        addresses, listed = models.read_models()
        self.assertTrue(all(address.startswith("https://") and " " not in address for address in addresses))
        for direction, files in listed.items():
            language = direction.removeprefix("en-").removesuffix("-en")
            self.assertIn(f"{language}-en", listed)
            self.assertIn(f"en-{language}", listed)
            # One vocabulary for both languages, or one for each.
            self.assertIn([name for name, *_ in files],
                          (["model.bin", "vocab.spm"], ["model.bin", "srcvocab.spm", "trgvocab.spm"]))
        self.assertIn("zh-Hans-en", listed)

    def test_reads_several_addresses(self):
        source = self.folder / "Models.cpp"
        source.write_text('{"de-en", "model.bin",\n "1.bin",\n 5, "' + "a" * 64 + '"},\n'
                          'constexpr const char* kMirrors[] = {\n    // Ours, "the first".\n'
                          '    "https://one.example/a",\n    "https://two.example/"\n    "b",\n};\n')
        addresses, _ = models.read_models(source)
        self.assertEqual(addresses, ["https://one.example/a", "https://two.example/b"])

    def test_the_first_address_is_our_release(self):
        addresses, _ = models.read_models()
        self.assertRegex(models.release_tag(addresses), r"^translation-models-r\d+$")
        self.assertGreater(len(addresses), 1)       # and there is another for the day it is not reached
        with self.assertRaises(RuntimeError):
            models.release_tag(addresses[1:])

    def test_copy(self):
        have = self.folder / "have"
        (have / "de-en").mkdir(parents=True)
        (have / "de-en" / "model.bin").write_bytes(b"model")
        (have / "de-en" / "vocab.spm").write_bytes(b"damaged")      # so this one is downloaded
        with contextlib.redirect_stderr(io.StringIO()) as said:
            made = models.make_copy(self.folder / "copy", [(self.folder / "gone").as_uri(), self.server.as_uri()],
                                    self.list, have)
        self.assertEqual(made, (2, 10))
        self.assertIn("asking the next", said.getvalue())
        self.assertEqual((self.folder / "copy" / "2.spm").read_bytes(), b"words")
        sums = (self.folder / "copy" / "SHA256SUMS").read_text().splitlines()
        self.assertEqual(sums, [f"{sha256}  {remote}" for _, remote, _, sha256 in self.list["de-en"]])
        self.assertIn("Mozilla Public License 2.0", (self.folder / "copy" / "README.txt").read_text())

    def test_a_wrong_file_is_not_kept(self):
        (self.server / "1.bin").write_bytes(b"other")
        with self.assertRaises(RuntimeError):
            models.make_copy(self.folder / "copy", [self.server.as_uri()], self.list)
        self.assertFalse((self.folder / "copy" / "1.bin").exists())


if __name__ == "__main__":
    unittest.main()

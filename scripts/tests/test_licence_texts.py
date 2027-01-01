#!/usr/bin/env python3
"""THIRD_PARTY_LICENSES.md, which every package carries, ends with the licences
that ask for their own text with every copy. They may not be changed, so each is
held to the published file byte for byte, form feeds included: an editor or a
merge that touches one fails here.
"""
import hashlib
import re
import unittest
from pathlib import Path

NOTICES = Path(__file__).resolve().parents[2] / "THIRD_PARTY_LICENSES.md"

# sha256 of the text as published: LGPL-2.1, LGPL-3 and GPL-3 of
# https://www.gnu.org/licenses/ as Debian's common-licenses has them (the first
# is MariaDB Connector/C's COPYING.LIB too), AGPL-3 as MuPDF's COPYING.
TEXTS = {
    "GNU Lesser General Public License, version 2.1":
        "dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551",
    "GNU Lesser General Public License, version 3":
        "e3a994d82e644b03a792a930f574002658412f62407f5fee083f2555c5f23118",
    "GNU General Public License, version 3":
        "3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986",
    "GNU Affero General Public License, version 3":
        "57c8ff33c9c0cfc3ef00e650a1cc910d7ee479a8bc509f6c9209a7c2a11399d6",
}


class LicenceTexts(unittest.TestCase):
    def test_each_is_there_word_for_word(self):
        notices = NOTICES.read_bytes().decode("utf-8")
        found = {title: hashlib.sha256(text.encode("utf-8")).hexdigest()
                 for title, text in re.findall(r"\n### ([^\n]+)\n\n```text\n(.*?)```\n", notices, re.S)}
        self.assertEqual(found, TEXTS)


if __name__ == "__main__":
    unittest.main()

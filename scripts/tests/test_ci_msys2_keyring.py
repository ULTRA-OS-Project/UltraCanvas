#!/usr/bin/env python3
"""scripts/ci-msys2-keyring.sh makes a keyring again only when it is not whole.

Runs the script with a gpg, gpgconf and pacman-key of its own. A keyring here
is a folder with a trustdb.gpg and a file `keys` that holds what gpg lists of
it; each `pacman-key --init` and `--populate` makes the next one of a list.
"""

import os
import pathlib
import subprocess
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parents[1] / "ci-msys2-keyring.sh"

WHOLE = "pub:f:4096:1:AAAA:\npub:f:4096:1:BBBB:\n"
UNSIGNED = "pub:f:4096:1:AAAA:\npub:-:4096:1:BBBB:\n"
EXPIRED = "pub:e:4096:1:AAAA:\npub:f:4096:1:BBBB:\n"
NO_KEYS = ""          # --init worked, --populate did not
NO_TRUSTDB = None     # gpg died in --init, as on pull request #1649


class KeyringCase(unittest.TestCase):
    def check(self, *keyrings) -> tuple[int, int, str]:
        """Exit status, keyrings made and output, when the first of `keyrings`
        is there at the start and each new one is the next of them."""
        with tempfile.TemporaryDirectory() as tmp:
            home = pathlib.Path(tmp)
            tools, ring = home / "tools", home / "gnupg"
            tools.mkdir()
            (home / "trusted").write_text("AAAA:4:\nBBBB:4:\n", encoding="utf-8")
            for i, keys in enumerate(keyrings):
                made = home / f"ring{i}"
                made.mkdir()
                (made / "pubring.gpg").touch()
                if keys is not NO_TRUSTDB:
                    (made / "trustdb.gpg").write_text("x", encoding="utf-8")
                    (made / "keys").write_text(keys, encoding="utf-8")
            (home / "ring0").rename(ring)
            for name, body in (
                    ("gpg", f'[ -s "{ring}/keys" ] || exit 2\ncat "{ring}/keys"'),
                    ("gpgconf", "exit 0"),
                    ("pacman-key", f"""\
case "$*" in *--init*) ;; *) exit 0 ;; esac
[ -e "{ring}" ] && {{ echo "made on top of the old one"; exit 1; }}
echo made >> "{home}/made"
mv "{home}/ring$(wc -l < "{home}/made" | tr -d ' ')" "{ring}\"""")):
                (tools / name).write_text(f"#!/bin/sh\n{body}\n", encoding="utf-8")
                (tools / name).chmod(0o755)
            env = {**os.environ, "PATH": f"{tools}{os.pathsep}{os.environ['PATH']}",
                   "UC_PACMAN_GPGDIR": str(ring), "UC_PACMAN_TRUSTED": str(home / "trusted")}
            # -e and pipefail: how setup-msys2's wrapper starts bash.
            done = subprocess.run(["bash", "-eo", "pipefail", str(SCRIPT)], env=env,
                                  capture_output=True, text=True, timeout=60)
            made = home / "made"
            count = len(made.read_text().splitlines()) if made.exists() else 0
            return done.returncode, count, done.stdout + done.stderr

    def test_a_whole_keyring_is_left_alone(self):
        code, made, out = self.check(WHOLE)
        self.assertEqual((code, made), (0, 0), out)
        self.assertNotIn("::warning::", out)

    def test_an_expired_key_is_no_reason_to_make_it_again(self):
        code, made, out = self.check(EXPIRED)
        self.assertEqual((code, made), (0, 0), out)

    def test_a_keyring_gpg_died_in_is_made_again(self):
        code, made, out = self.check(NO_TRUSTDB, WHOLE)
        self.assertEqual((code, made), (0, 1), out)
        self.assertIn("no trust database", out)

    def test_missing_and_unsigned_keys_are_noticed(self):
        for keys, words in ((NO_KEYS, "is missing"), (UNSIGNED, "is not signed")):
            code, made, out = self.check(keys, WHOLE)
            self.assertEqual((code, made), (0, 1), out)
            self.assertIn(words, out)

    def test_a_new_one_that_fails_too_is_made_again(self):
        code, made, out = self.check(NO_TRUSTDB, NO_TRUSTDB, NO_KEYS, WHOLE)
        self.assertEqual((code, made), (0, 3), out)

    def test_it_gives_up_after_three(self):
        code, made, out = self.check(NO_TRUSTDB, NO_KEYS, NO_KEYS, NO_KEYS)
        self.assertEqual((code, made), (1, 3), out)
        self.assertIn("still not whole after 3", out)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""package-macos.sh: a signature that got no timestamp from Apple is tried
again, any other signing error ends the run at once. The two functions are
taken out of the script and run in bash with a codesign and a sleep made for
the test, so no Mac and no certificate is needed. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent.parent / "package-macos.sh"

NO_SERVICE = "The timestamp service is not available."
NO_TIMESTAMP = "A timestamp was expected but was not found."

# Answers with the lines of $ANSWERS one after the other: "ok", or the
# message to fail with, printed as codesign does - after the file's path.
# It notes its arguments, one call a line, in $CALLS.
FAKE_CODESIGN = r"""#!/bin/bash
echo "$*" >> "$CALLS"
answer=$(sed -n "$(wc -l < "$CALLS" | tr -d ' ')p" "$ANSWERS")
target="${@: -1}"
echo "$target: replacing existing signature" >&2
[ "$answer" = ok ] && exit 0
echo "$target: $answer" >&2
exit 3
"""
FAKE_SLEEP = '#!/bin/bash\necho "$1" >> "$SLEEPS"\n'


def function(name):
    text = SCRIPT.read_text(encoding="utf-8")
    found = re.search(rf"^{name}\(\) \{{\n.*?^\}}\n", text, re.M | re.S)
    assert found, f"{name} is not in package-macos.sh"
    return found.group(0)


class SigningRetry(unittest.TestCase):
    def sign(self, answers, call="sign_code Texter.app", do_sign="true", attempts=None):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            for name, text in (("codesign", FAKE_CODESIGN), ("sleep", FAKE_SLEEP)):
                (folder / name).write_text(text, encoding="utf-8")
                (folder / name).chmod(0o755)
            (folder / "answers").write_text("\n".join(answers) + "\n", encoding="utf-8")
            for name in ("calls", "sleeps"):
                (folder / name).write_text("", encoding="utf-8")
            environment = dict(os.environ, PATH=f"{folder}:{os.environ['PATH']}",
                               ANSWERS=str(folder / "answers"), CALLS=str(folder / "calls"),
                               SLEEPS=str(folder / "sleeps"))
            environment.pop("SIGN_ATTEMPTS", None)
            if attempts:
                environment["SIGN_ATTEMPTS"] = str(attempts)
            # The options package-macos.sh runs with, and a line after the
            # call that only a run that went on reaches.
            program = "\n".join(("set -e -x -o pipefail", f"DO_SIGN={do_sign}", 'IDENTITY="Test ID"',
                                 function("sign_code"), function("codesign_timestamped"),
                                 call, "echo went on"))
            run = subprocess.run(["bash", "-c", program], env=environment, text=True,
                                 capture_output=True, timeout=60)
            return (run.returncode, run.stdout, (folder / "calls").read_text().splitlines(),
                    [int(line) for line in (folder / "sleeps").read_text().split()])

    def test_signed_at_once(self):
        code, output, calls, sleeps = self.sign(["ok"])
        self.assertEqual((code, len(calls), sleeps), (0, 1, []))
        self.assertEqual(calls[0], "--force --timestamp --sign Test ID --options runtime Texter.app")
        self.assertIn("Texter.app: replacing existing signature", output)
        self.assertIn("went on", output)

    def test_no_timestamp_is_tried_again(self):
        code, output, calls, sleeps = self.sign([NO_SERVICE, NO_TIMESTAMP, "ok"])
        self.assertEqual((code, len(calls), sleeps), (0, 3, [20, 35]))
        self.assertEqual(len(set(calls)), 1)
        self.assertIn(NO_SERVICE, output)
        self.assertIn("went on", output)

    def test_gives_up_after_the_last_attempt(self):
        code, output, calls, sleeps = self.sign([NO_SERVICE] * 20)
        self.assertEqual((code, len(calls)), (3, 8))
        self.assertEqual(sleeps, [20, 35, 50, 60, 60, 60, 60])
        self.assertIn("no timestamp in 8 attempts", output)
        self.assertNotIn("went on", output)

    def test_the_number_of_attempts_can_be_set(self):
        code, _, calls, sleeps = self.sign([NO_SERVICE] * 20, attempts=2)
        self.assertEqual((code, len(calls), sleeps), (3, 2, [20]))

    def test_another_error_ends_the_run_at_once(self):
        for message in ("unsealed contents present in the bundle root",
                        "errSecInternalComponent"):
            code, output, calls, sleeps = self.sign([message, "ok"])
            self.assertEqual((code, len(calls), sleeps), (3, 1, []), message)
            self.assertIn(message, output)
            self.assertNotIn("went on", output)

    def test_a_path_with_the_word_is_no_answer_about_it(self):
        code, _, calls, _ = self.sign(["errSecInternalComponent", "ok"],
                                      call="sign_code libtimestamp.dylib")
        self.assertEqual((code, len(calls)), (3, 1))

    def test_other_options_are_passed_on(self):
        _, _, calls, _ = self.sign([NO_SERVICE, "ok"],
                                   call='sign_code --entitlements "a b.entitlements" "My App.app"')
        self.assertEqual(calls, ["--force --timestamp --sign Test ID --options runtime "
                                 "--entitlements a b.entitlements My App.app"] * 2)

    def test_ad_hoc_asks_apple_nothing(self):
        code, _, calls, _ = self.sign(["ok"], do_sign="false")
        self.assertEqual((code, calls),
                         (0, ["--force --timestamp=none --options runtime --sign - Texter.app"]))

    def test_every_timestamped_signature_goes_through_the_retry(self):
        text = SCRIPT.read_text(encoding="utf-8").replace(function("codesign_timestamped"), "")
        code = [line for line in text.splitlines() if not line.lstrip().startswith("#")]
        self.assertEqual([line for line in code if re.search(r"\bcodesign\b.*--timestamp(?!=none)", line)], [])


if __name__ == "__main__":
    unittest.main()

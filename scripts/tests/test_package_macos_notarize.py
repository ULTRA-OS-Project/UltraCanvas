#!/usr/bin/env python3
"""package-macos.sh: a call to Apple's notary service or ticket service that
hangs is stopped and made again, and an upload that did not go through is
made again instead of waited for. The functions are taken out of the script
and run in bash with an xcrun and a sleep made for the test, so no Mac, no
account and no waiting is needed. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import re
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent.parent / "package-macos.sh"

# Plays the words of the next line of $ANSWERS, one line a call, as
# notarytool and stapler print them; "hang" is a call that never ends, in a
# child that keeps the output open. It notes its first arguments, one call a
# line, in $CALLS.
FAKE_XCRUN = r"""#!/bin/bash
echo "$1 $2 $3" >> "$CALLS"
for word in $(sed -n "$(wc -l < "$CALLS" | tr -d ' ')p" "$ANSWERS"); do
    case "$word" in
        id)       printf 'Submission ID received\n  id: an-id\n' ;;
        uploaded) printf 'Successfully uploaded file\n  id: an-id\n  path: /x\n' ;;
        ok)       exit 0 ;;
        fail)     echo "Error: The Internet connection appears to be offline." >&2; exit 1 ;;
        hang)     "$REAL_SLEEP" 600; exit 1 ;;
        *)        printf 'Processing complete\n  id: an-id\n  status: %s\n' "$word" ;;
    esac
done
"""
# One second is short here: a limit of the script passes in no time, a call
# that answers at once still does so before it.
FAKE_SLEEP = '#!/bin/bash\n[ "$1" = 1 ] || echo "$1" >> "$SLEEPS"\nexec "$REAL_SLEEP" 0.02\n'


def function(name):
    text = SCRIPT.read_text(encoding="utf-8")
    found = re.search(rf"^{name}\(\) [{{(]\n.*?^[}})]\n", text, re.M | re.S)
    assert found, f"{name} is not in package-macos.sh"
    return found.group(0)


@unittest.skipIf(os.name == "nt", "needs bash")
class Notarize(unittest.TestCase):
    def notarize(self, answers, call="notarize_bundle UltraCanvas.dmg", **settings):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            for name, text in (("xcrun", FAKE_XCRUN), ("sleep", FAKE_SLEEP)):
                (folder / name).write_text(text, encoding="utf-8")
                (folder / name).chmod(0o755)
            (folder / "answers").write_text("\n".join(answers) + "\n", encoding="utf-8")
            for name in ("calls", "sleeps"):
                (folder / name).write_text("", encoding="utf-8")
            real_sleep = subprocess.run(["bash", "-c", "type -P sleep"], text=True, capture_output=True).stdout.strip()
            environment = dict(os.environ, PATH=f"{folder}:{os.environ['PATH']}", REAL_SLEEP=real_sleep,
                               ANSWERS=str(folder / "answers"), CALLS=str(folder / "calls"),
                               SLEEPS=str(folder / "sleeps"), TMPDIR=str(folder), APPLE_ID="apple-id",
                               APPLE_TEAM_ID="team-id", APPLE_APP_PASSWORD="the-password", **settings)
            # The options package-macos.sh runs with, and a line after the
            # call that only a run that went on reaches.
            program = "\n".join(("set -e -x -o pipefail", *map(function, (
                "run_limited", "staple_bundle", "retry_stapler", "notarize_bundle")), call, "echo went on"))
            started = time.monotonic()
            run = subprocess.run(["bash", "-c", program], env=environment, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
            self.assertLess(time.monotonic() - started, 30)
            self.assertEqual(run.returncode == 0, "went on" in run.stdout.splitlines(), run.stderr)
            calls = [" ".join(line.split()[:2]) for line in (folder / "calls").read_text().splitlines()]
            return run.returncode, run.stdout, calls, (folder / "sleeps").read_text().split()

    SUBMIT, WAIT, STAPLE, VALIDATE = "notarytool submit", "notarytool wait", "stapler staple", "stapler validate"

    def test_accepted_at_once(self):
        code, output, calls, sleeps = self.notarize(["id uploaded Accepted", "ok", "ok"])
        self.assertEqual((code, calls, sleeps), (0, [self.SUBMIT, self.STAPLE, self.VALIDATE], []))
        self.assertIn("  Notarized: UltraCanvas.dmg", output)

    def test_a_submit_that_hangs_is_stopped_and_made_again(self):
        # 0.9.816: no answer to "initiating connection to the notary service".
        code, output, calls, sleeps = self.notarize(["hang", "id uploaded Accepted", "ok", "ok"],
                                                    NOTARY_SUBMIT_LIMIT="20")
        self.assertEqual((code, calls), (0, [self.SUBMIT, self.SUBMIT, self.STAPLE, self.VALIDATE]))
        self.assertIn("No end after 20 s, so it is stopped: xcrun notarytool submit", output)
        self.assertIn("The upload did not go through; submitting again in 30 s", output)
        self.assertNotIn("the-password", output)
        self.assertEqual(sleeps, ["2", "30"])

    def test_an_upload_that_stops_halfway_is_not_waited_for(self):
        for halfway in ("id hang", "id fail"):
            code, _, calls, _ = self.notarize([halfway, "id uploaded Accepted", "ok", "ok"], NOTARY_SUBMIT_LIMIT="20")
            self.assertEqual((code, calls), (0, [self.SUBMIT, self.SUBMIT, self.STAPLE, self.VALIDATE]), halfway)

    def test_after_the_upload_the_wait_goes_on_with_the_id(self):
        # The connection lost, and the time limit reached, while Apple works.
        for stopped in ("id uploaded fail", "id uploaded hang"):
            code, _, calls, _ = self.notarize([stopped, "fail", "Accepted", "ok", "ok"], NOTARY_SUBMIT_LIMIT="20")
            self.assertEqual((code, calls), (0, [self.SUBMIT, self.WAIT, self.WAIT, self.STAPLE, self.VALIDATE]),
                             stopped)

    def test_a_service_that_never_answers_ends_the_run(self):
        code, output, calls, _ = self.notarize(["hang"] * 4, NOTARY_SUBMIT_LIMIT="20")
        self.assertEqual((code, calls), (1, [self.SUBMIT] * 3))
        self.assertIn("ERROR: the notary service took no submission", output)

    def test_a_refused_file_ends_the_run_with_its_log(self):
        code, output, calls, _ = self.notarize(["id uploaded Invalid", "ok"])
        self.assertEqual((code, calls), (1, [self.SUBMIT, "notarytool log"]))
        self.assertIn("Notarization status is 'Invalid'", output)

    def test_a_ticket_lookup_that_hangs_is_made_again(self):
        code, _, calls, _ = self.notarize(["hang", "ok", "hang", "ok"], call="staple_bundle UltraCanvas.dmg",
                                          STAPLE_LIMIT="20")
        self.assertEqual((code, calls), (0, [self.STAPLE] * 2 + [self.VALIDATE] * 2))


if __name__ == "__main__":
    unittest.main()

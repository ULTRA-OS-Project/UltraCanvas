#!/usr/bin/env python3
"""Which release build.yml marks as GitHub's "Latest": the newest version, not
the one made last. A release build repeated because GitHub had no machine for
its macOS job (scripts/rerun_dropped_builds.py) can end after a newer one's.
The step's script is taken from the workflow file and run against a stand-in
`gh`. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import yaml

WORKFLOW = Path(__file__).resolve().parent.parent.parent / ".github" / "workflows" / "build.yml"
STEP = "Create the release and attach the SDKs and UltraCanvasStart"

# `gh api` lists the tags of $TAGS, `gh release view` knows those tags, and
# every other call is written down.
FAKE_GH = """#!/usr/bin/env bash
if [ "$1" = api ]; then
    [ -z "$TAGS" ] || printf '%s\\n' $TAGS
elif [ "$1 $2" = "release view" ]; then
    case " $TAGS " in *" $3 "*) ;; *) exit 1 ;; esac
else
    echo "$*" >> "$LOG"
fi
"""


@unittest.skipUnless(shutil.which("bash") and shutil.which("jq"), "needs bash and jq")
class Latest(unittest.TestCase):
    def publish(self, version, *tags):
        """The `gh release create` and `upload` calls the step makes."""
        steps = yaml.safe_load(WORKFLOW.read_text())["jobs"]["publish-sdk"]["steps"]
        script = next(s["run"] for s in steps if s.get("name") == STEP)
        script = script.replace("${{ github.repository }}", "owner/repo")
        self.assertNotIn("${{", script)
        with tempfile.TemporaryDirectory(prefix="release-latest-test-") as d:
            gh = Path(d) / "gh"
            gh.write_text(FAKE_GH)
            gh.chmod(0o755)
            (Path(d) / "sdk-release").mkdir()
            (Path(d) / "sdk-release" / f"UltraCanvas-SDK-Linux-{version}-x86_64.tar.xz").touch()
            log = Path(d) / "log"
            log.touch()
            env = dict(os.environ, PATH=f"{d}{os.pathsep}{os.environ['PATH']}", TAGS=" ".join(tags),
                       LOG=str(log), VERSION=version, TARGET="abc", ROWS='["ubuntu-22.04"]', PICKED="false")
            # How GitHub runs a step that names no shell.
            done = subprocess.run(["bash", "-e", "-c", script], cwd=d, env=env, capture_output=True, text=True)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
            return log.read_text().splitlines()

    def create(self, version, *tags):
        calls = [c for c in self.publish(version, *tags) if c.startswith("release create")]
        self.assertEqual(len(calls), 1)
        return calls[0]

    def test_the_newest_version_is_the_latest(self):
        self.assertIn(" --latest=true ", self.create("0.9.754", "v0.9.753", "v0.9.99"))
        self.assertIn(" --latest=true ", self.create("0.10.0", "v0.9.754"))

    def test_an_older_one_made_later_is_not(self):
        self.assertIn(" --latest=false ", self.create("0.9.753", "v0.9.754", "v0.9.99"))
        self.assertIn(" --latest=false ", self.create("0.9.99", "v0.9.100"))

    def test_the_first_release_and_other_tags(self):
        self.assertIn(" --latest=true ", self.create("0.9.754"))
        self.assertIn(" --latest=true ", self.create("0.9.754", "sysroot-2026-12", "v2-fonts"))

    def test_a_release_that_exists_keeps_its_mark(self):
        calls = self.publish("0.9.753", "v0.9.753", "v0.9.754")
        self.assertEqual([c.split()[:2] for c in calls], [["release", "upload"]])


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""What scripts/ci-pull-image.sh does when registries refuse: it takes the
image from the first source that answers, tags it with the local name, goes
round the list again after a pause when none answered, and fails only when
every round found none. A stand-in for `docker` plays the registries: it
fails a pull while the image's name is listed in FAIL_PULLS (one line a
refusal still owed), and records every call. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import stat
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "ci-pull-image.sh"

FAKE_DOCKER = """#!/usr/bin/env bash
# A stand-in for docker: `pull` fails once for each line of $FAKE_DIR/fail
# that names the image (the line is used up), `tag` fails when
# $FAKE_DIR/tag-fails exists. Every call goes to $FAKE_DIR/calls.
echo "$*" >> "$FAKE_DIR/calls"
case "$1" in
  pull)
    image="${@: -1}"
    if [ -f "$FAKE_DIR/fail" ] && grep -qxF -- "$image" "$FAKE_DIR/fail"; then
        awk -v img="$image" 'BEGIN{done=0} { if (!done && $0 == img) { done=1; next } print }' \\
            "$FAKE_DIR/fail" > "$FAKE_DIR/fail.new" && mv "$FAKE_DIR/fail.new" "$FAKE_DIR/fail"
        echo "Error response from daemon: toomanyrequests" >&2
        exit 1
    fi
    echo "$image"
    ;;
  tag)
    [ -e "$FAKE_DIR/tag-fails" ] && exit 1
    ;;
esac
exit 0
"""

MCR = "mcr.microsoft.com/mirror/docker/library/ubuntu:jammy"
ECR = "public.ecr.aws/docker/library/ubuntu:22.04"
HUB = "ubuntu:22.04"
LOCAL = "sdk-clean-ubuntu:22.04"


class PullImage(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = Path(self.dir.name)
        fake = self.root / "docker"
        fake.write_text(FAKE_DOCKER)
        fake.chmod(fake.stat().st_mode | stat.S_IXUSR)

    def tearDown(self):
        self.dir.cleanup()

    def run_script(self, *args, refusals=()):
        (self.root / "fail").write_text("".join(f"{image}\n" for image in refusals))
        env = dict(os.environ, CI_PULL_IMAGE_DOCKER=str(self.root / "docker"), FAKE_DIR=str(self.root))
        return subprocess.run(["bash", str(SCRIPT), *args], env=env, capture_output=True, text=True)

    def calls(self):
        path = self.root / "calls"
        return path.read_text().splitlines() if path.exists() else []

    def test_first_source_answers(self):
        result = self.run_script("--as", LOCAL, MCR, ECR, HUB)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.calls(), [f"pull --quiet {MCR}", f"tag {MCR} {LOCAL}"])
        self.assertIn(f"{LOCAL} is {MCR}", result.stdout)
        self.assertNotIn("::warning::", result.stdout)

    def test_a_refusing_registry_is_passed_over(self):
        # What happened on 2026-12-16, had the job had somewhere else to go.
        result = self.run_script("--as", LOCAL, HUB, ECR, refusals=[HUB])
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.calls(), [f"pull --quiet {HUB}", f"pull --quiet {ECR}", f"tag {ECR} {LOCAL}"])
        self.assertIn(f"::warning::{HUB} could not be pulled", result.stdout)
        self.assertIn(f"{LOCAL} is {ECR}", result.stdout)

    def test_a_second_round_when_none_answered(self):
        # Every source refuses once: the second round's first pull succeeds.
        result = self.run_script("--wait", "0", "--as", LOCAL, MCR, ECR, HUB, refusals=[MCR, ECR, HUB])
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.calls(), [f"pull --quiet {MCR}", f"pull --quiet {ECR}", f"pull --quiet {HUB}",
                                        f"pull --quiet {MCR}", f"tag {MCR} {LOCAL}"])
        self.assertIn("going round again", result.stdout)

    def test_fails_when_no_round_found_one(self):
        result = self.run_script("--rounds", "2", "--wait", "0", "--as", LOCAL, MCR, HUB,
                                 refusals=[MCR, HUB, MCR, HUB])
        self.assertEqual(result.returncode, 1)
        self.assertEqual(len([c for c in self.calls() if c.startswith("pull")]), 4)
        self.assertFalse([c for c in self.calls() if c.startswith("tag")])
        self.assertIn("::error::no registry served", result.stdout)

    def test_an_image_that_cannot_be_tagged_fails(self):
        (self.root / "tag-fails").write_text("")
        result = self.run_script("--as", LOCAL, MCR)
        self.assertEqual(result.returncode, 1)
        self.assertIn("could not be tagged", result.stdout)

    def test_wrong_calls(self):
        for args in ([MCR], ["--as", LOCAL], ["--as"], ["--rounds", "many", "--as", LOCAL, MCR],
                     ["--wait", "soon", "--as", LOCAL, MCR], ["--from", "x", "--as", LOCAL, MCR]):
            result = self.run_script(*args)
            self.assertEqual(result.returncode, 2, f"{args}: {result.stdout}{result.stderr}")
            self.assertEqual(self.calls(), [], f"{args} reached docker")


class WorkflowsUseIt(unittest.TestCase):
    """No job hangs on Docker Hub alone: every image the build workflow runs
    comes through ci-pull-image.sh with more than one source, or from a
    registry that is not Docker Hub."""

    def test_build_workflow(self):
        text = (SCRIPT.parent.parent / ".github" / "workflows" / "build.yml").read_text()
        self.assertNotRegex(text, r"(?m)^\s*container:\s*ubuntu:",
                            "a job container pulled straight from Docker Hub")
        # A `docker run` command (its continuation lines joined) names a
        # local tag, or a registry by host - never a bare Docker Hub name.
        commands, pending = [], ""
        for line in text.splitlines():
            stripped = line.strip()
            if stripped.startswith("#"):
                continue
            pending += " " + stripped.rstrip("\\").strip()
            if not stripped.endswith("\\"):
                commands.append(pending.strip())
                pending = ""
        runs = [c for c in commands if "docker run" in c]
        self.assertTrue(runs, "build.yml runs no container any more: this test checks nothing")
        for command in runs:
            self.assertNotRegex(command, r"(?<![\w/.-])(mariadb|mongo|ubuntu|mysql|postgres):[\w.-]+",
                                f"an image pulled straight from Docker Hub: {command}")

if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Which rows build.yml builds: the gate's `matrix` step.

macOS left the standard build on 2026-12-29: a pull request builds it with
the label ci:macos (Apple silicon and Intel), and main in its release builds.
The step's `env` is worked out here as GitHub would for the event, and its
script is run as it stands in the workflow file. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import yaml

WORKFLOW = Path(__file__).resolve().parent.parent.parent / ".github" / "workflows" / "build.yml"

LINUX, LINUX_ARM = "ubuntu-22.04", "ubuntu-22.04-arm"
WINDOWS, WINDOWS_ARM = "windows-latest", "windows-11-arm"
MACOS, MACOS_INTEL = "macos-15", "macos-15-intel"
EVERY = {LINUX, LINUX_ARM, WINDOWS, WINDOWS_ARM, MACOS, MACOS_INTEL}

LABELS = "github.event.pull_request.labels.*.name"


def evaluate(text, event, ref, labels, inputs):
    """A `${{ }}` value of the step's env. Knows the operators and functions
    that env uses, and fails on anything else."""
    names = {
        "github.event_name": event, "github.ref": ref, "true": True, "false": False,
    }

    def value(match):
        name = match.group(0)
        if name.startswith("inputs."):
            return repr(inputs.get(name[len("inputs."):], ""))
        return repr(names[name])

    m = re.fullmatch(r"\$\{\{(.*)\}\}", text.strip(), re.S)
    if not m:
        return text
    parts = re.split(r"('[^']*')", m.group(1))      # the strings stay as they are
    for i in range(0, len(parts), 2):
        code = parts[i].replace(LABELS, " LABELS ")
        code = re.sub(r"\b(?:inputs|github)\.[\w.-]+|\btrue\b|\bfalse\b", value, code)
        code = re.sub(r"!(?!=)", " not ", code.replace("&&", " and ").replace("||", " or "))
        parts[i] = code
    result = eval("".join(parts).strip(), {  # the workflow's own text, nothing from outside
        "__builtins__": {}, "LABELS": labels,
        "contains": lambda where, what: what in where,
        "toJSON": json.dumps,
        "format": lambda f, *a: f.format(*a),
    })
    return {True: "true", False: "false"}.get(result, result) if isinstance(result, bool) else str(result)


@unittest.skipUnless(shutil.which("bash"), "needs bash")
class Rows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.jobs = yaml.safe_load(WORKFLOW.read_text())["jobs"]
        cls.step = next(s for s in cls.jobs["gate"]["steps"] if s.get("id") == "matrix")

    def gate(self, event, labels=(), ref=None, **inputs):
        """The step's outputs for an event, each read as JSON."""
        ref = ref or ("refs/pull/1/merge" if event == "pull_request" else "refs/heads/main")
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        env = {k: evaluate(v, event, ref, list(labels), inputs) for k, v in self.step["env"].items()}
        with tempfile.NamedTemporaryFile("r", suffix=".out") as out:
            done = subprocess.run(["bash", "-e", "-c", self.step["run"]], capture_output=True, text=True,
                                  env=dict(os.environ, GITHUB_OUTPUT=out.name, **env))
            self.assertEqual(done.returncode, 0, done.stderr)
            return {k: json.loads(v) for k, v in (line.split("=", 1) for line in out.read().splitlines())}

    def rows(self, *args, **kwargs):
        got = self.gate(*args, **kwargs)
        self.assertEqual([r["os"] for r in got["include"]], got["os"])
        return set(got["os"])

    def test_a_pull_request_builds_no_macos(self):
        got = self.gate("pull_request")
        self.assertEqual(set(got["os"]), {LINUX, WINDOWS})
        # The rows left out still report, for a required check's sake.
        self.assertEqual(set(got["skipped"]), EVERY - {LINUX, WINDOWS})

    def test_ci_macos_adds_apple_silicon_and_intel(self):
        got = self.gate("pull_request", ["ci:macos"])
        self.assertEqual(set(got["os"]), {LINUX, WINDOWS, MACOS, MACOS_INTEL})
        self.assertEqual({r["os"]: r["arch_label"] for r in got["include"] if r["os"].startswith("macos")},
                         {MACOS: "arm64", MACOS_INTEL: "x86_64"})
        self.assertEqual(set(got["skipped"]), {LINUX_ARM, WINDOWS_ARM})

    def test_one_macos_row_has_its_own_label(self):
        self.assertEqual(self.rows("pull_request", ["ci:macos-arm64"]), {LINUX, WINDOWS, MACOS})
        self.assertEqual(self.rows("pull_request", ["ci:macos-intel"]), {LINUX, WINDOWS, MACOS_INTEL})

    def test_ci_distro_adds_the_arm_rows_and_no_macos(self):
        self.assertEqual(self.rows("pull_request", ["ci:distro"]), {LINUX, WINDOWS, LINUX_ARM, WINDOWS_ARM})
        self.assertEqual(self.rows("pull_request", ["ci:distro", "ci:macos"]), EVERY)

    def test_other_labels_change_no_row(self):
        self.assertEqual(self.rows("pull_request", ["ci:ios", "ci:UltraFIBU", "bug"]), {LINUX, WINDOWS})

    def test_a_release_build_has_macos_arm64(self):
        self.assertEqual(self.rows("push"), {LINUX, LINUX_ARM, WINDOWS, MACOS})
        self.assertEqual(self.rows("workflow_dispatch", release=True), EVERY - {MACOS_INTEL})
        self.assertEqual(self.rows("workflow_dispatch", release=True, intel=True), EVERY)

    def test_a_dispatch_by_hand_has_macos_when_it_asks(self):
        branch = {"ref": "refs/heads/claude/some-branch"}
        self.assertEqual(self.rows("workflow_dispatch", **branch), {LINUX, LINUX_ARM, WINDOWS})
        self.assertEqual(self.rows("workflow_dispatch", macos__arm64=True, macos__intel=True, **branch),
                         {MACOS, MACOS_INTEL})

    def test_the_mac_app_store_upload_has_its_row(self):
        self.assertIn(MACOS, self.rows("workflow_dispatch", mac__app__store=True))
        self.assertEqual(self.rows("workflow_dispatch", mac__app__store=True, macos__arm64=True), {MACOS})

    def test_the_cache_warm_up_builds_the_intel_row_alone(self):
        got = self.gate("schedule")
        self.assertEqual((got["os"], got["skipped"], got["sdk_linux"]), ([MACOS_INTEL], [], []))

    def test_a_left_out_macos_row_names_its_label(self):
        run = self.jobs["build-skipped"]["steps"][0]["run"]
        for row in (MACOS, MACOS_INTEL):
            done = subprocess.run(["bash", "-e", "-c", run.replace("${{ matrix.os }}", row)],
                                  capture_output=True, text=True, check=True)
            self.assertIn("ci:macos (both macOS rows)", done.stdout)


if __name__ == "__main__":
    unittest.main()

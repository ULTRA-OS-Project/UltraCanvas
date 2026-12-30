#!/usr/bin/env python3
"""Which rows build.yml builds: the gate's `matrix` step.

macOS left the standard build on 2026-12-29: a pull request builds it with
the label ci:macos (Apple silicon and Intel), and a release in a run of its
own, which the release build starts once the other platforms are published
(the release-macos job) - of versions that follow each other quickly only
for the newest (the concurrency group).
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
FOLD = "github-actions[bot]"        # the actor of the release build changelog-fold.yml dispatches

LABELS = "github.event.pull_request.labels.*.name"


def evaluate(text, event, ref, labels, inputs, **github):
    """A `${{ }}` value of the step's env. Knows the operators and functions
    that env uses, and fails on anything else."""
    names = {
        "github.event_name": event, "github.ref": ref, "true": True, "false": False,
        **{f"github.{name}": value for name, value in github.items()},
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
        "startsWith": lambda text, start: text.startswith(start),
        "toJSON": json.dumps,
        "format": lambda f, *a: f.format(*a),
    })
    return {True: "true", False: "false"}.get(result, result) if isinstance(result, bool) else str(result)


@unittest.skipUnless(shutil.which("bash"), "needs bash")
class Rows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        workflow = yaml.safe_load(WORKFLOW.read_text())
        cls.jobs, cls.concurrency = workflow["jobs"], workflow["concurrency"]
        cls.inputs = workflow[True]["workflow_dispatch"]["inputs"]     # `on:` is YAML's true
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

    def test_a_release_build_waits_for_no_mac(self):
        self.assertEqual(self.rows("push"), {LINUX, LINUX_ARM, WINDOWS})
        for more in ({}, {"intel": True}):
            self.assertEqual(self.rows("workflow_dispatch", release=True, **more),
                             {LINUX, LINUX_ARM, WINDOWS, WINDOWS_ARM})

    def dispatch(self, event="workflow_dispatch", actor=FOLD, version="0.9.816", out=("v0.9.815", "v0.9.816"),
                 **inputs):
        """The inputs, as text, of the macOS run a release build of `version`
        starts, or None. `out` are the releases there are by then, or None
        when GitHub does not say."""
        job = self.jobs["release-macos"]
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        value = lambda text: evaluate(text, event, "refs/heads/main", [], inputs, actor=actor)
        if value(job["if"]) != "true":
            return None
        step = job["steps"][0]
        self.assertEqual(step["env"]["VERSION"], "${{ needs.publish-sdk.outputs.version }}")
        env = {k: value(v) for k, v in step["env"].items() if k in ("ARM64", "INTEL", "NEWEST_ONLY")}
        with tempfile.TemporaryDirectory() as bin_dir:
            gh = Path(bin_dir) / "gh"
            listing = "exit 1" if out is None else "printf '%s\\n' " + " ".join(out)
            gh.write_text(f'#!/bin/sh\nif [ "$1" = api ]; then {listing}; else echo "gh $*"; fi\n')
            gh.chmod(0o755)
            done = subprocess.run(["bash", "-e", "-c", step["run"]], capture_output=True, text=True, check=True,
                                  env=dict(os.environ, PATH=f"{bin_dir}{os.pathsep}{os.environ['PATH']}",
                                           REPO="owner/repo", SHA="abc", VERSION=version, **env))
        if not done.stdout.startswith("gh "):
            self.assertTrue(done.stdout.startswith("::notice::"), done.stdout)
            return None
        self.assertTrue(done.stdout.startswith("gh workflow run build.yml --repo owner/repo --ref main "))
        asked = dict(re.findall(r"-f ([\w-]+)=(\S+)", done.stdout))
        self.assertLessEqual(set(asked), set(self.inputs))
        self.assertEqual((asked.pop("release"), asked.pop("sha")), ("true", "abc"))
        return asked

    def started(self, *args, **kwargs):
        """The rows of the macOS run a release build starts, or None."""
        asked = self.dispatch(*args, **kwargs)
        return asked and {name for name, on in asked.items() if on == "true" and name != "newest-only"}

    def group(self, event="workflow_dispatch", head_ref="", ref_name="main", **inputs):
        """The concurrency group of a run."""
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        github = {"workflow": "Build", "head_ref": head_ref, "ref_name": ref_name,
                  "event.action": "", "event.label.name": ""}
        return re.sub(r"\$\{\{.*?\}\}", lambda m: evaluate(m.group(0), event, "refs/heads/main", [], inputs, **github),
                      self.concurrency["group"])

    def test_a_release_starts_its_macos_run_once_it_is_out(self):
        self.assertEqual(self.jobs["release-macos"]["needs"], "publish-sdk")
        self.assertEqual(self.started("push"), {"macos-arm64"})
        self.assertEqual(self.started(release=True), {"macos-arm64"})
        self.assertEqual(self.started(release=True, intel=True), {"macos-arm64", "macos-intel"})
        # The release build made macOS arm64 itself, for the Mac App Store.
        self.assertIsNone(self.started(release=True, mac__app__store=True))

    def test_a_version_that_a_newer_one_overtook_starts_none(self):
        # 0.9.812 came out seven minutes after 0.9.813 on 2026-12-30.
        out = ("v0.9.813", "v0.9.812", "v0.9.99", "nightly")
        self.assertIsNone(self.dispatch(version="0.9.812", out=out))
        self.assertIsNone(self.dispatch("push", actor="someone", version="0.9.812", out=out))
        for version, there in (("0.9.813", out), ("0.9.814", out), ("0.9.813", ()), ("0.9.813", None),
                               ("0.10.0", out), ("0.9.100", ("v0.9.99", "v0.9.100"))):
            with self.subTest(version=version, out=there):
                self.assertEqual(self.dispatch(version=version, out=there)["newest-only"], "true")

    def test_what_a_person_asked_for_is_always_started(self):
        out = ("v0.9.813", "v0.9.812")
        for asked in ({"actor": "someone"}, {"intel": True}, {"actor": "someone", "intel": True}):
            with self.subTest(asked=asked):
                got = self.dispatch(version="0.9.812", out=out, release=True, **asked)
                self.assertEqual((got["macos-arm64"], got["newest-only"]), ("true", "false"))

    def test_the_macos_runs_of_releases_take_turns(self):
        # GitHub keeps one running and one waiting run of a group, the newest.
        mac = dict(release=True, macos__arm64=True)
        turns = {self.group(sha=sha, newest__only=True, **mac) for sha in ("abc", "def")}
        self.assertEqual(len(turns), 1)
        self.assertIn("github.ref != 'refs/heads/main'", self.concurrency["cancel-in-progress"])
        # Nothing else is in it: a release build, a push, the warm-up, rows a
        # person picked, for a version or not.
        others = [self.group(sha="abc", release=True), self.group("push"), self.group("schedule"),
                  self.group(sha="abc", **mac), self.group(sha="def", **mac), self.group(macos__arm64=True)]
        self.assertEqual(len(set(others)), len(others))
        self.assertFalse(turns & set(others))

    def test_that_run_builds_macos_alone_and_starts_no_other(self):
        for picked in ({"macos__arm64": True}, {"macos__arm64": True, "macos__intel": True}):
            self.assertEqual(self.rows("workflow_dispatch", release=True, **picked),
                             {MACOS} if len(picked) == 1 else {MACOS, MACOS_INTEL})
            self.assertIsNone(self.started(release=True, **picked))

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

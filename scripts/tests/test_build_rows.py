#!/usr/bin/env python3
"""Which rows build.yml builds: the gate's `matrix` step.

macOS left the standard build on 2026-12-29: a pull request builds it with
the label ci:macos (Apple silicon and Intel), and a release in a run of its
own, which the release build starts once the other platforms are published
(the release-macos job).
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


def evaluate(text, event, ref, labels, inputs, steps=None, **github):
    """A `${{ }}` value of the step's env. Knows the operators and functions
    that env uses, and fails on anything else. `steps` are the outputs of the
    steps before it; one that did not run has none."""
    names = {
        "github.event_name": event, "github.ref": ref, "true": True, "false": False,
        **{"github." + name.replace("__", "."): value for name, value in github.items()},
    }

    def value(match):
        name = match.group(0)
        if name.startswith("inputs."):
            return repr(inputs.get(name[len("inputs."):], ""))
        if name.startswith("steps."):
            return repr((steps or {}).get(name[len("steps."):], ""))
        return repr(names[name])

    m = re.fullmatch(r"\$\{\{(.*)\}\}", text.strip(), re.S)
    if not m:
        return text
    parts = re.split(r"('[^']*')", m.group(1))      # the strings stay as they are
    for i in range(0, len(parts), 2):
        code = parts[i].replace(LABELS, " LABELS ")
        code = re.sub(r"\b(?:inputs|github|steps)\.[\w.-]+|\btrue\b|\bfalse\b", value, code)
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
        cls.jobs = yaml.safe_load(WORKFLOW.read_text())["jobs"]
        cls.step = next(s for s in cls.jobs["gate"]["steps"] if s.get("id") == "matrix")

    def gate(self, event, labels=(), ref=None, server_only="", **inputs):
        """The step's outputs for an event, each read as JSON."""
        ref = ref or ("refs/pull/1/merge" if event == "pull_request" else "refs/heads/main")
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        steps = {"changes.outputs.server_only": server_only}
        env = {k: evaluate(v, event, ref, list(labels), inputs, steps) for k, v in self.step["env"].items()}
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

    def begins(self, job, event="pull_request", **outputs):
        """Whether `job` runs after a gate with these outputs."""
        condition = re.sub(r"needs\.gate\.outputs\.(\w+)", lambda m: repr(outputs.get(m.group(1), "")),
                           self.jobs[job]["if"])
        return evaluate("${{" + condition + "}}", event, "refs/pull/1/merge", [], {}) == "true"

    def test_server_packages_alone_build_nothing(self):
        got = self.gate("pull_request", server_only="true")
        self.assertEqual((got["os"], got["include"], got["sdk_linux"]), ([], [], []))
        self.assertEqual(set(got["skipped"]), EVERY)       # every row still reports
        outputs = {"pending": "false", "server_only": "true",
                   **{name: json.dumps(value) for name, value in got.items()}}
        # GitHub fails a run whose matrix has no entries.
        self.assertFalse(self.begins("build", **outputs))
        self.assertFalse(self.begins("sdk-linux", **outputs))
        self.assertFalse(self.begins("android-check", **outputs))
        self.assertTrue(self.begins("build-skipped", **outputs))

    def test_every_other_pull_request_builds(self):
        for server_only in ("false", ""):       # "": the step did not run
            got = self.gate("pull_request", server_only=server_only)
            self.assertEqual(set(got["os"]), {LINUX, WINDOWS})
            outputs = {"pending": "false", "server_only": server_only,
                       **{name: json.dumps(value) for name, value in got.items()}}
            for job in ("build", "sdk-linux", "android-check", "build-skipped"):
                self.assertTrue(self.begins(job, **outputs), job)

    def test_only_a_pull_request_is_asked_what_it_changes(self):
        # On main a waiting run is replaced by the next push's, which has to
        # build what the replaced one was to build.
        steps = self.jobs["gate"]["steps"]
        ids = [s.get("id") for s in steps]
        self.assertLess(ids.index("changes"), ids.index("matrix"))
        changes = steps[ids.index("changes")]
        self.assertEqual(changes["if"], "github.event_name == 'pull_request'")
        self.assertIn("scripts/ci_server_only.py", changes["run"])
        self.assertEqual(self.jobs["gate"]["outputs"]["server_only"], "${{ steps.changes.outputs.server_only }}")

    def started(self, event="workflow_dispatch", files=None, on="main", out=("v1.2.3",), tagged="abc",
                compared="ahead", builds=(), assets=(), **inputs):
        """The inputs of the macOS run a release build of v1.2.3 starts, or
        None. `files` is which build.yml main, the version's commit (abc) and
        its tag have; `on` is the ref the run has to be started on; `out` are
        the releases there are. The tag is on the commit `tagged`, which is
        `compared` to abc and had the Build runs `builds`: (title, who
        started it, status, conclusion); `assets` are in the release."""
        job = self.jobs["release-macos"]
        files = files or {"main": "same", "abc": "same", "v1.2.3": "same"}
        value = lambda text: evaluate(text, event, "refs/heads/main", [], inputs)
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        if value(job["if"]) != "true":
            return None
        step = job["steps"][0]
        env = {k: value(v) for k, v in step["env"].items() if k in ("ARM64", "INTEL")}
        with tempfile.TemporaryDirectory() as bin_dir:
            gh = Path(bin_dir) / "gh"
            answers = "".join(f"*'/contents/.github/workflows/build.yml?ref={ref} --jq .sha') echo {file};;\n"
                              for ref, file in files.items())
            (Path(bin_dir) / "runs").write_text(json.dumps({"workflow_runs": [
                {"display_title": title, "actor": {"login": who}, "status": status, "conclusion": conclusion}
                for title, who, status, conclusion in builds]}))
            answers += f"*/commits/v1.2.3*) echo {tagged};;\n" if tagged else ""
            answers += f"*/compare/abc...{tagged}*) echo {compared};;\n"
            answers += (f"*/runs?*head_sha={tagged}*) for query; do :; done; "
                        f"jq -r \"$query\" {bin_dir}/runs;;\n")
            answers += f"*/releases/tags/v1.2.3*) printf '%s\\n' {' '.join(assets)};;\n"
            answers += f"*/releases*) printf '%s\\n' {' '.join(out)};;\n"
            gh.write_text(f'#!/bin/sh\ncase "$*" in\n{answers}api*) exit 1;;\n*) echo "gh $*";;\nesac\n')
            gh.chmod(0o755)
            done = subprocess.run(["bash", "-e", "-c", step["run"]], capture_output=True, text=True, check=True,
                                  env=dict(os.environ, PATH=f"{bin_dir}{os.pathsep}{os.environ['PATH']}",
                                           REPO="owner/repo", SHA="abc", TAG="v1.2.3", GITHUB_EVENT_NAME=event,
                                           **env))
        command = next((line for line in done.stdout.splitlines() if line.startswith("gh ")), None)
        if not command:
            return None
        self.assertTrue(command.startswith(f"gh workflow run build.yml --repo owner/repo --ref {on} "), command)
        asked = dict(re.findall(r"-f ([\w-]+)=(\S+)", command))
        self.assertEqual((asked.pop("release"), asked.pop("sha")), ("true", "abc"))
        return {name for name, on in asked.items() if on == "true"}

    def test_a_release_starts_its_macos_run_once_it_is_out(self):
        self.assertEqual(self.jobs["release-macos"]["needs"], "publish-sdk")
        self.assertEqual(self.started("push"), {"macos-arm64"})
        self.assertEqual(self.started(release=True), {"macos-arm64"})
        self.assertEqual(self.started(release=True, intel=True), {"macos-arm64", "macos-intel"})
        # The release build made macOS arm64 itself, for the Mac App Store.
        self.assertIsNone(self.started(release=True, mac__app__store=True))

    def test_it_is_built_with_the_workflow_of_its_own_version(self):
        # 0.9.811, 2026-12-30: main's build.yml ran a script the version lacked.
        moved = {"main": "newer", "abc": "own", "v1.2.3": "own"}
        self.assertEqual(self.started(release=True, files=moved, on="v1.2.3"), {"macos-arm64"})
        # A push releases under the number, and so the tag, of the version before.
        for tag in ({"v1.2.3": "older"}, {}):
            files = {"main": "newer", "abc": "own", **tag}
            self.assertEqual(self.started("push", files=files), {"macos-arm64"})

    def test_macos_is_built_for_the_newest_version_alone(self):
        # 0.9.812 came out seven minutes after 0.9.813 (2026-12-30).
        for newer in ("v1.2.4", "v1.2.10", "v1.10.0", "v2.0.0"):
            self.assertIsNone(self.started(release=True, out=(newer, "v1.2.3", "v1.2.2")))
        # Not versions, or older ones.
        self.assertEqual(self.started(release=True, out=("whisper-server-v9.0.0-r1", "v9-models", "v1.2.3", "v1.1.9")),
                         {"macos-arm64"})
        self.assertEqual(self.started(release=True, out=()), {"macos-arm64"})
        # One that was asked for: the newer version has no Intel archives.
        self.assertEqual(self.started(release=True, intel=True, out=("v1.2.4", "v1.2.3")),
                         {"macos-arm64", "macos-intel"})

    def test_a_version_built_again_from_a_newer_commit_has_one_macos_run(self):
        # 0.9.817, 2026-12-30: UltraDBAdmin 0.20 was folded while it was built.
        bot = "github-actions[bot]"
        going, done = ("Build", bot, "in_progress", None), ("Build", bot, "completed", "success")
        for build in (going, ("Build", bot, "queued", None), done):
            self.assertIsNone(self.started(release=True, tagged="def", builds=[build]), build)
        # The newer commit's own build starts it.
        self.assertEqual(self.started(release=True, tagged="abc", builds=[going]), {"macos-arm64"})
        # Nothing takes over: that build failed, was never started, or is no release build.
        for builds in ([("Build", bot, "completed", "failure")], [("Build", bot, "completed", "cancelled")], [],
                       [("Build - macos-arm64 (release)", bot, "in_progress", None)],
                       [("Build", "somebody", "in_progress", None)]):
            self.assertEqual(self.started(release=True, tagged="def", builds=builds), {"macos-arm64"}, builds)
        # A tag on an older commit, and none at all.
        self.assertEqual(self.started(release=True, tagged="def", compared="behind", builds=[done]), {"macos-arm64"})
        self.assertEqual(self.started(release=True, tagged="", builds=[done]), {"macos-arm64"})
        self.assertEqual(self.started(release=True, intel=True, tagged="def", builds=[going]),
                         {"macos-arm64", "macos-intel"})

    def test_a_push_without_a_new_version_repeats_no_macos_run(self):
        # c9757f148 released 0.9.816 once more, five minutes after its macOS run.
        archive = "UltraCanvas-SDK-MacOS-1.2.3-arm64.tar.gz"
        older = {"tagged": "def", "compared": "behind"}
        self.assertIsNone(self.started("push", assets=(archive,), **older))
        self.assertEqual(self.started("push", assets=("UltraCanvas-SDK-Linux-1.2.3-x86_64.tar.xz",), **older),
                         {"macos-arm64"})
        # A fold of applications after the version came out: they are new.
        self.assertEqual(self.started(release=True, assets=(archive,), **older), {"macos-arm64"})

    def group(self, event="workflow_dispatch", ref="refs/heads/main", actor="github-actions[bot]", **inputs):
        """The run's concurrency group, and whether it cancels the one running."""
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        value = lambda m: evaluate(m.group(0), event, ref, [], inputs, workflow="Build", actor=actor,
                                   head_ref="", ref_name=ref.split("/", 2)[2], event__action="",
                                   event__label__name="")
        asked = yaml.safe_load(WORKFLOW.read_text())["concurrency"]
        return tuple(re.sub(r"\$\{\{.*?\}\}", value, asked[k]) for k in ("group", "cancel-in-progress"))

    def test_the_macos_runs_of_all_versions_wait_in_one_line(self):
        mac = {"release": True, "macos__arm64": True}
        line = self.group(sha="abc", **mac)
        # GitHub keeps one run going and the newest waiting of a group.
        self.assertEqual(line[1], "false")
        self.assertEqual(line, self.group(sha="def", **mac))
        self.assertEqual(line, self.group(sha="def", ref="refs/tags/v1.2.4", **mac))
        others = [self.group(sha="abc", macos__intel=True, **mac),          # a release that asked for Intel
                  self.group(sha="abc", actor="someone", **mac),            # one a person started
                  self.group(sha="abc", actor="someone", release=True, macos__intel=True),
                  self.group(sha="abc", release=True), self.group(sha="def", release=True),
                  self.group("push"), self.group(actor="someone", macos__arm64=True)]
        self.assertEqual(len({line[0], *(o[0] for o in others)}), len(others) + 1)
        self.assertEqual(self.group(sha="abc", release=True), ("Build-main-abc", "false"))
        self.assertEqual(self.group(actor="someone", ref="refs/heads/claude/x"), ("Build-claude/x", "true"))

    def test_a_run_of_the_versions_tag_is_a_release_as_one_of_main_is(self):
        publish = " ".join(self.jobs["publish-sdk"]["if"].split())
        publish = "${{ " + publish[publish.index("(github.ref"):] + " }}"
        texts = [self.jobs["build"]["env"]["RELEASE_BUILD"], self.step["env"]["RELEASE"], publish]
        for ref, release, want in (("refs/heads/main", True, "true"), ("refs/tags/v1.2.3", True, "true"),
                                   ("refs/tags/v1.2.3", False, "false"), ("refs/heads/claude/v1", True, "false")):
            for text in texts:
                with self.subTest(ref=ref, release=release, text=text):
                    self.assertEqual(evaluate(text, "workflow_dispatch", ref, [], {"release": release}), want)
        self.assertEqual(self.rows("workflow_dispatch", ref="refs/tags/v1.2.3", release=True, macos__arm64=True),
                         {MACOS})

    def test_that_run_builds_macos_alone_and_starts_no_other(self):
        for picked in ({"macos__arm64": True}, {"macos__arm64": True, "macos__intel": True}):
            self.assertEqual(self.rows("workflow_dispatch", release=True, **picked),
                             {MACOS} if len(picked) == 1 else {MACOS, MACOS_INTEL})
            self.assertIsNone(self.started(release=True, **picked))

    def runs(self, job, results, **inputs):
        """Whether `job` runs after jobs that ended with `results`. As on
        GitHub, an `if` without a status function, and none at all, asks that
        every job before it, however far, succeeded."""
        def before(name):
            needs = self.jobs[name].get("needs", [])
            for one in [needs] if isinstance(needs, str) else needs:
                yield one
                yield from before(one)
        condition = re.sub(r"^\$\{\{|\}\}$", "", str(self.jobs[job].get("if", "true")).strip())
        if not re.search(r"\b(always|cancelled|failure|success)\(\)", condition):
            if any(results[one] != "success" for one in before(job)):
                return False
        condition = re.sub(r"needs\.([\w-]+)\.result", lambda m: repr(results[m.group(1)]), condition)
        condition = condition.replace("needs.gate.outputs.sdk_linux", "'[]'").replace("cancelled()", "false")
        inputs = {name.replace("__", "-"): on for name, on in inputs.items()}
        return evaluate("${{" + condition + "}}", "workflow_dispatch", "refs/heads/main", [], inputs) == "true"

    def test_the_archives_of_every_release_reach_the_website(self):
        # 0.9.811 to 0.9.818: the macOS run skips sdk-linux, and with it went the upload.
        full = {"gate": "success", "build": "success", "sdk-linux": "success", "publish-sdk": "success"}
        picked = {**full, "sdk-linux": "skipped"}
        mac = {"release": True, "macos__arm64": True}
        self.assertTrue(self.runs("publish-sdk", picked, **mac))
        for results, inputs in ((full, {"release": True}), (picked, mac)):
            self.assertTrue(self.runs("publish-sdk-website", results, **inputs), results)
        for publish in ("failure", "skipped", "cancelled"):
            self.assertFalse(self.runs("publish-sdk-website", {**full, "publish-sdk": publish}, release=True), publish)
        # A full release starts the others; one of picked rows does not.
        for job in ("release-macos", "release-apks"):
            self.assertTrue(self.runs(job, full, release=True), job)
            self.assertFalse(self.runs(job, picked, **mac), job)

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

    def test_ultracanvasstart_names_the_release_the_linux_sdk_is_built_on(self):
        """It warns on every other Linux, so a new runner without a new
        constant would warn on the wrong ones."""
        header = (WORKFLOW.parents[2] / "Apps/UltraCanvasStart/engine/StartSdk.h").read_text()
        version = re.search(r'kSdkUbuntuVersion\s*=\s*"([^"]+)"', header).group(1)
        codename = re.search(r'kSdkUbuntuCodename\s*=\s*"([^"]+)"', header).group(1)
        self.assertEqual({LINUX, LINUX_ARM}, {f"ubuntu-{version}", f"ubuntu-{version}-arm"})
        self.assertEqual(codename, {"22.04": "jammy", "24.04": "noble", "26.04": "resolute"}[version])

    def left_out(self, row, server_only="false"):
        """What a left-out row says."""
        run = self.jobs["build-skipped"]["steps"][0]["run"].replace("${{ matrix.os }}", row)
        run = run.replace("${{ needs.gate.outputs.server_only }}", server_only)
        self.assertNotIn("${{", run)
        return subprocess.run(["bash", "-e", "-c", run], capture_output=True, text=True, check=True).stdout

    def test_a_left_out_macos_row_names_its_label(self):
        for row in (MACOS, MACOS_INTEL):
            self.assertIn("ci:macos (both macOS rows)", self.left_out(row))

    def test_a_row_left_out_for_server_packages_says_so(self):
        for row in EVERY:
            self.assertIn(f"{row} is not built: this pull request changes only server packages",
                          self.left_out(row, "true"))
            self.assertNotIn("server packages", self.left_out(row))


if __name__ == "__main__":
    unittest.main()

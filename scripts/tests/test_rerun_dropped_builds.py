#!/usr/bin/env python3
"""When scripts/rerun_dropped_builds.py re-runs a build GitHub never started,
and what it leaves alone. The last class runs both halves together: the
status step of .github/workflows/build-result.yml writes the text the script
reads, on the job lists of pull request #1628's Build run of 2026-12-24. Run
with

    python3 -m unittest discover -s scripts/tests -v
"""
import contextlib
import importlib.util
import io
import re
import shutil
import sys
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path
from unittest import mock
from urllib.parse import parse_qs

import test_build_result as status_step

SCRIPT = Path(__file__).resolve().parent.parent / "rerun_dropped_builds.py"
spec = importlib.util.spec_from_file_location("rerun_dropped_builds", SCRIPT)
rerun = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rerun)

REPO = "owner/repo"
WAITS = [0, 20, 40, 60, 120]
NOW = datetime(2026, 12, 24, 12, 0, tzinfo=timezone.utc)


def stamp(t):
    return t.strftime("%Y-%m-%dT%H:%M:%SZ")


def ago(minutes):
    return NOW - timedelta(minutes=minutes)


def run(run_id=100, attempt=2, status="completed", conclusion="failure", event="pull_request",
        branch="claude/branch", sha="a" * 40, title="A pull request", updated=None):
    return {"id": run_id, "run_attempt": attempt, "status": status, "conclusion": conclusion,
            "event": event, "head_branch": branch, "head_sha": sha, "display_title": title,
            "updated_at": stamp(updated or ago(30)),
            "html_url": f"https://github.com/{REPO}/actions/runs/{run_id}"}


def pull(sha="a" * 40, updated=None, number=7):
    return {"number": number, "head": {"sha": sha}, "updated_at": stamp(updated or ago(300))}


def mark(run_id=100, attempt=2, since=None, state="pending", description=None):
    return {"context": "Build result", "state": state, "created_at": stamp(since or ago(30)),
            "target_url": f"https://github.com/{REPO}/actions/runs/{run_id}",
            "description": description or f"Attempt {attempt} of 6 got no machine - next try after "
                                          "11:50 UTC: build (macos-15, Release)"}


class Decide(unittest.TestCase):
    def decide(self, r=None, attempt=2, since=None, branch=(), pulls=None, waits=WAITS):
        r = r or run()
        return rerun.decide(r, attempt, since or ago(30), [r, *branch],
                            [pull()] if pulls is None else pulls, waits, NOW)[0]

    def test_a_run_that_has_waited_long_enough_is_re_run(self):
        self.assertEqual(self.decide(), "rerun")

    def test_each_attempt_has_its_own_wait(self):
        for attempt, wait in enumerate(WAITS[1:], 2):
            with self.subTest(attempt=attempt):
                r = run(attempt=attempt)
                self.assertEqual(self.decide(r, attempt, ago(wait - 1)), "wait")
                self.assertEqual(self.decide(r, attempt, ago(wait)), "rerun")

    def test_past_the_last_attempt_nothing_is_re_run(self):
        self.assertEqual(self.decide(run(attempt=6), 6, ago(600)), "leave")

    def test_a_run_somebody_started_again_is_left_alone(self):
        self.assertEqual(self.decide(run(attempt=3, status="queued", conclusion=None)), "leave")
        # ... also when that attempt has ended already, whatever it ended as.
        self.assertEqual(self.decide(run(attempt=3)), "leave")
        self.assertEqual(self.decide(run(attempt=3, conclusion="success")), "leave")

    def test_a_commit_that_is_no_pull_requests_head_is_left_alone(self):
        # Merged, closed, or pushed to since.
        self.assertEqual(self.decide(pulls=[]), "leave")
        self.assertEqual(self.decide(pulls=[pull(sha="b" * 40)]), "leave")

    def test_a_build_going_on_the_branch_is_not_cancelled(self):
        # The re-run would join the branch's concurrency group and cancel it.
        going = run(90, 1, "in_progress", None, event="workflow_dispatch", title="Build")
        self.assertEqual(self.decide(branch=[going]), "wait")

    def test_a_newer_build_of_the_pull_request_speaks_for_it(self):
        for newer in (run(101, 1, "in_progress", None), run(101, 1, conclusion="success")):
            self.assertEqual(self.decide(branch=[newer]), "leave")

    def test_runs_that_built_nothing_of_the_branch_do_not_count(self):
        self.assertEqual(self.decide(branch=[
            run(101, 1, conclusion="skipped"),                                  # another label
            run(102, 1, conclusion="cancelled"),                                # cancelled by hand
            run(103, 1, "in_progress", None, "workflow_dispatch", title="Build - macos-arm64"),
            run(104, 1, "queued", None, "schedule", title="Build")]), "rerun")

    def test_a_pull_request_that_has_just_changed_is_given_time(self):
        # The listing may not have the run of the push or the label yet.
        self.assertEqual(self.decide(pulls=[pull(updated=ago(14))]), "wait")
        self.assertEqual(self.decide(pulls=[pull(updated=ago(15))]), "rerun")

    def test_a_push_to_main_is_re_run_while_it_is_the_newest(self):
        push = run(event="push", branch="main")
        self.assertEqual(self.decide(push, pulls=[]), "rerun")
        newer = run(101, 1, conclusion="success", event="workflow_dispatch", branch="main",
                    title="Build")
        self.assertEqual(self.decide(push, branch=[newer], pulls=[]), "give up")


RELEASER = "github-actions[bot]"


def release(run_id=200, attempt=1, status="completed", conclusion="failure", **more):
    """A release build, as changelog-fold.yml's dispatch of build.yml is listed."""
    actor = more.pop("actor", RELEASER)
    return dict(run(run_id, attempt, status, conclusion, event="workflow_dispatch",
                    branch=more.pop("branch", "main"),
                    title=more.pop("title", "Build"), **more), actor={"login": actor})


def push(run_id, status="completed", conclusion="success"):
    return dict(run(run_id, 1, status, conclusion, event="push", branch="main"),
                actor={"login": "someone"})


def jobs(macos="success", publish="skipped", **others):
    """The jobs of a release build; "dropped" is one GitHub never started."""
    named = {"build (ubuntu-22.04, Release)": "success", "build (macos-15, Release)": macos,
             "Publish the SDKs, UltraCanvasStart and the Windows installer as release assets": publish, **others}
    return [{"name": name, "conclusion": "cancelled" if c == "dropped" else c,
             "runner_id": 0 if c in ("dropped", "skipped") else 7,
             "steps": [] if c in ("dropped", "skipped") else [{"name": "x"}]}
            for name, c in named.items()]


DROPPED_MAC, RELEASED = jobs("dropped"), jobs(publish="success")


class Releases(unittest.TestCase):
    """Release builds send no event, so the script finds the dropped ones."""

    def choose(self, *runs_and_jobs):
        """The id of the release build to repeat."""
        found = rerun.release_to_repeat([r for r, _ in runs_and_jobs],
                                        lambda r: {q["id"]: j for q, j in runs_and_jobs}[r["id"]], NOW)
        return found and found[0]["id"]

    def test_one_that_only_lost_jobs_is_chosen(self):
        self.assertEqual(self.choose((release(), DROPPED_MAC)), 200)

    def test_one_that_really_failed_is_not(self):
        for bad in (jobs("failure"), jobs("timed_out"), jobs(publish="failure"),
                    jobs("dropped", **{"build (windows-latest, Release)": "failure"}),
                    # Cancelled by hand after it had started.
                    jobs("cancelled"), []):
            self.assertIsNone(self.choose((release(), bad)))
        self.assertIsNone(self.choose((release(conclusion="cancelled"), DROPPED_MAC)))

    def test_what_is_no_release_build_is_left_to_its_status(self):
        for other in (push(200, conclusion="failure"),
                      release(actor="someone"),                 # a validation run by hand
                      release(title="Build - macos-intel (release)"),
                      dict(run(200, 1), actor={"login": RELEASER})):
            self.assertIsNone(self.choose((other, DROPPED_MAC)))

    def test_none_is_repeated_once_a_later_build_has_published(self):
        for later in (release(201, conclusion="success"), push(201)):
            self.assertIsNone(self.choose((release(), DROPPED_MAC), (later, RELEASED)))
        # The website upload failed; the release is out.
        self.assertIsNone(self.choose((release(), DROPPED_MAC), (
            release(201), jobs(publish="success", **{"Upload the SDKs to the UltraOS website": "failure"}))))

    def test_a_later_build_that_published_nothing_does_not_count(self):
        # The gate skipped its rows: green, and no release.
        for later in (push(201), release(201, conclusion="success")):
            self.assertEqual(self.choose((release(), DROPPED_MAC), (later, jobs("skipped"))), 200)
        self.assertEqual(self.choose((release(), DROPPED_MAC), (release(201), jobs("failure"))), 200)

    def test_only_the_newest_dropped_one_is_repeated(self):
        self.assertEqual(self.choose((release(), DROPPED_MAC), (release(201), DROPPED_MAC)), 201)
        # ... also while it is going again, whatever the older one's turn.
        again = release(201, 2, "in_progress", None)
        self.assertIsNone(self.choose((release(), DROPPED_MAC), (again, [])))

    def test_a_first_attempt_that_is_going_holds_nothing_up(self):
        going = release(201, 1, "in_progress", None)
        self.assertEqual(self.choose((release(), DROPPED_MAC), (going, [])), 200)

    def test_an_old_one_is_forgotten(self):
        self.assertIsNone(self.choose((release(updated=ago(49 * 60)), DROPPED_MAC)))

    def test_a_push_that_may_release_the_same_version_goes_first(self):
        def held(*later):
            found = rerun.release_to_repeat([release(), *later], lambda r: DROPPED_MAC, NOW)
            return rerun.decide_release(found[0], found[2], WAITS, NOW)[0]
        going = push(202, "in_progress", None)
        self.assertEqual(held(going), "wait")
        self.assertEqual(held(push(202, "queued", None)), "wait")
        # A newer version's release build lies between: the push has its number.
        self.assertEqual(held(going, release(201, 1, "in_progress", None)), "rerun")
        self.assertEqual(held(going, release(201, conclusion="cancelled")), "wait")

    def test_it_has_the_waits_of_the_others(self):
        for attempt, wait in enumerate(WAITS, 1):
            with self.subTest(attempt=attempt):
                ended = lambda minutes: release(attempt=attempt, updated=ago(minutes))
                self.assertEqual(rerun.decide_release(ended(wait), None, WAITS, NOW)[0], "rerun")
                if wait:
                    self.assertEqual(rerun.decide_release(ended(wait - 1), None, WAITS, NOW)[0], "wait")
        self.assertEqual(rerun.decide_release(release(attempt=6, updated=ago(600)), None, WAITS, NOW)[0],
                         "leave")


def mac(run_id=300, **more):
    """A release's macOS run, as build.yml's release-macos job starts it."""
    return release(run_id, title=more.pop("title", "Build - macos-arm64 (release)"), **more)


class MacReleases(unittest.TestCase):
    """The macOS rows of a release, a run of their own since 2026-12-29."""

    def choose(self, *runs_and_jobs):
        found = rerun.release_to_repeat([r for r, _ in runs_and_jobs],
                                        lambda r: {q["id"]: j for q, j in runs_and_jobs}[r["id"]], NOW,
                                        rerun.is_macos_release)
        return found and (found[0]["id"], rerun.decide_release(found[0], found[2], WAITS, NOW)[0])

    def test_one_without_a_mac_is_repeated(self):
        for title in ("Build - macos-arm64 (release)", "Build - macos-arm64 macos-intel (release)"):
            self.assertEqual(self.choose((mac(title=title), DROPPED_MAC)), (300, "rerun"))
        self.assertIsNone(self.choose((mac(), jobs("failure"))))

    def test_one_of_the_versions_tag_is_too(self):
        # release-macos starts it there when main's build.yml has moved on.
        self.assertEqual(self.choose((mac(branch="v0.9.811"), DROPPED_MAC)), (300, "rerun"))
        self.assertIsNone(self.choose((mac(branch="v0.9.811"), DROPPED_MAC),
                                      (mac(301, conclusion="success"), RELEASED)))
        self.assertIsNone(self.choose((mac(branch="claude/some-branch"), DROPPED_MAC)))

    def test_what_a_person_started_or_released_nothing_is_not(self):
        for other in (mac(actor="someone"), mac(title="Build - macos-arm64"),
                      mac(title="Build - linux-arm64 (release)"), release(300), push(300)):
            self.assertIsNone(self.choose((other, DROPPED_MAC)))

    def test_a_release_build_speaks_for_no_macos_run_nor_the_other_way(self):
        # The release build that started it has published, and so has a newer.
        self.assertEqual(self.choose((release(299, conclusion="success"), RELEASED), (mac(), DROPPED_MAC),
                                     (release(301, conclusion="success"), RELEASED)), (300, "rerun"))
        found = rerun.release_to_repeat([release(299), mac(conclusion="success")],
                                        lambda r: {299: DROPPED_MAC, 300: RELEASED}[r["id"]], NOW)
        self.assertEqual(found[0]["id"], 299)

    def test_only_the_newest_and_none_once_a_later_one_has_published(self):
        self.assertEqual(self.choose((mac(), DROPPED_MAC), (mac(301), DROPPED_MAC)), (301, "rerun"))
        self.assertIsNone(self.choose((mac(), DROPPED_MAC), (mac(301, conclusion="success"), RELEASED)))

    def test_it_waits_for_a_newer_one_which_may_have_the_same_version(self):
        self.assertEqual(self.choose((mac(), DROPPED_MAC), (mac(301, status="queued", conclusion=None), [])),
                         (300, "wait"))


class Waiting(unittest.TestCase):
    def test_reads_the_attempt_the_jobs_and_the_time(self):
        self.assertEqual(rerun.waiting(run(), [mark()]), (2, "build (macos-15, Release)", ago(30)))

    def test_any_other_status_is_not_waiting(self):
        other = dict(mark(), context="Something else")
        for statuses in ([], [other], [mark(run_id=101)], [mark(state="failure")],
                         [mark(description="The Build run ended: failure")],
                         [mark(description="Build run 100 (attempt 2) is running")],
                         [mark(description="GitHub never started build (macos-15, Release) - "
                                           "re-running it (attempt 3 of 6)")]):
            self.assertIsNone(rerun.waiting(run(), statuses))


class FakeGitHub:
    """Answers rerun.gh() from lists of runs, pull requests and statuses, and
    keeps what is posted."""

    def __init__(self, runs, pulls=(), statuses=None, jobs=None):
        self.runs, self.pulls, self.statuses = {r["id"]: r for r in runs}, list(pulls), statuses or {}
        self.jobs = jobs or {}
        self.posted, self.refuse = [], False

    def __call__(self, *args):
        if args[0] == "-X":
            endpoint = args[2]
            fields = dict(a.split("=", 1) for a in args[3:] if a != "-f")
            if endpoint.endswith("/rerun-failed-jobs") and self.refuse:
                return None
            self.posted.append((endpoint, fields))
            return {}
        path, _, query = args[0].partition("?")
        if path.endswith("/workflows/build.yml/runs"):
            wanted = [r for r in self.runs.values()
                      if ("status=failure" not in query or r["conclusion"] == "failure")
                      and parse_qs(query).get("branch", [r["head_branch"]]) == [r["head_branch"]]
                      and parse_qs(query).get("event", [r["event"]]) == [r["event"]]]
            return {"workflow_runs": wanted}
        if m := re.fullmatch(rf"repos/{REPO}/actions/runs/(\d+)", path):
            return self.runs[int(m.group(1))]
        if m := re.fullmatch(rf"repos/{REPO}/actions/runs/(\d+)/attempts/(\d+)/jobs", path):
            assert self.runs[int(m.group(1))]["run_attempt"] == int(m.group(2))
            return {"jobs": self.jobs.get(int(m.group(1)), [])}
        if m := re.fullmatch(rf"repos/{REPO}/commits/(\w+)/status", path):
            return {"statuses": self.statuses.get(m.group(1), [])}
        if path == f"repos/{REPO}/pulls":
            return self.pulls
        raise AssertionError(f"unexpected request {args}")

    def reruns(self):
        return [e for e, _ in self.posted if e.endswith("/rerun-failed-jobs")]

    def set(self):
        return [(f["state"], f["description"]) for e, f in self.posted if "/statuses/" in e]


def sweep(github, now=NOW, *options):
    """Runs the script's main() at `now`; returns what it printed."""
    class Clock(datetime):
        @classmethod
        def now(cls, tz=None):
            return now
    out = io.StringIO()
    argv = [str(SCRIPT), "--repo", REPO, "--waits", "0 20 40 60 120", *options]
    with mock.patch.object(rerun, "gh", github), mock.patch.object(rerun, "datetime", Clock), \
            mock.patch.object(sys, "argv", argv), contextlib.redirect_stdout(out):
        assert rerun.main() == 0
    return out.getvalue()


class Sweep(unittest.TestCase):
    def test_re_runs_and_says_so_on_the_commit(self):
        gh = FakeGitHub([run()], [pull()], {"a" * 40: [mark()]})
        sweep(gh)
        self.assertEqual(gh.reruns(), [f"repos/{REPO}/actions/runs/100/rerun-failed-jobs"])
        self.assertEqual(gh.set(), [("pending", "GitHub never started build (macos-15, Release) - "
                                                "re-running it (attempt 3 of 6)")])

    def test_a_refused_re_run_leaves_the_status_to_who_was_faster(self):
        gh = FakeGitHub([run()], [pull()], {"a" * 40: [mark()]})
        gh.refuse = True
        sweep(gh)
        self.assertEqual(gh.posted, [])

    def test_a_dry_run_changes_nothing(self):
        gh = FakeGitHub([run()], [pull()], {"a" * 40: [mark()]})
        self.assertIn("rerun", sweep(gh, NOW, "--dry-run"))
        self.assertEqual(gh.posted, [])

    def test_a_failed_run_without_the_waiting_status_is_never_touched(self):
        # A build that really failed, and a dispatch by hand whose commit has
        # no "Build result" yet.
        failed = run(200, 1, sha="b" * 40)
        by_hand = release(201, sha="c" * 40, actor="someone")
        gh = FakeGitHub([failed, by_hand], [pull(sha="b" * 40)],
                        {"b" * 40: [mark(200, 1, state="failure",
                                         description="The Build run ended: failure")]},
                        {200: jobs("failure"), 201: DROPPED_MAC})
        self.assertIn("No build is waiting", sweep(gh))
        self.assertEqual(gh.posted, [])

    def test_a_release_without_its_macs_is_repeated_beside_a_release_build(self):
        for branch in ("main", "v0.9.811"):
            gh = FakeGitHub([mac(299, sha="c" * 40, branch=branch), release(300, sha="d" * 40)], [], {},
                            {299: DROPPED_MAC, 300: DROPPED_MAC})
            sweep(gh)
            self.assertEqual(gh.reruns(), [f"repos/{REPO}/actions/runs/{n}/rerun-failed-jobs" for n in (300, 299)])
            self.assertEqual(gh.set(), [])

    def test_a_dropped_release_build_is_re_run_without_a_status(self):
        gh = FakeGitHub([release(sha="c" * 40), run()], [pull()], {"a" * 40: [mark()]},
                        {200: DROPPED_MAC})
        out = sweep(gh)
        self.assertIn("GitHub never started build (macos-15, Release)): rerun", out)
        # The pull request's build that waits is re-run as well.
        self.assertEqual(gh.reruns(), [f"repos/{REPO}/actions/runs/{n}/rerun-failed-jobs" for n in (200, 100)])
        self.assertEqual(len(gh.set()), 1)

    def test_a_dry_run_does_not_re_run_a_release_build(self):
        gh = FakeGitHub([release()], jobs={200: DROPPED_MAC})
        self.assertIn("rerun", sweep(gh, NOW, "--dry-run"))
        self.assertEqual(gh.posted, [])

    def test_a_push_main_has_moved_past_ends_red(self):
        push = run(event="push", branch="main")
        newer = run(101, 1, conclusion="success", event="workflow_dispatch", branch="main",
                    title="Build", sha="d" * 40)
        gh = FakeGitHub([push, newer], [], {"a" * 40: [mark()]})
        sweep(gh)
        self.assertEqual(gh.reruns(), [])
        self.assertEqual([s for s, _ in gh.set()], ["failure"])


# The jobs of Build run 51445596907 (pull request #1628) that count, as each
# attempt ended: five rows passed in the first, and GitHub gave the macOS one
# no machine in any. (id, name, conclusion, runner, steps)
PASSED = [(1, "gate", "success", 1000079807, 8),
          (2, "build (windows-latest, Release)", "success", 1000079818, 127),
          (3, "build (windows-11-arm, Release)", "success", 1000079812, 127),
          (4, "build (ubuntu-22.04, Release)", "success", 1000079892, 128),
          (5, "build (ubuntu-22.04-arm, Release)", "success", 1000079848, 128),
          (6, "build (macos-15-intel, Release)", "success", 1000079886, 3),
          (7, "Publish the SDKs, UltraCanvasStart and the Windows installer as release assets", "skipped", 0, 0)]
DROPPED = (8, "build (macos-15, Release)", "cancelled", 0, 0)


@unittest.skipUnless(shutil.which("jq") and shutil.which("bash"), "needs jq and bash")
class BothHalves(unittest.TestCase):
    """The status step's text is what the script goes by."""

    def test_the_run_of_2026_12_24_is_tried_six_times_over_hours(self):
        run_id, sha = 51445596907, status_step.SHA
        queued = timedelta(minutes=15)      # how long GitHub kept it each time
        clock, attempt, tried = NOW, 1, []
        while True:
            # The attempt ends: GitHub dropped the macOS job.
            clock += queued
            tried.append(clock)
            world = status_step.World()
            self.addCleanup(world.close)
            world.runs[str(run_id)] = status_step.run(run_id, attempt, "completed", "failure")
            world.jobs[f"{run_id}/{attempt}"] = [
                {"id": i, "name": name, "conclusion": conclusion, "runner_id": runner,
                 "steps": [{"name": "x"}] * steps}
                for i, name, conclusion, runner, steps in [*PASSED, DROPPED]]
            world.listing = [status_step.listed(world.runs[str(run_id)], "pull_request")]
            world.event("completed", run_id, attempt, "failure")
            (state, _), text = world.statuses()[-1], world.descriptions()[-1]
            if state == "failure":
                break
            if not world.reruns():
                # It waits. The script comes by every ten minutes.
                since = clock
                gh = FakeGitHub([run(run_id, attempt, sha=sha, updated=since)],
                                [pull(sha=sha, updated=NOW - timedelta(hours=1))],
                                {sha: [mark(run_id, since=since, description=text)]})
                while not gh.reruns():
                    clock += timedelta(minutes=10)
                    self.assertLess(clock, NOW + timedelta(days=1), text)
                    sweep(gh, clock)
                self.assertEqual(gh.set()[-1][1], "GitHub never started build (macos-15, Release) - "
                                                  f"re-running it (attempt {attempt + 1} of 6)")
            attempt += 1
        self.assertEqual(len(tried), 6)
        self.assertEqual([round((b - a - queued).total_seconds() / 60)
                          for a, b in zip(tried, tried[1:])], [0, 20, 40, 60, 120])
        self.assertIn("in 6 attempts", text)

    def test_a_list_of_names_that_is_cut_is_still_read(self):
        world = status_step.World()
        self.addCleanup(world.close)
        world.runs["1"] = status_step.run(1, 2, "completed", "failure")
        world.jobs["1/2"] = [dict(status_step.job(i, "cancelled", ran=False),
                                  name=f"build (macos-15-number-{i}, Release)") for i in range(8)]
        world.listing = [status_step.listed(world.runs["1"])]
        world.event("completed", 1, 2, "failure")
        text = world.descriptions()[-1]
        self.assertEqual(len(text), 140)
        self.assertEqual(rerun.waiting(run(1), [mark(1, description=text)])[0], 2)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""What .github/workflows/build-result.yml sets as a commit's "Build result"
status, for the events GitHub sends it and the run listings it reads. The
step's script is taken from the workflow file and run with bash against a
stand-in `gh` that serves the run listing, each run as it is now, its jobs
and their annotations, and records every status and re-run it is sent.

The cases are the ones the file's head describes: a run the build's
concurrency cancelled for a newer one never sets the status, whatever the
listing shows (2026-12-02, pull request #1453); the run an event is about
counts before the listing has it; any event after the newest run ended sets
what that run ended with; and a job GitHub never started is re-run at once
only while its commit is still the one its branch builds (2026-12-24, pull
request #1643). Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does on every change under
scripts/tests.
"""
import json
import os
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent.parent.parent
WORKFLOW = ROOT / ".github" / "workflows" / "build-result.yml"
REPO = "owner/repo"
SHA = "2fbb1f88ecab8162d37af2c0d1670c1ed3fc9eee"
WORKFLOW_ID = "1234"
OTHER_SHA = "6c4639258f737528f17c6ae0dac4b6b1852a3ef3"
SUPERSEDED = "Canceling since a higher priority waiting request for Build-claude/branch exists"
BY_HAND = "The run was canceled by @someone."

# The stand-in for `gh api`: GETs are answered from the JSON state file,
# POSTs are appended to the log. An endpoint it does not know fails, so a
# call the script was not expected to make shows up as a failure. A POST to
# an endpoint in "refuse" fails as GitHub refusing it, and the first POST
# applies "after_post" to the state: what another job, or the run itself,
# did meanwhile.
FAKE_GH = r'''#!/usr/bin/env python3
import json, os, re, subprocess, sys

args = sys.argv[1:]
assert args and args[0] == "api", args
args = args[1:]
method, endpoint, fields, jq = "GET", None, {}, None
i = 0
while i < len(args):
    a = args[i]
    if a == "-X":
        method = args[i + 1]; i += 2
    elif a in ("-f", "-F"):
        k, v = args[i + 1].split("=", 1); fields[k] = v; i += 2
    elif a == "--jq":
        jq = args[i + 1]; i += 2
    elif a == "--paginate":
        i += 1
    else:
        endpoint = a; i += 1

state = json.load(open(os.environ["FAKE_GH_STATE"]))
if method != "GET":
    refused = endpoint in state.get("refuse", [])
    with open(os.environ["FAKE_GH_LOG"], "a") as log:
        log.write(json.dumps({"method": method, "endpoint": endpoint, "fields": fields,
                              "refused": refused}) + "\n")
    if state.get("after_post"):
        for key, value in state.pop("after_post").items():
            state[key].update(value) if isinstance(value, dict) else state.__setitem__(key, value)
        json.dump(state, open(os.environ["FAKE_GH_STATE"], "w"))
    if refused:
        sys.stderr.write("gh: HTTP 403\n")
        sys.exit(1)
    print("{}")
    sys.exit(0)

path = endpoint.split("?")[0]
m = re.fullmatch(r"repos/[^/]+/[^/]+/actions/workflows/[^/]+/runs", path)
if m:
    # The runs of a commit (head_sha=), or those of a branch (branch=).
    body = {"workflow_runs": state["branch_listing"] if "branch=" in endpoint else state["listing"]}
elif re.fullmatch(r"repos/[^/]+/[^/]+/pulls", path):
    assert "state=open" in endpoint, endpoint
    body = state["pulls"]
elif (m := re.fullmatch(r"repos/[^/]+/[^/]+/actions/runs/(\d+)", path)):
    body = state["runs"][m.group(1)]
elif (m := re.fullmatch(r"repos/[^/]+/[^/]+/actions/runs/(\d+)/attempts/(\d+)/jobs", path)):
    jobs = state["jobs"].get(f"{m.group(1)}/{m.group(2)}", [])
    body = {"total_count": len(jobs), "jobs": jobs}
elif (m := re.fullmatch(r"repos/[^/]+/[^/]+/check-runs/(\d+)/annotations", path)):
    body = [{"message": text} for text in state["annotations"].get(m.group(1), [])]
else:
    sys.stderr.write(f"fake gh: unknown endpoint {endpoint}\n")
    sys.exit(1)
text = json.dumps(body)
if jq is not None:
    text = subprocess.run(["jq", "-r", jq], input=text, capture_output=True, text=True,
                          check=True).stdout
    sys.stdout.write(text)
else:
    print(text)
'''


def script():
    """The status step's shell script, as the workflow runs it."""
    steps = yaml.safe_load(WORKFLOW.read_text())["jobs"]["status"]["steps"]
    return steps[0]["run"]


def rerun_waits():
    """RERUN_WAITS as the workflow gives it to the step."""
    return yaml.safe_load(WORKFLOW.read_text())["env"]["RERUN_WAITS"]


def run(run_id, attempt=1, status="queued", conclusion=None):
    """A run as the run endpoint answers for it now."""
    return {"id": run_id, "run_attempt": attempt, "status": status, "conclusion": conclusion,
            "html_url": f"https://github.com/{REPO}/actions/runs/{run_id}"}


def pull(number, head_sha, fork=False):
    """An open pull request as the listing of pull requests has it."""
    return {"number": number, "state": "open",
            "head": {"sha": head_sha, "ref": "claude/branch",
                     "repo": {"full_name": "somebody/fork" if fork else REPO}}}


def on_branch(run_id, event="push", status="completed", conclusion="success", title="Build"):
    """A run as the listing of its branch's runs shows it."""
    return {"id": run_id, "run_attempt": 1, "status": status, "conclusion": conclusion,
            "event": event, "display_title": title}


def listed(r, event="push"):
    """A run as the listing shows it (the listing may be older than the run),
    with the event that started it - "schedule" for build.yml's Intel cache
    warm-up."""
    return dict({k: r[k] for k in ("id", "run_attempt", "status", "conclusion")}, event=event)


def job(job_id, conclusion, ran=True):
    return {"id": job_id, "name": f"job {job_id}", "conclusion": conclusion,
            "runner_id": 7 if ran else 0, "steps": [{"name": "x"}] if ran else []}


class World:
    """Runs, their jobs and annotations, the listing, and what was posted."""

    def __init__(self):
        self.runs, self.jobs, self.annotations, self.listing = {}, {}, {}, []
        self.pulls, self.branch_listing = [], []
        self.refuse, self.after_post = [], None
        self.dir = Path(tempfile.mkdtemp(prefix="build-result-test-"))
        gh = self.dir / "gh"
        gh.write_text(FAKE_GH)
        gh.chmod(gh.stat().st_mode | stat.S_IXUSR)
        self.log = self.dir / "posted.jsonl"
        self.log.write_text("")

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def superseded_run(self, run_id, first_job):
        """A run the build's concurrency cancelled: its jobs carry the note
        (the second is a job that never started, which carries none)."""
        self.runs[str(run_id)] = run(run_id, status="completed", conclusion="cancelled")
        self.jobs[f"{run_id}/1"] = [job(first_job, "cancelled", ran=False),
                                   job(first_job + 1, "cancelled", ran=False)]
        self.annotations[str(first_job)] = [SUPERSEDED]

    def event(self, action, run_id, attempt=1, conclusion=""):
        """Sends one workflow_run event; returns the step's output."""
        state = self.dir / "state.json"
        state.write_text(json.dumps({"runs": self.runs, "jobs": self.jobs,
                                     "annotations": self.annotations, "listing": self.listing,
                                     "pulls": self.pulls, "branch_listing": self.branch_listing,
                                     "refuse": self.refuse, "after_post": self.after_post}))
        env = dict(os.environ, PATH=f"{self.dir}{os.pathsep}{os.environ['PATH']}",
                   FAKE_GH_STATE=str(state), FAKE_GH_LOG=str(self.log), GH_TOKEN="x",
                   REPO=REPO, ACTION=action, RUN_ID=str(run_id), ATTEMPT=str(attempt), SHA=SHA,
                   CONCLUSION=conclusion, WORKFLOW_ID=WORKFLOW_ID, RERUN_WAITS=rerun_waits(),
                   RUN_URL=f"https://github.com/{REPO}/actions/runs/{run_id}")
        done = subprocess.run(["bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", script()],
                              env=env, capture_output=True, text=True)
        if done.returncode != 0:
            raise AssertionError(f"the step failed ({done.returncode}):\n{done.stdout}\n{done.stderr}")
        after = json.loads(state.read_text())
        self.runs, self.jobs, self.listing = after["runs"], after["jobs"], after["listing"]
        self.after_post = after.get("after_post")
        return done.stdout

    def posted(self, refused=False):
        return [p for p in (json.loads(line) for line in self.log.read_text().splitlines() if line)
                if p.get("refused", False) == refused]

    def statuses(self):
        return [(p["fields"]["state"], p["fields"]["target_url"].rsplit("/", 1)[-1])
                for p in self.posted() if p["endpoint"].endswith(f"/statuses/{SHA}")]

    def descriptions(self):
        return [p["fields"]["description"] for p in self.posted()
                if p["endpoint"].endswith(f"/statuses/{SHA}")]

    def reruns(self, refused=False):
        return [p["endpoint"] for p in self.posted(refused)
                if p["endpoint"].endswith("/rerun-failed-jobs")]


@unittest.skipUnless(shutil.which("jq") and shutil.which("bash"), "needs jq and bash")
class BuildResult(unittest.TestCase):
    def setUp(self):
        self.world = World()

    def tearDown(self):
        self.world.close()

    # ----- a run cancelled for a newer one -----

    def test_a_superseded_run_never_sets_the_status_while_the_listing_lacks_the_newer(self):
        # 2026-12-02, 19:19: the listing had the two cancelled runs, not the
        # third, which was building every row.
        w = self.world
        w.superseded_run(101, first_job=1001)
        w.superseded_run(102, first_job=1021)
        w.runs["103"] = run(103, status="in_progress")
        w.listing = [listed(w.runs["101"]), listed(w.runs["102"])]
        w.event("completed", 101, conclusion="cancelled")
        w.event("completed", 102, conclusion="cancelled")
        self.assertEqual(w.statuses(), [])

    def test_a_run_cancelled_by_hand_is_red(self):
        w = self.world
        w.runs["201"] = run(201, status="completed", conclusion="cancelled")
        w.jobs["201/1"] = [job(2001, "cancelled")]
        w.annotations["2001"] = [BY_HAND]
        w.listing = [listed(w.runs["201"])]
        w.event("completed", 201, conclusion="cancelled")
        self.assertEqual(w.statuses(), [("error", "201")])

    def test_a_cancelled_job_with_no_note_is_passed_over_for_one_with_it(self):
        w = self.world
        w.runs["301"] = run(301, status="completed", conclusion="cancelled")
        w.jobs["301/1"] = [job(3001, "cancelled", ran=False), job(3002, "cancelled")]
        w.annotations["3002"] = [SUPERSEDED, "The operation was canceled."]
        w.listing = [listed(w.runs["301"])]
        w.event("completed", 301, conclusion="cancelled")
        self.assertEqual(w.statuses(), [])

    # ----- the listing behind the events -----

    def test_a_run_the_listing_does_not_have_yet_is_pending(self):
        w = self.world
        w.runs["401"] = run(401, status="in_progress")
        w.listing = []
        w.event("requested", 401)
        self.assertEqual(w.statuses(), [("pending", "401")])

    def test_the_events_of_2026_12_02_in_the_order_they_ran(self):
        # Three runs, the first two cancelled for the third; the listing
        # empty for the "requested" events, then lacking the third.
        w = self.world
        w.superseded_run(501, first_job=5001)
        w.superseded_run(502, first_job=5021)
        w.runs["503"] = run(503, status="in_progress")
        w.listing = []
        w.event("requested", 501)
        w.event("requested", 503)
        w.event("requested", 502)
        w.listing = [listed(w.runs["501"]), listed(w.runs["502"])]
        w.event("completed", 501, conclusion="cancelled")
        w.event("completed", 502, conclusion="cancelled")
        self.assertEqual(w.statuses(), [("pending", "503")])
        w.runs["503"] = run(503, status="completed", conclusion="success")
        w.jobs["503/1"] = [job(5031, "success"), job(5032, "success")]
        w.listing.append(listed(w.runs["503"]))
        w.event("completed", 503, conclusion="success")
        self.assertEqual(w.statuses(), [("pending", "503"), ("success", "503")])

    # ----- the Intel cache warm-up -----

    def test_a_scheduled_intel_run_never_stands_in_for_the_push_build(self):
        # build.yml's schedule builds the macOS Intel row alone on main's
        # head. Newer than the push's run of that commit, it must not set
        # the commit's result: a green Intel row over a failed push build.
        w = self.world
        w.runs["1601"] = run(1601, status="completed", conclusion="failure")
        w.jobs["1601/1"] = [job(16011, "failure")]
        w.runs["1602"] = run(1602, status="completed", conclusion="success")
        w.jobs["1602/1"] = [job(16021, "success")]
        w.listing = [listed(w.runs["1601"]), listed(w.runs["1602"], event="schedule")]
        w.event("completed", 1601, conclusion="failure")
        self.assertEqual([state for state, _ in w.statuses()], ["failure"])
        self.assertEqual({url for _, url in w.statuses()}, {"1601"})

    def test_the_job_does_not_run_for_a_scheduled_run(self):
        # The warm-up's own events are left out before any step runs.
        condition = yaml.safe_load(WORKFLOW.read_text())["jobs"]["status"]["if"]
        self.assertIn("github.event.workflow_run.event != 'schedule'", condition)

    def test_the_status_step_runs_for_a_build_only(self):
        # The hourly timer and a dispatch have no Build run to report.
        step = yaml.safe_load(WORKFLOW.read_text())["jobs"]["status"]["steps"][0]
        self.assertEqual(step["if"], "github.event_name == 'workflow_run'")

    # ----- events late or lost -----

    def test_a_late_event_of_an_older_run_sets_what_the_newest_ended_with(self):
        # The newest run's own "completed" event never ran (this workflow's
        # concurrency replaced it while it waited).
        w = self.world
        w.superseded_run(601, first_job=6001)
        w.runs["602"] = run(602, status="completed", conclusion="success")
        w.jobs["602/1"] = [job(6021, "success")]
        w.listing = [listed(w.runs["601"]), listed(w.runs["602"])]
        w.event("completed", 601, conclusion="cancelled")
        self.assertEqual(w.statuses(), [("success", "602")])

    def test_a_late_requested_event_does_not_undo_a_finished_result(self):
        w = self.world
        w.runs["701"] = run(701, status="completed", conclusion="success")
        w.jobs["701/1"] = [job(7011, "success")]
        w.listing = [listed(w.runs["701"])]
        w.event("requested", 701)
        self.assertEqual(w.statuses(), [("success", "701")])

    def test_a_new_attempt_is_followed_not_the_attempt_the_event_names(self):
        w = self.world
        w.runs["801"] = run(801, attempt=2, status="in_progress")
        w.listing = [listed(run(801, attempt=1, status="completed", conclusion="failure"))]
        w.event("completed", 801, attempt=1, conclusion="failure")
        self.assertEqual(w.statuses(), [("pending", "801")])

    # ----- jobs of two runs side by side -----

    def test_a_run_that_ends_while_its_pending_is_set_is_read_again(self):
        # The status jobs of different runs of a commit run side by side: the
        # run ends, and its own job sets "success", between this job reading
        # it and this job's "pending" landing.
        w = self.world
        w.runs["1301"] = run(1301, status="in_progress")
        w.listing = [listed(w.runs["1301"])]
        w.after_post = {"runs": {"1301": run(1301, status="completed", conclusion="success")},
                        "jobs": {"1301/1": [job(13011, "success")]}}
        w.event("requested", 1301)
        self.assertEqual(w.statuses(), [("pending", "1301"), ("success", "1301")])

    def test_a_re_run_another_job_started_first_is_followed(self):
        w = self.world
        w.runs["1401"] = run(1401, status="completed", conclusion="failure")
        w.jobs["1401/1"] = [job(14011, "success"), job(14012, "cancelled", ran=False)]
        w.listing = [listed(w.runs["1401"])]
        w.refuse = [f"repos/{REPO}/actions/runs/1401/rerun-failed-jobs"]
        w.after_post = {"runs": {"1401": run(1401, attempt=2, status="queued")}}
        w.event("completed", 1401, conclusion="failure")
        self.assertEqual(w.reruns(refused=True), [f"repos/{REPO}/actions/runs/1401/rerun-failed-jobs"])
        self.assertEqual(w.statuses(), [("pending", "1401")])

    def test_a_re_run_github_refuses_reports_the_run_as_it_ended(self):
        w = self.world
        w.runs["1501"] = run(1501, status="completed", conclusion="failure")
        w.jobs["1501/1"] = [job(15011, "success"), job(15012, "cancelled", ran=False)]
        w.listing = [listed(w.runs["1501"])]
        w.refuse = [f"repos/{REPO}/actions/runs/1501/rerun-failed-jobs"]
        w.event("completed", 1501, conclusion="failure")
        self.assertEqual(len(w.reruns(refused=True)), 1)
        self.assertEqual(w.statuses(), [("failure", "1501")])

    # ----- a commit that was replaced while this job waited for its machine -----

    def dropped_once(self, run_id, event, branch):
        """A run of this event and branch whose first attempt ended with one
        job passed and one GitHub never started."""
        w = self.world
        w.runs[str(run_id)] = dict(run(run_id, status="completed", conclusion="failure"),
                                   event=event, head_branch=branch)
        w.jobs[f"{run_id}/1"] = [job(run_id * 10 + 1, "success"),
                                 job(run_id * 10 + 2, "cancelled", ran=False)]
        w.listing = [listed(w.runs[str(run_id)], event=event)]
        return w

    def test_a_dropped_job_is_not_re_run_once_a_push_replaced_its_commit(self):
        # 2026-12-24, pull request #1643: the push came eleven minutes after
        # the run ended and five before this job got its machine. The re-run
        # cancelled the new head's build.
        w = self.dropped_once(2101, "pull_request", "claude/branch")
        w.pulls = [pull(1700, "0" * 40), pull(1643, OTHER_SHA)]
        out = w.event("completed", 2101, conclusion="failure")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [])       # as for any replaced commit: left as it is
        self.assertIn("is not re-run: its commit is no longer the head of an open pull request", out)

    def test_a_dropped_job_of_a_pull_request_that_was_closed_is_not_re_run(self):
        w = self.dropped_once(2201, "pull_request", "claude/branch")
        w.pulls = [pull(1700, OTHER_SHA)]
        w.event("completed", 2201, conclusion="failure")
        self.assertEqual((w.reruns(), w.statuses()), ([], []))

    def test_a_dropped_job_of_a_pull_requests_head_is_re_run_at_once(self):
        # Its own branch, or a fork's - which is not a branch of this repository.
        for number, fork in ((2301, False), (2302, True)):
            with self.subTest(fork=fork):
                self.world.close()
                self.setUp()
                w = self.dropped_once(number, "pull_request", "claude/branch")
                w.pulls = [pull(1700, OTHER_SHA), pull(1643, SHA, fork=fork)]
                w.event("completed", number, conclusion="failure")
                self.assertEqual(w.reruns(), [f"repos/{REPO}/actions/runs/{number}/rerun-failed-jobs"])
                self.assertEqual(w.statuses(), [("pending", str(number))])

    def test_a_late_event_does_not_re_run_a_replaced_commits_build_either(self):
        # Whichever event brought the job here: the run is read afresh, and so
        # is whether its commit still stands.
        w = self.dropped_once(2401, "pull_request", "claude/branch")
        w.pulls = [pull(1643, OTHER_SHA)]
        w.event("requested", 2401)
        self.assertEqual((w.reruns(), w.statuses()), ([], []))

    def test_a_dropped_job_on_main_is_not_re_run_once_a_newer_build_followed(self):
        # No pull request to ask: the runs of its branch. The re-run would
        # take the waiting place of the newest commit's run.
        w = self.dropped_once(2501, "push", "main")
        w.branch_listing = [on_branch(2400), on_branch(2501, conclusion="failure"),
                            on_branch(2502, status="in_progress", conclusion=None),
                            on_branch(2503, status="queued", conclusion=None)]
        out = w.event("completed", 2501, conclusion="failure")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [("failure", "2501")])
        self.assertEqual(w.descriptions(),
                         ["GitHub never started job 25012, and a newer build followed - not tried again"])
        self.assertIn("is not re-run: run 2503 of main is newer", out)

    def test_a_dropped_job_on_main_is_re_run_while_no_newer_build_followed(self):
        # Older runs, and newer ones that do not build the branch: the Intel
        # cache warm-up, a dispatch of picked rows, a run a label started
        # that built nothing, and one that was cancelled.
        w = self.dropped_once(2601, "push", "main")
        w.branch_listing = [on_branch(2500), on_branch(2601, conclusion="failure"),
                            on_branch(2602, event="schedule", status="in_progress", conclusion=None),
                            on_branch(2603, event="workflow_dispatch", title="Build - macos-intel"),
                            on_branch(2604, conclusion="skipped"),
                            on_branch(2605, conclusion="cancelled")]
        w.event("completed", 2601, conclusion="failure")
        self.assertEqual(w.reruns(), [f"repos/{REPO}/actions/runs/2601/rerun-failed-jobs"])
        self.assertEqual(w.statuses(), [("pending", "2601")])

    def test_a_branch_with_a_slash_and_a_dispatch_that_built_everything(self):
        # A dispatch named "Build" builds every row and counts as newer.
        w = self.dropped_once(2701, "workflow_dispatch", "claude/some-branch")
        w.branch_listing = [on_branch(2701, event="workflow_dispatch", conclusion="failure"),
                            on_branch(2702, event="workflow_dispatch", status="queued", conclusion=None)]
        w.event("completed", 2701, conclusion="failure")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [("failure", "2701")])

    # ----- what a finished run reports (as before) -----

    def test_the_first_drop_is_re_run_at_once(self):
        w = self.world
        w.runs["901"] = run(901, status="completed", conclusion="failure")
        w.jobs["901/1"] = [job(9011, "success"), job(9012, "cancelled", ran=False)]
        w.listing = [listed(w.runs["901"])]
        w.event("completed", 901, conclusion="failure")
        self.assertEqual(w.reruns(), [f"repos/{REPO}/actions/runs/901/rerun-failed-jobs"])
        self.assertEqual(w.statuses(), [("pending", "901")])
        self.assertEqual(w.descriptions(),
                         ["GitHub never started job 9012 - re-running it (attempt 2 of 6)"])

    def dropped(self, run_id, attempt, *names):
        """Attempt `attempt` ends with these jobs dropped and one that passed."""
        w = self.world
        w.runs[str(run_id)] = run(run_id, attempt, "completed", "failure")
        w.jobs[f"{run_id}/{attempt}"] = [job(1, "success")] + [
            dict(job(i, "cancelled", ran=False), name=name) for i, name in enumerate(names, 2)]
        w.listing = [listed(w.runs[str(run_id)])]
        w.event("completed", run_id, attempt, "failure")
        return w

    def test_a_later_drop_waits_and_says_until_when(self):
        # Attempts 2 to 5: nothing is re-run here, and the status stays
        # pending with the time scripts/rerun_dropped_builds.py goes by.
        for attempt in range(2, 6):
            with self.subTest(attempt=attempt):
                w = self.dropped(1700 + attempt, attempt, "build (macos-15, Release)")
                self.assertEqual(w.reruns(), [])
                self.assertEqual(w.statuses()[-1], ("pending", str(1700 + attempt)))
                self.assertRegex(w.descriptions()[-1],
                                 rf"^Attempt {attempt} of 6 got no machine - next try after "
                                 r"\d\d:\d\d UTC: build \(macos-15, Release\)$")

    def test_the_last_attempt_dropped_is_red_and_says_why(self):
        w = self.dropped(1801, 6, "build (macos-15, Release)")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [("failure", "1801")])
        self.assertEqual(w.descriptions(), ["GitHub never started build (macos-15, Release) "
                                            "in 6 attempts - re-run it"])

    def test_a_dropped_job_beside_one_that_failed_is_red(self):
        w = self.world
        w.runs["1901"] = run(1901, 2, "completed", "failure")
        w.jobs["1901/2"] = [job(19011, "failure"), job(19012, "cancelled", ran=False)]
        w.listing = [listed(w.runs["1901"])]
        w.event("completed", 1901, 2, "failure")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [("failure", "1901")])

    def test_a_job_that_failed_is_red(self):
        w = self.world
        w.runs["1001"] = run(1001, status="completed", conclusion="failure")
        w.jobs["1001/1"] = [job(10011, "success"), job(10012, "failure")]
        w.listing = [listed(w.runs["1001"])]
        w.event("completed", 1001, conclusion="failure")
        self.assertEqual(w.reruns(), [])
        self.assertEqual(w.statuses(), [("failure", "1001")])

    def test_success_with_no_jobs_is_red(self):
        w = self.world
        w.runs["1101"] = run(1101, status="completed", conclusion="success")
        w.listing = [listed(w.runs["1101"])]
        w.event("completed", 1101, conclusion="success")
        self.assertEqual(w.statuses(), [("failure", "1101")])

    def test_a_cancelled_duplicate_never_stands_in_for_the_running_run(self):
        # 2026-11-25, pull request #1402: two runs in the same second, the
        # older cancelled and listed first.
        w = self.world
        w.superseded_run(1201, first_job=12001)
        w.runs["1202"] = run(1202, status="in_progress")
        w.listing = [listed(w.runs["1201"]), listed(w.runs["1202"])]
        w.event("requested", 1202)
        w.event("completed", 1201, conclusion="cancelled")
        self.assertTrue(w.statuses())
        self.assertEqual(set(w.statuses()), {("pending", "1202")})


if __name__ == "__main__":
    unittest.main()

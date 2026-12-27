#!/usr/bin/env python3
"""Re-runs the builds GitHub never started, once their waiting time is over.

When GitHub has no machine for a job (macOS arm64, mostly) it drops the job
from the queue: the job ends "cancelled" with no runner and no step, and the
Build run ends "failure" with nothing of it wrong. .github/workflows/
build-result.yml notices that and repeats the first drop at once. Up to
2026-12-24 it repeated the second at once as well and then gave up, so one
shortage used up every attempt within the hour: on 2026-12-24 pull request
#1628's macOS job was dropped five times while other branches' jobs, queued
in between, got their machines.

Of 400 Build runs (2026-12-15 to 24) a repeated job got a machine about every
second time, whether it was repeated at once (10 of 17) or after an hour or
more (6 of 11) - so it is the number of attempts that counts, spread so that
they do not all fall into one shortage. After a drop, the next job queued
that did get a machine came within 60 minutes in nine cases of ten, and
within 161 at the latest. Hence RERUN_WAITS in build-result.yml: the minutes
to wait after the first drop, the second and so on; one more attempt than it
has entries is the most a run gets.

How the two halves meet: build-result.yml judges the run's jobs, and for a
drop that has to wait it sets the commit's "Build result" to pending, "Attempt
2 of 6 got no machine - next try after 18:30 UTC: build (macos-15, Release)".
That status is the only record. This script looks for it on the commits of
the failed Build runs, so it never touches a run build-result.yml did not
judge: a job that ran and failed, a superseded run, or a release build
(changelog-fold.yml dispatches it with GITHUB_TOKEN, for which GitHub sends
no workflow_run event; re-running one publishes files).

A re-run can do harm. It joins the branch's concurrency group and cancels
the Build running there, so a run is left alone while its branch has another
one going, and for a while after its pull request changed: the run listing
can be minutes behind a push or a label (see build-result.yml's head,
2026-12-02). A run whose commit is no longer the head of an open pull
request is left alone for good, and one of main (or of a branch without a
pull request) that a newer build has followed is set red, since nothing will
try it again. build-result.yml asks the last two before its re-run at once,
too: "at once" is when its job gets a machine, and on 2026-12-24 that was
after a push had replaced the commit (pull request #1643).

    python3 scripts/rerun_dropped_builds.py --repo OWNER/NAME \\
        --waits "0 20 40 60 120" [--dry-run]

Needs the gh CLI with a token that may re-run workflows and set commit
statuses. decide() is pure; the tests are in
scripts/tests/test_rerun_dropped_builds.py.
"""
import argparse
import json
import re
import subprocess
import sys
from datetime import datetime, timedelta, timezone
from urllib.parse import quote

CONTEXT = "Build result"

# What build-result.yml writes for a drop that waits. The job names come last
# because a status description is cut at 140 characters.
WAITING = re.compile(r"^Attempt (?P<attempt>\d+) of \d+ got no machine - "
                     r"next try after \d\d:\d\d UTC: (?P<jobs>.+)$")

# How long a pull request must have been left alone: the listing was 14
# minutes behind at the worst seen.
SETTLE = timedelta(minutes=15)

# A failed run not touched for this long is not looked at: the waits of
# RERUN_WAITS are hours, and each run looked at costs a request.
MAX_AGE = timedelta(days=2)


def when(text):
    """GitHub's time stamp as a datetime."""
    return datetime.fromisoformat(text.replace("Z", "+00:00"))


def waiting(run, statuses):
    """The (attempt, job names, since) the commit's "Build result" says it is
    waiting to repeat, or None: another status, or another run's."""
    for status in statuses:
        if status["context"] != CONTEXT:
            continue
        m = WAITING.match(status["description"] or "")
        if (m and status["state"] == "pending"
                and (status["target_url"] or "").endswith(f"/runs/{run['id']}")):
            return int(m["attempt"]), m["jobs"], when(status["created_at"])
        return None
    return None


def speaks_for_its_branch(run):
    """Whether a run builds the branch: not the scheduled Intel warm-up, a
    dispatch of picked rows, or a run a label started that built nothing."""
    return not (run["event"] == "schedule"
                or (run["event"] == "workflow_dispatch"
                    and run["display_title"].startswith("Build - "))
                or run["conclusion"] == "skipped")


def decide(run, attempt, since, branch_runs, pulls, waits, now):
    """What to do with a run whose status says `attempt` waits since `since`:
    ("rerun" | "wait" | "leave" | "give up", why).

    run          the run as it is now, not as the listing has it
    branch_runs  the newest Build runs of its branch
    pulls        the open pull requests
    """
    if run["status"] != "completed" or run["run_attempt"] != attempt:
        return "leave", "it has been started again meanwhile"
    if run["conclusion"] != "failure":
        return "leave", f"it ended {run['conclusion']}"
    if attempt > len(waits):
        return "leave", f"attempt {attempt} was the last"

    others = [r for r in branch_runs if r["id"] != run["id"] and speaks_for_its_branch(r)]
    going = [r["id"] for r in others if r["status"] != "completed"]
    newer = [r["id"] for r in others if r["id"] > run["id"] and r["conclusion"] != "cancelled"]
    pull = None
    if run["event"] == "pull_request":
        pull = next((p for p in pulls if p["head"]["sha"] == run["head_sha"]), None)
        if pull is None:
            return "leave", "its commit is not the head of an open pull request"
        if newer:
            return "leave", f"run {max(newer)} of its branch is newer"
    elif newer:
        return "give up", f"run {max(newer)} of {run['head_branch']} is newer"
    if going:
        return "wait", f"run {going[0]} of its branch is going, and a re-run would cancel it"

    due = since + timedelta(minutes=waits[attempt - 1])
    if now < due:
        return "wait", f"its next try is after {due:%H:%M} UTC"
    if pull is not None and now - when(pull["updated_at"]) < SETTLE:
        return "wait", f"pull request #{pull['number']} has just changed"
    return "rerun", f"it has waited since {since:%H:%M} UTC"


def gh(*args):
    """`gh api` with these arguments: the answer, or None when GitHub refuses."""
    done = subprocess.run(["gh", "api", *args], capture_output=True, text=True)
    if done.returncode != 0:
        print(f"gh api {' '.join(args[:3])}: {done.stderr.strip()}", file=sys.stderr)
        return None
    return json.loads(done.stdout) if done.stdout.strip() else {}


def read(endpoint):
    """A GET that has to work: without the answer nothing can be decided."""
    answer = gh(endpoint)
    if answer is None:
        raise SystemExit(f"error: could not read {endpoint}")
    return answer


def open_pulls(repo):
    pulls, page = [], 1
    while True:
        some = read(f"repos/{repo}/pulls?state=open&per_page=100&page={page}")
        pulls += some
        if len(some) < 100:
            return pulls
        page += 1


def set_status(repo, run, state, description):
    gh("-X", "POST", f"repos/{repo}/statuses/{run['head_sha']}", "-f", f"state={state}",
       "-f", f"context={CONTEXT}", "-f", f"description={description[:140]}",
       "-f", f"target_url={run['html_url']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", required=True, help="OWNER/NAME")
    parser.add_argument("--waits", required=True,
                        help="minutes to wait after the first drop, the second, ...")
    parser.add_argument("--workflow", default="build.yml")
    parser.add_argument("--dry-run", action="store_true", help="say what would be done, do nothing")
    args = parser.parse_args()
    waits = [int(w) for w in args.waits.split()]
    most = len(waits) + 1
    now = datetime.now(timezone.utc)
    runs = f"repos/{args.repo}/actions/workflows/{args.workflow}/runs"

    found = []
    for run in read(f"{runs}?status=failure&per_page=100")["workflow_runs"]:
        if now - when(run["updated_at"]) > MAX_AGE:
            continue
        mark = waiting(run, read(f"repos/{args.repo}/commits/{run['head_sha']}/status")["statuses"])
        if mark:
            found.append((run["id"], *mark))
    if not found:
        print("No build is waiting to be tried again.")
        return 0

    pulls = open_pulls(args.repo)
    for run_id, attempt, jobs, since in found:
        run = read(f"repos/{args.repo}/actions/runs/{run_id}")
        branch = quote(run["head_branch"] or "", safe="")
        what, why = decide(run, attempt, since,
                           read(f"{runs}?branch={branch}&per_page=50")["workflow_runs"],
                           pulls, waits, now)
        print(f"Run {run_id} ({run['head_branch']}, attempt {attempt} of {most}): {what} - {why}")
        if args.dry_run:
            continue
        if what == "rerun":
            # Another job may have been faster: GitHub refuses the second
            # re-run, and the first one sets the status.
            if gh("-X", "POST", f"repos/{args.repo}/actions/runs/{run_id}/rerun-failed-jobs") is not None:
                set_status(args.repo, run, "pending", f"GitHub never started {jobs} - "
                                                      f"re-running it (attempt {attempt + 1} of {most})")
        elif what == "give up":
            set_status(args.repo, run, "failure",
                       f"GitHub never started {jobs}, and a newer build followed - not tried again")
    return 0


if __name__ == "__main__":
    sys.exit(main())

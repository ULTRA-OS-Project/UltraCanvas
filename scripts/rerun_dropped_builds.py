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
judge: a job that ran and failed, or a superseded run.

A release build has no such status. changelog-fold.yml dispatches it with
GITHUB_TOKEN, and GitHub sends no workflow_run event for it, so
build-result.yml never sees it: until 2026-12-26 nothing repeated one, and of
the 46 that had failed in the month before, 20 had only lost their macOS job
that way - 0.9.749, 0.9.750, 0.9.752 and 0.9.753 on 2026-12-24 alone, none
of which was ever released. This script finds those by itself
(release_to_repeat), from the run listing and the jobs, and gives them the
same waits. They get no status either: no event would ever replace it.

Since 2026-12-29 a release's macOS rows are a run of their own, which the
release build starts once it has published the other platforms (build.yml,
release-macos): "Build - macos-arm64 (release)". A drop there costs the
version its macOS archives alone. Those runs are looked at apart from the
release builds, by the same rules - neither kind speaks for the other. They
share one concurrency group (build.yml, `newest-only`), in which a repeated
run would take the place of a newer one that waits: while any newer one is
waiting or building, the dropped one is left alone, and once that has
published it is not repeated at all.

A release build that is repeated publishes files. So only the newest dropped
one is, and none once a later build of main has published: every version has
the changes of those before it, and a push to main that brings no changelog
entry publishes under the number of the fold before it - 0.9.748 came out
that way after its own release build was dropped, and repeating that one
would have put older files in place of the newer.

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

# build.yml's publish-sdk job, by the start of its name.
PUBLISH_JOB = "Publish the SDKs"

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


def is_release(run):
    """Whether changelog-fold.yml dispatched the run to release a version. The
    API does not give a run's inputs; a dispatch by hand has a person for its
    actor (also after a re-run by hand, which changes triggering_actor), and
    GitHub sends events for it."""
    return (run["event"] == "workflow_dispatch" and run["head_branch"] == "main"
            and (run.get("actor") or {}).get("login") == "github-actions[bot]"
            and speaks_for_its_branch(run))


def is_macos_release(run):
    """Whether the run builds a release's macOS rows: build.yml's release-macos
    job started it. Its title is build.yml's run-name for its rows."""
    return (run["event"] == "workflow_dispatch" and run["head_branch"] == "main"
            and (run.get("actor") or {}).get("login") == "github-actions[bot]"
            and run["display_title"].startswith("Build - macos")
            and run["display_title"].endswith(" (release)")
            and run["conclusion"] != "skipped")


def dropped_jobs(jobs):
    """The names of the jobs GitHub never started when nothing else of the run
    went wrong, else none: what build-result.yml's report() asks, too."""
    bad = [j for j in jobs if j["conclusion"] not in ("success", "skipped", "neutral")]
    dropped = [j["name"] for j in bad
               if j["conclusion"] == "cancelled" and not j.get("runner_id") and not j.get("steps")]
    return dropped if len(dropped) == len(bad) else []


def published(jobs):
    """Whether the run released its version. A green run need not have: the
    gate skips the rows of a commit whose changelog entries are pending."""
    return any(j["name"].startswith(PUBLISH_JOB) and j["conclusion"] == "success" for j in jobs)


def release_to_repeat(runs, jobs_of, now, ours=is_release):
    """The release build to repeat, or None: (run, its dropped jobs, the id of
    a build that is going and may release the same version, or None).

    runs     the newest Build runs of main
    jobs_of  gives the jobs of a run's latest attempt; asked only for runs
             that ended, newest first, until the answer is known
    ours     the kind looked at: is_release, together with the pushes, which
             release as well, or is_macos_release
    """
    full, going = ours is is_release, None
    for run in sorted(runs, key=lambda r: r["id"], reverse=True):
        if not (ours(run) or full and run["event"] == "push"):
            continue
        if run["status"] != "completed":
            # One that is being repeated speaks for the older ones as well. A
            # first attempt does not: it may be dropped like the others.
            if ours(run) and run["run_attempt"] > 1:
                return None
            # A fold's release build has a number of its own; a push's may be
            # the older one's, and a macOS run does not say whose it is.
            going = None if full and ours(run) else run["id"]
            continue
        if now - when(run["updated_at"]) > MAX_AGE:
            return None
        if run["conclusion"] not in ("success", "failure"):
            continue
        jobs = jobs_of(run)
        if published(jobs):
            return None
        # One that really failed is passed over: the version before it can
        # still come out. A push has a "Build result", and main() reads that.
        if ours(run):
            if run["conclusion"] == "failure" and dropped_jobs(jobs):
                return run, dropped_jobs(jobs), going
            if full:
                going = None    # the pushes so far have this release's number
    return None


def decide_release(run, going, waits, now):
    """What to do with the run release_to_repeat chose: ("rerun" | "wait" |
    "leave", why). It cancels nothing: a release build's concurrency group is
    its own commit's, and in the one the macOS runs share (build.yml) nothing
    newer waits, or `going` would name it."""
    attempt, since = run["run_attempt"], when(run["updated_at"])
    if attempt > len(waits):
        return "leave", f"attempt {attempt} was the last - re-run it by hand"
    if going:
        return "wait", f"run {going} of main is going and may release the same version"
    due = since + timedelta(minutes=waits[attempt - 1])
    if now < due:
        return "wait", f"its next try is after {due:%H:%M} UTC"
    return "rerun", f"it has waited since {since:%H:%M} UTC"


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

    of_main = read(f"{runs}?branch=main&per_page=100")["workflow_runs"]
    releases = [release_to_repeat(
        of_main, lambda run: read(f"repos/{args.repo}/actions/runs/{run['id']}/attempts/"
                                  f"{run['run_attempt']}/jobs?per_page=100")["jobs"], now, ours)
        for ours in (is_release, is_macos_release)]
    releases = [r for r in releases if r]
    for run, jobs, going in releases:
        what, why = decide_release(run, going, waits, now)
        print(f"Release build {run['id']} ({run['head_sha'][:9]}, attempt {run['run_attempt']} of {most}, "
              f"GitHub never started {', '.join(jobs)}): {what} - {why}")
        # A refusal means another job was faster.
        if what == "rerun" and not args.dry_run:
            gh("-X", "POST", f"repos/{args.repo}/actions/runs/{run['id']}/rerun-failed-jobs")

    found = []
    for run in read(f"{runs}?status=failure&per_page=100")["workflow_runs"]:
        if now - when(run["updated_at"]) > MAX_AGE or is_release(run) or is_macos_release(run):
            continue
        mark = waiting(run, read(f"repos/{args.repo}/commits/{run['head_sha']}/status")["statuses"])
        if mark:
            found.append((run["id"], *mark))
    if not found:
        print("No other build is waiting to be tried again." if releases
              else "No build is waiting to be tried again.")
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

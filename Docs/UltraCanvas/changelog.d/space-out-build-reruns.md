- **CI: a build job GitHub had no machine for is tried up to six times, over
  hours.** `build-result.yml` repeated such a job at once, twice, and then
  left the pull request red with nothing of it wrong: on 2026-12-24 one
  shortage of macOS machines used up every attempt of four pull requests. A
  repeated job gets a machine about every second time, however long it
  waited, so there are more attempts now, and they are spread: the first
  repeat at once, the others 20, 40, 60 and 120 minutes after the drop before
  them. Meanwhile "Build result" is pending and says when the next try is; no
  runner is held for the wait. The new `scripts/rerun_dropped_builds.py`
  starts what is due whenever a Build run ends, and once an hour. It leaves
  alone a job that ran and failed, a commit that is no longer the head of an
  open pull request, and a branch with another build going, which the re-run
  would cancel.

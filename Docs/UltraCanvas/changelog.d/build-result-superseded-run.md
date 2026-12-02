- **CI: "Build result" no longer turns red for a Build run a newer one
  replaced.** On 2026-12-02 pull request #1453 opened with two labels: three
  Build runs started, and the build's concurrency cancelled the first two
  for the third. The run listing that `build-result.yml` reads lagged behind.
  Fourteen minutes later it had the two cancelled runs but not the third,
  which was building every row, so the second run's event took itself for
  the newest and set "The Build run was cancelled - re-run it". The re-run
  done on that word cancelled the healthy run 15 minutes in.
  - A run the concurrency cancelled for a newer one never sets the status.
    GitHub notes "a higher priority waiting request" on the jobs it
    cancelled; a run cancelled by hand is still red.
  - The run an event is about counts before the listing shows it, so its
    "requested" event sets "pending". That day it set nothing for nine
    minutes.
  - The status follows the newest run's state, read from the run itself.
    Any event after that run ended sets what it ended with, so an event
    this workflow's own concurrency dropped, or one that ran out of order,
    no longer leaves the status behind. A late "requested" event no longer
    turns a finished result back to "pending".
  - Since the status jobs of different Build runs of a commit run side by
    side (they wait only for their own run's events now), each job reads
    the run again after setting the status, and sets it again until a read
    matches, so a "pending" read just before the run ended cannot land on
    top of its result. A re-run of dropped jobs that GitHub refuses, because
    another job re-ran the run first, is read again instead of failing the
    job.
  - `scripts/tests/test_build_result.py` runs the step's script against a
    stand-in `gh`, including that day's events in the order they ran.

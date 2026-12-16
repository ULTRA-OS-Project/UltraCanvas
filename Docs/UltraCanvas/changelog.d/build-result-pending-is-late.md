- **AGENTS.md says what a "Build result" that stays pending means.** The
  status is written by a job of its own, which waits for a runner behind
  every build leg of the account - on 2026-12-15 nineteen of them were
  queued, the oldest for 35 minutes, and a pull request whose Build run had
  ended green read pending for 20 minutes. Rule 8 of *Branch and
  pull-request rules* now says it is late, not red, that nothing is re-run
  or pushed to move it, and how the verdict is read from the run itself.

- **The delivery hook no longer calls `main`'s commits unpushed.**
  `.claude/hooks/check-delivery.sh` compared the branch with its copy on
  origin. After a squash merge GitHub deletes the branch, the clone keeps the
  stale copy, and a session restarting the branch from `main` (AGENTS.md,
  rule 2) carries `main`'s merge commit, which the hook then listed as
  "committed but not pushed" and blocked the turn on - as it did the commits
  `main` gained before the next session started. A commit the default branch
  holds is now delivered whatever the branch's copy says, and the
  session-start form fetches `main` before it lists anything.
  `scripts/tests/test_check_delivery.py` runs the hook on real repositories:
  an unpushed commit, a pushed branch, a squash-merged and restarted branch,
  and a branch restarted from a newer `main`.

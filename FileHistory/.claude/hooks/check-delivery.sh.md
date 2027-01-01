# .claude/hooks/check-delivery.sh

- **1.5.0** (2026-12-09) a commit the default branch already has is never unpushed: after a squash merge, or a branch restarted from main, its commits were listed against the branch's stale copy
- **1.4.0** a single-branch clone's branch is fetched once, so a pushed branch no longer reads as unpushed
- **1.3.0**

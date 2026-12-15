- **UltraDatabase: a cancel ends a SQLite statement's wait for a lock.**
  `sqlite3_interrupt` stops a statement that runs, not one waiting for
  another connection's lock, so `UltraDb_CancelQuery` and
  `UltraDb_CancelAsync` left such a statement waiting out the busy timeout's
  five seconds - and the asynchronous queries behind it in the connection's
  line with it. The SQLite driver now keeps that wait itself, in the same
  steps as SQLite's busy timeout, and a cancel ends it within one of them:
  the call answers `Cancelled` instead of `Busy`. Without a cancel nothing
  changes - five seconds, then `Busy`.

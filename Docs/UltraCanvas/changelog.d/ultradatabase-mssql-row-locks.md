- **UltraDatabase: row locks on SQL Server.** `UltraDb_RowLockSuffix` is
  `" FOR UPDATE"` on SQL Server as on PostgreSQL and MySQL, and the driver
  rewrites every `SELECT ... FOR UPDATE` it prepares, runs or opens as a
  cursor into table hints - `WITH (UPDLOCK, ROWLOCK)` after each table it
  reads - since T-SQL has no `FOR UPDATE` and refuses locking hints in
  `OPTION (TABLE HINT(...))`. A statement whose tables cannot be found for
  certain (`UNION`, `APPLY`, `INTO`, a subquery in `FROM`, ...) is refused
  with `Unsupported` rather than run unlocked, so code that relies on row
  locks - UltraFIBU's number sequences - is protected on SQL Server without
  a change.
- **UltraDatabase: `UltraDb_MssqlScriptBatches`.** A SQL Server script's
  `GO` batches as `UltraDb_ExecBatch` cuts them, for an editor that runs the
  batch under the caret (UltraDBAdmin's SQL tab).

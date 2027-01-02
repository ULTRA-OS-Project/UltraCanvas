- **UltraDatabase: a program that ended while DuckDB 2 was still at work could
  crash.** DuckDB 2 builds many of its tables only when a statement first needs
  them, and the end of the program destroyed those before the `duckdb` driver
  had stopped what was running. On Linux and macOS the driver now closes
  everything earlier, before any exit handler; a cursor being opened at that
  moment is closed too. Found by the Intel Mac build.
- **UltraDatabase: tested with DuckDB 2.0.1.** CI now runs its tests and
  UltraDBAdmin's on 2.0.1 on every system, and on Linux on 1.5.6 and 1.4.4 as
  before. DuckDB 2 no longer answers "Interrupted!" in place of a query's own
  error.
  - A file DuckDB 2 makes is not readable by 1.x unless the connection that
    makes it sets `storage_compatibility_version` (see *DuckDB* in
    `Docs/Modules/UltraDatabase/README.md`).

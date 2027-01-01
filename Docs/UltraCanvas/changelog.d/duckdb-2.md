- **UltraDatabase: tested with DuckDB 2.0.1.** The `duckdb` driver takes
  DuckDB 2 as it is; CI now runs its tests and UltraDBAdmin's on 2.0.1 on every
  system, and on Linux on 1.5.6 and 1.4.4 as before. DuckDB 2 no longer answers
  "Interrupted!" in place of a query's own error.
  - A file DuckDB 2 makes is not readable by 1.x unless the connection that
    makes it sets `storage_compatibility_version` (see *DuckDB* in
    `Docs/Modules/UltraDatabase/README.md`).

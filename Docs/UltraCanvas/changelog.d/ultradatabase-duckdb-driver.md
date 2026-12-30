- **UltraDatabase speaks DuckDB: `driver = "duckdb"`, for analytics on local
  data.** DuckDB is an embedded engine like SQLite, built for questions about
  millions of rows: a sum by group over two million took 5 ms where SQLite
  took 700. SQLite stays the default for an application's own data, where
  single inserts and look-ups are what counts and DuckDB is the slow one.
  Queries, prepared statements, transactions, scripts, cursors, cancelling and
  introspection all work as on the other engines.
  - **Nothing is bundled and no build needs it.** The library is about 70 MB,
    so the driver is in every build but the browser's and loads it at run time:
    the one the application names (`UltraDb_SetDuckdbLibrary`, new header
    `UltraDatabaseDuckdb.h`), the one `ULTRADATABASE_DUCKDB_LIBRARY` names, one
    beside the program, or the system's. Without one a connection answers
    `DriverNotFound` and says where it looked. DuckDB 1.4 or later.
  - **SQL reaches its own database and nothing else.** DuckDB's SQL can read and
    write any file and fetch extensions from the network; the driver turns that
    off and locks the settings. An application that wants `read_csv` switches
    `enable_external_access` on in the connection's options.
  - **A `COMMIT` that saved nothing is an error.** DuckDB answers success to the
    `COMMIT` of a transaction it had given up; here it fails, with the error
    that ended the transaction.
  - It works behind an UltraDBAdmin relay too.
  - CI fetches DuckDB's own release (`scripts/ci-fetch-duckdb.sh`) and runs the
    driver's tests on Linux, macOS and Windows, on Linux also against 1.4.
    `UltraDatabaseTests <part of a name>` runs only the tests so named.

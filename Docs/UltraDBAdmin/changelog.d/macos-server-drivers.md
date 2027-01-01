- **UltraDBAdmin for macOS opens PostgreSQL, MySQL / MariaDB and MongoDB
  servers.** The macOS package was built without their client libraries, so a
  connection to one said that its driver was missing; only SQLite and DuckDB
  opened. SQL Server still needs an ODBC manager, which the package has not.

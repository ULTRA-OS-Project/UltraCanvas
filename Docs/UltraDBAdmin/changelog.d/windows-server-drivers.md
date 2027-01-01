- **UltraDBAdmin for Windows opens PostgreSQL, MySQL / MariaDB and MongoDB
  servers.** The Windows package was built without their client libraries, so a
  connection to one said that its driver was missing; only SQLite, SQL Server
  and DuckDB opened. libpq, MariaDB Connector/C and MongoDB's C driver now come
  with the package, on x86_64 and on ARM.
- **The engine, operations, schema and server suites run on Windows**, and on
  x86_64 against PostgreSQL, MySQL and MongoDB as well.

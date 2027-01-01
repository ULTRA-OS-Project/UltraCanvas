- **UltraDBAdmin for Windows opens PostgreSQL, MySQL / MariaDB and MongoDB
  servers.** The Windows package was built without their client libraries, so a
  connection to one said that its driver was missing; only SQLite, SQL Server
  and DuckDB opened. libpq, MariaDB Connector/C and MongoDB's C driver now come
  with the package, on x86_64 and on ARM, and with Connector/C its plug-in for
  MariaDB accounts that sign in with PARSEC.
- **UltraDBAdmin from the portable Linux package signs in to MySQL 8 and
  later.** On a PC without `libmariadb3` of its own, an account with MySQL's
  standard sign-in was refused with "Plugin caching_sha2_password could not be
  loaded": the package had the client library without its plug-ins.
- **The engine, operations, schema and server suites run on Windows**, and on
  x86_64 against PostgreSQL, MySQL and MongoDB as well.

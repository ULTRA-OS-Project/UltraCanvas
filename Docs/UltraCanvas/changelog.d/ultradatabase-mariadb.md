- **UltraDatabase: MariaDB is tested as MariaDB, not only as MySQL.** The
  MySQL / MariaDB driver (MariaDB Connector/C) always registered both driver
  ids, `"mysql"` and `"mariadb"`, and kept MariaDB-only paths (sequences,
  `COLUMN_DEFAULT` written as SQL, the settings and status views of
  `UltraDatabaseServer.h`), but CI ran its tests against MySQL 8 alone, so
  none of them had ever met a MariaDB server. Linux CI now runs the
  `UltraDatabaseTests` binary a second time, against the MariaDB LTS in a
  container, with its connections opened as `"mariadb"`; all 106 tests pass
  there and on MariaDB 10.11.
  - New tests: `mysql_server_is_the_flavour_asked_for` (with
    `ULTRADB_TEST_MYSQL_FLAVOUR`, a MariaDB run that reached MySQL fails),
    `mysql_mariadb_driver_id_is_the_same_driver`, and
    `mariadb_sequences_returning_types_and_defaults`: a sequence is listed as
    a sequence and advanced with `NEXTVAL`, `INSERT ... RETURNING` and
    `DELETE ... RETURNING` hand their rows back from a prepared statement, the
    `UUID` and `INET6` types (10.7+) round-trip as text, and a column's
    default reads back as the SQL it was declared with (`'it''s'`, an
    expression, `NEXTVAL(...)`, none for `DEFAULT NULL`).
  - `Tests/UltraDatabase/test_mysql.h` takes the driver id from
    `ULTRADB_TEST_MYSQL_DRIVER` (default `"mysql"`).
  - `Docs/Modules/UltraDatabase/UltraDatabaseOverview.svg`: a diagram of the
    framework's modules, the applications on UltraDatabase and the engines it
    supports, shown at the top of the module's README.

- **UltraDatabase: Microsoft SQL Server and MongoDB drivers.** Two engines
  of Stage 3 are built into the module wherever their client library is
  found at configure time.
  - **SQL Server** (`driver = "sqlserver"` or `"mssql"`,
    `UltraDatabaseMssqlDriver.cpp`): over ODBC, with Microsoft's ODBC Driver
    18 / 17 for SQL Server or FreeTDS, whichever is installed
    (`options["odbc_driver"]` names one). `?` parameters are bound, never
    pasted; TLS verified by default (FreeTDS, which cannot verify, is refused
    unless `Require` is asked for); the password from UltraVault; scripts cut
    at `GO` lines as `sqlcmd` cuts them; streaming cursors, cancelling
    (`SQLCancel`), a read-only connection that rolls back and refuses any
    statement that wrote, migrations, the introspection of
    `UltraDatabaseSchema.h` and the server views of `UltraDatabaseServer.h`
    (`KILL` to stop a session), SSH tunnels.
  - **MongoDB** (`driver = "mongodb"` or `"mongo"`,
    `UltraDatabaseMongoDriver.cpp`): over the MongoDB C driver (libmongoc,
    Apache-2.0), used through the new document calls of
    `UltraDatabaseDocument.h` - `UltraDb_DocInsert`, `UltraDb_DocFind`,
    `UltraDb_DocUpdate`, `UltraDb_DocDelete`, `UltraDb_DocAggregate`,
    `UltraDb_DocCommand`, indexes and cursors. Values are bound into the JSON
    as `?` (`UltraDb_DocBindJson`), so a value cannot add a field or an
    operator; replica sets and `mongodb+srv` (Atlas) addresses; cancelling
    through `killOp` (an update or a replace only from libmongoc 1.22 - with
    1.21, Ubuntu 22.04's, it goes untagged, since that version puts the tag
    where the server refuses it); a read-only connection refuses every
    write, `$out` / `$merge` and every command that is not a read; the databases,
    collections, indexes and sampled fields through the introspection calls,
    and the server views.
  - `IUltraDbConnection` gains `Documents()` (a document store, `nullptr` for
    SQL engines) and `CreateVersionTableSql()` (the migrations table in the
    engine's own DDL); a SQL engine answers the document calls with
    `Unsupported`, MongoDB answers SQL the same way.
  - 23 new tests (129 in all): the `GO` splitter and the JSON binding without
    a server, and the rest against SQL Server 2022 (over FreeTDS and over
    Microsoft's ODBC Driver 18) and MongoDB 7. Linux CI installs
    `unixodbc-dev`, `tdsodbc` and `libmongoc-dev`, registers FreeTDS with
    unixODBC (Ubuntu's `tdsodbc` does not by default - a connection then
    reports unixODBC's "Can't open lib 'FreeTDS'"), checks that both drivers
    were configured in, and runs the suite against both servers in
    containers.
  - `Docs/Modules/UltraDatabase/UltraDatabaseOverview.svg` shows SQL Server
    and MongoDB as supported.

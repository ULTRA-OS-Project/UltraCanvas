# UltraCanvas/core/UltraDatabase/UltraDatabaseManager.cpp

- **0.9.0** the DuckDB driver
- **0.8.2** ultradb_internal::IsDocumentStore, for the relay's server
- **0.8.1** NextHandle: the asynchronous queries number their handles with the rest
- **0.8.0** UltraDb_DocInsertBatch, and IUltraDbDocumentStore::InsertBatch's default
- **0.7.0** the SQL Server and MongoDB drivers; the document calls (UltraDatabaseDocument.h); the migrations table in the engine's own DDL (CreateVersionTableSql)
- **0.6.0** SSH tunnels (UltraDatabaseTunnel.h): opened with a connection, closed with it; the server's status for a monitor (UltraDb_ServerStatus)
- **0.5.0** the MySQL / MariaDB driver, server administration (UltraDatabaseServer.h)
- **0.4.0** statement observers (UltraDb_AddStatementObserver)
- **0.3.3** Retired() is never destroyed: a close from an atexit handler wrote into it after its teardown
- **0.3.2** the SQLite driver reports a statement's own changes only
- **0.3.1**

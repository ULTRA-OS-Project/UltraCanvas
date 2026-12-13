- **Microsoft SQL Server and MongoDB connections.** The connection dialog
  offers *Microsoft SQL Server* (port 1433 when empty, `name\INSTANCE` for a
  named instance) and *MongoDB server* (27017, `host1,host2` for a replica
  set; the database is the one signed in to, `admin` when empty).
  - **SQL Server** speaks T-SQL throughout: Browse pages with `OFFSET ...
    FETCH`, `GO` batches in the SQL tab, `sp_rename`, `SELECT ... INTO`,
    `IDENTITY(1, 1)`, `TRUNCATE TABLE`, `DBCC CHECKDB` / `CHECKTABLE`,
    statistics and index rebuilds as maintenance, structure edits with
    `ALTER COLUMN`, routines from `sys.objects` edited as `CREATE OR ALTER`,
    completion from `INFORMATION_SCHEMA`. Explain and a schema's SQL dump
    are refused with the reason; a default change, a named constraint on SQL
    Server, is refused with the SQL to write instead.
  - **A Documents tab for MongoDB.** A collection picked in the tree shows
    its documents 50 at a time, with a filter and a sort written as JSON and
    the count of what the filter finds; the document selected is edited as
    JSON and saved by its `_id` (replaced whole; a new `_id` is refused),
    inserted with *New*, or deleted. A collection of another database is
    reached on a session of its own. The tree's menu on MongoDB offers the
    documents, *Drop collection* and the Server tab.

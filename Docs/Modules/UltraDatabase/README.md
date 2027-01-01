# UltraDatabase

**Unified database access layer for ULTRA OS.**
Sibling of `UltraCanvas` (UI), `UltraNet` (networking) and `UltraAI`
(AI capabilities).

![UltraCanvas modules, the applications on UltraDatabase and the database engines it supports](UltraDatabaseOverview.svg)

UltraDatabase gives every ULTRA OS app one central place to define,
open and use database connections — embedded or networked — behind a
single, safe, uniform API. Apps name a connection once and query it
from anywhere; which engine actually backs that connection (SQLite,
PostgreSQL, MySQL/MariaDB, …) is a configuration detail, not something
the app code hard-codes.

> Status: **Stage 1 implemented, the PostgreSQL and MySQL / MariaDB drivers
> from Stage 2, the Microsoft SQL Server, MongoDB and DuckDB drivers from Stage 3,
> schema introspection, server administration, streaming
> cursors, per-statement scripts, cancelling, statement observers and
> encryption at rest for SQLite.**
> The SQLite core, connection registry, parameterized queries, prepared
> statements, transactions and versioned migrations are built and tested —
> `UltraCanvas/{include,core}/UltraDatabase/`, library target `UltraDatabase`
> (`libultradatabase.a`), test suite `Tests/UltraDatabase`
> (`ULTRACANVAS_BUILD_DATABASE_TESTS=ON`, 169 tests, the PostgreSQL, MySQL,
> SQL Server and MongoDB ones against a live server where one is configured,
> the DuckDB ones where its library is found). The **PostgreSQL**
> driver (`UltraDatabasePostgresDriver.cpp`, over libpq) is built whenever
> libpq is found at configure time; it takes `?` placeholders, verifies TLS by
> default and reads the password from UltraVault. UltraFIBU's multi-user mode
> runs on it, and CI tests it against a real server (`Tests/UltraFIBU`). The
> **MySQL / MariaDB** driver (`UltraDatabaseMysqlDriver.cpp`, over MariaDB
> Connector/C) is built whenever libmariadb is found, and speaks to MariaDB
> and MySQL servers alike: the same `?` placeholders, as server-side prepared
> statements, TLS verified by default, the password from UltraVault. Its
> driver id is `"mysql"` or `"mariadb"` - the same driver under either name -
> and CI runs its tests against both servers: MySQL 8 and the MariaDB LTS. The
> **Microsoft SQL Server** driver (`UltraDatabaseMssqlDriver.cpp`, over ODBC)
> is built whenever an ODBC driver manager is found, and uses Microsoft's
> ODBC Driver 18 / 17 for SQL Server or FreeTDS, whichever is installed. The
> **MongoDB** driver (`UltraDatabaseMongoDriver.cpp`, over the MongoDB C
> driver) is built whenever libmongoc, 1.x or 2.x, is found; MongoDB is a document store,
> used through the document calls of `UltraDatabaseDocument.h`. CI tests both
> against a real server. The **DuckDB** driver (`UltraDatabaseDuckdbDriver.cpp`),
> for analytics on local data, is in every build but the browser's and loads
> DuckDB's library at run time, where the machine or the application brings
> one ([DuckDB](#duckdb-analytics-on-local-data)). Asynchronous queries (`UltraDb_QueryAsync`) run on
> a worker pool of the module's own; connection pooling described below is
> still the Stage 2/3 plan.

---

## Why it exists

Persistence is exactly the kind of concern an OS owns once. Without a
shared module, every app re-implements the same things and gets the
hard parts wrong:

- **Connection management** — opening, pooling, reconnecting, closing;
  keeping one place that knows how to reach each database.
- **Different engines, one API** — an app should read/write rows the
  same way whether the data lives in an embedded SQLite file or a
  remote PostgreSQL cluster, and should be able to *switch* without a
  rewrite (prototype on SQLite, deploy on Postgres).
- **Safety** — parameterized queries so SQL injection is not even
  possible by default; TLS for networked engines; credentials pulled
  from **UltraVault**, never embedded in app code or config files.
- **Threading** — database calls are blocking I/O; every app otherwise
  invents its own worker-thread dance and freezes the UI when it gets
  it wrong.

UltraDatabase centralises all of that behind a stable C-style API
(`UltraDb_*` free functions + opaque `UltraDbHandle`s), the same shape
as UltraNet. It **bundles SQLite** for the zero-configuration embedded
case and wraps the native client libraries of the other engines
(`libpq`, `libmariadb`, …) behind a driver-plugin architecture, so
engines can be added or swapped without touching the core or the
callers.

---

## Core idea: named connections

The heart of the module is a **connection registry**. A connection is
described once — as a small config object or an entry in a config file
— and given a **name**. Everything else in the app refers to it by that
name. Credentials are a UltraVault key, never literal secrets.

```cpp
#include <UltraDatabase/UltraDatabase.h>

// Register a named connection (typically once, at startup).
UltraDbConnectionConfig mail;
mail.name       = "mail";                      // referenced everywhere by this
mail.driver     = "sqlite";                    // embedded, zero-config
mail.database   = "~/.local/share/UltraMail/erika/mail.db";
UltraDb_RegisterConnection(mail);

UltraDbConnectionConfig crm;
crm.name        = "crm";
crm.driver      = "postgresql";                // networked
crm.host        = "db.internal";
crm.port        = 5432;
crm.database    = "customers";
crm.credentials = "vault:crm-readwrite";       // resolved via UltraVault
crm.tls         = UltraDbTls::Require;
UltraDb_RegisterConnection(crm);
```

Switching the CRM app from Postgres to MySQL later is a one-line change
to `driver`/`host` in this config (or in `connections.json`) — no query
code changes, because the query API is engine-independent.

Connections are **pooled**: `UltraDb_RegisterConnection` does not open a
socket; the pool opens and reuses physical connections lazily as
queries run, and reconnects on drop. `UltraDb_CloseConnection(name)`
drains and removes a pool.

Re-registering or closing a name never pulls a connection out from under a
call that is using it, on any thread. Each call holds its connection until it
returns, and so does every open statement, cursor and transaction handle. The
old connection closes when the last of them ends; every call that starts after
the change uses the new registration. Closing a handle (`UltraDb_Finalize`,
`UltraDb_CloseCursor`) while another thread's call on it runs works the same
way: the handle is gone for later calls, and the running one finishes.
`UltraDb_CancelQuery(name)` still reaches a statement that began on the name
before it was re-registered or closed, so a Stop button keeps working while
the connection's settings change under it.

---

## Engines at a glance

### Core (bundled, in module)

| Engine | Use | Backing library |
|---|---|---|
| **SQLite** | Embedded, single-file, zero-config; the default for app-local storage | bundled amalgamation |
| SQLite (encrypted) | At-rest encryption for local data | SQLCipher-compatible, opt-in |

SQLite ships inside the module so every app has working local
persistence with no external server and no extra dependency.

### Driver-supplied (built into the module from `UltraCanvas/core/UltraDatabase/`)

| Engine | Category | Backing library |
|---|---|---|
| PostgreSQL | Relational (SQL) | `libpq` - built into the module when found |
| MySQL / MariaDB | Relational (SQL) | `libmariadb` (MariaDB Connector/C, LGPL-2.1, linked dynamically) - built into the module when found |
| Microsoft SQL Server | Relational (SQL) | ODBC (`odbc32` on Windows, unixODBC / iODBC elsewhere) with Microsoft's ODBC Driver 18 / 17 for SQL Server or FreeTDS - built into the module when an ODBC driver manager is found |
| DuckDB | Embedded analytics (OLAP) | `libduckdb` 1.4 or later (MIT) - the driver is always built and loads the library at run time ([DuckDB](#duckdb-analytics-on-local-data)); not bundled |
| Redis / Valkey | Key-value cache | `hiredis` |
| MongoDB | Document store | `libmongoc` (MongoDB C driver, Apache-2.0) - built into the module when found |

Each engine is added through the `IUltraDbDriverPlugin` interface in
`UltraDatabase/UltraDatabasePlugins.h` and registered with
`UltraDb_RegisterDriver` — no caller changes to add an engine. Today every
driver is compiled into the module from `UltraCanvas/core/UltraDatabase/`
wherever its client library is found (DuckDB's needs none to build); drivers as loadable plug-in libraries
(`Plugins/UltraDatabase/`, the way UltraNet adds SMTP/MQTT/SSH) are planned. The
relational drivers expose the full SQL query API below; non-relational
drivers expose their natural verbs: MongoDB the document calls of
`UltraDatabaseDocument.h` (below).

---

## Architecture

```
App / Module (UltraMail, ULTRA Store, UltraAI, ...)
  │
  ├─► UltraDb_RegisterConnection / Query / Exec / Prepare / Transaction*
  │     │
  │     ├─► Connection registry + pool          (named connections)
  │     │
  │     ├─► SQLite core                          (bundled, embedded)
  │     │
  │     └─► Driver manager
  │            └─► IUltraDbDriverPlugin          (postgresql, mysql, ...)
  │                   └─► libpq / libmariadb / ODBC / ...
  │
  ├─► UltraVault                                 (connection credentials)
  └─► UltraNet                                   (TLS transport for remote engines, opt.)
```

- Single C-style entrypoint surface (`UltraDb_*`).
- Opaque `UltraDbHandle` (`uint64_t`) for prepared statements,
  transactions, streaming cursors and async queries. Zero is invalid.
- `UltraDbResult` for every blocking operation — explicit error code,
  message, driver, SQLSTATE, affected-row count, timing.
- Sync **and** async queries (`UltraDb_QueryAsync`: the result to a
  callback on a worker thread); cancellation via
  `UltraDb_CancelQuery(connection)` or `UltraDb_CancelAsync(handle)` from any
  thread.
- Engine additions are **driver-only** — the core does not change to
  support a new DBMS.

---

## Query API

Uniform across relational engines. **Parameter binding is mandatory in
spirit** — the API always takes values separately from SQL text, and
the placeholder style (`?`, `$1`, `:name`) is normalised per driver, so
callers never concatenate user input into SQL.

```cpp
// The app's own flag bits, as its schema stores them.
constexpr int64_t kFlagSeen = 1, kFlagAnswered = 2;

// One-shot read. Values are bound, never interpolated.
UltraDbResultSet rs;
if (UltraDb_Query("mail",
        "SELECT uid, subject, flags FROM messages "
        "WHERE folder = ? AND (flags & ?) = 0 "
        "ORDER BY date DESC LIMIT ?",
        { "INBOX", kFlagSeen, 50 }, rs)) {
    for (const auto& row : rs) {
        uint32_t     uid     = row["uid"].AsU32();
        std::string  subject = row["subject"].AsString();
    }
}

// One-shot write. Returns affected-row count in the result.
UltraDbResult r = UltraDb_Exec("mail",
    "UPDATE messages SET flags = flags | ? WHERE uid = ?",
    { kFlagAnswered, uid });

// Prepared statement, reused in a loop.
UltraDbHandle stmt = UltraDb_Prepare("mail",
    "INSERT INTO messages(uid, folder, subject, date, flags) "
    "VALUES(?, ?, ?, ?, ?)");
for (const auto& m : batch)
    UltraDb_ExecPrepared(stmt, { m.uid, m.folder, m.subject, m.date, m.flags });
UltraDb_Finalize(stmt);

// Transaction — all-or-nothing.
UltraDbHandle tx = UltraDb_Begin("mail");
UltraDb_ExecInTx(tx, "UPDATE folders SET uidnext = ? WHERE name = ?", { next, "INBOX" });
UltraDb_ExecInTx(tx, "INSERT INTO messages(uid, folder) VALUES(?, ?)", { next, "INBOX" });
UltraDb_Commit(tx);        // or UltraDb_Rollback(tx)

// Async query — returns at once; the result goes to a callback on a
// UltraDatabase worker thread. Post it to the UI thread from there.
UltraDbHandle h = UltraDb_QueryAsync("crm",
    "SELECT * FROM contacts WHERE name LIKE ?", { "%" + term + "%" },
    [](UltraDbResult result, UltraDbResultSet rows) {
        // runs on the worker: hand result and rows to the UI thread
    });
UltraDb_CancelAsync(h);   // the Stop button; UltraDb_WaitAsync(h) waits for the callback

// Any work in the connection's line, on the same workers - here a
// transaction, kept in order with the queries started around it.
auto moved = std::make_shared<int64_t>(0);
UltraDb_RunAsync("crm",
    [moved] {
        UltraDbHandle tx = UltraDb_Begin("crm");
        UltraDbResult r = UltraDb_ExecInTx(tx, "UPDATE contacts SET list = ? WHERE list = ?", { "b", "a" });
        if (!r) { UltraDb_Rollback(tx); return r; }
        *moved = r.affectedRows;
        return UltraDb_Commit(tx);
    },
    [moved](UltraDbResult result) { /* post result and *moved to the UI thread */ });

// Streaming cursor for large result sets: a page at a time, never all of it.
UltraDbHandle cur = UltraDb_OpenCursor("crm", "SELECT * FROM events WHERE day > ?", { since });
UltraDbResultSet page;
bool exhausted = false;
while (!exhausted && UltraDb_FetchRows(cur, 1000, page, exhausted))
    for (const auto& row : page) { /* ... */ }
UltraDb_CloseCursor(cur);

// A pasted script, every statement with its own result (a SQL console).
std::vector<UltraDbStatementResult> results;
UltraDb_ExecBatch("crm", script, results);   // stops after the first failure

// Stop it from the UI thread: the running call returns Cancelled.
UltraDb_CancelQuery("crm");
```

**Cursors** step the statement as pages are asked for on SQLite; on
PostgreSQL they are server-side - `WITH HOLD` outside a transaction, so the
connection is free for other statements between pages, `WITHOUT HOLD`
inside one, where they end with it. **Scripts** are split as psql splits
them on PostgreSQL (semicolons outside text, comments and `BEGIN ATOMIC`
bodies), by SQLite itself on SQLite, and as the mysql client splits them on
MySQL / MariaDB (`DELIMITER` lines, `BEGIN ... END` bodies, `#` comments,
backslash escapes); each statement reports its text, outcome and rows.
`UltraDb_MysqlScriptStatements(script)` gives the same MySQL split as byte
offsets - where each statement begins, ends and its terminator ends - for
an editor that runs the statement under the caret or counts a file's
statements before it imports them. **Cancelling** uses `sqlite3_interrupt` and `PQcancel`,
both safe from another thread while the statement holds the connection.
On SQLite a statement waiting for another connection's lock - the busy
timeout's five seconds, after which it answers `Busy` - is no running
statement `sqlite3_interrupt` can reach: the driver keeps that wait itself
and a cancel ends it at once, the call answering `Cancelled`. A cancel
reaches the call under way, never the next one.

**Watching statements.** `UltraDb_AddStatementObserver` reports every
statement that runs through the calls above, on any connection, once it has
ended: its kind (query, exec, transaction, a script's statement, a cursor,
introspection), its text, how many values were bound - never the values -
the rows it returned, whether it ran in a transaction, its time and its
outcome. An admin tool's SQL log is one observer (UltraDBAdmin's); a debug
trace another. With no observer added nothing is timed or copied.

```cpp
const int id = UltraDb_AddStatementObserver([](const UltraDbStatementEvent& e) {
    // On the thread that ran it, outside every lock of the module: quick and thread-safe.
    std::fprintf(stderr, "%s: %zu rows, %s\n", e.connection.c_str(), e.rows, e.sql.c_str());
});
UltraDb_RemoveStatementObserver(id);
```

**Values.** `UltraDbValue` is a small variant: null, bool, int64,
double, text (UTF-8), blob (bytes), and timestamp. Typed accessors
(`AsU32`, `AsString`, `AsBlob`, `IsNull`, …) with defined coercion
rules. Column access by name or index.

**Schema & migrations.** `UltraDb_Migrate(name, steps)` runs an ordered,
versioned list of migration steps inside a transaction and records the
applied version in a `ultradb_schema_version` table, so an app brings
its own schema up to date on launch regardless of engine.

### Introspection, names and column metadata

`UltraDatabaseSchema.h` asks the engine what a database holds — the first
step of the UltraDBAdmin plan (`Docs/Research/UltraDBAdminDesignProposal.md`,
stage 0) and what anything that reads a schema it did not write needs. One
engine-neutral model, filled by each driver from its own catalog: SQLite's
`sqlite_master` and table-valued pragmas, PostgreSQL's `pg_catalog`.

```cpp
std::vector<std::string> schemas;               // SQLite: "main", "temp", ATTACHed
UltraDb_ListSchemas("crm", schemas);            // PostgreSQL: namespaces, minus pg_*

std::vector<UltraDbObjectSummary> objects;      // tables, views, materialized views,
UltraDb_ListObjects("crm", "public", objects);  // foreign tables, sequences

UltraDbTableSchema t;                           // columns (type, null, default, identity,
UltraDb_DescribeTable("crm", "public", "orders", t);  // generated, collation, comment),
                                                // primary key, foreign keys with actions,
                                                // indexes, triggers, view text, size

// A NAME cannot be bound, so it is quoted - by the engine's rules, through
// the one function that does it. Never splice a name in any other way.
std::string table;
if (UltraDb_QuoteQualifiedName("crm", t.schema, t.name, table))
    UltraDb_Query("crm", "SELECT * FROM " + table + " WHERE id > ? LIMIT ?", { lastId, 50 }, rs);

// What each result column is and where it came from.
for (const UltraDbColumnInfo& c : rs.ColumnInfo())
    ;  // c.declaredType ("numeric(12,2)"), c.sourceSchema / sourceTable / sourceColumn
```

On MySQL and MariaDB a schema is a database: one connection lists every
database its user may see (but the server's own: `mysql`,
`information_schema`, `performance_schema`, `sys`), read from
`information_schema`; a column's default comes back as it would be written
in the DDL on both servers (`'none'`, `0`, `current_timestamp()`), whatever
each reports. Names are quoted with backticks.

**MariaDB.** Open a MariaDB server with `driver = "mariadb"` (or `"mysql"`:
the same driver). What only MariaDB has works through the same calls: a
sequence (10.3+) is listed as `UltraDbObjectKind::Sequence` and read with
`SELECT NEXT VALUE FOR seq` (or `nextval(seq)`); `INSERT ... RETURNING` and `DELETE ... RETURNING`
(10.5+) are run with `UltraDb_Query`, which hands back their rows; the
`UUID` and `INET6` types are `Text`, bound and read as their text form; a
`DEFAULT nextval(seq)` or `DEFAULT (expression)` column reports that
expression as its default.

**Microsoft SQL Server.** Open it with `driver = "sqlserver"` (or `"mssql"`).
`host` is a server name or `server\instance`; `port` defaults to 1433. The
ODBC driver is the newest installed of Microsoft's ODBC Driver 18 / 17 for
SQL Server and FreeTDS, or the one named in `options["odbc_driver"]`;
`options["connect_timeout"]` (seconds) and
`options["host_name_in_certificate"]` are the other options, and any other
is refused. With no `user` it signs in as the program's Windows (or
Kerberos) user. `UltraDbTls::VerifyFull`, the default, verifies the
server's certificate - which FreeTDS cannot do, so with FreeTDS it is
refused and `Require` (encrypted, not verified) has to be asked for. On
Debian and Ubuntu the `tdsodbc` package registers FreeTDS with unixODBC only
when asked, so `odbcinst -q -d` may not list it; `sudo odbcinst -i -d -f
/usr/share/tdsodbc/odbcinst.ini` registers it. Scripts
are cut at `GO` lines as `sqlcmd` cuts them, `GO 5` included. A schema is a
SQL Server schema (`dbo`, ...) of the connection's database; names are
quoted with brackets. `decimal`, `money`, dates and times come back as
`Text`, `bit` as `Boolean`, `nvarchar(max)` and `varbinary(max)` whole. A
result column's source table is reported over Microsoft's driver, not over
FreeTDS. A read-only connection runs each statement in a transaction it
then rolls back, refusing it if it wrote anything outside `tempdb`.
**Row locks.** T-SQL has no `FOR UPDATE`, and SQL Server refuses a locking
hint given in a query's `OPTION` clause, so the driver takes the portable form
and rewrites it: `UltraDb_RowLockSuffix` is `" FOR UPDATE"` here too, and a
`SELECT ... FOR UPDATE` - prepared, run or opened as a cursor - runs with
`WITH (UPDLOCK, ROWLOCK)` after every table it reads:
`SELECT n FROM sequenz WHERE name = ? FOR UPDATE` becomes
`SELECT n FROM sequenz WITH (UPDLOCK, ROWLOCK) WHERE name = ?`. In a
transaction the rows read are held until it ends, as on the other servers:
a second transaction asking for the same rows waits, while plain reads and
other rows go on. What the rewrite cannot place a hint in for certain - a
`UNION`, `EXCEPT` or `INTERSECT`, `APPLY` or `PIVOT`, `SELECT ... INTO`, a
subquery or a function in `FROM`, a table that already has hints - is
refused with `Unsupported` before anything runs: a statement asking for a
lock never runs without one. Code written for PostgreSQL and MySQL
(UltraFIBU's number sequences, for one) is protected on SQL Server unchanged.

**MongoDB.** Open it with `driver = "mongodb"` (or `"mongo"`); `database`
is the database the document calls work in, `host` a host, a comma-separated
replica set (`a:27017,b:27017`) or a socket file. Options: `srv`
(`"true"`: a `mongodb+srv://` address, as Atlas gives), `auth_source`,
`auth_mechanism`, `replica_set`, `direct_connection`, `tls_ca_file`,
`app_name`, `connect_timeout` (seconds); any other is refused. `VerifyFull`
verifies the certificate, `Require` encrypts without checking it, `Prefer`
and `Disable` send plaintext. SQL is refused with `Unsupported`; the
document calls are the API:

```cpp
#include <UltraDatabase/UltraDatabase.h>

void Contacts() {
    std::string id;
    UltraDb_DocInsert("crm", "contacts", R"({"name": ?, "age": ?, "tags": ["new"]})", { "Erika", 36 }, &id);

    UltraDbFindOptions options;
    options.sort = R"({"age": -1})";
    options.limit = 20;
    std::vector<std::string> docs;   // each document as relaxed Extended JSON
    UltraDb_DocFind("crm", "contacts", R"({"age": {"$gte": ?}})", { 18 }, options, docs);

    UltraDbDocumentWrite w;
    UltraDb_DocUpdate("crm", "contacts", R"({"name": ?})", R"({"$set": {"seen": true}})", { "Erika" },
                      UltraDbDocUpdate::One, false, w);

    // Different documents - a file's - in one round trip, not ordered.
    const std::vector<std::string> file = { R"({"_id": 7, "name": "Ada"})", R"({"name": "Linus", "langs": ["C"]})" };
    UltraDb_DocInsertBatch("crm", "contacts", file, false, w);
    size_t alreadyThere = 0;
    for (const UltraDbDocumentError& refused : w.errors)
        if (refused.duplicateKey) ++alreadyThere;   // else: refused.index, refused.message
}
```

Values are bound into the JSON, never pasted: each `?` outside a string
takes the next value, as Extended JSON (`{"$numberLong": "36"}`, a string
escaped), so a value cannot add a field or an operator of its own. Every
call is reported to the statement observers, without its values.

`UltraDb_DocInsertMany` inserts one template, bound with a row of values
each; `UltraDb_DocInsertBatch` inserts a list of different documents - a
file's - as one `insertMany`, a round trip for thousands of them (libmongoc
splits a batch past 48 MB or 100,000 documents, the numbering kept). Not
ordered, the server writes every document it can and `w.errors` lists each
one refused: its place in the list, the result code, the server's code
(`11000` a duplicate key, `121` a validation rule) and `duplicateKey`, so an
import can leave out what the collection already has, as `mongoimport`
does. Ordered, the first refused ends it. JSON that does not parse, or is
an array, is refused before it is sent.

Every JSON the calls take is an object (`{...}`) but a pipeline and an
update of fields, which may be a pipeline of stages (`[{"$set": ...}]`): an
array given as a document, a replacement, a filter, a projection, a sort, a
command or index keys is refused with `InvalidArgument` - MongoDB would read
it as an object with the fields `"0"`, `"1"`, ..., a filter that matches
nothing without a word. The result is the first refusal
(`document 7: ...`), `affectedRows` what was written. A document store
without a batch of its own (`IUltraDbDocumentStore::InsertBatch`) inserts
them one at a time.
`UltraDb_DocOpenCursor` reads a large result a page at a time, and
`UltraDb_CancelQuery` ends the connection's running operations (`killOp`)
- an update or a replace only from libmongoc 1.22 on: 1.21 (Ubuntu 22.04's)
cannot tag one so that it can be found.
A read-only connection refuses every writing call, a pipeline with `$out`
or `$merge`, and every command that is not a read. The introspection calls
work too: the databases are the schemas, the collections and views the
objects, and `UltraDb_DescribeTable` reports a collection's indexes, size
and the fields a sample of its documents holds, with their BSON types.

`UltraDb_ListConnections()` lists the registered connection names. A driver
that cannot introspect answers `Unsupported`. On PostgreSQL the column
metadata costs one catalog query per table the first time and nothing after
(cached per connection, emptied by DDL on that connection; inside a
transaction the lookup runs under a savepoint, so it cannot abort the
caller's work). SQLite reports a column's source table where the library
has `SQLITE_ENABLE_COLUMN_METADATA` (checked at configure time).

**Numbers.** PostgreSQL `numeric` comes back as `Text`, exactly as stored
(`AsDouble` still converts it for a caller that wants a double); `float8`
and `float4` as `Double`. Numbers cross the driver dot-decimal in both
directions whatever the process's locale, and `AsString()` of a `Double` is
dot-decimal too: the shortest text that reads back exactly (`3.14`, not
`3,140000`). MySQL's `DECIMAL` is `Text` too, and so is an unsigned
`BIGINT` too large for an `Int`; a BIT column is the `Int` its bits make, a
`BINARY` / `VARBINARY` / `BLOB` column a `Blob`, a date or time its text.

### Server administration

`UltraDatabaseServer.h` is what a server is doing and how it is set up - the
Server tab of UltraDBAdmin (the proposal's G10). One shape for PostgreSQL
and MySQL / MariaDB, fixed column names whatever the engine; SQLite has no
server and answers `Unsupported`.

```cpp
UltraDbResultSet rows;
UltraDb_ServerSessions("crm", rows);          // id, user, database, application, client,
                                              // state, running (s), waiting, query, this_session
UltraDb_ServerSettings("crm", "mem", rows);   // name, value, unit, category, description, source
UltraDb_ServerSizes("crm", "public", rows);   // kind, name, bytes, data_bytes, index_bytes
UltraDb_ServerStatus("crm", rows);            // name, value, counter - for a monitor to sample

std::string sql;                              // what a confirmation shows first:
UltraDb_StopSessionSql("crm", id, false, sql);  // SELECT pg_cancel_backend(42) / KILL QUERY 42
bool stopped = false;
UltraDb_StopSession("crm", id, false, stopped); // false: gone, or not this user's to stop
```

The asking session is never stopped from itself. A settings filter matches
the name or the description in any case, `%` and `_` typed in it taken as
themselves. MySQL's settings come from `performance_schema` (with where each
value came from), MariaDB's from `information_schema.SYSTEM_VARIABLES` (with
a description for each).

`UltraDb_ServerStatus` is what a monitor samples every few seconds: a row per
measure the engine keeps, each a gauge (`connections`, `active` - not
counting the asking session) or a counter that only grows (`queries`,
`transactions`, `rows_read`, `rows_written`, `cache_reads`, `disk_reads`,
`bytes_received`, `bytes_sent`); the differences of two readings are the
server's load. PostgreSQL's come from `pg_stat_activity` and
`pg_stat_database` summed over its databases (no statement count or traffic
there), MySQL's and MariaDB's from `SHOW GLOBAL STATUS` - InnoDB's row
counts, or on MariaDB 10.6 and later, which keeps none, the handler's.

### SSH tunnels

A server behind a bastion - only the bastion's SSH port open - is reached
through an SSH tunnel (`UltraDatabaseTunnel.h`, the proposal's G9). The
connection's options name the bastion; `host` and `port` stay the
database's, as the bastion reaches it. When the connection opens, the tunnel
opens first, and the driver connects through it; every session the driver
opens for the connection (a MySQL cursor's, a cancel's) goes through the same
tunnel, and the tunnel closes with the connection.

```cpp
UltraDb_UseUltraNetSshTunnels();                       // once: UltraDatabaseSshTunnel.h

cfg.host = "db.internal";                              // as the bastion reaches it
cfg.options["ssh_host"] = "bastion.example.com";
cfg.options["ssh_user"] = "deploy";
cfg.options["ssh_credentials"] = "vault:crm.ssh";      // a password or a private key, in UltraVault
cfg.options["ssh_key_passphrase"] = "vault:crm.ssh-passphrase";
cfg.options["ssh_host_key"] = "SHA256:Rf5Z...";        // trusted; "": known_hosts decides
```

The module opens no socket itself: the application installs an opener once
(`UltraDb_SetTunnelOpener`). `UltraDatabaseSshTunnel.h` is one over UltraNet's
SSH plug-in, header-only, so UltraDatabase links no network library and only
a program that includes it carries the bridge. The secrets are read from
UltraVault by the module, handed to the opener and wiped. An unknown bastion
key fails the connection with `HostKeyUnknown` and the key in
`UltraDbResult::hostKeyFingerprint` - for the user to compare and trust - and
a changed one with `HostKeyChanged`; neither is ever accepted on its own.

Through the tunnel the driver connects to 127.0.0.1 (`ThroughTunnel` on the
driver): PostgreSQL as `hostaddr`, with the certificate still checked against
`host`; MySQL's Connector/C can check a certificate only against the address
it connects to, so `VerifyFull` through a tunnel is refused with that reason
(`Require`, or no TLS, is the choice there - the SSH tunnel itself encrypts
the way to the bastion). A tunnel to SQLite, or to a socket, is refused.

### Through a relay

An application that cannot reach a database itself - a page in a browser,
which opens no TCP connection and must hold no password - reaches it
through a relay on the database's side (`UltraDatabaseRelay.h`): the
`relay` driver sends every call of a connection there, and the relay runs
it on a connection configured on its own side and answers. Queries,
scripts, cursors, cancelling, introspection and server administration all
go through it unchanged, so an application written against UltraDatabase
works through a relay as it is.

A MongoDB connection works through it too: the relay says it opened a
document store, and the client's connection then answers the document calls
of `UltraDatabaseDocument.h` - inserts, finds, counts, updates, deletes,
aggregations, commands, indexes and document cursors - each sent across with
its JSON already bound (so the relay's audit log shows the values, where a
SQL statement shows its `?`). A relay offers a database, not a server: on a
document store `UltraDb_ListSchemas` names the connection's own database
alone, and the introspection calls refuse another. A *read* grant opens the
MongoDB driver read-only, so every write is refused before it is sent.

```cpp
UltraDb_UseUltraNetRelay();                            // once: UltraDatabaseRelayUltraNet.h

UltraDbConnectionConfig cfg;
cfg.name = "crm";
cfg.driver = "relay";
cfg.host = "wss://db.example.com/relay";               // the relay
cfg.database = "crm";                                  // a connection it offers, by name
cfg.options["relay_token"] = token;                    // the user's token
UltraDb_RegisterConnection(cfg);

std::vector<UltraDbRelayConnection> offered;           // what this token may open
UltraDb_RelayConnections("wss://db.example.com/relay", token, offered);
```

The transport is the application's (`UltraDb_SetRelayConnector`):
`UltraDatabaseRelayUltraNet.h`, header-only, is one over UltraNet's
WebSocket (it needs a libcurl built with WebSocket support - 7.86 or later,
`ws` among its protocols); a browser build passes one over Emscripten's
WebSocket. The wire format is JSON text, one request and one answer per
message, matched by `id`, so a cancel goes out while a query waits.

The other side is `UltraDbRelayServer`: it is given the connections it
offers by name - the client cannot name a host, so the relay is no proxy
into the network - and its users by the SHA-256 of their tokens
(`UltraDb_RelayTokenHash`), each with *read* or *write* access to each
connection; *read* opens the connection in the driver's read-only mode, so
the database refuses a change whatever the client sends. Its limits
(`UltraDbRelayLimits`) cap the rows of a page and of a result, the requests
a minute and the sessions of a user, and how long a request may run: a
query, a script or a cursor's page still running after
`statementTimeoutSeconds` (300 by default) is stopped - a watchdog thread
cancels the session's own connection, which works on every engine - and
answered `Cancelled`, saying why. Every statement it runs reaches the audit
callback with the user and the address that ran it. It answers requests and
opens no socket: the listener and TLS around it are the program's
(`Apps/UltraDBAdmin/relay`).

Besides the tokens, a program may sign its users in its own way:
`SetSignIn(label, check)` gives the server a callback asked about a token no
user's hash matches - the relay program's OpenID Connect sign-in hands out
tickets and knows them - and a label clients show; a client asks
`UltraDb_RelaySignInOffer(url, label)` what sign-in a relay offers before it
has any token.

---

### DuckDB: analytics on local data

DuckDB is an embedded engine like SQLite - a library and a file, no server -
built for the opposite work: it stores columns, not rows, and answers a
question about millions of rows by reading only the columns it needs, on every
core. The `duckdb` driver gives it to an application under the same API.
**SQLite stays the default** for an application's own data; DuckDB is for
reports, statistics and imports over a lot of it. Two million rows of events
and 50,000 customers, timed on one machine through this API (DuckDB 1.5.6):

| | DuckDB | SQLite |
|---|---|---|
| Count and sum by group, over all rows | 5 ms | 700 ms |
| Best customers (join, group, sort) | 55 ms | 1,360 ms |
| 5,000 single-row inserts in a transaction | 2,400 ms | 10 ms |
| 5,000 look-ups by key | 2,000 ms | 30 ms |
| The file | 14 MB | 66 MB |

```cpp
UltraDbConnectionConfig cfg;
cfg.name = "stats";
cfg.driver = "duckdb";
cfg.database = "~/.local/share/MyShop/stats.duckdb";   // or ":memory:"
cfg.options["memory_limit"] = "2GB";                   // any DuckDB setting, by its name
UltraDb_RegisterConnection(cfg);

UltraDbResultSet months;
UltraDbResult r = UltraDb_Query("stats",
    "SELECT date_trunc('month', day) AS month, sum(total) AS turnover"
    " FROM sales WHERE country = ? GROUP BY ALL ORDER BY month", {"TH"}, months);
if (r.code == UltraDbResultCode::DriverNotFound) {
    // No DuckDB on this machine: r.message says where it was looked for.
}
```

- **The library is not part of UltraCanvas.** It is about 70 MB, more than
  most applications that would use it, so the driver is always there and loads
  `libduckdb` (Windows: `duckdb.dll`) when the first connection opens: the one
  `UltraDb_SetDuckdbLibrary` names (`UltraDatabaseDuckdb.h`), else the
  environment variable `ULTRADATABASE_DUCKDB_LIBRARY`, else beside the
  program and in its `lib` (macOS: `Frameworks`) folder, else where the system
  keeps libraries. An application that needs DuckDB ships it beside itself;
  `UltraDb_LoadDuckdb` asks ahead of time. Homebrew, MSYS2 and
  [duckdb.org](https://duckdb.org/docs/installation/) have it. Any version
  from 1.4 on works; the tests run on 1.4.4 and 1.5.6 in CI. There is none in a
  browser, and DuckDB has no release for phones.
- **SQL reaches its own database and nothing else.** DuckDB's SQL can read
  and write any file, fetch addresses and install extensions. The driver
  switches all of that off when it opens (`enable_external_access`, the
  automatic extensions) and locks the settings (`lock_configuration`), so SQL
  text a user types stays inside the database. An application that runs only
  SQL of its own switches it on by name:
  `cfg.options["enable_external_access"] = "true"` - then
  `SELECT * FROM read_csv('orders.csv')` works. The options of all connections
  to one file have to agree.
- **Values.** Whole numbers are `Int` while they fit 64 bits, exact text past
  that; `DECIMAL` is exact text, as with the other engines; dates and times
  are ISO text, with a time zone in UTC. Lists, structures, maps, UUIDs and intervals
  read as DuckDB writes them. A type with no text of its own is an error naming
  the column: cast it to `VARCHAR`. There is no last insert id: write
  `INSERT ... RETURNING id`.
- **DuckDB 1.5 alters no table twice around a change to its rows** in one
  transaction, and a column added with a computed default (`now()`, `[1, 2]`)
  changes them: the `COMMIT` then fails and nothing is saved. Give such a
  column a migration of its own. 1.4 and 2.0 have no such limit.
- **A `COMMIT` that saved nothing is an error.** DuckDB gives a transaction up
  at most failures and then answers `COMMIT` with success, having saved
  nothing. Here that `COMMIT` fails, with the first statement's error. A row
  two transactions change is `Busy` for the second: run it again
  (`UltraDb_RowLockSuffix` is empty; there are no row locks).
- **One file, one program.** Connections of one program share a file's
  database, however its path is spelled; a second program that opens it is
  refused with `Busy`, unless both open it `readOnly`. A file written
  by DuckDB 2 is not readable by 1.x.
- Cursors read rows as DuckDB finds them, and hold none. A cursor inside a
  transaction, or over a temporary table, has DuckDB hold the result instead.
- `encryptionKey` is SQLite's: with DuckDB it is refused, never ignored.
  Server administration, tunnels and TLS do not apply to an embedded engine.

### Encrypted at rest

A SQLite connection with an `encryptionKey` (32 bytes, an
`UltraCryptSecureBuffer` the application holds - typically random and kept
in its own UltraVault) reads and writes a file that is ciphertext on disk:
every page of the database, of its WAL and of its rollback journal is
sealed with XChaCha20-Poly1305 as it is written
(`UltraDatabaseEncryption.h`). It is a VFS in front of the platform's, so
it works on the system's own libsqlite3, on every platform; nothing in the
queries changes.

<!-- doc-check: std::string dataDir; -->
```cpp
UltraCryptSecureBuffer raw;
UltraCrypt_RandomSecureBuffer(32, raw);          // once; then kept in the app's vault
auto key = std::make_shared<const UltraCryptSecureBuffer>(std::move(raw));

UltraDbConnectionConfig mail;
mail.name          = "mail";
mail.database      = dataDir + "/mail.db";
mail.encryptionKey = key;
UltraDb_RegisterConnection(mail);
UltraDb_Exec("mail", "PRAGMA journal_mode=WAL");

// An existing plain file becomes an encrypted one in place - and back,
// or from one key to another - with no connection open on it:
UltraDb_SetSqliteFileEncryption(dataDir + "/contacts.db", nullptr, key.get());
```

- **Refused as what it is.** A wrong key is `CredentialsUnavailable`; a plain
  file opened with a key is refused with a pointer to
  `UltraDb_SetSqliteFileEncryption`; an encrypted file opened without one is
  "not a database" to SQLite, the sqlite3 shell and UltraDBAdmin.
  `UltraDb_InspectSqliteFile` says which a file is without opening it, and
  `UltraDb_SqliteKeyOpens` whether a key opens it.
- **What it protects:** every page's content - rows, indexes, the schema -
  and every page's place: each page's tag covers its number, so a changed
  or moved page fails to read (`SQLITE_IOERR_DATA`).
- **What it does not hide:** the file's size and number of pages; that WAL
  frames and journal records carry SQLite's own checksums, computed over the
  page as SQLite sees it (a guess of a page's whole content could be
  confirmed); an older copy of the file put back in its place.
- **On disk:** 4096-byte pages whose last 40 bytes (SQLite's reserved bytes)
  hold the nonce and tag, so 4056 usable bytes a page; page 1 starts with
  `UltraDB:XC20P:1` instead of `SQLite format 3`. Temporary data stays in
  memory (`temp_store=MEMORY`); the encrypting VFS refuses to create a
  temporary file.
- **Recovery works through it.** A WAL left by a crash and a hot rollback
  journal are replayed as SQLite replays them; the suite does both on
  copies taken mid-write.
- **The key is the application's.** The module never stores it. Changing
  the password that protects the application's vault leaves the database
  as it is; changing the key itself is `UltraDb_SetSqliteFileEncryption`
  with both keys.
- Available wherever UltraCrypt has its backend
  (`UltraDb_SqliteEncryptionAvailable`); elsewhere a key is refused with
  `Unsupported`, never ignored.

## Threading

Database calls are blocking I/O, so UltraDatabase owns a **worker
thread pool** - up to four threads, started as work arrives
(`core/UltraDatabase/UltraDatabaseAsync.cpp`). The synchronous `UltraDb_*`
calls block the *calling* thread; `UltraDb_QueryAsync` returns a handle at
once, runs the query on the pool and hands its result - rows, a failed
statement, an unknown name, `Cancelled` - to a callback, exactly once. As
in UltraNet, **async callbacks run on a UltraDatabase worker thread —
callers must marshal to their own loop**
(`UltraCanvasApplication::PostToUIThread(fn)`) and must not block:
`UltraDb_WaitAsync` refuses to wait on a worker thread (`Misuse`). The UI
never waits on the database.

A connection's asynchronous queries run one after another in the order
they were started, each callback returning before the next query begins -
an `INSERT` started before a `SELECT` is in its rows. Different connections
run side by side; one with a long list goes to the back of the line after
each query, so another connection's single query does not wait for all of
it. `UltraDb_CancelAsync` takes a query still waiting off the list (its
callback gets `Cancelled`) and stops one running as `UltraDb_CancelQuery`
does. `UltraDb_WaitAsync(handle, timeoutMs)` waits for the callback - for a
test, or a shutdown that must not cut a write short; before the program
exits, wait for or cancel what it started. `UltraDb_RunAsync(connection,
work, onDone)` puts any work in a connection's line - a transaction, several
calls that belong together, the document calls - and hands its result to
`onDone` the same way; MongoDB's reads have typed forms,
`UltraDb_DocFindAsync`, `UltraDb_DocAggregateAsync` and
`UltraDb_DocCountAsync` (`UltraDb_QueryAsync` is SQL, which a document store
answers with `Unsupported`). A WebAssembly build without
threads refuses an asynchronous query (`Unsupported`) rather than running
it on the caller's thread.

Every call may come from any thread. Calls on one connection are serialised
by the driver, one statement at a time. `UltraDb_CancelQuery` is the exception:
it reaches a running statement without waiting. Registering, re-registering
and closing a name are safe while other threads' calls run on it (see *Core
idea* above).

---

## Security

- **Injection-proof by default.** SQL text and values travel
  separately; there is no "format a query string" entry point in the
  public API.
- **Credentials via UltraVault.** `credentials` on a connection is a
  vault key (`vault:...`); the module resolves it at connect time.
  Config files and `connections.json` never contain passwords — the
  same rule UltraNet follows. The **application opens the vault**
  (`UltraVault::Initialize`, with its own file and passphrase) before it
  connects; the driver only reads from it, and reports "UltraVault is not
  open" rather than quietly opening an empty one. The password is wiped
  from the driver's memory once the client library has it. Empty
  `credentials` means the server's own ways of knowing the user: libpq's
  peer / trust / `.pgpass`, MariaDB's `unix_socket` and MySQL's
  `auth_socket` over the server's socket file (a `host` that is a path).
- **Sign-in plug-ins of MySQL and MariaDB.** Connector/C keeps some ways to
  sign in as files of their own, opened when a server asks for one. On
  Windows that is `parsec.dll` (MariaDB's PARSEC accounts), looked for beside
  the program; on Debian and Ubuntu it is all of them but the oldest -
  `caching_sha2_password`, MySQL 8's own, too - in `libmariadb3/plugin`. The
  Windows and Linux packages and the Windows SDK carry them; an application
  that ships `libmariadb` itself has to bring them along, on Linux with
  `MARIADB_PLUGIN_DIR` naming their folder. The macOS packages and SDK have
  them all inside `libmariadb.3.dylib`, so there is no file to bring. PARSEC
  needs Connector/C 3.4, which Ubuntu 22.04 and 24.04, and so the portable
  Linux package, do not have.
- **A MySQL or MariaDB server on the same machine is not verified.**
  Connector/C 3.4 leaves the certificate unchecked when `host` is exactly
  `127.0.0.1` or `::1` (on Windows also `localhost`) or a socket file, even
  with `VerifyFull`, unless `options["ssl_ca"]` names the authority; any other
  name or address is checked. Over TCP it is encrypted all the same.
- **No client files for the server.** The MySQL driver turns `LOAD DATA
  LOCAL` off: with it on, a server could ask for any file the program can
  read.
- **TLS for networked engines.** `UltraDbTls::{Disable,Prefer,Require,
  VerifyFull}` with verification on by default; certificate handling
  reuses the platform trust store (and UltraNet's TLS stack where a
  driver tunnels over it).
- **At-rest encryption** for SQLite, opt-in per connection
  (`encryptionKey`; see [Encrypted at rest](#encrypted-at-rest)).
- **Least privilege.** Read-only connections (`readOnly = true`) are
  enforced by the driver where supported.

---

## Module layout

```
UltraCanvas/                          (or wherever the build places it)
├── include/UltraDatabase/
│   ├── UltraDatabase.h               umbrella include
│   ├── UltraDatabaseCore.h           init, config, result, handles, registry
│   ├── UltraDatabaseConnection.h     RegisterConnection / pool / Close
│   ├── UltraDatabaseQuery.h          Query / Exec / Prepare / cursor / async
│   ├── UltraDatabaseValue.h          UltraDbValue, UltraDbRow, UltraDbResultSet
│   ├── UltraDatabaseTransaction.h    Begin / Commit / Rollback
│   ├── UltraDatabaseMigrate.h        versioned schema migrations
│   ├── UltraDatabaseSchema.h         introspection, quoting names
│   ├── UltraDatabaseServer.h         sessions, settings, sizes, status, stopping a session
│   ├── UltraDatabaseTunnel.h         SSH tunnels: the options, the opener seam
│   ├── UltraDatabaseSshTunnel.h      the opener over UltraNet's SSH plug-in (header-only)
│   ├── UltraDatabaseRelay.h          the relay driver's seam, UltraDbRelayServer
│   ├── UltraDatabaseRelayUltraNet.h  the relay's transport over UltraNet's WebSocket (header-only)
│   ├── UltraDatabaseEncryption.h     SQLite files encrypted at rest
│   ├── UltraDatabaseDuckdb.h         DuckDB's library: naming it, asking for it
│   ├── UltraDatabaseDocument.h       the document calls (MongoDB)
│   └── UltraDatabasePlugins.h        IUltraDbDriverPlugin
├── core/UltraDatabase/               (.cpp implementations)
│   ├── UltraDatabaseSqlite*.cpp      the SQLite driver, its introspection, its encrypting VFS
│   ├── UltraDatabasePostgres*.cpp    the PostgreSQL driver (libpq), its SQL lexing, introspection
│   ├── UltraDatabaseMysql*.cpp       the MySQL / MariaDB driver (libmariadb), its script splitter, introspection
│   ├── UltraDatabaseMssql*.cpp       the SQL Server driver (ODBC), its GO splitter, introspection
│   ├── UltraDatabaseMongoDriver.cpp  the MongoDB driver (libmongoc)
│   ├── UltraDatabaseDuckdb*.cpp      the DuckDB driver, the loader of its library, introspection
│   ├── UltraDatabaseAsync.cpp        asynchronous queries: the worker pool, a queue per connection
│   ├── UltraDatabaseDocumentJson.cpp binding values into a document's JSON
│   ├── UltraDatabaseServerViews.cpp  server administration for the server engines
│   └── UltraDatabaseRelay*.cpp       the relay: its JSON wire format, the client driver, the server
├── OS/<Platform>/UltraDatabaseSupport.cpp
└── Plugins/UltraDatabase/            (planned, not there yet: drivers as loadable plug-ins)
    ├── redis/
    └── ...
```

CMake target: `UltraDatabase`. Header include style:
`<UltraDatabase/UltraDatabase*.h>`.

---

## Integration with sibling modules

| Caller | Uses UltraDatabase for |
|---|---|
| **UltraMail** | Per-account message index, folder state, address book, settings — a local SQLite connection named per account (see `Docs/UltraMail/Concept.md`). |
| **UltraCanvas apps** | App settings, recent-files lists, caches, undo history — embedded SQLite with zero setup. |
| **ULTRA Store** | Package catalog, install state, update metadata. |
| **UltraAI** | Embedding / vector stores (SQLite-vec locally, pgvector on Postgres) and prompt/response history. |
| **FileLoader** | Optional metadata/thumbnail cache. |

UltraDatabase depends on **UltraVault** for credential lookup and,
optionally, on **UltraNet** to carry a driver's traffic over a managed
TLS transport. It has no dependency on UltraCanvas (UI) — it is a
headless data module usable from any ULTRA OS process.

---

## Conventions

- **Naming:** `UltraDb_<Action><Target>()` (e.g. `UltraDb_Query`,
  `UltraDb_RegisterConnection`, `UltraDb_ExecPrepared`). Types use
  `UltraDb<Type>` (`UltraDbResult`, `UltraDbValue`, `UltraDbHandle`).
  Driver plugins use `IUltraDbDriverPlugin`. Callbacks use `on<Event>`.
- **Errors:** every blocking call returns `UltraDbResult`. Operator
  `bool` for quick success checks; structured fields (code, message,
  driver, SQLSTATE, affected rows, timing) for diagnostics.
- **Handles:** zero (`0`) is invalid. Prepared statements,
  transactions and cursors are handles; always finalize/close them. An
  asynchronous query's handle is forgotten once its callback returns.
- **Security defaults:** parameter binding always; TLS verification
  ON for networked engines; credentials from UltraVault.
- **Threading:** async callbacks run on the UltraDatabase worker
  pool — marshal to your own loop and do not block.
- **Reserved:** never write `sqlite3_*`, `PQexec`, `mysql_query`, a raw
  `Connection` class, or string-built SQL at app level — always go
  through the `UltraDb_*` API so the engine stays swappable and queries
  stay parameterized.

---

## Status

| Component | State |
|---|---|
| Public API (Stage 1) | Implemented |
| SQLite core (system libsqlite3) | Implemented |
| Connection registry (lazy open) | Implemented |
| Query / Exec / Prepare / values | Implemented |
| Transactions + versioned migrations | Implemented |
| Schema introspection, identifier quoting, result-column metadata | Implemented (SQLite, PostgreSQL, MySQL / MariaDB, SQL Server, MongoDB, DuckDB) |
| Streaming cursors, per-statement scripts, cancelling | Implemented (SQLite, PostgreSQL, MySQL / MariaDB, SQL Server, DuckDB; MongoDB: cursors and cancelling) |
| Server administration (`UltraDatabaseServer.h`) | Implemented (PostgreSQL, MySQL / MariaDB, SQL Server, MongoDB) |
| Statement observers (`UltraDb_AddStatementObserver`) | Implemented |
| SSH tunnels (`UltraDatabaseTunnel.h`, `UltraDatabaseSshTunnel.h`) | Implemented (PostgreSQL, MySQL / MariaDB, SQL Server, MongoDB: one server) |
| Relay (`UltraDatabaseRelay.h`: the `relay` driver, `UltraDbRelayServer` with its limits and statement time-out, a program's own sign-in, `UltraDatabaseRelayUltraNet.h`) | Implemented |
| Encryption at rest for SQLite (`UltraDatabaseEncryption.h`) | Implemented |
| Test suite (169 tests; the MySQL / MariaDB ones against MySQL 8 and against MariaDB in CI, the SQL Server ones against SQL Server 2022 over FreeTDS and Microsoft's ODBC Driver 18, the MongoDB ones against MongoDB 7) | Passing |
| Connection pool | Planned (Stage 2) |
| PostgreSQL driver (libpq) | Implemented — built when libpq is found; TLS `verify-full` by default; password from UltraVault |
| MySQL / MariaDB driver (libmariadb) | Implemented — built when libmariadb is found; server-side prepared statements; TLS verified by default; password from UltraVault; `LOAD DATA LOCAL` off |
| Microsoft SQL Server driver (ODBC) | Implemented — built when an ODBC driver manager is found; Microsoft's ODBC Driver 18 / 17 or FreeTDS; TLS verified by default (Microsoft's driver); password from UltraVault |
| MongoDB driver (libmongoc) and the document calls (`UltraDatabaseDocument.h`) | Implemented — built when libmongoc is found; values bound into the JSON; TLS verified by default; password from UltraVault |
| Async queries (`UltraDb_QueryAsync`, `UltraDb_RunAsync`, `UltraDb_DocFindAsync` / `DocAggregateAsync` / `DocCountAsync`, `UltraDb_CancelAsync`, `UltraDb_WaitAsync`) | Implemented - a pool of up to four worker threads, a connection's calls in order |
| DuckDB driver (libduckdb, `UltraDatabaseDuckdb.h`) | Implemented — in every build but the browser's, the library loaded at run time; SQL kept to its own database by default |
| Other drivers (Redis) | Tracked separately (Stage 3) |

**Suggested rollout** (mirrors UltraNet's staged approach):
1. **Stage 1** — SQLite core, connection registry, `Query`/`Exec`/
   `Prepare`/values/transactions/migrations. Enough for every app's
   local storage (and all of UltraMail).
2. **Stage 2** — the connection pool, the driver-plugin manager. (The
   PostgreSQL and MySQL / MariaDB drivers, with their UltraVault and TLS
   wiring, streaming cursors and async queries on a worker pool are done.)
3. **Stage 3** — remaining drivers (Redis), read-replica/failover
   options. (At-rest encryption for SQLite and the SQL Server and MongoDB
   drivers are done.)

---

## Reference

- **UltraNet** — sibling module and the template for this API shape:
  `Docs/Modules/UltraNet/README.md`.
- **Module registry** — `Masterfile_modules.md` (UltraDatabase entry).
- **UltraMail** — first application consumer:
  `Docs/UltraMail/Concept.md`.
- **Credential storage** — UltraVault (`UltraAI/Docs/UltraVault.md`).

---

*Part of ULTRA OS · MIT license · ULTRA OS Development GmbH*

// Tests/UltraDatabase/test_mssql.cpp
// The Microsoft SQL Server driver: the GO batch splitter (no server), and
// against a live server (test_mssql.h) - over either ODBC driver, Microsoft's
// or FreeTDS - its values both ways, long text and binary values, the result
// columns' origins, affected rows, transactions, scripts with GO, cursors,
// cancelling a running query, the error codes a caller reacts to, a
// read-only connection, migrations, the schema introspection and the server
// views.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_mssql.h"

#include <UltraDatabase/UltraDatabase.h>

// The splitter is internal; its tests reach it the way the MySQL ones do.
#include "../../UltraCanvas/core/UltraDatabase/UltraDatabaseInternal.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace {

std::vector<std::string> Batches(const std::string& sql) { return ultradb_internal::MssqlBatches(sql); }

const UltraDbColumnSchema* MssqlColumn(const UltraDbTableSchema& t, const std::string& name) {
    for (const auto& c : t.columns)
        if (c.name == name) return &c;
    return nullptr;
}

const char* const kConn = "mssql_test";

} // namespace

// ===== GO BATCHES (no server) =====

TEST(mssql_batches_cut_at_go_lines) {
    auto b = Batches("SELECT 1\nGO\nSELECT 2;\nSELECT 3\n  go  \n\nGO\nSELECT 4");
    REQUIRE_EQ(b.size(), (size_t)3);
    REQUIRE_EQ(b[0], std::string("SELECT 1"));
    REQUIRE_EQ(b[1], std::string("SELECT 2;\nSELECT 3"));
    REQUIRE_EQ(b[2], std::string("SELECT 4"));
    // GO with a count repeats the batch; a comment may follow it.
    b = Batches("INSERT INTO t VALUES (1)\nGO 3 -- three rows\n");
    REQUIRE_EQ(b.size(), (size_t)3);
    REQUIRE_EQ(b[2], std::string("INSERT INTO t VALUES (1)"));
    // Only space and comments: nothing to run.
    REQUIRE_EQ(Batches("-- nothing\n/* here */\nGO\n\n").size(), (size_t)0);
}

TEST(mssql_batches_ignore_go_in_text_and_comments) {
    auto b = Batches("SELECT '\nGO\n' AS a\n/* \nGO\n /* nested\nGO\n */ */\nSELECT [x\nGO\n]\nGO\nSELECT 2");
    REQUIRE_EQ(b.size(), (size_t)2);
    REQUIRE(b[0].find("SELECT [x\nGO\n]") != std::string::npos);
    REQUIRE_EQ(b[1], std::string("SELECT 2"));
    // GOTO and a column named go are not batch ends.
    REQUIRE_EQ(Batches("GOTO done\ndone:\nSELECT 1 AS go").size(), (size_t)1);
}

// ===== ROW LOCKS (no server) =====

namespace {

std::string Locked(const std::string& sql) {
    std::string out;
    const UltraDbResult r = ultradb_internal::MssqlRowLocks(sql, out);
    return r.success ? out : "REFUSED";
}

} // namespace

TEST(mssql_script_batches_split_at_go) {
    const std::string script = "-- setup\nCREATE TABLE t (a int);\nINSERT INTO t VALUES (1);\n  go  \n"
                               "CREATE PROCEDURE p AS SELECT 'GO';\nGO 2\n/* only a comment */\nGO\nSELECT 2";
    const std::vector<UltraDbScriptStatement> batches = UltraDb_MssqlScriptBatches(script);
    REQUIRE_EQ(batches.size(), static_cast<size_t>(3));
    REQUIRE_EQ(script.substr(batches[0].begin, batches[0].end - batches[0].begin),
               std::string("CREATE TABLE t (a int);\nINSERT INTO t VALUES (1);"));
    REQUIRE_EQ(script.substr(batches[0].end, batches[0].terminatorEnd - batches[0].end),
               std::string("\n  go  "));                                        // to the end of its GO line
    REQUIRE_EQ(script.substr(batches[1].begin, batches[1].end - batches[1].begin),
               std::string("CREATE PROCEDURE p AS SELECT 'GO';"));          // GO in a string is text
    REQUIRE_EQ(script.substr(batches[2].begin), std::string("SELECT 2"));     // a comment alone is no batch
    REQUIRE_EQ(batches[2].terminatorEnd, script.size());
    REQUIRE(UltraDb_MssqlScriptBatches("  -- nothing\nGO\n").empty());
}

TEST(mssql_row_lock_becomes_table_hints) {
    REQUIRE_EQ(Locked("SELECT naechste FROM sequenz WHERE name = ? FOR UPDATE"),
               std::string("SELECT naechste FROM sequenz WITH (UPDLOCK, ROWLOCK) WHERE name = ?"));
    // Schema, brackets, an alias (with or without AS), joins and lists.
    REQUIRE_EQ(Locked("select a.x from [dbo].[t one] as a join dbo.u b on b.id = a.id, v for update;"),
               std::string("select a.x from [dbo].[t one] as a WITH (UPDLOCK, ROWLOCK) join dbo.u b WITH (UPDLOCK, ROWLOCK) "
                           "on b.id = a.id, v WITH (UPDLOCK, ROWLOCK);"));
    REQUIRE_EQ(Locked("SELECT n FROM t LEFT OUTER JOIN u ON u.k = t.k WHERE t.k IN (SELECT k FROM w) ORDER BY n FOR UPDATE"),
               std::string("SELECT n FROM t WITH (UPDLOCK, ROWLOCK) LEFT OUTER JOIN u WITH (UPDLOCK, ROWLOCK) ON u.k = t.k "
                           "WHERE t.k IN (SELECT k FROM w) ORDER BY n"));
    // Text, names and comments are not read as clauses.
    REQUIRE_EQ(Locked("SELECT 'FROM x' AS [from] FROM t /* FROM y */ WHERE c = 'for update' FOR UPDATE"),
               std::string("SELECT 'FROM x' AS [from] FROM t WITH (UPDLOCK, ROWLOCK) /* FROM y */ WHERE c = 'for update'"));
    // Without FOR UPDATE nothing changes; T-SQL's own cursor FOR UPDATE neither.
    REQUIRE_EQ(Locked("SELECT * FROM t"), std::string("SELECT * FROM t"));
    REQUIRE_EQ(Locked("DECLARE c CURSOR FOR SELECT * FROM t FOR UPDATE"),
               std::string("DECLARE c CURSOR FOR SELECT * FROM t FOR UPDATE"));
    // What cannot carry the hint is refused, never run unlocked.
    REQUIRE_EQ(Locked("SELECT * FROM (SELECT 1 AS a) s FOR UPDATE"), std::string("REFUSED"));
    REQUIRE_EQ(Locked("SELECT a FROM t UNION SELECT a FROM u FOR UPDATE"), std::string("REFUSED"));
    REQUIRE_EQ(Locked("SELECT * FROM t WITH (NOLOCK) FOR UPDATE"), std::string("REFUSED"));
    REQUIRE_EQ(Locked("SELECT * FROM dbo.f(1) FOR UPDATE"), std::string("REFUSED"));
    REQUIRE_EQ(Locked("SELECT 1 FOR UPDATE"), std::string("REFUSED"));
}

// ===== AGAINST A SERVER =====

TEST(mssql_values_round_trip) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    const std::string text = "Grüße, 世界 \U0001F600";
    std::vector<uint8_t> blob = { 0, 1, 2, 255, 0, 7 };
    UltraDbResultSet rs;
    UltraDbResult r = UltraDb_Query(kConn,
        "SELECT ? AS i, ? AS d, ? AS t, ? AS b, CAST(? AS bit) AS f, ? AS n, "
        "CAST(1.5 AS decimal(10,2)) AS dec, CAST('2026-01-02T03:04:05' AS datetime2(0)) AS dt, "
        "CAST(NULL AS int) AS ni",
        { int64_t(-9007199254740993LL), 2.5, text, UltraDbValue::Blob(blob), true, UltraDbValue::Null() }, rs);
    if (!r) std::printf("         %s\n", r.message.c_str());
    REQUIRE(r.success);
    REQUIRE_EQ(rs.Size(), (size_t)1);
    const auto& row = rs.Row(0);
    REQUIRE_EQ(row["i"].AsInt64(), int64_t(-9007199254740993LL));
    REQUIRE(row["i"].Type() == UltraDbType::Int);
    REQUIRE_EQ(row["d"].AsDouble(), 2.5);
    REQUIRE_EQ(row["t"].AsString(), text);
    REQUIRE(row["b"].AsBlob() == blob);
    REQUIRE(row["f"].Type() == UltraDbType::Boolean);
    REQUIRE(row["f"].AsBool());
    REQUIRE(row["n"].IsNull());
    REQUIRE_EQ(row["dec"].AsString(), std::string("1.50"));   // exact, as text
    REQUIRE_EQ(row["dt"].AsString(), std::string("2026-01-02 03:04:05"));
    REQUIRE(row["ni"].IsNull());
}

TEST(mssql_long_text_and_binary) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_long') IS NOT NULL DROP TABLE ut_long; "
                                "CREATE TABLE ut_long(id int PRIMARY KEY, t nvarchar(max), b varbinary(max))").success);
    std::string text;
    for (int i = 0; i < 30000; ++i) text += static_cast<char>('a' + i % 26);
    text += "ä";
    std::vector<uint8_t> blob(100000);
    for (size_t i = 0; i < blob.size(); ++i) blob[i] = static_cast<uint8_t>(i * 7);
    REQUIRE(UltraDb_Exec(kConn, "INSERT INTO ut_long VALUES (?, ?, ?)", { 1, text, UltraDbValue::Blob(blob) }).success);
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query(kConn, "SELECT t, b, LEN(t) AS n FROM ut_long WHERE id = ?", { 1 }, rs).success);
    REQUIRE_EQ(rs.Row(0)["t"].AsString(), text);
    REQUIRE(rs.Row(0)["b"].AsBlob() == blob);
    REQUIRE_EQ(rs.Row(0)["n"].AsInt64(), int64_t(30001));
    UltraDb_Exec(kConn, "DROP TABLE ut_long");
}

TEST(mssql_affected_rows_origins_and_identity) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_people') IS NOT NULL DROP TABLE ut_people; "
                                "CREATE TABLE ut_people(id int IDENTITY(1,1) PRIMARY KEY, name nvarchar(80) NOT NULL UNIQUE, "
                                "age int NULL)").success);
    UltraDbResult r = UltraDb_Exec(kConn, "INSERT INTO ut_people(name, age) VALUES (?, ?), (?, ?)", { "Ada", 36, "Linus", 21 });
    REQUIRE(r.success);
    REQUIRE_EQ(r.affectedRows, int64_t(2));
    r = UltraDb_Exec(kConn, "UPDATE ut_people SET age = age + 1 WHERE age > ?", { 0 });
    REQUIRE_EQ(r.affectedRows, int64_t(2));
    // OUTPUT returns the new identity, as RETURNING does elsewhere.
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query(kConn, "INSERT INTO ut_people(name) OUTPUT INSERTED.id VALUES (?)", { "Grace" }, rs).success);
    REQUIRE_EQ(rs.Row(0)["id"].AsInt64(), int64_t(3));
    REQUIRE(UltraDb_Query(kConn, "SELECT p.name, p.age + 0 AS a FROM ut_people p ORDER BY id", {}, rs).success);
    REQUIRE_EQ(rs.Size(), (size_t)3);
    const auto& info = rs.ColumnInfo();
    REQUIRE_EQ(info.size(), (size_t)2);
    REQUIRE(info[0].declaredType.find("nvarchar") == 0);
    REQUIRE(info[1].sourceTable.empty());   // an expression has no source
    // Microsoft's driver names the source; FreeTDS does not pass it on.
    if (std::string(ultradb_test::ServerEnv("ULTRADB_TEST_MSSQL_ODBC_DRIVER", "")).find("FreeTDS") == std::string::npos) {
        REQUIRE_EQ(info[0].sourceTable, std::string("ut_people"));
        REQUIRE_EQ(info[0].sourceColumn, std::string("name"));
    }
    // Naming the source adds no hidden key column to a result.
    REQUIRE(UltraDb_Query(kConn, "SELECT name FROM ut_people", {}, rs).success);
    REQUIRE_EQ(rs.Columns().size(), (size_t)1);
    // A duplicate is a constraint violation; NULL into NOT NULL too.
    r = UltraDb_Exec(kConn, "INSERT INTO ut_people(name) VALUES (?)", { "Ada" });
    REQUIRE(r.code == UltraDbResultCode::ConstraintViolation);
    r = UltraDb_Exec(kConn, "INSERT INTO ut_people(name) VALUES (?)", { UltraDbValue::Null() });
    REQUIRE(r.code == UltraDbResultCode::ConstraintViolation);
    r = UltraDb_Exec(kConn, "SELECT * FROM ut_no_such_table");
    REQUIRE(!r.success);
    REQUIRE(r.message.find("ut_no_such_table") != std::string::npos);
}

TEST(mssql_transactions) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_tx') IS NOT NULL DROP TABLE ut_tx; CREATE TABLE ut_tx(v int)").success);
    UltraDbHandle tx = UltraDb_Begin(kConn);
    REQUIRE(tx != UltraDbInvalidHandle);
    REQUIRE(UltraDb_ExecInTx(tx, "INSERT INTO ut_tx VALUES (?)", { 1 }).success);
    REQUIRE(UltraDb_Rollback(tx).success);
    tx = UltraDb_Begin(kConn);
    REQUIRE(UltraDb_ExecInTx(tx, "INSERT INTO ut_tx VALUES (?)", { 2 }).success);
    UltraDbResultSet rs;
    REQUIRE(UltraDb_QueryInTx(tx, "SELECT COUNT(*) AS n FROM ut_tx", {}, rs).success);
    REQUIRE_EQ(rs.Row(0)["n"].AsInt64(), int64_t(1));
    REQUIRE(UltraDb_Commit(tx).success);
    REQUIRE(UltraDb_Query(kConn, "SELECT SUM(v) AS s, @@TRANCOUNT AS open_tx FROM ut_tx", {}, rs).success);
    REQUIRE_EQ(rs.Row(0)["s"].AsInt64(), int64_t(2));
    REQUIRE_EQ(rs.Row(0)["open_tx"].AsInt64(), int64_t(0));
    UltraDb_Exec(kConn, "DROP TABLE ut_tx");
}

TEST(mssql_scripts_with_go_and_migrations) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    UltraDb_Exec(kConn, "IF OBJECT_ID('ut_v') IS NOT NULL DROP VIEW ut_v; IF OBJECT_ID('ut_s') IS NOT NULL DROP TABLE ut_s");
    std::vector<UltraDbStatementResult> out;
    // CREATE VIEW must be alone in its batch: GO makes that so.
    UltraDbResult r = UltraDb_ExecBatch(kConn,
        "CREATE TABLE ut_s(v int)\nGO\nCREATE VIEW ut_v AS SELECT v * 2 AS w FROM ut_s\nGO\n"
        "INSERT INTO ut_s VALUES (1)\nGO 2\nSELECT SUM(w) AS total FROM ut_v", out);
    if (!r) std::printf("         %s\n", r.message.c_str());
    REQUIRE(r.success);
    REQUIRE_EQ(out.size(), (size_t)5);
    REQUIRE(out.back().returnsRows);
    REQUIRE_EQ(out.back().rows.Row(0)["total"].AsInt64(), int64_t(4));
    // A failing batch stops the script and is the last entry.
    r = UltraDb_ExecBatch(kConn, "SELECT 1\nGO\nSELECT * FROM ut_nothing_here\nGO\nSELECT 3", out);
    REQUIRE(!r.success);
    REQUIRE_EQ(out.size(), (size_t)2);
    UltraDb_Exec(kConn, "DROP VIEW ut_v; DROP TABLE ut_s");

    // Migrations: the version table is SQL Server's own DDL.
    UltraDb_Exec(kConn, "IF OBJECT_ID('ultradb_schema_version') IS NOT NULL DROP TABLE ultradb_schema_version; "
                        "IF OBJECT_ID('ut_m') IS NOT NULL DROP TABLE ut_m");
    std::vector<UltraDbMigration> steps = {
        { 1, "create", "CREATE TABLE ut_m(id int PRIMARY KEY)" },
        { 2, "column", "ALTER TABLE ut_m ADD note nvarchar(40) NULL" },
    };
    r = UltraDb_Migrate(kConn, steps);
    if (!r) std::printf("         %s\n", r.message.c_str());
    REQUIRE(r.success);
    int version = 0;
    REQUIRE(UltraDb_GetSchemaVersion(kConn, version).success);
    REQUIRE_EQ(version, 2);
    REQUIRE(UltraDb_Migrate(kConn, steps).success);   // nothing left to do
    UltraDb_Exec(kConn, "DROP TABLE ut_m; DROP TABLE ultradb_schema_version");
}

TEST(mssql_cursors) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    UltraDbResult error;
    // Outside a transaction: streamed over a session of its own.
    UltraDbHandle c = UltraDb_OpenCursor(kConn,
        "SELECT TOP (2500) ROW_NUMBER() OVER (ORDER BY (SELECT NULL)) AS n "
        "FROM sys.all_columns a CROSS JOIN sys.all_columns b", {}, &error);
    if (c == UltraDbInvalidHandle) std::printf("         %s\n", error.message.c_str());
    REQUIRE(c != UltraDbInvalidHandle);
    // The connection is free meanwhile.
    UltraDbResultSet side;
    REQUIRE(UltraDb_Query(kConn, "SELECT 1 AS one", {}, side).success);
    int64_t total = 0, last = 0;
    bool done = false;
    UltraDbResultSet page;
    while (!done) {
        REQUIRE(UltraDb_FetchRows(c, 1000, page, done).success);
        for (const auto& row : page) { ++total; last = row["n"].AsInt64(); }
    }
    REQUIRE(UltraDb_CloseCursor(c).success);
    REQUIRE_EQ(total, int64_t(2500));
    REQUIRE_EQ(last, int64_t(2500));
    // Inside one: read within it, so it sees the transaction's own rows.
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_cur') IS NOT NULL DROP TABLE ut_cur; CREATE TABLE ut_cur(v int)").success);
    UltraDbHandle tx = UltraDb_Begin(kConn);
    REQUIRE(UltraDb_ExecInTx(tx, "INSERT INTO ut_cur VALUES (1), (2), (3)").success);
    c = UltraDb_OpenCursor(kConn, "SELECT v FROM ut_cur ORDER BY v", {}, &error);
    REQUIRE(c != UltraDbInvalidHandle);
    REQUIRE(UltraDb_FetchRows(c, 10, page, done).success);
    REQUIRE_EQ(page.Size(), (size_t)3);
    REQUIRE(UltraDb_CloseCursor(c).success);
    REQUIRE(UltraDb_Rollback(tx).success);
    UltraDb_Exec(kConn, "DROP TABLE ut_cur");
}

TEST(mssql_cancel_running_query) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    std::atomic<bool> finished{false};
    UltraDbResult result;
    std::thread worker([&] {
        result = UltraDb_Exec(kConn, "WAITFOR DELAY '00:00:20'");
        finished = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    const auto start = std::chrono::steady_clock::now();
    REQUIRE(UltraDb_CancelQuery(kConn).success);
    worker.join();
    const auto waited = std::chrono::steady_clock::now() - start;
    REQUIRE(finished);
    REQUIRE(result.code == UltraDbResultCode::Cancelled);
    REQUIRE(waited < std::chrono::seconds(10));
    // The connection works after it.
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query(kConn, "SELECT 1 AS one", {}, rs).success);
}

TEST(mssql_read_only_connection) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_ro') IS NOT NULL DROP TABLE ut_ro; CREATE TABLE ut_ro(v int); "
                                "INSERT INTO ut_ro VALUES (1)").success);
    const char* ro = "mssql_test_ro";
    if (!ultradb_test::OpenMssqlTestConnection(ro, true)) return;
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query(ro, "SELECT v FROM ut_ro", {}, rs).success);
    REQUIRE_EQ(rs.Size(), (size_t)1);
    // Temporary tables are no write to the database.
    REQUIRE(UltraDb_Exec(ro, "CREATE TABLE #scratch(v int); INSERT INTO #scratch VALUES (1); DROP TABLE #scratch").success);
    UltraDbResult r = UltraDb_Exec(ro, "UPDATE ut_ro SET v = 2");
    REQUIRE(r.code == UltraDbResultCode::Misuse);
    r = UltraDb_Exec(ro, "INSERT INTO ut_ro VALUES (5)");
    REQUIRE(r.code == UltraDbResultCode::Misuse);
    REQUIRE(UltraDb_Query(kConn, "SELECT SUM(v) AS s FROM ut_ro", {}, rs).success);
    REQUIRE_EQ(rs.Row(0)["s"].AsInt64(), int64_t(1));   // nothing got through
    UltraDb_CloseConnection(ro);
    UltraDb_Exec(kConn, "DROP TABLE ut_ro");
}

TEST(mssql_schema_introspection) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    UltraDb_Exec(kConn, "IF OBJECT_ID('ut_child') IS NOT NULL DROP TABLE ut_child; "
                        "IF OBJECT_ID('ut_parent') IS NOT NULL DROP TABLE ut_parent");
    std::vector<UltraDbStatementResult> made;
    REQUIRE(UltraDb_ExecBatch(kConn,
        "CREATE TABLE ut_parent(id int IDENTITY PRIMARY KEY, code nvarchar(12) NOT NULL DEFAULT ('x'), "
        "price decimal(10,2) NULL, total AS (price * 2))\nGO\n"
        "CREATE TABLE ut_child(id int PRIMARY KEY, parent_id int NOT NULL "
        "CONSTRAINT fk_ut_child FOREIGN KEY REFERENCES ut_parent(id) ON DELETE CASCADE)\nGO\n"
        "CREATE UNIQUE INDEX ix_ut_parent_code ON ut_parent(code)", made).success);
    std::vector<std::string> schemas;
    REQUIRE(UltraDb_ListSchemas(kConn, schemas).success);
    REQUIRE(std::find(schemas.begin(), schemas.end(), "dbo") != schemas.end());
    REQUIRE(std::find(schemas.begin(), schemas.end(), "sys") == schemas.end());
    std::vector<UltraDbObjectSummary> objects;
    REQUIRE(UltraDb_ListObjects(kConn, "dbo", objects).success);
    bool sawParent = false;
    for (const auto& o : objects) sawParent = sawParent || (o.name == "ut_parent" && o.kind == UltraDbObjectKind::Table);
    REQUIRE(sawParent);
    UltraDbTableSchema t;
    REQUIRE(UltraDb_DescribeTable(kConn, "dbo", "ut_parent", t).success);
    REQUIRE_EQ(t.primaryKey.size(), (size_t)1);
    REQUIRE_EQ(t.primaryKey[0], std::string("id"));
    const UltraDbColumnSchema* id = MssqlColumn(t, "id");
    REQUIRE(id != nullptr && id->autoIncrement && !id->nullable);
    const UltraDbColumnSchema* code = MssqlColumn(t, "code");
    REQUIRE(code != nullptr);
    REQUIRE_EQ(code->declaredType, std::string("nvarchar(12)"));
    REQUIRE(code->hasDefault);
    REQUIRE_EQ(code->defaultExpression, std::string("'x'"));
    const UltraDbColumnSchema* price = MssqlColumn(t, "price");
    REQUIRE(price != nullptr && price->nullable);
    REQUIRE_EQ(price->declaredType, std::string("decimal(10,2)"));
    const UltraDbColumnSchema* total = MssqlColumn(t, "total");
    REQUIRE(total != nullptr && total->generated);
    bool sawIndex = false;
    for (const auto& ix : t.indexes) sawIndex = sawIndex || (ix.name == "ix_ut_parent_code" && ix.unique);
    REQUIRE(sawIndex);
    UltraDbTableSchema c;
    REQUIRE(UltraDb_DescribeTable(kConn, "dbo", "ut_child", c).success);
    REQUIRE_EQ(c.foreignKeys.size(), (size_t)1);
    REQUIRE_EQ(c.foreignKeys[0].name, std::string("fk_ut_child"));
    REQUIRE_EQ(c.foreignKeys[0].refTable, std::string("ut_parent"));
    REQUIRE_EQ(c.foreignKeys[0].onDelete, std::string("CASCADE"));
    std::string quoted;
    REQUIRE(UltraDb_QuoteIdentifier(kConn, "a]b", quoted).success);
    REQUIRE_EQ(quoted, std::string("[a]]b]"));
    UltraDbTableSchema missing;
    REQUIRE(UltraDb_DescribeTable(kConn, "dbo", "ut_not_there", missing).code == UltraDbResultCode::NotFound);
    UltraDb_Exec(kConn, "DROP TABLE ut_child; DROP TABLE ut_parent");
}

TEST(mssql_server_views) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    UltraDbResultSet rs;
    REQUIRE(UltraDb_ServerSessions(kConn, rs).success);
    bool own = false;
    for (const auto& row : rs) own = own || row["this_session"].AsBool();
    REQUIRE(own);
    REQUIRE(UltraDb_ServerSettings(kConn, "max server memory", rs).success);
    REQUIRE(!rs.Empty());
    REQUIRE(UltraDb_ServerSizes(kConn, "dbo", rs).success);
    REQUIRE(!rs.Empty());
    REQUIRE(UltraDb_ServerStatus(kConn, rs).success);
    REQUIRE(!rs.Empty());
    std::string sql;
    REQUIRE(UltraDb_StopSessionSql(kConn, 77, true, sql).success);
    REQUIRE_EQ(sql, std::string("KILL 77"));
    REQUIRE(UltraDb_StopSessionSql(kConn, 77, false, sql).code == UltraDbResultCode::Unsupported);
    // A session stopped from another.
    const char* other = "mssql_test_other";
    if (!ultradb_test::OpenMssqlTestConnection(other)) return;
    REQUIRE(UltraDb_Query(other, "SELECT @@SPID AS id", {}, rs).success);
    const int64_t spid = rs.Row(0)["id"].AsInt64();
    bool stopped = false;
    REQUIRE(UltraDb_StopSession(kConn, spid, true, stopped).success);
    REQUIRE(stopped);
    UltraDb_CloseConnection(other);
}

TEST(mssql_driver_ids_and_no_documents) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    UltraDbConnectionInfo info;
    REQUIRE(UltraDb_GetConnectionInfo(kConn, info).success);
    REQUIRE_EQ(info.driver, std::string("sqlserver"));
    UltraDbConnectionConfig cfg = ultradb_test::MssqlTestConfig("mssql_test_alias");
    cfg.driver = "mssql";
    if (!ultradb_test::OpenServerTestConnection(cfg, ultradb_test::MssqlRequired())) return;
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query("mssql_test_alias", "SELECT DB_NAME() AS db", {}, rs).success);
    REQUIRE_EQ(rs.Row(0)["db"].AsString(), cfg.database);
    UltraDb_CloseConnection("mssql_test_alias");
    // A SQL engine has no document calls.
    std::vector<std::string> docs;
    REQUIRE(UltraDb_DocFind(kConn, "x", "{}", {}, {}, docs).code == UltraDbResultCode::Unsupported);
    // An option it does not know is refused, not ignored.
    cfg = ultradb_test::MssqlTestConfig("mssql_test_bad");
    cfg.options["no_such_option"] = "1";
    UltraDb_RegisterConnection(cfg);
    REQUIRE(UltraDb_OpenConnection("mssql_test_bad").code == UltraDbResultCode::InvalidArgument);
    UltraDb_CloseConnection("mssql_test_bad");
}

TEST(mssql_row_lock_serialises_a_counter) {
    if (!ultradb_test::OpenMssqlTestConnection(kConn)) return;
    const char* other = "mssql_test_lock";
    if (!ultradb_test::OpenMssqlTestConnection(other)) return;
    REQUIRE_EQ(UltraDb_RowLockSuffix(kConn), std::string(" FOR UPDATE"));
    REQUIRE(UltraDb_Exec(kConn, "IF OBJECT_ID('ut_counter') IS NOT NULL DROP TABLE ut_counter; "
                                "CREATE TABLE ut_counter(name nvarchar(20) PRIMARY KEY, next_value int NOT NULL); "
                                "INSERT INTO ut_counter VALUES ('invoice', 1), ('order', 1)").success);
    const std::string select = "SELECT next_value FROM ut_counter WHERE name = ?" + UltraDb_RowLockSuffix(kConn);
    // The first transaction holds the row...
    UltraDbHandle first = UltraDb_Begin(kConn);
    UltraDbResultSet rs;
    REQUIRE(UltraDb_QueryInTx(first, select, { "invoice" }, rs).success);
    REQUIRE_EQ(rs.Row(0)["next_value"].AsInt64(), int64_t(1));
    // ...so the second one's locking read waits for it,
    std::atomic<bool> read{false};
    int64_t seen = 0;
    std::thread second([&] {
        UltraDbHandle tx = UltraDb_Begin(other);
        UltraDbResultSet r2;
        if (UltraDb_QueryInTx(tx, select, { "invoice" }, r2).success && !r2.Empty()) seen = r2.Row(0)["next_value"].AsInt64();
        read = true;
        UltraDb_ExecInTx(tx, "UPDATE ut_counter SET next_value = next_value + 1 WHERE name = ?", { "invoice" });
        UltraDb_Commit(tx);
    });
    // ...while a plain read and another row stay free.
    const char* reader = "mssql_test_reader";
    if (!ultradb_test::OpenMssqlTestConnection(reader)) return;
    UltraDbResultSet plain;
    REQUIRE(UltraDb_Query(reader, "SELECT next_value FROM ut_counter WHERE name = ?", { "invoice" }, plain).success);
    UltraDbHandle third = UltraDb_Begin(reader);
    REQUIRE(UltraDb_QueryInTx(third, select, { "order" }, plain).success);
    REQUIRE(UltraDb_Rollback(third).success);
    UltraDb_CloseConnection(reader);
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    REQUIRE(!read);
    REQUIRE(UltraDb_ExecInTx(first, "UPDATE ut_counter SET next_value = next_value + 1 WHERE name = ?", { "invoice" }).success);
    REQUIRE(UltraDb_Commit(first).success);
    second.join();
    REQUIRE(read);
    REQUIRE_EQ(seen, int64_t(2));   // the committed value, not the one both would have read
    REQUIRE(UltraDb_Query(kConn, "SELECT next_value FROM ut_counter WHERE name = 'invoice'", {}, rs).success);
    REQUIRE_EQ(rs.Row(0)["next_value"].AsInt64(), int64_t(3));
    // A SELECT the lock cannot be placed in is refused, not run unlocked.
    UltraDbResult r = UltraDb_Query(kConn, "SELECT * FROM (SELECT 1 AS a) s" + UltraDb_RowLockSuffix(kConn), {}, rs);
    REQUIRE(r.code == UltraDbResultCode::Unsupported);
    UltraDb_CloseConnection(other);
    UltraDb_Exec(kConn, "DROP TABLE ut_counter");
}

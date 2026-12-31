// Tests/UltraDBAdmin/UltraDBAdminServersTests.cpp
// UltraDBAdmin on Microsoft SQL Server and MongoDB, without a window.
// SQL Server: the dialect written without a server (names in brackets, N''
// literals, GO batches, sp_rename, SELECT ... INTO, BEGIN TRANSACTION, a
// routine edited as CREATE OR ALTER) and, on a live server, Browse's pages
// (OFFSET ... FETCH, filters, a count), a structure edit applied (a column
// added, retyped, renamed; the table renamed), search, emptying and copying
// a table, and a trigger, a function and a procedure listed, run again as
// edited and dropped. MongoDB: the Documents tab's JSON helpers without a
// server and, on a live one, a page read with a filter and a sort, counted,
// a document inserted, replaced by its _id (and refused a new _id) and
// deleted, and a collection of another database reached through the
// connection's per-database session (ConnectionStore::RegisterDatabase);
// a collection exported to JSON Lines and a JSON array and imported again,
// its types kept and the documents already there left out; the import sent
// in batches (of 1,000, or 4 MB), a refusal that is not a duplicate ending it
// with its batch; the tab's pages and count on a read session of their own
// through UltraDb_DocFindAsync / UltraDb_DocCountAsync - in the order asked,
// a filter that is not JSON refused before anything starts, a slow find
// cancelled while a save on the writes' session goes through.
// The servers of Tests/UltraDatabase/test_mssql.h, from ULTRADB_TEST_MSSQL_*
// and ULTRADB_TEST_MONGO_*; without them the live parts SKIP, unless _REQUIRED
// is set.
// Version: 0.5.0 - a sequence's state, sequences renamed and dropped
// Version: 0.4.0 - the Documents tab's pages and count through the async calls, on their read session
// Version: 0.3.0 - the import in batches; a validation rule's refusal is not a duplicate
// Version: 0.2.0 - the Documents tab's export and import
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminConnections.h"
#include "DbAdminDocuments.h"
#include "DbAdminExport.h"
#include "DbAdminOperations.h"
#include "DbAdminRoutines.h"
#include "DbAdminSearch.h"
#include "DbAdminSequence.h"
#include "DbAdminSqlScript.h"
#include "DbAdminStructureEdit.h"
#include "DbAdminTablePager.h"

#include "UltraCanvasPathUtf8.h"

#include <UltraDatabase/UltraDatabase.h>
#include <UltraVault/UltraVault.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <string>
#include <thread>
#include <vector>

using namespace UltraDBAdmin;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("  [FAIL] %s\n", what.c_str());
    }
}

void Section(const char* name) { std::printf("%s\n", name); }

bool Contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// A file's bytes, or "" when it cannot be read.
std::string ReadAll(const std::string& path) {
    std::string out;
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "rb");
    if (!f) return out;
    char buffer[4096];
    size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) out.append(buffer, n);
    std::fclose(f);
    return out;
}

void WriteAll(const std::string& path, const std::string& bytes) {
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "wb");
    if (!f) return;
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
}

size_t Lines(const std::string& text) { return static_cast<size_t>(std::count(text.begin(), text.end(), '\n')); }

std::string Env(const char* key, const char* fallback) {
    const char* v = std::getenv(key);
    return std::string(v && *v ? v : fallback);
}

// The password in a memory vault, the connection naming its key.
std::string PasswordKey(const std::string& key, const std::string& password) {
    if (password.empty()) return std::string();
    if (!UltraVault::IsAvailable()) {
        UltraVault::Config vc;
        vc.backend = UltraVault::Backend::Memory;
        UltraVault::Initialize(vc);
    }
    UltraVault::Put(key, UltraVault::SecretValue::FromString(password));
    return "vault:" + key;
}

// The live SQL Server, registered as `name`; "" to skip.
std::string MssqlConnection(const std::string& name) {
    const bool required = std::getenv("ULTRADB_TEST_MSSQL_REQUIRED") != nullptr;
    if (Env("ULTRADB_TEST_MSSQL_DB", "").empty()) {
        Check(!required, "a SQL Server is configured");
        std::printf("  [SKIP] no SQL Server configured (ULTRADB_TEST_MSSQL_DB)\n");
        return std::string();
    }
    UltraDbConnectionConfig cfg;
    cfg.name = name;
    cfg.driver = "sqlserver";
    cfg.database = Env("ULTRADB_TEST_MSSQL_DB", "");
    cfg.host = Env("ULTRADB_TEST_MSSQL_HOST", "127.0.0.1");
    cfg.port = std::atoi(Env("ULTRADB_TEST_MSSQL_PORT", "1433").c_str());
    cfg.user = Env("ULTRADB_TEST_MSSQL_USER", "sa");
    cfg.credentials = PasswordKey("dbadmin.test.mssql", Env("ULTRADB_TEST_MSSQL_PASSWORD", ""));
    cfg.tls = UltraDbTls::Require;   // the test server's certificate is its own
    const std::string odbc = Env("ULTRADB_TEST_MSSQL_ODBC_DRIVER", "");
    if (!odbc.empty()) cfg.options["odbc_driver"] = odbc;
    const UltraDbResult registered = UltraDb_RegisterConnection(cfg);
    const UltraDbResult opened = registered ? UltraDb_OpenConnection(name) : registered;
    if (!opened) {
        Check(!required, "the SQL Server is reached: " + opened.message);
        std::printf("  [SKIP] SQL Server not reached: %s\n", opened.message.c_str());
        UltraDb_CloseConnection(name);
        return std::string();
    }
    return name;
}

bool Exec(const std::string& connection, const std::string& sql) {
    const UltraDbResult result = UltraDb_Exec(connection, sql);
    if (!result) std::printf("    %s\n    -> %s\n", sql.c_str(), result.message.c_str());
    return result.success;
}

int64_t Scalar(const std::string& connection, const std::string& sql) {
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection, sql, {}, rows) || rows.Empty()) return -1;
    return rows.Row(0)[0].AsInt64();
}

bool Run(const std::string& connection, const OperationPlan& plan) {
    size_t failed = 0;
    const UltraDbResult result = RunPlan(connection, plan, nullptr, failed);
    if (!result) std::printf("    %s\n    -> %s\n", PlanText(plan).c_str(), result.message.c_str());
    return result.success;
}

// ===== SQL Server without a server =====

void TestMssqlDialect() {
    Section("SQL Server: the dialect");
    const SqlEngine e = SqlEngine::SqlServer;
    Check(QuotedName(e, "a]b") == "[a]]b]", "a name in brackets, ] doubled");
    Check(QualifiedName(e, "dbo", "orders") == "[dbo].[orders]", "schema and name");
    Check(SqlLiteral(UltraDbValue(std::string("it's")), e) == "N'it''s'", "a string is N'...'");
    Check(SqlLiteral(UltraDbValue(true), e) == "1", "a boolean is 1 / 0");

    ConnectionSpec spec;
    spec.driver = "sqlserver";
    Check(spec.IsSqlServer() && EngineOf(spec) == SqlEngine::SqlServer, "a sqlserver spec speaks SQL Server");
    spec.driver = "mssql";
    Check(EngineOf(spec) == SqlEngine::SqlServer, "mssql too");
    spec.driver = "mongodb";
    Check(spec.IsMongo() && !spec.IsSqlServer(), "a mongodb spec is a document store");
    spec.id = "c0123456789abcdef";
    Check(ConnectionIdOf(DatabaseSessionName(spec, "other")) == spec.id, "a database session is its connection's");
    Check(ConnectionIdOf(ConsoleName(spec)) == spec.id, "the console too");

    // GO splits batches; ';' does not.
    const std::string script = "CREATE TABLE t (a int);\nINSERT INTO t VALUES (1);\nGO\n"
                               "-- the second batch\nCREATE PROCEDURE p AS\nBEGIN\n  SELECT 1;\nEND\ngo\n";
    const std::vector<StatementSpan> spans = StatementSpans(e, script);
    Check(spans.size() == 2, "two GO batches");
    if (spans.size() == 2) {
        Check(script.substr(spans[1].begin, 16) == "CREATE PROCEDURE", "the second starts after its comment");
        Check(Contains(script.substr(spans[1].begin, spans[1].end - spans[1].begin), "END"), "and holds its body");
    }
    const ScriptSummary summary = SummarizeScript(e, "BEGIN TRANSACTION;\nDELETE FROM t;\nCOMMIT;\n");
    Check(summary.ownTransactions, "BEGIN TRANSACTION is the script's own");
    Check(RiskyText(summary) == "1 DELETE", "the DELETE counted");
    Check(ExplainSql(e, "SELECT 1").empty(), "no EXPLAIN on SQL Server");

    OperationPlan plan;
    std::string error;
    Check(RenameObjectPlan(e, "dbo", "orders", UltraDbObjectKind::Table, "orders2", plan, error), "rename planned");
    Check(!plan.statements.empty() && plan.statements[0] == "EXEC sp_rename N'[dbo].[orders]', N'orders2'",
          "rename is sp_rename, the names as strings");
    Check(Contains(PlanText(plan), "BEGIN TRANSACTION;"), "the preview says BEGIN TRANSACTION");

    RoutineInfo routine;
    routine.kind = RoutineInfo::Kind::Procedure;
    routine.schema = "dbo";
    routine.name = "p";
    routine.definition = "-- made by hand\ncreate procedure dbo.p AS SELECT 1;";
    const std::string editable = EditableDefinition(e, routine);
    Check(Contains(editable, "create OR ALTER procedure dbo.p"), "edited as CREATE OR ALTER: " + editable);
    Check(Contains(editable, "\nGO\n"), "ended by GO");
    const OperationPlan drop = DropRoutinePlan(e, routine);
    Check(drop.statements.size() == 1 && drop.statements[0] == "DROP PROCEDURE [dbo].[p]", "dropped by name");
    Check(Contains(RoutineTemplate(e, RoutineInfo::Kind::Trigger, "dbo", "t"), "ON [dbo].[t]"), "a trigger template");

    std::vector<NewColumn> columns(2);
    columns[0].name = "id";
    columns[0].type = "int";
    columns[0].primaryKey = columns[0].autoIncrement = true;
    columns[1].name = "name";
    columns[1].type = "nvarchar(80)";
    Check(CreateTablePlan(e, "dbo", "t", columns, plan, error), "a new table planned: " + error);
    Check(!plan.statements.empty() && Contains(plan.statements[0], "IDENTITY(1, 1)"), "an identity column");
    columns[0].type = "nvarchar(10)";
    Check(!CreateTablePlan(e, "dbo", "t", columns, plan, error), "IDENTITY on text is refused");
}

// ===== SQL Server, live =====

void TestMssqlLive() {
    Section("SQL Server: Browse, structure, search, operations, routines (live)");
    const std::string c = MssqlConnection("dbadmin-mssql");
    if (c.empty()) return;
    const SqlEngine e = SqlEngine::SqlServer;
    for (const char* sql : {"DROP TABLE IF EXISTS dbo.dba_items", "DROP TABLE IF EXISTS dbo.dba_items2",
                            "DROP TABLE IF EXISTS dbo.dba_copy", "DROP PROCEDURE IF EXISTS dbo.dba_proc",
                            "DROP FUNCTION IF EXISTS dbo.dba_twice"})
        Exec(c, sql);
    Check(Exec(c, "CREATE TABLE dbo.dba_items (id int IDENTITY(1,1) PRIMARY KEY, name nvarchar(40) NOT NULL, "
                  "qty int NULL)"),
          "a table made");
    std::string values;
    for (int i = 1; i <= 25; ++i)
        values += std::string(i > 1 ? ", " : "") + "(N'item " + std::to_string(i) + "', " + std::to_string(i) + ")";
    Check(Exec(c, "INSERT INTO dbo.dba_items (name, qty) VALUES " + values), "25 rows");

    UltraDbTableSchema table;
    Check(UltraDb_DescribeTable(c, "dbo", "dba_items", table).success, "described");
    TablePager pager(c, table, 10, e);
    UltraDbResultSet rows;
    Check(pager.LoadPage(2, rows).success && rows.Size() == 5, "the third page of ten holds the last five");
    if (rows.Size() == 5) Check(rows.Row(0)["id"].AsInt64() == 21, "in key order");
    std::string error;
    ColumnFilter filter;
    filter.column = "qty";
    filter.op = FilterOp::Greater;
    filter.value = "20";
    Check(pager.SetFilter(filter, error), "a filter");
    int64_t count = -1;
    Check(pager.CountRows(count).success && count == 5, "counted through the filter");
    UltraDbTableSchema noKey = table;
    noKey.primaryKey.clear();
    TablePager noOrder(c, noKey, 10, e);
    rows.Clear();
    Check(noOrder.LoadPage(0, rows).success && rows.Size() == 10, "a page without a key (ORDER BY (SELECT NULL))");

    // Search: CAST AS NVARCHAR(MAX).
    std::vector<SearchHit> hits;
    Check(SearchTable(c, e, table, "item 7", SearchMode::Contains, hits).success && !hits.empty(), "found by search");

    // Structure: a column added, one retyped and renamed, the table renamed.
    StructureEdit edit(table, e);
    ColumnDraft added;
    added.name = "note";
    added.type = "nvarchar(100)";
    Check(edit.AddColumn(added, error), "a column staged: " + error);
    for (size_t i = 0; i < edit.Columns().size(); ++i) {
        if (edit.Columns()[i].origin != "qty") continue;
        ColumnDraft draft = edit.Columns()[i];
        draft.type = "bigint";
        draft.name = "quantity";
        Check(edit.UpdateColumn(i, draft, error), "a column retyped and renamed: " + error);
    }
    Check(edit.RenameTable("dba_items2", error), "the table renamed");
    std::vector<DdlStep> steps;
    Check(edit.Plan(c, SqliteTableSource(), steps).success, "planned");
    size_t failed = 0;
    const UltraDbResult applied = StructureEdit::Apply(c, steps, failed);
    Check(applied.success, "applied: " + applied.message + "\n" + StructureEdit::PlanText(steps));
    UltraDbTableSchema after;
    Check(UltraDb_DescribeTable(c, "dbo", "dba_items2", after).success, "the renamed table is there");
    bool note = false, quantity = false;
    for (const auto& column : after.columns) {
        note = note || column.name == "note";
        quantity = quantity || (column.name == "quantity" && Contains(column.declaredType, "bigint"));
    }
    Check(note && quantity, "with its new column and its renamed, retyped one");

    // A default is a named constraint: refused with a reason.
    StructureEdit defaults(after, e);
    for (size_t i = 0; i < defaults.Columns().size(); ++i) {
        if (defaults.Columns()[i].origin != "note") continue;
        ColumnDraft draft = defaults.Columns()[i];
        draft.hasDefault = true;
        draft.defaultExpression = "N'x'";
        defaults.UpdateColumn(i, draft, error);
    }
    const UltraDbResult refused = defaults.Plan(c, SqliteTableSource(), steps);
    Check(!refused && refused.code == UltraDbResultCode::Unsupported, "a default change is refused");

    // Operations: copy (SELECT ... INTO), empty and number again.
    OperationPlan plan;
    Check(CopyTablePlan(e, after, SqliteTableSource(), "dba_copy", true, plan, error), "copy planned: " + error);
    Check(Run(c, plan) && Scalar(c, "SELECT COUNT(*) FROM dbo.dba_copy") == 25, "copied with its rows");
    Check(Run(c, EmptyTablePlan(e, "dbo", "dba_items2", true)) && Scalar(c, "SELECT COUNT(*) FROM dbo.dba_items2") == 0,
          "emptied");
    Check(Exec(c, "INSERT INTO dbo.dba_items2 (name) VALUES (N'again')") &&
              Scalar(c, "SELECT MAX(id) FROM dbo.dba_items2") == 1,
          "TRUNCATE started the identity again");
    for (Maintenance task : MaintenanceTasks(e, true))
        Check(Run(c, MaintenancePlan(e, task, "dbo", "dba_items2")), std::string("maintenance: ") + MaintenanceText(task));

    // Routines.
    Check(Exec(c, "CREATE FUNCTION dbo.dba_twice(@x int) RETURNS int AS BEGIN RETURN @x * 2; END"), "a function");
    Check(Exec(c, "CREATE PROCEDURE dbo.dba_proc @n int AS BEGIN SELECT @n; END"), "a procedure");
    Check(Exec(c, "CREATE TRIGGER dbo.dba_trigger ON dbo.dba_items2 AFTER INSERT AS BEGIN SET NOCOUNT ON; END"),
          "a trigger");
    std::vector<RoutineInfo> routines;
    Check(ListRoutines(c, e, "dbo", routines).success, "routines listed");
    const RoutineInfo* twice = nullptr;
    bool trigger = false, procedure = false;
    for (const auto& r : routines) {
        if (r.name == "dba_twice") twice = &r;
        trigger = trigger || (r.kind == RoutineInfo::Kind::Trigger && r.name == "dba_trigger" && r.table == "dba_items2");
        procedure = procedure || (r.kind == RoutineInfo::Kind::Procedure && r.name == "dba_proc" &&
                                  Contains(r.arguments, "@n int"));
    }
    Check(trigger && procedure, "the trigger on its table, the procedure with its arguments");
    Check(twice && twice->kind == RoutineInfo::Kind::Function && twice->returns == "int", "the function returns int");
    if (twice) {
        // Edited and run again as the SQL tab runs it: batch by batch.
        const std::string script = EditableDefinition(e, *twice);
        bool ran = true;
        for (const StatementSpan& span : StatementSpans(e, script))
            ran = ran && Exec(c, script.substr(span.begin, span.end - span.begin));
        Check(ran, "its definition runs again as CREATE OR ALTER");
        Check(Run(c, DropRoutinePlan(e, *twice)) && Scalar(c, "SELECT COUNT(*) FROM sys.objects WHERE name = 'dba_twice'") == 0,
              "dropped");
    }
    for (const char* sql : {"DROP TABLE IF EXISTS dbo.dba_items2", "DROP TABLE IF EXISTS dbo.dba_copy",
                            "DROP PROCEDURE IF EXISTS dbo.dba_proc"})
        Exec(c, sql);
    UltraDb_CloseConnection(c);
}

void TestMssqlSequences() {
    Section("SQL Server: sequences (live)");
    const std::string c = MssqlConnection("dbadmin-mssql-sequences");
    if (c.empty()) return;
    const SqlEngine e = SqlEngine::SqlServer;
    auto clear = [&c]() {
        for (const char* sql : {"DROP SEQUENCE IF EXISTS dbo.dba_seq", "DROP SEQUENCE IF EXISTS dbo.dba_seq2",
                                "DROP SEQUENCE IF EXISTS [dba schema].[a ]]seq]", "DROP SCHEMA IF EXISTS [dba schema]"})
            Exec(c, sql);
    };
    clear();
    Check(Exec(c, "CREATE SEQUENCE dbo.dba_seq AS int START WITH 8 INCREMENT BY 2 MAXVALUE 20 CYCLE CACHE 5"), "one made");
    Check(Exec(c, "CREATE SCHEMA [dba schema]") &&
              Exec(c, "CREATE SEQUENCE [dba schema].[a ]]seq] AS decimal(38, 0) START WITH 12345678901234567890123456789"),
          "another, wider than 64 bits, in a schema of its own");

    std::vector<UltraDbObjectSummary> objects;
    bool listed = false;
    Check(UltraDb_ListObjects(c, "dbo", objects).success, "the schema listed");
    for (const auto& object : objects)
        listed = listed || (object.name == "dba_seq" && object.kind == UltraDbObjectKind::Sequence);
    Check(listed, "the tree lists it as a sequence");

    UltraDbResultSet state;
    UltraDbResult read = ReadSequence(c, e, "dbo", "dba_seq", state);
    Check(read.success && state.Size() == 1, "its state, a row: " + read.message);
    if (state.Size() == 1) {
        const auto row = state.Row(0);
        Check(row["current_value"].AsString() == "8" && row["start_value"].AsString() == "8" &&
                  row["increment"].AsString() == "2" && row["maximum_value"].AsString() == "20",
              "from 8 to 20 by 2: " + row["current_value"].AsString() + ", " + row["maximum_value"].AsString());
        Check(row["is_cycling"].AsInt64() == 1 && row["cache_size"].AsInt64() == 5 && row["data_type"].AsString() == "int",
              "it cycles, caches 5, counts ints");
    }
    Check(Scalar(c, "SELECT NEXT VALUE FOR dbo.dba_seq") == 8 && Scalar(c, "SELECT NEXT VALUE FOR dbo.dba_seq") == 10,
          "two values drawn");
    read = ReadSequence(c, e, "dbo", "dba_seq", state);
    Check(read.success && state.Size() == 1 && state.Row(0)["current_value"].AsString() == "10", "and it is at 10");

    read = ReadSequence(c, e, "dba schema", "a ]seq", state);
    Check(read.success && state.Size() == 1 &&
              state.Row(0)["current_value"].AsString() == "12345678901234567890123456789",
          "the wide one, every digit: " + (state.Size() == 1 ? state.Row(0)["current_value"].AsString() : read.message));
    Check(ReadSequence(c, e, "dbo", "a ]seq", state).code == UltraDbResultCode::NotFound, "none of that name in dbo");

    OperationPlan plan;
    std::string error;
    Check(RenameObjectPlan(e, "dbo", "dba_seq", UltraDbObjectKind::Sequence, "dba_seq2", plan, error) && Run(c, plan) &&
              ReadSequence(c, e, "dbo", "dba_seq2", state).success,
          "renamed: " + error);
    Check(Run(c, DropObjectPlan(e, "dbo", "dba_seq2", UltraDbObjectKind::Sequence)) &&
              ReadSequence(c, e, "dbo", "dba_seq2", state).code == UltraDbResultCode::NotFound,
          "dropped");
    clear();
    UltraDb_CloseConnection(c);
}

// ===== MongoDB =====

void TestDocumentHelpers() {
    Section("MongoDB: the Documents tab's JSON");
    const std::string doc = R"({ "_id" : { "$oid" : "65a1b2c3d4e5f60718293a4b" }, "n" : 1.0, "s" : "a, {b}: \"c\"" })";
    std::string filter, error;
    Check(IdFilter(doc, filter, error), "an _id filter");
    Check(filter == R"({"_id": { "$oid" : "65a1b2c3d4e5f60718293a4b" }})", "the _id as written: " + filter);
    Check(DocumentId(doc) == R"({"$oid": "65a1b2c3d4e5f60718293a4b"})", "the _id on one line: " + DocumentId(doc));
    Check(!IdFilter(R"({"n": 1})", filter, error), "no _id, no filter");
    Check(!IdFilter("[1]", filter, error), "an array is not a document");
    const std::string indented = IndentJson(doc);
    Check(Contains(indented, "\n  \"n\": 1.0,\n"), "indented, the number as written:\n" + indented);
    Check(Contains(indented, "\"a, {b}: \\\"c\\\"\""), "a string untouched");
    Check(IndentJson("{\"a\": {}, \"b\": []}") == "{\n  \"a\": {},\n  \"b\": []\n}", "empty ones stay on their line");
    Check(IndentJson("{broken") == "{broken", "text that is not JSON comes back as it is");
    Check(OneLineJson("{\n  \"a\" : 1\n}", 100) == "{\"a\": 1}", "one line");
    Check(OneLineJson("{\"a\": \"ééééé\"}", 10) == "{\"a\": \"é…", "cut on a character");
    Check(CheckJsonObject("", "The filter").empty() && CheckJsonObject("{\"a\": 1}", "The filter").empty(),
          "empty and an object are filters");
    Check(Contains(CheckJsonObject("[1]", "The filter"), "not a JSON object"), "an array is not");
    Check(Contains(CheckJsonObject("{a: 1}", "The sort"), "The sort: "), "a syntax error is said");
}

void TestDocumentFiles() {
    Section("MongoDB: documents in a file");
    Check(DocumentFileFormatOf("/tmp/a.json") == DocumentFileFormat::JsonArray, ".json is an array");
    Check(DocumentFileFormatOf("/tmp/a.JSON") == DocumentFileFormat::JsonArray, "in any case");
    Check(DocumentFileFormatOf("/tmp/a.jsonl") == DocumentFileFormat::JsonLines &&
              DocumentFileFormatOf("/tmp/a.ndjson") == DocumentFileFormat::JsonLines,
          ".jsonl and .ndjson a line each");
    std::vector<std::string> docs;
    std::string error;
    Check(SplitDocuments("{\"a\": 1}\n{\"b\": \"}{\"}\n\n", docs, error) && docs.size() == 2 && docs[1] == "{\"b\": \"}{\"}",
          "JSON Lines, a brace inside a string kept");
    Check(SplitDocuments("\xEF\xBB\xBF [ {\"a\": [1, {\"x\": 2}]} ,\n {\"b\": 2} ]\n", docs, error) && docs.size() == 2 &&
              docs[0] == "{\"a\": [1, {\"x\": 2}]}",
          "an array, after a BOM");
    Check(SplitDocuments("{\"a\": 1}{\"b\": 2}", docs, error) && docs.size() == 2, "objects back to back");
    Check(SplitDocuments("  \n", docs, error) && docs.empty(), "an empty file holds none");
    Check(SplitDocuments("[]", docs, error) && docs.empty(), "nor an empty array");
    Check(!SplitDocuments("{\"a\": 1}\n{\"b\": 2", docs, error) && Contains(error, "document 2 (line 2)") &&
              docs.empty(),
          "an unfinished one is named: " + error);
    Check(!SplitDocuments("{\"a\": 1}\n\n42\n", docs, error) && Contains(error, "document 2 (line 3)"),
          "a value that is no object: " + error);
    Check(!SplitDocuments("[{\"a\": 1} {\"b\": 2}]", docs, error) && Contains(error, "a , or the array's ]"),
          "a comma missing in an array: " + error);
    Check(!SplitDocuments("[{\"a\": 1}", docs, error) && Contains(error, "] is missing"), "an array not closed");
    Check(!SplitDocuments("[{\"a\": 1}] x", docs, error) && Contains(error, "after the array's end"),
          "text after the array");
}

void TestDocumentsLive() {
    Section("MongoDB: the Documents tab (live)");
    const bool required = std::getenv("ULTRADB_TEST_MONGO_REQUIRED") != nullptr;
    const std::string database = Env("ULTRADB_TEST_MONGO_DB", "");
    if (database.empty()) {
        Check(!required, "a MongoDB server is configured");
        std::printf("  [SKIP] no MongoDB configured (ULTRADB_TEST_MONGO_DB)\n");
        return;
    }
    // Through the connection store, as the app connects.
    ConnectionStore store;
    store.OpenInMemory();
    ConnectionSpec spec;
    spec.name = "mongo";
    spec.driver = "mongodb";
    spec.host = Env("ULTRADB_TEST_MONGO_HOST", "127.0.0.1");
    spec.port = std::atoi(Env("ULTRADB_TEST_MONGO_PORT", "27017").c_str());
    spec.user = Env("ULTRADB_TEST_MONGO_USER", "");
    spec.database = spec.user.empty() ? database : std::string();   // a user signs in to admin
    spec.tls = UltraDbTls::Disable;
    ConnectionStore::SecretChanges secrets;
    secrets.password = Env("ULTRADB_TEST_MONGO_PASSWORD", "");
    std::string error;
    spec.id = store.Put(spec, secrets, error);
    Check(!spec.id.empty(), "the connection kept: " + error);
    const ConnectionSpec* kept = store.Find(spec.id);
    if (!kept) return;
    const UltraDbResult registered = store.Register(*kept);
    std::string session;
    const UltraDbResult reached =
        registered ? store.RegisterDatabase(*kept, database, session) : registered;
    std::vector<std::string> databases;
    const UltraDbResult listed = reached ? UltraDb_ListSchemas(RegisteredName(*kept), databases) : reached;
    if (!listed) {
        Check(!required, "the MongoDB server is reached: " + listed.message);
        std::printf("  [SKIP] MongoDB not reached: %s\n", listed.message.c_str());
        return;
    }
    Check(session == (kept->database == database ? RegisteredName(*kept) : DatabaseSessionName(*kept, database)),
          "the database's session");
    const std::string collection = "dbadmin_docs";
    UltraDb_DocDropCollection(session, collection);
    for (int i = 1; i <= 12; ++i)
        UltraDb_DocInsert(session, collection, R"({"n": ?, "kind": ?})", {UltraDbValue(i), UltraDbValue(i % 2 ? "odd" : "even")});

    DocumentQuery query;
    query.filter = R"({"kind": "odd"})";
    query.sort = R"({"n": -1})";
    query.pageSize = 4;
    std::vector<std::string> page;
    Check(FindDocuments(session, collection, query, 1, page).success && page.size() == 2, "the second page of odd ones");
    if (page.size() == 2) Check(Contains(page[0], "\"n\" : 3") || Contains(page[0], "\"n\": 3"), "in the sort's order");
    int64_t count = -1;
    Check(CountDocuments(session, collection, query, count).success && count == 6, "counted");

    // The tab's pages and count: on their read session, through the async calls.
    std::string reads;
    Check(store.RegisterDatabaseReads(*kept, database, reads).success &&
              reads == (kept->database == database ? BrowseName(*kept)
                                                   : DatabaseSessionName(*kept, database) + ".browse") &&
              reads != session,
          "the database's read session, apart from its writes'");
    {
        std::mutex m;
        std::vector<std::string> firsts;
        std::vector<UltraDbHandle> asked;
        for (size_t p : {size_t(1), size_t(0), size_t(1)}) {
            UltraDbResult error;
            asked.push_back(FindDocumentsAsync(
                reads, collection, query, p,
                [&m, &firsts](UltraDbResult r, std::vector<std::string> docs) {
                    std::lock_guard<std::mutex> lk(m);
                    firsts.push_back(r && !docs.empty() ? docs.front() : std::string());
                },
                error));
            Check(asked.back() != UltraDbInvalidHandle, "a page asked for: " + error.message);
        }
        for (UltraDbHandle h : asked) UltraDb_WaitAsync(h);
        auto n = [](const std::string& doc, int value) {
            const std::string v = std::to_string(value);
            return Contains(doc, "\"n\" : " + v + " ") || Contains(doc, "\"n\": " + v + ",") ||
                   Contains(doc, "\"n\" : " + v + ",");
        };
        Check(firsts.size() == 3 && n(firsts[0], 3) && n(firsts[1], 11) && n(firsts[2], 3),
              "pages answered in the order asked for");
        std::atomic<int64_t> counted{-1};
        UltraDbResult error;
        const UltraDbHandle c = CountDocumentsAsync(reads, collection, query,
                                                    [&counted](UltraDbResult r, int64_t k) { if (r) counted = k; }, error);
        UltraDb_WaitAsync(c);
        Check(counted == 6, "counted on the read session");
        DocumentQuery bad = query;
        bad.filter = "{oops";
        std::atomic<bool> called{false};
        Check(FindDocumentsAsync(reads, collection, bad, 0, [&called](UltraDbResult, std::vector<std::string>) { called = true; },
                                 error) == UltraDbInvalidHandle &&
                  error.code == UltraDbResultCode::InvalidArgument && Contains(error.message, "The filter"),
              "a filter that is not JSON starts nothing, and says why");
        bad.filter = "[1]";
        Check(CountDocumentsAsync(reads, collection, bad, [&called](UltraDbResult, int64_t) { called = true; }, error) ==
                      UltraDbInvalidHandle &&
                  error.code == UltraDbResultCode::InvalidArgument,
              "nor a count with an array for a filter");
        Check(!called, "and neither calls back");
        // A slow page no longer wanted, stopped; a save on the writes' session
        // meanwhile is not.
        DocumentQuery slowQuery;
        slowQuery.filter = R"({"$where": "sleep(5000) || true"})";
        UltraDbResult slow;
        const UltraDbHandle s = FindDocumentsAsync(
            reads, collection, slowQuery, 0,
            [&m, &slow](UltraDbResult r, std::vector<std::string>) {
                std::lock_guard<std::mutex> lk(m);
                slow = r;
            },
            error);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        std::string saved;
        const UltraDbResult write = SaveDocument(session, collection, "", R"({"n": 50, "kind": "during"})", saved);
        const auto stopAt = std::chrono::steady_clock::now();
        UltraDb_CancelAsync(s);
        UltraDb_WaitAsync(s);
        Check(write.success, "a save on the writes' session while a page is read: " + write.message);
        if (!slow.success && Contains(slow.message, "$where")) {
            std::printf("  [SKIP] server-side JavaScript is off on this server\n");
        } else {
            Check(slow.code == UltraDbResultCode::Cancelled &&
                      std::chrono::steady_clock::now() - stopAt < std::chrono::seconds(4),
                  "the page no longer wanted is stopped at once: " + slow.message);
        }
        int64_t during = -1;
        DocumentQuery written;
        written.filter = R"({"kind": "during"})";
        Check(CountDocuments(session, collection, written, during).success && during == 1,
              "and the save stands (the cancel stopped only the read session's find)");
        UltraDb_DocDelete(session, collection, written.filter, {}, true, during);
    }
    query.filter = "{oops";
    Check(!FindDocuments(session, collection, query, 0, page).success, "a filter that is not JSON is refused");

    // Insert, replace by _id, refuse a new _id, delete.
    std::string message;
    Check(SaveDocument(session, collection, "", R"({"n": 100, "kind": "new"})", message).success, "inserted");
    query.filter = R"({"n": 100})";
    query.sort.clear();
    Check(FindDocuments(session, collection, query, 0, page).success && page.size() == 1, "found again");
    if (page.size() == 1) {
        const std::string original = page[0];
        const std::string edited = R"({"n": 100, "kind": "changed", "tags": ["a"]})";
        Check(SaveDocument(session, collection, original, edited, message).success && Contains(message, "Replaced"),
              "replaced by its _id: " + message);
        std::string filter;
        IdFilter(original, filter, error);
        std::vector<std::string> again;
        UltraDb_DocFind(session, collection, filter, {}, UltraDbFindOptions(), again);
        Check(again.size() == 1 && Contains(again[0], "changed") && Contains(again[0], "$oid"),
              "the same _id, the new content");
        const UltraDbResult moved =
            SaveDocument(session, collection, original, R"({"_id": 5, "n": 100})", message);
        Check(!moved && Contains(moved.message, "_id cannot change"), "a new _id is refused");
        int64_t deleted = 0;
        Check(DeleteDocument(session, collection, original, deleted).success && deleted == 1, "deleted by its _id");
        Check(SaveDocument(session, collection, original, edited, message).success && Contains(message, "No document"),
              "a replace of a deleted document writes nothing");
    }
    UltraDb_DocDropCollection(session, collection);

    // Export and import: a line each and an array, the types kept, what is
    // there already left out.
    {
        UltraDb_DocDropCollection(session, collection);
        for (int i = 1; i <= 7; ++i)
            UltraDb_DocInsert(session, collection,
                              R"({"_id": ?, "n": {"$numberLong": "9007199254740993"}, "at": {"$date": "2024-05-01T10:00:00Z"},)"
                              R"( "kind": ?, "text": "line\nbreak, \"quoted\" Grüße"})",
                              {UltraDbValue(i), UltraDbValue(i % 2 ? "odd" : "even")});
        const std::filesystem::path dir = std::filesystem::temp_directory_path() / u8"dbadmin-dokumente-ü";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const std::string lines = UltraCanvas::PathToUtf8(dir / u8"orders-ü.jsonl");
        const std::string array = UltraCanvas::PathToUtf8(dir / u8"orders-ü.json");
        DocumentQuery odd;
        odd.filter = R"({"kind": "odd"})";
        odd.sort = R"({"_id": -1})";
        size_t written = 0;
        Check(ExportDocuments(session, collection, odd, lines, DocumentFileFormatOf(lines), written).success &&
                  written == 4,
              "the filter's documents exported a line each");
        const std::string text = ReadAll(lines);
        Check(Lines(text) == 4 && text.rfind("{ \"_id\" : 7,", 0) == 0, "in the sort's order, a line each:\n" + text);
        Check(!std::filesystem::exists(UltraCanvas::PathFromUtf8(lines + ".part")), "nothing left beside it");
        DocumentQuery all;
        Check(ExportDocuments(session, collection, all, array, DocumentFileFormatOf(array), written).success &&
                  written == 7,
              "every document exported as an array");
        std::vector<std::string> fromArray;
        std::string splitError;
        Check(SplitDocuments(ReadAll(array), fromArray, splitError) && fromArray.size() == 7,
              "the array reads back: " + splitError);

        const std::string copy = collection + "_copy";
        UltraDb_DocDropCollection(session, copy);
        DocumentImport done;
        Check(ImportDocuments(session, copy, fromArray, done).success && done.inserted == 7 && done.duplicates == 0,
              "imported into another collection");
        std::vector<std::string> back;
        UltraDb_DocFind(session, copy, R"({"_id": 3})", {}, UltraDbFindOptions(), back);
        Check(back.size() == 1 && Contains(back[0], "9007199254740993") && Contains(back[0], "$date") &&
                  Contains(back[0], "Grüße") && Contains(back[0], "line\\nbreak"),
              "a 64-bit number, a date and the text kept: " + (back.empty() ? std::string() : back[0]));
        std::vector<std::string> fromLines;
        SplitDocuments(ReadAll(lines), fromLines, splitError);
        fromLines.push_back(R"({"_id": 100, "kind": "new"})");
        Check(ImportDocuments(session, copy, fromLines, done).success && done.inserted == 1 && done.duplicates == 4,
              "imported again: the ones already there left out");
        const UltraDbResult broken =
            ImportDocuments(session, copy, {R"({"_id": 200})", R"({"_id": {"$bogus": 1}})", R"({"_id": 201})"}, done);
        Check(!broken && Contains(broken.message, "document 2:") && done.inserted == 2 && done.duplicates == 0,
              "a document refused ends the import with its batch, the others of it written: " + broken.message);

        // A rule the collection holds documents to: its refusal is not a
        // duplicate, and the import ends after the batch holding it.
        const std::string ruled = collection + "_rule";
        UltraDb_DocDropCollection(session, ruled);
        std::string reply;
        UltraDb_DocCommand(session, "{\"create\": \"" + ruled + "\", \"validator\": {\"n\": {\"$type\": \"int\"}}}", {},
                           reply);
        UltraDbResult refused = ImportDocuments(
            session, ruled, {R"({"_id": 1, "n": 1})", R"({"_id": 1, "n": 2})", R"({"_id": 2, "n": "two"})", R"({"_id": 3, "n": 3})"},
            done);
        Check(!refused && refused.code == UltraDbResultCode::ConstraintViolation &&
                  Contains(refused.message, "document 3:") && done.inserted == 2 && done.duplicates == 1,
              "a document the rule refuses is not counted as already there: " + refused.message + " (" +
                  std::to_string(done.inserted) + " in, " + std::to_string(done.duplicates) + " left out)");
        std::vector<std::string> numbered;
        for (int i = 0; i < 2500; ++i) numbered.push_back("{\"n\": " + std::to_string(i) + "}");
        numbered[1500] = R"({"n": "1500"})";
        std::vector<size_t> heard;
        refused = ImportDocuments(session, ruled, numbered, done, nullptr, [&](size_t n) { heard.push_back(n); });
        Check(!refused && Contains(refused.message, "document 1501:") && done.inserted == 1999 &&
                  heard == std::vector<size_t>{1000},
              "sent 1,000 at a time; the batch holding the refused one written, none after it: " + refused.message +
                  " (" + std::to_string(done.inserted) + " in)");
        std::vector<std::string> large(10, "{\"n\": 1, \"text\": \"" + std::string(1000000, 'x') + "\"}");
        heard.clear();
        Check(ImportDocuments(session, ruled, large, done, nullptr, [&](size_t n) { heard.push_back(n); }).success &&
                  done.inserted == 10 && heard == std::vector<size_t>{4, 8, 10},
              "large documents sent 4 MB at a time");
        UltraDb_DocDropCollection(session, ruled);
        std::atomic<bool> stop{true};
        Check(ImportDocuments(session, copy, {R"({"_id": 300})"}, done, &stop).code == UltraDbResultCode::Cancelled &&
                  done.inserted == 0,
              "a stop before the first writes nothing");
        const std::string stopped = UltraCanvas::PathToUtf8(dir / "stopped.jsonl");
        Check(ExportDocuments(session, collection, all, stopped, DocumentFileFormat::JsonLines, written, &stop).code ==
                      UltraDbResultCode::Cancelled &&
                  !std::filesystem::exists(UltraCanvas::PathFromUtf8(stopped)) &&
                  !std::filesystem::exists(UltraCanvas::PathFromUtf8(stopped + ".part")),
              "a stopped export leaves no file");
        WriteAll(lines, "");
        UltraDb_DocDropCollection(session, copy);
        UltraDb_DocDropCollection(session, collection);
        std::filesystem::remove_all(dir, ec);
    }

    // Another database of the server, through its own session.
    std::string other;
    Check(store.RegisterDatabase(*kept, database + "_other", other).success &&
              other == DatabaseSessionName(*kept, database + "_other"),
          "a session on another database");
    std::string otherReads;
    Check(store.RegisterDatabaseReads(*kept, database + "_other", otherReads).success &&
              otherReads == other + ".browse" && UltraDb_HasConnection(otherReads),
          "and its read session beside it");
    store.Register(*kept);   // the connection refreshed, or edited
    Check(!UltraDb_HasConnection(other) && !UltraDb_HasConnection(otherReads), "a refresh closes both");
    Check(store.RegisterDatabase(*kept, database + "_other", other).success &&
              store.RegisterDatabaseReads(*kept, database + "_other", otherReads).success &&
              UltraDb_HasConnection(other) && UltraDb_HasConnection(otherReads),
          "and the tab registers them again before it reads or writes");
    std::string id;
    Check(UltraDb_DocInsert(other, collection, R"({"there": true})", {}, &id).success, "written there");
    std::vector<UltraDbObjectSummary> objects;
    UltraDb_ListObjects(RegisteredName(*kept), database + "_other", objects);
    Check(std::any_of(objects.begin(), objects.end(), [&](const UltraDbObjectSummary& o) { return o.name == collection; }),
          "and listed in that database by the connection");
    UltraDb_DocCommand(other, R"({"dropDatabase": 1})", {}, id);
    std::string removeError;
    store.Remove(kept->id, removeError);
    Check(!UltraDb_HasConnection(other) && !UltraDb_HasConnection(otherReads),
          "removing the connection closes its database sessions");
}

} // namespace

int main() {
    std::printf("UltraDBAdmin SQL Server and MongoDB tests\n\n");
    TestMssqlDialect();
    TestMssqlLive();
    TestMssqlSequences();
    TestDocumentHelpers();
    TestDocumentFiles();
    TestDocumentsLive();
    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

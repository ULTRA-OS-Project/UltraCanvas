// Tests/UltraDBAdmin/UltraDBAdminDuckdbTests.cpp
// UltraDBAdmin on a DuckDB file, without a window: the connection as it is
// kept, a table's definition made whole (foreign keys DuckDB reports wrongly
// or not at all), its indexes written anew, changes to a table with indexes
// (dropped, the change, made again - and put back when it fails), what its
// keys refuse, the operations, the dump read back into an empty database,
// edits, search, compare, import, macros, the file's view, and completion.
//
// What needs no DuckDB runs always. The rest needs its library, found as the
// app finds it (UltraDatabaseDuckdb.h; ULTRADATABASE_DUCKDB_LIBRARY names
// one); ULTRADB_TEST_DUCKDB_REQUIRED makes a missing one a failure.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminCompare.h"
#include "DbAdminCompletion.h"
#include "DbAdminConnections.h"
#include "DbAdminDuckdb.h"
#include "DbAdminDump.h"
#include "DbAdminEditBuffer.h"
#include "DbAdminExport.h"
#include "DbAdminImport.h"
#include "DbAdminOperations.h"
#include "DbAdminRelations.h"
#include "DbAdminRoutines.h"
#include "DbAdminSearch.h"
#include "DbAdminSequence.h"
#include "DbAdminServer.h"
#include "DbAdminSqlScript.h"
#include "DbAdminStructureEdit.h"
#include "DbAdminTablePager.h"
#include "DbAdminValueTypes.h"

#include "UltraCanvasPathUtf8.h"
#include <UltraDatabase/UltraDatabase.h>
#include <UltraDatabase/UltraDatabaseDuckdb.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraDBAdmin;
namespace fs = std::filesystem;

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

struct TempDir {
    fs::path path;
    TempDir() {
        path = fs::temp_directory_path() / ("ultradbadmin-duckdb-" + ConnectionStore::NewId());
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
    std::string File(const std::string& name) const { return UltraCanvas::PathToUtf8(path / name); }
};

bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string ReadFile(const std::string& file) {
    std::ifstream in(UltraCanvas::PathFromUtf8(file), std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

UltraDbResultSet Rows(const std::string& c, const std::string& sql, const UltraDbParams& params = {}) {
    UltraDbResultSet rows;
    const UltraDbResult result = UltraDb_Query(c, sql, params, rows);
    if (!result) std::printf("    (query failed: %s - %s)\n", sql.c_str(), result.message.c_str());
    return rows;
}

int64_t Count(const std::string& c, const std::string& sql) {
    const UltraDbResultSet rows = Rows(c, sql);
    return rows.Size() == 1 ? rows.Row(0)[0].AsInt64() : -1;
}

std::string One(const std::string& c, const std::string& sql) {
    const UltraDbResultSet rows = Rows(c, sql);
    return rows.Size() == 1 && !rows.Row(0)[0].IsNull() ? rows.Row(0)[0].AsString() : std::string("(none)");
}

// Every statement; says which failed.
bool Run(const std::string& c, const std::vector<std::string>& statements) {
    for (const auto& sql : statements) {
        const UltraDbResult result = UltraDb_Exec(c, sql, {});
        if (!result) {
            std::printf("    (failed: %s - %s)\n", sql.c_str(), result.message.c_str());
            return false;
        }
    }
    return true;
}

std::string DuckdbFile(const std::string& name, const std::string& file) {
    UltraDbConnectionConfig cfg;
    cfg.name = name;
    cfg.driver = "duckdb";
    cfg.database = file;
    UltraDb_CloseConnection(name);
    UltraDb_RegisterConnection(cfg);
    return name;
}

// A table and what its changes work from, as the window reads them.
struct Read {
    UltraDbTableSchema table;
    SqliteTableSource source;
};
Read ReadTable(const std::string& c, const std::string& schema, const std::string& name) {
    Read read;
    const UltraDbResult described = UltraDb_DescribeTable(c, schema, name, read.table);
    Check(described.success, name + " is described: " + described.message);
    const UltraDbResult source = ReadTableSource(c, SqlEngine::DuckDb, schema, name, read.source);
    Check(source.success, name + "'s source is read: " + source.message);
    return read;
}

size_t ColumnAt(const StructureEdit& edit, const std::string& name) {
    for (size_t i = 0; i < edit.Columns().size(); ++i)
        if (edit.Columns()[i].name == name) return i;
    Check(false, "a column " + name);
    return 0;
}

// Applies an edit; the plan's text for a check.
std::string Apply(const std::string& c, const StructureEdit& edit, const SqliteTableSource& source, UltraDbResult& result) {
    std::vector<DdlStep> steps;
    result = edit.Plan(c, source, steps);
    if (!result) return std::string();
    size_t failed = 0;
    result = StructureEdit::Apply(c, steps, failed);
    return StructureEdit::PlanText(steps);
}

UltraDbColumnSchema Typed(const std::string& type, UltraDbType value = UltraDbType::Text) {
    UltraDbColumnSchema column;
    column.name = "c";
    column.declaredType = type;
    column.valueType = value;
    return column;
}

// ===== Without the library =====

void TestConnectionKept() {
    Section("A DuckDB connection in the list");
    TempDir dir;
    std::string error, id;
    {
        ConnectionStore store;
        Check(store.Open(UltraCanvas::PathToUtf8(dir.path), error), "opened: " + error);
        ConnectionSpec spec;
        spec.name = "sales";
        spec.driver = "duckdb";
        spec.database = dir.File("sales.duckdb");
        spec.duckdbLibrary = "/opt/duckdb/libduckdb.so";
        spec.duckdbFiles = true;
        id = store.Put(spec, "", false, error);
        Check(!id.empty(), "saved: " + error);
    }
    ConnectionStore again;
    Check(again.Open(UltraCanvas::PathToUtf8(dir.path), error), "opened again");
    const ConnectionSpec* spec = again.Find(id);
    Check(spec && spec->duckdbLibrary == "/opt/duckdb/libduckdb.so" && spec->duckdbFiles, "its library and its flag are kept");
    if (!spec) return;
    Check(spec->IsDuckdb() && spec->IsLocalFile() && spec->IsFileEngine() && !spec->IsSqlite(), "a DuckDB file");
    Check(EngineOf(*spec) == SqlEngine::DuckDb, "its engine");
    Check(Has(Describe(*spec), "sales.duckdb"), "described by its file: " + Describe(*spec));
    ConnectionSpec relay;
    relay.driver = "relay";
    relay.relayEngine = "duckdb";
    Check(relay.IsDuckdb() && !relay.IsLocalFile() && EngineOf(relay) == SqlEngine::DuckDb, "one behind a relay");
}

void TestTokens() {
    Section("Lists in SQL");
    std::vector<SqlToken> tokens;
    std::string error;
    Check(TokenizeSql("SELECT ['a]', 'b'], [ 'c' ]", tokens, error), "a list of strings reads: " + error);
    size_t strings = 0;
    for (const auto& token : tokens) strings += token.kind == SqlToken::Kind::String;
    Check(strings == 3, "three strings in it");
    Check(TokenizeSql("SELECT [my col] FROM t", tokens, error) && tokens.size() == 4 &&
              tokens[1].kind == SqlToken::Kind::QuotedName,
          "a name in brackets is one still");
    Check(StatementSpans(SqlEngine::DuckDb, "SELECT ['a;]']; SELECT 2;").size() == 2, "two statements around it");
}

void TestValues() {
    Section("Literals and kinds");
    const double infinity = std::numeric_limits<double>::infinity();
    Check(SqlLiteral(UltraDbValue(std::vector<uint8_t>{0, 255}), SqlEngine::DuckDb) == "from_hex('00FF')" ||
              SqlLiteral(UltraDbValue(std::vector<uint8_t>{0, 255}), SqlEngine::DuckDb) == "from_hex('00ff')",
          "a blob");
    Check(SqlLiteral(UltraDbValue(infinity), SqlEngine::DuckDb) == "'Infinity'::DOUBLE", "infinity");
    Check(SqlLiteral(UltraDbValue(-infinity), SqlEngine::DuckDb) == "'-Infinity'::DOUBLE", "minus infinity");
    Check(SqlLiteral(UltraDbValue(std::nan("")), SqlEngine::DuckDb) == "'NaN'::DOUBLE", "not a number");
    Check(SqlLiteral(UltraDbValue(infinity), SqlEngine::Sqlite) == "NULL", "SQLite's stays NULL");
    for (const char* type : {"INTEGER[]", "INTEGER[3]", "STRUCT(a INTEGER, b DATE)", "MAP(INTEGER, VARCHAR)",
                             "UNION(i INTEGER, s VARCHAR)", "ENUM('point', 'int')", "INTERVAL", "point"})
        Check(KindOfColumn(Typed(type)) == ValueKind::Any, std::string(type) + " takes any text");
    Check(KindOfColumn(Typed("INTEGER", UltraDbType::Int)) == ValueKind::Integer, "INTEGER takes whole numbers");
    Check(KindOfColumn(Typed("HUGEINT")) == ValueKind::Integer, "HUGEINT, though it comes back as text");
    Check(KindOfColumn(Typed("TIMESTAMP WITH TIME ZONE")) == ValueKind::Timestamp, "a timestamp");
}

void TestDefinitions() {
    Section("Definitions rewritten");
    std::string out, error;
    UltraDbForeignKeySchema key;
    key.columns = {"pid"};
    key.refTable = "p";
    key.refColumns = {"id"};
    Check(WithForeignKeys("CREATE TABLE \"S 1\".c(id INTEGER PRIMARY KEY, n DECIMAL(9,2) DEFAULT(1), pid INTEGER, "
                          "FOREIGN KEY (pid) REFERENCES S 1.p(id));", "S 1", {key}, out, error),
          "one with a broken foreign key: " + error);
    Check(out == "CREATE TABLE \"S 1\".c(id INTEGER PRIMARY KEY, n DECIMAL(9,2) DEFAULT(1), pid INTEGER, "
                 "FOREIGN KEY (\"pid\") REFERENCES \"S 1\".\"p\"(\"id\"))", "made whole: " + out);
    Check(WithForeignKeys("CREATE TABLE t(id INTEGER PRIMARY KEY, pid INTEGER, );", "main", {key}, out, error) &&
              out == "CREATE TABLE t(id INTEGER PRIMARY KEY, pid INTEGER, FOREIGN KEY (\"pid\") REFERENCES \"p\"(\"id\"))",
          "one DuckDB left out: " + out);
    Check(!WithForeignKeys("CREATE VIEW v AS SELECT 1", "main", {}, out, error), "a view is none");
    Check(RenameCreateTable("CREATE TABLE \"S 1\".c(id INTEGER)", "\"main\".\"d\"", out, error) &&
              out == "CREATE TABLE \"main\".\"d\"(id INTEGER)", "renamed: " + out);
    Check(DuckdbIndexOn("CREATE UNIQUE INDEX \"i x\" ON \"S 1\".c(a, \"b c\", (lower(a)));", "\"j\"", "\"main\".\"d\"",
                        {{"a", "z z"}}, out, error) &&
              out == "CREATE UNIQUE INDEX \"j\" ON \"main\".\"d\" (\"z z\", \"b c\", (lower(\"z z\")))",
          "an index with its columns' new names: " + out);
    Check(DrawsFrom("nextval('\"main\".\"t_id_seq\"')", "t_id_seq") && DrawsFrom("nextval('t_id_seq')", "T_ID_SEQ") &&
              !DrawsFrom("nextval('other')", "t_id_seq"),
          "the sequence a default draws from");
    DuckdbMacro one, two;
    one.name = two.name = "f";
    one.parameters = {"\"a\" INTEGER"};
    one.body = "a";
    two.parameters = {"\"a\"", "\"b\""};
    two.body = "(a + b)";
    Check(DuckdbMacroSql("main", {one, two}) ==
              "CREATE OR REPLACE FUNCTION \"main\".\"f\"(\"a\" INTEGER) AS a,\n   (\"a\", \"b\") AS (a + b)",
          "a macro of two parameter lists: " + DuckdbMacroSql("main", {one, two}));
}

void TestRefusals() {
    Section("What DuckDB's keys refuse");
    UltraDbTableSchema table;
    table.schema = "main";
    table.name = "orders";
    for (const char* name : {"id", "code", "customer", "note"}) {
        UltraDbColumnSchema column = Typed("INTEGER", UltraDbType::Int);
        column.name = name;
        table.columns.push_back(column);
    }
    table.primaryKey = {"id"};
    UltraDbIndexSchema unique, own;
    unique.name = "orders_code_key";
    unique.columns = {"code"};
    unique.unique = true;
    own.name = "orders_note";
    own.columns = {"note"};
    table.indexes = {unique, own};
    UltraDbForeignKeySchema key;
    key.columns = {"customer"};
    key.refTable = "customers";
    key.refColumns = {"id"};
    table.foreignKeys = {key};
    SqliteTableSource source;
    source.indexes = {{"orders_note", "CREATE INDEX orders_note ON orders(note)"}};
    source.refersToTables = true;

    std::string error;
    StructureEdit edit(table, SqlEngine::DuckDb, source);
    Check(!edit.DropColumn(0, error) && Has(error, "primary key"), "the key's column stays: " + error);
    Check(!edit.DropColumn(1, error) && Has(error, "UNIQUE"), "a UNIQUE column stays: " + error);
    Check(!edit.DropColumn(2, error) && Has(error, "customers"), "a foreign key's column stays: " + error);
    Check(!edit.DropColumn(3, error) && Has(error, "orders_note"), "an indexed column waits for its index: " + error);
    Check(!edit.DropIndex("orders_code_key", error) && Has(error, "UNIQUE"), "a constraint's index stays: " + error);
    ColumnDraft draft = edit.Columns()[1];
    draft.type = "BIGINT";
    Check(!edit.UpdateColumn(1, draft, error) && Has(error, "code"), "a key's type stays: " + error);
    draft = edit.Columns()[2];
    draft.name = "buyer";
    Check(!edit.UpdateColumn(2, draft, error) && Has(error, "customer"), "a foreign key's name stays: " + error);
    draft = edit.Columns()[1];
    draft.name = "number";
    Check(edit.UpdateColumn(1, draft, error), "a UNIQUE column is renamed: " + error);
    Check(!edit.RenameTable("orders2", error), "a table with a foreign key keeps its name");
    ColumnDraft untyped;
    untyped.name = "x";
    Check(!edit.AddColumn(untyped, error) && Has(error, "type"), "a column needs a type: " + error);
    Check(edit.DropIndex("orders_note", error) && edit.DropColumn(3, error), "the index first, then its column: " + error);
    Check(edit.RemakesIndexes(), "the indexes stand in the way");

    source.referencedBy = {"lines"};
    source.refersToTables = false;
    StructureEdit parent(table, SqlEngine::DuckDb, source);
    draft = parent.Columns()[3];
    draft.type = "BIGINT";
    Check(!parent.UpdateColumn(3, draft, error) && Has(error, "lines"), "a table referred to is not changed: " + error);
    Check(!parent.RenameTable("o", error) && Has(error, "lines"), "nor renamed: " + error);
    ColumnDraft added;
    added.name = "x";
    added.type = "INTEGER";
    Check(parent.AddColumn(added, error), "but has a new column: " + error);
    Check(!parent.RemakesIndexes(), "which its indexes let through");
    added.name = "y";
    added.notNull = true;
    added.hasDefault = true;
    added.defaultExpression = "0";
    Check(!parent.AddColumn(added, error) && Has(error, "lines"), "unless it is NOT NULL: " + error);
}

void TestPlansWithoutLibrary() {
    Section("Plans and views");
    OperationPlan plan;
    std::string error;
    Check(ServerViews(SqlEngine::DuckDb) == std::vector<ServerView>{ServerView::FileInfo, ServerView::Settings},
          "the file and its settings");
    Check(MaintenanceTasks(SqlEngine::DuckDb, true) == std::vector<Maintenance>{Maintenance::Analyze}, "a table is analyzed");
    Check(MaintenanceTasks(SqlEngine::DuckDb, false) ==
              std::vector<Maintenance>{Maintenance::Analyze, Maintenance::Checkpoint}, "the file is written through");
    Check(EmptyTablePlan(SqlEngine::DuckDb, "main", "t", true).statements ==
              std::vector<std::string>{"TRUNCATE TABLE \"main\".\"t\""}, "TRUNCATE, its sequence left alone");
    Check(RenameObjectPlan(SqlEngine::DuckDb, "main", "v", UltraDbObjectKind::View, "w", plan, error) &&
              plan.statements == std::vector<std::string>{"ALTER VIEW \"main\".\"v\" RENAME TO \"w\""}, "a view renamed");
    CompletionCatalog catalog;
    catalog.defaultSchema = "main";
    const std::string typed = "SELECT * FROM t QUAL";
    const std::vector<std::string> words = CompletionsAt(SqlEngine::DuckDb, typed, typed.size(), catalog);
    Check(std::find(words.begin(), words.end(), "QUALIFY") != words.end(), "QUALIFY is one of its words");
}

// ===== With the library =====

void TestSource(const std::string& c) {
    Section("A table's definition, made whole");
    Check(Run(c, {"CREATE SCHEMA \"S 1\"",
                  "CREATE TABLE \"S 1\".p(id INTEGER PRIMARY KEY)",
                  "CREATE TABLE \"S 1\".c(id INTEGER PRIMARY KEY, pid INTEGER, up INTEGER, "
                  "FOREIGN KEY (pid) REFERENCES \"S 1\".p(id), FOREIGN KEY (up) REFERENCES \"S 1\".c(id))",
                  "CREATE INDEX \"i 1\" ON \"S 1\".c(pid)"}), "two tables in a schema that needs its quotes");
    const Read child = ReadTable(c, "S 1", "c"), parent = ReadTable(c, "S 1", "p");
    Check(child.source.refersToTables && !parent.source.refersToTables, "one refers, one does not");
    Check(parent.source.referencedBy == std::vector<std::string>{"c"} && child.source.referencedBy.empty(),
          "who refers to it - itself does not count");
    Check(child.source.indexes.size() == 1 && child.source.indexes[0].first == "i 1", "its own index");
    std::string copy, error;
    Check(RenameCreateTable(child.source.createSql, "\"S 1\".\"c2\"", copy, error) && Run(c, {copy}),
          "its CREATE TABLE runs: " + child.source.createSql);
    Check(ReadTable(c, "S 1", "c2").table.foreignKeys.size() == 2, "with both foreign keys");
}

void TestStructure(const std::string& c) {
    Section("Structure: a table with indexes");
    Check(Run(c, {"CREATE TABLE t(id INTEGER PRIMARY KEY, a INTEGER, b VARCHAR, c INTEGER, d DATE)",
                  "INSERT INTO t SELECT i, i, 'b' || i, i * 2, DATE '2024-01-01' FROM range(3000) r(i)",
                  "CREATE INDEX t_c ON t(c)", "CREATE UNIQUE INDEX t_b ON t(b)", "CREATE INDEX t_d ON t(d)"}),
          "3,000 rows, three indexes");
    Read read = ReadTable(c, "main", "t");
    std::string error;
    {
        StructureEdit edit(read.table, SqlEngine::DuckDb, read.source);
        ColumnDraft a = edit.Columns()[ColumnAt(edit, "a")];
        a.type = "VARCHAR";
        a.notNull = true;
        Check(edit.UpdateColumn(ColumnAt(edit, "a"), a, error), "another type: " + error);
        ColumnDraft b = edit.Columns()[ColumnAt(edit, "b")];
        b.name = "b 2";
        b.hasDefault = true;
        b.defaultExpression = "'x'";
        Check(edit.UpdateColumn(ColumnAt(edit, "b"), b, error), "another name and a default: " + error);
        Check(edit.DropIndex("t_d", error) && edit.DropColumn(ColumnAt(edit, "d"), error), "an index and its column go: " + error);
        // Its default is computed: DuckDB fills it in, and 1.5 then lets
        // nothing else change the table.
        ColumnDraft made;
        made.name = "made";
        made.type = "TIMESTAMP";
        made.hasDefault = true;
        made.defaultExpression = "now()";
        Check(edit.AddColumn(made, error), "a column with a computed default: " + error);
        ColumnDraft e;
        e.name = "e";
        e.type = "INTEGER";
        e.notNull = true;
        e.hasDefault = true;
        e.defaultExpression = "7";
        Check(edit.AddColumn(e, error), "a NOT NULL column: " + error);
        IndexDraft index;
        index.name = "t_e";
        index.columns = {"e", "b 2"};
        Check(edit.AddIndex(index, error), "an index on it and a renamed one: " + error);
        Check(edit.RenameTable("t 2", error), "another table name: " + error);
        UltraDbResult result;
        const std::string text = Apply(c, edit, read.source, result);
        Check(result.success, "applied: " + result.message);
        Check(Has(text, "DROP INDEX") && text.find("DROP INDEX") < text.find("BEGIN") && !Has(text, "IF NOT EXISTS"),
              "the preview drops the indexes first, and does not show what is only for a failure:\n" + text);
    }
    read = ReadTable(c, "main", "t 2");
    if (read.table.columns.size() != 6) return Check(false, "six columns");
    Check(read.table.columns[1].declaredType == "VARCHAR" && !read.table.columns[1].nullable &&
              read.table.columns[2].name == "b 2" && read.table.columns[4].name == "e" && !read.table.columns[4].nullable,
          "the columns are as asked");
    Check(read.source.indexes.size() == 3, "t_b and t_c are back and t_e is new, t_d is gone");
    Check(Count(c, "SELECT count(*) FROM \"t 2\" WHERE a = id::VARCHAR AND e = 7 AND made IS NOT NULL") == 3000, "every row kept");
    Check(!UltraDb_Exec(c, "INSERT INTO \"t 2\" VALUES (9000, 'x', 'b5', 1, 1, NULL)", {}).success, "t_b is unique still");

    Section("Structure: a change that fails");
    {
        StructureEdit edit(read.table, SqlEngine::DuckDb, read.source);
        ColumnDraft b = edit.Columns()[ColumnAt(edit, "b 2")];
        b.type = "INTEGER";                     // 'b0' is no number
        Check(edit.UpdateColumn(ColumnAt(edit, "b 2"), b, error), "a type the values do not have: " + error);
        UltraDbResult result;
        Apply(c, edit, read.source, result);
        Check(!result.success && !Has(result.message, "could not be made again"), "refused: " + result.message);
    }
    const Read after = ReadTable(c, "main", "t 2");
    Check(after.source.indexes.size() == 3, "its indexes are back");
    Check(after.source.SameDefinition(read.source), "and the window finds the table as it read it");
    Check(Rows(c, "SELECT index_name FROM duckdb_indexes() WHERE table_name = 't 2' AND is_unique").Size() == 1,
          "the unique one unique");
    Check(after.table.columns[2].declaredType == "VARCHAR" && Count(c, "SELECT count(*) FROM \"t 2\"") == 3000,
          "and the table as it was");
}

void TestStructureParent(const std::string& c) {
    Section("Structure: a table others refer to");
    Check(Run(c, {"CREATE TABLE par(id INTEGER PRIMARY KEY, n VARCHAR)", "CREATE INDEX par_n ON par(n)",
                  "CREATE TABLE chi(id INTEGER PRIMARY KEY, pid INTEGER REFERENCES par(id))",
                  "INSERT INTO par VALUES (1, 'a')", "INSERT INTO chi VALUES (1, 1)"}), "two tables");
    const Read read = ReadTable(c, "main", "par");
    StructureEdit edit(read.table, SqlEngine::DuckDb, read.source);
    ColumnDraft x;
    x.name = "x";
    x.type = "DECIMAL(6,2)";
    x.hasDefault = true;
    x.defaultExpression = "1.5";
    std::string error;
    Check(edit.AddColumn(x, error), "a new column: " + error);
    UltraDbResult result;
    const std::string text = Apply(c, edit, read.source, result);
    Check(result.success && !Has(text, "DROP INDEX"), "added with its index in place: " + result.message);
    Check(One(c, "SELECT x::VARCHAR FROM par") == "1.50", "the row has the default");
    Check(Run(c, {"INSERT INTO chi VALUES (2, 1)", "DELETE FROM chi", "DELETE FROM par"}), "the key works still");
}

bool RunOperation(const std::string& c, const OperationPlan& plan, std::string& message) {
    size_t failed = 0;
    UltraDbResultSet rows;
    const UltraDbResult result = RunPlan(c, plan, &rows, failed);
    message = result.message;
    return result.success;
}

void TestOperations(const std::string& c) {
    Section("Operations");
    std::vector<NewColumn> columns(3);
    columns[0].name = "id";
    columns[0].type = "INTEGER";
    columns[0].primaryKey = columns[0].autoIncrement = true;
    columns[1].name = "the name";
    columns[1].type = "VARCHAR";
    columns[1].notNull = true;
    columns[2].name = "made at";
    columns[2].type = "TIMESTAMP";
    columns[2].hasDefault = true;
    columns[2].defaultExpression = "CURRENT_TIMESTAMP";
    OperationPlan plan;
    std::string error;
    Check(CreateTablePlan(SqlEngine::DuckDb, "main", "peo'ple", columns, plan, error), "a table planned: " + error);
    Check(RunOperation(c, plan, error), "and created: " + error + "\n" + PlanText(plan));
    Check(Run(c, {"INSERT INTO \"peo'ple\"(\"the name\") VALUES ('a'), ('b')",
                  "CREATE INDEX \"people n\" ON \"peo'ple\"(\"the name\")"}) &&
              Count(c, "SELECT max(id) FROM \"peo'ple\"") == 2, "its rows are numbered");
    Read read = ReadTable(c, "main", "peo'ple");
    Check(read.table.columns[0].autoIncrement, "and it says so");

    Check(CopyTablePlan(SqlEngine::DuckDb, read.table, read.source, "copy", true, plan, error), "a copy planned: " + error);
    Check(plan.notes.size() == 1 && RunOperation(c, plan, error), "and made, with a word on its sequence: " + error);
    const Read copy = ReadTable(c, "main", "copy");
    Check(copy.source.indexes.size() == 1 && copy.table.primaryKey == std::vector<std::string>{"id"} &&
              Count(c, "SELECT count(*) FROM copy") == 2, "its key, index and rows");

    Check(RenameObjectPlan(SqlEngine::DuckDb, "main", "copy", UltraDbObjectKind::Table, "copy 2", plan, error, copy.source),
          "a rename planned: " + error);
    Check(plan.before.size() == 1 && Has(PlanText(plan), "DROP INDEX"), "its index goes first");
    Check(RunOperation(c, plan, error), "and done: " + error);
    Check(ReadTable(c, "main", "copy 2").source.indexes.size() == 1, "its index is back");
    // To a name that is taken: refused, and the index put back.
    const Read renamed = ReadTable(c, "main", "copy 2");
    Check(RenameObjectPlan(SqlEngine::DuckDb, "main", "copy 2", UltraDbObjectKind::Table, "peo'ple", plan, error, renamed.source) &&
              !RunOperation(c, plan, error), "a taken name is refused");
    Check(ReadTable(c, "main", "copy 2").source.indexes.size() == 1, "and the index is there");
    Check(!RenameObjectPlan(SqlEngine::DuckDb, "S 1", "c", UltraDbObjectKind::Table, "x", plan, error,
                            ReadTable(c, "S 1", "c").source) && !error.empty(), "one with a foreign key is not renamed: " + error);

    Check(RunOperation(c, EmptyTablePlan(SqlEngine::DuckDb, "main", "copy 2", false), error) &&
              Count(c, "SELECT count(*) FROM \"copy 2\"") == 0, "emptied: " + error);
    Check(RunOperation(c, DropObjectPlan(SqlEngine::DuckDb, "main", "copy 2", UltraDbObjectKind::Table), error), "dropped: " + error);
    Check(Run(c, {"CREATE VIEW people_v AS SELECT id FROM \"peo'ple\""}) &&
              RenameObjectPlan(SqlEngine::DuckDb, "main", "people_v", UltraDbObjectKind::View, "people w", plan, error) &&
              RunOperation(c, plan, error), "a view renamed: " + error);
    Check(RunOperation(c, DropObjectPlan(SqlEngine::DuckDb, "main", "people w", UltraDbObjectKind::View), error), "and dropped: " + error);
    for (const Maintenance task : MaintenanceTasks(SqlEngine::DuckDb, false))
        Check(RunOperation(c, MaintenancePlan(SqlEngine::DuckDb, task, "main", ""), error), MaintenanceText(task) + ": " + error);
    Check(RunOperation(c, MaintenancePlan(SqlEngine::DuckDb, Maintenance::Analyze, "main", "peo'ple"), error), "a table analyzed: " + error);
}

void TestRoutines(const std::string& c) {
    Section("Macros");
    Check(Run(c, {"CREATE MACRO twice(a, b) AS a * 2 + b", "CREATE MACRO nothing() AS 42",
                  "CREATE FUNCTION several(a) AS a, (a, b) AS a + b",
                  "CREATE MACRO some_rows(n) AS TABLE SELECT * FROM range(n)"}), "four of them");
    std::vector<RoutineInfo> routines;
    const UltraDbResult listed = ListRoutines(c, SqlEngine::DuckDb, "main", routines);
    Check(listed.success, "listed: " + listed.message);
    auto find = [&](const std::string& name) -> const RoutineInfo* {
        for (const auto& routine : routines)
            if (routine.name == name) return &routine;
        return nullptr;
    };
    const RoutineInfo *twice = find("twice"), *several = find("several"), *rows = find("some_rows"), *nothing = find("nothing");
    Check(twice && several && rows && nothing, "each once");
    if (!twice || !several || !rows || !nothing) return;
    Check(twice->arguments == "a, b", "with its parameters: " + twice->arguments);
    Check(Has(several->arguments, ";"), "two lists of them: " + several->arguments);
    std::string message;
    for (const RoutineInfo* routine : {twice, several, rows, nothing}) {
        Check(RunOperation(c, DropRoutinePlan(SqlEngine::DuckDb, *routine), message), routine->name + " dropped: " + message);
        Check(Run(c, {EditableDefinition(SqlEngine::DuckDb, *routine)}), routine->name + " made again: " + routine->definition);
    }
    Check(One(c, "SELECT twice(4, 1) || ',' || several(1) || ',' || several(1, 2) || ',' || nothing()") == "9,1,3,42" &&
              Count(c, "SELECT count(*) FROM some_rows(5)") == 5, "and each does what it did");
    Check(Run(c, {RoutineTemplate(SqlEngine::DuckDb, RoutineInfo::Kind::Function, "main", "")}) &&
              Count(c, "SELECT function_name(4)") == 8, "the template runs as it is");
    // A parameter with a type: not in a file older versions still read.
    const std::string memory = DuckdbFile("dbadmin-duck-memory", ":memory:");
    std::vector<DuckdbMacro> typed;
    if (UltraDb_Exec(memory, "CREATE MACRO typed(a INTEGER, b, c VARCHAR) AS a + b", {}).success)
        Check(ListDuckdbMacros(memory, "main", typed).success && typed.size() == 1 &&
                  typed[0].parameters == std::vector<std::string>{"\"a\" INTEGER", "\"b\"", "\"c\" VARCHAR"} &&
                  Run(memory, {DuckdbMacroSql("main", typed)}), "a macro with a type here and there");
    UltraDb_CloseConnection(memory);
    // Triggers came with DuckDB 2.0.
    if (UltraDb_DuckdbVersion().rfind("v1.", 0) == 0 || UltraDb_DuckdbVersion().rfind("1.", 0) == 0) return;
    Check(Run(c, {"CREATE TABLE trig(a INTEGER)", "CREATE TABLE log_table(a INTEGER)",
                  RoutineTemplate(SqlEngine::DuckDb, RoutineInfo::Kind::Trigger, "main", "trig"),
                  "INSERT INTO trig VALUES (1), (2)"}) && Count(c, "SELECT count(*) FROM log_table") == 2,
          "a trigger from its template");
    Check(ListRoutines(c, SqlEngine::DuckDb, "main", routines).success, "listed again");
    const RoutineInfo* trigger = find("trigger_name");
    Check(trigger && trigger->kind == RoutineInfo::Kind::Trigger && trigger->table == "trig", "the trigger among them");
    if (trigger) {
        Check(Run(c, {EditableDefinition(SqlEngine::DuckDb, *trigger)}), "replaced: " + EditableDefinition(SqlEngine::DuckDb, *trigger));
        Check(RunOperation(c, DropRoutinePlan(SqlEngine::DuckDb, *trigger), message), "dropped: " + message);
    }
}

// A schema of what a dump has to write: read back into an empty file it has
// to be the same.
const std::vector<std::string> kDumped = {
    "CREATE SCHEMA \"My Schema\"",
    "SET schema = 'My Schema'",
    "CREATE TYPE mood AS ENUM ('ok', 'it''s; bad', 'x]')",
    "CREATE SEQUENCE z_seq START 5",
    // By name the child comes before its parent.
    "CREATE TABLE parents(id INTEGER PRIMARY KEY, code VARCHAR(9) UNIQUE, m mood)",
    "CREATE TABLE children(id BIGINT PRIMARY KEY DEFAULT nextval('\"My Schema\".z_seq'), pid INTEGER, up BIGINT, "
    "\"a \"\"name\" VARCHAR DEFAULT 'it''s', n DECIMAL(12,3) CHECK (n > 0), "
    "twice BIGINT GENERATED ALWAYS AS (id * 2) VIRTUAL, "
    "FOREIGN KEY (pid) REFERENCES \"My Schema\".parents(id), FOREIGN KEY (up) REFERENCES \"My Schema\".children(id))",
    "CREATE TABLE \"values\"(b BLOB, d DOUBLE, l VARCHAR[], s STRUCT(a INTEGER, b VARCHAR), t TIMESTAMP, u UUID, "
    "i INTERVAL, h HUGEINT, ok BOOLEAN, dt DATE, mp MAP(VARCHAR, INTEGER), un UNION(num INTEGER, str VARCHAR))",
    "INSERT INTO parents VALUES (1, 'a', 'ok'), (2, 'b''c', 'it''s; bad')",
    "INSERT INTO children(id, pid, n) VALUES (30, 1, 1.5)",
    "INSERT INTO children(id, pid, up, n) VALUES (20, 2, 30, 2)",
    "INSERT INTO children(id, pid, up, n) VALUES (10, 2, 20, 3)",
    "INSERT INTO \"values\" VALUES ('\\x00\\xFF'::BLOB, 'inf', ['a, b', 'it''s', NULL], {'a': 1, 'b': 'x; y'}, "
    "'2024-02-29 12:34:56.789', '550e8400-e29b-41d4-a716-446655440000', INTERVAL 3 MONTH, "
    "170141183460469231731687303715884105727, true, '2024-01-31', MAP {'k': 1}, 5), "
    "(''::BLOB, 'nan', [], NULL, NULL, NULL, NULL, -1, false, NULL, NULL, NULL), "
    "(NULL, 0.1, NULL, NULL, 'infinity', NULL, NULL, NULL, NULL, NULL, NULL, 'five')",
    "INSERT INTO \"values\"(h) SELECT i FROM range(1200) r(i)",
    "CREATE UNIQUE INDEX \"i 1\" ON children(\"a \"\"name\", (abs(id)))",
    "CREATE MACRO plus_one(x) AS x + 1",
    "CREATE MACRO a_plus_two(x) AS \"My Schema\".plus_one(\"My Schema\".plus_one(x))",
    "CREATE VIEW z_view AS SELECT id, \"My Schema\".a_plus_two(id) AS n FROM \"My Schema\".parents",
    "CREATE VIEW a_view AS SELECT count(*) AS n FROM \"My Schema\".z_view",
    "COMMENT ON TABLE parents IS 'who''s who'",
    "COMMENT ON COLUMN parents.code IS 'a code'",
    "COMMENT ON VIEW a_view IS 'counted'",
    "SET schema = 'main'",
};

// Everything the catalog says of the schema, and every row.
std::string SchemaText(const std::string& c) {
    std::string text;
    auto add = [&](const std::string& sql) {
        for (const auto& row : Rows(c, sql)) {
            for (size_t i = 0; i < row.Size(); ++i) text += (i ? "|" : "") + (row[i].IsNull() ? "~" : row[i].AsString());
            text += "\n";
        }
    };
    const std::string mine = " WHERE database_name = current_database() AND schema_name = 'My Schema'";
    add("SELECT table_name, column_name, data_type, is_nullable, column_default, comment FROM duckdb_columns()" + mine +
        " AND table_name <> 'z_view' AND table_name <> 'a_view' ORDER BY table_name, column_index");
    add("SELECT table_name, comment FROM duckdb_tables()" + mine + " ORDER BY 1");
    add("SELECT table_name, constraint_type, constraint_column_names::VARCHAR FROM duckdb_constraints()" + mine + " ORDER BY ALL");
    add("SELECT index_name, is_unique, sql FROM duckdb_indexes()" + mine + " ORDER BY 1");
    add("SELECT view_name, comment FROM duckdb_views()" + mine + " ORDER BY 1");
    add("SELECT sequence_name FROM duckdb_sequences()" + mine + " ORDER BY 1");
    add("SELECT type_name, labels::VARCHAR FROM duckdb_types()" + mine + " AND type_name = 'mood'");
    add("SELECT function_name, macro_definition FROM duckdb_functions()" + mine + " ORDER BY 1");
    add("SELECT * FROM \"My Schema\".parents ORDER BY id");
    add("SELECT * FROM \"My Schema\".children ORDER BY id");
    add("SELECT * EXCLUDE un, un::VARCHAR FROM \"My Schema\".\"values\" ORDER BY ALL");
    add("SELECT * FROM \"My Schema\".a_view");
    return text;
}

void TestDump(const TempDir& dir) {
    Section("Dump, and read back");
    const std::string from = DuckdbFile("dbadmin-duck-dump", dir.File("dump.duckdb"));
    Check(Run(from, kDumped), "a schema with something of everything");
    const std::string before = SchemaText(from);
    for (const bool dropFirst : {false, true}) {
        DumpOptions options;
        options.dropFirst = dropFirst;
        const std::string file = dir.File(dropFirst ? "again.sql" : "dump.sql");
        size_t tables = 0, rows = 0;
        const UltraDbResult dumped = DumpSchema(from, SqlEngine::DuckDb, "My Schema", file, options, tables, rows);
        Check(dumped.success && tables == 3 && rows == 1208, "written: " + dumped.message + " " + std::to_string(rows));
        const std::string script = ReadFile(file);
        // Over what it was made from, or into an empty file.
        const std::string to = dropFirst ? from : DuckdbFile("dbadmin-duck-back", dir.File("back.duckdb"));
        UltraDbResult loaded = UltraDbResult::Ok();
        for (const StatementSpan& span : StatementSpans(SqlEngine::DuckDb, script)) {
            loaded = UltraDb_Exec(to, script.substr(span.begin, span.end - span.begin), {});
            if (!loaded) {
                std::printf("    (failed: %s)\n", script.substr(span.begin, std::min<size_t>(span.end - span.begin, 400)).c_str());
                break;
            }
        }
        Check(loaded.success, "read back: " + loaded.message);
        const std::string after = SchemaText(to);
        Check(after == before, "and nothing has changed");
        if (after != before) std::printf("--- before\n%.6000s\n--- after\n%.6000s\n", before.c_str(), after.c_str());
        Check(Count(to, "SELECT nextval('\"My Schema\".z_seq')") >= 5, "the sequence goes on");
        UltraDbResultSet state;
        const UltraDbResult shown = ReadSequence(to, SqlEngine::DuckDb, "My Schema", "z_seq", state);
        Check(shown.success && state.Size() == 1 && state.Row(0)["start_value"].AsInt64() == 5 &&
                  state.Row(0)["last_value"].AsInt64() >= 5, "its state, a row: " + shown.message);
        Check(!ReadSequence(to, SqlEngine::DuckDb, "main", "z_seq", state).success, "and none of another schema's");
        if (!loaded) UltraDb_Exec(to, "ROLLBACK", {});
    }
    UltraDb_CloseConnection("dbadmin-duck-back");
    UltraDb_CloseConnection(from);
}

void TestExport(const std::string& c, const TempDir& dir) {
    Section("One table as SQL");
    const Read read = ReadTable(c, "main", "peo'ple");
    std::string preamble, query;
    const UltraDbResult made = DuckdbPreamble(c, read.table, preamble);
    Check(made.success && Has(preamble, "CREATE SEQUENCE IF NOT EXISTS") && Has(preamble, "CREATE INDEX"),
          "its sequence, table and index: " + made.message + preamble);
    ExportOptions options;
    options.format = ExportFormat::Sql;
    options.engine = SqlEngine::DuckDb;
    options.table = QualifiedName(SqlEngine::DuckDb, "main", "peo'ple");
    options.preamble = preamble;
    size_t written = 0;
    const std::string file = dir.File("people.sql");
    Check(TableQuery(c, read.table, query).success && ExportQuery(c, query, file, options, written).success && written == 2, "two rows");
    const std::string to = DuckdbFile("dbadmin-duck-one", dir.File("one.duckdb")), script = ReadFile(file);
    bool ok = true;
    for (const StatementSpan& span : StatementSpans(SqlEngine::DuckDb, script))
        ok = ok && Run(to, {script.substr(span.begin, span.end - span.begin)});
    Check(ok && Count(to, "SELECT count(*) FROM \"peo'ple\"") == 2, "read back");
    Check(Run(to, {"INSERT INTO \"peo'ple\"(\"the name\") VALUES ('c')"}) && Count(to, "SELECT max(id) FROM \"peo'ple\"") == 3,
          "and the numbers go on");
    UltraDb_CloseConnection(to);
}

void TestRowsOfATable(const std::string& c, const TempDir& dir) {
    Section("Rows: pages, edits, search");
    Check(Run(c, {"CREATE TABLE r(id INTEGER PRIMARY KEY, name VARCHAR, l INTEGER[], b BLOB, made TIMESTAMP, ok BOOLEAN)",
                  "INSERT INTO r SELECT i, 'Name ' || i, [i, 1], NULL, '2024-01-01', i % 2 = 0 FROM range(500) x(i)"}), "500 rows");
    const Read read = ReadTable(c, "main", "r");
    TablePager pager(c, read.table, 200, SqlEngine::DuckDb);
    UltraDbResultSet page;
    std::string error;
    int64_t count = 0;
    Check(pager.SetFilter({"name", FilterOp::Contains, "NAME 4"}, error) && pager.CountRows(count).success && count == 111,
          "a filter in any case: " + std::to_string(count));
    pager.SetSort("id", false);
    Check(pager.LoadPage(0, page).success && page.Size() == 111 && page.Row(0)["id"].AsInt64() == 499, "sorted downwards");
    if (page.Size() < 2) return;
    EditBuffer edits(read.table);
    Check(edits.UpdateRow(page.Row(0), {{"name", CellValue::Of("new")}, {"l", CellValue::Of("[7, 8]")},
                                        {"made", CellValue::FunctionValue("CURRENT_TIMESTAMP")},
                                        {"b", CellValue::BlobValue({0, 1, 255})}}, error), "a row changed: " + error);
    Check(edits.InsertRow({{"id", CellValue::Of("1000")}, {"ok", CellValue::Of("true")}}, error), "one added: " + error);
    Check(edits.DeleteRow(page.Row(1), error), "one deleted: " + error);
    size_t failed = 0;
    const UltraDbResult saved = edits.Commit(c, failed);
    Check(saved.success, "saved: " + saved.message);
    Check(One(c, "SELECT name || l::VARCHAR || octet_length(b) FROM r WHERE id = 499") == "new[7, 8]3" &&
              Count(c, "SELECT count(*) FROM r WHERE ok AND id = 1000") == 1 && Count(c, "SELECT count(*) FROM r") == 500, "as asked");
    std::vector<SearchHit> hits;
    Check(SearchTable(c, SqlEngine::DuckDb, read.table, "nAmE 12", SearchMode::Contains, hits).success && hits.size() == 1 &&
              hits[0].column == "name" && hits[0].rows == 11, "searched");
    for (const ValueKind kind : {ValueKind::Any, ValueKind::Timestamp, ValueKind::Date, ValueKind::Time, ValueKind::Uuid})
        for (const ValueFunction& function : ValueFunctions(SqlEngine::DuckDb, kind))
            Check(Rows(c, "SELECT " + function.sql).Size() == 1, function.sql + " runs");
    Check(Rows(c, ExplainSql(SqlEngine::DuckDb, "SELECT * FROM r")).Size() > 0, "a plan explained");

    Section("Compare with a copy");
    Check(Run(c, {"CREATE TABLE r2 AS FROM r", "ALTER TABLE r2 ADD PRIMARY KEY (id)", "DELETE FROM r2 WHERE id < 3",
                  "UPDATE r2 SET ok = false, l = [9] WHERE id = 10", "INSERT INTO r2(id) VALUES (5000)"}), "a table that differs");
    CompareSide left{c, SqlEngine::DuckDb, "main", "r"}, right{c, SqlEngine::DuckDb, "main", "r2"};
    CompareResult compared;
    const UltraDbResult result = CompareTables(left, right, CompareLimits(), compared);
    Check(result.success && compared.onlyLeft == 3 && compared.onlyRight == 1 && compared.changed == 1,
          "five differences: " + result.message);
    OperationPlan plan;
    Check(SyncPlan(right, compared, plan, error) && RunOperation(c, plan, error), "made the same: " + error);
    Check(CompareTables(left, right, CompareLimits(), compared).success && compared.Differences() == 0, "and they are");

    Section("Import");
    ImportGrid grid = GridFromCsv("id,name,l,made\n2000,\"a, b\",\"[1, 2]\",2024-05-06 07:08:09\n2001,,,\n", CSVImportOptions(), "csv");
    ImportMapping mapping = AutoMapping(read.table, grid, true);
    Check(CheckMapping(read.table, grid, mapping).empty(), "it fits: " + CheckMapping(read.table, grid, mapping));
    size_t imported = 0, failedRow = 0;
    const UltraDbResult in = ImportRows(c, read.table, grid, mapping, imported, failedRow);
    Check(in.success && imported == 2, "two rows: " + in.message);
    Check(One(c, "SELECT l::VARCHAR || name FROM r WHERE id = 2000") == "[1, 2]a, b", "a list among them");
    (void)dir;
}

void TestTheRest(const std::string& c, const std::string& file) {
    Section("Relations, the file, completion");
    std::vector<UltraDbTableSchema> tables;
    std::vector<std::string> failed;
    bool truncated = false;
    size_t outside = 0;
    Check(ReadSchemaTables(c, "S 1", 100, tables, truncated, failed).success && failed.empty() &&
              RelationLinks(tables, outside).size() == 4, "four foreign keys in S 1");
    UltraDbResultSet info;
    const UltraDbResult read = ReadServerView(c, SqlEngine::DuckDb, ServerView::FileInfo, "main", "", info);
    std::string text;
    for (const auto& row : info) text += row[0].AsString() + "=" + (row[1].IsNull() ? "" : row[1].AsString()) + "\n";
    Check(read.success && info.Size() >= 9 && Has(text, UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(file).filename())) &&
              Has(text, "enable_external_access=false"), "the file: " + read.message + text);
    Check(ReadServerView(c, SqlEngine::DuckDb, ServerView::Settings, "main", "MEMORY", info).success && info.Size() > 1 &&
              info.Size() < 40, "the settings about memory");
    CompletionCatalog catalog;
    const UltraDbResult loaded = LoadCompletionCatalog(c, SqlEngine::DuckDb, "main", catalog);
    Check(loaded.success && catalog.schemas.count("S 1") && catalog.schemas.count("main") &&
              !catalog.schemas.count("information_schema") && catalog.schemas["main"].count("r"),
          "the schemas and tables to complete: " + loaded.message);
    Check(UltraDb_ListSchemas(c, failed).success && failed.size() == 2, "two schemas in the tree");
}

void TestStore(const TempDir& dir) {
    Section("The app's sessions on one file");
    ConnectionStore store;
    store.OpenInMemory();
    ConnectionSpec spec;
    spec.name = "file";
    spec.driver = "duckdb";
    spec.database = dir.File("sessions.duckdb");
    std::string error;
    spec.id = store.Put(spec, "", false, error);
    const UltraDbResult registered = store.Register(spec);
    Check(registered.success, "registered: " + registered.message);
    Check(Run(RegisteredName(spec), {"CREATE TABLE t(a INTEGER)", "INSERT INTO t VALUES (1)"}) &&
              Count(BrowseName(spec), "SELECT a FROM t") == 1 && Count(ConsoleName(spec), "SELECT a FROM t") == 1,
          "each sees what the other wrote");
    const std::string csv = dir.File("in.csv");
    { std::ofstream out(UltraCanvas::PathFromUtf8(csv)); out << "a\n1\n2\n"; }
    const std::string readCsv = "SELECT count(*) FROM read_csv('" + csv + "')";
    UltraDbResultSet rows;
    UltraDbResult refused = UltraDb_Query(RegisteredName(spec), readCsv, {}, rows);
    Check(!refused.success && RefusedOtherFiles(refused.message), "SQL reads no other file: " + refused.message);
    refused = UltraDb_Query(RegisteredName(spec), "SELECT nothing FROM t", {}, rows);
    Check(!refused.success && !RefusedOtherFiles(refused.message), "another failure is another: " + refused.message);
    spec.duckdbFiles = true;
    Check(store.Register(spec).success && Count(RegisteredName(spec), readCsv) == 2 && Count(ConsoleName(spec), readCsv) == 2,
          "unless the connection lets it");
    ConnectionSpec memory;
    memory.name = "memory";
    memory.driver = "duckdb";
    memory.database = ":memory:";
    memory.id = store.Put(memory, "", false, error);
    Check(store.Register(memory).success && Run(RegisteredName(memory), {"CREATE TABLE m(a INTEGER)"}) &&
              Count(BrowseName(memory), "SELECT count(*) FROM m") == 0, "a database in memory is one for all its sessions");
    for (const std::string& id : {spec.id, memory.id}) Check(store.Remove(id, error), "closed: " + error);
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);   // what ran, should DuckDB end the program
    std::printf("UltraDBAdmin DuckDB tests\n\n");
    TestConnectionKept();
    TestTokens();
    TestValues();
    TestDefinitions();
    TestRefusals();
    TestPlansWithoutLibrary();
    const UltraDbResult library = UltraDb_LoadDuckdb();
    if (!library) {
        Check(std::getenv("ULTRADB_TEST_DUCKDB_REQUIRED") == nullptr, "DuckDB's library: " + library.message);
        std::printf("  [SKIP] no DuckDB library: %s\n", library.message.c_str());
    } else {
        std::printf("DuckDB %s\n", UltraDb_DuckdbVersion().c_str());
        TempDir dir;
        const std::string file = dir.File("test.duckdb");
        const std::string c = DuckdbFile("dbadmin-duck", file);
        TestSource(c);
        TestStructure(c);
        TestStructureParent(c);
        TestOperations(c);
        TestRoutines(c);
        TestDump(dir);
        TestExport(c, dir);
        TestRowsOfATable(c, dir);
        TestTheRest(c, file);
        TestStore(dir);
        UltraDb_CloseConnection(c);
    }
    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

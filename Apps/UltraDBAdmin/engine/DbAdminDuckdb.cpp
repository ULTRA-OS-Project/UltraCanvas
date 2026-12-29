// Apps/UltraDBAdmin/engine/DbAdminDuckdb.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminDuckdb.h"

#include "DbAdminExport.h"       // QuotedName
#include "DbAdminFormat.h"       // HumanSize
#include "DbAdminOperations.h"   // QualifiedName

#include <UltraLocalisation/UltraLocalisation.h>

#include <algorithm>

namespace UltraDBAdmin {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

constexpr SqlEngine kEngine = SqlEngine::DuckDb;

// Joins what one query column carries of a list: no name holds it.
constexpr char kUnit = '\x1f';

std::string SchemaOf(const std::string& schema) { return schema.empty() ? std::string("main") : schema; }

std::string Text(const UltraDbRow& row, const char* column) {
    return row[column].IsNull() ? std::string() : row[column].AsString();
}

bool IsPunct(const SqlToken& token, char c) {
    return token.kind == SqlToken::Kind::Punct && token.text.size() == 1 && token.text[0] == c;
}

bool IsWord(const SqlToken& token, const char* word) {
    return token.kind == SqlToken::Kind::Word && SameSqliteName(token.text, word);
}

bool IsName(const SqlToken& token) {
    return token.kind == SqlToken::Kind::Word || token.kind == SqlToken::Kind::QuotedName;
}

std::string Trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string WithoutTrailingSemicolon(std::string sql) {
    while (!sql.empty() && (sql.back() == ';' || sql.back() == ' ' || sql.back() == '\n')) sql.pop_back();
    return sql;
}

std::string Names(const std::vector<std::string>& names) {
    std::string text;
    for (const auto& name : names) text += (text.empty() ? "" : ", ") + QuotedName(kEngine, name);
    return text;
}

std::vector<std::string> Parts(const std::string& joined, size_t count) {
    std::vector<std::string> parts;
    size_t at = 0;
    while (parts.size() < count) {
        const size_t end = joined.find(kUnit, at);
        parts.push_back(joined.substr(at, end == std::string::npos ? std::string::npos : end - at));
        if (end == std::string::npos) break;
        at = end + 1;
    }
    parts.resize(count);
    return parts;
}

// CREATE [OR REPLACE] [TEMP] TABLE: past them, and past the table's name, at
// its opening parenthesis; false when there is none.
bool TableHead(const std::vector<SqlToken>& tokens, size_t& nameAt, size_t& open) {
    size_t i = 0;
    if (i >= tokens.size() || !IsWord(tokens[i], "CREATE")) return false;
    while (i < tokens.size() && tokens[i].kind == SqlToken::Kind::Word && !IsWord(tokens[i], "TABLE")) ++i;
    if (i >= tokens.size() || !IsWord(tokens[i], "TABLE")) return false;
    nameAt = ++i;
    while (i < tokens.size() && (IsName(tokens[i]) || IsPunct(tokens[i], '.'))) ++i;
    open = i;
    return i > nameAt && i < tokens.size() && IsPunct(tokens[i], '(');
}

} // namespace

UltraDbResult ReadTableSource(const std::string& connection, SqlEngine engine, const std::string& schema,
                              const std::string& table, SqliteTableSource& out) {
    if (engine == SqlEngine::Sqlite) return ReadSqliteTableSource(connection, schema, table, out);
    if (engine == SqlEngine::DuckDb) return ReadDuckdbTableSource(connection, schema, table, out);
    out = SqliteTableSource();
    return UltraDbResult::Ok();
}

std::string RemadeIndexesText() {
    return Tr("DuckDB changes a table only while no index is on it: they are dropped first and made again at the end - "
              "or, should the change fail, as they were.");
}

bool RefusedOtherFiles(const std::string& message) {
    // "file system operations are disabled by configuration", "Loading
    // external extensions is disabled through configuration": 1.4 to 2.0.
    return message.find("Permission Error") != std::string::npos && message.find(" disabled ") != std::string::npos &&
           message.find(" configuration") != std::string::npos;
}

std::string OtherFilesHint() {
    return TrF("This connection keeps SQL from other files. Edit connection lets it: “{0}”.",
               Tr("SQL may read and write other files (CSV, Parquet)"));
}

bool WithForeignKeys(const std::string& sql, const std::string& schema,
                     const std::vector<UltraDbForeignKeySchema>& foreignKeys, std::string& out, std::string& error) {
    std::vector<SqlToken> tokens;
    if (!TokenizeSql(sql, tokens, error)) return false;
    size_t nameAt = 0, open = 0;
    if (!TableHead(tokens, nameAt, open)) { error = Tr("it is not a CREATE TABLE statement"); return false; }
    std::string body;
    size_t partBegin = open + 1, close = 0;
    int depth = 1;
    for (size_t i = open + 1; i < tokens.size() && !close; ++i) {
        if (IsPunct(tokens[i], '(')) ++depth;
        if (IsPunct(tokens[i], ')')) --depth;
        const bool ends = depth == 0;
        if (!ends && !(depth == 1 && IsPunct(tokens[i], ','))) continue;
        if (ends) close = i;
        const bool foreignKey = partBegin + 1 < i && IsWord(tokens[partBegin], "FOREIGN") &&
                                IsWord(tokens[partBegin + 1], "KEY");
        if (i > partBegin && !foreignKey)
            body += (body.empty() ? "" : ", ") +
                    sql.substr(tokens[partBegin].begin, tokens[i - 1].end - tokens[partBegin].begin);
        partBegin = i + 1;
    }
    if (!close) { error = Tr("its column list does not close"); return false; }
    for (const auto& key : foreignKeys) {
        // As the table's own name is written: main left out.
        const std::string target = QualifiedName(kEngine, schema == "main" ? std::string() : schema, key.refTable);
        body += ", FOREIGN KEY (" + Names(key.columns) + ") REFERENCES " + target + "(" + Names(key.refColumns) + ")";
    }
    out = sql.substr(0, tokens[open].end) + body + sql.substr(tokens[close].begin);
    out = WithoutTrailingSemicolon(out);
    return true;
}

bool RenameCreateTable(const std::string& sql, const std::string& newTable, std::string& out, std::string& error) {
    std::vector<SqlToken> tokens;
    if (!TokenizeSql(sql, tokens, error)) return false;
    size_t nameAt = 0, open = 0;
    if (!TableHead(tokens, nameAt, open)) { error = Tr("it is not a CREATE TABLE statement"); return false; }
    out = sql.substr(0, tokens[nameAt].begin) + newTable + sql.substr(tokens[open].begin);
    return true;
}

bool DuckdbIndexOn(const std::string& sql, const std::string& newIndex, const std::string& newTable,
                   const std::map<std::string, std::string>& renamed, std::string& out, std::string& error) {
    std::vector<SqlToken> tokens;
    if (!TokenizeSql(sql, tokens, error)) return false;
    size_t i = 0;
    bool unique = false;
    if (i >= tokens.size() || !IsWord(tokens[i], "CREATE")) { error = Tr("not a CREATE INDEX statement"); return false; }
    if (++i < tokens.size() && IsWord(tokens[i], "UNIQUE")) { unique = true; ++i; }
    if (i >= tokens.size() || !IsWord(tokens[i], "INDEX")) { error = Tr("not a CREATE INDEX statement"); return false; }
    // The name may be written unquoted however it reads: ON ends it.
    while (i < tokens.size() && !IsWord(tokens[i], "ON")) ++i;
    ++i;
    const size_t table = i;
    if (i < tokens.size() && IsName(tokens[i])) ++i;
    if (i + 1 < tokens.size() && IsPunct(tokens[i], '.') && IsName(tokens[i + 1])) i += 2;
    if (i == table || i >= tokens.size()) { error = Tr("the index names no table"); return false; }
    // What follows the table - USING, the columns, WITH - as it is, but for
    // the columns that have a new name.
    std::string rest;
    size_t copied = tokens[i].begin;
    for (size_t k = i; k < tokens.size(); ++k) {
        if (!IsName(tokens[k]) || (k > 0 && IsPunct(tokens[k - 1], '.')) ||
            (k + 1 < tokens.size() && IsPunct(tokens[k + 1], '(')))
            continue;
        const std::string name = UnquoteName(tokens[k]);
        for (const auto& [from, to] : renamed) {
            if (!SameSqliteName(from, name)) continue;
            rest += sql.substr(copied, tokens[k].begin - copied) + QuotedName(kEngine, to);
            copied = tokens[k].end;
            break;
        }
    }
    rest += sql.substr(copied);
    out = std::string(unique ? "CREATE UNIQUE INDEX " : "CREATE INDEX ") + newIndex + " ON " + newTable + " " +
          WithoutTrailingSemicolon(rest);
    return true;
}

UltraDbResult ReadDuckdbTableSource(const std::string& connection, const std::string& schema,
                                    const std::string& table, SqliteTableSource& out) {
    out = SqliteTableSource();
    const std::string where = SchemaOf(schema);
    const UltraDbParams which{UltraDbValue(where), UltraDbValue(table)};
    UltraDbResultSet rows;
    UltraDbResult result = UltraDb_Query(connection,
                                         "SELECT sql FROM duckdb_tables()"
                                         " WHERE database_name = current_database() AND schema_name = ? AND table_name = ?",
                                         which, rows);
    if (!result) return result;
    if (rows.Empty() || rows.Row(0)[0].IsNull())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, TrF("no table {0} in {1}", table, where));
    const std::string reported = rows.Row(0)[0].AsString();

    // The foreign keys from the catalog, a row per column pair.
    result = UltraDb_Query(connection,
                           "SELECT constraint_index, referenced_table, unnest(constraint_column_names) AS col,"
                           " unnest(referenced_column_names) AS ref, generate_subscripts(constraint_column_names, 1) AS part"
                           " FROM duckdb_constraints() WHERE database_name = current_database() AND schema_name = ?"
                           " AND table_name = ? AND constraint_type = 'FOREIGN KEY' ORDER BY constraint_index, part",
                           which, rows);
    if (!result) return result;
    std::vector<UltraDbForeignKeySchema> foreignKeys;
    int64_t current = -1;
    for (const auto& row : rows) {
        if (foreignKeys.empty() || row["constraint_index"].AsInt64() != current) {
            current = row["constraint_index"].AsInt64();
            foreignKeys.emplace_back();
            foreignKeys.back().refTable = Text(row, "referenced_table");
        }
        foreignKeys.back().columns.push_back(Text(row, "col"));
        foreignKeys.back().refColumns.push_back(Text(row, "ref"));
    }
    out.refersToTables = !foreignKeys.empty();
    std::string unread;
    // A definition that does not read is left out: a copy or a dump says so,
    // a change to a column does not need it.
    if (!WithForeignKeys(reported, where, foreignKeys, out.createSql, unread)) out.createSql.clear();

    result = UltraDb_Query(connection,
                           "SELECT index_name, sql FROM duckdb_indexes() WHERE database_name = current_database()"
                           " AND schema_name = ? AND table_name = ? AND sql IS NOT NULL ORDER BY index_oid",
                           which, rows);
    if (!result) return result;
    for (const auto& row : rows)
        out.indexes.emplace_back(row[0].AsString(), WithoutTrailingSemicolon(row[1].AsString()));

    result = UltraDb_Query(connection,
                           "SELECT DISTINCT table_name FROM duckdb_constraints()"
                           " WHERE database_name = current_database() AND schema_name = ? AND referenced_table = ?"
                           " AND constraint_type = 'FOREIGN KEY' AND table_name <> ? ORDER BY table_name",
                           {UltraDbValue(where), UltraDbValue(table), UltraDbValue(table)}, rows);
    if (!result) return result;
    for (const auto& row : rows) out.referencedBy.push_back(row[0].AsString());
    return UltraDbResult::Ok();
}

// ===== Sequences and macros =====

UltraDbResult ReadDuckdbSequence(const std::string& connection, const std::string& schema, const std::string& name,
                                 UltraDbResultSet& out) {
    out.Clear();
    UltraDbResult result = UltraDb_Query(connection,
                                         "SELECT last_value, start_value, min_value, max_value, increment_by, cycle"
                                         " FROM duckdb_sequences()"
                                         " WHERE database_name = current_database() AND schema_name = ?"
                                         " AND sequence_name = ?",
                                         {UltraDbValue(SchemaOf(schema)), UltraDbValue(name)}, out);
    if (result && out.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, TrF("Could not read: {0}", SchemaOf(schema) + "." + name));
    return result;
}

UltraDbResult ListDuckdbSequences(const std::string& connection, const std::string& schema,
                                  std::vector<DuckdbSequence>& out) {
    out.clear();
    UltraDbResultSet rows;
    const UltraDbResult result = UltraDb_Query(connection,
                                               "SELECT sequence_name, sql FROM duckdb_sequences()"
                                               " WHERE database_name = current_database() AND schema_name = ?"
                                               " ORDER BY sequence_name",
                                               {UltraDbValue(SchemaOf(schema))}, rows);
    if (!result) return result;
    for (const auto& row : rows) {
        // Before 2.0 the name in it is neither quoted nor has its schema:
        // only what follows it is taken.
        const std::string sql = WithoutTrailingSemicolon(Text(row, "sql"));
        const size_t options = sql.find(" INCREMENT BY");
        out.push_back({Text(row, "sequence_name"), options == std::string::npos ? std::string() : sql.substr(options)});
    }
    return UltraDbResult::Ok();
}

bool DrawsFrom(const std::string& expression, const std::string& sequence) {
    std::vector<SqlToken> tokens, name;
    std::string error;
    if (!TokenizeSql(expression, tokens, error)) return false;
    for (size_t i = 0; i + 2 < tokens.size(); ++i) {
        if (!IsWord(tokens[i], "nextval") || !IsPunct(tokens[i + 1], '(') || tokens[i + 2].kind != SqlToken::Kind::String)
            continue;
        if (TokenizeSql(UnquoteName(tokens[i + 2]), name, error) && !name.empty() &&
            SameSqliteName(UnquoteName(name.back()), sequence))
            return true;
    }
    return false;
}

UltraDbResult ListDuckdbMacros(const std::string& connection, const std::string& schema,
                               std::vector<DuckdbMacro>& out) {
    out.clear();
    UltraDbResultSet rows;
    // A parameter without a type has NULL for one.
    const UltraDbResult result = UltraDb_Query(
        connection,
        "SELECT f.function_name AS name, f.function_type = 'table_macro' AS gives_table,"
        " len(f.parameters) AS parameters, array_to_string(f.parameters, chr(31)) AS names,"
        " (SELECT string_agg(coalesce(t.type, ''), chr(31))"
        "    FROM (SELECT unnest(f.parameter_types) AS type) t) AS types,"
        " f.macro_definition AS body"
        " FROM duckdb_functions() f"
        " WHERE f.database_name = current_database() AND f.schema_name = ? AND NOT f.internal"
        " AND f.function_type IN ('macro', 'table_macro')"
        " ORDER BY f.function_name, f.function_oid, parameters",
        {UltraDbValue(SchemaOf(schema))}, rows);
    if (!result) return result;
    for (const auto& row : rows) {
        DuckdbMacro macro;
        macro.name = Text(row, "name");
        macro.table = row["gives_table"].AsBool();
        macro.body = Text(row, "body");
        const size_t count = row["parameters"].IsNull() ? 0 : static_cast<size_t>(row["parameters"].AsInt64());
        const std::vector<std::string> names = Parts(Text(row, "names"), count);
        const std::vector<std::string> types = Parts(Text(row, "types"), count);
        for (size_t i = 0; i < count; ++i)
            macro.parameters.push_back(QuotedName(kEngine, names[i]) + (types[i].empty() ? "" : " " + types[i]));
        out.push_back(std::move(macro));
    }
    return UltraDbResult::Ok();
}

std::string DuckdbMacroSql(const std::string& schema, const std::vector<DuckdbMacro>& overloads) {
    if (overloads.empty()) return std::string();
    std::string sql = "CREATE OR REPLACE FUNCTION " + QualifiedName(kEngine, SchemaOf(schema), overloads.front().name);
    for (size_t i = 0; i < overloads.size(); ++i) {
        std::string parameters;
        for (const auto& parameter : overloads[i].parameters) parameters += (parameters.empty() ? "" : ", ") + parameter;
        sql += (i == 0 ? "" : ",\n   ") + std::string("(") + parameters + ") AS " + (overloads[i].table ? "TABLE " : "") +
               overloads[i].body;
    }
    return sql;
}

UltraDbResult DuckdbPreamble(const std::string& connection, const UltraDbTableSchema& table, std::string& out) {
    out.clear();
    if (table.kind != UltraDbObjectKind::Table) return UltraDbResult::Ok();
    SqliteTableSource source;
    UltraDbResult result = ReadDuckdbTableSource(connection, table.schema, table.name, source);
    if (!result) return result;
    if (source.createSql.empty())
        return UltraDbResult::Error(UltraDbResultCode::Unsupported, Tr("The table's definition was not read."));
    const std::string schema = SchemaOf(table.schema);
    std::vector<DuckdbSequence> sequences;
    result = ListDuckdbSequences(connection, schema, sequences);
    if (!result) return result;
    if (schema != "main") out += "CREATE SCHEMA IF NOT EXISTS " + QuotedName(kEngine, schema) + ";\n";
    for (const auto& sequence : sequences) {
        if (std::none_of(table.columns.begin(), table.columns.end(), [&](const UltraDbColumnSchema& column) {
                return column.hasDefault && DrawsFrom(column.defaultExpression, sequence.name);
            }))
            continue;
        out += "CREATE SEQUENCE IF NOT EXISTS " + QualifiedName(kEngine, schema, sequence.name) + sequence.options + ";\n";
    }
    out += source.createSql + ";\n";
    const std::string target = QualifiedName(kEngine, schema, table.name);
    for (const auto& [name, sql] : source.indexes) {
        std::string index, error;
        out += (DuckdbIndexOn(sql, QuotedName(kEngine, name), target, {}, index, error) ? index : sql) + ";\n";
    }
    return UltraDbResult::Ok();
}

// ===== The file =====

UltraDbResult DuckdbFileInfo(const std::string& connection, UltraDbResultSet& out) {
    out.Clear();
    out.SetColumns({Tr("Property"), Tr("Value"), Tr("What it is")});
    auto add = [&](const std::string& item, const std::string& value, const std::string& about) {
        out.AddRow({UltraDbValue(item), UltraDbValue(value), UltraDbValue(about)});
    };
    UltraDbResultSet name, sizes, files, settings;
    UltraDbResult result = UltraDb_Query(connection, "SELECT current_database(), version()", {}, name);
    if (!result) return result;
    const std::string database = name.Empty() ? std::string() : name.Row(0)[0].AsString();
    result = UltraDb_Query(connection, "PRAGMA database_size", {}, sizes);
    if (!result) return result;
    if (UltraDb_Query(connection, "PRAGMA database_list", {}, files))
        for (const auto& row : files)
            if (Text(row, "name") == database) add(Tr("File"), Text(row, "file"), Tr("Where it is"));
    for (const auto& row : sizes) {
        if (Text(row, "database_name") != database) continue;
        const int64_t block = row["block_size"].AsInt64(), blocks = row["total_blocks"].AsInt64();
        add(Tr("Size"), HumanSize(block * blocks), Tr("Page size times pages"));
        add(Tr("Page size"), TrF("{0} bytes", std::to_string(block)), Tr("The unit DuckDB reads and writes"));
        add(Tr("Pages"), std::to_string(blocks), Tr("Pages in the file"));
        add(Tr("Free pages"), Text(row, "free_blocks"), Tr("Pages deleted rows left empty; CHECKPOINT gives them back"));
        add("WAL", Text(row, "wal_size"), Tr("The write-ahead log: what CHECKPOINT has yet to write into the file"));
    }
    if (!name.Empty()) add("DuckDB", name.Row(0)[1].AsString(), Tr("The library's version"));
    // What a query may use, under DuckDB's own names and in its own words.
    if (UltraDb_Query(connection,
                      "SELECT name, value, description FROM duckdb_settings()"
                      " WHERE name IN ('access_mode', 'enable_external_access', 'memory_limit', 'threads') ORDER BY name",
                      {}, settings))
        for (const auto& row : settings) add(Text(row, "name"), Text(row, "value"), Text(row, "description"));
    return UltraDbResult::Ok();
}

UltraDbResult DuckdbSettings(const std::string& connection, const std::string& filter, UltraDbResultSet& out) {
    out.Clear();
    return UltraDb_Query(connection,
                         "SELECT name, value, description FROM duckdb_settings()"
                         " WHERE contains(lower(name || ' ' || coalesce(description, '')), lower(?)) ORDER BY name",
                         {UltraDbValue(filter)}, out);
}

} // namespace UltraDBAdmin

// core/UltraDatabase/UltraDatabaseDuckdbSchema.cpp
// Schema introspection for the DuckDB driver: what UltraDb_ListSchemas,
// UltraDb_ListObjects and UltraDb_DescribeTable answer for a DuckDB database.
//
// Plain SQL over the connection interface, on DuckDB's catalog functions
// (duckdb_tables() and its siblings), every name a bound argument. They list
// every database of the connection, DuckDB's own two included, so each query
// keeps to current_database().
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseInternal.h"

#include "UltraDatabase/UltraDatabaseSchema.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ultradb_internal {

namespace {

const char* kDriverId = "duckdb";

UltraDbResult NotFound(const std::string& message) {
    return UltraDbResult::Error(UltraDbResultCode::NotFound, message, kDriverId);
}

bool StartsWith(const std::string& text, const char* with) { return text.rfind(with, 0) == 0; }

// The schema as it is spelled - names are case-insensitive in DuckDB - or
// NotFound. "main" when the caller names none, DuckDB's own default.
UltraDbResult FindSchema(IUltraDbConnection& conn, const std::string& asked, std::string& schema) {
    UltraDbResultSet rs;
    UltraDbResult r = conn.ExecuteDirect(
        "SELECT schema_name FROM duckdb_schemas()"
        " WHERE database_name = current_database() AND lower(schema_name) = lower(?)",
        { asked.empty() ? std::string("main") : asked }, rs);
    if (!r) return r;
    if (rs.Empty()) return NotFound("no schema named '" + asked + "'");
    schema = rs.Row(0)["schema_name"].AsString();
    return UltraDbResult::Ok();
}

// "name" -> name; an index's column as DuckDB writes it, an expression left
// as it is.
std::string Unquoted(const std::string& text) {
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') return text;
    std::string out;
    for (size_t i = 1; i + 1 < text.size(); ++i) {
        out.push_back(text[i]);
        if (text[i] == '"') {
            if (i + 2 >= text.size() || text[i + 1] != '"') return text;   // "a" || "b"
            ++i;
        }
    }
    return out;
}

// Whether a CREATE TABLE text as DuckDB writes it declares `column` as
// GENERATED ALWAYS. Before 2.0 its catalog functions do not say so.
bool DeclaredGenerated(const std::string& createSql, const UltraDbColumnSchema& column, const std::string& quoted) {
    const std::string rest = " " + column.declaredType + " GENERATED ALWAYS AS";
    for (const std::string& name : { column.name, quoted })
        for (const char* before : { "(", " " })
            if (createSql.find(before + name + rest) != std::string::npos) return true;
    return false;
}

} // namespace

UltraDbType DuckdbValueTypeForType(const std::string& type) {
    // A list, a structure and the like come back as text, whatever is in them.
    if (!type.empty() && type.back() == ']') return UltraDbType::Text;
    for (const char* integer : { "TINYINT", "SMALLINT", "INTEGER", "BIGINT", "UTINYINT", "USMALLINT", "UINTEGER" })
        if (type == integer) return UltraDbType::Int;
    if (type == "BOOLEAN") return UltraDbType::Boolean;
    if (type == "FLOAT" || type == "DOUBLE") return UltraDbType::Double;
    if (type == "BLOB") return UltraDbType::Blob;
    // UBIGINT, HUGEINT and UHUGEINT among them: they can outgrow an Int.
    return UltraDbType::Text;
}

UltraDbResult DuckdbListSchemas(IUltraDbConnection& conn, std::vector<std::string>& out) {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult r = conn.ExecuteDirect(
        "SELECT schema_name FROM duckdb_schemas() WHERE database_name = current_database()"
        " ORDER BY schema_name <> 'main', schema_name", {}, rs);
    if (!r) return r;
    for (const auto& row : rs) out.push_back(row["schema_name"].AsString());
    return UltraDbResult::Ok();
}

UltraDbResult DuckdbListObjects(IUltraDbConnection& conn, const std::string& schemaName,
                                std::vector<UltraDbObjectSummary>& out) {
    out.clear();
    std::string schema;
    if (UltraDbResult found = FindSchema(conn, schemaName, schema); !found) return found;

    UltraDbResultSet rs;
    UltraDbResult r = conn.ExecuteDirect(
        "SELECT name, kind FROM ("
        " SELECT table_name AS name, 'table' AS kind FROM duckdb_tables()"
        " WHERE database_name = current_database() AND schema_name = ? AND NOT internal"
        " UNION ALL SELECT view_name, 'view' FROM duckdb_views()"
        " WHERE database_name = current_database() AND schema_name = ? AND NOT internal"
        " UNION ALL SELECT sequence_name, 'sequence' FROM duckdb_sequences()"
        " WHERE database_name = current_database() AND schema_name = ?"
        ") AS objects ORDER BY name, kind",
        { schema, schema, schema }, rs);
    if (!r) return r;
    for (const auto& row : rs) {
        const std::string kind = row["kind"].AsString();
        UltraDbObjectSummary object;
        object.schema = schema;
        object.name   = row["name"].AsString();
        object.kind   = kind == "view" ? UltraDbObjectKind::View
                      : kind == "sequence" ? UltraDbObjectKind::Sequence : UltraDbObjectKind::Table;
        out.push_back(std::move(object));
    }
    return UltraDbResult::Ok();
}

UltraDbResult DuckdbDescribeTable(IUltraDbConnection& conn, const std::string& schemaName,
                                  const std::string& tableName, UltraDbTableSchema& out) {
    out = UltraDbTableSchema{};
    std::string schema;
    if (UltraDbResult found = FindSchema(conn, schemaName, schema); !found) return found;

    UltraDbResultSet object;
    UltraDbResult r = conn.ExecuteDirect(
        "SELECT table_name AS name, false AS is_view, sql, comment, estimated_size AS row_count FROM duckdb_tables()"
        " WHERE database_name = current_database() AND schema_name = ? AND lower(table_name) = lower(?)"
        " UNION ALL SELECT view_name, true, sql, comment, NULL FROM duckdb_views()"
        " WHERE database_name = current_database() AND schema_name = ? AND lower(view_name) = lower(?)",
        { schema, tableName, schema, tableName }, object);
    if (!r) return r;
    if (object.Empty()) return NotFound("no table or view named '" + tableName + "' in '" + schema + "'");
    const UltraDbRow& self = object.Row(0);
    const bool isView = self["is_view"].AsBool();
    const std::string createSql = self["sql"].AsString();
    out.schema  = schema;
    out.name    = self["name"].AsString();
    out.kind    = isView ? UltraDbObjectKind::View : UltraDbObjectKind::Table;
    out.comment = self["comment"].IsNull() ? std::string() : self["comment"].AsString();
    if (isView) out.viewDefinition = createSql;
    if (!self["row_count"].IsNull()) out.approxRows = self["row_count"].AsInt64();
    const UltraDbParams which = { schema, out.name };

    // SELECT *: is_generated is there from DuckDB 2.0 on.
    UltraDbResultSet columns;
    r = conn.ExecuteDirect(
        "SELECT * FROM duckdb_columns()"
        " WHERE database_name = current_database() AND schema_name = ? AND table_name = ? ORDER BY column_index",
        which, columns);
    if (!r) return r;
    for (const auto& row : columns) {
        UltraDbColumnSchema c;
        c.name         = row["column_name"].AsString();
        c.declaredType = row["data_type"].AsString();
        c.valueType    = DuckdbValueTypeForType(c.declaredType);
        c.nullable     = row["is_nullable"].AsBool();
        c.comment      = row["comment"].IsNull() ? std::string() : row["comment"].AsString();
        c.generated    = row.Has("is_generated") ? row["is_generated"].AsBool()
                                                 : DeclaredGenerated(createSql, c, conn.QuoteIdentifier(c.name));
        // A generated column's expression stands where a default would.
        c.hasDefault   = !c.generated && !row["column_default"].IsNull();
        if (c.hasDefault) c.defaultExpression = row["column_default"].AsString();
        // DuckDB numbers rows with a sequence of their own as the default.
        c.autoIncrement = StartsWith(c.defaultExpression, "nextval(");
        out.columns.push_back(std::move(c));
    }
    if (isView) return UltraDbResult::Ok();

    // Keys: one row per column of each, in key order.
    UltraDbResultSet keys;
    r = conn.ExecuteDirect(
        "SELECT constraint_index, constraint_type, constraint_name, referenced_table,"
        " unnest(constraint_column_names) AS column_name, unnest(referenced_column_names) AS referenced_column,"
        " generate_subscripts(constraint_column_names, 1) AS position"
        " FROM duckdb_constraints()"
        " WHERE database_name = current_database() AND schema_name = ? AND table_name = ?"
        " AND constraint_type IN ('PRIMARY KEY', 'UNIQUE', 'FOREIGN KEY')"
        " ORDER BY constraint_index, position",
        which, keys);
    if (!r) return r;
    int64_t current = -1;
    for (const auto& row : keys) {
        const std::string type   = row["constraint_type"].AsString();
        const std::string column = row["column_name"].AsString();
        const bool starts = row["constraint_index"].AsInt64() != current;
        current = row["constraint_index"].AsInt64();
        if (type == "FOREIGN KEY") {
            if (starts) {
                UltraDbForeignKeySchema key;
                key.name      = row["constraint_name"].AsString();
                key.refSchema = schema;   // DuckDB's keys stay in one schema
                key.refTable  = row["referenced_table"].AsString();
                out.foreignKeys.push_back(std::move(key));   // no actions: DuckDB has none
            }
            out.foreignKeys.back().columns.push_back(column);
            out.foreignKeys.back().refColumns.push_back(row["referenced_column"].AsString());
            continue;
        }
        // Each comes with an index duckdb_indexes() leaves out.
        if (starts) {
            UltraDbIndexSchema index;
            index.name    = row["constraint_name"].AsString();
            index.unique  = true;
            index.primary = type == "PRIMARY KEY";
            out.indexes.push_back(std::move(index));
        }
        out.indexes.back().columns.push_back(column);
        if (type == "PRIMARY KEY") out.primaryKey.push_back(column);
    }

    UltraDbResultSet indexes;
    r = conn.ExecuteDirect(
        "SELECT index_name, is_unique, unnest(expressions::VARCHAR[]) AS part,"
        " generate_subscripts(expressions::VARCHAR[], 1) AS position"
        " FROM duckdb_indexes()"
        " WHERE database_name = current_database() AND schema_name = ? AND table_name = ?"
        " ORDER BY index_name, position",
        which, indexes);
    if (!r) return r;
    std::string last;
    bool any = false;
    for (const auto& row : indexes) {
        const std::string name = row["index_name"].AsString();
        if (!any || name != last) {
            UltraDbIndexSchema index;
            index.name   = name;
            index.unique = row["is_unique"].AsBool();
            out.indexes.push_back(std::move(index));
            last = name;
            any = true;
        }
        out.indexes.back().columns.push_back(Unquoted(row["part"].AsString()));
    }
    std::stable_sort(out.indexes.begin(), out.indexes.end(),
                     [](const auto& a, const auto& b) { return a.name < b.name; });

    // Triggers came with DuckDB 2.0; an older one has no such function.
    UltraDbResultSet hasTriggers;
    r = conn.ExecuteDirect("SELECT 1 FROM duckdb_functions() WHERE function_name = 'duckdb_triggers' LIMIT 1", {},
                           hasTriggers);
    if (!r || hasTriggers.Empty()) return r;
    UltraDbResultSet triggers;
    r = conn.ExecuteDirect(
        "SELECT trigger_name, sql FROM duckdb_triggers()"
        " WHERE database_name = current_database() AND schema_name = ? AND table_name = ? ORDER BY trigger_name",
        which, triggers);
    if (!r) return r;
    for (const auto& row : triggers)
        out.triggers.push_back({ row["trigger_name"].AsString(), row["sql"].AsString() });
    return UltraDbResult::Ok();
}

} // namespace ultradb_internal

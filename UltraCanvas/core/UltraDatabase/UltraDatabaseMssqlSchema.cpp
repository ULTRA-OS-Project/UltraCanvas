// core/UltraDatabase/UltraDatabaseMssqlSchema.cpp
// Schema introspection for the SQL Server driver (UltraDatabaseSchema.h),
// from the catalog views of the connection's database: sys.schemas,
// sys.objects, sys.columns with sys.types and their default constraints,
// sys.indexes, sys.foreign_keys, sys.triggers, and the MS_Description
// extended property that SQL Server tools keep a comment in.
//
// A schema is a SQL Server schema (dbo, sales, ...) of the database the
// connection opened; the database's built-in ones (sys, INFORMATION_SCHEMA,
// guest and the db_* role schemas) are left out.
//
// Plain SQL over the connection interface, every value bound, so this file
// compiles - and stays compiled - in a build without ODBC.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseInternal.h"

#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace ultradb_internal {

namespace {

const char* const kDriver = "sqlserver";

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The connection's default schema when the caller names none (dbo, mostly).
UltraDbResult SchemaOrDefault(IUltraDbConnection& conn, const std::string& schema, std::string& out) {
    if (!schema.empty()) { out = schema; return UltraDbResult::Ok(); }
    UltraDbResultSet rs;
    UltraDbResult r = conn.ExecuteDirect("SELECT SCHEMA_NAME() AS s", {}, rs);
    if (!r) return r;
    out = rs.Empty() || rs.Row(0)["s"].IsNull() ? std::string("dbo") : rs.Row(0)["s"].AsString();
    return UltraDbResult::Ok();
}

// The type as it is written in a CREATE TABLE: nvarchar(40), varbinary(max),
// decimal(10,2), datetime2(3).
std::string DeclaredType(const std::string& type, int64_t maxLength, int64_t precision, int64_t scale) {
    const std::string t = Lower(type);
    auto length = [&](bool unicode) {
        if (maxLength < 0) return std::string("(max)");
        return "(" + std::to_string(unicode ? maxLength / 2 : maxLength) + ")";
    };
    if (t == "nvarchar" || t == "nchar") return type + length(true);
    if (t == "varchar" || t == "char" || t == "varbinary" || t == "binary") return type + length(false);
    if (t == "decimal" || t == "numeric") return type + "(" + std::to_string(precision) + "," + std::to_string(scale) + ")";
    if (t == "datetime2" || t == "time" || t == "datetimeoffset") return type + "(" + std::to_string(scale) + ")";
    return type;
}

// A default constraint's definition without the parentheses SQL Server
// wraps it in: ((0)) is 0, (N'none') is N'none', (getdate()) is getdate().
std::string Unwrap(std::string text) {
    for (;;) {
        if (text.size() < 2 || text.front() != '(' || text.back() != ')') return text;
        // Only when the first '(' closes at the very end: (a)+(b) stays.
        int depth = 0;
        bool inText = false;
        size_t closes = std::string::npos;
        for (size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c == '\'') inText = !inText;
            if (inText) continue;
            if (c == '(') ++depth;
            if (c == ')' && --depth == 0) { closes = i; break; }
        }
        if (closes != text.size() - 1) return text;
        text = text.substr(1, text.size() - 2);
    }
}

} // namespace

UltraDbType MssqlValueTypeForType(const std::string& type) {
    const std::string t = Lower(type);
    if (t == "bit") return UltraDbType::Boolean;
    if (t == "tinyint" || t == "smallint" || t == "int" || t == "bigint") return UltraDbType::Int;
    if (t == "real" || t == "float") return UltraDbType::Double;
    if (t == "binary" || t == "varbinary" || t == "image" || t == "timestamp" || t == "rowversion")
        return UltraDbType::Blob;
    // decimal, numeric and money stay exact text; dates and guids are text.
    return UltraDbType::Text;
}

UltraDbResult MssqlListSchemas(IUltraDbConnection& conn, std::vector<std::string>& out) {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult r = conn.ExecuteDirect(
        "SELECT name FROM sys.schemas"
        " WHERE name NOT IN ('sys', 'INFORMATION_SCHEMA', 'guest') AND schema_id < 16384"
        " ORDER BY name",
        {}, rs);
    if (!r) return r;
    for (const auto& row : rs) out.push_back(row["name"].AsString());
    return UltraDbResult::Ok();
}

UltraDbResult MssqlListObjects(IUltraDbConnection& conn, const std::string& schemaName,
                               std::vector<UltraDbObjectSummary>& out) {
    out.clear();
    std::string schema;
    UltraDbResult r = SchemaOrDefault(conn, schemaName, schema);
    if (!r) return r;
    UltraDbResultSet ns;
    r = conn.ExecuteDirect("SELECT schema_id FROM sys.schemas WHERE name = ?", { schema }, ns);
    if (!r) return r;
    if (ns.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, "no schema named '" + schema + "'", kDriver);
    UltraDbResultSet rs;
    r = conn.ExecuteDirect(
        "SELECT o.name AS name, RTRIM(o.type) AS type FROM sys.objects o"
        "  JOIN sys.schemas s ON s.schema_id = o.schema_id"
        " WHERE s.name = ? AND o.type IN ('U', 'V', 'SO', 'ET') AND o.is_ms_shipped = 0"
        " ORDER BY o.name",
        { schema }, rs);
    if (!r) return r;
    for (const auto& row : rs) {
        UltraDbObjectSummary o;
        o.schema = schema;
        o.name = row["name"].AsString();
        const std::string type = row["type"].AsString();
        o.kind = type == "V" ? UltraDbObjectKind::View
               : type == "SO" ? UltraDbObjectKind::Sequence
               : type == "ET" ? UltraDbObjectKind::ForeignTable   // an external table (PolyBase)
               : UltraDbObjectKind::Table;
        out.push_back(std::move(o));
    }
    return UltraDbResult::Ok();
}

UltraDbResult MssqlDescribeTable(IUltraDbConnection& conn, const std::string& schemaName,
                                 const std::string& table, UltraDbTableSchema& out) {
    out = UltraDbTableSchema{};
    std::string schema;
    UltraDbResult r = SchemaOrDefault(conn, schemaName, schema);
    if (!r) return r;

    UltraDbResultSet rel;
    r = conn.ExecuteDirect(
        "SELECT CAST(o.object_id AS BIGINT) AS id, RTRIM(o.type) AS type,"
        "       CAST(ep.value AS NVARCHAR(MAX)) AS comment, OBJECT_DEFINITION(o.object_id) AS def"
        "  FROM sys.objects o JOIN sys.schemas s ON s.schema_id = o.schema_id"
        "  LEFT JOIN sys.extended_properties ep"
        "    ON ep.class = 1 AND ep.major_id = o.object_id AND ep.minor_id = 0 AND ep.name = 'MS_Description'"
        " WHERE s.name = ? AND o.name = ? AND o.type IN ('U', 'V', 'ET')",
        { schema, table }, rel);
    if (!r) return r;
    if (rel.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound,
                                    "no table or view named '" + schema + "." + table + "'", kDriver);
    const int64_t id = rel.Row(0)["id"].AsInt64();
    const std::string type = rel.Row(0)["type"].AsString();
    out.schema = schema;
    out.name = table;
    out.kind = type == "V" ? UltraDbObjectKind::View : type == "ET" ? UltraDbObjectKind::ForeignTable
                                                                    : UltraDbObjectKind::Table;
    out.comment = rel.Row(0)["comment"].AsString();
    if (out.kind == UltraDbObjectKind::View) out.viewDefinition = rel.Row(0)["def"].AsString();

    // Rows and size, where the login may see them (VIEW DATABASE STATE).
    UltraDbResultSet size;
    if (conn.ExecuteDirect(
            "SELECT CAST(SUM(CASE WHEN index_id IN (0, 1) THEN row_count END) AS BIGINT) AS est_rows,"
            "       CAST(SUM(used_page_count) * 8192 AS BIGINT) AS bytes"
            "  FROM sys.dm_db_partition_stats WHERE object_id = ?",
            { id }, size) && !size.Empty()) {
        if (!size.Row(0)["est_rows"].IsNull()) out.approxRows = size.Row(0)["est_rows"].AsInt64();
        if (!size.Row(0)["bytes"].IsNull()) out.sizeBytes = size.Row(0)["bytes"].AsInt64();
    }

    UltraDbResultSet cols;
    r = conn.ExecuteDirect(
        "SELECT c.name AS name, t.name AS type_name, CAST(c.max_length AS BIGINT) AS max_length,"
        "       CAST(c.precision AS BIGINT) AS prec, CAST(c.scale AS BIGINT) AS scale,"
        "       c.is_nullable AS nullable, c.is_identity AS is_identity, c.is_computed AS is_computed,"
        "       OBJECT_DEFINITION(c.default_object_id) AS dflt, c.collation_name AS collation,"
        "       CAST(ep.value AS NVARCHAR(MAX)) AS comment,"
        "       CAST(DATABASEPROPERTYEX(DB_NAME(), 'Collation') AS NVARCHAR(256)) AS db_collation"
        "  FROM sys.columns c JOIN sys.types t ON t.user_type_id = c.user_type_id"
        "  LEFT JOIN sys.extended_properties ep"
        "    ON ep.class = 1 AND ep.major_id = c.object_id AND ep.minor_id = c.column_id AND ep.name = 'MS_Description'"
        " WHERE c.object_id = ? ORDER BY c.column_id",
        { id }, cols);
    if (!r) return r;
    for (const auto& row : cols) {
        UltraDbColumnSchema c;
        c.name = row["name"].AsString();
        const std::string typeName = row["type_name"].AsString();
        c.declaredType = DeclaredType(typeName, row["max_length"].AsInt64(), row["prec"].AsInt64(),
                                      row["scale"].AsInt64());
        c.valueType = MssqlValueTypeForType(typeName);
        c.nullable = row["nullable"].AsBool();
        c.autoIncrement = row["is_identity"].AsBool();
        // rowversion is written by the engine on every change, never by a caller.
        c.generated = row["is_computed"].AsBool() || Lower(typeName) == "timestamp";
        if (!row["dflt"].IsNull() && !c.generated && !c.autoIncrement) {
            c.hasDefault = true;
            c.defaultExpression = Unwrap(row["dflt"].AsString());
        }
        const std::string collation = row["collation"].AsString();
        if (!collation.empty() && collation != row["db_collation"].AsString()) c.collation = collation;
        c.comment = row["comment"].AsString();
        out.columns.push_back(std::move(c));
    }

    if (out.kind != UltraDbObjectKind::Table) return UltraDbResult::Ok();

    UltraDbResultSet idx;
    r = conn.ExecuteDirect(
        "SELECT i.name AS name, i.is_unique AS is_unique, i.is_primary_key AS is_primary, c.name AS col"
        "  FROM sys.indexes i"
        "  JOIN sys.index_columns ic ON ic.object_id = i.object_id AND ic.index_id = i.index_id"
        "  JOIN sys.columns c ON c.object_id = ic.object_id AND c.column_id = ic.column_id"
        " WHERE i.object_id = ? AND i.type > 0 AND ic.is_included_column = 0"
        " ORDER BY i.is_primary_key DESC, i.name, ic.key_ordinal",
        { id }, idx);
    if (!r) return r;
    for (const auto& row : idx) {
        const std::string name = row["name"].AsString();
        if (out.indexes.empty() || out.indexes.back().name != name) {
            UltraDbIndexSchema index;
            index.name = name;
            index.unique = row["is_unique"].AsBool();
            index.primary = row["is_primary"].AsBool();
            out.indexes.push_back(std::move(index));
        }
        UltraDbIndexSchema& index = out.indexes.back();
        index.columns.push_back(row["col"].AsString());
        if (index.primary) out.primaryKey.push_back(index.columns.back());
    }

    UltraDbResultSet fks;
    r = conn.ExecuteDirect(
        "SELECT fk.name AS name, pc.name AS col, SCHEMA_NAME(rt.schema_id) AS refschema, rt.name AS reftable,"
        "       rc.name AS refcol, fk.update_referential_action_desc AS onupdate,"
        "       fk.delete_referential_action_desc AS ondelete"
        "  FROM sys.foreign_keys fk"
        "  JOIN sys.foreign_key_columns fkc ON fkc.constraint_object_id = fk.object_id"
        "  JOIN sys.columns pc ON pc.object_id = fkc.parent_object_id AND pc.column_id = fkc.parent_column_id"
        "  JOIN sys.objects rt ON rt.object_id = fkc.referenced_object_id"
        "  JOIN sys.columns rc ON rc.object_id = fkc.referenced_object_id AND rc.column_id = fkc.referenced_column_id"
        " WHERE fk.parent_object_id = ?"
        " ORDER BY fk.name, fkc.constraint_column_id",
        { id }, fks);
    if (!r) return r;
    // NO_ACTION -> NO ACTION, as SQL spells the actions.
    auto action = [](std::string a) {
        for (char& c : a) if (c == '_') c = ' ';
        return a;
    };
    for (const auto& row : fks) {
        const std::string name = row["name"].AsString();
        if (out.foreignKeys.empty() || out.foreignKeys.back().name != name) {
            UltraDbForeignKeySchema fk;
            fk.name = name;
            fk.refSchema = row["refschema"].AsString();
            fk.refTable = row["reftable"].AsString();
            fk.onUpdate = action(row["onupdate"].AsString());
            fk.onDelete = action(row["ondelete"].AsString());
            out.foreignKeys.push_back(std::move(fk));
        }
        out.foreignKeys.back().columns.push_back(row["col"].AsString());
        out.foreignKeys.back().refColumns.push_back(row["refcol"].AsString());
    }

    UltraDbResultSet trg;
    r = conn.ExecuteDirect(
        "SELECT name, OBJECT_DEFINITION(object_id) AS def FROM sys.triggers WHERE parent_id = ? ORDER BY name",
        { id }, trg);
    if (!r) return r;
    for (const auto& row : trg) {
        UltraDbTriggerSchema t;
        t.name = row["name"].AsString();
        t.definition = row["def"].AsString();   // the CREATE TRIGGER as written
        const size_t start = t.definition.find_first_not_of(" \t\r\n");
        t.definition.erase(0, start == std::string::npos ? t.definition.size() : start);
        out.triggers.push_back(std::move(t));
    }
    return UltraDbResult::Ok();
}

} // namespace ultradb_internal

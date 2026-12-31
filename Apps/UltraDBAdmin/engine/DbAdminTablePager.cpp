// Apps/UltraDBAdmin/engine/DbAdminTablePager.cpp
// Version: 0.5.0 - DuckDB: ILIKE
// Version: 0.4.0 - the texts in the person's language (Tr / TrF / TrN)
// Version: 0.3.0 - MySQL: CAST AS CHAR, LIKE with '!' as the escape
// Version: 0.2.0 - filters per column
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminTablePager.h"

#include <UltraLocalisation/UltraLocalisation.h>

#include <algorithm>
#include <utility>

namespace UltraDBAdmin {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

// A LIKE pattern matching `text` literally: %, _ and the escape itself
// escaped with a backslash (the statement says ESCAPE '\').
std::string LikeLiteral(const std::string& text, char escape) {
    std::string out;
    for (const char c : text) {
        if (c == '%' || c == '_' || c == escape) out += escape;
        out += c;
    }
    return out;
}

bool HasColumn(const UltraDbTableSchema& table, const std::string& name) {
    return std::any_of(table.columns.begin(), table.columns.end(),
                       [&](const UltraDbColumnSchema& c) { return c.name == name; });
}

} // namespace

const std::vector<FilterOp>& FilterOps() {
    static const std::vector<FilterOp> ops = {
        FilterOp::Contains, FilterOp::StartsWith, FilterOp::Equals, FilterOp::NotEquals,
        FilterOp::Less, FilterOp::LessOrEqual, FilterOp::Greater, FilterOp::GreaterOrEqual,
        FilterOp::IsNull, FilterOp::IsNotNull};
    return ops;
}

std::string FilterOpText(FilterOp op) {
    switch (op) {
        case FilterOp::Contains:       return Tr("contains");
        case FilterOp::StartsWith:     return Tr("starts with");
        case FilterOp::Equals:         return "=";
        case FilterOp::NotEquals:      return "\u2260";
        case FilterOp::Less:           return "<";
        case FilterOp::LessOrEqual:    return "\u2264";
        case FilterOp::Greater:        return ">";
        case FilterOp::GreaterOrEqual: return "\u2265";
        case FilterOp::IsNull:         return Tr("is NULL");
        case FilterOp::IsNotNull:      return Tr("is not NULL");
    }
    return "=";
}

bool FilterTakesValue(FilterOp op) {
    return op != FilterOp::IsNull && op != FilterOp::IsNotNull;
}

std::string FilterText(const ColumnFilter& filter) {
    // The operators that are words read as a sentence; the symbols as written.
    switch (filter.op) {
        case FilterOp::Contains:   return TrF("{0} contains '{1}'", filter.column, filter.value);
        case FilterOp::StartsWith: return TrF("{0} starts with '{1}'", filter.column, filter.value);
        case FilterOp::IsNull:     return TrF("{0} is NULL", filter.column);
        case FilterOp::IsNotNull:  return TrF("{0} is not NULL", filter.column);
        default:                   break;
    }
    return filter.column + " " + FilterOpText(filter.op) + " '" + filter.value + "'";
}

TablePager::TablePager(std::string connection, UltraDbTableSchema table, size_t pageSize, SqlEngine engine)
    : connection_(std::move(connection)), table_(std::move(table)),
      pageSize_(pageSize == 0 ? 200 : pageSize), engine_(engine) {}

bool TablePager::SetFilter(const ColumnFilter& filter, std::string& error) {
    error.clear();
    if (!HasColumn(table_, filter.column)) {
        error = TrF("The table has no column named {0}.", filter.column);
        return false;
    }
    // "= nothing" would match the empty text only; "contains nothing" all
    // rows. Neither is what an empty field means: ask for a value.
    if (FilterTakesValue(filter.op) && filter.value.empty()) {
        error = TrF("Type a value to compare {0} with, or choose \"is NULL\".", filter.column);
        return false;
    }
    RemoveFilter(filter.column);
    filters_.push_back(filter);
    return true;
}

void TablePager::RemoveFilter(const std::string& column) {
    filters_.erase(std::remove_if(filters_.begin(), filters_.end(),
                                  [&](const ColumnFilter& f) { return f.column == column; }),
                   filters_.end());
}

UltraDbResult TablePager::WhereSql(std::string& sql, UltraDbParams& params) const {
    sql.clear();
    params.clear();
    for (const auto& filter : filters_) {
        std::string column;
        UltraDbResult q = UltraDb_QuoteIdentifier(connection_, filter.column, column);
        if (!q) return q;
        // A text match reads the column as text, so it finds digits in a
        // number or a date; PostgreSQL's LIKE heeds case, its ILIKE does
        // not, as SQLite's LIKE does not for ASCII, nor MySQL's under the
        // connection's collation. MySQL escapes with '!': a backslash in the
        // statement's text means something else under NO_BACKSLASH_ESCAPES.
        const bool mysql = engine_ == SqlEngine::MySql;
        const char escape = mysql ? '!' : '\\';
        const std::string asText = "CAST(" + column +
                                   (mysql                               ? " AS CHAR)"
                                    : engine_ == SqlEngine::SqlServer ? " AS NVARCHAR(MAX))"
                                                                      : " AS TEXT)");
        const std::string like = std::string(engine_ == SqlEngine::Postgres || engine_ == SqlEngine::DuckDb ? " ILIKE" : " LIKE") + " ? ESCAPE '" +
                                 std::string(1, escape) + "'";
        std::string term;
        switch (filter.op) {
            case FilterOp::Contains:
                term = asText + like;
                params.push_back(UltraDbValue("%" + LikeLiteral(filter.value, escape) + "%"));
                break;
            case FilterOp::StartsWith:
                term = asText + like;
                params.push_back(UltraDbValue(LikeLiteral(filter.value, escape) + "%"));
                break;
            case FilterOp::Equals:         term = column + " = ?";  break;
            case FilterOp::NotEquals:      term = column + " <> ?"; break;
            case FilterOp::Less:           term = column + " < ?";  break;
            case FilterOp::LessOrEqual:    term = column + " <= ?"; break;
            case FilterOp::Greater:        term = column + " > ?";  break;
            case FilterOp::GreaterOrEqual: term = column + " >= ?"; break;
            case FilterOp::IsNull:         term = column + " IS NULL";     break;
            case FilterOp::IsNotNull:      term = column + " IS NOT NULL"; break;
        }
        const bool compares = filter.op != FilterOp::Contains && filter.op != FilterOp::StartsWith &&
                              FilterTakesValue(filter.op);
        if (compares) params.push_back(UltraDbValue(filter.value));
        sql += (sql.empty() ? " WHERE " : " AND ") + term;
    }
    return UltraDbResult::Ok();
}

void TablePager::SetSort(const std::string& column, bool ascending) {
    sortColumn_ = column;
    ascending_ = ascending;
}

UltraDbResult TablePager::CountRows(int64_t& out) const {
    out = 0;
    std::string name;
    UltraDbResult quoted = UltraDb_QuoteQualifiedName(connection_, table_.schema, table_.name, name);
    if (!quoted) return quoted;
    std::string where;
    UltraDbParams params;
    quoted = WhereSql(where, params);
    if (!quoted) return quoted;
    UltraDbResultSet rs;
    UltraDbResult r = UltraDb_Query(connection_, "SELECT count(*) AS n FROM " + name + where, params, rs);
    if (r && !rs.Empty()) out = rs.Row(0)[static_cast<size_t>(0)].AsInt64();
    return r;
}

std::string TablePager::PageClause() const {
    return engine_ == SqlEngine::SqlServer ? " OFFSET ? ROWS FETCH NEXT ? ROWS ONLY" : " LIMIT ? OFFSET ?";
}

UltraDbResult TablePager::PageSql(std::string& out) const {
    UltraDbParams params;
    UltraDbResult r = QuerySql(out, params);
    if (r) out += PageClause();
    return r;
}

UltraDbResult TablePager::QuerySql(std::string& out, UltraDbParams& params) const {
    out.clear();
    params.clear();
    std::string name;
    UltraDbResult r = UltraDb_QuoteQualifiedName(connection_, table_.schema, table_.name, name);
    if (!r) return r;

    // ORDER BY: the sort column first, then the key, so rows that tie on the
    // sort column still come in one order every time.
    std::string order;
    auto add = [&](const std::string& column, bool asc) -> UltraDbResult {
        std::string q;
        UltraDbResult qr = UltraDb_QuoteIdentifier(connection_, column, q);
        if (!qr) return qr;
        if (!order.empty()) order += ", ";
        order += q + (asc ? " ASC" : " DESC");
        return UltraDbResult::Ok();
    };
    if (!sortColumn_.empty()) {
        r = add(sortColumn_, ascending_);
        if (!r) return r;
    }
    for (const auto& key : table_.primaryKey) {
        if (key == sortColumn_) continue;
        r = add(key, true);
        if (!r) return r;
    }

    std::string where;
    r = WhereSql(where, params);
    if (!r) return r;
    out = "SELECT * FROM " + name + where;
    if (!order.empty()) out += " ORDER BY " + order;
    // SQL Server pages with OFFSET ... FETCH, which needs an ORDER BY: a
    // table with neither key nor sort column gets the server's own order.
    else if (engine_ == SqlEngine::SqlServer) out += " ORDER BY (SELECT NULL)";
    return UltraDbResult::Ok();
}

UltraDbResult TablePager::LoadPage(size_t index, UltraDbResultSet& out) const {
    out.Clear();
    std::string sql;
    UltraDbParams params;
    UltraDbResult r = QuerySql(sql, params);
    if (!r) return r;
    sql += PageClause();
    // LIMIT ? OFFSET ? takes the size first; OFFSET ? ROWS FETCH NEXT ? the
    // offset.
    const int64_t size = static_cast<int64_t>(pageSize_), offset = static_cast<int64_t>(index * pageSize_);
    if (engine_ == SqlEngine::SqlServer) {
        params.push_back(offset);
        params.push_back(size);
    } else {
        params.push_back(size);
        params.push_back(offset);
    }
    return UltraDb_Query(connection_, sql, params, out);
}

} // namespace UltraDBAdmin

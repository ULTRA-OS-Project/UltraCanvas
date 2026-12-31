// Apps/UltraDBAdmin/engine/DbAdminStructureEdit.cpp
// Version: 0.5.0 - DuckDB: no change while an index is on the table; what its keys refuse, said beforehand
// Version: 0.4.0 - the texts in the person's language (Tr / TrF / TrN); one row of a failed
//                  foreign-key check is "1 row ... refers to a row", not "1 rows"
// Version: 0.3.0 - SQL Server: ALTER COLUMN, sp_rename, ADD without COLUMN; defaults refused
// Version: 0.2.0 - MySQL / MariaDB: MODIFY COLUMN, DROP INDEX ... ON, each step committing on its own
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminStructureEdit.h"

#include "DbAdminDuckdb.h"
#include "DbAdminEditBuffer.h"
#include "DbAdminExport.h"   // SqlLiteral

#include <UltraLocalisation/UltraLocalisation.h>

#include <algorithm>
#include <map>

namespace UltraDBAdmin {

using UltraCanvas::Tr;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace {

const char* const kSqliteAutoIndex = "sqlite_autoindex_";
const char* const kRebuildPrefix = "_dbadmin_new_";

std::string Trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

bool Contains(const std::vector<std::string>& items, const std::string& item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

// SQLite's rowid alias: a lone INTEGER PRIMARY KEY column.
bool RowidAlias(const std::string& type, bool soleKey) {
    std::string upper = Trim(type);
    for (auto& c : upper)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return soleKey && upper == "INTEGER";
}

// A default that is one value as it is written: 5, -1.5, 'x', TRUE, NULL.
bool IsConstant(const std::string& expression) {
    const std::string value = Trim(expression);
    if (value.empty()) return false;
    if (value.front() == '\'') return value.size() > 1 && value.find('\'', 1) == value.size() - 1;
    if (SameSqliteName(value, "true") || SameSqliteName(value, "false") || SameSqliteName(value, "null")) return true;
    return value.find_first_not_of("0123456789.", value.front() == '-' ? 1 : 0) == std::string::npos;
}

std::string Join(const std::vector<std::string>& items) {
    std::string text;
    for (const auto& item : items) text += (text.empty() ? "" : ", ") + item;
    return text;
}

} // namespace

ColumnDraft DraftOf(const UltraDbColumnSchema& column) {
    ColumnDraft draft;
    draft.origin = column.name;
    draft.name = column.name;
    draft.type = column.declaredType;
    draft.notNull = !column.nullable;
    draft.hasDefault = column.hasDefault;
    draft.defaultExpression = column.hasDefault ? column.defaultExpression : std::string();
    return draft;
}

StructureEdit::StructureEdit(UltraDbTableSchema table, SqlEngine engine, SqliteTableSource source)
    : table_(std::move(table)), engine_(engine), source_(std::move(source)) {
    Revert();
}

void StructureEdit::Revert() {
    columns_.clear();
    for (const auto& column : table_.columns) columns_.push_back(DraftOf(column));
    newIndexes_.clear();
    droppedIndexes_.clear();
    newName_.clear();
}

std::string StructureEdit::ReadOnlyReason() const {
    if (table_.name.empty()) return Tr("Pick a table.");
    switch (table_.kind) {
        case UltraDbObjectKind::Table:
            return std::string();
        case UltraDbObjectKind::View:
        case UltraDbObjectKind::MaterializedView:
            return Tr("A view's structure is its query: change it with CREATE OR REPLACE VIEW in the SQL tab.");
        case UltraDbObjectKind::ForeignTable:
            return Tr("A foreign table is changed with ALTER FOREIGN TABLE, in the SQL tab.");
        case UltraDbObjectKind::Sequence:
            return Tr("A sequence is changed with ALTER SEQUENCE, in the SQL tab.");
    }
    return std::string();
}

bool StructureEdit::SameName(const std::string& a, const std::string& b) const {
    return engine_ == SqlEngine::Sqlite || engine_ == SqlEngine::DuckDb ? SameSqliteName(a, b) : a == b;
}

const UltraDbColumnSchema* StructureEdit::Original(size_t at) const {
    if (at >= columns_.size() || columns_[at].origin.empty()) return nullptr;
    for (const auto& column : table_.columns)
        if (column.name == columns_[at].origin) return &column;
    return nullptr;
}

bool StructureEdit::DefinitionChanged(size_t at) const {
    const UltraDbColumnSchema* original = Original(at);
    if (!original) return false;
    const ColumnDraft& draft = columns_[at];
    const ColumnDraft was = DraftOf(*original);
    return draft.type != was.type || draft.notNull != was.notNull || draft.hasDefault != was.hasDefault ||
           (draft.hasDefault && draft.defaultExpression != was.defaultExpression);
}

StructureEdit::ColumnState StructureEdit::StateOf(size_t at) const {
    if (at >= columns_.size()) return ColumnState::Unchanged;
    const ColumnDraft& draft = columns_[at];
    if (draft.origin.empty()) return ColumnState::New;
    if (draft.dropped) return ColumnState::Dropped;
    if (draft.name != draft.origin || DefinitionChanged(at)) return ColumnState::Changed;
    return ColumnState::Unchanged;
}

bool StructureEdit::IndexDropped(const std::string& name) const { return Contains(droppedIndexes_, name); }

size_t StructureEdit::Count(ColumnState state) const {
    size_t n = 0;
    for (size_t i = 0; i < columns_.size(); ++i) n += StateOf(i) == state;
    return n;
}

size_t StructureEdit::Count() const {
    return Count(ColumnState::Changed) + Count(ColumnState::New) + Count(ColumnState::Dropped) +
           newIndexes_.size() + droppedIndexes_.size() + (newName_.empty() ? 0 : 1);
}

bool StructureEdit::NeedsRebuild() const {
    if (engine_ != SqlEngine::Sqlite) return false;
    for (size_t i = 0; i < columns_.size(); ++i)
        if (!columns_[i].dropped && DefinitionChanged(i)) return true;
    return false;
}

// ===== DuckDB =====

bool StructureEdit::AltersDuckdb() const {
    if (engine_ != SqlEngine::DuckDb) return false;
    if (!newName_.empty()) return true;
    for (size_t i = 0; i < columns_.size(); ++i) {
        const ColumnState state = StateOf(i);
        // A new column takes its NOT NULL in a second step, which alters the table.
        if (state == ColumnState::Changed || state == ColumnState::Dropped ||
            (state == ColumnState::New && columns_[i].notNull))
            return true;
    }
    return false;
}

bool StructureEdit::RemakesIndexes() const { return AltersDuckdb() && !source_.indexes.empty(); }

bool StructureEdit::KeyIndex(const std::string& name) const {
    return engine_ == SqlEngine::DuckDb &&
           std::none_of(source_.indexes.begin(), source_.indexes.end(), [&](const auto& index) { return index.first == name; });
}

std::string StructureEdit::DuckdbReferredTo() const {
    if (engine_ != SqlEngine::DuckDb || source_.referencedBy.empty()) return std::string();
    return TrF("{0} refers to this table with a foreign key: DuckDB lets it have new columns that may be empty, and "
               "no other change.", Join(source_.referencedBy));
}

std::string StructureEdit::DuckdbRefusal(const ColumnDraft& draft) const {
    if (engine_ != SqlEngine::DuckDb) return std::string();
    if (draft.origin.empty()) return draft.notNull ? DuckdbReferredTo() : std::string();
    const auto original = std::find_if(table_.columns.begin(), table_.columns.end(),
                                       [&](const UltraDbColumnSchema& column) { return column.name == draft.origin; });
    if (original == table_.columns.end()) return std::string();
    const ColumnDraft was = DraftOf(*original);
    const bool renamed = draft.name != was.name, typed = draft.type != was.type;
    if (!renamed && !typed && draft.notNull == was.notNull && draft.hasDefault == was.hasDefault &&
        draft.defaultExpression == was.defaultExpression)
        return std::string();
    if (const std::string referred = DuckdbReferredTo(); !referred.empty()) return referred;
    const bool foreign = std::any_of(table_.foreignKeys.begin(), table_.foreignKeys.end(),
                                     [&](const auto& key) { return Contains(key.columns, draft.origin); });
    const bool key = foreign || Contains(table_.primaryKey, draft.origin) ||
                     std::any_of(table_.indexes.begin(), table_.indexes.end(), [&](const auto& index) {
                         return Contains(index.columns, draft.origin) && KeyIndex(index.name);
                     });
    if (typed && key) return TrF("DuckDB cannot change the type of {0}: a key of the table uses it.", draft.origin);
    if (renamed && foreign) return TrF("DuckDB cannot rename {0}: a foreign key uses it.", draft.origin);
    return std::string();
}

bool StructureEdit::Destructive() const {
    return Count(ColumnState::Dropped) > 0 || !droppedIndexes_.empty();
}

bool StructureEdit::CheckColumn(const ColumnDraft& draft, const ColumnDraft* replacing, std::string& error) const {
    if (draft.name.empty()) { error = Tr("A column needs a name."); return false; }
    if (draft.name.find('\0') != std::string::npos) { error = Tr("A name cannot contain a NUL byte."); return false; }
    for (const auto& other : columns_) {
        if (&other == replacing) continue;
        if (!other.dropped && SameName(other.name, draft.name)) {
            error = TrF("There is already a column {0}.", draft.name);
            return false;
        }
        // Renames run before drops and adds: until then the old name is taken.
        if (!draft.origin.empty() && draft.name != draft.origin && !other.origin.empty() &&
            SameName(other.origin, draft.name)) {
            error = TrF("{0} is still the name of another column when the rename runs; "
                        "apply that change first.", draft.name);
            return false;
        }
    }
    if (engine_ == SqlEngine::Postgres && draft.type.empty()) {
        error = Tr("PostgreSQL needs a type: text, integer, numeric(12,2), timestamptz…");
        return false;
    }
    if (engine_ == SqlEngine::DuckDb && draft.type.empty()) {
        error = Tr("DuckDB needs a type: text, integer, numeric(12,2), timestamptz…");
        return false;
    }
    if (engine_ == SqlEngine::MySql && draft.type.empty()) {
        error = Tr("MySQL needs a type: varchar(80), int, decimal(12,2), datetime…");
        return false;
    }
    if (engine_ == SqlEngine::SqlServer && draft.type.empty()) {
        error = Tr("SQL Server needs a type: nvarchar(80), int, decimal(12,2), datetime2…");
        return false;
    }
    // The subject of CheckSqlFragment's sentence ("{0} cannot contain a comment.").
    if (!draft.type.empty() && !CheckSqlFragment(draft.type, Tr("The type"), error)) return false;
    if (draft.hasDefault) {
        if (draft.defaultExpression.empty()) {
            error = Tr("Default is ticked but empty: write a value such as 0, 'text' or CURRENT_TIMESTAMP.");
            return false;
        }
        if (!CheckSqlFragment(draft.defaultExpression, Tr("The default"), error)) return false;
    }
    if (draft.origin.empty() && engine_ == SqlEngine::Sqlite && draft.notNull && !draft.hasDefault) {
        error = Tr("SQLite adds a NOT NULL column only with a default, which the rows it already has receive.");
        return false;
    }
    error = DuckdbRefusal(draft);
    return error.empty();
}

bool StructureEdit::AddColumn(const ColumnDraft& given, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    ColumnDraft draft = given;
    draft.origin.clear();
    draft.dropped = false;
    draft.name = Trim(draft.name);
    draft.type = Trim(draft.type);
    draft.defaultExpression = draft.hasDefault ? Trim(draft.defaultExpression) : std::string();
    if (!CheckColumn(draft, nullptr, error)) return false;
    columns_.push_back(std::move(draft));
    return true;
}

bool StructureEdit::UpdateColumn(size_t at, const ColumnDraft& given, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    if (at >= columns_.size()) { error = Tr("No such column."); return false; }
    ColumnDraft& current = columns_[at];
    if (current.dropped) { error = TrF("{0} is to be dropped; restore it to change it.", current.name); return false; }
    ColumnDraft draft = given;
    draft.origin = current.origin;
    draft.dropped = false;
    draft.name = Trim(draft.name);
    draft.type = Trim(draft.type);
    draft.defaultExpression = draft.hasDefault ? Trim(draft.defaultExpression) : std::string();
    if (const UltraDbColumnSchema* original = Original(at); original && original->generated) {
        const ColumnDraft was = DraftOf(*original);
        if (draft.type != was.type || draft.notNull != was.notNull || draft.hasDefault != was.hasDefault ||
            draft.defaultExpression != was.defaultExpression) {
            error = TrF("{0} is computed by the database: its definition is changed with SQL.", current.name);
            return false;
        }
    }
    if (!CheckColumn(draft, &current, error)) return false;
    // A new index on the column follows it to its new name.
    for (auto& index : newIndexes_)
        for (auto& column : index.columns)
            if (column == current.name) column = draft.name;
    current = std::move(draft);
    return true;
}

bool StructureEdit::DropColumn(size_t at, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    if (at >= columns_.size()) { error = Tr("No such column."); return false; }
    const ColumnDraft& draft = columns_[at];
    if (draft.dropped) return true;
    for (const auto& index : newIndexes_) {
        if (Contains(index.columns, draft.name)) {
            error = TrF("The new index {0} uses {1}: drop the index first.", index.name, draft.name);
            return false;
        }
    }
    if (draft.origin.empty()) {
        columns_.erase(columns_.begin() + static_cast<std::ptrdiff_t>(at));
        return true;
    }
    size_t remaining = 0;
    for (const auto& column : columns_) remaining += !column.dropped;
    if (remaining <= 1) { error = Tr("A table needs at least one column."); return false; }
    if (engine_ == SqlEngine::Sqlite) {
        // What SQLite's DROP COLUMN refuses, said before Apply rather than at it.
        if (Contains(table_.primaryKey, draft.origin)) {
            error = Tr("SQLite cannot drop a column of the primary key.");
            return false;
        }
        for (const auto& fk : table_.foreignKeys) {
            if (Contains(fk.columns, draft.origin)) {
                error = TrF("SQLite cannot drop a column of a foreign key (to {0}).", fk.refTable);
                return false;
            }
        }
        for (const auto& index : table_.indexes) {
            if (!Contains(index.columns, draft.origin) || IndexDropped(index.name)) continue;
            error = index.name.rfind(kSqliteAutoIndex, 0) == 0
                        ? Tr("SQLite cannot drop a column of a UNIQUE constraint.")
                        : TrF("SQLite cannot drop a column an index uses: drop the index {0} first.", index.name);
            return false;
        }
    }
    if (engine_ == SqlEngine::DuckDb) {
        error = DuckdbReferredTo();
        if (!error.empty()) return false;
        if (Contains(table_.primaryKey, draft.origin)) {
            error = Tr("DuckDB cannot drop a column of the primary key.");
            return false;
        }
        for (const auto& fk : table_.foreignKeys) {
            if (Contains(fk.columns, draft.origin)) {
                error = TrF("DuckDB cannot drop a column of a foreign key (to {0}).", fk.refTable);
                return false;
            }
        }
        for (const auto& index : table_.indexes) {
            if (!Contains(index.columns, draft.origin) || IndexDropped(index.name)) continue;
            error = KeyIndex(index.name)
                        ? Tr("DuckDB cannot drop a column of a UNIQUE constraint.")
                        : TrF("DuckDB cannot drop a column an index uses: drop the index {0} first.", index.name);
            return false;
        }
    }
    columns_[at].dropped = true;
    return true;
}

bool StructureEdit::RestoreColumn(size_t at, std::string& error) {
    if (at >= columns_.size() || !columns_[at].dropped) return true;
    ColumnDraft restored = columns_[at];
    restored.dropped = false;
    if (!CheckColumn(restored, &columns_[at], error)) return false;
    columns_[at].dropped = false;
    return true;
}

bool StructureEdit::AddIndex(const IndexDraft& given, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    IndexDraft draft = given;
    draft.name = Trim(draft.name);
    if (draft.name.empty()) { error = Tr("An index needs a name."); return false; }
    if (draft.name.find('\0') != std::string::npos) { error = Tr("A name cannot contain a NUL byte."); return false; }
    for (const auto& index : table_.indexes) {
        if (SameName(index.name, draft.name) && !IndexDropped(index.name)) {
            error = TrF("There is already an index {0}.", draft.name);
            return false;
        }
    }
    for (const auto& index : newIndexes_) {
        if (SameName(index.name, draft.name)) { error = TrF("There is already an index {0}.", draft.name); return false; }
    }
    if (draft.columns.empty()) { error = Tr("Tick the columns the index is on."); return false; }
    for (size_t i = 0; i < draft.columns.size(); ++i) {
        const std::string& name = draft.columns[i];
        const bool exists = std::any_of(columns_.begin(), columns_.end(),
                                        [&](const ColumnDraft& c) { return !c.dropped && c.name == name; });
        if (!exists) { error = TrF("No column {0} to index.", name); return false; }
        if (std::find(draft.columns.begin(), draft.columns.begin() + static_cast<std::ptrdiff_t>(i), name) !=
            draft.columns.begin() + static_cast<std::ptrdiff_t>(i)) {
            error = TrF("{0} is in the index twice.", name);
            return false;
        }
    }
    newIndexes_.push_back(std::move(draft));
    return true;
}

bool StructureEdit::DropIndex(const std::string& name, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    for (auto it = newIndexes_.begin(); it != newIndexes_.end(); ++it) {
        if (it->name == name) { newIndexes_.erase(it); return true; }
    }
    for (const auto& index : table_.indexes) {
        if (index.name != name) continue;
        if (index.primary) {
            error = Tr("The primary key is part of the table's definition, not an index of its own.");
            return false;
        }
        if (engine_ == SqlEngine::Sqlite && name.rfind(kSqliteAutoIndex, 0) == 0) {
            error = Tr("This index belongs to a UNIQUE constraint of the table's definition; SQLite cannot drop it.");
            return false;
        }
        if (KeyIndex(name)) {
            error = Tr("This index belongs to a UNIQUE constraint of the table's definition; DuckDB cannot drop it.");
            return false;
        }
        if (!IndexDropped(name)) droppedIndexes_.push_back(name);
        return true;
    }
    error = TrF("No index {0}.", name);
    return false;
}

bool StructureEdit::RenameTable(const std::string& given, std::string& error) {
    error = ReadOnlyReason();
    if (!error.empty()) return false;
    const std::string name = Trim(given);
    if (name.find('\0') != std::string::npos) { error = Tr("A name cannot contain a NUL byte."); return false; }
    if (engine_ == SqlEngine::DuckDb && !name.empty() && name != table_.name) {
        error = DuckdbReferredTo();
        if (error.empty() && source_.refersToTables)
            error = Tr("DuckDB renames no table with a foreign key: the table it refers to would go on looking for "
                       "the old name.");
        if (!error.empty()) return false;
    }
    newName_ = name == table_.name ? std::string() : name;
    return true;
}

std::string StructureEdit::ColumnDefinition(const ColumnDraft& draft, const std::string& quotedName) const {
    std::string text = quotedName;
    if (!draft.type.empty()) text += " " + draft.type;
    if (draft.notNull) text += " NOT NULL";
    if (draft.hasDefault) {
        text += " " + (engine_ == SqlEngine::Sqlite ? SqliteDefaultClause(draft.defaultExpression)
                                                     : "DEFAULT " + draft.defaultExpression);
    }
    return text;
}

UltraDbResult StructureEdit::Plan(const std::string& connection, const SqliteTableSource& source,
                                  std::vector<DdlStep>& out) const {
    out.clear();
    UltraDbResult result = UltraDbResult::Ok();
    auto quote = [&](const std::string& name) {
        std::string quoted;
        if (result) {
            const UltraDbResult q = UltraDb_QuoteIdentifier(connection, name, quoted);
            if (!q) result = q;
        }
        return quoted;
    };
    const std::string& schema = table_.schema;
    auto qualify = [&](const std::string& name) {
        return schema.empty() ? quote(name) : quote(schema) + "." + quote(name);
    };
    auto add = [&](DdlStep::Phase phase, const std::string& sql, const std::string& note = std::string()) {
        DdlStep step;
        step.phase = phase;
        step.sql = sql;
        step.preview = sql;
        step.note = note;
        out.push_back(std::move(step));
        return &out.back();
    };
    const std::string target = qualify(table_.name);
    const std::string alter = "ALTER TABLE " + target;
    const bool sqlite = engine_ == SqlEngine::Sqlite;
    const bool mysql = engine_ == SqlEngine::MySql;
    const bool mssql = engine_ == SqlEngine::SqlServer;
    const bool duckdb = engine_ == SqlEngine::DuckDb;
    const std::string finalName = newName_.empty() ? table_.name : newName_;
    // sp_rename takes the object as text ([schema].[table]), the new name bare.
    auto rename = [&](const std::string& object, const std::string& newName, const char* kind) {
        std::string sql = "EXEC sp_rename " + SqlLiteral(UltraDbValue(object), SqlEngine::SqlServer) + ", " +
                          SqlLiteral(UltraDbValue(newName), SqlEngine::SqlServer);
        if (kind) sql += std::string(", '") + kind + "'";
        return sql;
    };
    // MySQL commits before and after each ALTER TABLE: no transaction can
    // hold them, so its steps run one by one, outside one.
    const DdlStep::Phase inside = mysql ? DdlStep::Phase::Before : DdlStep::Phase::Inside;

    // 1. Indexes to drop, first: a rebuild does not put them back. MySQL
    // names an index's table, not its schema. DuckDB holds an index's columns
    // until its drop is committed: every index goes before the transaction,
    // and the ones as they were come back should it fail.
    const bool remake = AltersDuckdb() && !source.indexes.empty();
    for (const auto& name : droppedIndexes_)
        add(remake ? DdlStep::Phase::Before : inside,
            mysql || mssql ? "DROP INDEX " + quote(name) + " ON " + target : "DROP INDEX " + qualify(name));
    if (remake) {
        bool first = true;
        for (const auto& [name, sql] : source.indexes) {
            std::string again, why;
            if (!DuckdbIndexOn(sql, "IF NOT EXISTS " + quote(name), target, {}, again, why))
                return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                            TrF("The index {0} could not be made again: {1}", name, why));
            DdlStep* undo = add(DdlStep::Phase::Undo, again);
            undo->undoes = name;
            if (IndexDropped(name)) continue;
            add(DdlStep::Phase::Before, "DROP INDEX " + qualify(name),
                first ? RemadeIndexesText() : std::string());
            first = false;
        }
    }

    // 2. Definitions, under the old names.
    if (sqlite && NeedsRebuild()) {
        SqliteCreateTable parsed;
        std::string why;
        if (!ParseCreateTable(source.createSql, parsed, why)) {
            return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                        TrF("SQLite changes a column's type, NOT NULL or default only by rebuilding "
                                            "the table from its definition, and this definition cannot be read "
                                            "here: {0}. Change it with SQL in the SQL tab.", why));
        }
        std::vector<ColumnRewrite> rewrites;
        bool newAlias = false;
        for (size_t i = 0; i < columns_.size(); ++i) {
            const ColumnDraft& draft = columns_[i];
            const UltraDbColumnSchema* original = Original(i);
            if (!original) continue;
            const ColumnDraft was = DraftOf(*original);
            const bool soleKey = table_.primaryKey.size() == 1 && table_.primaryKey[0] == draft.origin;
            if (RowidAlias(draft.dropped ? was.type : draft.type, soleKey)) newAlias = true;
            if (draft.dropped || !DefinitionChanged(i)) continue;
            ColumnRewrite rewrite;
            rewrite.column = draft.origin;
            rewrite.setType = draft.type != was.type;
            rewrite.type = draft.type;
            rewrite.setNotNull = draft.notNull != was.notNull;
            rewrite.notNull = draft.notNull;
            rewrite.setDefault = draft.hasDefault != was.hasDefault ||
                                 (draft.hasDefault && draft.defaultExpression != was.defaultExpression);
            rewrite.hasDefault = draft.hasDefault;
            rewrite.defaultExpression = draft.defaultExpression;
            rewrites.push_back(std::move(rewrite));
        }
        const std::string temporary = qualify(kRebuildPrefix + table_.name);
        std::string create;
        if (!RewriteCreateTable(source.createSql, temporary, rewrites, create, why))
            return UltraDbResult::Error(UltraDbResultCode::Unsupported, TrF("The table cannot be rebuilt here: {0}.", why));

        // Every stored column, by name; the rowid too where no column is it,
        // so the rows keep the numbers they had.
        std::vector<std::string> copied;
        bool oldAlias = false;
        for (const auto& column : table_.columns) {
            if (column.autoIncrement && table_.primaryKey.size() == 1) oldAlias = true;
            if (!column.generated) copied.push_back(quote(column.name));
        }
        if (!parsed.withoutRowid && !oldAlias && !newAlias) copied.insert(copied.begin(), "rowid");
        const std::string list = Join(copied);

        if (source.foreignKeys) {
            add(DdlStep::Phase::Before, "PRAGMA foreign_keys = OFF",
                Tr("Before the transaction (SQLite ignores it inside one): the old table is dropped below, "
                   "which must not cascade to the rows that refer to it."));
        }
        add(DdlStep::Phase::Inside, create,
            TrF("Rebuild {0}: SQLite cannot change a column's type, NOT NULL or default in place. "
                "The new table is the old definition with only those columns rewritten.", table_.name));
        add(DdlStep::Phase::Inside, "INSERT INTO " + temporary + " (" + list + ") SELECT " + list + " FROM " + target);
        add(DdlStep::Phase::Inside, "DROP TABLE " + target);
        add(DdlStep::Phase::Inside, "PRAGMA legacy_alter_table = ON",
            TrF("So the rename leaves the views and triggers that name {0} as they are.", table_.name));
        add(DdlStep::Phase::Inside, "ALTER TABLE " + temporary + " RENAME TO " + quote(table_.name));
        if (!source.legacyAlterTable) add(DdlStep::Phase::Inside, "PRAGMA legacy_alter_table = OFF");
        if (source.sequence >= 0) {
            const std::string sequence = qualify("sqlite_sequence");
            DdlStep* clear = add(DdlStep::Phase::Inside, "DELETE FROM " + sequence + " WHERE name = ?",
                                 Tr("AUTOINCREMENT goes on from where it was."));
            clear->params = {UltraDbValue(table_.name)};
            clear->preview = "DELETE FROM " + sequence + " WHERE name = " + PreviewLiteral(UltraDbValue(table_.name));
            DdlStep* keep = add(DdlStep::Phase::Inside, "INSERT INTO " + sequence +
                                                            " (name, seq) SELECT ?, MAX(?, COALESCE(MAX(rowid), 0)) FROM " +
                                                            target);
            keep->params = {UltraDbValue(table_.name), UltraDbValue(source.sequence)};
            keep->preview = "INSERT INTO " + sequence + " (name, seq) SELECT " +
                            PreviewLiteral(UltraDbValue(table_.name)) + ", MAX(" + std::to_string(source.sequence) +
                            ", COALESCE(MAX(rowid), 0)) FROM " + target;
        }
        bool first = true;
        for (const auto& [name, sql] : source.indexes) {
            if (IndexDropped(name)) continue;
            add(DdlStep::Phase::Inside, sql, first ? Tr("The indexes and triggers the drop took with it.") : std::string());
            first = false;
        }
        for (const auto& sql : source.triggers) {
            add(DdlStep::Phase::Inside, sql, first ? Tr("The triggers the drop took with it.") : std::string());
            first = false;
        }
    } else if (mysql) {
        // MODIFY COLUMN states the whole column anew: what it does not say is
        // gone. So AUTO_INCREMENT, the collation and the comment are said
        // again as they were.
        bool first = true;
        for (size_t i = 0; i < columns_.size(); ++i) {
            const ColumnDraft& draft = columns_[i];
            const UltraDbColumnSchema* original = Original(i);
            if (!original || draft.dropped || !DefinitionChanged(i)) continue;
            std::string definition = ColumnDefinition(draft, quote(draft.origin));
            if (original->autoIncrement) definition += " AUTO_INCREMENT";
            if (!original->collation.empty() && draft.type == DraftOf(*original).type)
                definition += " COLLATE " + original->collation;
            if (!original->comment.empty())
                definition += " COMMENT " + SqlLiteral(UltraDbValue(original->comment), SqlEngine::MySql);
            add(inside, alter + " MODIFY COLUMN " + definition,
                first ? Tr("MODIFY states the whole column: its AUTO_INCREMENT, collation and comment are kept, "
                           "an ON UPDATE clause is not.")
                      : std::string());
            first = false;
        }
    } else if (mssql) {
        // ALTER COLUMN states the type and NULL again; a default is a
        // constraint of its own, with a name the server chose.
        for (size_t i = 0; i < columns_.size(); ++i) {
            const ColumnDraft& draft = columns_[i];
            const UltraDbColumnSchema* original = Original(i);
            if (!original || draft.dropped || !DefinitionChanged(i)) continue;
            const ColumnDraft was = DraftOf(*original);
            if (draft.hasDefault != was.hasDefault ||
                (draft.hasDefault && draft.defaultExpression != was.defaultExpression)) {
                result = UltraDbResult::Error(
                    UltraDbResultCode::Unsupported,
                    TrF("SQL Server keeps a column's default as a named constraint: change the default of {0} with "
                        "ALTER TABLE ... DROP CONSTRAINT / ADD CONSTRAINT ... DEFAULT in the SQL tab.",
                        draft.origin));
                break;
            }
            if (draft.type != was.type || draft.notNull != was.notNull)
                add(inside, alter + " ALTER COLUMN " + quote(draft.origin) + " " + draft.type +
                                (draft.notNull ? " NOT NULL" : " NULL"));
        }
    } else if (!sqlite) {
        for (size_t i = 0; i < columns_.size(); ++i) {
            const ColumnDraft& draft = columns_[i];
            const UltraDbColumnSchema* original = Original(i);
            if (!original || draft.dropped || !DefinitionChanged(i)) continue;
            const ColumnDraft was = DraftOf(*original);
            const std::string column = alter + " ALTER COLUMN " + quote(draft.origin);
            const bool typeChanged = draft.type != was.type;
            // A default is dropped before the type changes and set again
            // after: PostgreSQL does not convert it with USING, and one
            // written for the old type ('1'::text) fails there rather than
            // at SET DEFAULT, where its error says what to rewrite.
            const bool defaultChanged = typeChanged || draft.hasDefault != was.hasDefault ||
                                        (draft.hasDefault && draft.defaultExpression != was.defaultExpression);
            if (defaultChanged && was.hasDefault) add(DdlStep::Phase::Inside, column + " DROP DEFAULT");
            if (typeChanged) {
                add(DdlStep::Phase::Inside, column + " TYPE " + draft.type + " USING CAST(" + quote(draft.origin) +
                                                " AS " + draft.type + ")");
            }
            if (draft.notNull != was.notNull)
                add(DdlStep::Phase::Inside, column + (draft.notNull ? " SET NOT NULL" : " DROP NOT NULL"));
            if (defaultChanged && draft.hasDefault)
                add(DdlStep::Phase::Inside, column + " SET DEFAULT " + draft.defaultExpression);
        }
    }

    // 3. Renames, 4. drops, 5. new columns.
    for (const auto& draft : columns_) {
        if (!draft.origin.empty() && !draft.dropped && draft.name != draft.origin)
            add(inside, mssql ? rename(target + "." + quote(draft.origin), draft.name, "COLUMN")
                              : alter + " RENAME COLUMN " + quote(draft.origin) + " TO " + quote(draft.name));
    }
    for (const auto& draft : columns_) {
        if (!draft.origin.empty() && draft.dropped)
            add(inside, alter + " DROP COLUMN " + quote(draft.origin));
    }
    for (const auto& draft : columns_) {
        if (draft.origin.empty() && !duckdb)
            add(inside, alter + (mssql ? " ADD " : " ADD COLUMN ") + ColumnDefinition(draft, quote(draft.name)));
    }

    // DuckDB: the table's own name first, then its new columns - last those
    // with a computed default, which changes every row, after which DuckDB 1.5
    // alters the table no more - then the indexes it had and the new ones.
    if (duckdb) {
        if (!newName_.empty()) add(inside, alter + " RENAME TO " + quote(newName_));
        const std::string renamedAlter = "ALTER TABLE " + qualify(finalName);
        for (const bool computed : {false, true}) {
            for (const auto& draft : columns_) {
                if (!draft.origin.empty() || (draft.hasDefault && !IsConstant(draft.defaultExpression)) != computed) continue;
                ColumnDraft added = draft;
                added.notNull = false;     // before 2.0 none is added with a constraint
                add(inside, renamedAlter + " ADD COLUMN " + ColumnDefinition(added, quote(draft.name)));
                if (draft.notNull) add(inside, renamedAlter + " ALTER COLUMN " + quote(draft.name) + " SET NOT NULL");
            }
        }
        std::map<std::string, std::string> renamed;
        for (const auto& draft : columns_)
            if (!draft.origin.empty() && !draft.dropped && draft.name != draft.origin) renamed[draft.origin] = draft.name;
        for (const auto& [name, sql] : source.indexes) {
            if (!remake || IndexDropped(name)) continue;
            std::string again, why;
            if (!DuckdbIndexOn(sql, quote(name), qualify(finalName), renamed, again, why))
                return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                            TrF("The index {0} could not be made again: {1}", name, why));
            add(inside, again);
        }
    }

    // 6. New indexes. SQLite puts the schema on the index's name, PostgreSQL
    // on the table's (an index lives in its table's schema).
    for (const auto& index : newIndexes_) {
        std::vector<std::string> columns;
        for (const auto& column : index.columns) columns.push_back(quote(column));
        const std::string head = index.unique ? "CREATE UNIQUE INDEX " : "CREATE INDEX ";
        add(inside, sqlite ? head + qualify(index.name) + " ON " + quote(table_.name) + " (" +
                                                 Join(columns) + ")"
                                           : head + quote(index.name) + " ON " + (duckdb ? qualify(finalName) : target) +
                                                 " (" + Join(columns) + ")");
    }

    // 7. The table's own name, last.
    if (!newName_.empty() && !duckdb)
        add(inside, mssql ? rename(target, newName_, nullptr)
                          : alter + " RENAME TO " + quote(newName_));

    // The rebuild ran with foreign keys off: nothing may refer to a row that is not there.
    if (sqlite && NeedsRebuild() && source.foreignKeys) {
        std::vector<std::string> tables = {finalName};
        for (const auto& name : source.referencedBy)
            if (name != table_.name) tables.push_back(name);
        bool first = true;
        for (const auto& name : tables) {
            DdlStep* check = add(DdlStep::Phase::Inside,
                                 "PRAGMA " + (schema.empty() ? std::string() : quote(schema) + ".") +
                                     "foreign_key_check(" + quote(name) + ")",
                                 first ? Tr("Must find nothing, or everything above is rolled back.") : std::string());
            check->check = true;
            check->checkTable = name;
            first = false;
        }
        add(DdlStep::Phase::After, "PRAGMA foreign_keys = ON", Tr("After the transaction, whatever its outcome."));
    }
    if (mysql && !out.empty()) {
        const std::string note = Tr("MySQL commits each statement as it runs: should one fail, those before it stay done.");
        out.front().note = out.front().note.empty() ? note : note + " " + out.front().note;
    }
    if (!result) out.clear();
    return result;
}

std::string StructureEdit::PlanText(const std::vector<DdlStep>& steps) {
    std::string text;
    bool inside = false;
    for (const auto& step : steps) {
        if (step.phase == DdlStep::Phase::Undo) continue;   // said in the note of what it undoes
        const bool stepInside = step.phase == DdlStep::Phase::Inside;
        if (stepInside && !inside) text += "BEGIN;\n";
        if (!stepInside && inside) text += "COMMIT;\n";
        inside = stepInside;
        if (!step.note.empty()) text += (text.empty() ? "" : "\n") + std::string("-- ") + step.note + "\n";
        text += step.preview + ";\n";
    }
    if (inside) text += "COMMIT;\n";
    return text;
}

UltraDbResult StructureEdit::Apply(const std::string& connection, const std::vector<DdlStep>& steps, size_t& failed) {
    failed = 0;
    auto after = [&]() {
        for (const auto& step : steps)
            if (step.phase == DdlStep::Phase::After) UltraDb_Exec(connection, step.sql, step.params);
    };
    // What a failure ends with: the steps that put back what was taken away
    // before the transaction, and - should one of those fail too - word of it.
    auto undo = [&](UltraDbResult result) {
        for (const auto& step : steps) {
            if (step.phase != DdlStep::Phase::Undo) continue;
            const UltraDbResult undone = UltraDb_Exec(connection, step.sql, step.params);
            if (!undone)
                result.message += "\n" + TrF("The index {0} could not be made again: {1}", step.undoes, undone.message);
        }
        after();
        return result;
    };
    for (size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].phase != DdlStep::Phase::Before) continue;
        const UltraDbResult result = UltraDb_Exec(connection, steps[i].sql, steps[i].params);
        if (!result) { failed = i; return undo(result); }
    }
    // Nothing inside (MySQL's steps all run on their own): no transaction.
    if (std::none_of(steps.begin(), steps.end(), [](const DdlStep& s) { return s.phase == DdlStep::Phase::Inside; })) {
        after();
        return UltraDbResult::Ok();
    }
    UltraDbResult begun;
    const UltraDbHandle tx = UltraDb_Begin(connection, &begun);
    if (tx == UltraDbInvalidHandle) return undo(begun);
    for (size_t i = 0; i < steps.size(); ++i) {
        const DdlStep& step = steps[i];
        if (step.phase != DdlStep::Phase::Inside) continue;
        UltraDbResult result;
        if (step.check) {
            UltraDbResultSet rows;
            result = UltraDb_QueryInTx(tx, step.sql, step.params, rows);
            if (result && !rows.Empty()) {
                const long long count = static_cast<long long>(rows.Size());
                result = UltraDbResult::Error(UltraDbResultCode::ConstraintViolation,
                                              TrF(TrN("{n} row of {0} refers to a row that is not there",
                                                      "{n} rows of {0} refer to rows that are not there", count),
                                                  step.checkTable));
            }
        } else {
            result = UltraDb_ExecInTx(tx, step.sql, step.params);
        }
        if (!result) {
            failed = i;
            UltraDb_Rollback(tx);
            return undo(result);
        }
    }
    const UltraDbResult committed = UltraDb_Commit(tx);
    if (!committed) return undo(committed);
    after();
    return committed;
}

} // namespace UltraDBAdmin

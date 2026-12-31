// Apps/UltraDBAdmin/engine/DbAdminDuckdb.h
// What DuckDB needs that no other engine does: a table's definition read from
// its catalog and made whole, its indexes written for another table, its
// sequences and macros as SQL, its file described.
//
// DuckDB reports a table's CREATE TABLE itself (duckdb_tables().sql), but
// before 2.0 with a foreign key's schema unquoted (REFERENCES my schema.t)
// and a key to the table itself missing. ReadDuckdbTableSource gives the
// statement with its foreign keys written anew from duckdb_constraints().
//
// It changes a table only while no index is on it, and an index dropped in a
// transaction still holds its columns until that is committed. So a change is
// planned as: drop the indexes, each committed; the change and the indexes
// again, in one transaction; and, should that fail, the indexes as they were
// (StructureEdit::Plan, RenameObjectPlan). A renamed table's foreign keys go
// on naming the old one, which breaks the table they refer to: a table with
// one is not renamed here.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "DbAdminEngine.h"
#include "DbAdminSqliteTable.h"

#include <UltraDatabase/UltraDatabase.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace UltraDBAdmin {

// Whether `engine`'s table changes work from a SqliteTableSource: SQLite's
// rebuild and DuckDB's index dance do.
inline bool NeedsTableSource(SqlEngine engine) { return engine == SqlEngine::Sqlite || engine == SqlEngine::DuckDb; }

// The source `engine`'s changes work from, read on the session they will run
// on; Ok and empty for an engine that needs none.
UltraDbResult ReadTableSource(const std::string& connection, SqlEngine engine, const std::string& schema,
                              const std::string& table, SqliteTableSource& out);

// DuckDB's: createSql with its foreign keys, the CREATE INDEX statements (not
// those a key brings with it), who refers to the table, and whether it refers
// to any.
UltraDbResult ReadDuckdbTableSource(const std::string& connection, const std::string& schema,
                                    const std::string& table, SqliteTableSource& out);

// `sql`, a CREATE TABLE as DuckDB reports it, with `foreignKeys` in place of
// the ones it says (or fails to). False, with `error`, for anything else.
bool WithForeignKeys(const std::string& sql, const std::string& schema,
                     const std::vector<UltraDbForeignKeySchema>& foreignKeys, std::string& out, std::string& error);

// The CREATE TABLE statement `sql` for the table `newTable` (quoted, with its
// schema); everything after the name is kept.
bool RenameCreateTable(const std::string& sql, const std::string& newTable, std::string& out, std::string& error);

// The CREATE INDEX statement `sql` as the index `newIndex` on `newTable`
// (both quoted, the table with its schema), its columns under the names
// `renamed` gives them (old name to new).
bool DuckdbIndexOn(const std::string& sql, const std::string& newIndex, const std::string& newTable,
                   const std::map<std::string, std::string>& renamed, std::string& out, std::string& error);

// Said wherever a change drops the indexes and makes them again.
std::string RemadeIndexesText();

// Whether DuckDB refused a statement because the connection keeps SQL from
// other files (read_csv, COPY, ATTACH, an extension); then what allows it.
bool RefusedOtherFiles(const std::string& message);
std::string OtherFilesHint();

struct DuckdbSequence {
    std::string name;
    std::string options;    // " INCREMENT BY 1 ... START 8 NO CYCLE": going on from where it is
};
// One sequence's state, a row - as SELECT * FROM a PostgreSQL sequence is, which
// DuckDB refuses.
UltraDbResult ReadDuckdbSequence(const std::string& connection, const std::string& schema, const std::string& name,
                                 UltraDbResultSet& out);

UltraDbResult ListDuckdbSequences(const std::string& connection, const std::string& schema,
                                  std::vector<DuckdbSequence>& out);

// Whether `expression` (a column's default) draws from the sequence.
bool DrawsFrom(const std::string& expression, const std::string& sequence);

// A macro - DuckDB's function - with one parameter list; one with several is
// several of these under one name.
struct DuckdbMacro {
    std::string name;
    bool table = false;                       // gives a table, not a value
    std::vector<std::string> parameters;
    std::string body;
};
UltraDbResult ListDuckdbMacros(const std::string& connection, const std::string& schema,
                               std::vector<DuckdbMacro>& out);

// CREATE OR REPLACE FUNCTION for all of one macro's parameter lists.
std::string DuckdbMacroSql(const std::string& schema, const std::vector<DuckdbMacro>& overloads);

// What `table`'s export begins with: the sequences its defaults draw from,
// the table, its indexes. "" for a view.
UltraDbResult DuckdbPreamble(const std::string& connection, const UltraDbTableSchema& table, std::string& out);

// "The file": where it is, its size and blocks, what waits in the log, the
// library; and every setting whose name or description contains `filter`.
UltraDbResult DuckdbFileInfo(const std::string& connection, UltraDbResultSet& out);
UltraDbResult DuckdbSettings(const std::string& connection, const std::string& filter, UltraDbResultSet& out);

} // namespace UltraDBAdmin

// Apps/UltraDBAdmin/engine/DbAdminSequence.h
// A sequence as Browse shows it: one row, its state.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "DbAdminEngine.h"

#include <UltraDatabase/UltraDatabase.h>

#include <string>

namespace UltraDBAdmin {

// PostgreSQL's and MariaDB's sequences are read like a table. SQL Server's
// (sys.sequences) and DuckDB's (DbAdminDuckdb.h) are not: SELECT * FROM one is
// refused there, and the catalog has the state. NotFound when there is no such
// sequence. Call it on a worker.
UltraDbResult ReadSequence(const std::string& connection, SqlEngine engine, const std::string& schema,
                           const std::string& name, UltraDbResultSet& out);

} // namespace UltraDBAdmin

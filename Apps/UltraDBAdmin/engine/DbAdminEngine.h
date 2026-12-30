// Apps/UltraDBAdmin/engine/DbAdminEngine.h
// The SQL dialect a connection speaks - what decides how a name is quoted, a
// value written, a plan made - kept apart so a header that needs only the
// word does not pull in what uses it.
// Version: 0.3.0 - DuckDb
// Version: 0.2.0 - SqlServer (Microsoft SQL Server, T-SQL)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

namespace UltraDBAdmin {

// MySql is MySQL and MariaDB alike; SqlServer is Microsoft SQL Server (T-SQL).
// DuckDb writes SQL much as PostgreSQL does, and lives in a file as SQLite does.
enum class SqlEngine { Sqlite, Postgres, MySql, SqlServer, DuckDb };

} // namespace UltraDBAdmin

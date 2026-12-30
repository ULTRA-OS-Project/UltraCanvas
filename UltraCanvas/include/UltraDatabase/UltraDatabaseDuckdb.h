// include/UltraDatabase/UltraDatabaseDuckdb.h
// The DuckDB driver ("duckdb"): an embedded engine for analysis - grouping,
// joining and windowing millions of rows - beside SQLite, which stays the
// default and the right choice for an application's own data (many small
// writes, one row at a time, several processes on one file).
//
// UltraCanvas does not ship DuckDB. The driver is in every build and looks
// for the library (libduckdb, 1.4 or later) when the first "duckdb"
// connection opens; without it the connection fails with DriverNotFound and a
// message that says where it looked. It looks, in this order:
//   - where UltraDb_SetDuckdbLibrary says, and then nowhere else;
//   - where the environment variable ULTRADATABASE_DUCKDB_LIBRARY says, and
//     then nowhere else;
//   - beside the program, in lib/ beside it and in ../lib; in a macOS bundle
//     also in Contents/Frameworks;
//   - where the system keeps libraries.
//
// A connection starts locked down: SQL text cannot read or write any file but
// the database, install or load extensions, or change DuckDB's settings.
// UltraDbConnectionConfig::options are DuckDB's settings by name and can
// change that too - {"enable_external_access", "true"} for read_csv and
// Parquet files, {"memory_limit", "2GB"}, {"threads", "4"} - for a program
// that runs only its own SQL.
//
// doc-check: example
//   #include <UltraDatabase/UltraDatabase.h>
//
//   if (UltraDbResult found = UltraDb_LoadDuckdb(); !found) {
//       // offer the feature greyed out, with found.message as the reason
//   }
//   UltraDbConnectionConfig cfg;
//   cfg.name = "stats"; cfg.driver = "duckdb"; cfg.database = "~/stats.duckdb";
//   UltraDb_RegisterConnection(cfg);
//   UltraDbResultSet rows;
//   UltraDb_Query("stats", "SELECT region, sum(amount) AS total FROM sales GROUP BY region", {}, rows);
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDatabaseCore.h"

#include <string>

// Use this DuckDB: the library file itself, or the folder it is in. UTF-8.
// Before the first DuckDB connection opens - a loaded library stays loaded,
// and naming one then is Misuse. An empty path goes back to searching.
UltraDbResult UltraDb_SetDuckdbLibrary(const std::string& path);

// Load the library now: Ok when "duckdb" connections can open here,
// DriverNotFound with the reason when they cannot. After a failure the next
// call, or the next connection, looks again - the user may have installed it.
UltraDbResult UltraDb_LoadDuckdb();

// The loaded library's version, as it names itself ("v2.0.1"); empty while
// none is loaded.
std::string UltraDb_DuckdbVersion();

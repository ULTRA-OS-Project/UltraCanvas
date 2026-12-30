// Tests/UltraDatabase/test_duckdb.h
// A DuckDB connection for the tests that need the library: found as any
// program finds it (UltraDatabaseDuckdb.h), so in CI and by hand it is named
// with ULTRADATABASE_DUCKDB_LIBRARY. Without it a test reports SKIP and
// passes - unless ULTRADB_TEST_DUCKDB_REQUIRED is set, as it is in CI, which
// turns "not found" into a failure, so a library that silently went missing
// cannot make the suite pass by not testing anything.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "test_framework.h"

#include <UltraDatabase/UltraDatabase.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace ultradb_test {

inline bool DuckdbHere() {
    const UltraDbResult loaded = UltraDb_LoadDuckdb();
    if (loaded) return true;
    if (std::getenv("ULTRADB_TEST_DUCKDB_REQUIRED") != nullptr)
        throw Failure{"DuckDB is required here: " + loaded.message};
    std::printf("         [SKIP] %s\n", loaded.message.c_str());
    return false;
}

inline UltraDbConnectionConfig DuckdbConfig(const std::string& name, const std::string& database = ":memory:") {
    UltraDbConnectionConfig cfg;
    cfg.name     = name;
    cfg.driver   = "duckdb";
    cfg.database = database;
    return cfg;
}

// Registers and opens `cfg` afresh; the test fails when it does not open.
inline void OpenDuckdb(const UltraDbConnectionConfig& cfg) {
    UltraDb_CloseConnection(cfg.name);
    REQUIRE(UltraDb_RegisterConnection(cfg).success);
    const UltraDbResult opened = UltraDb_OpenConnection(cfg.name);
    if (!opened) throw Failure{"DuckDB does not open '" + cfg.database + "': " + opened.message};
}

} // namespace ultradb_test

// Tests/UltraDatabase/test_mssql.h
// Live Microsoft SQL Server and MongoDB connections for the tests that need a
// real server.
//
// SQL Server: ULTRADB_TEST_MSSQL_HOST, _PORT, _USER, _PASSWORD, _DB and
// _ODBC_DRIVER (the ODBC driver to use - "ODBC Driver 18 for SQL Server",
// "FreeTDS"; empty for the driver's own choice).
// MongoDB: ULTRADB_TEST_MONGO_HOST, _PORT, _USER, _PASSWORD and _DB.
//
// Without _DB a test reports SKIP and passes - unless _REQUIRED is set, as it
// is in CI, which turns "could not connect" into a failure, so a server that
// silently went missing cannot make the suite pass by not testing anything.
// A password goes where every server password goes - into UltraVault (a
// memory vault, opened here), the connection naming its key - never into the
// configuration.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "test_framework.h"

#include <UltraDatabase/UltraDatabase.h>
#include <UltraVault/UltraVault.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace ultradb_test {

inline const char* ServerEnv(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return (v != nullptr && *v != '\0') ? v : fallback;
}

// The vault key holding `password` (an open memory vault), or "" for none.
inline std::string TestPasswordKey(const std::string& key, const std::string& password) {
    if (password.empty()) return {};
    if (!UltraVault::IsAvailable()) {
        UltraVault::Config vc;
        vc.backend = UltraVault::Backend::Memory;
        UltraVault::Initialize(vc);
    }
    UltraVault::Put(key, UltraVault::SecretValue::FromString(password));
    return "vault:" + key;
}

// Registers and opens `cfg`. Returns false when the test should be skipped
// (it prints why); fails the test when a server is required and cannot be
// reached.
inline bool OpenServerTestConnection(UltraDbConnectionConfig cfg, bool required) {
    UltraDb_CloseConnection(cfg.name);
    UltraDbResult registered = UltraDb_RegisterConnection(cfg);
    if (!registered) {
        if (required) std::printf("         %s\n", registered.message.c_str());
        REQUIRE(!required);   // built without the driver's library
        std::printf("         [SKIP] %s\n", registered.message.c_str());
        return false;
    }
    UltraDbResult opened = UltraDb_OpenConnection(cfg.name);
    if (!opened) {
        if (required) {
            std::printf("         %s\n", opened.message.c_str());
            REQUIRE(opened.success);
        }
        std::printf("         [SKIP] %s\n", opened.message.c_str());
        return false;
    }
    return true;
}

inline bool MssqlRequired() { return std::getenv("ULTRADB_TEST_MSSQL_REQUIRED") != nullptr; }

inline UltraDbConnectionConfig MssqlTestConfig(const std::string& name, bool readOnly = false) {
    UltraDbConnectionConfig cfg;
    cfg.name        = name;
    cfg.driver      = "sqlserver";
    cfg.database    = ServerEnv("ULTRADB_TEST_MSSQL_DB", "");
    cfg.host        = ServerEnv("ULTRADB_TEST_MSSQL_HOST", "127.0.0.1");
    cfg.port        = std::atoi(ServerEnv("ULTRADB_TEST_MSSQL_PORT", "1433"));
    cfg.user        = ServerEnv("ULTRADB_TEST_MSSQL_USER", "sa");
    cfg.credentials = TestPasswordKey("ultradb.test.mssql", ServerEnv("ULTRADB_TEST_MSSQL_PASSWORD", ""));
    cfg.tls         = UltraDbTls::Require;   // the test server's certificate is its own
    cfg.readOnly    = readOnly;
    const std::string odbc = ServerEnv("ULTRADB_TEST_MSSQL_ODBC_DRIVER", "");
    if (!odbc.empty()) cfg.options["odbc_driver"] = odbc;
    return cfg;
}

// Registers and opens a SQL Server connection called `name`.
inline bool OpenMssqlTestConnection(const std::string& name, bool readOnly = false) {
    if (*ServerEnv("ULTRADB_TEST_MSSQL_DB", "") == '\0') {
        REQUIRE(!MssqlRequired());
        std::printf("         [SKIP] no SQL Server configured (ULTRADB_TEST_MSSQL_DB)\n");
        return false;
    }
    return OpenServerTestConnection(MssqlTestConfig(name, readOnly), MssqlRequired());
}

inline bool MongoRequired() { return std::getenv("ULTRADB_TEST_MONGO_REQUIRED") != nullptr; }

inline UltraDbConnectionConfig MongoTestConfig(const std::string& name, bool readOnly = false) {
    UltraDbConnectionConfig cfg;
    cfg.name        = name;
    cfg.driver      = "mongodb";
    cfg.database    = ServerEnv("ULTRADB_TEST_MONGO_DB", "");
    cfg.host        = ServerEnv("ULTRADB_TEST_MONGO_HOST", "127.0.0.1");
    cfg.port        = std::atoi(ServerEnv("ULTRADB_TEST_MONGO_PORT", "27017"));
    cfg.user        = ServerEnv("ULTRADB_TEST_MONGO_USER", "");
    cfg.credentials = TestPasswordKey("ultradb.test.mongo", ServerEnv("ULTRADB_TEST_MONGO_PASSWORD", ""));
    cfg.tls         = UltraDbTls::Disable;   // the local test server
    cfg.readOnly    = readOnly;
    if (!cfg.user.empty()) cfg.options["auth_source"] = "admin";
    cfg.options["connect_timeout"] = "5";
    return cfg;
}

// Registers and opens a MongoDB connection called `name`.
inline bool OpenMongoTestConnection(const std::string& name, bool readOnly = false) {
    if (*ServerEnv("ULTRADB_TEST_MONGO_DB", "") == '\0') {
        REQUIRE(!MongoRequired());
        std::printf("         [SKIP] no MongoDB configured (ULTRADB_TEST_MONGO_DB)\n");
        return false;
    }
    return OpenServerTestConnection(MongoTestConfig(name, readOnly), MongoRequired());
}

} // namespace ultradb_test

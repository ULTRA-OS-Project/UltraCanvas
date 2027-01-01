// Tests/UltraDatabase/test_signin.cpp
// Signing in to a live PostgreSQL, MySQL / MariaDB and MongoDB with a user
// name and a password, over TCP, and over TLS where the server offers it.
// The other live tests sign in as the machine's own user or as an
// administrator without a password, which shows neither: the exchange that
// proves a password (SCRAM, MySQL 8's caching_sha2_password - with TLS, and
// without it through the server's RSA key) and the encryption come from the
// client library and the TLS it was built with, and those differ from one
// system's package to the next.
//
// Each test makes its login through the suite's own connection
// (ULTRAFIBU_TEST_PG_*, ULTRADB_TEST_MYSQL_*, ULTRADB_TEST_MONGO_*) and drops
// it again. Without a server it SKIPs as the others do, and also where that
// connection may not make a login, as on CI's Linux PostgreSQL - there the
// tunnel tests sign in with a password.
// Version: 0.1.1
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_mssql.h"
#include "test_mysql.h"
#include "test_pg.h"

#include <UltraDatabase/UltraDatabase.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

// Not ASCII throughout: the library sends the password's bytes as they are.
const char* const kPassword = "s3cret-\xC3\x9C-pass";

// The host to reach over TCP: a socket (a folder, or a file) is this machine.
std::string TcpHost(const std::string& host) { return !host.empty() && host[0] == '/' ? "127.0.0.1" : host; }

std::string FirstValue(const std::string& connection, const std::string& sql, const std::string& column) {
    UltraDbResultSet rs;
    if (!UltraDb_Query(connection, sql, {}, rs) || rs.Empty()) return {};
    return rs.Row(0)[column].AsString();
}

// Opens `cfg` with `password`; the connection stays open on success.
UltraDbResult SignIn(UltraDbConnectionConfig cfg, const std::string& password) {
    cfg.credentials = ultradb_test::TestPasswordKey("ultradb.test.signin", password);
    UltraDb_CloseConnection(cfg.name);
    UltraDbResult r = UltraDb_RegisterConnection(cfg);
    if (r) r = UltraDb_OpenConnection(cfg.name);
    if (!r) std::printf("         %s\n", r.message.c_str());
    return r;
}

// A wrong password is refused, and the message does not repeat it.
void RequireWrongPasswordRefused(const UltraDbConnectionConfig& cfg) {
    const UltraDbResult r = SignIn(cfg, "wr0ng-pass");
    REQUIRE(!r.success);
    REQUIRE(r.message.find("wr0ng-pass") == std::string::npos);
}

} // namespace

TEST(postgres_signs_in_with_a_password) {
    if (!ultradb_test::OpenPgTestConnection("signin_pg_admin")) return;
    UltraDb_Exec("signin_pg_admin", "DROP ROLE IF EXISTS ultradb_signin");
    const UltraDbResult made =
        UltraDb_Exec("signin_pg_admin", std::string("CREATE ROLE ultradb_signin LOGIN PASSWORD '") + kPassword + "'");
    if (!made && made.sqlState == "42501") {
        std::printf("         [SKIP] this PostgreSQL user may not create a role\n");
        return;
    }
    REQUIRE(made.success);

    UltraDbConnectionConfig cfg;
    cfg.name     = "signin_pg";
    cfg.driver   = "postgresql";
    cfg.database = ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_DB", "");
    cfg.host     = TcpHost(ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_HOST", "/var/run/postgresql"));
    cfg.port     = std::atoi(ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_PORT", "5432"));
    cfg.user     = "ultradb_signin";
    cfg.tls      = UltraDbTls::Disable;
    RequireWrongPasswordRefused(cfg);
    REQUIRE(SignIn(cfg, kPassword).success);
    REQUIRE_EQ(FirstValue(cfg.name, "SELECT current_user::text AS u", "u"), std::string("ultradb_signin"));

    if (FirstValue("signin_pg_admin", "SHOW ssl", "ssl") == "on") {
        cfg.tls = UltraDbTls::Require;
        REQUIRE(SignIn(cfg, kPassword).success);
        REQUIRE_EQ(FirstValue(cfg.name, "SELECT ssl::text AS s FROM pg_stat_ssl WHERE pid = pg_backend_pid()", "s"),
                   std::string("true"));
    } else {
        std::printf("         [SKIP] TLS: this PostgreSQL offers none\n");
    }
    UltraDb_CloseConnection(cfg.name);
    REQUIRE(UltraDb_Exec("signin_pg_admin", "DROP ROLE ultradb_signin").success);
    UltraDb_CloseConnection("signin_pg_admin");
}

TEST(mysql_signs_in_with_a_password) {
    if (!ultradb_test::OpenMysqlTestConnection("signin_my_admin")) return;
    UltraDb_Exec("signin_my_admin", "DROP USER IF EXISTS 'ultradb_signin'@'%'");
    REQUIRE(UltraDb_Exec("signin_my_admin",
                         std::string("CREATE USER 'ultradb_signin'@'%' IDENTIFIED BY '") + kPassword + "'").success);

    UltraDbConnectionConfig cfg;
    cfg.name   = "signin_my";
    cfg.driver = ultradb_test::MysqlEnv("ULTRADB_TEST_MYSQL_DRIVER", "mysql");
    cfg.host   = TcpHost(ultradb_test::MysqlEnv("ULTRADB_TEST_MYSQL_HOST", "/run/mysqld/mysqld.sock"));
    cfg.port   = std::atoi(ultradb_test::MysqlEnv("ULTRADB_TEST_MYSQL_PORT", "0"));
    cfg.user   = "ultradb_signin";
    // Without TLS first: once a login succeeded, MySQL has the password's
    // hash and no longer asks for the exchange over its RSA key.
    cfg.tls    = UltraDbTls::Disable;
    RequireWrongPasswordRefused(cfg);
    REQUIRE(SignIn(cfg, kPassword).success);
    REQUIRE(FirstValue(cfg.name, "SELECT CURRENT_USER() AS u", "u").rfind("ultradb_signin@", 0) == 0);

    // MySQL names the certificate it made itself; MariaDB says have_ssl.
    const bool mariaDb = ultradb_test::ServerIsMariaDb("signin_my_admin");
    const bool offered = mariaDb ? FirstValue("signin_my_admin", "SELECT @@have_ssl AS s", "s") == "YES"
                                 : !FirstValue("signin_my_admin", "SELECT @@ssl_cert AS s", "s").empty();
    if (offered) {
        cfg.tls = UltraDbTls::Require;
        REQUIRE(UltraDb_Exec("signin_my_admin", "FLUSH PRIVILEGES").success);   // forgets the hash: the full exchange again
        REQUIRE(SignIn(cfg, kPassword).success);
        UltraDbResultSet rs;
        REQUIRE(UltraDb_Query(cfg.name, "SHOW SESSION STATUS LIKE 'Ssl_cipher'", {}, rs).success && !rs.Empty());
        REQUIRE(!rs.Row(0)["Value"].AsString().empty());
        // A certificate no authority signed is refused when it is to be
        // verified. (MariaDB proves its own one through the password.)
        // Connector/C 3.4 verifies none of a server at exactly "127.0.0.1"
        // or "::1": the same machine is reached by another spelling.
        if (!mariaDb) {
            if (cfg.host == "127.0.0.1" || cfg.host == "::1" || cfg.host == "localhost") cfg.host = "127.1";
            REQUIRE(SignIn(cfg, kPassword).success);
            cfg.tls = UltraDbTls::VerifyFull;
            REQUIRE(!SignIn(cfg, kPassword).success);
        }
    } else {
        std::printf("         [SKIP] TLS: this server offers none\n");
    }
    UltraDb_CloseConnection(cfg.name);
    REQUIRE(UltraDb_Exec("signin_my_admin", "DROP USER 'ultradb_signin'@'%'").success);
    UltraDb_CloseConnection("signin_my_admin");
}

// PARSEC, MariaDB's newest way to sign in (11.6): the client keeps it in a
// plug-in file beside the library, which a package has to bring along. Ubuntu's
// client is older than it, so CI's Linux skips; MSYS2's and Debian 13's have
// it, and the macOS packages' library has it inside.
TEST(mariadb_signs_in_with_parsec) {
    if (!ultradb_test::OpenMysqlTestConnection("signin_my_admin")) return;
    if (!ultradb_test::ServerIsMariaDb("signin_my_admin")) {
        std::printf("         [SKIP] the server is MySQL\n");
        UltraDb_CloseConnection("signin_my_admin");
        return;
    }
    UltraDb_Exec("signin_my_admin", "INSTALL SONAME 'auth_parsec'");   // fails where it already is
    UltraDb_Exec("signin_my_admin", "DROP USER IF EXISTS 'ultradb_parsec'@'%'");
    if (!UltraDb_Exec("signin_my_admin", std::string("CREATE USER 'ultradb_parsec'@'%' IDENTIFIED VIA parsec "
                                                     "USING PASSWORD('") + kPassword + "')")) {
        std::printf("         [SKIP] this server has no PARSEC\n");
        UltraDb_CloseConnection("signin_my_admin");
        return;
    }
    UltraDbConnectionConfig cfg;
    cfg.name   = "signin_parsec";
    cfg.driver = "mariadb";
    cfg.host   = TcpHost(ultradb_test::MysqlEnv("ULTRADB_TEST_MYSQL_HOST", "/run/mysqld/mysqld.sock"));
    cfg.port   = std::atoi(ultradb_test::MysqlEnv("ULTRADB_TEST_MYSQL_PORT", "0"));
    cfg.user   = "ultradb_parsec";
    cfg.tls    = UltraDbTls::Disable;
    const UltraDbResult opened = SignIn(cfg, kPassword);
    if (!opened && opened.message.find("parsec could not be loaded") != std::string::npos) {
        std::printf("         [SKIP] this client library has no PARSEC\n");
    } else {
        REQUIRE(opened.success);
        REQUIRE(FirstValue(cfg.name, "SELECT CURRENT_USER() AS u", "u").rfind("ultradb_parsec@", 0) == 0);
        RequireWrongPasswordRefused(cfg);
    }
    UltraDb_CloseConnection(cfg.name);
    REQUIRE(UltraDb_Exec("signin_my_admin", "DROP USER 'ultradb_parsec'@'%'").success);
    UltraDb_CloseConnection("signin_my_admin");
}

TEST(mongo_signs_in_with_a_password) {
    const bool required = std::getenv("ULTRADB_TEST_MONGO_REQUIRED") != nullptr;
    const std::string database = ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_DB", "");
    if (database.empty()) {
        REQUIRE(!required);
        std::printf("         [SKIP] no MongoDB configured (ULTRADB_TEST_MONGO_DB)\n");
        return;
    }
    UltraDbConnectionConfig cfg;
    cfg.name        = "signin_mongo_admin";
    cfg.driver      = "mongodb";
    cfg.host        = ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_HOST", "127.0.0.1");
    cfg.port        = std::atoi(ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_PORT", "27017"));
    cfg.user        = ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_USER", "");
    cfg.credentials = ultradb_test::TestPasswordKey("ultradb.test.mongo", ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_PASSWORD", ""));
    cfg.database    = database;
    cfg.tls         = UltraDbTls::Disable;
    if (!ultradb_test::OpenServerTestConnection(cfg, required)) return;
    std::string reply;
    UltraDb_DocCommand(cfg.name, R"({"dropUser": "ultradb_signin"})", {}, reply);
    REQUIRE(UltraDb_DocCommand(cfg.name, R"({"createUser": "ultradb_signin", "pwd": ?, "roles": ["read"]})",
                               { kPassword }, reply).success);

    cfg.name = "signin_mongo";
    cfg.user = "ultradb_signin";
    cfg.options["auth_source"] = database;
    RequireWrongPasswordRefused(cfg);
    REQUIRE(SignIn(cfg, kPassword).success);
    REQUIRE(UltraDb_DocCommand(cfg.name, R"({"connectionStatus": 1})", {}, reply).success);
    REQUIRE(reply.find("ultradb_signin") != std::string::npos);
    UltraDb_CloseConnection(cfg.name);
    REQUIRE(UltraDb_DocCommand("signin_mongo_admin", R"({"dropUser": "ultradb_signin"})", {}, reply).success);
    UltraDb_CloseConnection("signin_mongo_admin");
}

// Tests/UltraDatabase/test_duckdb.cpp
// The DuckDB driver (UltraDatabaseDuckdb.h): the finding of its library, its
// lock-down, values of every type, scripts, transactions - a COMMIT that
// saves nothing has to say so -, cursors, cancelling and introspection. The
// splitter, the version rule and the missing library need no DuckDB; the rest
// is skipped without one (test_duckdb.h).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_duckdb.h"

// Not public headers: the splitter and the version rule are driver-internal.
#include "../../UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbApi.h"
#include "../../UltraCanvas/core/UltraDatabase/UltraDatabaseInternal.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraDatabase/UltraDatabasePlugins.h"
#include "UltraDatabase/UltraDatabaseRelay.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <fcntl.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace ultradb_test;
using UltraCanvas::PathToUtf8;
using Code = UltraDbResultCode;
using Clock = std::chrono::steady_clock;

namespace {

std::string Memory(const std::string& tag) {
    OpenDuckdb(DuckdbConfig("duckdb-" + tag));
    return "duckdb-" + tag;
}

// A folder of its own for one test and one run of it, gone with it.
struct Folder {
    explicit Folder(const std::string& tag)
        : path(fs::temp_directory_path() /
               ("ultradb-duckdb-" + tag + "-" +
                std::to_string(std::chrono::system_clock::now().time_since_epoch().count()))) {
        fs::create_directories(path);
    }
    ~Folder() { std::error_code ec; fs::remove_all(path, ec); }
    std::string File(const char* name) const { return PathToUtf8(path / name); }
    fs::path path;
};

void Must(const UltraDbResult& r) { if (!r) throw Failure{r.message}; }
void Exec(const std::string& c, const std::string& sql, const UltraDbParams& params = {}) {
    const UltraDbResult r = UltraDb_Exec(c, sql, params);
    if (!r) throw Failure{sql.substr(0, 80) + ": " + r.message};
}
UltraDbValue One(const std::string& c, const std::string& sql, const UltraDbParams& params = {}) {
    UltraDbResultSet rs;
    const UltraDbResult r = UltraDb_Query(c, sql, params, rs);
    if (!r) throw Failure{sql.substr(0, 120) + ": " + r.message};
    REQUIRE_EQ(rs.Size(), (size_t)1);
    return rs.Row(0)[(size_t)0];
}
std::string Text(const std::string& c, const std::string& sql) { return One(c, sql).AsString(); }

} // namespace

// ===== WITHOUT THE LIBRARY =====

TEST(duckdb_split_statements) {
    using V = std::vector<std::string>;
    auto split = [](const char* sql) { return ultradb_internal::DuckdbStatements(sql); };
    REQUIRE(split("SELECT 1; SELECT 2 ;") == (V{"SELECT 1", "SELECT 2"}));
    REQUIRE(split("  ; ;; -- only this\n /* a /* b */ ; */ ") == V{});
    REQUIRE(split("SELECT ';', \"a;b\", $$x;y$$, $t$;$t$, E'\\';'; SELECT 2") ==
            (V{"SELECT ';', \"a;b\", $$x;y$$, $t$;$t$, E'\\';'", "SELECT 2"}));
    REQUIRE(split("SELECT 1 -- one; two\n; /* three; */ SELECT 4") ==
            (V{"SELECT 1 -- one; two", "/* three; */ SELECT 4"}));
    // BEGIN and CASE are no brackets here, as they are in a PostgreSQL CREATE.
    REQUIRE(split("CREATE TABLE t(begin DATE); SELECT 1").size() == 2);
}

TEST(duckdb_version_rule) {
    using ultradb_internal::DuckdbVersionFits;
    for (const char* fits : {"v1.4.0", "v1.4.4", "v1.5.6", "v2.0.1", "v2.1.0-dev42", "v10.0.0", "1.4.0"})
        REQUIRE(DuckdbVersionFits(fits));
    for (const char* old : {"v1.3.2", "v1.2.2", "v0.10.3"}) REQUIRE(!DuckdbVersionFits(old));
    // Built from DuckDB's sources without a release's name: not refused.
    for (const char* unknown : {"", "v0.0.1-dev12", "a1b2c3d4"}) REQUIRE(DuckdbVersionFits(unknown));
}

TEST(duckdb_is_a_driver_of_every_build) {
    const auto drivers = UltraDatabase_GetSupportedDrivers();
    REQUIRE(std::find(drivers.begin(), drivers.end(), "duckdb") != drivers.end());
}

// Before any test loads the library: a loaded one is not looked for again.
TEST(duckdb_missing_library_is_said_with_where) {
    REQUIRE(UltraDb_DuckdbVersion().empty());
    const Folder folder("missing");
    auto refused = [&](const std::string& path) {
        REQUIRE(UltraDb_SetDuckdbLibrary(path).success);
        const UltraDbResult loaded = UltraDb_LoadDuckdb();
        REQUIRE(loaded.code == Code::DriverNotFound);
        REQUIRE(loaded.message.find("ultradb-duckdb-missing") != std::string::npos);
        // A connection says the same, and can be tried again.
        UltraDb_CloseConnection("duckdb-missing");
        REQUIRE(UltraDb_RegisterConnection(DuckdbConfig("duckdb-missing")).success);
        const UltraDbResult opened = UltraDb_OpenConnection("duckdb-missing");
        REQUIRE(opened.code == Code::DriverNotFound);
        REQUIRE_EQ(opened.message, loaded.message);
    };
    refused(folder.File("nowhere/libduckdb.so"));   // no such file
    refused(PathToUtf8(folder.path));               // a folder without one
    std::ofstream(folder.path / "libduckdb.so") << "not a library";
    refused(folder.File("libduckdb.so"));
    UltraDb_CloseConnection("duckdb-missing");
    REQUIRE(UltraDb_SetDuckdbLibrary("").success);
}

// ===== THE LIBRARY =====

TEST(duckdb_loads_and_stays) {
    if (!DuckdbHere()) return;
    std::printf("         DuckDB %s\n", UltraDb_DuckdbVersion().c_str());
    REQUIRE(!UltraDb_DuckdbVersion().empty());
    REQUIRE(UltraDb_SetDuckdbLibrary("/elsewhere").code == Code::Misuse);
    const std::string c = Memory("loads");
    REQUIRE_EQ(Text(c, "SELECT version()"), UltraDb_DuckdbVersion());
    UltraDb_CloseConnection(c);
}

// ===== VALUES =====

TEST(duckdb_values_come_back_as_what_holds_them) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("values");
    auto is = [&](const char* sql, UltraDbType type, const std::string& text) {
        const UltraDbValue v = One(c, std::string("SELECT ") + sql);
        if (v.Type() != type || v.AsString() != text)
            throw Failure{std::string(sql) + " came back as '" + v.AsString() + "', type " +
                          std::to_string(static_cast<int>(v.Type()))};
    };
    using T = UltraDbType;
    is("NULL", T::Null, "");
    is("NULL::DATE", T::Null, "");
    is("true", T::Boolean, "true");
    is("(-128)::TINYINT", T::Int, "-128");
    is("(-32768)::SMALLINT", T::Int, "-32768");
    is("(-2147483648)::INTEGER", T::Int, "-2147483648");
    is("(-9223372036854775808)::BIGINT", T::Int, "-9223372036854775808");
    is("255::UTINYINT", T::Int, "255");
    is("65535::USMALLINT", T::Int, "65535");
    is("4294967295::UINTEGER", T::Int, "4294967295");
    // A whole number is an Int while it fits one, exact text past that.
    is("9223372036854775807::UBIGINT", T::Int, "9223372036854775807");
    is("18446744073709551615::UBIGINT", T::Text, "18446744073709551615");
    is("sum(range::INTEGER) FROM range(5)", T::Int, "10");
    is("(-9223372036854775808)::HUGEINT", T::Int, "-9223372036854775808");
    is("9223372036854775808::HUGEINT", T::Text, "9223372036854775808");
    is("(-9223372036854775809)::HUGEINT", T::Text, "-9223372036854775809");
    is("(-170141183460469231731687303715884105728)::HUGEINT", T::Text, "-170141183460469231731687303715884105728");
    is("7::UHUGEINT", T::Int, "7");
    is("340282366920938463463374607431768211455::UHUGEINT", T::Text, "340282366920938463463374607431768211455");
    // A FLOAT is the number it shows, not its four bytes widened.
    is("0.1::FLOAT", T::Double, "0.1");
    is("(-3.4028235e38)::FLOAT", T::Double, "-3.4028235e+38");
    is("16777217::FLOAT", T::Double, "16777216");
    is("1.5e-30::FLOAT", T::Double, "1.5e-30");
    is("'nan'::FLOAT", T::Double, "NaN");
    is("0.1::DOUBLE", T::Double, "0.1");
    is("'-infinity'::DOUBLE", T::Double, "-Infinity");
    // Every size a DECIMAL is held in.
    is("(-0.05)::DECIMAL(4,2)", T::Text, "-0.05");
    is("12345.67::DECIMAL(9,2)", T::Text, "12345.67");
    is("(-1234567890123.45)::DECIMAL(18,2)", T::Text, "-1234567890123.45");
    is("'-9.9999999999999999999999999999999999999'::DECIMAL(38,37)", T::Text,
       "-9.9999999999999999999999999999999999999");
    is("0.00::DECIMAL(5,2)", T::Text, "0.00");
    is("42::DECIMAL(18,0)", T::Text, "42");
    is("'h\xC3\xA9llo, longer than twelve bytes'", T::Text, "h\xC3\xA9llo, longer than twelve bytes");
    is("''", T::Text, "");
    is("'a' || chr(0) || 'b'", T::Text, std::string("a\0b", 3));
    is("'\\x00\\xFFlonger than twelve'::BLOB", T::Blob, std::string("\0\xFF" "longer than twelve", 20));
    is("DATE '2026-02-28'", T::Text, "2026-02-28");
    is("DATE '0044-03-15 (BC)'", T::Text, "0044-03-15 (BC)");
    is("'infinity'::DATE", T::Text, "infinity");
    is("TIME '23:59:59.5'", T::Text, "23:59:59.5");
    is("TIMESTAMP '2026-02-28 12:34:56.789'", T::Text, "2026-02-28 12:34:56.789");
    is("TIMESTAMP_S '2026-02-28 12:34:56'", T::Text, "2026-02-28 12:34:56");
    is("TIMESTAMP_MS '2026-02-28 12:34:56.789'", T::Text, "2026-02-28 12:34:56.789");
    is("TIMESTAMP_NS '2026-02-28 12:34:56.123456789'", T::Text, "2026-02-28 12:34:56.123456789");
    is("TIMESTAMPTZ '2026-02-28 12:00:00+02'", T::Text, "2026-02-28 10:00:00+00");   // UTC
    is("'12:00:00+02'::TIMETZ", T::Text, "12:00:00+02");
    is("'sad'::ENUM('ok', 'sad')", T::Text, "sad");
    is("'{\"a\": [1, 2]}'::JSON", T::Text, "{\"a\": [1, 2]}");
    UltraDb_CloseConnection(c);
}

// What has no engine-neutral type reads as DuckDB itself writes it: the
// driver's text against a cast's, for each type and for each inside the others.
TEST(duckdb_other_values_read_as_duckdb_writes_them) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("nested");
    const char* values[] = {
        "INTERVAL '1 year 2 months -3 days 04:05:06.5'",
        "'a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11'::UUID", "'00000000-0000-0000-0000-000000000000'::UUID",
        "'ffffffff-ffff-ffff-ffff-ffffffffffff'::UUID",
        "'1010110'::BIT", "'1'::BIT", "'0110100101101001011010010110100101101001011010010110100101101001'::BIT",
        "'123456789012345678901234567890123456789012345678901234567890'::BIGNUM", "'0'::BIGNUM",
        "'-98765432109876543210987654321098765432109876543210'::BIGNUM", "'-1'::BIGNUM", "'255'::BIGNUM",
        "[1, 2, NULL, 4]", "[]::INTEGER[]", "[[1, 2], [], NULL, [3]]", "['a', 'it''s, [x]', '', NULL]",
        "[1.5, -2.25]::DECIMAL(9,2)[]", "[true, false]", "[DATE '2026-01-01', NULL]",
        "[TIMESTAMP '2026-01-01 10:00:00.25']", "[TIME '10:00:00']", "['x'::ENUM('x', 'y'), 'y']",
        "[1, 2, 3]::INTEGER[3]", "[[1, 2], [3, 4]]::INTEGER[2][2]", "['a', NULL]::VARCHAR[2]",
        "{'a': 1, 'b': 'two', 'c': [3, 4], 'd': {'e': NULL}}", "{'big id': 1::BIGINT, 'x': 2.5::DOUBLE, 'f': 0.1::FLOAT}",
        "MAP {'one': 1, 'two': 2}", "MAP {1: ['a'], 2: NULL}", "MAP {}::MAP(VARCHAR, INTEGER)",
        "union_value(num := 5)::UNION(num INTEGER, str VARCHAR)",
        "union_value(str := 'five')::UNION(num INTEGER, str VARCHAR)",
        "union_value(num := NULL)::UNION(num INTEGER, str VARCHAR)",
        "[union_value(a := 1::TINYINT)::UNION(a TINYINT, b UINTEGER), union_value(b := 7::UINTEGER), NULL]",
        "union_value(j := '{\"a\": 1}'::JSON)::UNION(j JSON, n INTEGER)",
        "['ab'::BLOB, '\\x00\\xFF'::BLOB]", "['1010'::BIT]", "[12345678901234567890::HUGEINT, -1::HUGEINT]",
        "[7::UBIGINT, 18446744073709551615::UBIGINT]", "[INTERVAL 1 DAY]", "['12'::BIGNUM, '-12'::BIGNUM]",
        "['a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11'::UUID]",
    };
    for (const char* value : values) {
        UltraDbResultSet rs;
        Must(UltraDb_Query(c, std::string("SELECT v, v::VARCHAR AS t, typeof(v) AS k FROM (SELECT ") + value + " AS v)", {}, rs));
        if (rs.Row(0)["v"].Type() != UltraDbType::Text || rs.Row(0)["v"].AsString() != rs.Row(0)["t"].AsString())
            throw Failure{std::string(value) + " reads '" + rs.Row(0)["v"].AsString() + "', DuckDB writes '" +
                          rs.Row(0)["t"].AsString() + "'"};
        // The declared type is DuckDB's name for it, but for an enumeration's list.
        const std::string named = rs.ColumnInfo()[0].declaredType;
        const std::string said  = rs.Row(0)["k"].AsString();
        if (said.find("ENUM") == std::string::npos && said.find('"') == std::string::npos) REQUIRE_EQ(named, said);
    }
    // Rows past the first of a vector, with NULLs between: offsets count.
    for (const char* value : {
             "CASE WHEN i % 3 = 0 THEN NULL ELSE {'n': i, 'l': [i, i + 1, NULL], 'm': MAP {i: 'x' || i}} END",
             "{'a': [i, -i]::BIGINT[2], 'l': CASE WHEN i % 3 = 0 THEN NULL ELSE [[i], [i, i]] END}"}) {
        UltraDbResultSet rs;
        Must(UltraDb_Query(c, std::string("SELECT v, v::VARCHAR AS t FROM (SELECT ") + value +
                              " AS v FROM range(5000) AS r(i))", {}, rs));
        REQUIRE_EQ(rs.Size(), (size_t)5000);
        for (const auto& row : rs) {
            REQUIRE(row["v"].IsNull() == row["t"].IsNull());
            REQUIRE_EQ(row["v"].AsString(), row["t"].AsString());
        }
    }
    UltraDb_CloseConnection(c);
}

TEST(duckdb_unreadable_types_are_an_error_naming_the_column) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("unreadable");
    UltraDbResultSet rs;
    const UltraDbResult r = UltraDb_Query(c, "SELECT 1 AS a, 42::VARIANT AS odd", {}, rs);
    if (r.code == Code::QueryFailed) {   // a DuckDB before the type
        std::printf("         [SKIP] no VARIANT in DuckDB %s\n", UltraDb_DuckdbVersion().c_str());
    } else {
        REQUIRE(r.code == Code::Unsupported);
        REQUIRE(r.message.find("'odd'") != std::string::npos);
        REQUIRE(rs.Empty());
        REQUIRE_EQ(Text(c, "SELECT 42::VARIANT::VARCHAR"), std::string("42"));   // as it advises
    }
    UltraDb_CloseConnection(c);
}

TEST(duckdb_binds_every_type) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("bind");
    Exec(c, "CREATE TABLE t(b BOOLEAN, i BIGINT, d DOUBLE, s VARCHAR, x BLOB, day DATE, m DECIMAL(10,2), u UUID)");
    const std::vector<uint8_t> bytes = {0, 1, 0xFF, 0};
    Exec(c, "INSERT INTO t VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
         {true, std::numeric_limits<int64_t>::min(), 0.1, std::string("it's\0;?", 7), bytes, "2026-02-28", "12.30",
          "a0eebc99-9c0b-4ef8-bb6d-6bb9bd380a11"});
    Exec(c, "INSERT INTO t VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
         {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr});
    UltraDbResultSet rs;
    Must(UltraDb_Query(c, "SELECT * FROM t WHERE i IS NOT NULL", {}, rs));
    const UltraDbRow& row = rs.Row(0);
    REQUIRE(row["b"].AsBool());
    REQUIRE_EQ(row["i"].AsInt64(), std::numeric_limits<int64_t>::min());
    REQUIRE_EQ(row["d"].AsDouble(), 0.1);
    REQUIRE_EQ(row["s"].AsString(), std::string("it's\0;?", 7));
    REQUIRE(row["x"].Type() == UltraDbType::Blob && row["x"].AsBlob() == bytes);
    REQUIRE_EQ(row["day"].AsString(), std::string("2026-02-28"));
    REQUIRE_EQ(row["m"].AsString(), std::string("12.30"));
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t WHERE i IS NULL AND x IS NULL").AsInt64(), (int64_t)1);
    // Text against a column of another type is read as that type.
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t WHERE day > ? AND day <= ?", {"2026-02-27", "2026-02-28"}).AsInt64(), (int64_t)1);

    UltraDbResult r = UltraDb_Exec(c, "INSERT INTO t(i) VALUES (?)", {1, 2});
    REQUIRE(r.code == Code::InvalidArgument);
    r = UltraDb_Exec(c, "INSERT INTO t(i, s) VALUES (?, ?)", {1});
    REQUIRE(r.code == Code::InvalidArgument);
    r = UltraDb_Exec(c, "INSERT INTO t(s) VALUES (?)", {std::string("\xFF\xFE")});
    REQUIRE(r.code == Code::InvalidArgument);
    REQUIRE(r.message.find("UTF-8") != std::string::npos);
    r = UltraDb_Exec(c, std::string("SELECT 1\0; DROP TABLE t", 23));
    REQUIRE(r.code == Code::InvalidArgument);   // not the part before the NUL
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)2);
    UltraDb_CloseConnection(c);
}

// ===== STATEMENTS =====

TEST(duckdb_batch_reports_every_statement) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("batch");
    std::vector<UltraDbStatementResult> out;
    Must(UltraDb_ExecBatch(c,
        "CREATE TABLE t(a INTEGER, b VARCHAR);\n"
        "INSERT INTO t VALUES (1, 'x;y'), (2, 'z'); -- two\n"
        "UPDATE t SET b = 'w' WHERE a = 2;\n"
        "SELECT a, b FROM t ORDER BY a;\n"
        "DELETE FROM t WHERE a > 0 RETURNING a;", out));
    REQUIRE_EQ(out.size(), (size_t)5);
    REQUIRE(!out[0].returnsRows);
    REQUIRE_EQ(out[0].result.affectedRows, (int64_t)0);
    REQUIRE_EQ(out[1].sql, std::string("INSERT INTO t VALUES (1, 'x;y'), (2, 'z')"));
    REQUIRE_EQ(out[1].result.affectedRows, (int64_t)2);
    REQUIRE_EQ(out[2].result.affectedRows, (int64_t)1);
    REQUIRE(out[3].returnsRows);
    REQUIRE_EQ(out[3].rows.Size(), (size_t)2);
    REQUIRE_EQ(out[3].rows.Row(1)["b"].AsString(), std::string("w"));
    REQUIRE(out[4].returnsRows);
    REQUIRE_EQ(out[4].result.affectedRows, (int64_t)2);

    // Stops at the first that fails; what came before it stays done.
    const UltraDbResult r = UltraDb_ExecBatch(c, "INSERT INTO t VALUES (7, ''); SELEC 1; INSERT INTO t VALUES (8, '')", out);
    REQUIRE(r.code == Code::QueryFailed);
    REQUIRE_EQ(out.size(), (size_t)2);
    REQUIRE_EQ(out[1].sql, std::string("SELEC 1"));
    REQUIRE_EQ(One(c, "SELECT sum(a) FROM t").AsInt64(), (int64_t)7);

    // A script through Query: the last statement's rows. An empty one is no error.
    REQUIRE_EQ(One(c, "SELECT 1; SELECT 2 AS two").AsInt64(), (int64_t)2);
    Exec(c, " -- nothing\n ;");
    // One statement here, two for an older DuckDB, which first makes a type.
    UltraDbResultSet rs;
    Must(UltraDb_Query(c, "PIVOT (SELECT 1 AS a, 'p' AS k UNION ALL SELECT 2, 'q') ON k USING sum(a)", {}, rs));
    REQUIRE_EQ(rs.Size(), (size_t)1);
    REQUIRE_EQ(rs.Columns().size(), (size_t)2);
    REQUIRE_EQ(rs.Row(0)["q"].AsInt64(), (int64_t)2);
    // And a result without rows still has its columns.
    Must(UltraDb_Query(c, "SELECT a, b FROM t WHERE false", {}, rs));
    REQUIRE_EQ(rs.Columns().size(), (size_t)2);
    REQUIRE_EQ(rs.ColumnInfo()[1].declaredType, std::string("VARCHAR"));
    UltraDb_CloseConnection(c);
}

TEST(duckdb_prepared_statements) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("prepared");
    Exec(c, "CREATE TABLE t(a INTEGER, b VARCHAR)");
    UltraDbResult err;
    const UltraDbHandle insert = UltraDb_Prepare(c, "INSERT INTO t VALUES (?, ?)", &err);
    Must(err);
    for (int i = 0; i < 100; ++i) Must(UltraDb_ExecPrepared(insert, {i, "row " + std::to_string(i)}));
    REQUIRE(UltraDb_ExecPrepared(insert, {"not a number", "x"}).code == Code::TypeMismatch);
    REQUIRE(UltraDb_ExecPrepared(insert, {1}).code == Code::InvalidArgument);
    Must(UltraDb_ExecPrepared(insert, {"100", nullptr}));   // another type, and NULL
    const UltraDbHandle query = UltraDb_Prepare(c, "SELECT count(*) AS n, ? AS echo FROM t WHERE a >= ?", &err);
    Must(err);
    UltraDbResultSet rs;
    Must(UltraDb_QueryPrepared(query, {"text", 50}, rs));
    REQUIRE_EQ(rs.Row(0)["n"].AsInt64(), (int64_t)51);
    REQUIRE_EQ(rs.Row(0)["echo"].AsString(), std::string("text"));
    // The table changed under it.
    Exec(c, "ALTER TABLE t ADD COLUMN extra INTEGER DEFAULT 5");
    Must(UltraDb_QueryPrepared(query, {7, 100}, rs));
    REQUIRE_EQ(rs.Row(0)["echo"].AsInt64(), (int64_t)7);
    REQUIRE(!UltraDb_ExecPrepared(insert, {1, "x"}).success);   // three columns now
    // Kept past its connection's name, as with every engine.
    UltraDb_CloseConnection(c);
    Must(UltraDb_QueryPrepared(query, {1, 0}, rs));
    REQUIRE_EQ(rs.Row(0)["n"].AsInt64(), (int64_t)101);
    UltraDb_Finalize(insert);
    UltraDb_Finalize(query);
    REQUIRE(UltraDb_Prepare("duckdb-none", "SELECT 1", &err) == UltraDbInvalidHandle);
}

TEST(duckdb_errors_are_told_apart) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("errors");
    Exec(c, "CREATE TABLE p(id INTEGER PRIMARY KEY); CREATE TABLE t(a INTEGER UNIQUE, b INTEGER NOT NULL,"
            " c INTEGER CHECK (c > 0), p INTEGER REFERENCES p(id)); INSERT INTO t VALUES (1, 1, 1, NULL)");
    auto code = [&](const char* sql) { return UltraDb_Exec(c, sql).code; };
    REQUIRE(code("INSERT INTO t VALUES (1, 1, 1, NULL)") == Code::ConstraintViolation);   // unique
    REQUIRE(code("INSERT INTO t VALUES (2, NULL, 1, NULL)") == Code::ConstraintViolation);
    REQUIRE(code("INSERT INTO t VALUES (2, 1, 0, NULL)") == Code::ConstraintViolation);   // check
    REQUIRE(code("INSERT INTO t VALUES (2, 1, 1, 9)") == Code::ConstraintViolation);      // foreign key
    REQUIRE(code("INSERT INTO t VALUES ('x', 1, 1, NULL)") == Code::TypeMismatch);
    REQUIRE(code("SELECT * FROM nowhere") == Code::QueryFailed);
    REQUIRE(code("SELEC") == Code::QueryFailed);
    const UltraDbResult r = UltraDb_Exec(c, "SELECT nosuch FROM t");
    REQUIRE(r.message.find("nosuch") != std::string::npos);
    REQUIRE_EQ(r.driver, std::string("duckdb"));
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)1);
    UltraDb_CloseConnection(c);
}

// ===== TRANSACTIONS =====

TEST(duckdb_transactions_commit_and_roll_back) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("tx");
    Exec(c, "CREATE TABLE t(a INTEGER)");
    UltraDbResult err;
    UltraDbHandle tx = UltraDb_Begin(c, &err);
    Must(err);
    Must(UltraDb_ExecInTx(tx, "INSERT INTO t VALUES (?)", {1}));
    UltraDbResultSet rs;
    Must(UltraDb_QueryInTx(tx, "SELECT count(*) AS n FROM t", {}, rs));
    REQUIRE_EQ(rs.Row(0)["n"].AsInt64(), (int64_t)1);
    Must(UltraDb_Commit(tx));
    tx = UltraDb_Begin(c, &err);
    Must(UltraDb_ExecInTx(tx, "INSERT INTO t VALUES (?)", {2}));
    Must(UltraDb_Rollback(tx));
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)1);

    std::vector<UltraDbMigration> steps = {{1, "notes", "CREATE TABLE notes(id INTEGER PRIMARY KEY, body VARCHAR)"},
                                           {2, "stars", "ALTER TABLE notes ADD COLUMN stars INTEGER; INSERT INTO notes VALUES (1, 'a', 5)"}};
    Must(UltraDb_Migrate(c, steps));
    Must(UltraDb_Migrate(c, steps));   // applied once
    int version = 0;
    Must(UltraDb_GetSchemaVersion(c, version));
    REQUIRE_EQ(version, 2);
    steps.push_back({3, "broken", "CREATE TABLE half(a INTEGER); INSERT INTO nowhere VALUES (1)"});
    REQUIRE(!UltraDb_Migrate(c, steps).success);
    Must(UltraDb_GetSchemaVersion(c, version));
    REQUIRE_EQ(version, 2);
    REQUIRE_EQ(One(c, "SELECT count(*) FROM duckdb_tables() WHERE table_name = 'half'").AsInt64(), (int64_t)0);
    UltraDb_CloseConnection(c);
}

// 1.5 does this by changing a setting, which the driver's lock has to let it.
TEST(duckdb_adds_a_column_with_a_computed_default_in_a_transaction) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("computed");
    Must(UltraDb_Migrate(c, {{1, "table", "CREATE TABLE t(a INTEGER); INSERT INTO t VALUES (1)"},
                             {2, "made", "ALTER TABLE t ADD COLUMN made TIMESTAMP DEFAULT now()"},
                             {3, "list", "ALTER TABLE t ADD COLUMN l INTEGER[] DEFAULT [1, 2]"}}));
    REQUIRE_EQ(One(c, "SELECT l::VARCHAR FROM t WHERE made IS NOT NULL").AsString(), std::string("[1, 2]"));
    REQUIRE(!UltraDb_Exec(c, "SET threads = 2").success);
    UltraDb_CloseConnection(c);
}

// DuckDB answers the COMMIT of a transaction it gave up with success, and has
// saved nothing: the caller has to hear of it.
TEST(duckdb_commit_after_a_failure_says_nothing_was_saved) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("tx-lost");
    Exec(c, "CREATE TABLE t(a INTEGER PRIMARY KEY)");
    UltraDbResult err;
    const UltraDbHandle tx = UltraDb_Begin(c, &err);
    Must(UltraDb_ExecInTx(tx, "INSERT INTO t VALUES (?)", {1}));
    REQUIRE(UltraDb_ExecInTx(tx, "INSERT INTO t VALUES (?)", {1}).code == Code::ConstraintViolation);
    const UltraDbResult lost = UltraDb_Commit(tx);
    REQUIRE(lost.code == Code::ConstraintViolation);
    REQUIRE(lost.message.find("nothing was committed") != std::string::npos);
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)0);

    // The same in SQL text, whatever its spelling.
    for (const char* commit : {"COMMIT", " /* done */ commit", "-- x\nEND TRANSACTION"}) {
        Exec(c, "BEGIN; INSERT INTO t VALUES (5)");
        REQUIRE(!UltraDb_Exec(c, "INSERT INTO t VALUES (5)").success);
        REQUIRE(!UltraDb_Exec(c, commit).success);
        REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)0);   // and the session goes on
    }
    // A failure DuckDB does not end the transaction for keeps its work.
    Exec(c, "BEGIN; INSERT INTO t VALUES (6)");
    REQUIRE(UltraDb_Exec(c, "INSERT INTO t VALUES (?)", {1, 2}).code == Code::InvalidArgument);
    Exec(c, "COMMIT");
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)1);
    // Some end it with one DuckDB and not with another (a name it does not
    // know: 2.0 does, 1.5 does not). COMMIT's answer is what was saved.
    Exec(c, "BEGIN; INSERT INTO t VALUES (7)");
    REQUIRE(!UltraDb_Exec(c, "SELECT nosuch").success);
    const bool saved = UltraDb_Exec(c, "COMMIT").success;
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t WHERE a = 7").AsInt64(), (int64_t)(saved ? 1 : 0));
    Exec(c, "DELETE FROM t WHERE a = 7");
    // Rolled back after a failure: no complaint.
    Exec(c, "BEGIN; DELETE FROM t");
    REQUIRE(!UltraDb_Exec(c, "SELECT nosuch").success);
    Exec(c, "ROLLBACK");
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)1);
    REQUIRE(!UltraDb_Exec(c, "COMMIT").success);   // none open
    UltraDb_CloseConnection(c);
}

// Two connections on one file: two of the same database, not two that
// overwrite each other - and a row both change is Busy, never lost.
TEST(duckdb_two_connections_share_a_file) {
    if (!DuckdbHere()) return;
    const Folder folder("shared");
    OpenDuckdb(DuckdbConfig("duckdb-a", folder.File("shop.duckdb")));
    fs::create_directories(folder.path / "sub");
    OpenDuckdb(DuckdbConfig("duckdb-b", PathToUtf8(folder.path / "sub" / ".." / "." / "shop.duckdb")));   // spelled otherwise
    Exec("duckdb-a", "CREATE TABLE n(id INTEGER PRIMARY KEY, v INTEGER); INSERT INTO n VALUES (1, 5)");
    REQUIRE_EQ(One("duckdb-b", "SELECT v FROM n").AsInt64(), (int64_t)5);

    UltraDbResult err;
    const UltraDbHandle a = UltraDb_Begin("duckdb-a", &err);
    const UltraDbHandle b = UltraDb_Begin("duckdb-b", &err);
    UltraDbResultSet rs;
    Must(UltraDb_QueryInTx(b, "SELECT v FROM n" + UltraDb_RowLockSuffix("duckdb-b"), {}, rs));
    Must(UltraDb_ExecInTx(a, "UPDATE n SET v = v + 1", {}));
    REQUIRE(UltraDb_ExecInTx(b, "UPDATE n SET v = v + 1", {}).code == Code::Busy);
    Must(UltraDb_Commit(a));
    REQUIRE(UltraDb_Commit(b).code == Code::Busy);   // so a caller that retries on Busy does

    // One key, seen as taken only by the second COMMIT.
    Exec("duckdb-a", "BEGIN; INSERT INTO n VALUES (2, 0)");
    Exec("duckdb-b", "BEGIN; INSERT INTO n VALUES (2, 0)");
    Exec("duckdb-a", "COMMIT");
    REQUIRE(UltraDb_Exec("duckdb-b", "COMMIT").code == Code::ConstraintViolation);
    Exec("duckdb-b", "BEGIN; ROLLBACK");   // that ended it
    REQUIRE_EQ(One("duckdb-b", "SELECT v FROM n WHERE id = 1").AsInt64(), (int64_t)6);

    // One file, one set of options.
    UltraDbConnectionConfig other = DuckdbConfig("duckdb-c", folder.File("shop.duckdb"));
    other.options["threads"] = "1";
    UltraDb_RegisterConnection(other);
    REQUIRE(UltraDb_OpenConnection("duckdb-c").code == Code::ConnectionFailed);
    for (const char* name : {"duckdb-a", "duckdb-b", "duckdb-c"}) UltraDb_CloseConnection(name);
    // Closed for good: the log written into the file, and gone.
    REQUIRE(fs::exists(folder.path / "shop.duckdb"));
    REQUIRE(!fs::exists(folder.path / "shop.duckdb.wal"));
}

// ===== OPENING =====

TEST(duckdb_refuses_what_it_cannot_open) {
    if (!DuckdbHere()) return;
    const Folder folder("open");
    auto opens = [&](const UltraDbConnectionConfig& cfg) {
        UltraDb_CloseConnection(cfg.name);
        REQUIRE(UltraDb_RegisterConnection(cfg).success);
        const UltraDbResult r = UltraDb_OpenConnection(cfg.name);
        UltraDb_CloseConnection(cfg.name);
        return r.code;
    };
    UltraDbConnectionConfig cfg = DuckdbConfig("duckdb-open");
    cfg.readOnly = true;
    REQUIRE(opens(cfg) == Code::InvalidArgument);        // an empty database for ever
    cfg.database = folder.File("none.duckdb");
    REQUIRE(opens(cfg) == Code::ConnectionFailed);       // read-only, and not there
    cfg.readOnly = false;
    cfg.database = folder.File("no/such/folder.duckdb");
    REQUIRE(opens(cfg) == Code::ConnectionFailed);
    std::ofstream(folder.path / "text.duckdb") << "this is no database";
    cfg.database = folder.File("text.duckdb");
    REQUIRE(opens(cfg) == Code::ConnectionFailed);
    cfg = DuckdbConfig("duckdb-open");
    cfg.options["no_such_setting"] = "1";
    REQUIRE(opens(cfg) == Code::InvalidArgument);
    cfg.options = {{"threads", "many"}};
    REQUIRE(opens(cfg) == Code::InvalidArgument);
    cfg.options.clear();
    cfg.encryptionKey = std::make_shared<UltraCryptSecureBuffer>(32);
    REQUIRE(opens(cfg) == Code::Unsupported);            // never written unencrypted instead

    const std::string file = folder.File("\xC3\xBC\xE0\xB8\x81.duckdb");   // any name
    OpenDuckdb(DuckdbConfig("duckdb-open", file));
    Exec("duckdb-open", "CREATE TABLE t(a INTEGER); INSERT INTO t VALUES (3)");
    UltraDb_CloseConnection("duckdb-open");
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(file)));
    cfg = DuckdbConfig("duckdb-open", file);
    cfg.readOnly = true;
    OpenDuckdb(cfg);
    REQUIRE_EQ(One("duckdb-open", "SELECT a FROM t").AsInt64(), (int64_t)3);
    REQUIRE(!UltraDb_Exec("duckdb-open", "INSERT INTO t VALUES (4)").success);
    UltraDb_CloseConnection("duckdb-open");
}

#if !defined(_WIN32)
TEST(duckdb_file_open_in_another_process_is_busy) {
    if (!DuckdbHere()) return;
    const Folder folder("locked");
    const std::string file = folder.File("held.duckdb");
    OpenDuckdb(DuckdbConfig("duckdb-held", file));
    Exec("duckdb-held", "CREATE TABLE t(a INTEGER)");
    UltraDb_CloseConnection("duckdb-held");
    int ready[2], done[2];
    REQUIRE(pipe(ready) == 0 && pipe(done) == 0);
    const pid_t child = fork();
    if (child == 0) {   // the lock DuckDB takes, by hand; only system calls after a fork
        const int fd = open(file.c_str(), O_RDWR);
        struct flock lock {};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        char c = fcntl(fd, F_SETLK, &lock) == 0 ? 'y' : 'n';
        (void)!write(ready[1], &c, 1);
        (void)!read(done[0], &c, 1);
        _exit(0);
    }
    char locked = 0;
    REQUIRE(read(ready[0], &locked, 1) == 1);
    REQUIRE_EQ(locked, 'y');
    REQUIRE(UltraDb_RegisterConnection(DuckdbConfig("duckdb-held", file)).success);
    const UltraDbResult refused = UltraDb_OpenConnection("duckdb-held");
    REQUIRE(write(done[1], "x", 1) == 1);
    int status = 0;
    waitpid(child, &status, 0);
    for (int fd : {ready[0], ready[1], done[0], done[1]}) close(fd);
    REQUIRE(refused.code == Code::Busy);
    Must(UltraDb_OpenConnection("duckdb-held"));   // and free again
    UltraDb_CloseConnection("duckdb-held");
}
#endif

// ===== LOCKED DOWN =====

TEST(duckdb_sql_reaches_nothing_but_its_database) {
    if (!DuckdbHere()) return;
    const Folder folder("locked-down");
    std::ofstream(folder.path / "secret.csv") << "a\n1\n";
    const std::string file = folder.File("app.duckdb");
    OpenDuckdb(DuckdbConfig("duckdb-shut", file));
    const std::string in = PathToUtf8(folder.path) + "/";
    for (const std::string& sql : {
             "SELECT * FROM read_csv('" + in + "secret.csv')", "SELECT * FROM '" + in + "secret.csv'",
             "SELECT * FROM read_text('" + in + "secret.csv')", "SELECT * FROM glob('" + in + "*')",
             "COPY (SELECT 1) TO '" + in + "out.csv'", "ATTACH '" + in + "other.duckdb' AS other",
             "EXPORT DATABASE '" + in + "export'", std::string("INSTALL httpfs"), std::string("LOAD httpfs"),
             "LOAD '" + in + "x.duckdb_extension'", std::string("SET enable_external_access = true"),
             std::string("SET lock_configuration = false"), std::string("RESET lock_configuration"),
             std::string("SET threads = 2"), std::string("PRAGMA memory_limit = '1GB'"),
             "SET temp_directory = '" + in + "tmp'", "SET log_query_path = '" + in + "log'"})
        if (UltraDb_Exec("duckdb-shut", sql).success) throw Failure{"allowed: " + sql};
    Exec("duckdb-shut", "CREATE SCHEMA s; USE s; CREATE TABLE t(a INTEGER)");   // its own is all there
    UltraDb_CloseConnection("duckdb-shut");
    size_t files = 0;
    for (const auto& entry : fs::directory_iterator(folder.path)) { (void)entry; ++files; }
    REQUIRE_EQ(files, (size_t)2);

    // In memory: nothing on disk at all, not even what does not fit.
    UltraDbConnectionConfig cfg = DuckdbConfig("duckdb-shut");
    REQUIRE((OpenDuckdb(cfg), Text("duckdb-shut", "SELECT current_setting('temp_directory')").empty()));

    // An application that runs only its own SQL opens it up by name.
    cfg.options = {{"enable_external_access", "true"}, {"Memory_Limit", "200MB"}, {"threads", "2"}};
    OpenDuckdb(cfg);
    REQUIRE_EQ(One("duckdb-shut", "SELECT a FROM read_csv('" + in + "secret.csv')").AsInt64(), (int64_t)1);
    REQUIRE_EQ(One("duckdb-shut", "SELECT current_setting('threads')").AsInt64(), (int64_t)2);
    REQUIRE(!UltraDb_Exec("duckdb-shut", "SET threads = 3").success);   // the rest stays shut
    UltraDb_CloseConnection("duckdb-shut");
}

// ===== CURSORS AND CANCELLING =====

TEST(duckdb_cursor_pages_through_a_result) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("cursor");
    Exec(c, "CREATE TABLE t AS SELECT range::INTEGER AS a FROM range(100000)");
    UltraDbResult err;
    UltraDbHandle cursor = UltraDb_OpenCursor(c, "SELECT a FROM t WHERE a >= ? ORDER BY a", {10}, &err);
    Must(err);
    UltraDbResultSet page;
    bool exhausted = false;
    int64_t next = 10;
    while (!exhausted) {
        Must(UltraDb_FetchRows(cursor, 3000, page, exhausted));   // no multiple of a vector's 2048
        REQUIRE_EQ(page.Columns().size(), (size_t)1);
        for (const auto& row : page) REQUIRE_EQ(row["a"].AsInt64(), next++);
        // Whatever else the connection does leaves the cursor alone.
        if (next == 3010) Exec(c, "DELETE FROM t; DROP TABLE t; CREATE TABLE t(a INTEGER)");
    }
    REQUIRE_EQ(next, (int64_t)100000);
    Must(UltraDb_FetchRows(cursor, 10, page, exhausted));
    REQUIRE(exhausted && page.Empty());
    Must(UltraDb_CloseCursor(cursor));

    // What only this connection sees: a transaction's own rows, a temporary table.
    Exec(c, "BEGIN; INSERT INTO t VALUES (1), (2), (3)");
    cursor = UltraDb_OpenCursor(c, "SELECT a FROM t ORDER BY a", {}, &err);
    Must(err);
    Must(UltraDb_FetchRows(cursor, 2, page, exhausted));
    REQUIRE_EQ(page.Size(), (size_t)2);
    Exec(c, "ROLLBACK");
    Must(UltraDb_FetchRows(cursor, 2, page, exhausted));
    REQUIRE_EQ(page.Size(), (size_t)1);
    UltraDb_CloseCursor(cursor);
    cursor = UltraDb_OpenCursor(c, "INSERT INTO t VALUES (4), (5) RETURNING a", {}, &err);
    Must(err);
    Must(UltraDb_FetchRows(cursor, 10, page, exhausted));
    REQUIRE_EQ(page.Size(), (size_t)2);
    UltraDb_CloseCursor(cursor);
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)2);
    for (const char* own : {"CREATE TEMP TABLE mine AS SELECT 7 AS a", "CREATE SCHEMA s; CREATE TABLE s.mine AS SELECT 7 AS a; USE s"}) {
        OpenDuckdb(DuckdbConfig(c));
        Exec(c, own);
        cursor = UltraDb_OpenCursor(c, "SELECT a FROM mine", {}, &err);
        Must(err);
        Must(UltraDb_FetchRows(cursor, 10, page, exhausted));
        REQUIRE_EQ(page.Row(0)["a"].AsInt64(), (int64_t)7);
        UltraDb_CloseCursor(cursor);
    }

    REQUIRE(UltraDb_OpenCursor(c, "SELECT 1; SELECT 2", {}, &err) == UltraDbInvalidHandle);
    REQUIRE(err.code == Code::InvalidArgument);
    REQUIRE(UltraDb_OpenCursor(c, " -- none", {}, &err) == UltraDbInvalidHandle);
    REQUIRE(err.code == Code::InvalidArgument);
    REQUIRE(UltraDb_OpenCursor(c, "SELECT nosuch FROM nowhere", {}, &err) == UltraDbInvalidHandle);
    REQUIRE(err.code == Code::QueryFailed);
    REQUIRE(UltraDb_OpenCursor(c, "SELECT ?", {1, 2}, &err) == UltraDbInvalidHandle);
    REQUIRE(err.code == Code::InvalidArgument);

    // Fails on a row it only comes to later: an error, not an early end.
    OpenDuckdb(DuckdbConfig(c));
    cursor = UltraDb_OpenCursor(c, "SELECT CASE WHEN range = 900000 THEN 'x' ELSE '1' END::INTEGER AS a FROM range(1000000)", {}, &err);
    UltraDbResult r = err;
    size_t rows = 0;
    exhausted = false;
    while (r.success && !exhausted) {
        r = UltraDb_FetchRows(cursor, 50000, page, exhausted);
        rows += page.Size();
    }
    if (r.code != Code::TypeMismatch)
        throw Failure{"after " + std::to_string(rows) + " rows: " + (r.success ? "no error" : r.message)};
    REQUIRE(rows < 900001);
    UltraDb_CloseCursor(cursor);

    // Its connection closed first, the program done with it later.
    cursor = UltraDb_OpenCursor(c, "SELECT * FROM range(10000)", {}, &err);
    Must(err);
    UltraDb_CloseConnection(c);
    Must(UltraDb_FetchRows(cursor, 20000, page, exhausted));
    REQUIRE_EQ(page.Size(), (size_t)10000);
    UltraDb_CloseCursor(cursor);
}

// A row that fails in the middle of a result, read while DuckDB computes it:
// DuckDB 1.5 answers one such cursor in twenty "Interrupted!", with nobody
// interrupting, in place of the error. So not one cursor but two hundred, in
// the shape that meets it, each to say what is wrong and with which value.
TEST(duckdb_cursor_names_the_error_that_ended_it) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("named");
    for (int run = 0; run < 200; ++run) {
        UltraDbResult r;
        const UltraDbHandle cursor = UltraDb_OpenCursor(
            c, "SELECT CASE WHEN range = ? THEN 'row ' || range ELSE '1' END::BIGINT AS a FROM range(1000000)", {150000 + run}, &r);
        UltraDbResultSet page;
        size_t rows = 0;
        for (bool exhausted = false; r.success && !exhausted; rows += page.Size()) r = UltraDb_FetchRows(cursor, 50000, page, exhausted);
        const std::string value = "'row " + std::to_string(150000 + run) + "'";
        if (r.code != Code::TypeMismatch || r.message.find(value) == std::string::npos)
            throw Failure{"cursor " + std::to_string(run) + ", after " + std::to_string(rows) + " rows: " + (r.success ? "no error" : r.message)};
        // It has ended, and stays so.
        bool exhausted = false;
        Must(UltraDb_FetchRows(cursor, 10, page, exhausted));
        REQUIRE(exhausted && page.Empty());
        UltraDb_CloseCursor(cursor);
    }
}

namespace {
const char* const kLong = "SELECT count(*) FROM range(100000000) a, range(100000) b WHERE (a.range * b.range) % 7 = 3";

template <class Work>
double CancelDuring(const std::string& connection, Work work) {
    std::atomic<bool> started{false};
    const Clock::time_point begin = Clock::now();
    std::thread worker([&] { started = true; work(); });
    while (!started) std::this_thread::yield();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const UltraDbResult cancelled = UltraDb_CancelQuery(connection);
    worker.join();
    Must(cancelled);
    return std::chrono::duration<double>(Clock::now() - begin).count();
}
} // namespace

TEST(duckdb_cancel_stops_what_runs) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("cancel");
    UltraDbResult r;
    UltraDbResultSet rs;
    REQUIRE(CancelDuring(c, [&] { r = UltraDb_Query(c, kLong, {}, rs); }) < 10.0);
    REQUIRE(r.code == Code::Cancelled);
    // In a script, what follows does not run either.
    Exec(c, "CREATE TABLE t(a INTEGER)");
    REQUIRE(CancelDuring(c, [&] { r = UltraDb_Exec(c, std::string(kLong) + "; INSERT INTO t VALUES (1)"); }) < 10.0);
    REQUIRE(r.code == Code::Cancelled);
    REQUIRE_EQ(One(c, "SELECT count(*) FROM t").AsInt64(), (int64_t)0);
    // A cursor's page, on a connection of its own.
    UltraDbResult err;
    REQUIRE(CancelDuring(c, [&] {
        const UltraDbHandle cursor = UltraDb_OpenCursor(c, kLong, {}, &err);
        r = err;
        bool exhausted = false;
        if (r) r = UltraDb_FetchRows(cursor, 10, rs, exhausted);
        UltraDb_CloseCursor(cursor);
    }) < 10.0);
    REQUIRE(r.code == Code::Cancelled);
    // With nothing running, nothing is left behind for the next statement.
    Must(UltraDb_CancelQuery(c));
    REQUIRE_EQ(One(c, "SELECT 1").AsInt64(), (int64_t)1);

    // Letting go of a statement does not wait for the long one.
    const UltraDbHandle other = UltraDb_Prepare(c, "SELECT 1", &err);
    Must(err);
    double finalizing = 0;
    CancelDuring(c, [&] {
        std::thread letGo([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            const Clock::time_point begin = Clock::now();
            UltraDb_Finalize(other);
            finalizing = std::chrono::duration<double>(Clock::now() - begin).count();
        });
        r = UltraDb_Query(c, kLong, {}, rs);
        letGo.join();
    });
    REQUIRE(r.code == Code::Cancelled);
    REQUIRE(finalizing < 0.1);
    UltraDb_CloseConnection(c);
}

TEST(duckdb_one_connection_from_many_threads) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("threads");
    Exec(c, "CREATE TABLE t(a INTEGER)");
    std::atomic<int> failures{0};
    std::vector<std::thread> workers;
    for (int w = 0; w < 6; ++w)
        workers.emplace_back([&, w] {
            for (int i = 0; i < 60; ++i) {
                UltraDbResultSet rs;
                if (!UltraDb_Exec(c, "INSERT INTO t VALUES (?)", {w * 1000 + i})) ++failures;
                if (!UltraDb_Query(c, "SELECT max(a) FROM t", {}, rs) || rs.Size() != 1) ++failures;
                UltraDbResult err;
                bool exhausted = false;
                const UltraDbHandle cursor = UltraDb_OpenCursor(c, "SELECT a FROM t", {}, &err);
                if (!err || !UltraDb_FetchRows(cursor, 5, rs, exhausted)) ++failures;
                UltraDb_CloseCursor(cursor);
            }
        });
    for (std::thread& worker : workers) worker.join();
    REQUIRE_EQ(failures.load(), 0);
    REQUIRE_EQ(One(c, "SELECT count(DISTINCT a) FROM t").AsInt64(), (int64_t)360);
    UltraDb_CloseConnection(c);
}

// ===== INTROSPECTION =====

TEST(duckdb_describes_its_schemas) {
    if (!DuckdbHere()) return;
    const std::string c = Memory("schema");
    Exec(c,
        "CREATE SEQUENCE ids; CREATE SCHEMA \"Second One\"; CREATE TYPE mood AS ENUM ('ok', 'sad');"
        "CREATE TABLE region(country VARCHAR, code INTEGER, PRIMARY KEY (code, country));"
        "CREATE TABLE \"Order Items\"(id INTEGER PRIMARY KEY DEFAULT nextval('ids'), name VARCHAR(20) NOT NULL DEFAULT 'x',"
        " price DECIMAL(12,2), twice DECIMAL(13,2) GENERATED ALWAYS AS (price * 2), \"how is it\" mood, tags VARCHAR[],"
        " country VARCHAR, code INTEGER, mail VARCHAR, UNIQUE (mail, code),"
        " FOREIGN KEY (code, country) REFERENCES region(code, country));"
        "CREATE INDEX by_name ON \"Order Items\"(name, (lower(mail)));"
        "COMMENT ON TABLE \"Order Items\" IS 'what was bought'; COMMENT ON COLUMN \"Order Items\".price IS 'in euro';"
        "CREATE VIEW cheap AS SELECT id FROM \"Order Items\" WHERE price < 5;"
        "CREATE TABLE \"Second One\".region(x INTEGER); CREATE TEMP TABLE passing(x INTEGER);"
        "INSERT INTO region VALUES ('TH', 1), ('AT', 2)");
    std::vector<std::string> schemas;
    Must(UltraDb_ListSchemas(c, schemas));
    REQUIRE(schemas == (std::vector<std::string>{"main", "Second One"}));

    std::vector<UltraDbObjectSummary> objects;
    Must(UltraDb_ListObjects(c, "", objects));
    std::string listed;
    for (const auto& o : objects) listed += o.schema + "." + o.name + ":" + std::to_string(static_cast<int>(o.kind)) + " ";
    REQUIRE_EQ(listed, std::string("main.Order Items:0 main.cheap:1 main.ids:4 main.region:0 "));
    Must(UltraDb_ListObjects(c, "second one", objects));
    REQUIRE_EQ(objects.size(), (size_t)1);
    REQUIRE_EQ(objects[0].schema, std::string("Second One"));
    REQUIRE(UltraDb_ListObjects(c, "none", objects).code == Code::NotFound);

    UltraDbTableSchema t;
    Must(UltraDb_DescribeTable(c, "main", "order items", t));   // names ignore case
    REQUIRE_EQ(t.name, std::string("Order Items"));
    REQUIRE_EQ(t.comment, std::string("what was bought"));
    REQUIRE_EQ(t.columns.size(), (size_t)9);
    REQUIRE(t.primaryKey == std::vector<std::string>{"id"});
    REQUIRE(t.columns[0].autoIncrement && !t.columns[0].nullable);
    REQUIRE(t.columns[0].valueType == UltraDbType::Int);
    REQUIRE(!t.columns[1].nullable && t.columns[1].hasDefault);
    REQUIRE_EQ(t.columns[1].defaultExpression, std::string("'x'"));
    REQUIRE_EQ(t.columns[2].declaredType, std::string("DECIMAL(12,2)"));
    REQUIRE_EQ(t.columns[2].comment, std::string("in euro"));
    REQUIRE(t.columns[2].valueType == UltraDbType::Text && !t.columns[2].hasDefault && !t.columns[2].generated);
    REQUIRE(t.columns[3].generated && !t.columns[3].hasDefault);
    REQUIRE_EQ(t.columns[4].name, std::string("how is it"));
    REQUIRE(t.columns[5].valueType == UltraDbType::Text);
    REQUIRE_EQ(t.foreignKeys.size(), (size_t)1);
    REQUIRE_EQ(t.foreignKeys[0].refTable, std::string("region"));
    REQUIRE(t.foreignKeys[0].columns == (std::vector<std::string>{"code", "country"}));
    REQUIRE(t.foreignKeys[0].refColumns == (std::vector<std::string>{"code", "country"}));
    REQUIRE_EQ(t.indexes.size(), (size_t)3);
    size_t primary = 0, unique = 0;
    for (const auto& index : t.indexes) {
        primary += index.primary;
        unique += index.unique;
        if (index.name != "by_name") continue;
        REQUIRE_EQ(index.columns.size(), (size_t)2);
        REQUIRE_EQ(index.columns[0], std::string("name"));
        REQUIRE(index.columns[1].find("lower(") != std::string::npos);
    }
    REQUIRE(primary == 1 && unique == 2);

    Must(UltraDb_DescribeTable(c, "", "region", t));
    REQUIRE(t.primaryKey == (std::vector<std::string>{"code", "country"}));   // the key's order
    REQUIRE_EQ(t.approxRows, (int64_t)2);
    Must(UltraDb_DescribeTable(c, "main", "cheap", t));
    REQUIRE(t.kind == UltraDbObjectKind::View);
    REQUIRE(t.viewDefinition.find("SELECT") != std::string::npos);
    REQUIRE_EQ(t.columns.size(), (size_t)1);
    REQUIRE(UltraDb_DescribeTable(c, "main", "nowhere", t).code == Code::NotFound);
    REQUIRE(UltraDb_DescribeTable(c, "main", "passing", t).code == Code::NotFound);

    // Triggers are DuckDB 2.0's.
    if (UltraDb_Exec(c, "CREATE TABLE seen(x INTEGER); CREATE TRIGGER watch AFTER INSERT ON region REFERENCING NEW TABLE"
                        " AS fresh FOR EACH STATEMENT INSERT INTO seen SELECT code FROM fresh").success) {
        Must(UltraDb_DescribeTable(c, "main", "region", t));
        REQUIRE_EQ(t.triggers.size(), (size_t)1);
        REQUIRE_EQ(t.triggers[0].name, std::string("watch"));
    } else {
        std::printf("         [SKIP] no triggers in DuckDB %s\n", UltraDb_DuckdbVersion().c_str());
    }
    // An engine without a server.
    UltraDbResultSet sessions;
    REQUIRE(UltraDb_ServerSessions(c, sessions).code == Code::Unsupported);
    UltraDb_CloseConnection(c);
}

// ===== BEHIND A RELAY =====

TEST(duckdb_behind_a_relay) {
    if (!DuckdbHere()) return;
    struct Here : IUltraDbRelayTransport {
        UltraDbRelayServer& server;
        uint64_t session;
        explicit Here(UltraDbRelayServer& s) : server(s), session(s.OpenSession("test")) {}
        ~Here() override { server.CloseSession(session); }
        UltraDbResult Call(int64_t, const std::string& request, std::string& response) override {
            response = server.Handle(session, request);
            return UltraDbResult::Ok();
        }
    };
    UltraDbRelayServer server;
    server.AddConnection("sums", DuckdbConfig("", ":memory:relay"));
    UltraDbRelayUser anna;
    anna.name = "anna";
    anna.tokenSha256 = UltraDb_RelayTokenHash("anna-token");
    anna.access["sums"] = UltraDbRelayAccess::Write;
    server.AddUser(anna);
    UltraDb_SetRelayConnector([&server](const std::string&, UltraDbResult&) -> std::unique_ptr<IUltraDbRelayTransport> {
        return std::make_unique<Here>(server);
    });
    const std::string c = "duckdb-relay";
    UltraDbConnectionConfig cfg;
    cfg.name = c;
    cfg.driver = "relay";
    cfg.host = "inproc://duckdb";
    cfg.database = "sums";
    cfg.options["relay_token"] = "anna-token";
    REQUIRE(UltraDb_RegisterConnection(cfg).success);
    Must(UltraDb_Exec(c, "CREATE TABLE n AS SELECT range AS i FROM range(1000)"));
    // It has no FOR UPDATE: a query asked to lock its rows runs as it is.
    REQUIRE(UltraDb_RowLockSuffix(c).empty());
    UltraDbResult err;
    const UltraDbHandle tx = UltraDb_Begin(c, &err);
    Must(err);
    UltraDbResultSet rs;
    Must(UltraDb_QueryInTx(tx, "SELECT sum(i)::BIGINT FROM n" + UltraDb_RowLockSuffix(c), {}, rs));
    REQUIRE_EQ(rs.Row(0)[0].AsInt64(), (int64_t)499500);
    Must(UltraDb_Commit(tx));
    std::vector<UltraDbRelayConnection> offered;
    Must(UltraDb_RelayConnections("inproc://duckdb", "anna-token", offered));
    REQUIRE(offered.size() == 1 && offered[0].engine == "duckdb");
    UltraDb_CloseConnection(c);
    UltraDb_SetRelayConnector(nullptr);
}

// Tests/UltraDatabase/test_duckdb_exit.cpp
// A program that ends with DuckDB in full use: a connection never closed, a
// statement prepared, a cursor half read, a long query running. The driver
// has to close all of it before the library's own teardown - or the program
// crashes or hangs as it exits - and write the log into the file. With the
// argument "handler", connections the program closes from an atexit handler of
// its own, on a main thread whose thread-local objects are gone by then:
// DuckDB uses its own after that, and crashed about one time in two. Its own
// program, since all of it happens after main. 0: closed; 77: no DuckDB here
// (a failure where ULTRADB_TEST_DUCKDB_REQUIRED is set).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraDatabase/UltraDatabase.h>

#include "UltraCanvasPathUtf8.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>

namespace {

namespace fs = std::filesystem;

std::atomic<bool> queryEnded{false};
UltraDbResult     queryResult;
fs::path          folder;

[[noreturn]] void Fail(const char* what, const std::string& message = {}) {
    std::fprintf(stderr, "UltraDatabaseDuckdbExit: %s %s\n", what, message.c_str());
    std::fflush(stderr);
    std::_Exit(1);
}
void Must(const UltraDbResult& r, const char* what) { if (!r) Fail(what, r.message); }

// Registered before the library is loaded, so run after the driver's own
// handler: everything is closed by now, and everything still answers.
void AfterTheDriver() {
    for (int i = 0; i < 1000 && !queryEnded; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (!queryEnded) Fail("the running query was not stopped");
    if (queryResult.code != UltraDbResultCode::Cancelled) Fail("the running query ended as", queryResult.message);
    std::error_code ec;
    if (fs::exists(folder / "app.duckdb.wal", ec)) Fail("the log was left beside the file");
    if (UltraDb_Exec("app", "INSERT INTO t VALUES (1)")) Fail("a statement ran after the end");
    if (!UltraDb_CloseConnection("app")) Fail("the connection cannot be closed");
    fs::remove_all(folder, ec);
    std::printf("UltraDatabaseDuckdbExit: closed at exit\n");
}

[[noreturn]] void NoDuckdb(const UltraDbResult& loaded) {
    std::error_code ec;
    if (!folder.empty()) fs::remove_all(folder, ec);
    std::printf("UltraDatabaseDuckdbExit: %s\n", loaded.message.c_str());
    std::fflush(stdout);
    std::_Exit(std::getenv("ULTRADB_TEST_DUCKDB_REQUIRED") ? 1 : 77);
}

void OpenOne(const std::string& name) {
    UltraDbConnectionConfig cfg;
    cfg.driver = "duckdb";
    cfg.name = name;
    cfg.database = ":memory:";
    Must(UltraDb_RegisterConnection(cfg), "register");
    Must(UltraDb_Exec(name, "CREATE TABLE t AS SELECT range AS a, 'text ' || range AS b FROM range(20000)"), "create");
}

constexpr int kLeftOpen = 4;

void CloseTheRest() {
    for (int i = 0; i < kLeftOpen; ++i)
        if (!UltraDb_CloseConnection("left" + std::to_string(i))) Fail("a connection cannot be closed at exit");
    std::printf("UltraDatabaseDuckdbExit: closed by the program's own handler\n");
}

int ClosedByAHandler() {
    if (const UltraDbResult loaded = UltraDb_LoadDuckdb(); !loaded) NoDuckdb(loaded);
    // Two closed before, more left for the handler: what it took to crash.
    for (int i = 0; i < 2; ++i) {
        OpenOne("gone");
        UltraDb_CloseConnection("gone");
    }
    std::atexit(CloseTheRest);   // after the driver's own, so run before it
    for (int i = 0; i < kLeftOpen; ++i) OpenOne("left" + std::to_string(i));
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "handler") == 0) return ClosedByAHandler();

    (void)UltraDb_HasConnection("app");   // the manager's tables, for AfterTheDriver
    // A name of its own, so two runs at once do not meet.
    folder = fs::temp_directory_path() /
             ("ultradb-duckdb-exit-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::create_directories(folder);
    std::atexit(AfterTheDriver);

    if (const UltraDbResult loaded = UltraDb_LoadDuckdb(); !loaded) NoDuckdb(loaded);
    UltraDbConnectionConfig cfg;
    cfg.driver = "duckdb";
    cfg.name = "app";
    cfg.database = UltraCanvas::PathToUtf8(folder / "app.duckdb");
    Must(UltraDb_RegisterConnection(cfg), "register");
    cfg.name = "busy";
    Must(UltraDb_RegisterConnection(cfg), "register");
    Must(UltraDb_Exec("app", "CREATE TABLE t AS SELECT range::INTEGER AS a FROM range(50000)"), "create");

    UltraDbResult r;
    (void)UltraDb_Prepare("app", "INSERT INTO t VALUES (?)", &r);
    Must(r, "prepare");
    const UltraDbHandle cursor = UltraDb_OpenCursor("app", "SELECT a FROM t", {}, &r);
    Must(r, "cursor");
    UltraDbResultSet page;
    bool exhausted = false;
    Must(UltraDb_FetchRows(cursor, 10, page, exhausted), "fetch");

    Must(UltraDb_OpenConnection("busy"), "open");
    std::thread([] {
        UltraDbResultSet rows;
        queryResult = UltraDb_Query("busy", "SELECT count(*) FROM range(100000000) a, range(100000) b"
                                            " WHERE (a.range * b.range) % 7 = 3", {}, rows);
        queryEnded = true;
    }).detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    return 0;
}

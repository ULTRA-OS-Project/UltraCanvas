// Tests/UltraDatabase/test_duckdb_exit.cpp
// A program that ends with DuckDB in full use: a connection never closed, a
// statement prepared, a cursor half read, a long query running. The driver
// has to close all of it before the library's own teardown - or the program
// crashes or hangs as it exits - and write the log into the file. With the
// argument "handler", connections the program closes from an atexit handler of
// its own, on a main thread whose thread-local objects are gone by then:
// DuckDB uses its own after that, and crashed about one time in two. With
// "beginning", queries that begin just as the program ends: DuckDB forgets a
// stop that comes before the statement does, and the exit waited for the
// query's end. With "working", other threads that go on running statements as
// the program ends, on databases the main thread never touched: DuckDB 2
// builds tables of its own as it first runs a statement, which the exit
// destroys before any handler registered by then, and who still used them
// crashed. Its own program, since all of it happens after main - and
// against the core's DLL on Windows, where a DLL's own exit handlers come too
// late for any of it. 0: closed; 77: no DuckDB here
// (a failure where ULTRADB_TEST_DUCKDB_REQUIRED is set).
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

// Runs for hours, unless it is stopped.
const char* const kLongQuery = "SELECT count(*) FROM range(100000000) a, range(100000) b"
                               " WHERE (a.range * b.range) % 7 = 3";

constexpr int kBeginning = 24;
std::atomic<int> begunAndEnded{0};
std::atomic<int> notStopped{0};

void AfterTheBeginnings() {
    for (int i = 0; i < 1000 && begunAndEnded < kBeginning; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (begunAndEnded < kBeginning) Fail("a query that was beginning was not stopped");
    if (notStopped > 0) Fail("a query that was beginning ended otherwise");
    std::printf("UltraDatabaseDuckdbExit: stopped as they began\n");
}

int EndingAsQueriesBegin() {
    (void)UltraDb_HasConnection("app");
    std::atexit(AfterTheBeginnings);
    if (const UltraDbResult loaded = UltraDb_LoadDuckdb(); !loaded) NoDuckdb(loaded);
    for (int i = 0; i < kBeginning; ++i) {
        UltraDbConnectionConfig cfg;
        cfg.driver = "duckdb";
        cfg.name = "beginning" + std::to_string(i);
        cfg.database = ":memory:";
        cfg.options["threads"] = "1";
        Must(UltraDb_RegisterConnection(cfg), "register");
        Must(UltraDb_OpenConnection(cfg.name), "open");
    }
    // One after another, so that some are at each step as the exit comes.
    for (int i = 0; i < kBeginning; ++i)
        std::thread([i] {
            std::this_thread::sleep_for(std::chrono::microseconds(100 * i));
            UltraDbResultSet rows;
            const UltraDbResult r = UltraDb_Query("beginning" + std::to_string(i), kLongQuery, {}, rows);
            // Stopped, or not begun at all.
            if (r.code != UltraDbResultCode::Cancelled && r.code != UltraDbResultCode::Misuse) ++notStopped;
            ++begunAndEnded;
        }).detach();
    std::this_thread::sleep_for(std::chrono::microseconds(100 * kBeginning / 2));
    return 0;
}

constexpr int kWorkers = 4;
std::atomic<int> working{0};
std::atomic<int> stoppedWorking{0};
std::atomic<int> endedOtherwise{0};

// Registered after the driver's handler and before the first statement, so
// DuckDB's tables of then are gone as this runs, and the driver's handler is
// still to come.
void Linger() { std::this_thread::sleep_for(std::chrono::milliseconds(300)); }

void AfterTheWorkers() {
    for (int i = 0; i < 1000 && stoppedWorking < kWorkers; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (stoppedWorking < kWorkers) Fail("a thread still runs statements after the end");
    if (endedOtherwise > 0) Fail("a statement was not stopped but failed");
    std::printf("UltraDatabaseDuckdbExit: stopped while working\n");
}

// Statements and cursors, one after the other, until one is turned away.
void WorkOn(const std::string& name) {
    UltraDbResult r = UltraDb_Exec(name, "CREATE TABLE t(a BIGINT, b VARCHAR)");
    for (bool first = true; r; first = false) {
        r = UltraDb_Exec(name, "INSERT INTO t SELECT range, 'text ' || range FROM range(500)");
        UltraDbResultSet rows;
        if (r) r = UltraDb_Query(name, "SELECT b, count(*) FROM t WHERE b > 'text 2' GROUP BY b ORDER BY b", {}, rows);
        if (r) {
            const UltraDbHandle cursor = UltraDb_OpenCursor(name, "SELECT a, b FROM t WHERE b <> 'text 7'", {}, &r);
            for (bool exhausted = false; r && !exhausted;) r = UltraDb_FetchRows(cursor, 1000, rows, exhausted);
            UltraDb_CloseCursor(cursor);
        }
        if (r && first) ++working;
    }
    if (r.code != UltraDbResultCode::Cancelled && r.code != UltraDbResultCode::Misuse) {
        std::fprintf(stderr, "UltraDatabaseDuckdbExit: %s\n", r.message.c_str());
        ++endedOtherwise;
    }
    ++stoppedWorking;
}

int EndingWhileOthersWork() {
    (void)UltraDb_HasConnection("app");
    std::atexit(AfterTheWorkers);
    std::thread([] {
        if (const UltraDbResult loaded = UltraDb_LoadDuckdb(); !loaded) NoDuckdb(loaded);
        for (int i = 0; i < kWorkers; ++i) {
            UltraDbConnectionConfig cfg;
            cfg.driver = "duckdb";
            cfg.name = "worker" + std::to_string(i);
            cfg.database = ":memory:";
            cfg.options["threads"] = "2";
            Must(UltraDb_RegisterConnection(cfg), "register");
            Must(UltraDb_OpenConnection(cfg.name), "open");
        }
    }).join();
    std::atexit(Linger);
    for (int i = 0; i < kWorkers; ++i) std::thread(WorkOn, "worker" + std::to_string(i)).detach();
    while (working + stoppedWorking < kWorkers) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return 0;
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
    if (argc > 1 && std::strcmp(argv[1], "beginning") == 0) return EndingAsQueriesBegin();
    if (argc > 1 && std::strcmp(argv[1], "working") == 0) return EndingWhileOthersWork();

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
        queryResult = UltraDb_Query("busy", kLongQuery, {}, rows);
        queryEnded = true;
    }).detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    return 0;
}

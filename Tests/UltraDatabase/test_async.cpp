// Tests/UltraDatabase/test_async.cpp
// Asynchronous queries (UltraDb_QueryAsync): the rows handed to a callback on
// a worker thread; one connection's queries run and answer in the order they
// were started, different connections' side by side; a query cancelled while
// it waits never runs, one cancelled while it runs is stopped; every outcome
// - a failed statement, an unknown name - reaches the callback; waiting with
// a time-out, and a callback that may not wait; any work in a connection's
// line (UltraDb_RunAsync): a transaction kept in order with the queries
// around it, work cancelled before its turn never run, work that throws. A
// query waiting for another connection's lock on a SQLite file waits, and a
// cancel ends the wait at once (Cancelled) instead of after the busy timeout.
// SQLite in memory, and one file in the temporary folder: no server.
// Version: 0.3.0 - a query cancelled while it waits for another connection's lock
// Version: 0.2.0 - UltraDb_RunAsync
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include <UltraDatabase/UltraDatabase.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

// About a second of work for SQLite (as in test_lifetime.cpp).
const std::string kSlowCount =
    "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 3000000) "
    "SELECT count(*) AS n FROM n";

std::string Register(const std::string& name) {
    UltraDbConnectionConfig cfg;
    cfg.name = name;
    cfg.database = ":memory:";
    UltraDb_CloseConnection(name);
    REQUIRE(UltraDb_RegisterConnection(cfg).success);
    return name;
}

// What one query's callback was given, and where.
struct Answer {
    std::mutex       m;
    bool             called = false;
    int              calls = 0;
    UltraDbResult    result;
    UltraDbResultSet rows;
    std::thread::id  thread;
};

UltraDbQueryCallback Into(Answer& answer) {
    return [&answer](UltraDbResult result, UltraDbResultSet rows) {
        std::lock_guard<std::mutex> lk(answer.m);
        answer.called = true;
        ++answer.calls;
        answer.result = std::move(result);
        answer.rows = std::move(rows);
        answer.thread = std::this_thread::get_id();
    };
}

} // namespace

TEST(async_query_hands_rows_to_a_worker_thread) {
    const std::string c = Register("async-rows");
    REQUIRE(UltraDb_Exec(c, "CREATE TABLE t(id INTEGER PRIMARY KEY, name TEXT)").success);
    REQUIRE(UltraDb_Exec(c, "INSERT INTO t(name) VALUES (?), (?)", { "Ada", "Grüße" }).success);
    Answer answer;
    UltraDbResult started;
    const UltraDbHandle h =
        UltraDb_QueryAsync(c, "SELECT name FROM t WHERE id >= ? ORDER BY id", { 1 }, Into(answer), &started);
    REQUIRE(h != UltraDbInvalidHandle);
    REQUIRE(started.success);
    REQUIRE(UltraDb_WaitAsync(h).success);
    std::lock_guard<std::mutex> lk(answer.m);
    REQUIRE(answer.called && answer.calls == 1);
    REQUIRE(answer.result.success);
    REQUIRE_EQ(answer.rows.Size(), (size_t)2);
    REQUIRE_EQ(answer.rows.Row(1)["name"].AsString(), std::string("Grüße"));
    REQUIRE(answer.thread != std::this_thread::get_id());
    // Waiting for it again: it is done, the handle forgotten.
    REQUIRE(UltraDb_WaitAsync(h, 0).success);
    REQUIRE(UltraDb_CancelAsync(h).success);
    // A statement that writes runs the same way.
    Answer wrote;
    const UltraDbHandle w = UltraDb_QueryAsync(c, "UPDATE t SET name = upper(name)", {}, Into(wrote));
    REQUIRE(UltraDb_WaitAsync(w).success);
    REQUIRE(wrote.result.success);
    REQUIRE_EQ(wrote.result.affectedRows, int64_t(2));
    UltraDb_CloseConnection(c);
}

TEST(async_queries_on_one_connection_run_in_order) {
    const std::string c = Register("async-order");
    REQUIRE(UltraDb_Exec(c, "CREATE TABLE t(seq INTEGER PRIMARY KEY AUTOINCREMENT, v INTEGER)").success);
    std::mutex m;
    std::vector<int> answered;
    std::vector<UltraDbHandle> handles;
    for (int i = 0; i < 40; ++i) {
        handles.push_back(UltraDb_QueryAsync(c, "INSERT INTO t(v) VALUES (?)", { i },
                                             [&m, &answered, i](UltraDbResult result, UltraDbResultSet) {
                                                 std::lock_guard<std::mutex> lk(m);
                                                 answered.push_back(result.success ? i : -1 - i);
                                             }));
    }
    for (UltraDbHandle h : handles) REQUIRE(UltraDb_WaitAsync(h).success);
    std::vector<int> expected;
    for (int i = 0; i < 40; ++i) expected.push_back(i);
    REQUIRE(answered == expected);   // run, and answered, in the order started
    UltraDbResultSet rows;
    REQUIRE(UltraDb_Query(c, "SELECT v FROM t ORDER BY seq", rows).success);
    REQUIRE_EQ(rows.Size(), (size_t)40);
    for (size_t i = 0; i < rows.Size(); ++i) REQUIRE_EQ(rows.Row(i)["v"].AsInt64(), int64_t(i));
    UltraDb_CloseConnection(c);
}

TEST(async_connections_run_side_by_side) {
    const std::string slow = Register("async-slow");
    const std::string quick = Register("async-quick");
    std::atomic<bool> slowDone{false};
    std::atomic<bool> quickBeforeSlow{false};
    const UltraDbHandle a = UltraDb_QueryAsync(slow, kSlowCount, {}, [&](UltraDbResult, UltraDbResultSet) {
        slowDone = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const UltraDbHandle b = UltraDb_QueryAsync(quick, "SELECT 1 AS one", {}, [&](UltraDbResult r, UltraDbResultSet) {
        quickBeforeSlow = r.success && !slowDone;
    });
    REQUIRE(UltraDb_WaitAsync(b).success);
    REQUIRE(quickBeforeSlow);   // not queued behind the other connection's count
    REQUIRE(UltraDb_WaitAsync(a).success);
    REQUIRE(slowDone);
    UltraDb_CloseConnection(slow);
    UltraDb_CloseConnection(quick);
}

TEST(async_cancel_a_waiting_and_a_running_query) {
    const std::string c = Register("async-cancel");
    Answer running, waiting;
    const auto start = std::chrono::steady_clock::now();
    const UltraDbHandle first = UltraDb_QueryAsync(c, kSlowCount, {}, Into(running));
    const UltraDbHandle second = UltraDb_QueryAsync(c, "SELECT 1 AS one", {}, Into(waiting));
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    // The second waits behind the first: cancelled, it never runs.
    REQUIRE(UltraDb_CancelAsync(second).success);
    REQUIRE(UltraDb_CancelAsync(first).success);
    REQUIRE(UltraDb_WaitAsync(first).success);
    REQUIRE(UltraDb_WaitAsync(second).success);
    REQUIRE(running.result.code == UltraDbResultCode::Cancelled);
    REQUIRE(waiting.calls == 1);
    REQUIRE(waiting.result.code == UltraDbResultCode::Cancelled);
    REQUIRE(waiting.rows.Size() == 0);
    REQUIRE(std::chrono::steady_clock::now() - start < std::chrono::seconds(10));
    // The connection goes on.
    Answer after;
    const UltraDbHandle third = UltraDb_QueryAsync(c, "SELECT 2 AS two", {}, Into(after));
    REQUIRE(UltraDb_WaitAsync(third).success);
    REQUIRE(after.result.success && after.rows.Row(0)["two"].AsInt64() == 2);
    UltraDb_CloseConnection(c);
}

TEST(async_every_outcome_reaches_the_callback) {
    Answer unknown;
    const UltraDbHandle h = UltraDb_QueryAsync("async-nobody", "SELECT 1", {}, Into(unknown));
    REQUIRE(h != UltraDbInvalidHandle);
    REQUIRE(UltraDb_WaitAsync(h).success);
    REQUIRE(unknown.result.code == UltraDbResultCode::ConnectionNotFound);
    const std::string c = Register("async-errors");
    Answer failed;
    REQUIRE(UltraDb_WaitAsync(UltraDb_QueryAsync(c, "SELECT * FROM missing", {}, Into(failed))).success);
    REQUIRE(!failed.result.success);
    REQUIRE(failed.result.code != UltraDbResultCode::Ok);
    // Nothing to call back: nothing is started.
    UltraDbResult error;
    REQUIRE(UltraDb_QueryAsync(c, "SELECT 1", {}, nullptr, &error) == UltraDbInvalidHandle);
    REQUIRE(error.code == UltraDbResultCode::InvalidArgument);
    REQUIRE(UltraDb_WaitAsync(UltraDbInvalidHandle).code == UltraDbResultCode::InvalidArgument);
    REQUIRE(UltraDb_CancelAsync(UltraDbInvalidHandle).code == UltraDbResultCode::InvalidArgument);
    UltraDb_CloseConnection(c);
}

TEST(async_wait_with_a_time_out) {
    const std::string c = Register("async-timeout");
    Answer answer;
    const UltraDbHandle h = UltraDb_QueryAsync(c, kSlowCount, {}, Into(answer));
    REQUIRE(UltraDb_WaitAsync(h, 20).code == UltraDbResultCode::Busy);
    REQUIRE(UltraDb_WaitAsync(h).success);
    REQUIRE(answer.result.success);
    REQUIRE_EQ(answer.rows.Row(0)["n"].AsInt64(), int64_t(3000000));
    UltraDb_CloseConnection(c);
}

TEST(async_callback_may_start_but_not_wait) {
    const std::string c = Register("async-chain");
    std::atomic<int> waitCode{-1};
    Answer next;
    std::atomic<UltraDbHandle> chained{UltraDbInvalidHandle};
    const UltraDbHandle first = UltraDb_QueryAsync(c, "SELECT 1 AS one", {}, [&](UltraDbResult, UltraDbResultSet) {
        const UltraDbHandle h = UltraDb_QueryAsync(c, "SELECT 2 AS two", {}, Into(next));
        waitCode = static_cast<int>(UltraDb_WaitAsync(h).code);   // refused: it would wait for its own turn
        chained = h;
    });
    REQUIRE(UltraDb_WaitAsync(first).success);
    REQUIRE(waitCode == static_cast<int>(UltraDbResultCode::Misuse));
    REQUIRE(chained != UltraDbInvalidHandle);
    REQUIRE(UltraDb_WaitAsync(chained).success);
    REQUIRE(next.result.success && next.rows.Row(0)["two"].AsInt64() == 2);
    UltraDb_CloseConnection(c);
}

TEST(async_run_any_work_in_the_line) {
    const std::string c = Register("async-run");
    REQUIRE(UltraDb_Exec(c, "CREATE TABLE t(v INTEGER)").success);
    // A transaction as one job, between two queries: the first sees none of
    // it, the last all of it.
    Answer before, after;
    const UltraDbHandle a = UltraDb_QueryAsync(c, "SELECT count(*) AS n FROM t", {}, Into(before));
    std::atomic<int> answered{-1};
    const UltraDbHandle b = UltraDb_RunAsync(
        c,
        [c]() {
            UltraDbResult begun;
            const UltraDbHandle tx = UltraDb_Begin(c, &begun);
            if (!begun) return begun;
            for (int i = 0; i < 3; ++i) {
                const UltraDbResult r = UltraDb_ExecInTx(tx, "INSERT INTO t(v) VALUES (?)", { i });
                if (!r) { UltraDb_Rollback(tx); return r; }
            }
            return UltraDb_Commit(tx);
        },
        [&answered](UltraDbResult result) { answered = static_cast<int>(result.code); });
    const UltraDbHandle d = UltraDb_QueryAsync(c, "SELECT count(*) AS n FROM t", {}, Into(after));
    REQUIRE(a != UltraDbInvalidHandle && b != UltraDbInvalidHandle && d != UltraDbInvalidHandle);
    REQUIRE(UltraDb_WaitAsync(d).success);
    REQUIRE(UltraDb_WaitAsync(a).success && UltraDb_WaitAsync(b).success);
    REQUIRE_EQ(before.rows.Row(0)["n"].AsInt64(), int64_t(0));
    REQUIRE(answered == static_cast<int>(UltraDbResultCode::Ok));
    REQUIRE_EQ(after.rows.Row(0)["n"].AsInt64(), int64_t(3));
    UltraDb_CloseConnection(c);
}

TEST(async_run_cancelled_before_its_turn_and_throwing) {
    const std::string c = Register("async-run-cancel");
    Answer slow;
    const UltraDbHandle first = UltraDb_QueryAsync(c, kSlowCount, {}, Into(slow));
    std::atomic<bool> ran{false};
    std::atomic<int> code{-1};
    const UltraDbHandle second = UltraDb_RunAsync(
        c, [&ran]() { ran = true; return UltraDbResult::Ok(); },
        [&code](UltraDbResult result) { code = static_cast<int>(result.code); });
    REQUIRE(UltraDb_CancelAsync(second).success);   // still waiting behind the count
    REQUIRE(UltraDb_WaitAsync(second).success);
    REQUIRE(!ran);
    REQUIRE(code == static_cast<int>(UltraDbResultCode::Cancelled));
    REQUIRE(UltraDb_CancelAsync(first).success);
    REQUIRE(UltraDb_WaitAsync(first).success);
    // Work that throws comes back as Internal; the worker carries on.
    std::atomic<int> thrown{-1};
    const UltraDbHandle third = UltraDb_RunAsync(
        c, []() -> UltraDbResult { throw std::runtime_error("no"); },
        [&thrown](UltraDbResult result) { thrown = static_cast<int>(result.code); });
    REQUIRE(UltraDb_WaitAsync(third).success);
    REQUIRE(thrown == static_cast<int>(UltraDbResultCode::Internal));
    Answer still;
    REQUIRE(UltraDb_WaitAsync(UltraDb_QueryAsync(c, "SELECT 1 AS one", {}, Into(still))).success);
    REQUIRE(still.result.success);
    // Without work, or without a callback, nothing starts.
    UltraDbResult error;
    REQUIRE(UltraDb_RunAsync(c, nullptr, [](UltraDbResult) {}, &error) == UltraDbInvalidHandle);
    REQUIRE(error.code == UltraDbResultCode::InvalidArgument);
    REQUIRE(UltraDb_RunAsync(c, [] { return UltraDbResult::Ok(); }, nullptr, &error) == UltraDbInvalidHandle);
    UltraDb_CloseConnection(c);
}

TEST(async_cancel_a_query_waiting_for_a_lock) {
    // SQLite's locks are a file's: two connections on one file, the first
    // holding it in an exclusive transaction.
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() /
        ("ultradb-async-lock-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    const std::string writer = "async-lock-writer", reader = "async-lock-reader";
    for (const std::string& name : {writer, reader}) {
        UltraDbConnectionConfig cfg;
        cfg.name = name;
        cfg.database = file.string();
        UltraDb_CloseConnection(name);
        REQUIRE(UltraDb_RegisterConnection(cfg).success);
    }
    REQUIRE(UltraDb_Exec(writer, "CREATE TABLE t(x INTEGER)").success);
    REQUIRE(UltraDb_Exec(reader, "SELECT count(*) FROM t").success);   // open, before the lock
    REQUIRE(UltraDb_Exec(writer, "BEGIN EXCLUSIVE").success);

    // The query waits for the lock: not answered after a second ...
    Answer waiting;
    const UltraDbHandle h = UltraDb_QueryAsync(reader, "SELECT count(*) AS n FROM t", {}, Into(waiting));
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    {
        std::lock_guard<std::mutex> lk(waiting.m);
        REQUIRE(!waiting.called);
    }
    // ... and cancelled, it ends at once - not at the busy timeout's five seconds.
    const auto cancelled = std::chrono::steady_clock::now();
    REQUIRE(UltraDb_CancelAsync(h).success);
    REQUIRE(UltraDb_WaitAsync(h).success);
    REQUIRE(std::chrono::steady_clock::now() - cancelled < std::chrono::milliseconds(1500));
    REQUIRE(waiting.result.code == UltraDbResultCode::Cancelled);

    // The cancel is forgotten with its query: once the lock is gone, the
    // next one reads.
    REQUIRE(UltraDb_Exec(writer, "ROLLBACK").success);
    Answer after;
    REQUIRE(UltraDb_WaitAsync(UltraDb_QueryAsync(reader, "SELECT count(*) AS n FROM t", {}, Into(after))).success);
    REQUIRE(after.result.success && after.rows.Row(0)["n"].AsInt64() == 0);
    UltraDb_CloseConnection(reader);
    UltraDb_CloseConnection(writer);
    std::error_code ignored;
    fs::remove(file, ignored);
    fs::remove(fs::path(file.string() + "-journal"), ignored);
}

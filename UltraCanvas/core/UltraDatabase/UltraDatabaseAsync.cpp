// core/UltraDatabase/UltraDatabaseAsync.cpp
// Asynchronous calls (UltraDb_QueryAsync, UltraDb_RunAsync,
// UltraDatabaseQuery.h; UltraDb_DocFindAsync and its kin,
// UltraDatabaseDocument.h): a small pool of worker threads, one queue per
// connection name. A connection's calls run one after another in the order
// they were started, its callbacks in that order too; different connections
// run side by side, on up to kWorkers threads, a connection with work going
// to the back of the line after each call so none waits behind another's
// long list. Every one is a job of two parts on the worker: the work - the
// call - and the answer, the callback, given Cancelled instead when the job
// was cancelled before its turn.
// Version: 0.2.0 - any work in a connection's line (UltraDb_RunAsync); the document calls' own
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseInternal.h"

#include "UltraDatabase/UltraDatabaseDocument.h"
#include "UltraDatabase/UltraDatabaseQuery.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

namespace {

constexpr size_t kWorkers = 4;

// Set on the pool's threads: UltraDb_WaitAsync refuses to block one.
thread_local bool t_asyncWorker = false;

struct AsyncQuery {
    UltraDbHandle                      handle = UltraDbInvalidHandle;
    std::string                        connection;   // the line it waits in
    std::function<UltraDbResult()>     work;         // the call, on the worker
    std::function<void(UltraDbResult)> answer;       // then the callback, on the worker

    // Under `m`. A cancel holds `m` while it reaches a running statement, so
    // the worker cannot finish this query and start the connection's next
    // one - which the cancel would hit instead - until the cancel is done.
    enum class State { Waiting, Running, Answering };
    std::mutex m;
    State      state = State::Waiting;
    bool       cancelled = false;
};

class AsyncPool {
public:
    // Queue `query`; false (and `error`) when no thread could be started.
    bool Start(const std::shared_ptr<AsyncQuery>& query, UltraDbResult& error) {
        std::lock_guard<std::mutex> lk(m_);
        auto& queue = queues_[query->connection];
        queue.push_back(query);
        if (queue.size() == 1 && busy_.count(query->connection) == 0) ready_.push_back(query->connection);
        live_[query->handle] = query;
        if (ready_.size() > idle_ && threads_ < kWorkers) {
            try {
                std::thread([this] { Work(); }).detach();
                ++threads_;
            } catch (const std::system_error& e) {
                if (threads_ == 0) {   // nobody would ever run it
                    Forget(query);
                    error = UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                                 std::string("no thread can be started for an asynchronous query: ") +
                                                     e.what());
                    return false;
                }
                // The threads there are will get to it.
            }
        }
        work_.notify_one();
        return true;
    }

    std::shared_ptr<AsyncQuery> Find(UltraDbHandle handle) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = live_.find(handle);
        return it == live_.end() ? nullptr : it->second;
    }

    // True once `handle`'s callback has returned (or it is not known).
    bool Wait(UltraDbHandle handle, int timeoutMs) {
        std::unique_lock<std::mutex> lk(m_);
        auto gone = [&] { return live_.count(handle) == 0; };
        if (timeoutMs < 0) {
            done_.wait(lk, gone);
            return true;
        }
        return done_.wait_for(lk, std::chrono::milliseconds(timeoutMs), gone);
    }

private:
    // Under m_: take back a query that was queued but will never be run.
    void Forget(const std::shared_ptr<AsyncQuery>& query) {
        live_.erase(query->handle);
        auto it = queues_.find(query->connection);
        if (it != queues_.end()) {
            it->second.pop_back();
            if (it->second.empty()) {
                queues_.erase(it);
                for (auto r = ready_.begin(); r != ready_.end(); ++r)
                    if (*r == query->connection) { ready_.erase(r); break; }
            }
        }
    }

    void Work() {
        t_asyncWorker = true;
        std::unique_lock<std::mutex> lk(m_);
        for (;;) {
            ++idle_;
            work_.wait(lk, [this] { return !ready_.empty(); });
            --idle_;
            const std::string connection = ready_.front();
            ready_.pop_front();
            auto queue = queues_.find(connection);
            std::shared_ptr<AsyncQuery> query = queue->second.front();
            queue->second.pop_front();
            busy_.insert(connection);
            lk.unlock();

            Run(*query);

            lk.lock();
            live_.erase(query->handle);
            busy_.erase(connection);
            queue = queues_.find(connection);
            if (queue != queues_.end() && !queue->second.empty()) {
                ready_.push_back(connection);   // its next query, after the others waiting
                work_.notify_one();
            } else if (queue != queues_.end()) {
                queues_.erase(queue);
            }
            done_.notify_all();
            lk.unlock();
            query.reset();   // the callback's captures go here, not under m_
            lk.lock();
        }
    }

    static void Run(AsyncQuery& query) {
        UltraDbResult result;
        bool run = false;
        {
            std::lock_guard<std::mutex> lk(query.m);
            run = !query.cancelled;
            query.state = run ? AsyncQuery::State::Running : AsyncQuery::State::Answering;
        }
        if (run) {
            try {
                result = query.work();
            } catch (const std::exception& e) {
                result = UltraDbResult::Error(UltraDbResultCode::Internal,
                                              std::string("the asynchronous work threw: ") + e.what());
            } catch (...) {
                result = UltraDbResult::Error(UltraDbResultCode::Internal, "the asynchronous work threw");
            }
            std::lock_guard<std::mutex> lk(query.m);   // waits for a cancel under way
            query.state = AsyncQuery::State::Answering;
        } else {
            result = UltraDbResult::Error(UltraDbResultCode::Cancelled, "cancelled before it ran");
        }
        try {
            query.answer(std::move(result));
        } catch (...) {
            // A callback's exception has nowhere to go on this thread; the
            // worker carries on with the next job.
        }
    }

    std::mutex m_;
    std::condition_variable work_;
    std::condition_variable done_;
    std::map<std::string, std::deque<std::shared_ptr<AsyncQuery>>> queues_;   // waiting, by connection
    std::set<std::string> busy_;     // connections a worker is running a query of
    std::deque<std::string> ready_;  // connections with a query waiting and none running
    std::map<UltraDbHandle, std::shared_ptr<AsyncQuery>> live_;   // until the callback returned
    size_t threads_ = 0;
    size_t idle_ = 0;
};

// Never destroyed: its threads are detached and may still be running a
// query while the program's statics are torn down.
AsyncPool& Pool() {
    static auto* pool = new AsyncPool;
    return *pool;
}

} // namespace

namespace {

// Queue `work` and `answer` in `connection`'s line: the handle, or
// UltraDbInvalidHandle with `error` when no thread could be started.
UltraDbHandle StartJob(const std::string& connection, std::function<UltraDbResult()> work,
                       std::function<void(UltraDbResult)> answer, UltraDbResult* error) {
    auto query = std::make_shared<AsyncQuery>();
    query->handle = ultradb_internal::NextHandle();
    query->connection = connection;
    query->work = std::move(work);
    query->answer = std::move(answer);
    UltraDbResult started = UltraDbResult::Ok();
    if (!Pool().Start(query, started)) {
        if (error) *error = started;
        return UltraDbInvalidHandle;
    }
    if (error) *error = UltraDbResult::Ok();
    return query->handle;
}

bool NoCallback(bool missing, UltraDbResult* error) {
    if (missing && error)
        *error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                      "an asynchronous call needs a callback for its result");
    return missing;
}

} // namespace

UltraDbHandle UltraDb_QueryAsync(const std::string& connection, const std::string& sql,
                                 const UltraDbParams& params, UltraDbQueryCallback onDone,
                                 UltraDbResult* error) {
    if (NoCallback(!onDone, error)) return UltraDbInvalidHandle;
    // The rows are the work's to fill and the answer's to hand over: both
    // run on the one worker, one after the other.
    auto rows = std::make_shared<UltraDbResultSet>();
    return StartJob(
        connection,
        [connection, sql, params, rows]() { return UltraDb_Query(connection, sql, params, *rows); },
        [rows, onDone = std::move(onDone)](UltraDbResult result) { onDone(std::move(result), std::move(*rows)); },
        error);
}

UltraDbHandle UltraDb_RunAsync(const std::string& connection, std::function<UltraDbResult()> work,
                               std::function<void(UltraDbResult)> onDone, UltraDbResult* error) {
    if (NoCallback(!work || !onDone, error)) return UltraDbInvalidHandle;
    return StartJob(connection, std::move(work), std::move(onDone), error);
}

UltraDbHandle UltraDb_DocFindAsync(const std::string& connection, const std::string& collection,
                                   const std::string& filter, const UltraDbParams& params,
                                   const UltraDbFindOptions& options, UltraDbDocumentsCallback onDone,
                                   UltraDbResult* error) {
    if (NoCallback(!onDone, error)) return UltraDbInvalidHandle;
    auto docs = std::make_shared<std::vector<std::string>>();
    return StartJob(
        connection,
        [connection, collection, filter, params, options, docs]() {
            return UltraDb_DocFind(connection, collection, filter, params, options, *docs);
        },
        [docs, onDone = std::move(onDone)](UltraDbResult result) { onDone(std::move(result), std::move(*docs)); },
        error);
}

UltraDbHandle UltraDb_DocAggregateAsync(const std::string& connection, const std::string& collection,
                                        const std::string& pipeline, const UltraDbParams& params,
                                        UltraDbDocumentsCallback onDone, UltraDbResult* error) {
    if (NoCallback(!onDone, error)) return UltraDbInvalidHandle;
    auto docs = std::make_shared<std::vector<std::string>>();
    return StartJob(
        connection,
        [connection, collection, pipeline, params, docs]() {
            return UltraDb_DocAggregate(connection, collection, pipeline, params, *docs);
        },
        [docs, onDone = std::move(onDone)](UltraDbResult result) { onDone(std::move(result), std::move(*docs)); },
        error);
}

UltraDbHandle UltraDb_DocCountAsync(const std::string& connection, const std::string& collection,
                                    const std::string& filter, const UltraDbParams& params,
                                    UltraDbCountCallback onDone, UltraDbResult* error) {
    if (NoCallback(!onDone, error)) return UltraDbInvalidHandle;
    auto count = std::make_shared<int64_t>(0);
    return StartJob(
        connection,
        [connection, collection, filter, params, count]() {
            return UltraDb_DocCount(connection, collection, filter, params, *count);
        },
        [count, onDone = std::move(onDone)](UltraDbResult result) { onDone(std::move(result), *count); },
        error);
}

UltraDbResult UltraDb_CancelAsync(UltraDbHandle handle) {
    if (handle == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "invalid asynchronous query handle");
    const std::shared_ptr<AsyncQuery> query = Pool().Find(handle);
    if (!query) return UltraDbResult::Ok();   // finished: nothing left to stop
    std::lock_guard<std::mutex> lk(query->m);
    if (query->state == AsyncQuery::State::Answering) return UltraDbResult::Ok();
    query->cancelled = true;
    if (query->state == AsyncQuery::State::Waiting) return UltraDbResult::Ok();   // will not run
    // Running: the statement is the connection's now, and the worker cannot
    // move on to the connection's next query while this lock is held.
    const UltraDbResult cancelled = UltraDb_CancelQuery(query->connection);
    // A name closed since the query began has nothing left to cancel.
    if (!cancelled && cancelled.code != UltraDbResultCode::ConnectionNotFound) return cancelled;
    return UltraDbResult::Ok();
}

UltraDbResult UltraDb_WaitAsync(UltraDbHandle handle, int timeoutMs) {
    if (handle == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "invalid asynchronous query handle");
    if (t_asyncWorker)
        return UltraDbResult::Error(UltraDbResultCode::Misuse,
                                    "an asynchronous query's callback must not wait: the query it waits for "
                                    "may need this thread");
    if (!Pool().Wait(handle, timeoutMs))
        return UltraDbResult::Error(UltraDbResultCode::Busy,
                                    "the asynchronous query is still running after " + std::to_string(timeoutMs) +
                                        " ms");
    return UltraDbResult::Ok();
}

// core/UltraDatabase/UltraDatabaseSqliteDriver.cpp
// The built-in SQLite driver: opens file / in-memory databases and executes
// parameterized statements on top of libsqlite3. Registered automatically the
// first time the manager resolves a driver.
// Version: 0.5.0 - a Cancel ends a wait for another connection's lock too, answering Cancelled
//                  (sqlite3_interrupt reaches only a statement that runs)
// Version: 0.4.0 - a connection with an encryptionKey opens through the encrypting VFS
// Version: 0.3.2 - a statement that changes no rows reports none, not the last INSERT's
// Version: 0.3.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseInternal.h"

#include "UltraDatabase/UltraDatabasePlugins.h"

#include <sqlite3.h>

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>

namespace {

using namespace ultradb_internal;

const char* kDriverId = "sqlite";

// How long a statement waits for another connection's lock before it
// answers Busy - SQLite's busy timeout, kept by the connection's own handler.
constexpr int kBusyTimeoutMs = 5000;

// The cancel flag of the connection whose call runs on this thread
// (SqliteConnection::CallScope): a lock wait a Cancel ended answers
// Cancelled, not Busy.
thread_local const std::atomic<bool>* tCallCancelled = nullptr;

UltraDbResultCode MapSqliteError(int rc) {
    switch (rc & 0xFF) {
        case SQLITE_OK:
        case SQLITE_ROW:
        case SQLITE_DONE:       return UltraDbResultCode::Ok;
        case SQLITE_CONSTRAINT: return UltraDbResultCode::ConstraintViolation;
        case SQLITE_BUSY:
        case SQLITE_LOCKED:     return UltraDbResultCode::Busy;
        case SQLITE_MISUSE:     return UltraDbResultCode::Misuse;
        case SQLITE_RANGE:      return UltraDbResultCode::InvalidArgument;
        case SQLITE_CANTOPEN:
        case SQLITE_NOTADB:     return UltraDbResultCode::ConnectionFailed;
        case SQLITE_MISMATCH:   return UltraDbResultCode::TypeMismatch;
        case SQLITE_NOTFOUND:   return UltraDbResultCode::NotFound;
        case SQLITE_INTERRUPT:  return UltraDbResultCode::Cancelled;
        default:                return UltraDbResultCode::QueryFailed;
    }
}

UltraDbResult SqliteError(sqlite3* db, int rc, const std::string& context) {
    if ((rc & 0xFF) == SQLITE_BUSY && tCallCancelled && tCallCancelled->load())
        return UltraDbResult::Error(UltraDbResultCode::Cancelled,
                                    context + ": cancelled while waiting for another connection's lock", kDriverId);
    std::string msg = context;
    if (db) {
        const char* em = sqlite3_errmsg(db);
        if (em && *em) msg += std::string(": ") + em;
    }
    UltraDbResult r = UltraDbResult::Error(MapSqliteError(rc), msg, kDriverId);
    return r;
}

// Bind params to a prepared statement (indices are 1-based in SQLite).
UltraDbResult BindParams(sqlite3* db, sqlite3_stmt* stmt,
                         const UltraDbParams& params) {
    for (size_t i = 0; i < params.size(); ++i) {
        const UltraDbValue& v = params[i];
        const int idx = static_cast<int>(i) + 1;
        int rc = SQLITE_OK;
        switch (v.Type()) {
            case UltraDbType::Null:
                rc = sqlite3_bind_null(stmt, idx);
                break;
            case UltraDbType::Boolean:
            case UltraDbType::Int:
                rc = sqlite3_bind_int64(stmt, idx, v.AsInt64());
                break;
            case UltraDbType::Double:
                rc = sqlite3_bind_double(stmt, idx, v.AsDouble());
                break;
            case UltraDbType::Text: {
                std::string s = v.AsString();
                rc = sqlite3_bind_text(stmt, idx, s.c_str(),
                                       static_cast<int>(s.size()), SQLITE_TRANSIENT);
                break;
            }
            case UltraDbType::Blob: {
                std::vector<uint8_t> b = v.AsBlob();
                rc = sqlite3_bind_blob(stmt, idx, b.empty() ? "" : (const void*)b.data(),
                                       static_cast<int>(b.size()), SQLITE_TRANSIENT);
                break;
            }
        }
        if (rc != SQLITE_OK)
            return SqliteError(db, rc, "bind parameter " + std::to_string(idx));
    }
    return UltraDbResult::Ok();
}

// A prepared statement's column names, and what else SQLite knows about each
// column: the declared type always, the table and column it came from where
// the library has column metadata (checked at configure time:
// ULTRADATABASE_SQLITE_COLUMN_METADATA).
void SetColumns(sqlite3_stmt* stmt, UltraDbResultSet& out) {
    const int ncol = sqlite3_column_count(stmt);
    std::vector<std::string> cols;
    cols.reserve(ncol);
    for (int c = 0; c < ncol; ++c) {
        const char* name = sqlite3_column_name(stmt, c);
        cols.emplace_back(name ? name : "");
    }
    out.SetColumns(std::move(cols));

    std::vector<UltraDbColumnInfo> info;
    info.reserve(ncol);
    auto text = [](const char* s) { return s ? std::string(s) : std::string(); };
    for (int c = 0; c < ncol; ++c) {
        UltraDbColumnInfo ci;
        ci.name         = out.Columns()[static_cast<size_t>(c)];
        ci.declaredType = text(sqlite3_column_decltype(stmt, c));
#if defined(ULTRADATABASE_SQLITE_COLUMN_METADATA)
        ci.sourceSchema = text(sqlite3_column_database_name(stmt, c));
        ci.sourceTable  = text(sqlite3_column_table_name(stmt, c));
        ci.sourceColumn = text(sqlite3_column_origin_name(stmt, c));
#endif
        info.push_back(std::move(ci));
    }
    out.SetColumnInfo(std::move(info));
}

// The current row of a statement that has just stepped to SQLITE_ROW.
std::vector<UltraDbValue> ReadRow(sqlite3_stmt* stmt) {
    const int ncol = sqlite3_column_count(stmt);
    std::vector<UltraDbValue> vals;
    vals.reserve(ncol);
    for (int c = 0; c < ncol; ++c) {
        switch (sqlite3_column_type(stmt, c)) {
            case SQLITE_INTEGER:
                vals.emplace_back(static_cast<int64_t>(sqlite3_column_int64(stmt, c)));
                break;
            case SQLITE_FLOAT:
                vals.emplace_back(sqlite3_column_double(stmt, c));
                break;
            case SQLITE_TEXT: {
                const unsigned char* t = sqlite3_column_text(stmt, c);
                int n = sqlite3_column_bytes(stmt, c);
                vals.emplace_back(std::string(reinterpret_cast<const char*>(t),
                                              static_cast<size_t>(n)));
                break;
            }
            case SQLITE_BLOB: {
                const uint8_t* b = static_cast<const uint8_t*>(sqlite3_column_blob(stmt, c));
                int n = sqlite3_column_bytes(stmt, c);
                vals.emplace_back(std::vector<uint8_t>(b, b + n));
                break;
            }
            case SQLITE_NULL:
            default:
                vals.emplace_back(nullptr);
                break;
        }
    }
    return vals;
}

// Read column metadata + step the statement to completion, appending rows to
// `out`. Assumes the statement has already been reset and bound.
UltraDbResult RunStatement(sqlite3* db, sqlite3_stmt* stmt, UltraDbResultSet& out) {
    out.Clear();
    SetColumns(stmt, out);
    // sqlite3_changes() and sqlite3_last_insert_rowid() keep the last INSERT,
    // UPDATE or DELETE's figures until the next one, so a CREATE TRIGGER or a
    // SELECT after an INSERT would report the INSERT's. The connection's
    // running total says whether this statement changed rows at all.
    const unsigned before = static_cast<unsigned>(sqlite3_total_changes(db));

    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
        out.AddRow(ReadRow(stmt));

    UltraDbResult result;
    if (rc != SQLITE_DONE)
        return SqliteError(db, rc, "step");

    if (static_cast<unsigned>(sqlite3_total_changes(db)) != before) {
        result.affectedRows = sqlite3_changes(db);   // its own rows, not its triggers'
        result.lastInsertId = sqlite3_last_insert_rowid(db);
    }
    return result;
}

std::string Trimmed(const char* first, const char* last) {
    while (first < last && std::isspace(static_cast<unsigned char>(*first))) ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(last[-1]))) --last;
    // The statement text SQLite hands back ends at its ';', inclusive.
    if (last > first && last[-1] == ';') --last;
    while (last > first && std::isspace(static_cast<unsigned char>(last[-1]))) --last;
    return std::string(first, last);
}

// ---- Statement -------------------------------------------------------------

class SqliteConnection;

class SqliteStatement : public IUltraDbStatement {
public:
    SqliteStatement(SqliteConnection* owner, sqlite3_stmt* stmt)
        : owner_(owner), stmt_(stmt) {}
    ~SqliteStatement() override { if (stmt_) sqlite3_finalize(stmt_); }

    UltraDbResult Execute(const UltraDbParams& params, UltraDbResultSet& out) override;

private:
    SqliteConnection* owner_;
    sqlite3_stmt*     stmt_;
};

// ---- Cursor ----------------------------------------------------------------

class SqliteCursor : public IUltraDbCursor {
public:
    SqliteCursor(SqliteConnection* owner, sqlite3_stmt* stmt) : owner_(owner), stmt_(stmt) {}
    ~SqliteCursor() override;

    UltraDbResult Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) override;

private:
    SqliteConnection* owner_;
    sqlite3_stmt*     stmt_;
    bool              done_ = false;
};

// ---- Connection ------------------------------------------------------------

class SqliteConnection : public IUltraDbConnection {
public:
    // The busy timeout becomes the connection's own wait, which a Cancel ends.
    explicit SqliteConnection(sqlite3* db) : db_(db) { sqlite3_busy_handler(db_, &SqliteConnection::WaitForLock, this); }
    ~SqliteConnection() override {
        if (!db_) return;
        sqlite3_busy_handler(db_, nullptr, nullptr);   // it points at this object
        sqlite3_close_v2(db_);
    }

    std::string DriverName() const override { return kDriverId; }

    std::unique_ptr<IUltraDbStatement> Prepare(const std::string& sql,
                                               UltraDbResult& error) override {
        CallScope call(*this);
        sqlite3_stmt* stmt = nullptr;
        int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK || !stmt) {
            error = SqliteError(db_, rc, "prepare");
            if (stmt) sqlite3_finalize(stmt);
            return nullptr;
        }
        error = UltraDbResult::Ok();
        return std::make_unique<SqliteStatement>(this, stmt);
    }

    // SQLite takes the write lock up front, so a reader that later wants to
    // write cannot deadlock against another writer.
    std::string BeginTransactionSql() const override { return "BEGIN IMMEDIATE"; }

    UltraDbResult ExecuteDirect(const std::string& sql, const UltraDbParams& params,
                                UltraDbResultSet& out) override {
        CallScope call(*this);
        out.Clear();

        // With parameters, exactly one statement is expected.
        if (!params.empty()) {
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
            if (rc != SQLITE_OK || !stmt) {
                if (stmt) sqlite3_finalize(stmt);
                return SqliteError(db_, rc, "prepare");
            }
            UltraDbResult bindRes = BindParams(db_, stmt, params);
            if (!bindRes) { sqlite3_finalize(stmt); return bindRes; }
            UltraDbResult res = RunStatement(db_, stmt, out);
            sqlite3_finalize(stmt);
            return res;
        }

        // No parameters: allow a batch of ';'-separated statements. Rows from
        // the last row-returning statement are kept as the visible output.
        const char* tail = sql.c_str();
        UltraDbResult meta = UltraDbResult::Ok();
        while (tail && *tail) {
            sqlite3_stmt* stmt = nullptr;
            const char* next = nullptr;
            int rc = sqlite3_prepare_v2(db_, tail, -1, &stmt, &next);
            if (rc != SQLITE_OK)
                return SqliteError(db_, rc, "prepare");
            if (!stmt) { tail = next; continue; }  // trailing whitespace/comment

            UltraDbResultSet localRows;
            UltraDbResult res = RunStatement(db_, stmt, localRows);
            sqlite3_finalize(stmt);
            if (!res) return res;

            out = std::move(localRows);
            meta.affectedRows = res.affectedRows;
            meta.lastInsertId = res.lastInsertId;
            tail = next;
        }
        return meta;
    }

    // Introspection is plain SQL through ExecuteDirect, so it takes the
    // connection mutex statement by statement; see UltraDatabaseSqliteSchema.cpp.
    UltraDbResult ListSchemas(std::vector<std::string>& out) override {
        return SqliteListSchemas(*this, out);
    }
    UltraDbResult ListObjects(const std::string& schema,
                              std::vector<UltraDbObjectSummary>& out) override {
        return SqliteListObjects(*this, schema, out);
    }
    UltraDbResult DescribeTable(const std::string& schema, const std::string& table,
                                UltraDbTableSchema& out) override {
        return SqliteDescribeTable(*this, schema, table, out);
    }

    // Each statement of the script with its own result: the same tail loop as
    // ExecuteDirect's batch, keeping every result instead of the last.
    UltraDbResult ExecuteBatch(const std::string& sql,
                               std::vector<UltraDbStatementResult>& out) override {
        CallScope call(*this);
        out.clear();
        const char* tail = sql.c_str();
        while (tail && *tail) {
            sqlite3_stmt* stmt = nullptr;
            const char* next = nullptr;
            int rc = sqlite3_prepare_v2(db_, tail, -1, &stmt, &next);
            if (rc != SQLITE_OK) {
                // SQLite says nothing of where a statement it cannot parse
                // ends, so the rest of the script stands in for it.
                UltraDbStatementResult failed;
                failed.sql = Trimmed(tail, tail + std::strlen(tail));
                failed.result = SqliteError(db_, rc, "prepare");
                out.push_back(std::move(failed));
                return out.back().result;
            }
            if (!stmt) { tail = next; continue; }   // only whitespace / a comment

            UltraDbStatementResult one;
            one.sql = Trimmed(tail, next);
            one.returnsRows = sqlite3_column_count(stmt) > 0;
            one.result = RunStatement(db_, stmt, one.rows);
            sqlite3_finalize(stmt);
            const bool ok = one.result.success;
            out.push_back(std::move(one));
            if (!ok) return out.back().result;
            tail = next;
        }
        return UltraDbResult::Ok();
    }

    // sqlite3_interrupt is the one SQLite call made for exactly this: safe
    // from another thread, and it does not take the connection's lock - which
    // the running statement holds. It stops a statement that runs, not one
    // waiting for another connection's lock: the flag ends that wait
    // (WaitForLock). Both reach the call under way, not the next one.
    UltraDbResult Cancel() override {
        cancelled_.store(true);
        sqlite3_interrupt(db_);
        return UltraDbResult::Ok();
    }

    std::unique_ptr<IUltraDbCursor> OpenCursor(const std::string& sql,
                                               const UltraDbParams& params,
                                               UltraDbResult& error) override {
        CallScope call(*this);
        sqlite3_stmt* stmt = nullptr;
        const char* tail = nullptr;
        int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, &tail);
        if (rc != SQLITE_OK || !stmt) {
            error = stmt ? SqliteError(db_, rc, "prepare")
                         : UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                                "a cursor needs a statement", kDriverId);
            if (stmt) sqlite3_finalize(stmt);
            return nullptr;
        }
        // One statement: what would a cursor over the second one even mean.
        for (const char* t = tail; t && *t; ++t) {
            if (!std::isspace(static_cast<unsigned char>(*t)) && *t != ';') {
                sqlite3_finalize(stmt);
                error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                             "a cursor takes one statement", kDriverId);
                return nullptr;
            }
        }
        UltraDbResult bound = BindParams(db_, stmt, params);
        if (!bound) { sqlite3_finalize(stmt); error = bound; return nullptr; }
        error = UltraDbResult::Ok();
        return std::make_unique<SqliteCursor>(this, stmt);
    }

    // Called by SqliteCursor; takes the connection mutex for one page.
    UltraDbResult FetchCursor(sqlite3_stmt* stmt, bool& done, size_t maxRows,
                              UltraDbResultSet& out, bool& exhausted) {
        CallScope call(*this);
        out.Clear();
        SetColumns(stmt, out);
        exhausted = done;
        while (!done && out.Size() < maxRows) {
            const int rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW) { out.AddRow(ReadRow(stmt)); continue; }
            done = true;
            exhausted = true;
            if (rc != SQLITE_DONE) return SqliteError(db_, rc, "step");
        }
        return UltraDbResult::Ok();
    }

    void FinalizeCursor(sqlite3_stmt* stmt) {
        CallScope call(*this);
        sqlite3_finalize(stmt);
    }

    // Called by SqliteStatement::Execute under the connection mutex.
    UltraDbResult ExecuteStatement(sqlite3_stmt* stmt, const UltraDbParams& params,
                                   UltraDbResultSet& out) {
        CallScope call(*this);
        sqlite3_reset(stmt);
        sqlite3_clear_bindings(stmt);
        UltraDbResult bindRes = BindParams(db_, stmt, params);
        if (!bindRes) return bindRes;
        return RunStatement(db_, stmt, out);
    }

private:
    // One call on the connection: its mutex, a cancel from before it
    // forgotten - as sqlite3_interrupt forgets one made while nothing runs -
    // and the flag SqliteError reads on this thread while it lasts.
    class CallScope {
    public:
        explicit CallScope(SqliteConnection& connection) : lock_(connection.mtx_), previous_(tCallCancelled) {
            connection.cancelled_.store(false);
            tCallCancelled = &connection.cancelled_;
        }
        ~CallScope() { tCallCancelled = previous_; }
        CallScope(const CallScope&) = delete;
        CallScope& operator=(const CallScope&) = delete;

    private:
        std::lock_guard<std::mutex> lock_;
        const std::atomic<bool>*    previous_;
    };

    // SQLite's busy handler: the waits sqlite3_busy_timeout makes - short at
    // first, then 100 ms at a time, kBusyTimeoutMs in all - unless a Cancel
    // comes, which ends the wait within one of them. 0: give up (Busy).
    static int WaitForLock(void* self, int count) {
        static const int kDelays[] = {1, 2, 5, 10, 15, 20, 25, 25, 25, 50, 50, 100};
        static const int kTotals[] = {0, 1, 3, 8, 18, 33, 53, 78, 103, 128, 178, 228};
        constexpr int kSteps = static_cast<int>(sizeof(kDelays) / sizeof(kDelays[0]));
        const auto* connection = static_cast<const SqliteConnection*>(self);
        if (connection->cancelled_.load()) return 0;
        int delay = count < kSteps ? kDelays[count] : kDelays[kSteps - 1];
        const int waited = count < kSteps ? kTotals[count]
                                          : kTotals[kSteps - 1] + (count - (kSteps - 1)) * kDelays[kSteps - 1];
        if (waited + delay > kBusyTimeoutMs) {
            delay = kBusyTimeoutMs - waited;
            if (delay <= 0) return 0;
        }
        sqlite3_sleep(delay);
        return connection->cancelled_.load() ? 0 : 1;
    }

    sqlite3*          db_;
    std::mutex        mtx_;
    std::atomic<bool> cancelled_{false};   // a Cancel during the call under way
};

SqliteCursor::~SqliteCursor() {
    if (stmt_ && owner_) owner_->FinalizeCursor(stmt_);
}

UltraDbResult SqliteCursor::Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) {
    return owner_->FetchCursor(stmt_, done_, maxRows, out, exhausted);
}

UltraDbResult SqliteStatement::Execute(const UltraDbParams& params, UltraDbResultSet& out) {
    if (!stmt_ || !owner_)
        return UltraDbResult::Error(UltraDbResultCode::Misuse, "statement finalized", kDriverId);
    return owner_->ExecuteStatement(stmt_, params, out);
}

// ---- Driver ----------------------------------------------------------------

class SqliteDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "UltraDatabase SQLite driver"; }

    std::vector<std::string> GetDriverIds() const override {
        return {"sqlite", "sqlite3"};
    }

    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig& config,
                                             UltraDbResult& error) override {
        std::string path = config.database;
        if (path.empty())
            path = ":memory:";
        else if (path != ":memory:")
            path = ExpandUserPath(path);

        int flags = config.readOnly
                        ? SQLITE_OPEN_READONLY
                        : (SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        flags |= SQLITE_OPEN_FULLMUTEX;  // serialized; we also guard with our mutex

        // Encrypted at rest (UltraDatabaseEncryption.h): the file is checked
        // against the key first, so a wrong key or a plain file is said as
        // such rather than as SQLite's "file is not a database"; then opened
        // through the encrypting VFS, which takes the key waiting for this name.
        const bool encrypted = config.encryptionKey != nullptr;
        bool isNew = false;
        std::string fullPath;
        if (encrypted) {
            if (path == ":memory:") {
                error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                             "an in-memory database is never written: it has nothing to encrypt",
                                             kDriverId);
                return nullptr;
            }
            error = SqliteCipherPrepare(path, *config.encryptionKey, isNew);
            if (!error) return nullptr;
            fullPath = SqliteCipherFullPath(path);
            SqliteCipherSetPendingKey(fullPath, config.encryptionKey);
        }

        sqlite3* db = nullptr;
        int rc = sqlite3_open_v2(path.c_str(), &db, flags, encrypted ? SqliteCipherVfsName() : nullptr);
        if (encrypted) SqliteCipherSetPendingKey(fullPath, nullptr);
        if (rc != SQLITE_OK) {
            error = SqliteError(db, rc, "open '" + path + "'");
            if (db) sqlite3_close_v2(db);
            return nullptr;
        }
        sqlite3_busy_timeout(db, kBusyTimeoutMs);   // until the connection's own wait replaces it
        if (encrypted) {
            if (UltraDbResult configured = SqliteCipherConfigure(db, isNew && !config.readOnly); !configured) {
                sqlite3_close_v2(db);
                error = configured;
                return nullptr;
            }
        }
        sqlite3_exec(db, "PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);

        error = UltraDbResult::Ok();
        return std::make_unique<SqliteConnection>(db);
    }
};

} // namespace

namespace ultradb_internal {

std::string ExpandUserPath(const std::string& path) {
    if (path.empty() || path[0] != '~') return path;
    const char* home = std::getenv("HOME");
    if (!home || !*home) return path;
    // "~" or "~/..." -> "$HOME" + rest
    if (path.size() == 1) return home;
    if (path[1] == '/') return std::string(home) + path.substr(1);
    return path;  // "~user" form unsupported; leave as-is
}

IUltraDbDriverPlugin* BuiltinSqliteDriver() {
    static SqliteDriver driver;
    static std::once_flag once;
    std::call_once(once, [] { UltraDatabase_RegisterDriver(&driver); });
    return &driver;
}

} // namespace ultradb_internal

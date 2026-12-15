// include/UltraDatabase/UltraDatabaseQuery.h
// The query surface. Values are always passed separately from SQL text and
// bound by the driver, so user input never becomes part of a SQL string.
// Version: 0.8.0 - UltraDb_RunAsync: any work in a connection's line
// Version: 0.7.0 - UltraDb_QueryAsync, UltraDb_CancelAsync, UltraDb_WaitAsync
// Version: 0.6.0 - UltraDb_MssqlScriptBatches
// Version: 0.5.0 - UltraDb_MysqlScriptStatements
// Version: 0.4.0 - statement observers: every statement reported as it ends
// Version: 0.3.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDatabaseCore.h"
#include "UltraDatabaseValue.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// ---- One-shot queries ------------------------------------------------------

// Run a row-returning statement (typically SELECT) on the named connection.
// Placeholders in `sql` are filled from `params` in order.
UltraDbResult UltraDb_Query(const std::string& connection,
                            const std::string& sql,
                            const UltraDbParams& params,
                            UltraDbResultSet& out);

// Convenience overload for parameterless queries.
UltraDbResult UltraDb_Query(const std::string& connection,
                            const std::string& sql,
                            UltraDbResultSet& out);

// Run a non-row-returning statement (INSERT/UPDATE/DELETE/DDL). The result's
// affectedRows / lastInsertId carry the outcome. With no params, `sql` may
// contain several statements separated by ';'.
UltraDbResult UltraDb_Exec(const std::string& connection,
                           const std::string& sql,
                           const UltraDbParams& params = {});

// ---- Prepared statements ---------------------------------------------------

// Compile a single statement for repeated execution. Returns a handle (or
// UltraDbInvalidHandle on failure — pass an optional UltraDbResult to learn
// why). Finalize the handle when done.
UltraDbHandle UltraDb_Prepare(const std::string& connection,
                              const std::string& sql,
                              UltraDbResult* error = nullptr);

// Execute a prepared statement with fresh parameters, discarding any rows.
UltraDbResult UltraDb_ExecPrepared(UltraDbHandle statement,
                                   const UltraDbParams& params = {});

// Execute a prepared row-returning statement with fresh parameters.
UltraDbResult UltraDb_QueryPrepared(UltraDbHandle statement,
                                    const UltraDbParams& params,
                                    UltraDbResultSet& out);

// Release a prepared statement handle.
UltraDbResult UltraDb_Finalize(UltraDbHandle statement);

// ---- Scripts ---------------------------------------------------------------

// Run a script of ';'-separated statements and report each one: its text, its
// outcome and its rows. Stops after the first statement that fails (it is the
// last entry, carrying the error) and returns that error, or success. What a
// SQL console runs a pasted script with; UltraDb_Exec with no parameters runs
// a batch too, but reports only the last statement. PostgreSQL scripts are
// split on the client, as psql splits them (UltraDatabasePostgresSql.cpp), and
// each statement is its own autocommit statement unless the script BEGINs.
UltraDbResult UltraDb_ExecBatch(const std::string& connection,
                                const std::string& sql,
                                std::vector<UltraDbStatementResult>& out);

// Where each statement of a MySQL / MariaDB script is, as UltraDb_ExecBatch
// cuts it on such a connection - DELIMITER lines, BEGIN ... END bodies, `#`
// comments and backslash escapes read as the mysql client reads them: byte
// offsets from the statement's first token (comments before it are not part
// of it) to its end before the terminator, and just past the terminator
// (== `end` for a last statement without one). Plain text, no connection: for
// an editor's "run the statement under the caret", or counting what an
// import will run.
struct UltraDbScriptStatement {
    size_t begin = 0;
    size_t end = 0;
    size_t terminatorEnd = 0;
};
std::vector<UltraDbScriptStatement> UltraDb_MysqlScriptStatements(const std::string& script);

// The batches of a SQL Server script as UltraDb_ExecBatch cuts it on such a
// connection - at the lines holding only GO, as sqlcmd cuts it - each from
// its first token to its last, and to the end of its GO line, before its
// line break (`terminatorEnd`). A GO
// with a repeat count is one span; space and comments alone are none.
std::vector<UltraDbScriptStatement> UltraDb_MssqlScriptBatches(const std::string& script);

// ---- Cancelling ------------------------------------------------------------

// Stop the statement now running on the named connection, from another thread
// - the Stop button of a console. The running call returns with
// UltraDbResultCode::Cancelled. Success means the request was made, including
// when nothing was running (then nothing happens); a connection not yet
// opened has nothing to cancel. It also reaches a statement that began on
// the name before the name was re-registered or closed - such a statement
// runs on to its end on the old connection, and is still the name's to stop.
// ConnectionNotFound only when the name has neither a connection nor such a
// statement.
UltraDbResult UltraDb_CancelQuery(const std::string& connection);

// ---- Asynchronous queries --------------------------------------------------

// What an asynchronous query hands back: its outcome and its rows, both the
// callback's to keep (move them into what it posts to its own thread).
using UltraDbQueryCallback = std::function<void(UltraDbResult result, UltraDbResultSet rows)>;

// Run `sql` as UltraDb_Query does, on a worker thread of UltraDatabase's own,
// and return at once: the UI never waits on the database. `onDone` is called
// exactly once, on that worker thread - post to your own loop from it
// (UltraCanvasApplication::PostToUIThread) and do not block in it. It gets
// every outcome there is: the rows, a failed statement, a connection name
// nobody registered (ConnectionNotFound), Cancelled. A statement that writes
// runs the same way (its result's affectedRows, no rows).
//
// Queries on one connection run one after another, in the order they were
// started, each callback returning before the next query begins; queries on
// different connections run side by side, on up to four threads. A
// synchronous call on the same connection from another thread takes its turn
// with them, as calls on one connection always do. Statement observers see
// each query as UltraDb_Query reports it.
//
// Returns the query's handle, for UltraDb_CancelAsync and UltraDb_WaitAsync;
// it is forgotten once the callback has returned. UltraDbInvalidHandle (and
// `error`, when given) only when nothing was started - no callback
// (InvalidArgument), or no thread can be started here (Unsupported: a
// WebAssembly build without threads) - and then `onDone` is never called.
UltraDbHandle UltraDb_QueryAsync(const std::string& connection,
                                 const std::string& sql,
                                 const UltraDbParams& params,
                                 UltraDbQueryCallback onDone,
                                 UltraDbResult* error = nullptr);

// Any work in `connection`'s line, on the same workers: `work` runs when the
// connection's turn comes - a transaction, the document calls of
// UltraDatabaseDocument.h, several calls that belong together - and
// `onDone` gets what it returned, on the worker, exactly once (Cancelled,
// without `work` running, for one cancelled before its turn). `work` should
// make its calls on `connection`: that is the line that keeps them in order,
// and the connection UltraDb_CancelAsync cancels while it runs. What it
// reads, it hands to `onDone` through a shared object of its own; an
// exception it throws comes back as Internal. The handle, and
// UltraDbInvalidHandle, as for UltraDb_QueryAsync.
//     auto changed = std::make_shared<UltraDbDocumentWrite>();
//     UltraDb_RunAsync("crm",
//         [changed] { return UltraDb_DocUpdate("crm", "contacts", R"({"_id": ?})", R"({"$set": {"seen": true}})",
//                                              { 7 }, UltraDbDocUpdate::One, false, *changed); },
//         [changed](UltraDbResult result) { /* post result and changed->modified to the UI */ });
UltraDbHandle UltraDb_RunAsync(const std::string& connection,
                               std::function<UltraDbResult()> work,
                               std::function<void(UltraDbResult)> onDone,
                               UltraDbResult* error = nullptr);

// Stop an asynchronous query, from any thread. One still waiting for its turn
// never runs: its callback gets Cancelled. One running is cancelled as
// UltraDb_CancelQuery cancels a statement - a statement that ends before the
// cancel reaches it reports its own result, and on a connection another
// thread is using at that moment the statement running then is the one
// stopped. Success also when the query has
// finished, or its callback is running: there is nothing left to stop, and
// a handle that is not known any more is taken as such a one.
// InvalidArgument for UltraDbInvalidHandle.
UltraDbResult UltraDb_CancelAsync(UltraDbHandle query);

// Wait until the query's callback has returned - a test, a shutdown that must
// not cut a write short. `timeoutMs` < 0 waits as long as it takes. Success
// once it has returned (at once for a handle not known any more); Busy when
// the time ran out first; Misuse on one of UltraDatabase's worker threads -
// a callback must not wait, as the query it waits for may need its thread.
// Before the program exits, wait for (or cancel) what it started.
UltraDbResult UltraDb_WaitAsync(UltraDbHandle query, int timeoutMs = -1);

// ---- Cursors ---------------------------------------------------------------

// A forward-only cursor over a query's rows, fetched a page at a time, so a
// table of ten million rows can be exported or shown without being held.
// SQLite steps the statement as pages are asked for. PostgreSQL declares a
// server-side cursor: WITH HOLD outside a transaction (the server keeps the
// result; the connection stays free for other statements), WITHOUT HOLD
// inside one (it ends with the transaction). Close it when done - an open
// SQLite cursor keeps its read snapshot.
UltraDbHandle UltraDb_OpenCursor(const std::string& connection,
                                 const std::string& sql,
                                 const UltraDbParams& params = {},
                                 UltraDbResult* error = nullptr);

// The next page: up to `maxRows` rows into `out` (cleared first; its columns
// are set even when no row is left). `exhausted` is set once the last row has
// been read; a further fetch then returns no rows.
UltraDbResult UltraDb_FetchRows(UltraDbHandle cursor, size_t maxRows,
                                UltraDbResultSet& out, bool& exhausted);

// Release a cursor. Safe on a cursor whose transaction already ended.
UltraDbResult UltraDb_CloseCursor(UltraDbHandle cursor);

// ---- Watching statements ---------------------------------------------------

// What ran, reported once it has ended - an admin tool's SQL log, a debug
// trace. Bound values are not reported, only how many there were: they are
// the user's data, and a log is no place for a password column.
struct UltraDbStatementEvent {
    enum class Kind {
        Query,          // UltraDb_Query, UltraDb_QueryInTx, UltraDb_QueryPrepared
        Exec,           // UltraDb_Exec, UltraDb_ExecInTx, UltraDb_ExecPrepared
        Transaction,    // BEGIN, COMMIT, ROLLBACK
        Script,         // one statement of UltraDb_ExecBatch
        Cursor,         // UltraDb_OpenCursor (its pages are not reported)
        Introspection   // UltraDb_ListSchemas / ListObjects / DescribeTable: `sql` says which
    };
    Kind          kind = Kind::Query;
    std::string   connection;          // the name it ran on
    std::string   sql;                 // as sent; a prepared statement's text
    size_t        boundValues = 0;
    size_t        rows = 0;            // rows returned; 0 for a statement that returns none
    bool          inTransaction = false;
    double        seconds = 0.0;       // the call's wall time; -1 for a statement of a script,
                                       // which the engine runs as one call
    UltraDbResult result;              // the outcome, affectedRows and all
};

using UltraDbStatementObserver = std::function<void(const UltraDbStatementEvent&)>;

// Every statement on every connection is reported to `observer`, on the
// thread that ran it, after it ended and outside every lock of the module -
// so the observer may run statements itself (they are reported too), and
// must be thread-safe and quick: the caller waits for it. Returns an id for
// UltraDb_RemoveStatementObserver; 0 for an empty function. With no observer
// added, nothing is timed or copied.
int UltraDb_AddStatementObserver(UltraDbStatementObserver observer);

// Stops reporting to the observer `id` added. A report already under way on
// another thread can still end after this returns, so what the observer uses
// is best owned by it (a shared_ptr it captured), not borrowed.
void UltraDb_RemoveStatementObserver(int id);

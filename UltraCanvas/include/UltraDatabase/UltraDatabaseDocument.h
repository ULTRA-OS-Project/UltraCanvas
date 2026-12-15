// include/UltraDatabase/UltraDatabaseDocument.h
// Document stores - MongoDB first - through the same named connections as
// the SQL engines: a connection registered with driver "mongodb" is reached
// with the verbs below rather than with SQL. Documents, filters, updates,
// projections, sorts and pipelines are JSON text (MongoDB Extended JSON, so
// {"$oid": ...}, {"$date": ...} and {"$numberDecimal": ...} say what plain
// JSON cannot), and documents come back as Relaxed Extended JSON - parse them
// with UltraCanvasJSON or any JSON reader. Each is an object ({...}) but a
// pipeline and an update of fields, which may be a pipeline too: a JSON array
// given as a document, a filter, a projection, a sort, a command or index
// keys is refused (InvalidArgument), where MongoDB would read it as an object
// with the fields "0", "1", ... and match nothing, or write those fields.
//
// **Values are bound, never pasted in.** Every `?` that stands where a JSON
// value may stand - outside a string - takes the next value of `params`, in
// order (a filter's before an update's): text is escaped as a JSON string,
// an Int becomes {"$numberLong": ...}, a Double {"$numberDouble": ...}, a
// Blob {"$binary": ...}. So
//     UltraDb_DocFind("crm", "contacts", R"({"name": ?, "age": {"$gte": ?}})", { name, 18 }, {}, docs);
// finds the name a user typed whatever it holds - quotes, braces, "$where" -
// where building the JSON by hand would let a user's text become an operator.
// A `?` inside a JSON string is the character itself.
//
// A read-only connection (UltraDbConnectionConfig::readOnly) refuses every
// verb that writes - inserts, updates, deletes, drops, index builds, a
// pipeline with $out or $merge, and every command that is not one of the
// read-only ones - before anything is sent.
//
// The SQL calls (UltraDb_Query, UltraDb_Exec, transactions) answer
// Unsupported on a document store. Introspection works: UltraDb_ListSchemas
// lists the databases, UltraDb_ListObjects the collections and views of one,
// and UltraDb_DescribeTable a collection - its indexes, its size, and the
// fields a sample of its documents holds (MongoDB keeps no schema). The
// server calls of UltraDatabaseServer.h report its operations, parameters,
// sizes and status; UltraDb_CancelQuery stops what the connection is
// running (killOp).
//
// doc-check: example
//   #include <UltraDatabase/UltraDatabase.h>
//
//   UltraDbConnectionConfig cfg;
//   cfg.name = "crm"; cfg.driver = "mongodb";
//   cfg.host = "db.example.com"; cfg.database = "crm";
//   cfg.user = "crm-app"; cfg.credentials = "vault:crm-mongo";
//   UltraDb_RegisterConnection(cfg);
//
//   std::string id;
//   UltraDb_DocInsert("crm", "contacts", R"({"name": ?, "tags": ["new"]})", { "Erika" }, &id);
//
//   UltraDbFindOptions options;
//   options.sort = R"({"name": 1})";
//   options.limit = 50;
//   std::vector<std::string> docs;
//   UltraDb_DocFind("crm", "contacts", R"({"tags": ?})", { "new" }, options, docs);
//
//   UltraDbDocumentWrite written;
//   UltraDb_DocUpdate("crm", "contacts", R"({"name": ?})", R"({"$set": {"seen": true}})", { "Erika" },
//                     UltraDbDocUpdate::Many, false, written);
//
//   // Documents that differ from each other - a file's - in one batch,
//   // going on past those the collection already has.
//   std::vector<std::string> file = { R"({"_id": 1, "name": "Ada"})", R"({"_id": 2, "name": "Lin"})" };
//   UltraDb_DocInsertBatch("crm", "contacts", file, false, written);
//   for (const UltraDbDocumentError& refused : written.errors)
//       if (!refused.duplicateKey) { /* refused.index, refused.message */ }
//
// Version: 0.3.0 - UltraDb_DocFindAsync, UltraDb_DocAggregateAsync, UltraDb_DocCountAsync
// Version: 0.2.2 - every JSON that must be an object refuses an array, not only documents
// Version: 0.2.1 - a replacement that is a JSON array is refused
// Version: 0.2.0 - UltraDb_DocInsertBatch: different documents in one batch, each one refused reported
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDatabaseCore.h"
#include "UltraDatabaseValue.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// How a find reads: which fields, in what order, how many. Each JSON field
// may hold `?` too; their values follow the filter's in `params`.
struct UltraDbFindOptions {
    std::string projection;   // {"name": 1, "_id": 0}; "" for whole documents
    std::string sort;         // {"date": -1}; "" for the store's order
    int64_t     limit = 0;    // at most this many; 0 for all
    int64_t     skip = 0;     // after leaving out this many
};

// A document a batch insert did not write (UltraDb_DocInsertBatch).
struct UltraDbDocumentError {
    size_t            index = 0;          // its place in the documents given, from 0
    UltraDbResultCode code = UltraDbResultCode::QueryFailed;   // ConstraintViolation: a duplicate key or a failed validation
    bool              duplicateKey = false;   // the collection already had its _id, or another unique key it holds
    std::string       serverCode;         // the store's own code ("11000"); "" when refused before sending
    std::string       message;
};

// What a write did.
struct UltraDbDocumentWrite {
    int64_t                  matched = 0;    // update / replace: documents the filter found
    int64_t                  modified = 0;   // inserted, modified or deleted
    std::vector<std::string> insertedIds;    // each inserted document's _id, as JSON ({"$oid": "..."})
    std::string              upsertedId;     // an upsert that inserted: the new _id, as JSON; else ""
    std::vector<UltraDbDocumentError> errors;   // UltraDb_DocInsertBatch: each document refused, in order
};

enum class UltraDbDocUpdate {
    One,        // the first document the filter matches
    Many,       // every document it matches
    Replace     // the first, replaced whole by the update document (no operators; a JSON array is refused)
};

// Insert one document. Without an _id it is given an ObjectId, returned in
// `insertedId` (as JSON) when asked for.
UltraDbResult UltraDb_DocInsert(const std::string& connection, const std::string& collection,
                                const std::string& document, const UltraDbParams& params = {},
                                std::string* insertedId = nullptr);

// Insert one document per entry of `rows`: `document` is bound with each in
// turn - a template, as a prepared INSERT is. Sent as one batch; ordered, so
// a failure stops it there (`out.modified` says how many went in).
UltraDbResult UltraDb_DocInsertMany(const std::string& connection, const std::string& collection,
                                    const std::string& document, const std::vector<UltraDbParams>& rows,
                                    UltraDbDocumentWrite& out);

// Insert `documents` - whole JSON documents that differ from each other, as
// a file holds them - in one batch: a round trip carries thousands of them,
// where UltraDb_DocInsert sends one. Nothing is bound (a `?` is no
// placeholder here; JSON has none outside a string). A document that does
// not parse, or is a JSON array, is refused like one the store refuses,
// before it is sent; a batch larger than the store takes in one message
// (MongoDB: 48 MB, 100,000 documents) is split by its driver, the indexes
// still the list's.
// `ordered`: the first document refused stops the batch - those before it
// are written, none after - as UltraDb_DocInsertMany does. Not ordered: the
// store goes on past each one refused and writes the rest, so a file
// imported again inserts what is new and leaves out what is there
// (`duplicateKey`). Either way `out.modified` counts the documents written,
// `out.insertedIds` names them, and `out.errors` lists the refused with
// their index; the result is an error, coded and worded by the first of
// them ("document 7: ..."), whenever one was refused. An empty list writes
// nothing and succeeds.
UltraDbResult UltraDb_DocInsertBatch(const std::string& connection, const std::string& collection,
                                     const std::vector<std::string>& documents, bool ordered,
                                     UltraDbDocumentWrite& out);

// The documents `filter` matches ("" or "{}" for all).
UltraDbResult UltraDb_DocFind(const std::string& connection, const std::string& collection,
                              const std::string& filter, const UltraDbParams& params,
                              const UltraDbFindOptions& options, std::vector<std::string>& out);

// How many documents `filter` matches.
UltraDbResult UltraDb_DocCount(const std::string& connection, const std::string& collection,
                               const std::string& filter, const UltraDbParams& params, int64_t& count);

// Update (or replace) what `filter` matches; `params` bind the filter's `?`
// first, then the update's. An update is operators (`{"$set": ...}`) or a
// pipeline of stages (`[{"$set": ...}]`); a replacement is a document, and a
// JSON array given as one is refused (InvalidArgument). With `upsert`, a
// filter that matches nothing inserts a document instead (out.upsertedId).
UltraDbResult UltraDb_DocUpdate(const std::string& connection, const std::string& collection,
                                const std::string& filter, const std::string& update,
                                const UltraDbParams& params, UltraDbDocUpdate mode, bool upsert,
                                UltraDbDocumentWrite& out);

// Delete the first document `filter` matches, or every one with `many`.
UltraDbResult UltraDb_DocDelete(const std::string& connection, const std::string& collection,
                                const std::string& filter, const UltraDbParams& params, bool many,
                                int64_t& deleted);

// Run an aggregation pipeline (a JSON array of stages) and return what it
// produces.
UltraDbResult UltraDb_DocAggregate(const std::string& connection, const std::string& collection,
                                   const std::string& pipeline, const UltraDbParams& params,
                                   std::vector<std::string>& out);

// Run a database command ({"ping": 1}, {"dbStats": 1}, {"distinct": ...})
// on the connection's database; its reply as JSON.
UltraDbResult UltraDb_DocCommand(const std::string& connection, const std::string& command,
                                 const UltraDbParams& params, std::string& reply);

// The collections (and views) of the connection's database, sorted.
UltraDbResult UltraDb_DocListCollections(const std::string& connection, std::vector<std::string>& out);

// Drop a collection with its documents and indexes; one that is not there is
// not an error.
UltraDbResult UltraDb_DocDropCollection(const std::string& connection, const std::string& collection);

// Build an index on `keys` ({"name": 1, "date": -1}); its name - the store's
// own, from the keys - in `name`.
UltraDbResult UltraDb_DocCreateIndex(const std::string& connection, const std::string& collection,
                                     const std::string& keys, bool unique, std::string& name);

// ---- Asynchronous -----------------------------------------------------------

// The reads a view shows, run as UltraDb_QueryAsync runs a query: on
// UltraDatabase's worker threads, in the connection's line - one after
// another in the order started, different connections side by side - and
// answered exactly once, on the worker (post to your own thread from there;
// do not block). The documents, or the count, are the callback's to keep;
// every outcome reaches it, Cancelled included. UltraDb_CancelAsync and
// UltraDb_WaitAsync (UltraDatabaseQuery.h) take the handle. The other
// document calls - the writes, a command, a cursor's pages - run there
// through UltraDb_RunAsync. UltraDb_QueryAsync itself is SQL: on a document
// store it answers Unsupported, as UltraDb_Query does.
using UltraDbDocumentsCallback = std::function<void(UltraDbResult result, std::vector<std::string> documents)>;
using UltraDbCountCallback     = std::function<void(UltraDbResult result, int64_t count)>;

UltraDbHandle UltraDb_DocFindAsync(const std::string& connection, const std::string& collection,
                                   const std::string& filter, const UltraDbParams& params,
                                   const UltraDbFindOptions& options, UltraDbDocumentsCallback onDone,
                                   UltraDbResult* error = nullptr);

UltraDbHandle UltraDb_DocAggregateAsync(const std::string& connection, const std::string& collection,
                                        const std::string& pipeline, const UltraDbParams& params,
                                        UltraDbDocumentsCallback onDone, UltraDbResult* error = nullptr);

UltraDbHandle UltraDb_DocCountAsync(const std::string& connection, const std::string& collection,
                                    const std::string& filter, const UltraDbParams& params,
                                    UltraDbCountCallback onDone, UltraDbResult* error = nullptr);

// ---- Cursors ---------------------------------------------------------------
// A find read a page at a time, so a collection too large to hold is never
// held. The handle is closed with UltraDb_DocCloseCursor.

UltraDbHandle UltraDb_DocOpenCursor(const std::string& connection, const std::string& collection,
                                    const std::string& filter, const UltraDbParams& params,
                                    const UltraDbFindOptions& options, UltraDbResult* error = nullptr);

// Up to `maxDocuments` more (out cleared first); `exhausted` once the last is read.
UltraDbResult UltraDb_DocFetch(UltraDbHandle cursor, size_t maxDocuments, std::vector<std::string>& out,
                               bool& exhausted);

UltraDbResult UltraDb_DocCloseCursor(UltraDbHandle cursor);

// ---- Binding ---------------------------------------------------------------

// `json` with each `?` outside a string replaced by the next of `params`
// (from `next`, which is advanced), as the calls above bind them. For a
// caller building a document for another tool, and for the tests.
// InvalidArgument when `params` runs out.
UltraDbResult UltraDb_DocBindJson(const std::string& json, const UltraDbParams& params, size_t& next,
                                  std::string& out);

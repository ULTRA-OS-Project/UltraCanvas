// Apps/UltraDBAdmin/engine/DbAdminDocuments.h
// A MongoDB collection in UltraDBAdmin's Documents tab: read a page at a
// time with a filter and a sort typed as JSON, counted, and edited one
// document at a time - a new one inserted, one changed replaced whole, one
// deleted - always by its _id, so an edit never reaches another document.
// MongoDB keeps no schema and runs no SQL: these go through UltraDatabase's
// document calls (UltraDatabaseDocument.h), never UltraDb_Query.
//
// The document calls work on the connection's own database, while the tree
// shows every database of the server: a collection of another database is
// reached through a session of its own (ConnectionStore::RegisterDatabase),
// signed in where the connection signs in.
//
// Documents are relaxed Extended JSON as the driver writes them: an ObjectId
// is {"$oid": "..."}, a date {"$date": "..."}. A number keeps the type it is
// written as on its way back ({"$numberLong": "5"} stays a 64-bit integer, a
// plain 5 becomes a 32-bit one), so the editor shows each document's own text,
// only indented (IndentJson): no number is parsed and written again.
//
// Export and import move documents to and from a file as that same text:
// JSON Lines (a document a line, mongoexport's own) or a JSON array
// (mongoexport --jsonArray), so a file either tool wrote reads here, and the
// other way round.
// Version: 0.5.0 - the texts in the person's language (Tr / TrF / TrN)
// Version: 0.4.0 - FindDocumentsAsync, CountDocumentsAsync: the tab's pages on UltraDatabase's workers
// Version: 0.3.0 - the import sent in batches of 1,000
// Version: 0.2.0 - export to and import from JSON Lines and JSON arrays
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraDatabase/UltraDatabase.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace UltraDBAdmin {

struct DocumentQuery {
    std::string filter;     // a JSON object; "" or "{}" for every document
    std::string sort;       // a JSON object such as {"name": 1}; "" for the store's order
    int64_t     pageSize = 50;
};

// "" when `text` is empty or a JSON object; else what is wrong with it,
// `what` ("The filter", in the person's language) starting the sentence.
std::string CheckJsonObject(const std::string& text, const std::string& what);

// Page `page` (from 0) of `collection` through `session`. Call it on a worker.
UltraDbResult FindDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                            size_t page, std::vector<std::string>& out);

// How many documents the query's filter finds.
UltraDbResult CountDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                             int64_t& count);

// FindDocuments and CountDocuments on UltraDatabase's workers
// (UltraDb_DocFindAsync, UltraDb_DocCountAsync), in `session`'s line, one
// after another in the order asked: `onDone` hears the answer on a worker.
// The handle cancels it (UltraDb_CancelAsync): one still waiting never runs,
// one running is stopped on the server (killOp) and answers Cancelled - so
// give them a session where nothing else runs (ConnectionStore::
// RegisterDatabaseReads), as a cancel stops every operation of its session.
// UltraDbInvalidHandle when nothing was started - a filter or sort that is
// not a JSON object, no worker to be had - with `error` saying why; `onDone`
// is then never called.
UltraDbHandle FindDocumentsAsync(const std::string& session, const std::string& collection,
                                 const DocumentQuery& query, size_t page, UltraDbDocumentsCallback onDone,
                                 UltraDbResult& error);
UltraDbHandle CountDocumentsAsync(const std::string& session, const std::string& collection,
                                  const DocumentQuery& query, UltraDbCountCallback onDone, UltraDbResult& error);

// {"_id": <the document's _id>} - the filter that finds this document alone;
// false with `error` set when it has no _id or is not a JSON object.
bool IdFilter(const std::string& document, std::string& filter, std::string& error);

// The document's _id as JSON text ("" when it has none), for the list.
std::string DocumentId(const std::string& document);

// A new document (`original` empty) inserted, or `original` replaced whole by
// `edited`, found by its _id. `edited` may leave the _id out (it is kept) but
// not change it: MongoDB never changes a document's _id. `message` says what
// happened ("Inserted ...", "Replaced ...", "No document had that _id any
// more"). Call it on a worker.
UltraDbResult SaveDocument(const std::string& session, const std::string& collection, const std::string& original,
                           const std::string& edited, std::string& message);

// `document` deleted, found by its _id.
UltraDbResult DeleteDocument(const std::string& session, const std::string& collection, const std::string& document,
                             int64_t& deleted);

// `json` indented two spaces a level, a member a line; every token as it was
// written (a string, a number), so nothing changes but the white space.
// Text that is not well formed comes back as it is.
std::string IndentJson(const std::string& json);

// `json` on one line, white space outside strings dropped, cut to `max`
// bytes (on a character boundary) with "…" - the list's preview.
std::string OneLineJson(const std::string& json, size_t max);

// ===== Export and import =====

enum class DocumentFileFormat {
    JsonLines,   // a document a line (.jsonl, .ndjson) - mongoexport's default
    JsonArray    // one JSON array of documents (.json) - mongoexport --jsonArray
};

// The format a file's name asks for: .json an array, any other a line each.
DocumentFileFormat DocumentFileFormatOf(const std::string& path);

// The documents the query's filter finds, in its sort, written to `path` as
// relaxed Extended JSON, read through a cursor a page at a time. The file is
// written beside its name and moved there when complete. `cancel` stops it
// between pages (nothing is left behind); `progress` hears the count after
// each page. Call it on a worker.
UltraDbResult ExportDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                              const std::string& path, DocumentFileFormat format, size_t& written,
                              const std::atomic<bool>* cancel = nullptr,
                              const std::function<void(size_t)>& progress = nullptr);

// The documents a file holds, each as its text: a JSON array of objects, or
// objects one after another (a line each, as mongoexport writes them). A
// UTF-8 byte order mark is skipped. False with `error` naming the document
// and its line when the file is neither.
bool SplitDocuments(const std::string& text, std::vector<std::string>& out, std::string& error);

struct DocumentImport {
    size_t inserted = 0;
    size_t duplicates = 0;   // left out: the collection already had their _id (or another unique key)
};

// `documents` inserted into `collection` in batches of up to 1,000 (and 4 MB
// of JSON), each one round trip (UltraDb_DocInsertBatch, not ordered). One
// whose _id - or another unique key - the collection already has is left
// out and counted, as mongoimport does; the first refused for any other
// reason - a validation rule, JSON that does not parse - ends the import
// with its batch: the batch's other documents are written, none after it,
// and the message names the document by its number. `cancel` stops it
// between batches; `progress` hears how many were done. Call it on a
// worker.
UltraDbResult ImportDocuments(const std::string& session, const std::string& collection,
                              const std::vector<std::string>& documents, DocumentImport& out,
                              const std::atomic<bool>* cancel = nullptr,
                              const std::function<void(size_t)>& progress = nullptr);

} // namespace UltraDBAdmin

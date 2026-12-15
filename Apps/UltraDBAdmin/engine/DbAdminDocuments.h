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
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraDatabase/UltraDatabase.h>

#include <cstdint>
#include <string>
#include <vector>

namespace UltraDBAdmin {

struct DocumentQuery {
    std::string filter;     // a JSON object; "" or "{}" for every document
    std::string sort;       // a JSON object such as {"name": 1}; "" for the store's order
    int64_t     pageSize = 50;
};

// "" when `text` is empty or a JSON object; else what is wrong with it,
// `what` ("The filter") starting the sentence.
std::string CheckJsonObject(const std::string& text, const char* what);

// Page `page` (from 0) of `collection` through `session`. Call it on a worker.
UltraDbResult FindDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                            size_t page, std::vector<std::string>& out);

// How many documents the query's filter finds.
UltraDbResult CountDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                             int64_t& count);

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

} // namespace UltraDBAdmin

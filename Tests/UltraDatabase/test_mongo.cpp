// Tests/UltraDatabase/test_mongo.cpp
// The document API and the MongoDB driver: binding values into JSON (no
// server), and against a live server (test_mssql.h) inserting, finding,
// counting, updating, upserting, deleting, aggregating, commands, indexes,
// cursors, the error codes a caller reacts to, a read-only connection,
// cancelling a running operation, the introspection and the server views.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_mssql.h"

#include <UltraDatabase/UltraDatabase.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {

const char* const kMongo = "mongo_test";

std::string Bind(const std::string& json, const UltraDbParams& params) {
    size_t next = 0;
    std::string out;
    UltraDbResult r = UltraDb_DocBindJson(json, params, next, out);
    return r.success ? out : "ERROR: " + r.message;
}

bool Has(const std::string& doc, const std::string& part) { return doc.find(part) != std::string::npos; }

} // namespace

// ===== BINDING (no server) =====

TEST(doc_bind_values_as_extended_json) {
    REQUIRE_EQ(Bind(R"({"a": ?, "b": ?, "c": ?, "d": ?})", { int64_t(42), 2.5, true, UltraDbValue::Null() }),
               std::string(R"({"a": {"$numberLong": "42"}, "b": {"$numberDouble": "2.5"}, "c": true, "d": null})"));
    REQUIRE_EQ(Bind(R"({"s": ?})", { "say \"hi\"\n\\ ok" }), std::string(R"({"s": "say \"hi\"\n\\ ok"})"));
    REQUIRE_EQ(Bind(R"({"b": ?})", { UltraDbValue::Blob({ 0xff, 0x00, 0x10 }) }),
               std::string(R"({"b": {"$binary": {"base64": "/wAQ", "subType": "00"}}})"));
    REQUIRE_EQ(Bind("[?]", { std::numeric_limits<double>::infinity() }),
               std::string(R"([{"$numberDouble": "Infinity"}])"));
}

TEST(doc_bind_leaves_strings_alone_and_counts) {
    // A ? inside a string is text; an escaped quote does not end the string.
    REQUIRE_EQ(Bind(R"({"q": "why? \"?\"", "v": ?})", { 1 }), std::string(R"({"q": "why? \"?\"", "v": {"$numberLong": "1"}})"));
    // A value cannot add fields of its own: it is a string, escaped.
    REQUIRE_EQ(Bind(R"({"name": ?})", { R"(x", "admin": true, "y": ")" }),
               std::string(R"({"name": "x\", \"admin\": true, \"y\": \""})"));
    // Too few values is an error.
    size_t next = 0;
    std::string out;
    REQUIRE(UltraDb_DocBindJson(R"({"a": ?, "b": ?})", { 1 }, next, out).code == UltraDbResultCode::InvalidArgument);
}

TEST(doc_calls_need_a_document_store) {
    // A SQLite connection has no documents.
    UltraDbConnectionConfig cfg;
    cfg.name = "doc_sqlite";
    cfg.driver = "sqlite";
    cfg.database = ":memory:";
    REQUIRE(UltraDb_RegisterConnection(cfg).success);
    std::string id;
    REQUIRE(UltraDb_DocInsert("doc_sqlite", "c", "{}", {}, &id).code == UltraDbResultCode::Unsupported);
    UltraDb_CloseConnection("doc_sqlite");
}

// ===== AGAINST A SERVER =====

TEST(mongo_insert_find_count) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_people").success);
    std::string id;
    UltraDbResult r = UltraDb_DocInsert(kMongo, "ut_people", R"({"name": ?, "age": ?, "tags": ["new"]})", { "Ada", 36 }, &id);
    if (!r) std::printf("         %s\n", r.message.c_str());
    REQUIRE(r.success);
    REQUIRE(Has(id, "$oid"));
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocInsertMany(kMongo, "ut_people", R"({"_id": ?, "name": ?, "age": ?})",
                                  { { 2, "Linus", 21 }, { 3, "Grüße", 50 } }, w).success);
    REQUIRE_EQ(w.modified, int64_t(2));
    REQUIRE_EQ(w.insertedIds.size(), (size_t)2);
    REQUIRE_EQ(w.insertedIds[0], std::string("2"));
    int64_t n = 0;
    REQUIRE(UltraDb_DocCount(kMongo, "ut_people", R"({"age": {"$gte": ?}})", { 30 }, n).success);
    REQUIRE_EQ(n, int64_t(2));
    std::vector<std::string> docs;
    UltraDbFindOptions options;
    options.projection = R"({"_id": 0, "name": 1})";
    options.sort = R"({"age": -1})";
    options.limit = 2;
    REQUIRE(UltraDb_DocFind(kMongo, "ut_people", "{}", {}, options, docs).success);
    REQUIRE_EQ(docs.size(), (size_t)2);
    REQUIRE_EQ(docs[0], std::string("{ \"name\" : \"Grüße\" }"));
    REQUIRE(Has(docs[1], "Ada"));
    // A duplicate _id is a constraint violation.
    r = UltraDb_DocInsert(kMongo, "ut_people", R"({"_id": 2})");
    REQUIRE(r.code == UltraDbResultCode::ConstraintViolation);
    REQUIRE_EQ(r.sqlState, std::string("11000"));
    // JSON that does not parse is refused before anything is sent.
    REQUIRE(UltraDb_DocFind(kMongo, "ut_people", "{name: ", {}, {}, docs).code == UltraDbResultCode::InvalidArgument);
}

TEST(mongo_update_upsert_delete) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_upd").success);
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocInsertMany(kMongo, "ut_upd", R"({"_id": ?, "n": ?})", { { 1, 1 }, { 2, 2 }, { 3, 3 } }, w).success);
    REQUIRE(UltraDb_DocUpdate(kMongo, "ut_upd", R"({"n": {"$gt": ?}})", R"({"$inc": {"n": ?}})", { 1, 10 },
                              UltraDbDocUpdate::Many, false, w).success);
    REQUIRE_EQ(w.matched, int64_t(2));
    REQUIRE_EQ(w.modified, int64_t(2));
    REQUIRE(UltraDb_DocUpdate(kMongo, "ut_upd", R"({"_id": ?})", R"({"n": ?, "replaced": true})", { 1, 100 },
                              UltraDbDocUpdate::Replace, false, w).success);
    REQUIRE_EQ(w.modified, int64_t(1));
    REQUIRE(UltraDb_DocUpdate(kMongo, "ut_upd", R"({"_id": ?})", R"({"$set": {"n": ?}})", { 9, 9 },
                              UltraDbDocUpdate::One, true, w).success);
    REQUIRE_EQ(w.matched, int64_t(0));
    REQUIRE_EQ(w.upsertedId, std::string("9"));
    std::vector<std::string> docs;
    REQUIRE(UltraDb_DocFind(kMongo, "ut_upd", R"({"_id": 1})", {}, {}, docs).success);
    REQUIRE(Has(docs[0], "\"replaced\" : true"));
    int64_t deleted = 0;
    REQUIRE(UltraDb_DocDelete(kMongo, "ut_upd", R"({"n": {"$gte": ?}})", { 10 }, false, deleted).success);
    REQUIRE_EQ(deleted, int64_t(1));
    REQUIRE(UltraDb_DocDelete(kMongo, "ut_upd", "{}", {}, true, deleted).success);
    REQUIRE_EQ(deleted, int64_t(3));
}

TEST(mongo_aggregate_command_and_indexes) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_agg").success);
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocInsertMany(kMongo, "ut_agg", R"({"k": ?, "v": ?})",
                                  { { "a", 1 }, { "a", 2 }, { "b", 5 } }, w).success);
    std::vector<std::string> out;
    REQUIRE(UltraDb_DocAggregate(kMongo, "ut_agg",
                                 R"([{"$match": {"v": {"$gte": ?}}}, {"$group": {"_id": "$k", "s": {"$sum": "$v"}}}, {"$sort": {"_id": 1}}])",
                                 { 1 }, out).success);
    REQUIRE_EQ(out.size(), (size_t)2);
    REQUIRE_EQ(out[0], std::string(R"({ "_id" : "a", "s" : 3 })"));
    std::string reply;
    REQUIRE(UltraDb_DocCommand(kMongo, R"({"distinct": "ut_agg", "key": "k"})", {}, reply).success);
    REQUIRE(Has(reply, R"("values" : [ "a", "b" ])"));
    std::string name;
    REQUIRE(UltraDb_DocCreateIndex(kMongo, "ut_agg", R"({"k": 1, "v": -1})", true, name).success);
    REQUIRE_EQ(name, std::string("k_1_v_-1"));
    UltraDbResult r = UltraDb_DocInsert(kMongo, "ut_agg", R"({"k": "a", "v": 1})");
    REQUIRE(r.code == UltraDbResultCode::ConstraintViolation);
    std::vector<std::string> collections;
    REQUIRE(UltraDb_DocListCollections(kMongo, collections).success);
    REQUIRE(std::find(collections.begin(), collections.end(), "ut_agg") != collections.end());
    // SQL is not MongoDB's.
    UltraDbResultSet rs;
    REQUIRE(UltraDb_Query(kMongo, "SELECT 1", {}, rs).code == UltraDbResultCode::Unsupported);
}

TEST(mongo_cursor_pages) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_many").success);
    std::vector<UltraDbParams> rows;
    for (int i = 0; i < 2500; ++i) rows.push_back({ i });
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocInsertMany(kMongo, "ut_many", R"({"i": ?})", rows, w).success);
    REQUIRE_EQ(w.modified, int64_t(2500));
    UltraDbResult error;
    UltraDbFindOptions options;
    options.sort = R"({"i": 1})";
    UltraDbHandle c = UltraDb_DocOpenCursor(kMongo, "ut_many", R"({"i": {"$gte": ?}})", { 500 }, options, &error);
    REQUIRE(c != UltraDbInvalidHandle);
    size_t total = 0;
    bool done = false;
    std::vector<std::string> page;
    while (!done) {
        REQUIRE(UltraDb_DocFetch(c, 700, page, done).success);
        total += page.size();
        REQUIRE(page.size() <= 700);
    }
    REQUIRE(UltraDb_DocCloseCursor(c).success);
    REQUIRE_EQ(total, (size_t)2000);
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_many").success);
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_many").success);   // gone already: not an error
}

TEST(mongo_read_only_connection) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_ro").success);
    REQUIRE(UltraDb_DocInsert(kMongo, "ut_ro", R"({"v": 1})").success);
    const char* ro = "mongo_test_ro";
    if (!ultradb_test::OpenMongoTestConnection(ro, true)) return;
    std::vector<std::string> docs;
    REQUIRE(UltraDb_DocFind(ro, "ut_ro", "{}", {}, {}, docs).success);
    REQUIRE_EQ(docs.size(), (size_t)1);
    REQUIRE(UltraDb_DocInsert(ro, "ut_ro", R"({"v": 2})").code == UltraDbResultCode::Misuse);
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocUpdate(ro, "ut_ro", "{}", R"({"$set": {"v": 3}})", {}, UltraDbDocUpdate::Many, false, w).code ==
            UltraDbResultCode::Misuse);
    int64_t deleted = 0;
    REQUIRE(UltraDb_DocDelete(ro, "ut_ro", "{}", {}, true, deleted).code == UltraDbResultCode::Misuse);
    REQUIRE(UltraDb_DocDropCollection(ro, "ut_ro").code == UltraDbResultCode::Misuse);
    std::vector<std::string> out;
    REQUIRE(UltraDb_DocAggregate(ro, "ut_ro", R"([{"$out": "ut_copy"}])", {}, out).code == UltraDbResultCode::Misuse);
    REQUIRE(UltraDb_DocAggregate(ro, "ut_ro", R"([{"$count": "n"}])", {}, out).success);
    std::string reply;
    REQUIRE(UltraDb_DocCommand(ro, R"({"drop": "ut_ro"})", {}, reply).code == UltraDbResultCode::Misuse);
    REQUIRE(UltraDb_DocCommand(ro, R"({"count": "ut_ro"})", {}, reply).success);
    UltraDb_CloseConnection(ro);
}

TEST(mongo_cancel_running_operation) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_slow").success);
    REQUIRE(UltraDb_DocInsert(kMongo, "ut_slow", R"({"v": 1})").success);
    std::atomic<bool> finished{false};
    UltraDbResult result;
    std::thread worker([&] {
        std::vector<std::string> docs;
        result = UltraDb_DocFind(kMongo, "ut_slow", R"({"$where": "sleep(20000) || true"})", {}, {}, docs);
        finished = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    const auto start = std::chrono::steady_clock::now();
    REQUIRE(UltraDb_CancelQuery(kMongo).success);
    worker.join();
    REQUIRE(finished);
    if (!result.success && result.message.find("$where") != std::string::npos) {
        std::printf("         [SKIP] server-side JavaScript is off on this server\n");
        return;
    }
    REQUIRE(result.code == UltraDbResultCode::Cancelled);
    REQUIRE(std::chrono::steady_clock::now() - start < std::chrono::seconds(10));
}

TEST(mongo_introspection_and_server_views) {
    if (!ultradb_test::OpenMongoTestConnection(kMongo)) return;
    REQUIRE(UltraDb_DocDropCollection(kMongo, "ut_shape").success);
    UltraDbDocumentWrite w;
    REQUIRE(UltraDb_DocInsertMany(kMongo, "ut_shape", R"({"name": ?, "n": ?})", { { "a", 1 }, { "b", 2.5 } }, w).success);
    REQUIRE(UltraDb_DocInsert(kMongo, "ut_shape", R"({"name": "c", "extra": true})").success);
    std::string reply;
    UltraDb_DocDropCollection(kMongo, "ut_shape_view");
    REQUIRE(UltraDb_DocCommand(kMongo, R"({"create": "ut_shape_view", "viewOn": "ut_shape", "pipeline": [{"$match": {"n": 1}}]})",
                               {}, reply).success);
    const std::string db = ultradb_test::ServerEnv("ULTRADB_TEST_MONGO_DB", "");
    std::vector<std::string> schemas;
    REQUIRE(UltraDb_ListSchemas(kMongo, schemas).success);
    REQUIRE(std::find(schemas.begin(), schemas.end(), db) != schemas.end());
    REQUIRE(std::find(schemas.begin(), schemas.end(), "admin") == schemas.end());
    std::vector<UltraDbObjectSummary> objects;
    REQUIRE(UltraDb_ListObjects(kMongo, db, objects).success);
    bool table = false, view = false;
    for (const auto& o : objects) {
        table = table || (o.name == "ut_shape" && o.kind == UltraDbObjectKind::Table);
        view = view || (o.name == "ut_shape_view" && o.kind == UltraDbObjectKind::View);
    }
    REQUIRE(table && view);
    UltraDbTableSchema t;
    REQUIRE(UltraDb_DescribeTable(kMongo, db, "ut_shape", t).success);
    REQUIRE_EQ(t.primaryKey.size(), (size_t)1);
    REQUIRE_EQ(t.approxRows, int64_t(3));
    REQUIRE(!t.indexes.empty() && t.indexes[0].primary);
    std::string fields;
    for (const auto& c : t.columns) fields += c.name + ":" + c.declaredType + (c.nullable ? "?" : "") + " ";
    REQUIRE_EQ(fields, std::string("_id:objectId name:string n:long | double? extra:bool? "));
    UltraDbTableSchema v;
    REQUIRE(UltraDb_DescribeTable(kMongo, db, "ut_shape_view", v).success);
    REQUIRE(v.kind == UltraDbObjectKind::View);
    REQUIRE(Has(v.viewDefinition, "ut_shape"));
    REQUIRE(UltraDb_DescribeTable(kMongo, db, "ut_nothing", v).code == UltraDbResultCode::NotFound);

    UltraDbResultSet rs;
    REQUIRE(UltraDb_ServerStatus(kMongo, rs).success);
    REQUIRE(!rs.Empty());
    REQUIRE(UltraDb_ServerSizes(kMongo, db, rs).success);
    REQUIRE(!rs.Empty());
    REQUIRE(UltraDb_ServerSettings(kMongo, "cursorTimeoutMillis", rs).success);
    REQUIRE_EQ(rs.Size(), (size_t)1);
    REQUIRE(UltraDb_ServerSessions(kMongo, rs).success);
    std::string sql;
    REQUIRE(UltraDb_StopSessionSql(kMongo, 12, false, sql).success);
    REQUIRE_EQ(sql, std::string("db.killOp(12)"));
    bool stopped = true;
    REQUIRE(UltraDb_StopSession(kMongo, 999999999, false, stopped).success);
    REQUIRE(!stopped);   // no such operation
    UltraDb_DocDropCollection(kMongo, "ut_shape_view");
}

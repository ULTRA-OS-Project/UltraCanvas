// Tests/UltraDatabase/test_relay.cpp
// The relay (UltraDatabaseRelay.h), with a transport of the test's own that
// hands each request straight to an UltraDbRelayServer in the same process:
//   - the wire format keeps every value's type (a double that is whole, NaN,
//     the largest integer, a blob, text with quotes and line breaks);
//   - a "relay" connection works as the engine behind it does - queries with
//     bound values, scripts, a transaction, cursors a page at a time,
//     introspection - and a SQLite file serves as that engine here;
//   - the server offers only its connections and only to tokens it knows:
//     an unknown token, a connection not granted, a read-only grant that
//     refuses to write, the lists each user is shown;
//   - its limits: too many rows at once, too many requests, too many
//     sessions; and the audit log, with who ran each statement;
//   - the statement time-out: a query, a script and a cursor's page that run
//     too long stopped, saying why, and the connection usable after;
//   - a sign-in of the program's own (SetSignIn): offered, and its tickets
//     known beside the tokens;
//   - on PostgreSQL, a query stopped through the relay while it runs;
//   - a document store behind the relay - a store of the test's own, so it
//     runs everywhere, and MongoDB where one is configured: every document
//     verb and cursor across the wire, a batch's refused documents with
//     their index, the relay's one database in the schemas, a read-only
//     grant that refuses every write, a SQL connection refusing the verbs.
// Version: 0.3.0 - a document store behind the relay (a store of the test's own; MongoDB)
// Version: 0.2.0 - the time-out, the program's own sign-in
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_pg.h"
#include "test_mssql.h"

#include <UltraDatabase/UltraDatabase.h>
#include <UltraDatabase/UltraDatabasePlugins.h>

#include "../../UltraCanvas/core/UltraDatabase/UltraDatabaseRelayJson.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <cstdlib>

namespace {

// A server in this process, and a transport that calls it.
struct InProcess {
    UltraDbRelayServer server;
    std::mutex m;
    std::vector<UltraDbRelayAuditEntry> audit;
};

InProcess* g_relay = nullptr;

class DirectTransport : public IUltraDbRelayTransport {
public:
    explicit DirectTransport(UltraDbRelayServer& server) : server_(server), session_(server.OpenSession("test")) {}
    ~DirectTransport() override { server_.CloseSession(session_); }
    UltraDbResult Call(int64_t id, const std::string& request, std::string& response) override {
        response = server_.Handle(session_, request);
        // Every answer begins with its request's id.
        if (UltraDb_RelayAnswerId(response) != id)
            return UltraDbResult::Error(UltraDbResultCode::Internal, "an answer for another request");
        return UltraDbResult::Ok();
    }

private:
    UltraDbRelayServer& server_;
    uint64_t session_;
};

void UseRelay(InProcess& relay) {
    g_relay = &relay;
    UltraDb_SetRelayConnector([](const std::string& url, UltraDbResult& error) -> std::unique_ptr<IUltraDbRelayTransport> {
        if (url != "inproc://relay" || !g_relay) {
            error = UltraDbResult::Error(UltraDbResultCode::ConnectionFailed, "no relay at " + url);
            return nullptr;
        }
        return std::make_unique<DirectTransport>(g_relay->server);
    });
}

std::string TempFile(const char* name) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::filesystem::remove(path);
    return path.string();
}

UltraDbConnectionConfig Through(const std::string& name, const std::string& offered, const std::string& token) {
    UltraDbConnectionConfig cfg;
    cfg.name = name;
    cfg.driver = "relay";
    cfg.host = "inproc://relay";
    cfg.database = offered;
    cfg.options["relay_token"] = token;
    UltraDb_CloseConnection(name);
    return cfg;
}

// "shop" (a SQLite file) offered to anna, who may write, and to ben, who
// may read; "other" offered to nobody.
void Offer(InProcess& relay, const std::string& file) {
    UltraDbConnectionConfig shop;
    shop.driver = "sqlite";
    shop.database = file;
    relay.server.AddConnection("shop", shop);
    UltraDbConnectionConfig other = shop;
    relay.server.AddConnection("other", other);
    UltraDbRelayUser anna;
    anna.name = "anna";
    anna.tokenSha256 = UltraDb_RelayTokenHash("anna-token");
    anna.access["shop"] = UltraDbRelayAccess::Write;
    relay.server.AddUser(anna);
    UltraDbRelayUser ben;
    ben.name = "ben";
    ben.tokenSha256 = UltraDb_RelayTokenHash("ben-token");
    ben.access["shop"] = UltraDbRelayAccess::Read;
    ben.access["other"] = UltraDbRelayAccess::Denied;
    relay.server.AddUser(ben);
    relay.server.SetAudit([&relay](const UltraDbRelayAuditEntry& entry) {
        std::lock_guard<std::mutex> lock(relay.m);
        relay.audit.push_back(entry);
    });
}

} // namespace

TEST(relay_wire_keeps_types) {
    using ultradb_relay::Json;
    const std::vector<UltraDbValue> values = {
        UltraDbValue(), UltraDbValue(true), UltraDbValue(std::numeric_limits<int64_t>::max()), UltraDbValue(2.0),
        UltraDbValue(0.1), UltraDbValue(std::nan("")), UltraDbValue(std::string("say \"hi\"\nthen \xC3\xA4")),
        UltraDbValue(std::vector<uint8_t>{ 0, 1, 254, 255 }),
    };
    Json list = ultradb_relay::FromParams(values);
    Json back;
    std::string error;
    REQUIRE(Json::Parse(list.Dump(), back, error));
    const UltraDbParams read = ultradb_relay::ToParams(&back);
    REQUIRE_EQ(read.size(), values.size());
    REQUIRE(read[0].IsNull());
    REQUIRE(read[1].Type() == UltraDbType::Boolean && read[1].AsBool());
    REQUIRE(read[2].Type() == UltraDbType::Int && read[2].AsInt64() == std::numeric_limits<int64_t>::max());
    REQUIRE(read[3].Type() == UltraDbType::Double && read[3].AsDouble() == 2.0);   // whole, still a double
    REQUIRE(read[4].AsDouble() == 0.1);
    REQUIRE(read[5].Type() == UltraDbType::Double && std::isnan(read[5].AsDouble()));
    REQUIRE_EQ(read[6].AsString(), values[6].AsString());
    REQUIRE(read[7].Type() == UltraDbType::Blob && read[7].AsBlob() == values[7].AsBlob());
    REQUIRE(!Json::Parse("{\"a\":", back, error));
    REQUIRE(Json::Parse("\"\\u00e4\\ud83d\\ude00\"", back, error) && back.text == "\xC3\xA4\xF0\x9F\x98\x80");
}

TEST(relay_runs_what_the_engine_runs) {
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-shop.db");
    Offer(relay, file);
    UseRelay(relay);

    const UltraDbConnectionConfig cfg = Through("via-relay", "shop", "anna-token");
    REQUIRE(UltraDb_RegisterConnection(cfg).success);
    REQUIRE(UltraDb_OpenConnection("via-relay").success);
    REQUIRE(UltraDb_Exec("via-relay", "CREATE TABLE items(id INTEGER PRIMARY KEY, name TEXT, price REAL, photo BLOB)").success);
    for (int i = 1; i <= 25; ++i)
        REQUIRE(UltraDb_Exec("via-relay", "INSERT INTO items(name, price, photo) VALUES (?, ?, ?)",
                             { UltraDbValue("item " + std::to_string(i)), UltraDbValue(i * 1.5),
                               UltraDbValue(std::vector<uint8_t>{ static_cast<uint8_t>(i), 0 }) })
                    .success);
    UltraDbResultSet rows;
    REQUIRE(UltraDb_Query("via-relay", "SELECT id, name, price, photo FROM items WHERE id = ?", { UltraDbValue(4) }, rows)
                .success);
    REQUIRE_EQ(rows.Size(), (size_t)1);
    REQUIRE_EQ(rows.Row(0)["name"].AsString(), std::string("item 4"));
    REQUIRE(rows.Row(0)["price"].AsDouble() == 6.0);
    REQUIRE(rows.Row(0)["photo"].AsBlob() == std::vector<uint8_t>({ 4, 0 }));

    // A script, statement by statement.
    std::vector<UltraDbStatementResult> statements;
    REQUIRE(UltraDb_ExecBatch("via-relay", "UPDATE items SET price = 0 WHERE id = 1; SELECT count(*) AS n FROM items",
                              statements).success);
    REQUIRE_EQ(statements.size(), (size_t)2);
    REQUIRE(statements[1].returnsRows && statements[1].rows.Row(0)["n"].AsInt64() == 25);

    // A transaction, rolled back.
    UltraDbResult error;
    const UltraDbHandle tx = UltraDb_Begin("via-relay", &error);
    REQUIRE(tx != UltraDbInvalidHandle);
    REQUIRE(UltraDb_ExecInTx(tx, "DELETE FROM items").success);
    REQUIRE(UltraDb_Rollback(tx).success);
    REQUIRE(UltraDb_Query("via-relay", "SELECT count(*) AS n FROM items", rows).success && rows.Row(0)["n"].AsInt64() == 25);

    // A cursor, a page at a time.
    const UltraDbHandle cursor = UltraDb_OpenCursor("via-relay", "SELECT id FROM items ORDER BY id", {}, &error);
    REQUIRE(cursor != UltraDbInvalidHandle);
    size_t read = 0;
    bool exhausted = false;
    while (!exhausted) {
        UltraDbResultSet page;
        REQUIRE(UltraDb_FetchRows(cursor, 10, page, exhausted).success);
        read += page.Size();
    }
    REQUIRE_EQ(read, (size_t)25);
    REQUIRE(UltraDb_CloseCursor(cursor).success);

    // Introspection.
    std::vector<std::string> schemas;
    REQUIRE(UltraDb_ListSchemas("via-relay", schemas).success && !schemas.empty());
    std::vector<UltraDbObjectSummary> objects;
    REQUIRE(UltraDb_ListObjects("via-relay", "main", objects).success && objects.size() == 1);
    UltraDbTableSchema table;
    REQUIRE(UltraDb_DescribeTable("via-relay", "main", "items", table).success);
    REQUIRE(table.columns.size() == 4 && table.primaryKey == std::vector<std::string>({ "id" }));
    std::string quoted;
    REQUIRE(UltraDb_QuoteIdentifier("via-relay", "a\"b", quoted).success && quoted == "\"a\"\"b\"");

    // A failure comes back as the engine said it.
    const UltraDbResult bad = UltraDb_Exec("via-relay", "SELECT nonsense FROM nowhere");
    REQUIRE(!bad.success && bad.message.find("nowhere") != std::string::npos);
    // SQLite has no server to administer, through a relay neither.
    REQUIRE(UltraDb_ServerStatus("via-relay", rows).code == UltraDbResultCode::Unsupported);

    // Every statement in the audit log, with its user.
    {
        std::lock_guard<std::mutex> lock(relay.m);
        bool created = false;
        for (const auto& entry : relay.audit)
            created = created || (entry.user == "anna" && entry.connection == "shop" &&
                                  entry.sql.find("CREATE TABLE items") != std::string::npos);
        REQUIRE(created);
    }
    UltraDb_CloseConnection("via-relay");
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_offers_only_what_it_grants) {
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-grants.db");
    Offer(relay, file);
    UseRelay(relay);

    std::vector<UltraDbRelayConnection> offered;
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "anna-token", offered).success);
    REQUIRE(offered.size() == 1 && offered[0].name == "shop" && offered[0].engine == "sqlite" && !offered[0].readOnly);
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "ben-token", offered).success);
    REQUIRE(offered.size() == 1 && offered[0].readOnly);
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "nobody", offered).code == UltraDbResultCode::CredentialsUnavailable);
    REQUIRE(UltraDb_RelayConnections("inproc://elsewhere", "anna-token", offered).code == UltraDbResultCode::ConnectionFailed);

    // anna makes the table; ben reads it and cannot write.
    REQUIRE(UltraDb_RegisterConnection(Through("relay-anna", "shop", "anna-token")).success);
    REQUIRE(UltraDb_Exec("relay-anna", "CREATE TABLE t(x INTEGER)").success);
    REQUIRE(UltraDb_RegisterConnection(Through("relay-ben", "shop", "ben-token")).success);
    UltraDbResultSet rows;
    REQUIRE(UltraDb_Query("relay-ben", "SELECT count(*) AS n FROM t", rows).success);
    REQUIRE(!UltraDb_Exec("relay-ben", "INSERT INTO t VALUES (1)").success);
    // A connection not granted is not there, as one that does not exist.
    REQUIRE(UltraDb_RegisterConnection(Through("relay-other", "other", "ben-token")).success);
    REQUIRE(UltraDb_OpenConnection("relay-other").code == UltraDbResultCode::ConnectionNotFound);
    REQUIRE(UltraDb_RegisterConnection(Through("relay-none", "nothing", "anna-token")).success);
    REQUIRE(UltraDb_OpenConnection("relay-none").code == UltraDbResultCode::ConnectionNotFound);

    // A request before the token, and one the server does not know.
    const uint64_t session = relay.server.OpenSession("raw");
    std::string answer = relay.server.Handle(session, "{\"id\":7,\"op\":\"open\",\"connection\":\"shop\"}");
    REQUIRE(answer.find("\"ok\":false") != std::string::npos && answer.find("CredentialsUnavailable") != std::string::npos);
    answer = relay.server.Handle(session, "not json");
    REQUIRE(answer.find("InvalidArgument") != std::string::npos);
    relay.server.CloseSession(session);
    for (const char* name : { "relay-anna", "relay-ben", "relay-other", "relay-none" }) UltraDb_CloseConnection(name);
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_keeps_its_limits) {
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-limits.db");
    Offer(relay, file);
    UltraDbRelayLimits limits;
    limits.rowsPerResult = 5;
    limits.rowsPerPage = 3;
    limits.requestsPerMinute = 40;
    limits.sessionsPerUser = 2;
    relay.server.SetLimits(limits);
    UseRelay(relay);

    REQUIRE(UltraDb_RegisterConnection(Through("relay-limits", "shop", "anna-token")).success);
    REQUIRE(UltraDb_Exec("relay-limits", "CREATE TABLE t(x INTEGER)").success);
    REQUIRE(UltraDb_Exec("relay-limits", "INSERT INTO t VALUES (1),(2),(3),(4),(5),(6),(7)").success);
    UltraDbResultSet rows;
    const UltraDbResult many = UltraDb_Query("relay-limits", "SELECT x FROM t", rows);
    REQUIRE(!many.success && many.message.find("cursor") != std::string::npos);   // 7 rows: more than 5
    UltraDbResult error;
    const UltraDbHandle cursor = UltraDb_OpenCursor("relay-limits", "SELECT x FROM t", {}, &error);
    REQUIRE(cursor != UltraDbInvalidHandle);
    bool exhausted = false;
    REQUIRE(UltraDb_FetchRows(cursor, 100, rows, exhausted).success && rows.Size() == 3);   // a page of 3 at most
    UltraDb_CloseCursor(cursor);

    // A third session for anna is one too many.
    std::vector<UltraDbRelayConnection> offered;
    REQUIRE(UltraDb_RegisterConnection(Through("relay-limits-2", "shop", "anna-token")).success);
    REQUIRE(UltraDb_OpenConnection("relay-limits-2").success);
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "anna-token", offered).code == UltraDbResultCode::Busy);

    // Requests past the minute's share are refused.
    UltraDbResult last;
    for (int i = 0; i < 60 && last.success; ++i) last = UltraDb_Exec("relay-limits", "SELECT 1");
    REQUIRE(last.code == UltraDbResultCode::Busy);
    UltraDb_CloseConnection("relay-limits");
    UltraDb_CloseConnection("relay-limits-2");
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_stops_what_runs_too_long) {
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-timeout.db");
    Offer(relay, file);
    UltraDbRelayLimits limits;
    limits.statementTimeoutSeconds = 1;
    relay.server.SetLimits(limits);
    UseRelay(relay);
    REQUIRE(UltraDb_RegisterConnection(Through("relay-slow", "shop", "anna-token")).success);
    // Counts for ever: only the time-out ends it.
    const std::string forever = "WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x + 1 FROM c) SELECT count(*) FROM c";
    UltraDbResultSet rows;
    auto start = std::chrono::steady_clock::now();
    const UltraDbResult query = UltraDb_Query("relay-slow", forever, rows);
    REQUIRE(!query.success && query.code == UltraDbResultCode::Cancelled);
    REQUIRE(query.message.find("1 s") != std::string::npos);
    REQUIRE(std::chrono::steady_clock::now() - start < std::chrono::seconds(10));
    // A script: the statement that ran too long says so.
    std::vector<UltraDbStatementResult> statements;
    const UltraDbResult script = UltraDb_ExecBatch("relay-slow", "SELECT 1; " + forever, statements);
    REQUIRE(!script.success && statements.size() == 2 && statements[0].result.success);
    REQUIRE(statements[1].result.code == UltraDbResultCode::Cancelled &&
            statements[1].result.message.find("1 s") != std::string::npos);
    // A cursor whose first page never comes.
    UltraDbResult error;
    const UltraDbHandle cursor = UltraDb_OpenCursor("relay-slow", forever, {}, &error);
    if (cursor != UltraDbInvalidHandle) {
        bool exhausted = false;
        const UltraDbResult page = UltraDb_FetchRows(cursor, 10, rows, exhausted);
        REQUIRE(!page.success && page.code == UltraDbResultCode::Cancelled);
        UltraDb_CloseCursor(cursor);
    } else {
        REQUIRE(error.code == UltraDbResultCode::Cancelled);
    }
    // What is quick still runs, on the same connection.
    REQUIRE(UltraDb_Query("relay-slow", "SELECT 42 AS n", rows).success && rows.Size() == 1);
    // Without a time-out nothing is stopped by the relay (a quick check only).
    limits.statementTimeoutSeconds = 0;
    relay.server.SetLimits(limits);
    REQUIRE(UltraDb_Query("relay-slow", "SELECT 1", rows).success);
    UltraDb_CloseConnection("relay-slow");
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_knows_its_own_sign_in) {
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-signin.db");
    Offer(relay, file);
    UseRelay(relay);
    std::string label = "?";
    REQUIRE(UltraDb_RelaySignInOffer("inproc://relay", label).success && label.empty());
    // The program's sign-in: a ticket it handed out stands for carla.
    relay.server.SetSignIn("Example SSO", [](const std::string& token, UltraDbRelayUser& user) {
        if (token != "ticket-for-carla") return false;
        user.name = "carla";
        user.access["shop"] = UltraDbRelayAccess::Read;
        return true;
    });
    REQUIRE(UltraDb_RelaySignInOffer("inproc://relay", label).success && label == "Example SSO");
    std::vector<UltraDbRelayConnection> offered;
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "ticket-for-carla", offered).success);
    REQUIRE(offered.size() == 1 && offered[0].name == "shop" && offered[0].readOnly);
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "ticket-for-nobody", offered).code ==
            UltraDbResultCode::CredentialsUnavailable);
    // The users' own tokens still count, and come first.
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "anna-token", offered).success && !offered[0].readOnly);
    // A user with no token of its own is not reached by an empty one.
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "", offered).code == UltraDbResultCode::CredentialsUnavailable);
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_cancels_on_postgres) {
    // The server's connection is the tests' PostgreSQL.
    if (!ultradb_test::OpenPgTestConnection("relay-pg-probe")) return;
    UltraDb_CloseConnection("relay-pg-probe");
    InProcess relay;
    UltraDbConnectionConfig pg;
    pg.driver = "postgresql";
    pg.database = ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_DB", "");
    pg.host = ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_HOST", "/var/run/postgresql");
    pg.port = std::atoi(ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_PORT", "5432"));
    pg.user = ultradb_test::PgEnv("ULTRAFIBU_TEST_PG_USER", "");
    pg.tls = UltraDbTls::Disable;
    relay.server.AddConnection("pg", pg);
    UltraDbRelayUser anna;
    anna.name = "anna";
    anna.tokenSha256 = UltraDb_RelayTokenHash("anna-token");
    anna.access["pg"] = UltraDbRelayAccess::Write;
    relay.server.AddUser(anna);
    UseRelay(relay);

    REQUIRE(UltraDb_RegisterConnection(Through("relay-pg", "pg", "anna-token")).success);
    UltraDbResultSet rows;
    REQUIRE(UltraDb_Query("relay-pg", "SELECT 41 + 1 AS n", rows).success && rows.Row(0)["n"].AsInt64() == 42);
    REQUIRE(UltraDb_ServerStatus("relay-pg", rows).success && rows.Size() >= 7);
    std::string quoted;
    REQUIRE(UltraDb_QuoteIdentifier("relay-pg", "Mixed", quoted).success && quoted == "\"Mixed\"");
    // A query that runs until it is stopped, stopped through the relay.
    std::atomic<bool> done{ false };
    UltraDbResult slept;
    const auto start = std::chrono::steady_clock::now();
    std::thread worker([&] {
        UltraDbResultSet out;
        slept = UltraDb_Query("relay-pg", "SELECT pg_sleep(20)", {}, out);
        done = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    REQUIRE(UltraDb_CancelQuery("relay-pg").success);
    worker.join();
    REQUIRE(done && !slept.success);
    REQUIRE(std::chrono::steady_clock::now() - start < std::chrono::seconds(10));
    UltraDb_CloseConnection("relay-pg");
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
}

namespace {

// A document store of the test's own, behind the relay: what it is sent, and
// a few documents to answer with. A document holding "refuse" is refused.
struct DocsSeen {
    std::mutex m;
    std::map<std::string, std::vector<std::string>> collections;
    std::string lastFilter, lastUpdate, lastPipeline, lastCommand, lastProjection;
    UltraDbDocUpdate lastMode = UltraDbDocUpdate::One;
    bool lastUpsert = false;
};
DocsSeen g_docs;

class TestDocCursor : public IUltraDbDocumentCursor {
public:
    explicit TestDocCursor(std::vector<std::string> documents) : documents_(std::move(documents)) {}
    UltraDbResult Fetch(size_t maxDocuments, std::vector<std::string>& out, bool& exhausted) override {
        out.clear();
        while (at_ < documents_.size() && out.size() < maxDocuments) out.push_back(documents_[at_++]);
        exhausted = at_ >= documents_.size();
        return UltraDbResult::Ok();
    }

private:
    std::vector<std::string> documents_;
    size_t at_ = 0;
};

class TestDocConnection : public IUltraDbConnection, public IUltraDbDocumentStore {
public:
    std::string DriverName() const override { return "testdocs"; }
    std::unique_ptr<IUltraDbStatement> Prepare(const std::string&, UltraDbResult& error) override {
        error = UltraDbResult::Error(UltraDbResultCode::Unsupported, "no SQL here", "testdocs");
        return nullptr;
    }
    UltraDbResult ExecuteDirect(const std::string&, const UltraDbParams&, UltraDbResultSet&) override {
        return UltraDbResult::Error(UltraDbResultCode::Unsupported, "no SQL here", "testdocs");
    }
    IUltraDbDocumentStore* Documents() override { return this; }
    UltraDbResult ListSchemas(std::vector<std::string>& out) override {
        out = { "admin", "shop", "secret" };
        return UltraDbResult::Ok();
    }
    UltraDbResult ListObjects(const std::string& schema, std::vector<UltraDbObjectSummary>& out) override {
        out.clear();
        std::lock_guard<std::mutex> lock(g_docs.m);
        for (const auto& [name, unused] : g_docs.collections) {
            UltraDbObjectSummary one;
            one.schema = schema;
            one.name = name;
            out.push_back(one);
        }
        return UltraDbResult::Ok();
    }

    UltraDbResult Insert(const std::string& collection, const std::vector<std::string>& documents,
                         UltraDbDocumentWrite& out) override {
        out = UltraDbDocumentWrite{};
        std::lock_guard<std::mutex> lock(g_docs.m);
        for (const std::string& d : documents) {
            if (d.find("refuse") != std::string::npos)
                return UltraDbResult::Error(UltraDbResultCode::ConstraintViolation, "refused: " + d, "testdocs");
            g_docs.collections[collection].push_back(d);
            out.insertedIds.push_back("{\"$oid\": \"" + std::to_string(g_docs.collections[collection].size()) + "\"}");
            ++out.modified;
        }
        return UltraDbResult::Ok();
    }
    UltraDbResult Find(const std::string& collection, const std::string& filter, const UltraDbFindOptions& options,
                       std::vector<std::string>& out) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastFilter = filter;
        g_docs.lastProjection = options.projection;
        out = g_docs.collections[collection];
        if (options.skip > 0) out.erase(out.begin(), out.begin() + std::min<size_t>(out.size(), options.skip));
        if (options.limit > 0 && out.size() > static_cast<size_t>(options.limit)) out.resize(options.limit);
        return UltraDbResult::Ok();
    }
    std::unique_ptr<IUltraDbDocumentCursor> OpenCursor(const std::string& collection, const std::string& filter,
                                                       const UltraDbFindOptions& options, UltraDbResult& error) override {
        std::vector<std::string> documents;
        error = Find(collection, filter, options, documents);
        return std::make_unique<TestDocCursor>(std::move(documents));
    }
    UltraDbResult Count(const std::string& collection, const std::string& filter, int64_t& count) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastFilter = filter;
        count = static_cast<int64_t>(g_docs.collections[collection].size());
        return UltraDbResult::Ok();
    }
    UltraDbResult Update(const std::string& collection, const std::string& filter, const std::string& update,
                         UltraDbDocUpdate mode, bool upsert, UltraDbDocumentWrite& out) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastFilter = filter;
        g_docs.lastUpdate = update;
        g_docs.lastMode = mode;
        g_docs.lastUpsert = upsert;
        out = UltraDbDocumentWrite{};
        out.matched = static_cast<int64_t>(g_docs.collections[collection].size());
        out.modified = 1;
        if (upsert) out.upsertedId = "{\"$oid\": \"up\"}";
        return UltraDbResult::Ok();
    }
    UltraDbResult Delete(const std::string& collection, const std::string& filter, bool many, int64_t& deleted) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastFilter = filter;
        auto& list = g_docs.collections[collection];
        deleted = many ? static_cast<int64_t>(list.size()) : (list.empty() ? 0 : 1);
        if (many) list.clear();
        else if (!list.empty()) list.erase(list.begin());
        return UltraDbResult::Ok();
    }
    UltraDbResult Aggregate(const std::string&, const std::string& pipeline, std::vector<std::string>& out) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastPipeline = pipeline;
        out = { "{\"total\": 3}" };
        return UltraDbResult::Ok();
    }
    UltraDbResult Command(const std::string& command, std::string& reply) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.lastCommand = command;
        reply = "{\"ok\": 1}";
        return UltraDbResult::Ok();
    }
    UltraDbResult ListCollections(std::vector<std::string>& out) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        out.clear();
        for (const auto& [name, unused] : g_docs.collections) out.push_back(name);
        return UltraDbResult::Ok();
    }
    UltraDbResult DropCollection(const std::string& collection) override {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.collections.erase(collection);
        return UltraDbResult::Ok();
    }
    UltraDbResult CreateIndex(const std::string&, const std::string& keys, bool unique, std::string& name) override {
        name = std::string(unique ? "unique:" : "") + keys;
        return UltraDbResult::Ok();
    }
};

class TestDocDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "relay test documents"; }
    std::vector<std::string> GetDriverIds() const override { return { "testdocs" }; }
    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig&, UltraDbResult& error) override {
        error = UltraDbResult::Ok();
        return std::make_unique<TestDocConnection>();
    }
};

} // namespace

TEST(relay_carries_document_calls) {
    static TestDocDriver driver;
    UltraDatabase_RegisterDriver(&driver);
    {
        std::lock_guard<std::mutex> lock(g_docs.m);
        g_docs.collections.clear();
    }
    InProcess relay;
    const std::string file = TempFile("ultradb-relay-docs.db");
    Offer(relay, file);                                   // "shop": SQLite, for the SQL connection's refusal
    UltraDbConnectionConfig docs;
    docs.driver = "testdocs";
    docs.database = "shop";
    relay.server.AddConnection("docs", docs);
    UltraDbRelayUser cara;
    cara.name = "cara";
    cara.tokenSha256 = UltraDb_RelayTokenHash("cara-token");
    cara.access["docs"] = UltraDbRelayAccess::Write;
    cara.access["shop"] = UltraDbRelayAccess::Write;
    relay.server.AddUser(cara);
    UseRelay(relay);

    REQUIRE(UltraDb_RegisterConnection(Through("relay-docs", "docs", "cara-token")).success);
    REQUIRE(UltraDb_OpenConnection("relay-docs").success);

    // Inserts: one, a template many times, a batch going on past one refused.
    std::string id;
    REQUIRE(UltraDb_DocInsert("relay-docs", "people", R"({"name": ?, "age": ?})", { "Ada \"the first\"", 36 }, &id).success);
    REQUIRE_EQ(id, std::string("{\"$oid\": \"1\"}"));
    UltraDbDocumentWrite written;
    REQUIRE(UltraDb_DocInsertMany("relay-docs", "people", R"({"name": ?})", { { "Lin" }, { "Bo" } }, written).success);
    REQUIRE(written.modified == 2 && written.insertedIds.size() == 2);
    UltraDbResult r = UltraDb_DocInsertBatch("relay-docs", "people",
                                             { R"({"n": 1})", R"({"refuse": true})", R"({"n": 3})" }, false, written);
    REQUIRE(!r.success && r.code == UltraDbResultCode::ConstraintViolation);
    REQUIRE(r.message.find("document 2") != std::string::npos);
    REQUIRE(written.modified == 2 && written.errors.size() == 1);
    REQUIRE(written.errors[0].index == 1 && written.errors[0].code == UltraDbResultCode::ConstraintViolation);
    REQUIRE(written.errors[0].message.find("refused") != std::string::npos);

    // Reads, the values bound on this side: the store sees them in place.
    int64_t n = 0;
    REQUIRE(UltraDb_DocCount("relay-docs", "people", R"({"age": {"$gte": ?}})", { 30 }, n).success && n == 5);
    REQUIRE(g_docs.lastFilter.find("$numberLong") != std::string::npos);
    UltraDbFindOptions options;
    options.projection = R"({"name": 1})";
    options.limit = 2;
    options.skip = 1;
    std::vector<std::string> found;
    REQUIRE(UltraDb_DocFind("relay-docs", "people", R"({"name": ?})", { "Lin" }, options, found).success);
    REQUIRE(found.size() == 2 && found[0] == R"({"name": "Lin"})");
    REQUIRE(g_docs.lastFilter == R"({"name": "Lin"})" && g_docs.lastProjection == R"({"name": 1})");
    REQUIRE(UltraDb_DocAggregate("relay-docs", "people", R"([{"$count": "total"}])", {}, found).success);
    REQUIRE(found.size() == 1 && g_docs.lastPipeline == R"([{"$count": "total"}])");
    std::string reply;
    REQUIRE(UltraDb_DocCommand("relay-docs", R"({"ping": ?})", { 1 }, reply).success && reply == "{\"ok\": 1}");

    // A cursor a page at a time.
    const UltraDbHandle cursor = UltraDb_DocOpenCursor("relay-docs", "people", "{}", {}, {});
    REQUIRE(cursor != UltraDbInvalidHandle);
    size_t read = 0;
    bool exhausted = false;
    for (int page = 0; !exhausted && page < 10; ++page) {
        REQUIRE(UltraDb_DocFetch(cursor, 2, found, exhausted).success);
        REQUIRE(found.size() <= 2);
        read += found.size();
    }
    REQUIRE(exhausted && read == 5);
    REQUIRE(UltraDb_DocCloseCursor(cursor).success);

    // Writes and the rest of the verbs.
    REQUIRE(UltraDb_DocUpdate("relay-docs", "people", R"({"name": ?})", R"({"$set": {"seen": ?}})", { "Bo", true },
                              UltraDbDocUpdate::Many, true, written).success);
    REQUIRE(g_docs.lastMode == UltraDbDocUpdate::Many && g_docs.lastUpsert);
    REQUIRE(g_docs.lastUpdate == R"({"$set": {"seen": true}})");
    REQUIRE(written.matched == 5 && written.upsertedId == "{\"$oid\": \"up\"}");
    int64_t deleted = 0;
    REQUIRE(UltraDb_DocDelete("relay-docs", "people", "{}", {}, false, deleted).success && deleted == 1);
    std::string index;
    REQUIRE(UltraDb_DocCreateIndex("relay-docs", "people", R"({"name": 1})", true, index).success);
    REQUIRE_EQ(index, std::string("unique:{\"name\": 1}"));
    std::vector<std::string> collections;
    REQUIRE(UltraDb_DocListCollections("relay-docs", collections).success && collections == std::vector<std::string>{ "people" });
    REQUIRE(UltraDb_DocDropCollection("relay-docs", "people").success);
    REQUIRE(UltraDb_DocListCollections("relay-docs", collections).success && collections.empty());

    // The relay offers its database, not the server: the schemas are that one.
    std::vector<std::string> schemas;
    REQUIRE(UltraDb_ListSchemas("relay-docs", schemas).success && schemas == std::vector<std::string>{ "shop" });
    std::vector<UltraDbObjectSummary> objects;
    REQUIRE(UltraDb_ListObjects("relay-docs", "shop", objects).success);
    REQUIRE(UltraDb_ListObjects("relay-docs", "secret", objects).code == UltraDbResultCode::NotFound);

    // SQL on the document store, the document verbs on a SQL connection.
    REQUIRE(!UltraDb_Exec("relay-docs", "SELECT 1").success);
    REQUIRE(UltraDb_RegisterConnection(Through("relay-sql", "shop", "cara-token")).success);
    REQUIRE(UltraDb_DocCount("relay-sql", "people", "{}", {}, n).code == UltraDbResultCode::Unsupported);
    const uint64_t session = relay.server.OpenSession("raw");
    REQUIRE(relay.server.Handle(session, R"({"id":1,"op":"hello","token":"cara-token"})").find("\"ok\":true") != std::string::npos);
    std::string answer = relay.server.Handle(session, R"({"id":2,"op":"open","connection":"shop"})");
    REQUIRE(answer.find("\"documents\"") == std::string::npos);
    answer = relay.server.Handle(session, R"({"id":3,"op":"doccount","c":1,"collection":"people"})");
    REQUIRE(answer.find("\"ok\":false") != std::string::npos && answer.find("Unsupported") != std::string::npos);
    answer = relay.server.Handle(session, R"({"id":4,"op":"open","connection":"docs"})");
    REQUIRE(answer.find("\"documents\":true") != std::string::npos);
    relay.server.CloseSession(session);

    // Every document call is in the audit log, with its user.
    {
        std::lock_guard<std::mutex> lock(relay.m);
        bool sawFind = false;
        for (const auto& entry : relay.audit)
            if (entry.user == "cara" && entry.connection == "docs" && entry.sql.find("db.people.find(") == 0) sawFind = true;
        REQUIRE(sawFind);
    }
    for (const char* name : { "relay-docs", "relay-sql" }) UltraDb_CloseConnection(name);
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
    std::filesystem::remove(file);
}

TEST(relay_on_mongodb) {
    if (!ultradb_test::OpenMongoTestConnection("relay-mongo-probe")) return;
    UltraDb_CloseConnection("relay-mongo-probe");
    InProcess relay;
    UltraDbConnectionConfig mongo = ultradb_test::MongoTestConfig("");
    relay.server.AddConnection("crm", mongo);
    UltraDbRelayUser anna;
    anna.name = "anna";
    anna.tokenSha256 = UltraDb_RelayTokenHash("anna-token");
    anna.access["crm"] = UltraDbRelayAccess::Write;
    relay.server.AddUser(anna);
    UltraDbRelayUser ben;
    ben.name = "ben";
    ben.tokenSha256 = UltraDb_RelayTokenHash("ben-token");
    ben.access["crm"] = UltraDbRelayAccess::Read;
    relay.server.AddUser(ben);
    UseRelay(relay);

    std::vector<UltraDbRelayConnection> offered;
    REQUIRE(UltraDb_RelayConnections("inproc://relay", "anna-token", offered).success);
    REQUIRE(offered.size() == 1 && offered[0].engine == "mongodb");

    REQUIRE(UltraDb_RegisterConnection(Through("relay-mongo", "crm", "anna-token")).success);
    REQUIRE(UltraDb_DocDropCollection("relay-mongo", "ut_relay").success);
    std::string id;
    REQUIRE(UltraDb_DocInsert("relay-mongo", "ut_relay", R"({"name": ?, "age": ?})", { "Ada", 36 }, &id).success);
    REQUIRE(id.find("$oid") != std::string::npos);
    UltraDbDocumentWrite written;
    UltraDbResult r = UltraDb_DocInsertBatch("relay-mongo", "ut_relay",
                                             { R"({"_id": 1, "name": "Lin"})", R"({"_id": 1, "name": "again"})",
                                               R"({"_id": 2, "name": "Bo", "age": 51})" }, false, written);
    REQUIRE(!r.success && written.modified == 2 && written.errors.size() == 1);
    REQUIRE(written.errors[0].index == 1 && written.errors[0].duplicateKey);
    int64_t n = 0;
    REQUIRE(UltraDb_DocCount("relay-mongo", "ut_relay", R"({"age": {"$gte": ?}})", { 40 }, n).success && n == 1);
    UltraDbFindOptions options;
    options.sort = R"({"name": 1})";
    std::vector<std::string> docs;
    REQUIRE(UltraDb_DocFind("relay-mongo", "ut_relay", "{}", {}, options, docs).success && docs.size() == 3);
    REQUIRE(docs[0].find("\"Ada\"") != std::string::npos);
    REQUIRE(UltraDb_DocUpdate("relay-mongo", "ut_relay", R"({"_id": ?})", R"({"$set": {"age": ?}})", { 1, 29 },
                              UltraDbDocUpdate::One, false, written).success);
    REQUIRE(written.matched == 1 && written.modified == 1);
    const UltraDbHandle cursor = UltraDb_DocOpenCursor("relay-mongo", "ut_relay", "{}", {}, {});
    REQUIRE(cursor != UltraDbInvalidHandle);
    bool exhausted = false;
    size_t read = 0;
    for (int page = 0; !exhausted && page < 10; ++page) {
        REQUIRE(UltraDb_DocFetch(cursor, 2, docs, exhausted).success);
        read += docs.size();
    }
    REQUIRE(exhausted && read == 3);
    UltraDb_DocCloseCursor(cursor);
    std::vector<std::string> schemas;
    REQUIRE(UltraDb_ListSchemas("relay-mongo", schemas).success && schemas == std::vector<std::string>{ mongo.database });
    std::vector<UltraDbObjectSummary> objects;
    REQUIRE(UltraDb_ListObjects("relay-mongo", mongo.database, objects).success);
    bool listed = false;
    for (const auto& o : objects) listed = listed || o.name == "ut_relay";
    REQUIRE(listed);
    REQUIRE(UltraDb_ListObjects("relay-mongo", "admin", objects).code == UltraDbResultCode::NotFound);

    // ben reads, and every write is refused before it is sent.
    REQUIRE(UltraDb_RegisterConnection(Through("relay-mongo-ben", "crm", "ben-token")).success);
    REQUIRE(UltraDb_DocCount("relay-mongo-ben", "ut_relay", "{}", {}, n).success && n == 3);
    REQUIRE(!UltraDb_DocInsert("relay-mongo-ben", "ut_relay", R"({"x": 1})").success);
    int64_t deleted = 0;
    REQUIRE(!UltraDb_DocDelete("relay-mongo-ben", "ut_relay", "{}", {}, true, deleted).success);
    REQUIRE(!UltraDb_DocDropCollection("relay-mongo-ben", "ut_relay").success);
    REQUIRE(UltraDb_DocCount("relay-mongo", "ut_relay", "{}", {}, n).success && n == 3);

    REQUIRE(UltraDb_DocDelete("relay-mongo", "ut_relay", "{}", {}, true, deleted).success && deleted == 3);
    REQUIRE(UltraDb_DocDropCollection("relay-mongo", "ut_relay").success);
    for (const char* name : { "relay-mongo", "relay-mongo-ben" }) UltraDb_CloseConnection(name);
    UltraDb_SetRelayConnector(nullptr);
    g_relay = nullptr;
}

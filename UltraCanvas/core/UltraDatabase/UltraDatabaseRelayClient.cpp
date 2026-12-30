// core/UltraDatabase/UltraDatabaseRelayClient.cpp
// The "relay" driver (UltraDatabaseRelay.h): every call of a connection sent
// to the relay through the application's transport, and its answer read
// back into the module's types. A connection is one "open" on the relay; its
// cursors and statements go through the same transport. A connection the
// relay opens on a document store (MongoDB) is one here too: Documents()
// sends each verb across, already bound.
// Version: 0.3.1 - no row locks through a relay on DuckDB, which has none
// Version: 0.3.0 - a document store behind the relay: the document verbs and cursors
// Version: 0.2.0 - what sign-in the relay offers (UltraDb_RelaySignInOffer)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabase/UltraDatabaseRelay.h"

#include "UltraDatabase/UltraDatabasePlugins.h"
#include "UltraDatabaseInternal.h"
#include "UltraDatabaseRelayJson.h"

#include <algorithm>
#include <atomic>
#include <mutex>

using ultradb_relay::Json;

namespace {

std::mutex& ConnectorMutex() { static std::mutex m; return m; }
UltraDbRelayConnector& Connector() { static UltraDbRelayConnector c; return c; }

UltraDbResult Failed(UltraDbResultCode code, const std::string& message) {
    return UltraDbResult::Error(code, message, "relay");
}

// One transport, shared by a connection and its cursors.
class Link {
public:
    explicit Link(std::unique_ptr<IUltraDbRelayTransport> transport) : transport_(std::move(transport)) {}

    // Sends `request` (its "id" set here) and returns the answer; `error` is
    // set when the relay could not be reached or refused the request.
    bool Call(Json request, Json& answer, UltraDbResult& error) {
        const int64_t id = next_++;
        request.Set("id", Json::Int(id));
        std::string text;
        UltraDbResult sent = transport_->Call(id, request.Dump(), text);
        if (!sent) {
            error = sent;
            return false;
        }
        std::string parseError;
        if (!Json::Parse(text, answer, parseError) || answer.type != Json::Type::Object) {
            error = Failed(UltraDbResultCode::Internal, "the relay's answer cannot be read: " + parseError);
            return false;
        }
        if (!answer.Flag("ok")) {
            error = ultradb_relay::ToResult(answer.Get("result"));
            if (error.success) error = Failed(UltraDbResultCode::Internal, "the relay refused the request");
            return false;
        }
        error = UltraDbResult::Ok();
        return true;
    }

private:
    std::unique_ptr<IUltraDbRelayTransport> transport_;
    std::atomic<int64_t> next_{ 1 };
};

class RelayCursor : public IUltraDbCursor {
public:
    RelayCursor(std::shared_ptr<Link> link, int64_t cursor) : link_(std::move(link)), cursor_(cursor) {}
    ~RelayCursor() override {
        Json request = Json::Object();
        request.Set("op", Json::String("uncursor"));
        request.Set("cursor", Json::Int(cursor_));
        Json answer;
        UltraDbResult ignored;
        link_->Call(std::move(request), answer, ignored);
    }
    UltraDbResult Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) override {
        Json request = Json::Object();
        request.Set("op", Json::String("fetch"));
        request.Set("cursor", Json::Int(cursor_));
        request.Set("max", Json::Int(static_cast<int64_t>(maxRows)));
        Json answer;
        UltraDbResult error;
        out.Clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        ultradb_relay::ToResultSet(answer.Get("rows"), out);
        exhausted = answer.Flag("exhausted");
        return UltraDbResult::Ok();
    }

private:
    std::shared_ptr<Link> link_;
    int64_t cursor_;
};

// A document store's cursor on the relay.
class RelayDocumentCursor : public IUltraDbDocumentCursor {
public:
    RelayDocumentCursor(std::shared_ptr<Link> link, int64_t cursor) : link_(std::move(link)), cursor_(cursor) {}
    ~RelayDocumentCursor() override {
        Json request = Json::Object();
        request.Set("op", Json::String("docuncursor"));
        request.Set("cursor", Json::Int(cursor_));
        Json answer;
        UltraDbResult ignored;
        link_->Call(std::move(request), answer, ignored);
    }
    UltraDbResult Fetch(size_t maxDocuments, std::vector<std::string>& out, bool& exhausted) override {
        Json request = Json::Object();
        request.Set("op", Json::String("docfetch"));
        request.Set("cursor", Json::Int(cursor_));
        request.Set("max", Json::Int(static_cast<int64_t>(maxDocuments)));
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        out = ultradb_relay::ToStrings(answer.Get("documents"));
        exhausted = answer.Flag("exhausted");
        return UltraDbResult::Ok();
    }

private:
    std::shared_ptr<Link> link_;
    int64_t cursor_;
};

Json FromFindOptions(const UltraDbFindOptions& options) {
    Json out = Json::Object();
    out.Set("projection", Json::String(options.projection));
    out.Set("sort", Json::String(options.sort));
    out.Set("limit", Json::Int(options.limit));
    out.Set("skip", Json::Int(options.skip));
    return out;
}

void ToWrite(const Json* json, UltraDbDocumentWrite& out) {
    out = UltraDbDocumentWrite{};
    if (json == nullptr) return;
    out.matched = json->Num("matched");
    out.modified = json->Num("modified");
    out.insertedIds = ultradb_relay::ToStrings(json->Get("insertedIds"));
    out.upsertedId = json->Str("upsertedId");
    if (const Json* errors = json->Get("errors"))
        for (const Json& one : errors->items) {
            UltraDbDocumentError e;
            e.index = static_cast<size_t>(std::max<int64_t>(0, one.Num("index")));
            e.code = ultradb_relay::CodeFromName(one.Str("code"));
            e.duplicateKey = one.Flag("duplicateKey");
            e.serverCode = one.Str("serverCode");
            e.message = one.Str("message");
            out.errors.push_back(std::move(e));
        }
}

class RelayConnection;

// A statement the relay compiles each time it runs: there is no handle to
// keep across the wire.
class RelayStatement : public IUltraDbStatement {
public:
    RelayStatement(RelayConnection& connection, std::string sql) : connection_(connection), sql_(std::move(sql)) {}
    UltraDbResult Execute(const UltraDbParams& params, UltraDbResultSet& out) override;

private:
    RelayConnection& connection_;
    std::string sql_;
};

class RelayConnection : public IUltraDbConnection, public IUltraDbDocumentStore {
public:
    RelayConnection(std::shared_ptr<Link> link, int64_t handle, std::string engine, bool documents)
        : link_(std::move(link)), handle_(handle), engine_(std::move(engine)), documents_(documents) {}
    ~RelayConnection() override {
        Json answer;
        UltraDbResult ignored;
        link_->Call(Request("close"), answer, ignored);
    }

    std::string DriverName() const override { return "relay"; }

    IUltraDbDocumentStore* Documents() override { return documents_ ? this : nullptr; }

    // ----- the document verbs -----
    UltraDbResult Insert(const std::string& collection, const std::vector<std::string>& documents,
                         UltraDbDocumentWrite& out) override {
        return Write(collection, documents, false, true, out);
    }
    UltraDbResult InsertBatch(const std::string& collection, const std::vector<std::string>& documents, bool ordered,
                              UltraDbDocumentWrite& out) override {
        return Write(collection, documents, true, ordered, out);
    }
    UltraDbResult Find(const std::string& collection, const std::string& filter, const UltraDbFindOptions& options,
                       std::vector<std::string>& out) override {
        Json request = DocRequest("docfind", collection);
        request.Set("filter", Json::String(filter));
        request.Set("options", FromFindOptions(options));
        return ReadDocuments(std::move(request), out);
    }
    std::unique_ptr<IUltraDbDocumentCursor> OpenCursor(const std::string& collection, const std::string& filter,
                                                       const UltraDbFindOptions& options, UltraDbResult& error) override {
        Json request = DocRequest("doccursor", collection);
        request.Set("filter", Json::String(filter));
        request.Set("options", FromFindOptions(options));
        Json answer;
        if (!link_->Call(std::move(request), answer, error)) return nullptr;
        return std::make_unique<RelayDocumentCursor>(link_, answer.Num("cursor"));
    }
    UltraDbResult Count(const std::string& collection, const std::string& filter, int64_t& count) override {
        Json request = DocRequest("doccount", collection);
        request.Set("filter", Json::String(filter));
        Json answer;
        UltraDbResult error;
        count = 0;
        if (!link_->Call(std::move(request), answer, error)) return error;
        count = answer.Num("count");
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult Update(const std::string& collection, const std::string& filter, const std::string& update,
                         UltraDbDocUpdate mode, bool upsert, UltraDbDocumentWrite& out) override {
        Json request = DocRequest("docupdate", collection);
        request.Set("filter", Json::String(filter));
        request.Set("update", Json::String(update));
        request.Set("mode", Json::String(mode == UltraDbDocUpdate::Many      ? "many"
                                         : mode == UltraDbDocUpdate::Replace ? "replace"
                                                                             : "one"));
        request.Set("upsert", Json::Truth(upsert));
        Json answer;
        UltraDbResult error;
        out = UltraDbDocumentWrite{};
        if (!link_->Call(std::move(request), answer, error)) return error;
        ToWrite(answer.Get("write"), out);
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult Delete(const std::string& collection, const std::string& filter, bool many, int64_t& deleted) override {
        Json request = DocRequest("docdelete", collection);
        request.Set("filter", Json::String(filter));
        request.Set("many", Json::Truth(many));
        Json answer;
        UltraDbResult error;
        deleted = 0;
        if (!link_->Call(std::move(request), answer, error)) return error;
        deleted = answer.Num("deleted");
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult Aggregate(const std::string& collection, const std::string& pipeline,
                            std::vector<std::string>& out) override {
        Json request = DocRequest("docaggregate", collection);
        request.Set("pipeline", Json::String(pipeline));
        return ReadDocuments(std::move(request), out);
    }
    UltraDbResult Command(const std::string& command, std::string& reply) override {
        Json request = DocRequest("doccommand", std::string());
        request.Set("command", Json::String(command));
        Json answer;
        UltraDbResult error;
        reply.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        reply = answer.Str("reply");
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult ListCollections(std::vector<std::string>& out) override {
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(DocRequest("doccollections", std::string()), answer, error)) return error;
        out = ultradb_relay::ToStrings(answer.Get("collections"));
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult DropCollection(const std::string& collection) override {
        Json answer;
        UltraDbResult error;
        if (!link_->Call(DocRequest("docdrop", collection), answer, error)) return error;
        return ultradb_relay::ToResult(answer.Get("result"));
    }
    UltraDbResult CreateIndex(const std::string& collection, const std::string& keys, bool unique,
                              std::string& name) override {
        Json request = DocRequest("docindex", collection);
        request.Set("keys", Json::String(keys));
        request.Set("unique", Json::Truth(unique));
        Json answer;
        UltraDbResult error;
        name.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        name = answer.Str("name");
        return ultradb_relay::ToResult(answer.Get("result"));
    }

    std::unique_ptr<IUltraDbStatement> Prepare(const std::string& sql, UltraDbResult& error) override {
        error = UltraDbResult::Ok();
        return std::make_unique<RelayStatement>(*this, sql);
    }

    UltraDbResult ExecuteDirect(const std::string& sql, const UltraDbParams& params, UltraDbResultSet& out) override {
        Json request = Request("exec");
        request.Set("sql", Json::String(sql));
        request.Set("params", ultradb_relay::FromParams(params));
        Json answer;
        UltraDbResult error;
        out.Clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        const UltraDbResult r = ultradb_relay::ToResult(answer.Get("result"));
        if (r) ultradb_relay::ToResultSet(answer.Get("rows"), out);
        return r;
    }

    // As the engine behind the relay starts and locks.
    std::string BeginTransactionSql() const override {
        return engine_ == "sqlite" ? "BEGIN IMMEDIATE" : engine_ == "mysql" ? "START TRANSACTION" : "BEGIN";
    }
    std::string RowLockSuffix() const override {
        return engine_ == "sqlite" || engine_ == "duckdb" ? std::string() : " FOR UPDATE";
    }
    std::string QuoteIdentifier(const std::string& name) const override {
        if (engine_ != "mysql") return IUltraDbConnection::QuoteIdentifier(name);
        std::string out = "`";
        for (char c : name) {
            if (c == '`') out += '`';
            out += c;
        }
        return out + "`";
    }

    UltraDbResult ExecuteBatch(const std::string& sql, std::vector<UltraDbStatementResult>& out) override {
        Json request = Request("batch");
        request.Set("sql", Json::String(sql));
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        ultradb_relay::ToStatements(answer.Get("statements"), out);
        return ultradb_relay::ToResult(answer.Get("result"));
    }

    UltraDbResult Cancel() override {
        Json answer;
        UltraDbResult error;
        link_->Call(Request("cancel"), answer, error);
        return error;
    }

    std::unique_ptr<IUltraDbCursor> OpenCursor(const std::string& sql, const UltraDbParams& params,
                                               UltraDbResult& error) override {
        Json request = Request("cursor");
        request.Set("sql", Json::String(sql));
        request.Set("params", ultradb_relay::FromParams(params));
        Json answer;
        if (!link_->Call(std::move(request), answer, error)) return nullptr;
        return std::make_unique<RelayCursor>(link_, answer.Num("cursor"));
    }

    UltraDbResult ListSchemas(std::vector<std::string>& out) override {
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(Request("schemas"), answer, error)) return error;
        out = ultradb_relay::ToStrings(answer.Get("schemas"));
        return UltraDbResult::Ok();
    }
    UltraDbResult ListObjects(const std::string& schema, std::vector<UltraDbObjectSummary>& out) override {
        Json request = Request("objects");
        request.Set("schema", Json::String(schema));
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        ultradb_relay::ToObjects(answer.Get("objects"), out);
        return UltraDbResult::Ok();
    }
    UltraDbResult DescribeTable(const std::string& schema, const std::string& table, UltraDbTableSchema& out) override {
        Json request = Request("describe");
        request.Set("schema", Json::String(schema));
        request.Set("table", Json::String(table));
        Json answer;
        UltraDbResult error;
        out = UltraDbTableSchema();
        if (!link_->Call(std::move(request), answer, error)) return error;
        ultradb_relay::ToTable(answer.Get("table"), out);
        return UltraDbResult::Ok();
    }

    UltraDbResult ServerSessions(UltraDbResultSet& out) override { return Server("sessions", "", "", out); }
    UltraDbResult ServerSettings(const std::string& filter, UltraDbResultSet& out) override {
        return Server("settings", filter, "", out);
    }
    UltraDbResult ServerSizes(const std::string& schema, UltraDbResultSet& out) override {
        return Server("sizes", "", schema, out);
    }
    UltraDbResult ServerStatus(UltraDbResultSet& out) override { return Server("status", "", "", out); }
    UltraDbResult StopSessionSql(int64_t id, bool endSession, std::string& sql) override {
        Json request = Request("stopsql");
        request.Set("target", Json::Int(id));
        request.Set("end", Json::Truth(endSession));
        Json answer;
        UltraDbResult error;
        sql.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        sql = answer.Str("sql");
        return UltraDbResult::Ok();
    }
    UltraDbResult StopSession(int64_t id, bool endSession, bool& stopped) override {
        Json request = Request("stop");
        request.Set("target", Json::Int(id));
        request.Set("end", Json::Truth(endSession));
        Json answer;
        UltraDbResult error;
        stopped = false;
        if (!link_->Call(std::move(request), answer, error)) return error;
        stopped = answer.Flag("stopped");
        return UltraDbResult::Ok();
    }

private:
    Json Request(const char* op) const {
        Json request = Json::Object();
        request.Set("op", Json::String(op));
        request.Set("c", Json::Int(handle_));
        return request;
    }

    Json DocRequest(const char* op, const std::string& collection) const {
        Json request = Request(op);
        if (!collection.empty()) request.Set("collection", Json::String(collection));
        return request;
    }

    // A read that answers documents.
    UltraDbResult ReadDocuments(Json request, std::vector<std::string>& out) {
        Json answer;
        UltraDbResult error;
        out.clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        const UltraDbResult r = ultradb_relay::ToResult(answer.Get("result"));
        if (r) out = ultradb_relay::ToStrings(answer.Get("documents"));
        return r;
    }

    UltraDbResult Write(const std::string& collection, const std::vector<std::string>& documents, bool batch,
                        bool ordered, UltraDbDocumentWrite& out) {
        Json request = DocRequest("docinsert", collection);
        request.Set("documents", ultradb_relay::FromStrings(documents));
        request.Set("batch", Json::Truth(batch));
        request.Set("ordered", Json::Truth(ordered));
        Json answer;
        UltraDbResult error;
        out = UltraDbDocumentWrite{};
        if (!link_->Call(std::move(request), answer, error)) return error;
        ToWrite(answer.Get("write"), out);
        UltraDbResult r = ultradb_relay::ToResult(answer.Get("result"));
        if (batch) r.affectedRows = out.modified;
        return r;
    }

    UltraDbResult Server(const char* view, const std::string& filter, const std::string& schema, UltraDbResultSet& out) {
        Json request = Request("server");
        request.Set("view", Json::String(view));
        request.Set("filter", Json::String(filter));
        request.Set("schema", Json::String(schema));
        Json answer;
        UltraDbResult error;
        out.Clear();
        if (!link_->Call(std::move(request), answer, error)) return error;
        ultradb_relay::ToResultSet(answer.Get("rows"), out);
        return UltraDbResult::Ok();
    }

    std::shared_ptr<Link> link_;
    int64_t handle_;
    std::string engine_;
    bool documents_;
};

UltraDbResult RelayStatement::Execute(const UltraDbParams& params, UltraDbResultSet& out) {
    return connection_.ExecuteDirect(sql_, params, out);
}

// A link to the relay at `url`, not yet greeted.
std::shared_ptr<Link> Reach(const std::string& url, UltraDbResult& error) {
    UltraDbRelayConnector connector;
    {
        std::lock_guard<std::mutex> lock(ConnectorMutex());
        connector = Connector();
    }
    if (!connector) {
        error = Failed(UltraDbResultCode::Unsupported,
                       "no relay transport in this application (UltraDb_SetRelayConnector)");
        return nullptr;
    }
    if (url.empty()) {
        error = Failed(UltraDbResultCode::InvalidArgument, "a relay connection names its relay in `host`");
        return nullptr;
    }
    std::unique_ptr<IUltraDbRelayTransport> transport = connector(url, error);
    if (!transport) {
        if (error.success) error = Failed(UltraDbResultCode::ConnectionFailed, "the relay at " + url + " is not reached");
        return nullptr;
    }
    return std::make_shared<Link>(std::move(transport));
}

// The relay at `url`, greeted with `token`: the link and the greeting's answer.
std::shared_ptr<Link> Greet(const std::string& url, const std::string& token, Json& answer, UltraDbResult& error) {
    std::shared_ptr<Link> link = Reach(url, error);
    if (!link) return nullptr;
    Json hello = Json::Object();
    hello.Set("op", Json::String("hello"));
    hello.Set("token", Json::String(token));
    if (!link->Call(std::move(hello), answer, error)) return nullptr;
    return link;
}

class RelayDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "UltraDatabase relay"; }
    std::vector<std::string> GetDriverIds() const override { return { "relay" }; }

    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig& config, UltraDbResult& error) override {
        const auto token = config.options.find("relay_token");
        Json answer;
        std::shared_ptr<Link> link =
            Greet(config.host, token == config.options.end() ? std::string() : token->second, answer, error);
        if (!link) return nullptr;
        Json open = Json::Object();
        open.Set("op", Json::String("open"));
        open.Set("connection", Json::String(config.database));
        if (!link->Call(std::move(open), answer, error)) return nullptr;
        return std::make_unique<RelayConnection>(link, answer.Num("c"), answer.Str("engine"), answer.Flag("documents"));
    }
};

} // namespace

namespace ultradb_internal {

IUltraDbDriverPlugin* BuiltinRelayDriver() {
    static RelayDriver driver;
    static std::once_flag once;
    std::call_once(once, [] { UltraDatabase_RegisterDriver(&driver); });
    return &driver;
}

} // namespace ultradb_internal

int64_t UltraDb_RelayAnswerId(const std::string& answer) {
    static const std::string prefix = "{\"id\":";
    if (answer.compare(0, prefix.size(), prefix) != 0) return -1;
    int64_t id = 0;
    size_t i = prefix.size();
    const bool negative = i < answer.size() && answer[i] == '-';
    if (negative) ++i;
    const size_t digits = i;
    while (i < answer.size() && answer[i] >= '0' && answer[i] <= '9') id = id * 10 + (answer[i++] - '0');
    return i == digits ? -1 : negative ? -id : id;
}

void UltraDb_SetRelayConnector(UltraDbRelayConnector connector) {
    std::lock_guard<std::mutex> lock(ConnectorMutex());
    Connector() = std::move(connector);
}

UltraDbResult UltraDb_RelayConnections(const std::string& url, const std::string& token,
                                       std::vector<UltraDbRelayConnection>& out) {
    out.clear();
    Json answer;
    UltraDbResult error;
    if (!Greet(url, token, answer, error)) return error;
    if (const Json* list = answer.Get("connections"))
        for (const Json& one : list->items)
            out.push_back(UltraDbRelayConnection{ one.Str("name"), one.Str("engine"), one.Flag("readOnly") });
    return UltraDbResult::Ok();
}

UltraDbResult UltraDb_RelaySignInOffer(const std::string& url, std::string& label) {
    label.clear();
    UltraDbResult error;
    std::shared_ptr<Link> link = Reach(url, error);
    if (!link) return error;
    Json ask = Json::Object();
    ask.Set("op", Json::String("methods"));
    Json answer;
    if (!link->Call(std::move(ask), answer, error)) return error;
    label = answer.Str("signin");
    return UltraDbResult::Ok();
}

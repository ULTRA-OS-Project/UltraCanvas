// core/UltraDatabase/UltraDatabaseMongoDriver.cpp
// The MongoDB driver (driver ids "mongodb" and "mongo"), over the MongoDB C
// driver (libmongoc and libbson, Apache-2.0). A document store: its verbs
// are UltraDatabaseDocument.h's, not SQL. It speaks to MongoDB 4.4 and later,
// to replica sets and sharded clusters, and to MongoDB Atlas
// (options["srv"] = "true": a mongodb+srv:// address, TLS on).
//
// What it does:
//
//  1. **Values are bound by the core**, never pasted in (UltraDb_DocBindJson):
//     what arrives here is JSON, parsed with libbson - a document that does
//     not parse is refused before anything is sent.
//  2. **TLS on by default and verified** (UltraDbTls::VerifyFull); Require
//     encrypts without checking the certificate; Prefer and Disable send
//     plaintext, MongoDB having no "TLS if offered".
//  3. **The password comes from UltraVault** and is not kept: it is read into
//     the address the client pool is made from, and wiped.
//  4. **Read only, enforced before sending.** The verbs say what they do, so
//     a read-only connection refuses every writing verb, an aggregation with
//     $out or $merge, and every command that is not a read.
//  5. **Cancelling.** Each operation carries the connection's comment; a
//     cancel finds the connection's running operations by it ($currentOp)
//     and ends them (killOp) - which a user may do to its own without any
//     extra privilege. An update or a replace carries it only from libmongoc
//     1.22: 1.21 (Ubuntu 22.04's) puts the option inside each update
//     statement, which the server refuses ("update.updates.comment is an
//     unknown field") - there such a write cannot be cancelled.
//  6. **Threads.** A client pool: every call takes a client of its own, so a
//     cursor, a cancel and a query run side by side.
//
// Built only when libmongoc is found (ULTRADATABASE_HAS_MONGO), 1.x or 2.x;
// without it the driver is not registered, and a "mongodb" connection says so.
// Version: 0.2.3 - libmongoc 2 (MSYS2's), and MinGW's printf switch its headers ask for
// Version: 0.2.2 - a filter, projection, sort, command or index keys that is a JSON array is refused;
//                 only an update may be one (a pipeline)
// Version: 0.2.1 - a replace refuses a JSON array as its replacement, as an insert does
// Version: 0.2.0 - InsertBatch: one insertMany, ordered or not, each document refused reported;
//                 a JSON array is not taken as a document to insert
// Version: 0.1.1
// Author: UltraCanvas Framework / ULTRA OS

// libbson's headers refuse a MinGW build without the C99 printf ("is required
// for correct PRI* macros"), and the first system header settles it: before
// every include.
#if defined(__MINGW32__) && !defined(__USE_MINGW_ANSI_STDIO)
  #define __USE_MINGW_ANSI_STDIO 1
#endif

#include "UltraDatabase/UltraDatabaseCore.h"
#include "UltraDatabase/UltraDatabaseDocument.h"
#include "UltraDatabase/UltraDatabasePlugins.h"
#include "UltraDatabase/UltraDatabaseValue.h"

#include "UltraDatabaseInternal.h"

#if defined(ULTRADATABASE_HAS_MONGO)

#include <mongoc/mongoc.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#if defined(ULTRADATABASE_HAS_VAULT)
  #include "UltraVault/UltraVault.h"
#endif

namespace {

const char* const kDriverId = "mongodb";

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// ===== BSON =====

// A bson_t owned here.
struct Doc {
    bson_t* b = nullptr;
    Doc() = default;
    explicit Doc(bson_t* d) : b(d) {}
    Doc(const Doc&) = delete;
    Doc& operator=(const Doc&) = delete;
    Doc(Doc&& o) noexcept : b(o.b) { o.b = nullptr; }
    Doc& operator=(Doc&& o) noexcept {
        if (this != &o) { if (b != nullptr) bson_destroy(b); b = o.b; o.b = nullptr; }
        return *this;
    }
    ~Doc() { if (b != nullptr) bson_destroy(b); }
    const bson_t* get() const { return b; }
};

std::string ToJson(const bson_t* doc) {
    size_t length = 0;
    char* text = bson_as_relaxed_extended_json(doc, &length);
    if (text == nullptr) return "{}";
    std::string out(text, length);
    bson_free(text);
    return out;
}

// One value as JSON: written as the only field of a document, then cut out.
std::string ValueJson(const bson_iter_t* iter) {
    bson_t holder;
    bson_init(&holder);
    bson_append_iter(&holder, "v", 1, iter);
    std::string text = ToJson(&holder);
    bson_destroy(&holder);
    const size_t colon = text.find(':');
    const size_t close = text.rfind('}');
    if (colon == std::string::npos || close == std::string::npos || close <= colon) return "null";
    std::string value = text.substr(colon + 1, close - colon - 1);
    const size_t b = value.find_first_not_of(' ');
    const size_t e = value.find_last_not_of(' ');
    return b == std::string::npos ? std::string("null") : value.substr(b, e - b + 1);
}

// A number at `path` ("connections.current") in `doc`, whatever its BSON
// numeric type; `fallback` when it is not there.
int64_t NumberAt(const bson_t* doc, const char* path, int64_t fallback = 0) {
    bson_iter_t iter, found;
    if (!bson_iter_init(&iter, doc) || !bson_iter_find_descendant(&iter, path, &found)) return fallback;
    switch (bson_iter_type(&found)) {
        case BSON_TYPE_INT32:  return bson_iter_int32(&found);
        case BSON_TYPE_INT64:  return bson_iter_int64(&found);
        case BSON_TYPE_DOUBLE: return static_cast<int64_t>(bson_iter_double(&found));
        case BSON_TYPE_BOOL:   return bson_iter_bool(&found) ? 1 : 0;
        default:               return fallback;
    }
}

bool HasPath(const bson_t* doc, const char* path) {
    bson_iter_t iter, found;
    return bson_iter_init(&iter, doc) && bson_iter_find_descendant(&iter, path, &found);
}

std::string StringAt(const bson_t* doc, const char* path) {
    bson_iter_t iter, found;
    if (!bson_iter_init(&iter, doc) || !bson_iter_find_descendant(&iter, path, &found)) return {};
    if (BSON_ITER_HOLDS_UTF8(&found)) return bson_iter_utf8(&found, nullptr);
    return ValueJson(&found);
}

// Whether an update or a replace may carry "comment" among its options:
// libmongoc before 1.22 sends it inside each update statement, where the
// server refuses it. Asked of the library loaded, not the headers built on.
bool UpdateTakesComment() {
    static const bool takes = mongoc_get_major_version() > 1 ||
                              (mongoc_get_major_version() == 1 && mongoc_get_minor_version() >= 22);
    return takes;
}

// JSON text parsed; "" is an empty document.
bool ParseJson(const std::string& json, const char* what, Doc& out, UltraDbResult& error) {
    const std::string text = json.empty() ? std::string("{}") : json;
    bson_error_t e;
    bson_t* doc = bson_new_from_json(reinterpret_cast<const uint8_t*>(text.data()), static_cast<ssize_t>(text.size()), &e);
    if (doc == nullptr) {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                     std::string(what) + " is not valid JSON: " + e.message, kDriverId);
        return false;
    }
    out = Doc(doc);
    return true;
}

// `what` ("the filter") parsed as a document. A JSON array is refused:
// libbson takes one as a document with the keys "0", "1", ... - a filter, a
// projection or a sort that matches or names nothing without an error, a
// document written with those fields. Only an update may be an array, a
// pipeline of stages (ParseUpdate).
bool Parse(const std::string& json, const char* what, Doc& out, UltraDbResult& error) {
    const size_t first = json.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && json[first] == '[') {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                     std::string(what) + " is a JSON array, not a document ({...})", kDriverId);
        return false;
    }
    return ParseJson(json, what, out, error);
}

// An update: operators ({"$set": ...}) or a pipeline of stages ([...]),
// which libmongoc tells by those keys "0", "1", ...
bool ParseUpdate(const std::string& json, Doc& out, UltraDbResult& error) {
    return ParseJson(json, "the update", out, error);
}

// ===== ERRORS =====

UltraDbResultCode MapError(const bson_error_t& e) {
    if (e.domain == MONGOC_ERROR_SERVER_SELECTION || e.domain == MONGOC_ERROR_STREAM ||
        e.domain == MONGOC_ERROR_CLIENT)
        return UltraDbResultCode::ConnectionFailed;
    if (e.domain == BSON_ERROR_JSON || e.domain == MONGOC_ERROR_BSON) return UltraDbResultCode::InvalidArgument;
    switch (e.code) {
        case 11000: case 11001: case 12582:   // duplicate key
        case 121:                             // document validation failed
            return UltraDbResultCode::ConstraintViolation;
        case 11601: case 50: case 262:        // interrupted (killOp), time limits
            return UltraDbResultCode::Cancelled;
        case 112: case 251:                   // write conflict
            return UltraDbResultCode::Busy;
        case 26:                              // namespace not found
            return UltraDbResultCode::NotFound;
        case 18:                              // authentication failed
            return UltraDbResultCode::ConnectionFailed;
        default:
            return UltraDbResultCode::QueryFailed;
    }
}

bool DuplicateKeyCode(int64_t code) { return code == 11000 || code == 11001 || code == 12582; }

UltraDbResult Fail(const bson_error_t& e, const std::string& context) {
    UltraDbResult r = UltraDbResult::Error(MapError(e), context + ": " + e.message, kDriverId);
    if (e.domain == MONGOC_ERROR_SERVER || e.domain == MONGOC_ERROR_WRITE_CONCERN)
        r.sqlState = std::to_string(e.code);   // the server's error code, where SQL has its SQLSTATE
    return r;
}

UltraDbResult ReadOnly(const char* what) {
    return UltraDbResult::Error(UltraDbResultCode::Misuse,
                                std::string("the connection is read-only: ") + what + " was not sent", kDriverId);
}

// ===== OPENING =====

void Wipe(std::string& s) {
    volatile char* p = s.data();
    for (size_t i = 0; i < s.size(); ++i) p[i] = '\0';
    s.clear();
}

bool Password(const UltraDbConnectionConfig& config, std::string& out, std::string& error) {
    out.clear();
    if (config.credentials.empty()) return true;   // no authentication, or X.509
    std::string key = config.credentials;
    if (key.rfind("vault:", 0) == 0) key = key.substr(6);
#if defined(ULTRADATABASE_HAS_VAULT)
    if (!UltraVault::IsAvailable()) {
        error = "the password for '" + key + "' cannot be read: UltraVault is not open";
        return false;
    }
    UltraVault::SecretValue secret;
    const UltraVault::Result read = UltraVault::Get(key, secret);
    if (!read) {
        error = read.code == UltraVault::ResultCode::NotFound
            ? "the password for '" + key + "' is not in UltraVault"
            : "the password for '" + key + "' could not be read from UltraVault: " + read.message;
        return false;
    }
    out.assign(secret.bytes.begin(), secret.bytes.end());
    volatile uint8_t* b = secret.bytes.data();
    for (size_t i = 0; i < secret.bytes.size(); ++i) b[i] = 0;
    return true;
#else
    error = "credentials were requested ('" + config.credentials +
            "') but UltraVault is not built in, and a literal password in a "
            "configuration file is not supported";
    return false;
#endif
}

// The hosts part of the address. Only what a host list can hold is taken,
// so no character of `host` can add an option of its own to the address.
bool HostList(const UltraDbConnectionConfig& config, bool srv, std::string& out, std::string& error) {
    std::string host = config.host.empty() ? std::string("localhost") : config.host;
    if (host[0] == '/') {
        // A socket file, percent-encoded as the address wants it.
        out.clear();
        static const char* const hex = "0123456789ABCDEF";
        for (unsigned char c : host) {
            if (std::isalnum(c) || c == '-' || c == '.' || c == '_') out.push_back(static_cast<char>(c));
            else { out.push_back('%'); out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]); }
        }
        return true;
    }
    for (unsigned char c : host)
        if (!(std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == ':' || c == ',' || c == '[' || c == ']')) {
            error = "the host '" + host + "' holds a character no host name has";
            return false;
        }
    if (srv) {
        if (host.find_first_of(":,") != std::string::npos) {
            error = "a mongodb+srv address is one DNS name, without a port";
            return false;
        }
        out = host;
        return true;
    }
    out = host;
    // One host without its port: the configured one.
    if (config.port > 0 && host.find(',') == std::string::npos && host.find(':') == std::string::npos)
        out += ":" + std::to_string(config.port);
    return true;
}

// The client pool for `config`, or nullptr with `error` set.
mongoc_client_pool_t* OpenPool(const UltraDbConnectionConfig& config, UltraDbResult& error) {
    bool srv = false;
    std::string authSource, authMechanism, replicaSet, caFile, appName = "UltraDatabase";
    int32_t timeoutMs = 15000;
    bool direct = false, haveDirect = false;
    for (const auto& option : config.options) {
        const std::string& v = option.second;
        if (option.first == "srv") srv = v == "true" || v == "1" || v == "yes";
        else if (option.first == "auth_source") authSource = v;
        else if (option.first == "auth_mechanism") authMechanism = v;
        else if (option.first == "replica_set") replicaSet = v;
        else if (option.first == "tls_ca_file") caFile = v;
        else if (option.first == "app_name") appName = v;
        else if (option.first == "connect_timeout") timeoutMs = std::max(1, std::atoi(v.c_str())) * 1000;
        else if (option.first == "direct_connection") { haveDirect = true; direct = v == "true" || v == "1" || v == "yes"; }
        else {
            error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                         "unknown option '" + option.first +
                                             "' (srv, auth_source, auth_mechanism, replica_set, tls_ca_file, "
                                             "app_name, connect_timeout, direct_connection)", kDriverId);
            return nullptr;
        }
    }
    std::string hosts, problem;
    if (!HostList(config, srv, hosts, problem)) {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, problem, kDriverId);
        return nullptr;
    }
    const std::string address = (srv ? "mongodb+srv://" : "mongodb://") + hosts + "/";
    bson_error_t e;
    mongoc_uri_t* uri = mongoc_uri_new_with_error(address.c_str(), &e);
    if (uri == nullptr) {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, std::string("bad address: ") + e.message, kDriverId);
        return nullptr;
    }
    std::string password;
    if (!Password(config, password, problem)) {
        mongoc_uri_destroy(uri);
        error = UltraDbResult::Error(UltraDbResultCode::CredentialsUnavailable, problem, kDriverId);
        return nullptr;
    }
    if (!config.user.empty()) {
        mongoc_uri_set_username(uri, config.user.c_str());
        if (!password.empty()) mongoc_uri_set_password(uri, password.c_str());
    }
    Wipe(password);
    if (!config.database.empty()) mongoc_uri_set_database(uri, config.database.c_str());
    if (!authSource.empty()) mongoc_uri_set_auth_source(uri, authSource.c_str());
    if (!authMechanism.empty()) mongoc_uri_set_auth_mechanism(uri, authMechanism.c_str());
    if (!replicaSet.empty()) mongoc_uri_set_option_as_utf8(uri, MONGOC_URI_REPLICASET, replicaSet.c_str());
    if (haveDirect) mongoc_uri_set_option_as_bool(uri, MONGOC_URI_DIRECTCONNECTION, direct);
    mongoc_uri_set_option_as_utf8(uri, MONGOC_URI_APPNAME, appName.c_str());
    mongoc_uri_set_option_as_int32(uri, MONGOC_URI_SERVERSELECTIONTIMEOUTMS, timeoutMs);
    mongoc_uri_set_option_as_int32(uri, MONGOC_URI_CONNECTTIMEOUTMS, timeoutMs);
    switch (config.tls) {
        case UltraDbTls::Disable:
        case UltraDbTls::Prefer:
            // An Atlas (srv) address turns TLS on by itself; it stays on.
            if (!srv) mongoc_uri_set_option_as_bool(uri, MONGOC_URI_TLS, false);
            break;
        case UltraDbTls::Require:
            mongoc_uri_set_option_as_bool(uri, MONGOC_URI_TLS, true);
            mongoc_uri_set_option_as_bool(uri, MONGOC_URI_TLSALLOWINVALIDCERTIFICATES, true);
            break;
        case UltraDbTls::VerifyFull:
            mongoc_uri_set_option_as_bool(uri, MONGOC_URI_TLS, true);
            if (!caFile.empty()) mongoc_uri_set_option_as_utf8(uri, MONGOC_URI_TLSCAFILE, caFile.c_str());
            break;
    }
    mongoc_client_pool_t* pool = mongoc_client_pool_new(uri);
    mongoc_uri_destroy(uri);
    if (pool == nullptr) {
        error = UltraDbResult::Error(UltraDbResultCode::ConnectionFailed,
                                     "the MongoDB client could not be made (TLS asked of a libmongoc built without it?)",
                                     kDriverId);
        return nullptr;
    }
    mongoc_client_pool_set_error_api(pool, MONGOC_ERROR_API_VERSION_2);
    error = UltraDbResult::Ok();
    return pool;
}

// A client from the pool for one call, back into it after.
class PooledClient {
public:
    explicit PooledClient(mongoc_client_pool_t* pool) : pool_(pool), client_(mongoc_client_pool_pop(pool)) {}
    ~PooledClient() { if (client_ != nullptr) mongoc_client_pool_push(pool_, client_); }
    PooledClient(const PooledClient&) = delete;
    PooledClient& operator=(const PooledClient&) = delete;
    mongoc_client_t* get() const { return client_; }

private:
    mongoc_client_pool_t* pool_;
    mongoc_client_t* client_;
};

// ===== CONNECTION =====

#define ULTRADB_MONGO_COLLECTION(name)                                              \
    if ((name).empty() || config_.database.empty()) return NoCollection(name); \
    Collection coll(pool_, config_.database, name)

std::atomic<uint64_t> g_nextTag{1};

class MongoConnection : public IUltraDbConnection, public IUltraDbDocumentStore {
public:
    MongoConnection(mongoc_client_pool_t* pool, UltraDbConnectionConfig config)
        : pool_(pool), config_(std::move(config)) {
        tag_ = "ultradb-" + std::to_string(g_nextTag.fetch_add(1)) + "-" +
               std::to_string(reinterpret_cast<uintptr_t>(this));
    }
    ~MongoConnection() override { mongoc_client_pool_destroy(pool_); }

    // Asks the server, so a wrong address or password is known at open.
    UltraDbResult Ping() {
        PooledClient client(pool_);
        Doc ping(BCON_NEW("ping", BCON_INT32(1)));
        bson_error_t e;
        const std::string db = config_.database.empty() ? std::string("admin") : config_.database;
        if (!mongoc_client_command_simple(client.get(), db.c_str(), ping.get(), nullptr, nullptr, &e)) {
            UltraDbResult r = Fail(e, "connection failed");
            r.code = UltraDbResultCode::ConnectionFailed;
            return r;
        }
        return UltraDbResult::Ok();
    }

    std::string DriverName() const override { return kDriverId; }

    // ---- SQL: not here ----

    std::unique_ptr<IUltraDbStatement> Prepare(const std::string&, UltraDbResult& error) override {
        error = NoSql();
        return nullptr;
    }
    UltraDbResult ExecuteDirect(const std::string&, const UltraDbParams&, UltraDbResultSet& out) override {
        out.Clear();
        return NoSql();
    }
    UltraDbResult ExecuteBatch(const std::string&, std::vector<UltraDbStatementResult>& out) override {
        out.clear();
        return NoSql();
    }

    IUltraDbDocumentStore* Documents() override { return this; }

    // killOp on every operation this connection has running.
    UltraDbResult Cancel() override {
        PooledClient client(pool_);
        std::vector<int64_t> ops;
        UltraDbResult r = OwnOperations(client.get(), ops);
        if (!r) return r;
        for (int64_t op : ops) {
            Doc kill(BCON_NEW("killOp", BCON_INT32(1), "op", BCON_INT64(op)));
            bson_error_t e;
            mongoc_client_command_simple(client.get(), "admin", kill.get(), nullptr, nullptr, &e);
        }
        return UltraDbResult::Ok();
    }

    // ---- Documents ----

    UltraDbResult Insert(const std::string& collection, const std::vector<std::string>& documents,
                         UltraDbDocumentWrite& out) override {
        out = UltraDbDocumentWrite{};
        if (config_.readOnly) return ReadOnly("an insert");
        std::vector<Doc> docs;
        std::vector<const bson_t*> pointers;
        docs.reserve(documents.size());
        UltraDbResult r = UltraDbResult::Ok();
        std::vector<std::string> ids;
        for (size_t i = 0; i < documents.size(); ++i) {
            Doc parsed;
            if (!Parse(documents[i], "the document", parsed, r)) {
                if (documents.size() > 1) r.message = "document " + std::to_string(i + 1) + ": " + r.message;
                return r;
            }
            // An _id of our own where there is none, so the caller learns it.
            if (!bson_has_field(parsed.get(), "_id")) {
                bson_t* withId = bson_new();
                bson_oid_t oid;
                bson_oid_init(&oid, nullptr);
                BSON_APPEND_OID(withId, "_id", &oid);
                bson_concat(withId, parsed.get());
                parsed = Doc(withId);
            }
            bson_iter_t iter;
            bson_iter_init_find(&iter, parsed.get(), "_id");
            ids.push_back(ValueJson(&iter));
            docs.push_back(std::move(parsed));
            pointers.push_back(docs.back().get());
        }
        ULTRADB_MONGO_COLLECTION(collection);
        Doc opts(BCON_NEW("ordered", BCON_BOOL(true), "comment", BCON_UTF8(tag_.c_str())));
        bson_t reply;
        bson_error_t e;
        const bool ok = mongoc_collection_insert_many(coll.c, pointers.data(), pointers.size(), opts.get(), &reply, &e);
        const int64_t inserted = NumberAt(&reply, "insertedCount");
        bson_destroy(&reply);
        out.modified = inserted;
        for (int64_t i = 0; i < inserted && i < static_cast<int64_t>(ids.size()); ++i) out.insertedIds.push_back(ids[i]);
        if (!ok) return Fail(e, "the insert failed");
        r = UltraDbResult::Ok();
        r.affectedRows = inserted;
        return r;
    }

    UltraDbResult InsertBatch(const std::string& collection, const std::vector<std::string>& documents, bool ordered,
                              UltraDbDocumentWrite& out) override {
        out = UltraDbDocumentWrite{};
        if (config_.readOnly) return ReadOnly("an insert");
        // Parsed first: one that does not parse is refused here, before it is
        // sent - in order, the batch ends at it.
        std::vector<Doc> docs;
        std::vector<const bson_t*> pointers;
        std::vector<size_t> origin;          // the index in `documents` of each one sent
        std::vector<std::string> ids;
        docs.reserve(documents.size());
        for (size_t i = 0; i < documents.size(); ++i) {
            Doc parsed;
            UltraDbResult r;
            if (!Parse(documents[i], "the document", parsed, r)) {
                UltraDbDocumentError refused;
                refused.index = i;
                refused.code = r.code;
                refused.message = r.message;
                out.errors.push_back(std::move(refused));
                if (ordered) break;
                continue;
            }
            if (!bson_has_field(parsed.get(), "_id")) {
                bson_t* withId = bson_new();
                bson_oid_t oid;
                bson_oid_init(&oid, nullptr);
                BSON_APPEND_OID(withId, "_id", &oid);
                bson_concat(withId, parsed.get());
                parsed = Doc(withId);
            }
            bson_iter_t iter;
            bson_iter_init_find(&iter, parsed.get(), "_id");
            ids.push_back(ValueJson(&iter));
            docs.push_back(std::move(parsed));
            pointers.push_back(docs.back().get());
            origin.push_back(i);
        }
        std::vector<UltraDbDocumentError> refusedBefore = std::move(out.errors);
        out.errors.clear();
        std::vector<bool> written(pointers.size(), false);
        if (!pointers.empty()) {
            ULTRADB_MONGO_COLLECTION(collection);
            Doc opts(BCON_NEW("ordered", BCON_BOOL(ordered), "comment", BCON_UTF8(tag_.c_str())));
            bson_t reply;
            bson_error_t e;
            const bool ok =
                mongoc_collection_insert_many(coll.c, pointers.data(), pointers.size(), opts.get(), &reply, &e);
            const int64_t inserted = NumberAt(&reply, "insertedCount");
            // The server's refusals, by their place in what was sent.
            std::vector<bool> refusedHere(pointers.size(), false);
            bson_iter_t iter, item;
            if (bson_iter_init_find(&iter, &reply, "writeErrors") && BSON_ITER_HOLDS_ARRAY(&iter) &&
                bson_iter_recurse(&iter, &item)) {
                while (bson_iter_next(&item)) {
                    if (!BSON_ITER_HOLDS_DOCUMENT(&item)) continue;
                    uint32_t length = 0;
                    const uint8_t* data = nullptr;
                    bson_iter_document(&item, &length, &data);
                    bson_t entry;
                    if (!bson_init_static(&entry, data, length)) continue;
                    const int64_t at = NumberAt(&entry, "index", -1);
                    if (at < 0 || at >= static_cast<int64_t>(pointers.size())) continue;
                    const int64_t code = NumberAt(&entry, "code");
                    bson_error_t one{};
                    one.domain = MONGOC_ERROR_SERVER;
                    one.code = static_cast<uint32_t>(code);
                    UltraDbDocumentError refused;
                    refused.index = origin[static_cast<size_t>(at)];
                    refused.code = MapError(one);
                    refused.duplicateKey = DuplicateKeyCode(code);
                    refused.serverCode = std::to_string(code);
                    refused.message = StringAt(&entry, "errmsg");
                    out.errors.push_back(std::move(refused));
                    refusedHere[static_cast<size_t>(at)] = true;
                }
            }
            bson_destroy(&reply);
            // Written: in order, those before the first refusal; else every
            // one not refused - as many as the server counted.
            int64_t counted = 0;
            for (size_t k = 0; k < pointers.size() && counted < inserted; ++k) {
                if (refusedHere[k]) {
                    if (ordered) break;
                    continue;
                }
                written[k] = true;
                ++counted;
            }
            out.modified = counted;
            for (size_t k = 0; k < pointers.size(); ++k)
                if (written[k]) out.insertedIds.push_back(ids[k]);
            // Failed with nothing a document did: the connection, a write
            // concern - the whole call's error.
            if (!ok && out.errors.empty()) return Fail(e, "the insert failed");
        }
        // In order, a refusal before the document that did not parse means
        // it was never reached.
        for (UltraDbDocumentError& refused : refusedBefore) {
            if (ordered && !out.errors.empty() && out.errors.front().index < refused.index) break;
            out.errors.push_back(std::move(refused));
        }
        std::sort(out.errors.begin(), out.errors.end(),
                  [](const UltraDbDocumentError& a, const UltraDbDocumentError& b) { return a.index < b.index; });
        if (ordered && out.errors.size() > 1) out.errors.resize(1);
        if (out.errors.empty()) {
            UltraDbResult ok = UltraDbResult::Ok();
            ok.affectedRows = out.modified;
            return ok;
        }
        const UltraDbDocumentError& first = out.errors.front();
        UltraDbResult r = UltraDbResult::Error(first.code,
                                               "document " + std::to_string(first.index + 1) + ": " + first.message,
                                               kDriverId);
        r.sqlState = first.serverCode;
        r.affectedRows = out.modified;
        return r;
    }

    UltraDbResult Find(const std::string& collection, const std::string& filter, const UltraDbFindOptions& options,
                       std::vector<std::string>& out) override {
        out.clear();
        UltraDbResult r;
        std::unique_ptr<IUltraDbDocumentCursor> cursor = OpenCursor(collection, filter, options, r);
        if (!cursor) return r;
        std::vector<std::string> page;
        for (bool done = false; !done;) {
            r = cursor->Fetch(1000, page, done);
            if (!r) return r;
            out.insert(out.end(), page.begin(), page.end());
        }
        r.affectedRows = static_cast<int64_t>(out.size());
        return r;
    }

    std::unique_ptr<IUltraDbDocumentCursor> OpenCursor(const std::string& collection, const std::string& filter,
                                                       const UltraDbFindOptions& options, UltraDbResult& error) override {
        Doc query, opts;
        if (!Parse(filter, "the filter", query, error) || !FindOptions(options, opts, error)) return nullptr;
        if (collection.empty() || config_.database.empty()) {
            error = NoCollection(collection);
            return nullptr;
        }
        return OpenOn(collection, query, opts, error);
    }

    UltraDbResult Count(const std::string& collection, const std::string& filter, int64_t& count) override {
        count = 0;
        UltraDbResult r;
        Doc query;
        if (!Parse(filter, "the filter", query, r)) return r;
        ULTRADB_MONGO_COLLECTION(collection);
        Doc opts(BCON_NEW("comment", BCON_UTF8(tag_.c_str())));
        bson_error_t e;
        const int64_t n = mongoc_collection_count_documents(coll.c, query.get(), opts.get(), nullptr, nullptr, &e);
        if (n < 0) return Fail(e, "counting failed");
        count = n;
        return UltraDbResult::Ok();
    }

    UltraDbResult Update(const std::string& collection, const std::string& filter, const std::string& update,
                         UltraDbDocUpdate mode, bool upsert, UltraDbDocumentWrite& out) override {
        out = UltraDbDocumentWrite{};
        if (config_.readOnly) return ReadOnly(mode == UltraDbDocUpdate::Replace ? "a replace" : "an update");
        UltraDbResult r;
        Doc query, change;
        if (!Parse(filter, "the filter", query, r)) return r;
        // A replacement is a document; an update, operators or a pipeline.
        if (mode == UltraDbDocUpdate::Replace ? !Parse(update, "the replacement", change, r)
                                              : !ParseUpdate(update, change, r))
            return r;
        ULTRADB_MONGO_COLLECTION(collection);
        Doc opts(BCON_NEW("upsert", BCON_BOOL(upsert)));
        if (UpdateTakesComment()) BSON_APPEND_UTF8(opts.b, "comment", tag_.c_str());
        bson_t reply;
        bson_error_t e;
        bool ok = false;
        switch (mode) {
            case UltraDbDocUpdate::One:
                ok = mongoc_collection_update_one(coll.c, query.get(), change.get(), opts.get(), &reply, &e);
                break;
            case UltraDbDocUpdate::Many:
                ok = mongoc_collection_update_many(coll.c, query.get(), change.get(), opts.get(), &reply, &e);
                break;
            case UltraDbDocUpdate::Replace:
                ok = mongoc_collection_replace_one(coll.c, query.get(), change.get(), opts.get(), &reply, &e);
                break;
        }
        out.matched = NumberAt(&reply, "matchedCount");
        out.modified = NumberAt(&reply, "modifiedCount") + NumberAt(&reply, "upsertedCount");
        bson_iter_t iter;
        if (bson_iter_init_find(&iter, &reply, "upsertedId")) out.upsertedId = ValueJson(&iter);
        bson_destroy(&reply);
        if (!ok) return Fail(e, "the update failed");
        return UltraDbResult::Ok();
    }

    UltraDbResult Delete(const std::string& collection, const std::string& filter, bool many, int64_t& deleted) override {
        deleted = 0;
        if (config_.readOnly) return ReadOnly("a delete");
        UltraDbResult r;
        Doc query;
        if (!Parse(filter, "the filter", query, r)) return r;
        ULTRADB_MONGO_COLLECTION(collection);
        Doc opts(BCON_NEW("comment", BCON_UTF8(tag_.c_str())));
        bson_t reply;
        bson_error_t e;
        const bool ok = many ? mongoc_collection_delete_many(coll.c, query.get(), opts.get(), &reply, &e)
                             : mongoc_collection_delete_one(coll.c, query.get(), opts.get(), &reply, &e);
        deleted = NumberAt(&reply, "deletedCount");
        bson_destroy(&reply);
        if (!ok) return Fail(e, "the delete failed");
        return UltraDbResult::Ok();
    }

    UltraDbResult Aggregate(const std::string& collection, const std::string& pipeline,
                            std::vector<std::string>& out) override {
        out.clear();
        UltraDbResult r;
        // Wrapped, so libbson reads a top-level array whatever its version.
        Doc wrapped;
        if (!Parse("{\"pipeline\": " + (pipeline.empty() ? std::string("[]") : pipeline) + "}", "the pipeline", wrapped, r))
            return r;
        bson_iter_t iter;
        if (!bson_iter_init_find(&iter, wrapped.get(), "pipeline") || !BSON_ITER_HOLDS_ARRAY(&iter))
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "the pipeline is not a JSON array of stages",
                                        kDriverId);
        if (config_.readOnly && Writes(wrapped.get())) return ReadOnly("a pipeline with $out or $merge");
        ULTRADB_MONGO_COLLECTION(collection);
        Doc opts(BCON_NEW("comment", BCON_UTF8(tag_.c_str())));
        mongoc_cursor_t* cursor = mongoc_collection_aggregate(coll.c, MONGOC_QUERY_NONE, wrapped.get(), opts.get(), nullptr);
        const bson_t* doc = nullptr;
        while (mongoc_cursor_next(cursor, &doc)) out.push_back(ToJson(doc));
        bson_error_t e;
        const bool failed = mongoc_cursor_error(cursor, &e);
        mongoc_cursor_destroy(cursor);
        if (failed) return Fail(e, "the aggregation failed");
        r = UltraDbResult::Ok();
        r.affectedRows = static_cast<int64_t>(out.size());
        return r;
    }

    UltraDbResult Command(const std::string& command, std::string& reply) override {
        reply.clear();
        UltraDbResult r;
        Doc cmd;
        if (!Parse(command, "the command", cmd, r)) return r;
        bson_iter_t iter;
        if (!bson_iter_init(&iter, cmd.get()) || !bson_iter_next(&iter))
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "the command is empty", kDriverId);
        const std::string name = Lower(bson_iter_key(&iter));
        if (config_.readOnly && !IsReadCommand(name, cmd.get())) return ReadOnly(("the command " + name).c_str());
        PooledClient client(pool_);
        const std::string db = config_.database.empty() ? std::string("admin") : config_.database;
        bson_t answer;
        bson_error_t e;
        const bool ok = mongoc_client_command_simple(client.get(), db.c_str(), cmd.get(), nullptr, &answer, &e);
        reply = ToJson(&answer);
        bson_destroy(&answer);
        if (!ok) return Fail(e, "the command failed");
        return UltraDbResult::Ok();
    }

    UltraDbResult ListCollections(std::vector<std::string>& out) override {
        out.clear();
        if (config_.database.empty()) return NoCollection("");
        std::vector<UltraDbObjectSummary> objects;
        UltraDbResult r = ListObjects(config_.database, objects);
        for (const auto& o : objects) out.push_back(o.name);
        return r;
    }

    UltraDbResult DropCollection(const std::string& collection) override {
        if (config_.readOnly) return ReadOnly("a drop");
        ULTRADB_MONGO_COLLECTION(collection);
        bson_error_t e;
        if (!mongoc_collection_drop_with_opts(coll.c, nullptr, &e) && e.code != 26) return Fail(e, "the drop failed");
        return UltraDbResult::Ok();
    }

    UltraDbResult CreateIndex(const std::string& collection, const std::string& keys, bool unique,
                              std::string& name) override {
        name.clear();
        if (config_.readOnly) return ReadOnly("an index build");
        UltraDbResult r;
        Doc key;
        if (!Parse(keys, "the index keys", key, r)) return r;
        if (bson_count_keys(key.get()) == 0)
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "an index needs at least one key", kDriverId);
        if (collection.empty() || config_.database.empty()) return NoCollection(collection);
        char* generated = mongoc_collection_keys_to_index_string(key.get());
        name = generated != nullptr ? generated : "index";
        bson_free(generated);
        bson_t* cmd = bson_new();
        BSON_APPEND_UTF8(cmd, "createIndexes", collection.c_str());
        bson_t indexes, index;
        BSON_APPEND_ARRAY_BEGIN(cmd, "indexes", &indexes);
        BSON_APPEND_DOCUMENT_BEGIN(&indexes, "0", &index);
        BSON_APPEND_DOCUMENT(&index, "key", key.get());
        BSON_APPEND_UTF8(&index, "name", name.c_str());
        if (unique) BSON_APPEND_BOOL(&index, "unique", true);
        bson_append_document_end(&indexes, &index);
        bson_append_array_end(cmd, &indexes);
        Doc command(cmd);
        PooledClient client(pool_);
        mongoc_database_t* db = mongoc_client_get_database(client.get(), config_.database.c_str());
        bson_error_t e;
        const bool ok = mongoc_database_write_command_with_opts(db, command.get(), nullptr, nullptr, &e);
        mongoc_database_destroy(db);
        if (!ok) return Fail(e, "the index build failed");
        return UltraDbResult::Ok();
    }

    // ---- Introspection: databases, collections, the fields documents hold ----

    UltraDbResult ListSchemas(std::vector<std::string>& out) override {
        out.clear();
        PooledClient client(pool_);
        Doc opts(BCON_NEW("authorizedDatabases", BCON_BOOL(true)));
        bson_error_t e;
        char** names = mongoc_client_get_database_names_with_opts(client.get(), opts.get(), &e);
        if (names == nullptr) {
            // A user that may not list them still has its own.
            if (config_.database.empty()) return Fail(e, "listing the databases failed");
            out.push_back(config_.database);
            return UltraDbResult::Ok();
        }
        for (char** n = names; *n != nullptr; ++n) {
            const std::string name = *n;
            if (name != "admin" && name != "config" && name != "local") out.push_back(name);
        }
        bson_strfreev(names);
        std::sort(out.begin(), out.end());
        return UltraDbResult::Ok();
    }

    UltraDbResult ListObjects(const std::string& schema, std::vector<UltraDbObjectSummary>& out) override {
        out.clear();
        const std::string dbName = schema.empty() ? config_.database : schema;
        if (dbName.empty()) return NoCollection("");
        PooledClient client(pool_);
        mongoc_database_t* db = mongoc_client_get_database(client.get(), dbName.c_str());
        mongoc_cursor_t* cursor = mongoc_database_find_collections_with_opts(db, nullptr);
        const bson_t* doc = nullptr;
        while (mongoc_cursor_next(cursor, &doc)) {
            UltraDbObjectSummary o;
            o.schema = dbName;
            o.name = StringAt(doc, "name");
            if (o.name.rfind("system.", 0) == 0) continue;
            o.kind = StringAt(doc, "type") == "view" ? UltraDbObjectKind::View : UltraDbObjectKind::Table;
            out.push_back(std::move(o));
        }
        bson_error_t e;
        const bool failed = mongoc_cursor_error(cursor, &e);
        mongoc_cursor_destroy(cursor);
        mongoc_database_destroy(db);
        if (failed) return Fail(e, "listing the collections failed");
        std::sort(out.begin(), out.end(),
                  [](const UltraDbObjectSummary& a, const UltraDbObjectSummary& b) { return a.name < b.name; });
        return UltraDbResult::Ok();
    }

    UltraDbResult DescribeTable(const std::string& schema, const std::string& table, UltraDbTableSchema& out) override {
        out = UltraDbTableSchema{};
        const std::string dbName = schema.empty() ? config_.database : schema;
        if (dbName.empty()) return NoCollection(table);
        PooledClient client(pool_);
        mongoc_database_t* db = mongoc_client_get_database(client.get(), dbName.c_str());
        bson_t* filter = BCON_NEW("filter", "{", "name", BCON_UTF8(table.c_str()), "}");
        Doc opts(filter);
        mongoc_cursor_t* listed = mongoc_database_find_collections_with_opts(db, opts.get());
        const bson_t* info = nullptr;
        bool found = false;
        while (mongoc_cursor_next(listed, &info)) {
            found = true;
            out.kind = StringAt(info, "type") == "view" ? UltraDbObjectKind::View : UltraDbObjectKind::Table;
            if (out.kind == UltraDbObjectKind::View) {
                bson_iter_t iter, pipeline;
                if (bson_iter_init(&iter, info) && bson_iter_find_descendant(&iter, "options.pipeline", &pipeline))
                    out.viewDefinition = StringAt(info, "options.viewOn") + " " + ValueJson(&pipeline);
            }
        }
        bson_error_t e;
        const bool failed = mongoc_cursor_error(listed, &e);
        mongoc_cursor_destroy(listed);
        mongoc_database_destroy(db);
        if (failed) return Fail(e, "describing the collection failed");
        if (!found)
            return UltraDbResult::Error(UltraDbResultCode::NotFound,
                                        "no collection named '" + dbName + "." + table + "'", kDriverId);
        out.schema = dbName;
        out.name = table;
        mongoc_collection_t* coll = mongoc_client_get_collection(client.get(), dbName.c_str(), table.c_str());

        if (out.kind == UltraDbObjectKind::Table) {
            out.primaryKey = { "_id" };
            const int64_t estimate = mongoc_collection_estimated_document_count(coll, nullptr, nullptr, nullptr, &e);
            if (estimate >= 0) out.approxRows = estimate;
            Doc stats(BCON_NEW("pipeline", "[", "{", "$collStats", "{", "storageStats", "{", "}", "}", "}", "]"));
            mongoc_cursor_t* sc = mongoc_collection_aggregate(coll, MONGOC_QUERY_NONE, stats.get(), nullptr, nullptr);
            const bson_t* s = nullptr;
            if (mongoc_cursor_next(sc, &s) && HasPath(s, "storageStats.storageSize"))
                out.sizeBytes = NumberAt(s, "storageStats.storageSize") + NumberAt(s, "storageStats.totalIndexSize");
            mongoc_cursor_destroy(sc);

            mongoc_cursor_t* ic = mongoc_collection_find_indexes_with_opts(coll, nullptr);
            const bson_t* index = nullptr;
            while (mongoc_cursor_next(ic, &index)) {
                UltraDbIndexSchema ix;
                ix.name = StringAt(index, "name");
                ix.primary = ix.name == "_id_";
                ix.unique = ix.primary || NumberAt(index, "unique") != 0;
                bson_iter_t iter, keys;
                if (bson_iter_init_find(&iter, index, "key") && bson_iter_recurse(&iter, &keys))
                    while (bson_iter_next(&keys)) ix.columns.push_back(bson_iter_key(&keys));
                out.indexes.push_back(std::move(ix));
            }
            mongoc_cursor_destroy(ic);
        }
        SampleFields(coll, out.columns);
        mongoc_collection_destroy(coll);
        return UltraDbResult::Ok();
    }

    // ---- Server administration ----

    UltraDbResult ServerSessions(UltraDbResultSet& out) override {
        out.Clear();
        out.SetColumns({ "id", "user", "database", "application", "client", "state", "running", "waiting", "query",
                         "this_session" });
        PooledClient client(pool_);
        const std::string own = tag_ + ":sessions";
        std::vector<Doc> ops;
        UltraDbResult r = CurrentOps(client.get(), true, own, ops);
        if (!r) r = CurrentOps(client.get(), false, own, ops);   // without inprog: the user's own
        if (!r) return r;
        for (const Doc& op : ops) {
            const bson_t* d = op.get();
            const std::string ns = StringAt(d, "ns");
            std::string query = HasPath(d, "command") ? StringAt(d, "command") : std::string();
            if (query.size() > 4000) query = query.substr(0, 4000) + " ...";
            out.AddRow({ UltraDbValue(NumberAt(d, "opid")), UltraDbValue(StringAt(d, "effectiveUsers.0.user")),
                         UltraDbValue(ns.substr(0, ns.find('.'))), UltraDbValue(StringAt(d, "appName")),
                         UltraDbValue(StringAt(d, "client")),
                         UltraDbValue(NumberAt(d, "active") != 0 ? "active" : "idle"),
                         UltraDbValue(NumberAt(d, "secs_running")),
                         UltraDbValue(NumberAt(d, "waitingForLock") != 0 ? "lock" : ""), UltraDbValue(query),
                         UltraDbValue(StringAt(d, "command.comment") == own) });
        }
        return UltraDbResult::Ok();
    }

    UltraDbResult ServerSettings(const std::string& filter, UltraDbResultSet& out) override {
        out.Clear();
        out.SetColumns({ "name", "value", "unit", "category", "description", "source" });
        PooledClient client(pool_);
        Doc cmd(BCON_NEW("getParameter", BCON_UTF8("*")));
        bson_t reply;
        bson_error_t e;
        const bool ok = mongoc_client_command_simple(client.get(), "admin", cmd.get(), nullptr, &reply, &e);
        if (!ok) { bson_destroy(&reply); return Fail(e, "reading the parameters failed"); }
        const std::string want = Lower(filter);
        bson_iter_t iter;
        bson_iter_init(&iter, &reply);
        while (bson_iter_next(&iter)) {
            const std::string name = bson_iter_key(&iter);
            if (name == "ok" || name == "$clusterTime" || name == "operationTime") continue;
            if (!want.empty() && Lower(name).find(want) == std::string::npos) continue;
            const std::string value = BSON_ITER_HOLDS_UTF8(&iter) ? std::string(bson_iter_utf8(&iter, nullptr))
                                                                   : ValueJson(&iter);
            out.AddRow({ UltraDbValue(name), UltraDbValue(value), UltraDbValue(""), UltraDbValue(""), UltraDbValue(""),
                         UltraDbValue("") });
        }
        bson_destroy(&reply);
        return UltraDbResult::Ok();
    }

    UltraDbResult ServerSizes(const std::string& schema, UltraDbResultSet& out) override {
        out.Clear();
        out.SetColumns({ "kind", "name", "bytes", "data_bytes", "index_bytes" });
        PooledClient client(pool_);
        Doc cmd(BCON_NEW("listDatabases", BCON_INT32(1), "authorizedDatabases", BCON_BOOL(true)));
        bson_t reply;
        bson_error_t e;
        if (!mongoc_client_command_simple(client.get(), "admin", cmd.get(), nullptr, &reply, &e)) {
            bson_destroy(&reply);
            return Fail(e, "listing the databases failed");
        }
        struct Row { std::string kind, name; int64_t bytes, data, index; bool split; };
        std::vector<Row> rows;
        bson_iter_t iter, dbs;
        if (bson_iter_init_find(&iter, &reply, "databases") && bson_iter_recurse(&iter, &dbs))
            while (bson_iter_next(&dbs)) {
                bson_iter_t fields;
                if (!bson_iter_recurse(&dbs, &fields)) continue;
                std::string name;
                int64_t size = 0;
                while (bson_iter_next(&fields)) {
                    const std::string key = bson_iter_key(&fields);
                    if (key == "name" && BSON_ITER_HOLDS_UTF8(&fields)) name = bson_iter_utf8(&fields, nullptr);
                    if (key == "sizeOnDisk") size = bson_iter_as_int64(&fields);
                }
                rows.push_back({ "database", name, size, 0, 0, false });
            }
        bson_destroy(&reply);
        std::vector<Row> tables;
        if (!schema.empty()) {
            std::vector<UltraDbObjectSummary> objects;
            UltraDbResult r = ListObjects(schema, objects);
            if (!r) return r;
            for (const auto& o : objects) {
                if (o.kind != UltraDbObjectKind::Table) continue;
                mongoc_collection_t* coll = mongoc_client_get_collection(client.get(), schema.c_str(), o.name.c_str());
                Doc stats(BCON_NEW("pipeline", "[", "{", "$collStats", "{", "storageStats", "{", "}", "}", "}", "]"));
                mongoc_cursor_t* sc = mongoc_collection_aggregate(coll, MONGOC_QUERY_NONE, stats.get(), nullptr, nullptr);
                const bson_t* s = nullptr;
                if (mongoc_cursor_next(sc, &s)) {
                    const int64_t data = NumberAt(s, "storageStats.storageSize");
                    const int64_t index = NumberAt(s, "storageStats.totalIndexSize");
                    tables.push_back({ "table", schema + "." + o.name, data + index, data, index, true });
                }
                mongoc_cursor_destroy(sc);
                mongoc_collection_destroy(coll);
            }
        }
        auto larger = [](const Row& a, const Row& b) { return a.bytes > b.bytes; };
        std::sort(rows.begin(), rows.end(), larger);
        std::sort(tables.begin(), tables.end(), larger);
        rows.insert(rows.end(), tables.begin(), tables.end());
        for (const Row& row : rows)
            out.AddRow({ UltraDbValue(row.kind), UltraDbValue(row.name), UltraDbValue(row.bytes),
                         row.split ? UltraDbValue(row.data) : UltraDbValue(), row.split ? UltraDbValue(row.index) : UltraDbValue() });
        return UltraDbResult::Ok();
    }

    UltraDbResult ServerStatus(UltraDbResultSet& out) override {
        out.Clear();
        PooledClient client(pool_);
        Doc cmd(BCON_NEW("serverStatus", BCON_INT32(1)));
        bson_t reply;
        bson_error_t e;
        if (!mongoc_client_command_simple(client.get(), "admin", cmd.get(), nullptr, &reply, &e)) {
            bson_destroy(&reply);
            return Fail(e, "reading the server's status failed");
        }
        out.SetColumns({ "name", "value", "counter" });
        auto add = [&](const char* name, std::initializer_list<const char*> paths, bool counter, int64_t less = 0) {
            if (!HasPath(&reply, *paths.begin())) return;
            int64_t value = 0;
            for (const char* p : paths) value += NumberAt(&reply, p);
            out.AddRow({ UltraDbValue(name), UltraDbValue(std::max<int64_t>(0, value - less)), UltraDbValue(counter) });
        };
        add("connections", { "connections.current" }, false);
        add("active", { "connections.active" }, false, 1);   // the one asking is active too
        add("queries", { "opcounters.query", "opcounters.getmore", "opcounters.command", "opcounters.insert",
                         "opcounters.update", "opcounters.delete" }, true);
        add("transactions", { "transactions.totalCommitted", "transactions.totalAborted" }, true);
        add("rows_read", { "metrics.document.returned" }, true);
        add("rows_written", { "metrics.document.inserted", "metrics.document.updated", "metrics.document.deleted" }, true);
        add("cache_reads", { "wiredTiger.cache.pages requested from the cache" }, true);
        add("disk_reads", { "wiredTiger.cache.pages read into cache" }, true);
        add("bytes_received", { "network.bytesIn" }, true);
        add("bytes_sent", { "network.bytesOut" }, true);
        bson_destroy(&reply);
        return UltraDbResult::Ok();
    }

    UltraDbResult StopSessionSql(int64_t id, bool endSession, std::string& sql) override {
        sql.clear();
        if (endSession)
            return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                        "MongoDB ends an operation (killOp), not a client's connection", kDriverId);
        sql = "db.killOp(" + std::to_string(id) + ")";
        return UltraDbResult::Ok();
    }

    UltraDbResult StopSession(int64_t id, bool endSession, bool& stopped) override {
        stopped = false;
        std::string sql;
        UltraDbResult r = StopSessionSql(id, endSession, sql);
        if (!r) return r;
        PooledClient client(pool_);
        std::vector<Doc> ops;
        r = CurrentOps(client.get(), true, tag_ + ":stop", ops);
        if (!r) r = CurrentOps(client.get(), false, tag_ + ":stop", ops);
        if (!r) return r;
        bool there = false;
        for (const Doc& op : ops) there = there || NumberAt(op.get(), "opid") == id;
        if (!there) return UltraDbResult::Ok();
        Doc kill(BCON_NEW("killOp", BCON_INT32(1), "op", BCON_INT64(id)));
        bson_error_t e;
        if (!mongoc_client_command_simple(client.get(), "admin", kill.get(), nullptr, nullptr, &e)) {
            if (e.code == 13) return UltraDbResult::Ok();   // another user's, without the right: not stopped
            return Fail(e, "killOp failed");
        }
        stopped = true;
        return UltraDbResult::Ok();
    }

private:
    // The collection for one call, from a pooled client.
    struct Collection {
        PooledClient client;
        mongoc_collection_t* c = nullptr;
        Collection(mongoc_client_pool_t* pool, const std::string& db, const std::string& name)
            : client(pool), c(mongoc_client_get_collection(client.get(), db.c_str(), name.c_str())) {}
        ~Collection() { if (c != nullptr) mongoc_collection_destroy(c); }
    };


    static UltraDbResult NoSql() {
        return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                    "MongoDB is a document store and runs no SQL: use the document calls "
                                    "(UltraDatabaseDocument.h - UltraDb_DocFind, UltraDb_DocInsert, ...)", kDriverId);
    }

    UltraDbResult NoCollection(const std::string& collection) const {
        if (config_.database.empty())
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                        "the connection names no database (UltraDbConnectionConfig::database)", kDriverId);
        (void)collection;
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "the collection name is empty", kDriverId);
    }

    // Projection, sort, limit and skip as find's options, and the tag.
    bool FindOptions(const UltraDbFindOptions& options, Doc& out, UltraDbResult& error) {
        bson_t* opts = bson_new();
        out = Doc(opts);
        if (!options.projection.empty()) {
            Doc p;
            if (!Parse(options.projection, "the projection", p, error)) return false;
            BSON_APPEND_DOCUMENT(opts, "projection", p.get());
        }
        if (!options.sort.empty()) {
            Doc s;
            if (!Parse(options.sort, "the sort", s, error)) return false;
            BSON_APPEND_DOCUMENT(opts, "sort", s.get());
        }
        if (options.limit < 0 || options.skip < 0) {
            error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "limit and skip must not be negative", kDriverId);
            return false;
        }
        if (options.limit > 0) BSON_APPEND_INT64(opts, "limit", options.limit);
        if (options.skip > 0) BSON_APPEND_INT64(opts, "skip", options.skip);
        BSON_APPEND_UTF8(opts, "comment", tag_.c_str());
        return true;
    }

    std::unique_ptr<IUltraDbDocumentCursor> OpenOn(const std::string& collection, const Doc& query, const Doc& opts,
                                                   UltraDbResult& error) {
        // The cursor keeps the client it reads with until it is closed.
        auto cursor = std::unique_ptr<MongoCursorOn>(new MongoCursorOn(pool_, config_.database, collection));
        error = cursor->Start(query.get(), opts.get());
        if (!error) return nullptr;
        return cursor;
    }

    // A cursor that owns its client, collection and mongoc cursor.
    class MongoCursorOn : public IUltraDbDocumentCursor {
    public:
        MongoCursorOn(mongoc_client_pool_t* pool, const std::string& db, const std::string& name)
            : client_(pool), collection_(mongoc_client_get_collection(client_.get(), db.c_str(), name.c_str())) {}
        ~MongoCursorOn() override {
            if (cursor_ != nullptr) mongoc_cursor_destroy(cursor_);
            if (collection_ != nullptr) mongoc_collection_destroy(collection_);
        }
        UltraDbResult Start(const bson_t* query, const bson_t* opts) {
            cursor_ = mongoc_collection_find_with_opts(collection_, query, opts, nullptr);
            bson_error_t e;
            // A bad option shows at once; a server error with the first page.
            if (mongoc_cursor_error(cursor_, &e)) return Fail(e, "the find failed");
            return UltraDbResult::Ok();
        }
        UltraDbResult Fetch(size_t maxDocuments, std::vector<std::string>& out, bool& exhausted) override {
            out.clear();
            exhausted = done_;
            if (done_) return UltraDbResult::Ok();
            const bson_t* doc = nullptr;
            while (out.size() < maxDocuments && mongoc_cursor_next(cursor_, &doc)) out.push_back(ToJson(doc));
            if (out.size() < maxDocuments) {
                bson_error_t e;
                if (mongoc_cursor_error(cursor_, &e)) return Fail(e, "reading the documents failed");
                done_ = true;
            }
            exhausted = done_;
            return UltraDbResult::Ok();
        }

    private:
        PooledClient client_;
        mongoc_collection_t* collection_;
        mongoc_cursor_t* cursor_ = nullptr;
        bool done_ = false;
    };

    // True when a stage of the wrapped pipeline writes ($out, $merge).
    static bool Writes(const bson_t* wrapped) {
        bson_iter_t iter, stages;
        if (!bson_iter_init_find(&iter, wrapped, "pipeline") || !bson_iter_recurse(&iter, &stages)) return false;
        while (bson_iter_next(&stages)) {
            bson_iter_t stage;
            if (!bson_iter_recurse(&stages, &stage)) continue;
            while (bson_iter_next(&stage)) {
                const std::string key = bson_iter_key(&stage);
                if (key == "$out" || key == "$merge") return true;
            }
        }
        return false;
    }

    // The commands a read-only connection may send: they read.
    static bool IsReadCommand(const std::string& name, const bson_t* cmd) {
        static const std::set<std::string> reads = {
            "ping", "hello", "ismaster", "buildinfo", "serverstatus", "dbstats", "collstats", "count", "distinct",
            "find", "listcollections", "listindexes", "listdatabases", "connectionstatus", "hostinfo", "getparameter",
            "explain", "getlog", "currentop", "validate", "datasize", "replsetgetstatus", "getcmdlineopts",
        };
        if (name == "aggregate") return !Writes(cmd);   // {"aggregate": c, "pipeline": [...]}
        return reads.count(name) != 0;
    }

    // The operations running now ($currentOp), those of every user with
    // `allUsers` (needs inprog) or the asker's own; the aggregate asking is
    // tagged `own`, so it can tell itself apart.
    UltraDbResult CurrentOps(mongoc_client_t* client, bool allUsers, const std::string& own, std::vector<Doc>& out) {
        out.clear();
        mongoc_database_t* admin = mongoc_client_get_database(client, "admin");
        Doc pipeline(BCON_NEW("pipeline", "[", "{", "$currentOp", "{", "allUsers", BCON_BOOL(allUsers),
                              "idleConnections", BCON_BOOL(false), "}", "}", "]"));
        Doc opts(BCON_NEW("comment", BCON_UTF8(own.c_str())));
        mongoc_cursor_t* cursor = mongoc_database_aggregate(admin, pipeline.get(), opts.get(), nullptr);
        const bson_t* doc = nullptr;
        while (mongoc_cursor_next(cursor, &doc)) out.emplace_back(bson_copy(doc));
        bson_error_t e;
        const bool failed = mongoc_cursor_error(cursor, &e);
        mongoc_cursor_destroy(cursor);
        mongoc_database_destroy(admin);
        if (failed) return Fail(e, "reading the running operations failed");
        return UltraDbResult::Ok();
    }

    // This connection's operations: those carrying its comment.
    UltraDbResult OwnOperations(mongoc_client_t* client, std::vector<int64_t>& out) {
        out.clear();
        std::vector<Doc> ops;
        UltraDbResult r = CurrentOps(client, false, tag_ + ":cancel", ops);
        if (!r) return r;
        for (const Doc& op : ops)
            if (StringAt(op.get(), "command.comment") == tag_) out.push_back(NumberAt(op.get(), "opid"));
        return UltraDbResult::Ok();
    }

    // The top-level fields a sample of the collection's documents hold, as
    // columns: each with the BSON types seen ("string", "int | long"),
    // nullable when a document lacks it or holds null.
    static void SampleFields(mongoc_collection_t* coll, std::vector<UltraDbColumnSchema>& out) {
        Doc opts(BCON_NEW("limit", BCON_INT64(100)));
        Doc all(bson_new());
        mongoc_cursor_t* cursor = mongoc_collection_find_with_opts(coll, all.get(), opts.get(), nullptr);
        struct Field { std::vector<std::string> types; std::set<UltraDbType> values; int64_t seen = 0; bool null = false; };
        std::vector<std::string> order;
        std::map<std::string, Field> fields;
        int64_t documents = 0;
        const bson_t* doc = nullptr;
        while (mongoc_cursor_next(cursor, &doc)) {
            ++documents;
            bson_iter_t iter;
            if (!bson_iter_init(&iter, doc)) continue;
            while (bson_iter_next(&iter)) {
                const std::string key = bson_iter_key(&iter);
                auto found = fields.find(key);
                if (found == fields.end()) {
                    order.push_back(key);
                    found = fields.emplace(key, Field{}).first;
                }
                Field& f = found->second;
                ++f.seen;
                const bson_type_t type = bson_iter_type(&iter);
                if (type == BSON_TYPE_NULL) { f.null = true; continue; }
                const char* name = TypeName(type);
                if (std::find(f.types.begin(), f.types.end(), name) == f.types.end()) f.types.push_back(name);
                f.values.insert(ValueType(type));
            }
        }
        mongoc_cursor_destroy(cursor);
        for (const std::string& key : order) {
            const Field& f = fields[key];
            UltraDbColumnSchema c;
            c.name = key;
            for (size_t i = 0; i < f.types.size(); ++i) c.declaredType += (i ? " | " : "") + f.types[i];
            c.valueType = f.values.size() == 1 ? *f.values.begin() : UltraDbType::Text;
            c.nullable = key != "_id" && (f.null || f.seen < documents);
            out.push_back(std::move(c));
        }
    }

    static const char* TypeName(bson_type_t type) {
        switch (type) {
            case BSON_TYPE_DOUBLE: return "double";
            case BSON_TYPE_UTF8: return "string";
            case BSON_TYPE_DOCUMENT: return "object";
            case BSON_TYPE_ARRAY: return "array";
            case BSON_TYPE_BINARY: return "binData";
            case BSON_TYPE_OID: return "objectId";
            case BSON_TYPE_BOOL: return "bool";
            case BSON_TYPE_DATE_TIME: return "date";
            case BSON_TYPE_REGEX: return "regex";
            case BSON_TYPE_INT32: return "int";
            case BSON_TYPE_TIMESTAMP: return "timestamp";
            case BSON_TYPE_INT64: return "long";
            case BSON_TYPE_DECIMAL128: return "decimal";
            default: return "other";
        }
    }

    // How a field's values come back in a document's JSON, for a grid.
    static UltraDbType ValueType(bson_type_t type) {
        switch (type) {
            case BSON_TYPE_BOOL: return UltraDbType::Boolean;
            case BSON_TYPE_INT32: case BSON_TYPE_INT64: return UltraDbType::Int;
            case BSON_TYPE_DOUBLE: return UltraDbType::Double;
            case BSON_TYPE_BINARY: return UltraDbType::Blob;
            default: return UltraDbType::Text;
        }
    }

    mongoc_client_pool_t* pool_;
    UltraDbConnectionConfig config_;   // the vault key, never the password
    std::string tag_;                  // the comment every operation carries
};

// ===== DRIVER =====

class MongoDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "MongoDB (libmongoc)"; }
    std::vector<std::string> GetDriverIds() const override { return { "mongodb", "mongo" }; }
    int DefaultPort() const override { return 27017; }

    // Through an SSH tunnel: one server, reached directly - a replica set's
    // other members, as the first names them, are not on the tunnel. Its
    // certificate is checked against 127.0.0.1, so a verified connection
    // needs a certificate naming that address.
    UltraDbResult ThroughTunnel(UltraDbConnectionConfig& config, int localPort) const override {
        const auto srv = config.options.find("srv");
        if (config.host.find(',') != std::string::npos || (srv != config.options.end() && srv->second != "false"))
            return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                        "a replica set or a mongodb+srv address cannot be reached through one SSH tunnel",
                                        kDriverId);
        config.host = "127.0.0.1";
        config.port = localPort;
        config.options["direct_connection"] = "true";
        return UltraDbResult::Ok();
    }

    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig& config, UltraDbResult& error) override {
        mongoc_client_pool_t* pool = OpenPool(config, error);
        if (pool == nullptr) return nullptr;
        std::unique_ptr<MongoConnection> conn(new MongoConnection(pool, config));
        error = conn->Ping();
        if (!error) return nullptr;
        return conn;
    }
};

#undef ULTRADB_MONGO_COLLECTION

} // namespace

namespace ultradb_internal {

IUltraDbDriverPlugin* BuiltinMongoDriver() {
    static MongoDriver driver;
    static std::once_flag once;
    std::call_once(once, [] {
        // mongoc_init is not thread-safe; done once, before any connection.
        mongoc_init();
        UltraDatabase_RegisterDriver(&driver);
    });
    return &driver;
}

} // namespace ultradb_internal

#else  // !ULTRADATABASE_HAS_MONGO

namespace ultradb_internal {

// Built without libmongoc: there is no driver, which a "mongodb" connection
// is then told plainly.
IUltraDbDriverPlugin* BuiltinMongoDriver() { return nullptr; }

} // namespace ultradb_internal

#endif

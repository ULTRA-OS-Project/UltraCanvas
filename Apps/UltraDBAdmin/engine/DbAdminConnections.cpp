// Apps/UltraDBAdmin/engine/DbAdminConnections.cpp
// Version: 0.11.0 - DuckDB files
// Version: 0.10.0 - a MongoDB connection through a relay keeps to its own sessions: the relay offers one database
// Version: 0.9.0 - the texts in the person's language (Tr / TrF / TrN)
// Version: 0.8.0 - SearchName / RegisterSearch; RegisterDatabaseReads
// Version: 0.7.0 - BrowseName, registered and closed with the others
// Version: 0.6.0 - SQL Server connections (EngineOf)
// Version: 0.5.0 - relay connections (UltraDatabaseRelay.h); without a vault, secrets in memory
// Version: 0.4.0 - SSH tunnels: the bastion in the list, its secrets in the vault
// Version: 0.3.0 - EngineOf
// Version: 0.2.0 - auto-commit per connection
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminConnections.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#if !defined(ULTRADBADMIN_NO_VAULT)
#include <UltraVault/UltraVault.h>
#include <UltraVault/UltraVaultDeviceKeyVault.h>
#endif
#include <UltraDatabase/UltraDatabaseDuckdb.h>
#include <UltraLocalisation/UltraLocalisation.h>

#include <algorithm>
#include <map>
#include <mutex>
#include <cstdio>
#include <filesystem>
#include <random>
#include <system_error>

using UltraCanvas::JSONValue;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

namespace UltraDBAdmin {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

const char* const kFileName   = "connections.json";
const char* const kKeyPrefix  = "dbadmin.connection.";
const int         kFileFormat = 1;

const char* TlsName(UltraDbTls tls) {
    switch (tls) {
        case UltraDbTls::Disable:    return "disable";
        case UltraDbTls::Prefer:     return "prefer";
        case UltraDbTls::Require:    return "require";
        case UltraDbTls::VerifyFull: return "verify-full";
    }
    return "verify-full";
}

UltraDbTls TlsFromName(const std::string& name) {
    if (name == "disable") return UltraDbTls::Disable;
    if (name == "prefer")  return UltraDbTls::Prefer;
    if (name == "require") return UltraDbTls::Require;
    return UltraDbTls::VerifyFull;   // also what an unknown word falls back to
}

JSONValue ToJson(const ConnectionSpec& s) {
    JSONValue o = JSONValue::MakeObject();
    o.Set("id", s.id);
    o.Set("name", s.name);
    o.Set("driver", s.driver);
    o.Set("database", s.database);
    o.Set("host", s.host);
    o.Set("port", s.port);
    o.Set("user", s.user);
    o.Set("hasPassword", s.hasPassword);
    o.Set("tls", TlsName(s.tls));
    o.Set("readOnly", s.readOnly);
    o.Set("production", s.production);
    o.Set("autoCommit", s.autoCommit);
    if (s.IsRelay()) o.Set("relayEngine", s.relayEngine);
    if (s.driver == "duckdb") {
        o.Set("duckdbLibrary", s.duckdbLibrary);
        o.Set("duckdbFiles", s.duckdbFiles);
    }
    if (s.UsesTunnel()) {
        o.Set("sshHost", s.sshHost);
        o.Set("sshPort", s.sshPort);
        o.Set("sshUser", s.sshUser);
        o.Set("sshAuth", s.sshAuth);
        o.Set("hasSshSecret", s.hasSshSecret);
        o.Set("hasSshPassphrase", s.hasSshPassphrase);
        o.Set("sshHostKey", s.sshHostKey);
    }
    return o;
}

ConnectionSpec FromJson(const JSONValue& o) {
    ConnectionSpec s;
    s.id          = o["id"].GetString();
    s.name        = o["name"].GetString();
    s.driver      = o["driver"].GetString("sqlite");
    s.database    = o["database"].GetString();
    s.host        = o["host"].GetString();
    s.port        = static_cast<int>(o["port"].GetInteger(0));
    s.user        = o["user"].GetString();
    s.hasPassword = o["hasPassword"].GetBoolean(false);
    s.tls         = TlsFromName(o["tls"].GetString("verify-full"));
    s.readOnly    = o["readOnly"].GetBoolean(false);
    s.production  = o["production"].GetBoolean(false);
    s.autoCommit  = o["autoCommit"].GetBoolean(false);
    s.sshHost          = o["sshHost"].GetString();
    s.sshPort          = static_cast<int>(o["sshPort"].GetInteger(0));
    s.sshUser          = o["sshUser"].GetString();
    s.sshAuth          = o["sshAuth"].GetString("agent");
    s.hasSshSecret     = o["hasSshSecret"].GetBoolean(false);
    s.hasSshPassphrase = o["hasSshPassphrase"].GetBoolean(false);
    s.sshHostKey       = o["sshHostKey"].GetString();
    s.relayEngine      = o["relayEngine"].GetString();
    s.duckdbLibrary    = o["duckdbLibrary"].GetString();
    s.duckdbFiles      = o["duckdbFiles"].GetBoolean(false);
    return s;
}

// The vault entries of one connection, after kKeyPrefix: the database
// password under its id, the SSH secrets beside it.
std::string SshSecretId(const std::string& id) { return id + ".ssh"; }
std::string SshPassphraseId(const std::string& id) { return id + ".ssh-passphrase"; }

// The secrets, by their full key (kKeyPrefix + entry): in UltraVault, or -
// built without one - in memory for the session.
#if defined(ULTRADBADMIN_NO_VAULT)
std::mutex& SecretsMutex() { static std::mutex m; return m; }
std::map<std::string, std::string>& Secrets() { static std::map<std::string, std::string> s; return s; }
bool SecretPut(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(SecretsMutex());
    Secrets()[key] = value;
    return true;
}
void SecretDelete(const std::string& key) {
    std::lock_guard<std::mutex> lock(SecretsMutex());
    Secrets().erase(key);
}
bool SecretGet(const std::string& key, std::string& out) {
    std::lock_guard<std::mutex> lock(SecretsMutex());
    const auto it = Secrets().find(key);
    if (it == Secrets().end()) return false;
    out = it->second;
    return true;
}
#else
bool SecretGet(const std::string& key, std::string& out) {
    UltraVault::SecretValue secret;
    if (!UltraVault::Get(key, secret)) return false;
    out.assign(secret.bytes.begin(), secret.bytes.end());
    volatile uint8_t* b = secret.bytes.data();
    for (size_t i = 0; i < secret.bytes.size(); ++i) b[i] = 0;
    return true;
}
#endif

} // namespace

std::string RegisteredName(const ConnectionSpec& spec) {
    return "ultradbadmin." + spec.id;
}

std::string ConsoleName(const ConnectionSpec& spec) {
    return RegisteredName(spec) + ".console";
}

std::string BrowseName(const ConnectionSpec& spec) {
    return RegisteredName(spec) + ".browse";
}

std::string SearchName(const ConnectionSpec& spec) {
    return RegisteredName(spec) + ".search";
}

std::string DatabaseSessionName(const ConnectionSpec& spec, const std::string& database) {
    return RegisteredName(spec) + ".db." + database;
}

std::string ConnectionIdOf(const std::string& registeredName) {
    static const std::string prefix = "ultradbadmin.";
    if (registeredName.rfind(prefix, 0) != 0) return std::string();
    // An id holds no dot ("c" and hex digits): what follows one is the
    // session's - ".console", ".browse", ".search", ".db.<database>" (and
    // its ".browse"; a MongoDB database's name holds no dot either).
    std::string id = registeredName.substr(prefix.size());
    const size_t dot = id.find('.');
    if (dot != std::string::npos) id.resize(dot);
    return id;
}

SqlEngine EngineOf(const ConnectionSpec& spec) {
    return spec.IsSqlite()      ? SqlEngine::Sqlite
           : spec.IsMysql()     ? SqlEngine::MySql
           : spec.IsSqlServer() ? SqlEngine::SqlServer
           : spec.IsDuckdb()    ? SqlEngine::DuckDb
                                : SqlEngine::Postgres;
}

std::string Describe(const ConnectionSpec& spec) {
    if (spec.IsRelay()) return TrF("{0} on {1}", spec.database, spec.host);
    if (spec.IsFileEngine()) {
        const std::string file = PathToUtf8(PathFromUtf8(spec.database).filename());
        return file.empty() ? spec.database : file;
    }
    std::string text;
    if (!spec.user.empty()) text += spec.user + "@";
    text += spec.host.empty() ? std::string("localhost") : spec.host;
    if (spec.port > 0) text += ":" + std::to_string(spec.port);
    text += "/" + spec.database;
    if (spec.UsesTunnel())
        text = TrF("{0} via {1}", text,
                   (spec.sshUser.empty() ? std::string() : spec.sshUser + "@") + spec.sshHost +
                       (spec.sshPort > 0 && spec.sshPort != 22 ? ":" + std::to_string(spec.sshPort) : std::string()));
    return text;
}

ConnectionStore::ConnectionStore() = default;
ConnectionStore::~ConnectionStore() = default;

bool ConnectionStore::Open(const std::string& directory, std::string& error) {
    namespace fs = std::filesystem;
    file_ = PathToUtf8(PathFromUtf8(directory) / kFileName);
    specs_.clear();
    std::error_code ec;
    if (fs::exists(PathFromUtf8(file_), ec)) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue root = UltraCanvas::JSON::ParseFile(file_, &parsed);
        if (!parsed.errorMessage.empty()) {
            error = TrF("cannot read {0}: {1}", file_, parsed.errorMessage);
            return false;
        }
        for (const JSONValue& item : root["connections"].GetElements()) {
            ConnectionSpec spec = FromJson(item);
            if (!spec.id.empty()) specs_.push_back(std::move(spec));
        }
    }
#if defined(ULTRADBADMIN_NO_VAULT)
    memoryVault_ = true;
#else
    // The vault: an encrypted file in a directory of its own, unlocked by a
    // device key next to it (no prompt), as UltraMail and UltraPress keep theirs.
    vault_ = std::make_unique<UltraVault::DeviceKeyVault>(
        PathToUtf8(PathFromUtf8(directory) / "vault"),
        UltraVault::DeviceKeyVaultProfile{"dbadmin.vault", kKeyPrefix});
    if (!vault_->TryAutoUnlock()) {
        error = TrF("cannot open the password vault: {0}",
                    UltraVault::DeviceKeyVault::DescribeUnlockStatus(vault_->GetLastUnlockStatus()));
        return false;
    }
#endif
    return true;
}

void ConnectionStore::OpenInMemory() {
    file_.clear();
    specs_.clear();
    memoryVault_ = true;
#if !defined(ULTRADBADMIN_NO_VAULT)
    vault_.reset();
    UltraVault::Initialize();   // the memory backend, unless the process already has one
#endif
}

const ConnectionSpec* ConnectionStore::Find(const std::string& id) const {
    for (const auto& s : specs_) if (s.id == id) return &s;
    return nullptr;
}

std::string ConnectionStore::NewId() {
    std::random_device device;
    std::mt19937_64 generator((static_cast<uint64_t>(device()) << 32) ^ device());
    char text[24];
    std::snprintf(text, sizeof(text), "c%016llx",
                  static_cast<unsigned long long>(generator()));
    return text;
}

std::string ConnectionStore::Put(ConnectionSpec spec, const std::string& password,
                                 bool clearPassword, std::string& error) {
    SecretChanges secrets;
    secrets.password = password;
    secrets.clearPassword = clearPassword;
    return Put(std::move(spec), secrets, error);
}

std::string ConnectionStore::Put(ConnectionSpec spec, const SecretChanges& secrets, std::string& error) {
    if (spec.id.empty()) spec.id = NewId();
    // One vault entry: stored, removed or left as it is; `has` follows.
    enum class Secret { Password, SshSecret, SshPassphrase };
    auto change = [&](const std::string& id, const std::string& value, bool clear, bool& has, Secret what) {
        if (!value.empty()) {
#if defined(ULTRADBADMIN_NO_VAULT)
            const bool stored = SecretPut(kKeyPrefix + id, value);
#else
            const bool stored = vault_ ? vault_->Store(id, value)
                                       : UltraVault::Put(kKeyPrefix + id, UltraVault::SecretValue::FromString(value)).IsOk();
#endif
            if (!stored) {
                error = what == Secret::Password    ? Tr("the password could not be stored in the vault")
                        : what == Secret::SshSecret ? Tr("the SSH password or key could not be stored in the vault")
                                                    : Tr("the SSH key's passphrase could not be stored in the vault");
                return false;
            }
            has = true;
        } else if (clear) {
#if defined(ULTRADBADMIN_NO_VAULT)
            SecretDelete(kKeyPrefix + id);
#else
            if (vault_) vault_->Remove(id);
            else UltraVault::Delete(kKeyPrefix + id);
#endif
            has = false;
        }
        return true;
    };
    // No tunnel: no SSH secrets kept for one.
    const bool tunnel = spec.UsesTunnel();
    if (!change(spec.id, secrets.password, secrets.clearPassword, spec.hasPassword, Secret::Password) ||
        !change(SshSecretId(spec.id), tunnel ? secrets.sshSecret : std::string(),
                tunnel ? secrets.clearSshSecret : spec.hasSshSecret, spec.hasSshSecret, Secret::SshSecret) ||
        !change(SshPassphraseId(spec.id), tunnel ? secrets.sshPassphrase : std::string(),
                tunnel ? secrets.clearSshPassphrase : spec.hasSshPassphrase, spec.hasSshPassphrase,
                Secret::SshPassphrase))
        return std::string();
    auto it = std::find_if(specs_.begin(), specs_.end(),
                           [&](const ConnectionSpec& s) { return s.id == spec.id; });
    if (it != specs_.end()) *it = spec;
    else specs_.push_back(spec);
    if (!Save(error)) return std::string();
    return spec.id;
}

namespace {

// Close the per-database sessions of `spec` (RegisterDatabase's).
void CloseDatabaseSessions(const ConnectionSpec& spec) {
    const std::string prefix = RegisteredName(spec) + ".db.";
    for (const std::string& name : UltraDb_ListConnections())
        if (name.rfind(prefix, 0) == 0) UltraDb_CloseConnection(name);
}

} // namespace

bool ConnectionStore::Remove(const std::string& id, std::string& error) {
    auto it = std::find_if(specs_.begin(), specs_.end(),
                           [&](const ConnectionSpec& s) { return s.id == id; });
    if (it == specs_.end()) return true;
    for (const std::string& entry : {id, SshSecretId(id), SshPassphraseId(id)}) {
#if defined(ULTRADBADMIN_NO_VAULT)
        SecretDelete(kKeyPrefix + entry);
#else
        if (vault_) vault_->Remove(entry);
        else UltraVault::Delete(kKeyPrefix + entry);
#endif
    }
    UltraDb_CloseConnection(RegisteredName(*it));
    UltraDb_CloseConnection(ConsoleName(*it));
    UltraDb_CloseConnection(BrowseName(*it));
    UltraDb_CloseConnection(SearchName(*it));
    CloseDatabaseSessions(*it);
    specs_.erase(it);
    return Save(error);
}

namespace {

// One session of `spec`, registered under `name`; on `database` when it is
// given, signed in where the spec signs in.
UltraDbResult RegisterSession(const ConnectionSpec& spec, const std::string& name,
                              const std::string& database = std::string()) {
    UltraDbConnectionConfig cfg;
    cfg.name     = name;
    if (spec.IsRelay()) {
        // The relay holds the database's password; the app holds only the
        // token, which goes with the registration (the relay driver reads
        // no vault).
        cfg.driver = "relay";
        cfg.host = spec.host;
        cfg.database = spec.database;
        std::string token;
        if (spec.hasPassword && SecretGet(kKeyPrefix + spec.id, token)) cfg.options["relay_token"] = token;
        return UltraDb_RegisterConnection(cfg);
    }
    cfg.driver   = spec.driver;
    cfg.database = spec.database;
    cfg.host     = spec.host;
    cfg.port     = spec.port;
    cfg.user     = spec.user;
    cfg.tls      = spec.tls;
    cfg.readOnly = spec.readOnly;
    if (spec.driver == "duckdb") {
        // Each session of plain ":memory:" would be a database of its own.
        if (spec.database == ":memory:") cfg.database += spec.id;
        if (spec.duckdbFiles) cfg.options["enable_external_access"] = "true";
    }
    // Only the vault key travels; the driver reads the password itself.
    if (spec.hasPassword) cfg.credentials = std::string("vault:") + kKeyPrefix + spec.id;
    if (spec.UsesTunnel()) {
        cfg.options["ssh_host"] = spec.sshHost;
        if (spec.sshPort > 0) cfg.options["ssh_port"] = std::to_string(spec.sshPort);
        if (!spec.sshUser.empty()) cfg.options["ssh_user"] = spec.sshUser;
        if (spec.hasSshSecret) cfg.options["ssh_credentials"] = std::string("vault:") + kKeyPrefix + SshSecretId(spec.id);
        if (spec.hasSshPassphrase)
            cfg.options["ssh_key_passphrase"] = std::string("vault:") + kKeyPrefix + SshPassphraseId(spec.id);
        if (!spec.sshHostKey.empty()) cfg.options["ssh_host_key"] = spec.sshHostKey;
    }
    if (!database.empty() && database != spec.database) {
        cfg.options["auth_source"] = spec.database.empty() ? std::string("admin") : spec.database;
        cfg.database = database;
    }
    return UltraDb_RegisterConnection(cfg);
}

} // namespace

UltraDbResult ConnectionStore::Register(const ConnectionSpec& spec) const {
    CloseDatabaseSessions(spec);
    if (spec.driver == "duckdb" && UltraDb_DuckdbVersion().empty()) {
        // One library serves the whole program: the one this connection
        // names, else one another does, else what the driver finds.
        std::string library = spec.duckdbLibrary;
        for (const ConnectionSpec& other : specs_)
            if (library.empty() && other.driver == "duckdb") library = other.duckdbLibrary;
        UltraDb_SetDuckdbLibrary(library);
    }
    UltraDbResult result = RegisterSession(spec, RegisteredName(spec));
    if (result) result = RegisterSession(spec, ConsoleName(spec));
    if (!result) return result;
    return RegisterSession(spec, BrowseName(spec));
}

UltraDbResult ConnectionStore::RegisterDatabase(const ConnectionSpec& spec, const std::string& database,
                                                std::string& name) const {
    if (database.empty() || database == spec.database || !spec.IsMongo() || spec.IsRelay()) {
        name = RegisteredName(spec);
        return UltraDbResult::Ok();
    }
    name = DatabaseSessionName(spec, database);
    if (UltraDb_HasConnection(name)) return UltraDbResult::Ok();
    return RegisterSession(spec, name, database);
}

UltraDbResult ConnectionStore::RegisterDatabaseReads(const ConnectionSpec& spec, const std::string& database,
                                                     std::string& name) const {
    if (database.empty() || database == spec.database || !spec.IsMongo() || spec.IsRelay()) {
        name = BrowseName(spec);
        return UltraDbResult::Ok();
    }
    name = DatabaseSessionName(spec, database) + ".browse";
    if (UltraDb_HasConnection(name)) return UltraDbResult::Ok();
    return RegisterSession(spec, name, database);
}

UltraDbResult ConnectionStore::RegisterSearch(const ConnectionSpec& spec, std::string& name) const {
    name = SearchName(spec);
    return RegisterSession(spec, name);
}

bool ConnectionStore::Save(std::string& error) const {
    if (file_.empty()) return true;   // in memory
    JSONValue root = JSONValue::MakeObject();
    root.Set("format", kFileFormat);
    JSONValue list = JSONValue::MakeArray();
    for (const auto& s : specs_) list.Append(ToJson(s));
    root.Set("connections", std::move(list));
    UltraCanvas::JSONSerializeOptions options;
    options.pretty = true;
    // Written beside and renamed over, so a crash mid-write leaves the old list.
    const std::string temp = file_ + ".tmp";
    if (!UltraCanvas::JSON::SerializeToFile(temp, root, options)) {
        error = TrF("cannot write {0}", temp);
        return false;
    }
    std::error_code ec;
    std::filesystem::rename(PathFromUtf8(temp), PathFromUtf8(file_), ec);
    if (ec) {
        error = TrF("cannot replace {0}: {1}", file_, ec.message());
        return false;
    }
    return true;
}

} // namespace UltraDBAdmin

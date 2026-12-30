// Apps/UltraDBAdmin/engine/DbAdminConnections.h
// The connections UltraDBAdmin knows: kept in connections.json in its data
// directory, never with a password in it. A password goes into the app's own
// vault (UltraVault::DeviceKeyVault, encrypted at rest) under a key made from
// the connection's id, and the connection hands UltraDatabase only that key -
// the PostgreSQL and MySQL drivers read it from the vault when they connect.
// A server behind a bastion is reached through an SSH tunnel: the bastion,
// its user and its host key (the fingerprint the user trusted) are kept in
// the list; the SSH password or private key, and the key's passphrase, in
// the vault beside the database password (UltraDatabaseTunnel.h).
// Version: 0.9.0 - DuckDB files: IsDuckdb, IsFileEngine; their library and whether SQL reaches other files
// Version: 0.8.0 - MongoDB through a relay (relayEngine "mongodb"): IsMongo; its one database
// Version: 0.7.1 - BrowseName's comment: the tree's reads are on it too
// Version: 0.7.0 - SearchName and RegisterSearch: Search on a session of its own while it runs;
//                  RegisterDatabaseReads: the Documents tab's pages beside its writes
// Version: 0.6.0 - BrowseName: Browse's pages on a session of their own
// Version: 0.5.0 - Microsoft SQL Server and MongoDB connections; IsSqlServer, IsMongo
// Version: 0.4.0 - SSH tunnels
// Version: 0.3.0 - MySQL / MariaDB connections; EngineOf
// Version: 0.2.0 - auto-commit per connection
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "DbAdminEngine.h"

#include <UltraDatabase/UltraDatabase.h>

#include <memory>
#include <string>
#include <vector>

#if !defined(ULTRADBADMIN_NO_VAULT)
namespace UltraVault { class DeviceKeyVault; }
#endif

namespace UltraDBAdmin {

struct ConnectionSpec {
    std::string id;                 // generated; ASCII, so it can name a vault key
    std::string name;               // what the tree shows
    std::string driver = "sqlite";  // "sqlite", "postgresql", "mysql" (MariaDB too), "sqlserver" or "mongodb"
    std::string database;           // SQLite: the file; a server: the database
    std::string host;               // a server only; a socket directory (PostgreSQL) or socket file (MySQL) works too
    int         port = 0;           // 0: the driver's default
    std::string user;
    bool        hasPassword = false;   // a password is in the vault for this id
    UltraDbTls  tls = UltraDbTls::VerifyFull;
    bool        readOnly = false;
    bool        production = false;    // shown in red, so a slip is visible
    // Browse writes a row change as soon as it is made, as phpMyAdmin does,
    // instead of staging it for Commit. A deletion and anything on a
    // production connection still ask first.
    bool        autoCommit = false;
    // Through an SSH tunnel, when sshHost is set; host and port are then the
    // database's as the bastion reaches it.
    std::string sshHost;
    int         sshPort = 0;            // 0: 22
    std::string sshUser;
    std::string sshAuth = "agent";      // "agent" (the SSH agent, then the default keys), "password", "key"
    bool        hasSshSecret = false;   // the SSH password or private key is in the vault
    bool        hasSshPassphrase = false;
    std::string sshHostKey;             // "SHA256:..." trusted; "" until the user trusts one
    // Through an UltraDBAdmin relay, when driver is "relay"
    // (UltraDatabaseRelay.h): `host` is the relay's address, `database` the
    // name of a connection it offers, the token kept where a password is, and
    // this the engine behind it - whose SQL the app writes.
    std::string relayEngine;            // "sqlite", "postgresql", "mysql", "duckdb" or "mongodb"
    // DuckDB, a file as SQLite's is: its library, where the app is not to
    // look for one itself (UltraDatabaseDuckdb.h), and whether SQL may read
    // and write other files - CSV, Parquet - and load extensions.
    std::string duckdbLibrary;
    bool        duckdbFiles = false;

    bool UsesTunnel() const { return !sshHost.empty(); }
    bool IsRelay() const { return driver == "relay"; }
    // The dialect, through a relay the engine's behind it.
    bool IsSqlite() const {
        return driver == "sqlite" || driver == "sqlite3" || (IsRelay() && relayEngine == "sqlite");
    }
    bool IsMysql() const {
        return driver == "mysql" || driver == "mariadb" || (IsRelay() && relayEngine == "mysql");
    }
    bool IsSqlServer() const { return driver == "sqlserver" || driver == "mssql"; }
    bool IsDuckdb() const { return driver == "duckdb" || (IsRelay() && relayEngine == "duckdb"); }
    // One file is the whole database, behind a relay too.
    bool IsFileEngine() const { return IsSqlite() || IsDuckdb(); }
    // A document database: no SQL, no tables - its collections are shown
    // in the document view (DbAdminDocuments.h). Through a relay too, where
    // the relay offers one database of the server.
    bool IsMongo() const {
        return driver == "mongodb" || driver == "mongo" || (IsRelay() && relayEngine == "mongodb");
    }
    // A file on this computer, not a server or a relay.
    bool IsLocalFile() const { return driver == "sqlite" || driver == "sqlite3" || driver == "duckdb"; }
};

// The dialect `spec` speaks; a MongoDB connection speaks none (IsMongo) and
// gets Postgres here, which nothing SQL is asked of.
SqlEngine EngineOf(const ConnectionSpec& spec);

// The name a spec is registered under in UltraDatabase: the session
// Structure's changes, the edits, the operations and the Relations, Routines
// and Server tabs use, in the window's job queue.
std::string RegisteredName(const ConnectionSpec& spec);

// A session of Browse's own: its pages and its row count, and the tree's
// schemas and tables and a table's description, run on UltraDatabase's
// workers (UltraDb_RunAsync) in this session's line. On a
// session of its own a page never runs inside a transaction of the window's
// - an edit being saved, an import - a page no longer wanted is cancelled
// without stopping anything else, and a long operation does not hold up
// paging. A MongoDB connection's Documents tab reads its pages here too
// (ConnectionStore::RegisterDatabaseReads).
std::string BrowseName(const ConnectionSpec& spec);

// Search's session, registered while a search runs (ConnectionStore::
// RegisterSearch) and closed when it ends: its queries - one per table, on
// UltraDatabase's workers - hold up no page, and Stop cancels the table being
// searched now without touching another session.
std::string SearchName(const ConnectionSpec& spec);

// A second session to the same database, the SQL console's own. A script
// that runs for minutes holds its session (the drivers serialise each
// connection), so on a session of its own it never holds up the tree or a
// Browse page - and Stop cancels exactly the console's statement.
std::string ConsoleName(const ConnectionSpec& spec);

// A MongoDB connection's session on `database`, another database of the same
// server: the document calls work on a session's own database
// (ConnectionStore::RegisterDatabase). The spec's own database is
// RegisteredName.
std::string DatabaseSessionName(const ConnectionSpec& spec, const std::string& database);

// The connection id a registered name - RegisteredName's, ConsoleName's,
// BrowseName's, SearchName's or DatabaseSessionName's (with its ".browse") -
// is for; "" for a name that is not the app's. The SQL log's filter.
std::string ConnectionIdOf(const std::string& registeredName);

// A one-line description for the tree's tooltip and the window title:
// "notes.db", "alice@db.example.com:5432/crm" or, through a tunnel,
// "alice@db.internal/crm via deploy@bastion.example.com"; through a relay
// "crm on wss://db.example.com/relay".
std::string Describe(const ConnectionSpec& spec);

class ConnectionStore {
public:
    ConnectionStore();
    ~ConnectionStore();

    // Read `directory`/connections.json and open the vault in
    // `directory`/vault. A missing file is an empty list, not an error.
    // Built without a vault (ULTRADBADMIN_NO_VAULT, the browser build) a
    // secret is kept in memory for the session only.
    bool Open(const std::string& directory, std::string& error);

    // Kept in memory only, with an in-memory vault - for tests.
    void OpenInMemory();

    const std::vector<ConnectionSpec>& All() const { return specs_; }
    const ConnectionSpec* Find(const std::string& id) const;

    // The secrets a Put changes in the vault: each stored when not empty,
    // removed when its clear flag is set, left alone otherwise.
    struct SecretChanges {
        std::string password;           // the database's
        bool clearPassword = false;
        std::string sshSecret;          // the SSH password, or a private key's text
        bool clearSshSecret = false;
        std::string sshPassphrase;      // the private key's passphrase
        bool clearSshPassphrase = false;
    };

    // Add (spec.id empty) or replace (same id) a connection and save the list.
    // `password` is stored in the vault when not empty; `clearPassword`
    // removes a stored one. Returns the id.
    std::string Put(ConnectionSpec spec, const std::string& password, bool clearPassword,
                    std::string& error);
    std::string Put(ConnectionSpec spec, const SecretChanges& secrets, std::string& error);

    // Forget a connection and its stored password, and close its sessions. A
    // query still running on one finishes first (UltraDatabase keeps a
    // connection until its last call returns).
    bool Remove(const std::string& id, std::string& error);

    // Register (or re-register) the spec with UltraDatabase under its names
    // (RegisteredName, ConsoleName, BrowseName), so they can be queried.
    // Opens none: the first query does. Re-registering is safe at any time: a
    // query running on the old settings finishes on them, and the next one
    // opens a session with the new.
    UltraDbResult Register(const ConnectionSpec& spec) const;

    // A MongoDB connection's session on another `database` of its server,
    // signed in where the connection signs in (its database, else admin),
    // registered once under DatabaseSessionName; `name` is the session's.
    // The spec's own database (or an empty one) is its RegisteredName, and
    // so is any through a relay, which offers its one database alone.
    // Register and Remove close these, so they follow the spec's settings.
    UltraDbResult RegisterDatabase(const ConnectionSpec& spec, const std::string& database, std::string& name) const;

    // Where the Documents tab reads `database`'s pages and counts, apart
    // from RegisterDatabase's session where it writes - as MongoDB cancels by
    // session, a page no longer wanted is stopped without stopping a save or
    // an import. The spec's own database: BrowseName; another:
    // DatabaseSessionName followed by ".browse", registered once and closed
    // with the others. Not a MongoDB connection: BrowseName.
    UltraDbResult RegisterDatabaseReads(const ConnectionSpec& spec, const std::string& database,
                                        std::string& name) const;

    // Registers SearchName with the spec's settings for a search about to
    // start; `name` is the session's. The caller closes it
    // (UltraDb_CloseConnection) when the search ends, so a connection holds
    // no fourth session to its database between searches; Remove closes it
    // too.
    UltraDbResult RegisterSearch(const ConnectionSpec& spec, std::string& name) const;

    // A new id: "c" followed by 16 hex digits of randomness.
    static std::string NewId();

private:
    bool Save(std::string& error) const;

    std::string file_;              // empty: in memory
    std::vector<ConnectionSpec> specs_;
#if !defined(ULTRADBADMIN_NO_VAULT)
    std::unique_ptr<UltraVault::DeviceKeyVault> vault_;
#endif
    bool memoryVault_ = false;
};

} // namespace UltraDBAdmin

// core/UltraDatabase/UltraDatabaseMssqlDriver.cpp
// The Microsoft SQL Server driver (driver ids "sqlserver" and "mssql"), over
// ODBC: Windows' own driver manager (odbc32), unixODBC elsewhere. Under it
// runs whichever SQL Server ODBC driver the machine has - Microsoft's "ODBC
// Driver 18 (or 17) for SQL Server" first, FreeTDS's after - or the one the
// connection names (options["odbc_driver"]). Azure SQL Database and Azure
// SQL Managed Instance are SQL Server to it.
//
// What it does for the callers' SQL to run unchanged:
//
//  1. **Parameters are bound, never written into the SQL.** ODBC takes `?`
//     as UltraDatabase writes it, so nothing is rewritten. Text travels as
//     UTF-16 (the wide ODBC calls) whatever the client's code page or
//     locale, which is what keeps Thai, CJK and emoji intact on Windows.
//  2. **Types.** The integer types come back as Int, bit as Boolean, float
//     and real as Double, binary / varbinary / rowversion as Blob; decimal,
//     numeric and money stay their exact text, and dates, times and
//     uniqueidentifier are their text as SQL Server writes them.
//  3. **TLS on by default and verified** (UltraDbTls::VerifyFull): Encrypt
//     with the certificate checked. FreeTDS cannot check a certificate from
//     a connection string, so with FreeTDS VerifyFull is refused - with a
//     message naming the way out - never quietly weakened.
//  4. **The password comes from UltraVault** and is not kept; with no user
//     the login is the operating system's (Windows authentication, or
//     Kerberos where the ODBC driver has it).
//  5. **Read only, enforced by the server.** SQL Server has no read-only
//     session, so a read-only connection runs every statement inside a
//     transaction it rolls back, and a statement that wrote anything - rows,
//     or a table it created - fails instead of reporting success.
//  6. **Scripts** are cut at GO lines, as sqlcmd cuts them
//     (UltraDatabaseMssqlSql.cpp); **cancelling** is SQLCancel, which ODBC
//     allows from another thread; a **cursor** streams from a session of its
//     own, so the connection stays free between pages.
//
// Built only when the build found ODBC (ULTRADATABASE_HAS_MSSQL); without it
// the driver is not registered, and a "sqlserver" connection says so.
// Version: 0.2.1 - a failed call with only 01000 records reports them (unixODBC's "Can't open lib")
// Version: 0.2.0 - row locks: UltraDb_RowLockSuffix is " FOR UPDATE", turned into table hints
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDatabase/UltraDatabaseCore.h"
#include "UltraDatabase/UltraDatabasePlugins.h"
#include "UltraDatabase/UltraDatabaseValue.h"

#include "UltraDatabaseInternal.h"

#if defined(ULTRADATABASE_HAS_MSSQL)

// The ODBC headers need the Windows types on Windows; nothing else of
// windows.h is used here.
#if defined(_WIN32)
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif
#include <sql.h>
#include <sqlext.h>
#include <sqlucode.h>

#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if defined(ULTRADATABASE_HAS_VAULT)
  #include "UltraVault/UltraVault.h"
#endif

static_assert(sizeof(SQLWCHAR) == 2, "the SQL Server driver needs a UTF-16 SQLWCHAR (unixODBC's default)");

namespace {

const char* const kDriverId = "sqlserver";

// ===== TEXT =====

std::u16string Wide(const std::string& utf8) {
    return UltraCanvas::PathUtf8Detail::Utf8ToUtf16<std::u16string>(utf8);
}

std::string Narrow(const SQLWCHAR* text, size_t units) {
    std::u16string wide(reinterpret_cast<const char16_t*>(text), units);
    return UltraCanvas::PathUtf8Detail::Utf16ToUtf8(wide);
}

SQLWCHAR* WidePtr(std::u16string& s) { return reinterpret_cast<SQLWCHAR*>(s.data()); }

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// ===== ERRORS =====

struct Diagnostic {
    std::string state;
    long native = 0;
    std::string message;
};

// Every record ODBC keeps for `handle`, first first. The driver names
// itself in brackets ahead of each message ("[Microsoft][ODBC Driver 18 for
// SQL Server][SQL Server]"); that is left out.
std::vector<Diagnostic> Diagnostics(SQLSMALLINT type, SQLHANDLE handle) {
    std::vector<Diagnostic> out;
    if (handle == SQL_NULL_HANDLE) return out;
    for (SQLSMALLINT i = 1; i < 32; ++i) {
        SQLWCHAR state[6] = {};
        SQLINTEGER native = 0;
        SQLWCHAR message[2048];
        SQLSMALLINT length = 0;
        const SQLRETURN r = SQLGetDiagRecW(type, handle, i, state, &native, message,
                                           static_cast<SQLSMALLINT>(sizeof(message) / sizeof(message[0])), &length);
        if (!SQL_SUCCEEDED(r)) break;
        Diagnostic d;
        d.state = Narrow(state, 5);
        d.native = native;
        const size_t units = std::min<size_t>(static_cast<size_t>(length), sizeof(message) / sizeof(message[0]) - 1);
        std::string text = Narrow(message, units);
        while (!text.empty() && text[0] == '[') {
            const size_t close = text.find(']');
            if (close == std::string::npos) break;
            text.erase(0, close + 1);
        }
        d.message = text;
        out.push_back(std::move(d));
    }
    return out;
}

UltraDbResultCode MapError(const Diagnostic& d) {
    if (d.state == "HY008") return UltraDbResultCode::Cancelled;
    if (d.state.rfind("08", 0) == 0) return UltraDbResultCode::ConnectionFailed;
    switch (d.native) {
        case 2627:   // a PRIMARY KEY or UNIQUE constraint
        case 2601:   // a unique index
        case 547:    // a FOREIGN KEY or CHECK constraint
        case 515:    // NULL into a NOT NULL column
            return UltraDbResultCode::ConstraintViolation;
        case 1205:   // chosen as the deadlock victim
        case 1222:   // lock request time-out
            return UltraDbResultCode::Busy;
        case 3617:   // the client sent an attention: cancelled
            return UltraDbResultCode::Cancelled;
        case 18456:  // login failed
        case 4060:   // cannot open the database the login asked for
            return UltraDbResultCode::ConnectionFailed;
        default:
            return UltraDbResultCode::QueryFailed;
    }
}

// The error ODBC recorded on `handle`, as UltraDbResult. The first record
// that is an error, not a message the server printed (state 01000), decides
// the code; every message goes into the text. A failed call with nothing
// but 01000 records still says what they say: unixODBC reports a driver it
// cannot load ("Can't open lib 'FreeTDS'") under that state.
UltraDbResult Fail(SQLSMALLINT type, SQLHANDLE handle, const std::string& context) {
    const std::vector<Diagnostic> all = Diagnostics(type, handle);
    const Diagnostic* first = nullptr;
    std::string text = context;
    for (const Diagnostic& d : all) {
        if (d.state == "01000" || d.state == "01S02") continue;   // PRINT output, an option changed
        if (first == nullptr) first = &d;
        text += ": " + d.message;
    }
    if (first == nullptr) {
        for (const Diagnostic& d : all)
            if (!d.message.empty()) text += ": " + d.message;
        if (text == context) text += " (the ODBC driver said no more)";
        return UltraDbResult::Error(UltraDbResultCode::Unknown, text, kDriverId);
    }
    UltraDbResult r = UltraDbResult::Error(MapError(*first), text, kDriverId);
    r.sqlState = first->state;
    return r;
}

// ===== THE ENVIRONMENT =====

// The process's one ODBC environment, made on first use and kept: every
// connection hangs off it, and freeing it under one would be fatal.
SQLHENV Environment() {
    static SQLHENV env = [] {
        SQLHENV e = SQL_NULL_HENV;
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &e))) return SQLHENV(SQL_NULL_HENV);
        SQLSetEnvAttr(e, SQL_ATTR_ODBC_VERSION, reinterpret_cast<SQLPOINTER>(static_cast<intptr_t>(SQL_OV_ODBC3)), 0);
        return e;
    }();
    return env;
}

// The SQL Server ODBC drivers the driver manager knows, by name.
std::vector<std::string> InstalledDrivers() {
    std::vector<std::string> names;
    SQLHENV env = Environment();
    if (env == SQL_NULL_HENV) return names;
    SQLUSMALLINT direction = SQL_FETCH_FIRST;
    for (int guard = 0; guard < 512; ++guard) {
        SQLWCHAR name[512];
        SQLWCHAR attrs[2048];
        SQLSMALLINT nameLength = 0, attrsLength = 0;
        const SQLRETURN r = SQLDriversW(env, direction, name, static_cast<SQLSMALLINT>(sizeof(name) / sizeof(name[0])),
                                        &nameLength, attrs, static_cast<SQLSMALLINT>(sizeof(attrs) / sizeof(attrs[0])),
                                        &attrsLength);
        if (!SQL_SUCCEEDED(r)) break;
        names.push_back(Narrow(name, std::min<size_t>(static_cast<size_t>(nameLength), 511)));
        direction = SQL_FETCH_NEXT;
    }
    return names;
}

enum class OdbcFlavour { Microsoft, FreeTds };

OdbcFlavour FlavourOf(const std::string& driverName) {
    const std::string lower = Lower(driverName);
    return lower.find("freetds") != std::string::npos || lower.find("tdsodbc") != std::string::npos
               ? OdbcFlavour::FreeTds
               : OdbcFlavour::Microsoft;
}

// The ODBC driver a connection uses: the one it names, else the best one
// installed - Microsoft's newest, FreeTDS, Windows' old built-in last.
bool ChooseOdbcDriver(const UltraDbConnectionConfig& config, std::string& name, std::string& error) {
    auto named = config.options.find("odbc_driver");
    if (named != config.options.end() && !named->second.empty()) {
        name = named->second;
        return true;
    }
    const std::vector<std::string> installed = InstalledDrivers();
    static const char* const preferred[] = {
        "ODBC Driver 18 for SQL Server", "ODBC Driver 17 for SQL Server", "FreeTDS",
        "ODBC Driver 13 for SQL Server", "SQL Server Native Client 11.0", "SQL Server",
    };
    for (const char* want : preferred)
        for (const std::string& have : installed)
            if (Lower(have) == Lower(want)) { name = have; return true; }
    error = "no ODBC driver for SQL Server is installed: install Microsoft's \"ODBC Driver 18 for SQL Server\" "
            "(or FreeTDS's ODBC driver), or name one with options[\"odbc_driver\"]";
    return false;
}

// ===== OPENING =====

void Wipe(std::string& s) {
    volatile char* p = s.data();
    for (size_t i = 0; i < s.size(); ++i) p[i] = '\0';
    s.clear();
}

void Wipe(std::u16string& s) {
    volatile char16_t* p = s.data();
    for (size_t i = 0; i < s.size(); ++i) p[i] = 0;
    s.clear();
}

// The password, from UltraVault; never a literal one, as for the other
// server drivers.
bool Password(const UltraDbConnectionConfig& config, std::string& out, std::string& error) {
    out.clear();
    if (config.credentials.empty()) return true;   // Windows authentication, or none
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

// key={value} for a connection string: in braces, a '}' inside doubled, so
// no value - a password with ';' in it - can add an attribute of its own.
std::string Attribute(const char* key, const std::string& value) {
    std::string out = key;
    out += "={";
    for (char c : value) {
        if (c == '}') out.push_back('}');
        out.push_back(c);
    }
    out += "};";
    return out;
}

// The connection string for `config` through `odbcDriver`, the password
// written in at the very end by the caller.
bool ConnectionString(const UltraDbConnectionConfig& config, const std::string& odbcDriver,
                      std::string& out, UltraDbResult& error) {
    const OdbcFlavour flavour = FlavourOf(odbcDriver);
    std::string host = config.host.empty() ? std::string("localhost") : config.host;
    // An instance name ("host\SQLEXPRESS") is found through the browser
    // service, not a port.
    const bool instance = host.find('\\') != std::string::npos;
    std::string hostName;            // for the certificate, through a tunnel
    std::string loginTimeout;
    for (const auto& option : config.options) {
        if (option.first == "odbc_driver") continue;
        if (option.first == "connect_timeout") loginTimeout = option.second;
        else if (option.first == "host_name_in_certificate") hostName = option.second;
        else {
            error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                         "unknown option '" + option.first +
                                             "' (odbc_driver, connect_timeout, host_name_in_certificate)", kDriverId);
            return false;
        }
    }
    out = Attribute("Driver", odbcDriver);
    if (flavour == OdbcFlavour::Microsoft) {
        std::string server = instance ? host : "tcp:" + host;
        if (!instance && config.port > 0) server += "," + std::to_string(config.port);
        out += Attribute("Server", server);
        switch (config.tls) {
            case UltraDbTls::Disable:
                out += "Encrypt=no;";   // the login itself is still encrypted
                break;
            case UltraDbTls::Prefer:
            case UltraDbTls::Require:
                out += "Encrypt=yes;TrustServerCertificate=yes;";
                break;
            case UltraDbTls::VerifyFull:
                out += "Encrypt=yes;TrustServerCertificate=no;";
                if (!hostName.empty()) out += Attribute("HostNameInCertificate", hostName);
                break;
        }
        if (config.readOnly) out += "ApplicationIntent=ReadOnly;";
        if (config.user.empty()) out += "Trusted_Connection=yes;";
        if (!loginTimeout.empty()) out += Attribute("LoginTimeout", loginTimeout);
    } else {
        if (config.tls == UltraDbTls::VerifyFull) {
            error = UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                         "FreeTDS's ODBC driver cannot verify the server's certificate: install "
                                         "Microsoft's \"ODBC Driver 18 for SQL Server\" (chosen first when present), "
                                         "or choose TLS without verification (Require) for this connection",
                                         kDriverId);
            return false;
        }
        out += Attribute("Server", host);
        if (!instance) out += "Port=" + std::to_string(config.port > 0 ? config.port : 1433) + ";";
        out += "TDS_Version=7.4;ClientCharset=UTF-8;";
        out += config.tls == UltraDbTls::Disable ? "Encryption=off;"
             : config.tls == UltraDbTls::Prefer  ? "Encryption=request;"
                                                 : "Encryption=require;";
        if (!loginTimeout.empty()) out += Attribute("Timeout", loginTimeout);
    }
    if (!config.database.empty()) out += Attribute("Database", config.database);
    if (!config.user.empty()) out += Attribute("UID", config.user);
    out += "APP={UltraDatabase};";
    return true;
}

struct OdbcSession {
    SQLHDBC dbc = SQL_NULL_HDBC;
    ~OdbcSession() { Close(); }
    void Close() {
        if (dbc != SQL_NULL_HDBC) {
            SQLDisconnect(dbc);
            SQLFreeHandle(SQL_HANDLE_DBC, dbc);
            dbc = SQL_NULL_HDBC;
        }
    }
};

// A new physical connection for `config`, or nullptr with `error` set. The
// connection itself and every cursor's session come through here.
std::unique_ptr<OdbcSession> OpenSession(const UltraDbConnectionConfig& config, UltraDbResult& error) {
    SQLHENV env = Environment();
    if (env == SQL_NULL_HENV) {
        error = UltraDbResult::Error(UltraDbResultCode::ConnectionFailed, "the ODBC driver manager could not start",
                                     kDriverId);
        return nullptr;
    }
    std::string odbcDriver, problem;
    if (!ChooseOdbcDriver(config, odbcDriver, problem)) {
        error = UltraDbResult::Error(UltraDbResultCode::DriverNotFound, problem, kDriverId);
        return nullptr;
    }
    std::string text;
    if (!ConnectionString(config, odbcDriver, text, error)) return nullptr;
    std::string password;
    if (!Password(config, password, problem)) {
        error = UltraDbResult::Error(UltraDbResultCode::CredentialsUnavailable, problem, kDriverId);
        return nullptr;
    }
    if (!config.user.empty()) text += Attribute("PWD", password);
    Wipe(password);

    std::unique_ptr<OdbcSession> session(new OdbcSession);
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_DBC, env, &session->dbc))) {
        Wipe(text);
        session->dbc = SQL_NULL_HDBC;
        error = UltraDbResult::Error(UltraDbResultCode::ConnectionFailed, "could not allocate a connection", kDriverId);
        return nullptr;
    }
    SQLSetConnectAttrW(session->dbc, SQL_ATTR_LOGIN_TIMEOUT, reinterpret_cast<SQLPOINTER>(static_cast<intptr_t>(15)), 0);
    std::u16string wide = Wide(text);
    Wipe(text);
    SQLWCHAR completed[1024];
    SQLSMALLINT completedLength = 0;
    const SQLRETURN r = SQLDriverConnectW(session->dbc, nullptr, WidePtr(wide), static_cast<SQLSMALLINT>(wide.size()),
                                          completed, static_cast<SQLSMALLINT>(sizeof(completed) / sizeof(completed[0])),
                                          &completedLength, SQL_DRIVER_NOPROMPT);
    Wipe(wide);
    std::memset(completed, 0, sizeof(completed));   // it repeats the password
    if (!SQL_SUCCEEDED(r)) {
        error = Fail(SQL_HANDLE_DBC, session->dbc, "connection failed (" + odbcDriver + ")");
        error.code = error.code == UltraDbResultCode::Cancelled ? error.code : UltraDbResultCode::ConnectionFailed;
        SQLFreeHandle(SQL_HANDLE_DBC, session->dbc);
        session->dbc = SQL_NULL_HDBC;
        return nullptr;
    }
    // The server then names each result column's table (its TABNAME
    // token), which Microsoft's driver reports as the column's base table
    // (SQL_DESC_BASE_TABLE_NAME) - what a grid needs to edit a result in
    // place. Without it the driver reports the table only for a FOR BROWSE
    // query. FreeTDS does not pass it on; its columns carry no source.
    SQLHSTMT set = SQL_NULL_HSTMT;
    if (SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, session->dbc, &set))) {
        std::u16string sql = Wide("SET NO_BROWSETABLE ON");
        SQLExecDirectW(set, WidePtr(sql), static_cast<SQLINTEGER>(sql.size()));
        SQLFreeHandle(SQL_HANDLE_STMT, set);
    }
    error = UltraDbResult::Ok();
    return session;
}

// ===== STATEMENTS =====

// A statement handle, freed with its owner.
struct Stmt {
    SQLHSTMT h = SQL_NULL_HSTMT;
    Stmt() = default;
    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;
    ~Stmt() { if (h != SQL_NULL_HSTMT) SQLFreeHandle(SQL_HANDLE_STMT, h); }
};

// The parameters, bound with SQLBindParameter. Owns what the binds point at,
// so it lives as long as the execution reads them.
class BoundParams {
public:
    UltraDbResult Bind(SQLHSTMT stmt, const UltraDbParams& params) {
        const size_t n = params.size();
        ints_.assign(n, 0);
        doubles_.assign(n, 0.0);
        bits_.assign(n, 0);
        texts_.assign(n, std::u16string());
        bytes_.assign(n, std::vector<uint8_t>());
        lengths_.assign(n, 0);
        for (size_t i = 0; i < n; ++i) {
            const UltraDbValue& v = params[i];
            const SQLUSMALLINT number = static_cast<SQLUSMALLINT>(i + 1);
            SQLRETURN r = SQL_SUCCESS;
            switch (v.Type()) {
                case UltraDbType::Null: {
                    // A NULL has to be sent as the type the server expects
                    // there: an nvarchar NULL is refused by a varbinary
                    // column. Asked of the server where the driver can.
                    SQLSMALLINT type = SQL_VARCHAR, digits = 0, nullable = 0;
                    SQLULEN size = 1;
                    if (!SQL_SUCCEEDED(SQLDescribeParam(stmt, number, &type, &size, &digits, &nullable))) {
                        type = SQL_VARCHAR;
                        size = 1;
                        digits = 0;
                    }
                    if (size == 0) size = 1;
                    lengths_[i] = SQL_NULL_DATA;
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_DEFAULT, type, size, digits, nullptr, 0,
                                         &lengths_[i]);
                    break;
                }
                case UltraDbType::Boolean:
                    bits_[i] = v.AsBool() ? 1 : 0;
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_BIT, SQL_BIT, 1, 0, &bits_[i], 0, nullptr);
                    break;
                case UltraDbType::Int:
                    ints_[i] = static_cast<SQLBIGINT>(v.AsInt64());
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_SBIGINT, SQL_BIGINT, 19, 0, &ints_[i], 0,
                                         nullptr);
                    break;
                case UltraDbType::Double:
                    doubles_[i] = v.AsDouble();
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_DOUBLE, SQL_DOUBLE, 15, 0, &doubles_[i], 0,
                                         nullptr);
                    break;
                case UltraDbType::Blob: {
                    bytes_[i] = v.AsBlob();
                    if (bytes_[i].empty()) bytes_[i].reserve(1);
                    lengths_[i] = static_cast<SQLLEN>(bytes_[i].size());
                    const SQLULEN size = std::max<SQLULEN>(1, bytes_[i].size());
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_BINARY,
                                         size > 8000 ? SQL_LONGVARBINARY : SQL_VARBINARY, size, 0,
                                         bytes_[i].data(), lengths_[i], &lengths_[i]);
                    break;
                }
                case UltraDbType::Text:
                default: {
                    texts_[i] = Wide(v.AsString());
                    lengths_[i] = static_cast<SQLLEN>(texts_[i].size() * sizeof(SQLWCHAR));
                    const SQLULEN size = std::max<SQLULEN>(1, texts_[i].size());
                    r = SQLBindParameter(stmt, number, SQL_PARAM_INPUT, SQL_C_WCHAR,
                                         size > 4000 ? SQL_WLONGVARCHAR : SQL_WVARCHAR, size, 0,
                                         WidePtr(texts_[i]), lengths_[i], &lengths_[i]);
                    break;
                }
            }
            if (!SQL_SUCCEEDED(r)) return Fail(SQL_HANDLE_STMT, stmt, "binding parameter " + std::to_string(i + 1) + " failed");
        }
        return UltraDbResult::Ok();
    }

private:
    std::vector<SQLBIGINT> ints_;
    std::vector<double> doubles_;
    std::vector<unsigned char> bits_;
    std::vector<std::u16string> texts_;
    std::vector<std::vector<uint8_t>> bytes_;
    std::vector<SQLLEN> lengths_;
};

// How a column's values are read.
enum class Read { Bit, Integer, Floating, Bytes, Text };

struct Column {
    Read read = Read::Text;
};

Read ReadFor(SQLSMALLINT type) {
    switch (type) {
        case SQL_BIT:                                      return Read::Bit;
        case SQL_TINYINT: case SQL_SMALLINT:
        case SQL_INTEGER: case SQL_BIGINT:                 return Read::Integer;
        case SQL_REAL: case SQL_FLOAT: case SQL_DOUBLE:    return Read::Floating;
        case SQL_BINARY: case SQL_VARBINARY:
        case SQL_LONGVARBINARY:                            return Read::Bytes;
        default:                                           return Read::Text;   // decimal, money, dates, guid, xml, text
    }
}

std::string ColumnText(SQLHSTMT stmt, SQLUSMALLINT index, SQLUSMALLINT field) {
    SQLWCHAR buffer[512];
    SQLSMALLINT length = 0;
    if (!SQL_SUCCEEDED(SQLColAttributeW(stmt, index, field, buffer, sizeof(buffer), &length, nullptr))) return {};
    const size_t units = std::min<size_t>(static_cast<size_t>(length) / sizeof(SQLWCHAR), 511);
    return Narrow(buffer, units);
}

// After an execute that produced a result: its columns, described into
// `out`, and how each is read.
UltraDbResult DescribeResult(SQLHSTMT stmt, SQLSMALLINT count, std::vector<Column>& columns, UltraDbResultSet& out) {
    std::vector<std::string> names;
    std::vector<UltraDbColumnInfo> info;
    columns.assign(static_cast<size_t>(count), Column{});
    for (SQLSMALLINT i = 1; i <= count; ++i) {
        SQLWCHAR name[512];
        SQLSMALLINT nameLength = 0, type = 0, digits = 0, nullable = 0;
        SQLULEN size = 0;
        if (!SQL_SUCCEEDED(SQLDescribeColW(stmt, static_cast<SQLUSMALLINT>(i), name,
                                           static_cast<SQLSMALLINT>(sizeof(name) / sizeof(name[0])), &nameLength, &type,
                                           &size, &digits, &nullable)))
            return Fail(SQL_HANDLE_STMT, stmt, "describing the result failed");
        columns[static_cast<size_t>(i - 1)].read = ReadFor(type);
        names.push_back(Narrow(name, std::min<size_t>(static_cast<size_t>(nameLength), 511)));
        UltraDbColumnInfo ci;
        ci.name = names.back();
        ci.declaredType = ColumnText(stmt, static_cast<SQLUSMALLINT>(i), SQL_DESC_TYPE_NAME);
        ci.sourceTable = ColumnText(stmt, static_cast<SQLUSMALLINT>(i), SQL_DESC_BASE_TABLE_NAME);
        if (!ci.sourceTable.empty()) {
            ci.sourceColumn = ColumnText(stmt, static_cast<SQLUSMALLINT>(i), SQL_DESC_BASE_COLUMN_NAME);
            ci.sourceSchema = ColumnText(stmt, static_cast<SQLUSMALLINT>(i), SQL_DESC_SCHEMA_NAME);
            if (ci.sourceColumn.empty()) ci.sourceTable.clear();
        }
        info.push_back(std::move(ci));
    }
    out.SetColumns(std::move(names));
    out.SetColumnInfo(std::move(info));
    return UltraDbResult::Ok();
}

// A long value, a chunk at a time, into `out` (bytes; UTF-16 code units for
// text). False with `error` set on failure; `isNull` when it was NULL.
bool GetLong(SQLHSTMT stmt, SQLUSMALLINT index, SQLSMALLINT cType, std::vector<uint8_t>& out, bool& isNull,
             UltraDbResult& error) {
    out.clear();
    isNull = false;
    uint8_t chunk[8192];
    const size_t terminator = cType == SQL_C_WCHAR ? sizeof(SQLWCHAR) : 0;
    for (;;) {
        SQLLEN indicator = 0;
        const SQLRETURN r = SQLGetData(stmt, index, cType, chunk, sizeof(chunk), &indicator);
        if (r == SQL_NO_DATA) return true;
        if (!SQL_SUCCEEDED(r)) {
            error = Fail(SQL_HANDLE_STMT, stmt, "reading a column failed");
            return false;
        }
        if (indicator == SQL_NULL_DATA) { isNull = true; return true; }
        size_t got;
        if (indicator == SQL_NO_TOTAL || indicator > static_cast<SQLLEN>(sizeof(chunk) - terminator))
            got = sizeof(chunk) - terminator;          // a full chunk, more to come
        else
            got = static_cast<size_t>(indicator);
        out.insert(out.end(), chunk, chunk + got);
        if (r == SQL_SUCCESS) return true;             // the last part
    }
}

// One row's values, in column order (SQLGetData reads them left to right).
bool ReadRow(SQLHSTMT stmt, const std::vector<Column>& columns, std::vector<UltraDbValue>& row, UltraDbResult& error) {
    row.clear();
    row.reserve(columns.size());
    for (size_t i = 0; i < columns.size(); ++i) {
        const SQLUSMALLINT index = static_cast<SQLUSMALLINT>(i + 1);
        SQLLEN indicator = 0;
        switch (columns[i].read) {
            case Read::Bit: {
                unsigned char bit = 0;
                if (!SQL_SUCCEEDED(SQLGetData(stmt, index, SQL_C_BIT, &bit, sizeof(bit), &indicator))) {
                    error = Fail(SQL_HANDLE_STMT, stmt, "reading a column failed");
                    return false;
                }
                row.push_back(indicator == SQL_NULL_DATA ? UltraDbValue() : UltraDbValue(bit != 0));
                break;
            }
            case Read::Integer: {
                SQLBIGINT value = 0;
                if (!SQL_SUCCEEDED(SQLGetData(stmt, index, SQL_C_SBIGINT, &value, sizeof(value), &indicator))) {
                    error = Fail(SQL_HANDLE_STMT, stmt, "reading a column failed");
                    return false;
                }
                row.push_back(indicator == SQL_NULL_DATA ? UltraDbValue() : UltraDbValue(static_cast<int64_t>(value)));
                break;
            }
            case Read::Floating: {
                double value = 0.0;
                if (!SQL_SUCCEEDED(SQLGetData(stmt, index, SQL_C_DOUBLE, &value, sizeof(value), &indicator))) {
                    error = Fail(SQL_HANDLE_STMT, stmt, "reading a column failed");
                    return false;
                }
                row.push_back(indicator == SQL_NULL_DATA ? UltraDbValue() : UltraDbValue(value));
                break;
            }
            case Read::Bytes: {
                std::vector<uint8_t> bytes;
                bool isNull = false;
                if (!GetLong(stmt, index, SQL_C_BINARY, bytes, isNull, error)) return false;
                row.push_back(isNull ? UltraDbValue() : UltraDbValue(std::move(bytes)));
                break;
            }
            case Read::Text: {
                std::vector<uint8_t> units;
                bool isNull = false;
                if (!GetLong(stmt, index, SQL_C_WCHAR, units, isNull, error)) return false;
                if (isNull) { row.emplace_back(); break; }
                row.push_back(UltraDbValue(Narrow(reinterpret_cast<const SQLWCHAR*>(units.data()),
                                                  units.size() / sizeof(SQLWCHAR))));
                break;
            }
        }
    }
    return true;
}

// Every result `stmt` produced, once executed: the rows of the last result
// that had columns go to `out`; `changed` is the first row count of a
// statement that returned none (an INSERT's, not its triggers'). Leaves the
// handle closed for its next execution.
UltraDbResult ReadResults(SQLHSTMT stmt, SQLRETURN executed, UltraDbResultSet& out, bool* returnsRows, int64_t& changed) {
    out.Clear();
    changed = -1;
    if (returnsRows != nullptr) *returnsRows = false;
    UltraDbResult r = UltraDbResult::Ok();
    if (executed == SQL_NO_DATA) {   // a searched UPDATE / DELETE that touched nothing
        changed = 0;
    } else if (!SQL_SUCCEEDED(executed)) {
        r = Fail(SQL_HANDLE_STMT, stmt, "execute failed");
        SQLFreeStmt(stmt, SQL_CLOSE);
        return r;
    }
    for (;;) {
        SQLSMALLINT count = 0;
        if (executed != SQL_NO_DATA && !SQL_SUCCEEDED(SQLNumResultCols(stmt, &count))) {
            r = Fail(SQL_HANDLE_STMT, stmt, "reading the result failed");
            break;
        }
        if (count > 0) {
            UltraDbResultSet rows;
            std::vector<Column> columns;
            r = DescribeResult(stmt, count, columns, rows);
            if (!r) break;
            std::vector<UltraDbValue> row;
            int64_t n = 0;
            bool failed = false;
            for (;;) {
                const SQLRETURN f = SQLFetch(stmt);
                if (f == SQL_NO_DATA) break;
                if (!SQL_SUCCEEDED(f)) { r = Fail(SQL_HANDLE_STMT, stmt, "fetch failed"); failed = true; break; }
                if (!ReadRow(stmt, columns, row, r)) { failed = true; break; }
                rows.AddRow(row);
                ++n;
            }
            if (failed) break;
            out = std::move(rows);
            r.affectedRows = n;
            if (returnsRows != nullptr) *returnsRows = true;
        } else if (executed != SQL_NO_DATA) {
            SQLLEN rowCount = -1;
            if (SQL_SUCCEEDED(SQLRowCount(stmt, &rowCount)) && rowCount >= 0 && changed < 0) changed = rowCount;
        }
        executed = SQL_SUCCESS;
        const SQLRETURN more = SQLMoreResults(stmt);
        if (more == SQL_NO_DATA) break;
        if (!SQL_SUCCEEDED(more)) {
            r = Fail(SQL_HANDLE_STMT, stmt, "execute failed");
            break;
        }
    }
    SQLFreeStmt(stmt, SQL_CLOSE);
    if (r && (returnsRows == nullptr || !*returnsRows) && out.Columns().empty()) r.affectedRows = changed < 0 ? 0 : changed;
    return r;
}

// ===== CONNECTION =====

class MssqlConnection;

class MssqlStatement : public IUltraDbStatement {
public:
    MssqlStatement(MssqlConnection* owner, SQLHSTMT stmt, SQLSMALLINT paramCount)
        : owner_(owner), paramCount_(paramCount) { stmt_.h = stmt; }
    ~MssqlStatement() override;
    UltraDbResult Execute(const UltraDbParams& params, UltraDbResultSet& out) override;

private:
    MssqlConnection* owner_;
    Stmt stmt_;
    SQLSMALLINT paramCount_;
};

// Rows already read, a page at a time: the cursor inside the caller's
// transaction, which must see what the transaction wrote and so runs on the
// connection itself.
class MssqlBufferedCursor : public IUltraDbCursor {
public:
    explicit MssqlBufferedCursor(UltraDbResultSet rows) : rows_(std::move(rows)) {}
    UltraDbResult Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) override {
        out.Clear();
        out.SetColumns(rows_.Columns());
        out.SetColumnInfo(rows_.ColumnInfo());
        for (size_t n = 0; n < maxRows && next_ < rows_.Size(); ++n, ++next_) {
            const UltraDbRow& row = rows_.Row(next_);
            std::vector<UltraDbValue> values;
            values.reserve(row.Size());
            for (size_t i = 0; i < row.Size(); ++i) values.push_back(row[i]);
            out.AddRow(std::move(values));
        }
        exhausted = next_ >= rows_.Size();
        return UltraDbResult::Ok();
    }

private:
    UltraDbResultSet rows_;
    size_t next_ = 0;
};

// Rows streamed from a session of the cursor's own: SQL Server sends them as
// they are fetched, nothing is held, and the connection stays free.
class MssqlStreamCursor : public IUltraDbCursor {
public:
    MssqlStreamCursor(std::unique_ptr<OdbcSession> session) : session_(std::move(session)) {}
    ~MssqlStreamCursor() override {
        if (stmt_.h != SQL_NULL_HSTMT) SQLFreeStmt(stmt_.h, SQL_CLOSE);
    }

    UltraDbResult Open(const std::string& sql, const UltraDbParams& params, bool readOnly) {
        if (readOnly) {
            // Never committed: the session's end rolls it back.
            Stmt begin;
            SQLAllocHandle(SQL_HANDLE_STMT, session_->dbc, &begin.h);
            std::u16string text = Wide("BEGIN TRANSACTION");
            if (!SQL_SUCCEEDED(SQLExecDirectW(begin.h, WidePtr(text), SQL_NTS)))
                return Fail(SQL_HANDLE_STMT, begin.h, "starting the read-only transaction failed");
        }
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, session_->dbc, &stmt_.h))) {
            stmt_.h = SQL_NULL_HSTMT;
            return Fail(SQL_HANDLE_DBC, session_->dbc, "could not allocate a statement");
        }
        std::string locked;
        const UltraDbResult rewritten = ultradb_internal::MssqlRowLocks(sql, locked);
        if (!rewritten) return rewritten;
        std::u16string text = Wide(locked);
        if (!SQL_SUCCEEDED(SQLPrepareW(stmt_.h, WidePtr(text), static_cast<SQLINTEGER>(text.size()))))
            return Fail(SQL_HANDLE_STMT, stmt_.h, "prepare failed");
        SQLSMALLINT count = 0;
        SQLNumParams(stmt_.h, &count);
        if (static_cast<size_t>(count) != params.size())
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                        "the statement takes " + std::to_string(count) + " parameters, " +
                                            std::to_string(params.size()) + " given", kDriverId);
        UltraDbResult r = bound_.Bind(stmt_.h, params);
        if (!r) return r;
        const SQLRETURN executed = SQLExecute(stmt_.h);
        if (!SQL_SUCCEEDED(executed) && executed != SQL_NO_DATA) return Fail(SQL_HANDLE_STMT, stmt_.h, "execute failed");
        // The first result that has columns is the cursor's.
        for (;;) {
            SQLSMALLINT columns = 0;
            if (executed != SQL_NO_DATA && SQL_SUCCEEDED(SQLNumResultCols(stmt_.h, &columns)) && columns > 0) {
                UltraDbResultSet described;
                r = DescribeResult(stmt_.h, columns, columns_, described);
                if (!r) return r;
                names_ = described.Columns();
                info_ = described.ColumnInfo();
                return UltraDbResult::Ok();
            }
            const SQLRETURN more = SQLMoreResults(stmt_.h);
            if (more == SQL_NO_DATA) { done_ = true; return UltraDbResult::Ok(); }
            if (!SQL_SUCCEEDED(more)) return Fail(SQL_HANDLE_STMT, stmt_.h, "execute failed");
        }
    }

    UltraDbResult Fetch(size_t maxRows, UltraDbResultSet& out, bool& exhausted) override {
        out.Clear();
        out.SetColumns(names_);
        out.SetColumnInfo(info_);
        exhausted = done_;
        if (done_) return UltraDbResult::Ok();
        std::vector<UltraDbValue> row;
        UltraDbResult error = UltraDbResult::Ok();
        for (size_t n = 0; n < maxRows; ++n) {
            const SQLRETURN f = SQLFetch(stmt_.h);
            if (f == SQL_NO_DATA) { done_ = true; break; }
            if (!SQL_SUCCEEDED(f)) return Fail(SQL_HANDLE_STMT, stmt_.h, "fetch failed");
            if (!ReadRow(stmt_.h, columns_, row, error)) return error;
            out.AddRow(row);
        }
        exhausted = done_;
        return UltraDbResult::Ok();
    }

private:
    std::unique_ptr<OdbcSession> session_;   // declared first: freed after the statement
    Stmt stmt_;
    BoundParams bound_;
    std::vector<Column> columns_;
    std::vector<std::string> names_;
    std::vector<UltraDbColumnInfo> info_;
    bool done_ = false;
};

class MssqlConnection : public IUltraDbConnection {
public:
    MssqlConnection(std::unique_ptr<OdbcSession> session, UltraDbConnectionConfig config)
        : session_(std::move(session)), config_(std::move(config)) {
        UltraDbResultSet rows;
        if (RunLocked("SELECT CAST(@@SPID AS BIGINT) AS spid", {}, rows, nullptr, false) && !rows.Empty())
            spid_ = rows.Row(0)["spid"].AsInt64();
    }

    std::string DriverName() const override { return kDriverId; }
    std::string BeginTransactionSql() const override { return "BEGIN TRANSACTION"; }
    // The same clause as PostgreSQL's and MySQL's, so a caller writes one
    // SELECT for every engine: T-SQL has no such clause, and every statement
    // this driver runs goes through MssqlRowLocks, which turns it into a
    // WITH (UPDLOCK, ROWLOCK) hint after each table - or refuses it.
    std::string RowLockSuffix() const override { return " FOR UPDATE"; }

    // [name], a ']' inside doubled - what SQL Server takes whatever
    // QUOTED_IDENTIFIER is set to.
    std::string QuoteIdentifier(const std::string& name) const override {
        std::string out = "[";
        for (char c : name) {
            if (c == ']') out.push_back(']');
            out.push_back(c);
        }
        out.push_back(']');
        return out;
    }

    std::string CreateVersionTableSql() const override {
        return "IF OBJECT_ID(N'ultradb_schema_version', N'U') IS NULL "
               "CREATE TABLE ultradb_schema_version(version INT NOT NULL, name NVARCHAR(400), "
               "applied_at NVARCHAR(40))";
    }

    UltraDbResult ListSchemas(std::vector<std::string>& out) override {
        return ultradb_internal::MssqlListSchemas(*this, out);
    }
    UltraDbResult ListObjects(const std::string& schema, std::vector<UltraDbObjectSummary>& out) override {
        return ultradb_internal::MssqlListObjects(*this, schema, out);
    }
    UltraDbResult DescribeTable(const std::string& schema, const std::string& table,
                                UltraDbTableSchema& out) override {
        return ultradb_internal::MssqlDescribeTable(*this, schema, table, out);
    }

    UltraDbResult ServerSessions(UltraDbResultSet& out) override {
        return ultradb_internal::MssqlServerSessions(*this, out);
    }
    UltraDbResult ServerSettings(const std::string& filter, UltraDbResultSet& out) override {
        return ultradb_internal::MssqlServerSettings(*this, filter, out);
    }
    UltraDbResult ServerSizes(const std::string& schema, UltraDbResultSet& out) override {
        return ultradb_internal::MssqlServerSizes(*this, schema, out);
    }
    UltraDbResult ServerStatus(UltraDbResultSet& out) override {
        return ultradb_internal::MssqlServerStatus(*this, out);
    }
    UltraDbResult StopSessionSql(int64_t id, bool endSession, std::string& sql) override {
        return ultradb_internal::MssqlStopSessionSql(id, endSession, sql);
    }
    UltraDbResult StopSession(int64_t id, bool endSession, bool& stopped) override {
        return ultradb_internal::MssqlStopSession(*this, id, endSession, spid_, stopped);
    }

    std::unique_ptr<IUltraDbStatement> Prepare(const std::string& sql, UltraDbResult& error) override {
        std::lock_guard<std::mutex> lk(mutex_);
        SQLHSTMT stmt = SQL_NULL_HSTMT;
        SQLSMALLINT count = 0;
        error = PrepareLocked(sql, stmt, count);
        if (!error) return nullptr;
        return std::unique_ptr<IUltraDbStatement>(new MssqlStatement(this, stmt, count));
    }

    UltraDbResult ExecuteDirect(const std::string& sql, const UltraDbParams& params,
                                UltraDbResultSet& out) override {
        out.Clear();
        std::lock_guard<std::mutex> lk(mutex_);
        return Guarded([&] { return RunLocked(sql, params, out, nullptr, true); });
    }

    UltraDbResult ExecutePrepared(SQLHSTMT stmt, SQLSMALLINT paramCount, const UltraDbParams& params,
                                  UltraDbResultSet& out) {
        out.Clear();
        if (static_cast<size_t>(paramCount) != params.size()) return ParamCountError(paramCount, params.size());
        std::lock_guard<std::mutex> lk(mutex_);
        return Guarded([&] {
            BoundParams bound;
            SQLFreeStmt(stmt, SQL_RESET_PARAMS);
            UltraDbResult r = bound.Bind(stmt, params);
            if (!r) return r;
            int64_t changed = -1;
            const SQLRETURN executed = Running(stmt, [&] { return SQLExecute(stmt); });
            r = ReadResults(stmt, executed, out, nullptr, changed);
            changed_ = changed;
            return r;
        });
    }

    // Each GO batch of the script on its own, under one hold of the connection.
    UltraDbResult ExecuteBatch(const std::string& sql, std::vector<UltraDbStatementResult>& out) override {
        out.clear();
        const std::vector<std::string> batches = ultradb_internal::MssqlBatches(sql);
        std::lock_guard<std::mutex> lk(mutex_);
        for (const std::string& batch : batches) {
            UltraDbStatementResult one;
            one.sql = batch;
            one.result = Guarded([&] { return RunLocked(batch, {}, one.rows, &one.returnsRows, true); });
            const bool ok = one.result.success;
            out.push_back(std::move(one));
            if (!ok) return out.back().result;
        }
        return UltraDbResult::Ok();
    }

    // SQLCancel on the statement running now, from this (another) thread: it
    // fails with HY008 (Cancelled) and the connection stays. Takes only the
    // cancel lock, never the connection's.
    UltraDbResult Cancel() override {
        std::lock_guard<std::mutex> lk(cancelMutex_);
        if (running_ == SQL_NULL_HSTMT) return UltraDbResult::Ok();
        if (!SQL_SUCCEEDED(SQLCancel(running_))) return Fail(SQL_HANDLE_STMT, running_, "cancel request failed");
        return UltraDbResult::Ok();
    }

    std::unique_ptr<IUltraDbCursor> OpenCursor(const std::string& sql, const UltraDbParams& params,
                                               UltraDbResult& error) override {
        {
            std::lock_guard<std::mutex> lk(mutex_);
            UltraDbResultSet level;
            const bool inTransaction =
                RunLocked("SELECT CAST(@@TRANCOUNT AS BIGINT) AS n", {}, level, nullptr, false) && !level.Empty() &&
                level.Row(0)["n"].AsInt64() > 0;
            if (inTransaction && !config_.readOnly) {
                UltraDbResultSet rows;
                error = RunLocked(sql, params, rows, nullptr, true);
                if (!error) return nullptr;
                error.affectedRows = 0;
                return std::unique_ptr<IUltraDbCursor>(new MssqlBufferedCursor(std::move(rows)));
            }
        }
        std::unique_ptr<OdbcSession> session = OpenSession(config_, error);
        if (!session) return nullptr;
        std::unique_ptr<MssqlStreamCursor> cursor(new MssqlStreamCursor(std::move(session)));
        error = cursor->Open(sql, params, config_.readOnly);
        if (!error) return nullptr;
        return cursor;
    }

    // A prepared statement's handle, freed while nothing else runs.
    void CloseStatement(SQLHSTMT stmt) {
        std::lock_guard<std::mutex> lk(mutex_);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    }

private:
    static UltraDbResult ParamCountError(size_t takes, size_t given) {
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "the statement takes " + std::to_string(takes) + " parameters, " +
                                        std::to_string(given) + " given", kDriverId);
    }

    // Runs `call` with `stmt` as the statement a Cancel reaches.
    template <class Call>
    SQLRETURN Running(SQLHSTMT stmt, Call call) {
        {
            std::lock_guard<std::mutex> lk(cancelMutex_);
            running_ = stmt;
        }
        const SQLRETURN r = call();
        return r;
    }

    void Finished() {
        std::lock_guard<std::mutex> lk(cancelMutex_);
        running_ = SQL_NULL_HSTMT;
    }

    UltraDbResult PrepareLocked(const std::string& sql, SQLHSTMT& stmt, SQLSMALLINT& paramCount) {
        stmt = SQL_NULL_HSTMT;
        std::string locked;
        const UltraDbResult rewritten = ultradb_internal::MssqlRowLocks(sql, locked);
        if (!rewritten) return rewritten;
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, session_->dbc, &stmt))) {
            stmt = SQL_NULL_HSTMT;
            return Fail(SQL_HANDLE_DBC, session_->dbc, "could not allocate a statement");
        }
        std::u16string text = Wide(locked);
        if (!SQL_SUCCEEDED(SQLPrepareW(stmt, WidePtr(text), static_cast<SQLINTEGER>(text.size())))) {
            UltraDbResult r = Fail(SQL_HANDLE_STMT, stmt, "prepare failed");
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            stmt = SQL_NULL_HSTMT;
            return r;
        }
        paramCount = 0;
        SQLNumParams(stmt, &paramCount);
        return UltraDbResult::Ok();
    }

    // One statement (or batch) with its parameters; prepared when it has
    // any, run directly when not (so a batch of several statements runs).
    // Called with mutex_ held.
    UltraDbResult RunLocked(const std::string& sql, const UltraDbParams& params, UltraDbResultSet& out,
                            bool* returnsRows, bool cancellable) {
        out.Clear();
        std::string locked;
        const UltraDbResult rewritten = ultradb_internal::MssqlRowLocks(sql, locked);
        if (!rewritten) return rewritten;
        Stmt stmt;
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, session_->dbc, &stmt.h))) {
            stmt.h = SQL_NULL_HSTMT;
            return Fail(SQL_HANDLE_DBC, session_->dbc, "could not allocate a statement");
        }
        std::u16string text = Wide(locked);
        BoundParams bound;
        SQLRETURN executed;
        if (params.empty()) {
            auto call = [&] { return SQLExecDirectW(stmt.h, WidePtr(text), static_cast<SQLINTEGER>(text.size())); };
            executed = cancellable ? Running(stmt.h, call) : call();
        } else {
            if (!SQL_SUCCEEDED(SQLPrepareW(stmt.h, WidePtr(text), static_cast<SQLINTEGER>(text.size()))))
                return Fail(SQL_HANDLE_STMT, stmt.h, "prepare failed");
            SQLSMALLINT count = 0;
            SQLNumParams(stmt.h, &count);
            if (static_cast<size_t>(count) != params.size()) return ParamCountError(count, params.size());
            UltraDbResult r = bound.Bind(stmt.h, params);
            if (!r) return r;
            auto call = [&] { return SQLExecute(stmt.h); };
            executed = cancellable ? Running(stmt.h, call) : call();
        }
        int64_t changed = -1;
        UltraDbResult r = ReadResults(stmt.h, executed, out, returnsRows, changed);
        if (cancellable) Finished();
        changed_ = changed;
        return r;
    }

    // `work` as the connection runs every statement: as it is, or - on a
    // read-only connection - inside a transaction that is always rolled
    // back, failing when the statement wrote anything. Called with mutex_
    // held; `work` runs the statement and sets changed_.
    template <class Work>
    UltraDbResult Guarded(Work work) {
        if (!config_.readOnly) {
            UltraDbResult r = work();
            Finished();
            return r;
        }
        UltraDbResultSet ignored;
        UltraDbResult begun = RunLocked("BEGIN TRANSACTION", {}, ignored, nullptr, false);
        if (!begun) return begun;
        changed_ = -1;
        UltraDbResult r = work();
        Finished();
        const int64_t changed = changed_;
        // What the transaction logged, outside tempdb: any write at all, a
        // CREATE TABLE included. Needs VIEW SERVER STATE (or 2022's VIEW
        // SERVER PERFORMANCE STATE); without it the row count decides.
        UltraDbResultSet logged;
        const UltraDbResult asked = RunLocked(
            "SELECT CAST(ISNULL(SUM(d.database_transaction_log_record_count), 0) AS BIGINT) AS n"
            "  FROM sys.dm_tran_database_transactions d"
            "  JOIN sys.dm_tran_current_transaction c ON c.transaction_id = d.transaction_id"
            " WHERE d.database_id <> 2",
            {}, logged, nullptr, false);
        RunLocked("IF @@TRANCOUNT > 0 ROLLBACK TRANSACTION", {}, ignored, nullptr, false);
        const bool wrote = asked && !logged.Empty() ? logged.Row(0)["n"].AsInt64() > 0 : changed > 0;
        if (r && wrote)
            return UltraDbResult::Error(UltraDbResultCode::Misuse,
                                        "the connection is read-only: the statement wrote to the database and was "
                                        "rolled back", kDriverId);
        return r;
    }

    std::unique_ptr<OdbcSession> session_;
    UltraDbConnectionConfig config_;   // the vault key, never the password
    int64_t spid_ = 0;
    int64_t changed_ = -1;             // the last statement's row count, for Guarded
    std::mutex mutex_;
    std::mutex cancelMutex_;           // guards running_ only
    SQLHSTMT running_ = SQL_NULL_HSTMT;

    friend class MssqlStatement;
};

MssqlStatement::~MssqlStatement() {
    if (stmt_.h != SQL_NULL_HSTMT) owner_->CloseStatement(stmt_.h);
    stmt_.h = SQL_NULL_HSTMT;
}

UltraDbResult MssqlStatement::Execute(const UltraDbParams& params, UltraDbResultSet& out) {
    return owner_->ExecutePrepared(stmt_.h, paramCount_, params, out);
}

// ===== DRIVER =====

class MssqlDriver : public IUltraDbDriverPlugin {
public:
    std::string GetName() const override { return "Microsoft SQL Server (ODBC)"; }
    std::vector<std::string> GetDriverIds() const override { return { "sqlserver", "mssql" }; }

    int DefaultPort() const override { return 1433; }

    // Microsoft's driver checks the certificate against a name it is given
    // (HostNameInCertificate), so through a tunnel VerifyFull still checks the
    // database's own name; FreeTDS checks none and refuses VerifyFull anyway.
    UltraDbResult ThroughTunnel(UltraDbConnectionConfig& config, int localPort) const override {
        if (config.tls == UltraDbTls::VerifyFull && config.options.count("host_name_in_certificate") == 0)
            config.options["host_name_in_certificate"] = config.host;
        config.host = "127.0.0.1";
        config.port = localPort;
        return UltraDbResult::Ok();
    }

    std::unique_ptr<IUltraDbConnection> Open(const UltraDbConnectionConfig& config, UltraDbResult& error) override {
        std::unique_ptr<OdbcSession> session = OpenSession(config, error);
        if (!session) return nullptr;
        return std::unique_ptr<IUltraDbConnection>(new MssqlConnection(std::move(session), config));
    }
};

} // namespace

namespace ultradb_internal {

IUltraDbDriverPlugin* BuiltinMssqlDriver() {
    static MssqlDriver driver;
    static std::once_flag once;
    std::call_once(once, [] { UltraDatabase_RegisterDriver(&driver); });
    return &driver;
}

} // namespace ultradb_internal

#else  // !ULTRADATABASE_HAS_MSSQL

namespace ultradb_internal {

// Built without ODBC: there is no driver, which a "sqlserver" connection is
// then told plainly.
IUltraDbDriverPlugin* BuiltinMssqlDriver() { return nullptr; }

} // namespace ultradb_internal

#endif

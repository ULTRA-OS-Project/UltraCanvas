// UltraCloud/include/UltraCloud/UltraCloudTypes.h
// Core data types of the UltraCloud module: results, accounts, credentials,
// remote entries and share links. Provider-independent; every provider and
// every app-facing call speaks in these.
// Version: 0.10.1 - ShareLink::expiresAt is what the service says
// Version: 0.10.0 - Result::localMessage: the reason of a failure in the person's language
// Version: 0.9.0 - StorageUsage::handOverBytes, ResultCode::NotInPlan
// Version: 0.8.0 - StorageUsage::moreUrl
// Version: 0.7.0 - StorageUsage, ResultCode::StorageFull
// Version: 0.6.0 - ProviderCapabilities::partialUploadsRemain
// Version: 0.5.1 - Credentials::privateKeyFile (SFTP with a key)
// Version: 0.5.0 - ResultCode::Cancelled
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraLocalisation/UltraLocalisation.h>

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCloud {

using UltraCanvas::LocalisedText;

enum class ResultCode {
    Ok = 0,
    NotFound,        // no such account, provider, or remote entry
    AuthFailed,      // the provider rejected the credentials
    Unsupported,     // the provider (or this account) cannot do that
    Network,         // could not reach the server
    Server,          // the server answered with an error (see httpStatus)
    InvalidArgument, // a bad path, URL or option
    IoError,         // local filesystem failure
    Unknown,
    RateLimited,     // the service is limiting requests (HTTP 429, or a 503 /
                     // Google 403 that says so); the message says how long it
                     // asks to wait. After the older codes, so they keep their
                     // numbers.
    Cancelled,       // the caller called it off - a sign-in whose dialog was
                     // closed (SetThreadSignInCancel). Not a failure to report.
    StorageFull,     // the account has no room for the upload: files have to go,
                     // or its storage has to grow. Trying again changes nothing.
    NotInPlan        // the account's plan does not have it, or not for a file as
                     // large as this one (IHandOverProvider)
};

struct Result {
    ResultCode  code = ResultCode::Ok;
    std::string message;          // in English: for the log, a bug report, code that compares it
    int         httpStatus = 0;   // when a server was involved
    // On a failure, what the transport knew about the connection, one
    // "Name: value" line each - the error with the library's own code, the
    // server and the address it reached, TLS, sign-in, library versions
    // (UltraNetResult::diagnostics). For a "Details" view and bug reports;
    // empty when the provider had nothing to add.
    std::string diagnostics;
    // `message` in the person's language, for the screen: "upload /x: the
    // storage is full (HTTP 507)". A service's own words in it stay as they
    // came. Empty when the message was set without one - ShownMessage() then
    // answers the English.
    std::string localMessage;

    const std::string& ShownMessage() const { return localMessage.empty() ? message : localMessage; }

    bool IsOk() const { return code == ResultCode::Ok; }
    explicit operator bool() const { return IsOk(); }

    static Result Ok() { return Result{}; }
    static Result Error(ResultCode code, const LocalisedText& message, int httpStatus = 0) {
        return Result{code, message.english, httpStatus, {}, message.local};
    }
};

// A configured cloud account as the account store knows it. No secrets here:
// passwords and tokens live in the ISecretStore, keyed by accountId.
struct Account {
    std::string accountId;      // stable slug, e.g. "nextcloud-erika-cloud-example-com"
    std::string providerId;     // "nextcloud", "webdav", "dropbox", ...
    std::string displayName;    // "Erika's Nextcloud"
    std::string serverUrl;      // base URL for self-hosted providers, e.g. https://cloud.example.com
    std::string username;
    std::string publicBaseUrl;  // public URL that mirrors the root; WebDAV: empty = no links,
                                // Cloudflare R2: empty = links that last seven days
    std::string remoteFolder;   // where UploadAndShare puts files, e.g. "/Shared from UltraMail"
    bool        isDefault = false;
};

// What a provider needs to sign in. Resolved from the secret store per call.
struct Credentials {
    std::string username;       // usually Account::username; some providers differ
    std::string password;       // password or app password (Basic auth)
    std::string token;          // OAuth2 access token (Bearer auth)
    std::string refreshToken;   // OAuth2 refresh token (empty = none issued)
    int64_t     tokenExpiresAt = 0;   // epoch seconds the access token dies; 0 = unknown
    // SFTP only: the private key file the account signs in with (a path,
    // UTF-8; the file stays where it is, only the path is stored). With a
    // key, `password` is the key's passphrase, and the server's password
    // after it when the key is refused.
    std::string privateKeyFile;

    bool HasToken() const { return !token.empty(); }
    bool TokenExpired(int64_t now) const { return HasToken() && tokenExpiresAt > 0 && now >= tokenExpiresAt; }
};

// One file or folder on the provider.
struct Entry {
    std::string name;
    std::string path;         // provider-relative, always starts with '/'
    bool        isDirectory = false;
    int64_t     size = 0;
    std::string modified;     // as reported (RFC 1123 for WebDAV); empty if unknown
};

// How much an account holds and how much it may (CloudService::GetUsage).
struct StorageUsage {
    static constexpr int64_t kUnknown = -1;
    int64_t usedBytes  = kUnknown;   // kUnknown: the service does not say
    int64_t limitBytes = kUnknown;   // kUnknown: it does not say, or there is no limit
    bool    unlimited  = false;      // it says there is no limit
    // The service's page to get more storage, to open in the browser; empty
    // when it names none.
    std::string moreUrl;
    // The largest file the account may hand over to somebody without an
    // account (IHandOverProvider); 0: none.
    int64_t handOverBytes = 0;

    bool HasLimit() const { return !unlimited && limitBytes >= 0; }
    // What is left; kUnknown without a limit or a used size. 0 for an account
    // over its limit - one whose limit was lowered under what it holds.
    int64_t FreeBytes() const {
        if (!HasLimit() || usedBytes < 0) return kUnknown;
        return usedBytes >= limitBytes ? 0 : limitBytes - usedBytes;
    }
};

struct ShareLinkOptions {
    bool        readOnly  = true;
    std::string password;     // empty = no password
    int64_t     expiresAt = 0;// epoch seconds, 0 = never
    std::string label;        // shown by providers that support it
};

struct ShareLink {
    std::string url;
    std::string id;           // provider's share id (for revoking later)
    int64_t     expiresAt = 0;   // when it stops working, seconds since 1970, as the service
                                 // says - also when nobody asked for an end; 0: not known to end
};

// What a provider can do; the UI greys out what it cannot.
struct ProviderCapabilities {
    bool browse = true;
    bool upload = true;
    bool modify = false;           // Delete / Rename: a drive, not just a place to upload to
    bool shareLinks = false;
    bool passwordProtectedLinks = false;
    bool expiringLinks = false;
    bool needsServerUrl = false;   // self-hosted: the user enters a URL
    bool needsOAuth = false;       // sign-in through the browser
    // The server writes an upload into the file as it arrives (FTP, FTPS,
    // SFTP): stopped part way, it leaves what it sent there. CloudService
    // uploads to such a provider by way of a part name and removes what an
    // unfinished one left (UltraCloudUploads.h).
    bool partialUploadsRemain = false;
};

} // namespace UltraCloud

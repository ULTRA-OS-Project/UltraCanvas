// Apps/UltraAccount/core/UltraAccountClient.h
// The client side of UltraAccount - the one ULTRA OS account a person signs
// in with - for every application that needs it: the UltraAccount app, and
// the applications that rest on it - UltraAuthenticator's recovery from a
// forgotten master password today, cloud storage and the paid AI services
// next. The account is the UltraStore portal's (Server/UltraStorePortal, its
// README, *One sign-in for every service*): an OpenID Connect provider, in
// production at https://account.ultraos.eu.
//
// Signing in is the browser's: the application opens the account's sign-in
// page, the person signs in (or registers) there, agrees, and the account
// sends the browser back to a port this application listens on, with a code
// the application exchanges for its tokens (the authorization code flow with
// PKCE, RFC 8252; UltraNetOAuth2.h). The password is typed into the
// account's own page and never into an application.
//
// One sign-in serves every application on the machine: the session is kept
// in UltraAccount's data folder (Session::Path, readable by the owner only),
// and an application that needs the account takes it from there
// (CurrentSession) rather than signing in again. An access token lasts an
// hour; CurrentSession renews it with the refresh token when it has run out.
//
// The HTTP call is a function the caller may hand in, so a test answers from
// a map and nothing here touches the network in a test; the default is
// UltraNet, HTTPS, redirects to https:// only. (The browser sign-in itself
// listens on a real port and exchanges its code through UltraNet.)
//
// Version: 0.4.0 - the sign-in asks for the scope of UltraAffiliates as well
//                  (`affiliate`), and for the one of UltraStore's parcels
//                  (`purchases`).
// Version: 0.3.0 - the browser sign-in says how it starts (SignInStart): the
//                  account's chooser - one of the accounts signed in in the
//                  browser, another, or a new one - or its sign-up page.
// Version: 0.2.0 - the UltraStore portal's account: sign-in through the
//                  browser (OpenID Connect), a session with a refresh token,
//                  the recovery keys at <account>/v1. The earlier service's
//                  password sign-in, phone number and subscription are gone
//                  with that service.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAACCOUNTCLIENT_H
#define ULTRAACCOUNTCLIENT_H

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraAccount {

// The account the project runs: the issuer every token names. A session
// remembers the one it came from, and the UltraAccount app's --service names
// another (an installation that keeps the account under the store's root:
// the store's root).
inline constexpr const char* kDefaultServiceUrl = "https://account.ultraos.eu";
// What the applications here are to the account: one client, registered by
// the portal itself (identity/migrations/0002_recovery_keys.py), which may
// ask for the scopes below. One client because the session is shared - and
// one set of scopes, so that signing in once is enough whichever
// application the person opens next: `affiliate` is what UltraAffiliates
// reads and changes with it, `purchases` what UltraStore tells a buyer about
// their parcels, `verify` what UltraVerify shows a person about themselves.
// An account that does not know a scope leaves it
// out; a session from before it was asked for is refused by the service
// ("insufficient_scope"), and the person signs in once more.
inline constexpr const char* kClientId = "ultraaccount";
inline constexpr const char* kScopes = "openid profile email offline_access recovery_keys affiliate purchases verify";
// The folder under the platform's application data root
// (UltraCanvasDataFolder.h) that holds the shared session.
inline constexpr const char* kDataFolderName = "UltraAccount";

// ----- the HTTP call -----
struct HttpRequest {
    std::string method;          // GET, POST or DELETE
    std::string url;
    std::string authorization;   // the whole header value, or empty
    std::string body;            // sent with a POST
    std::string contentType;     // of the body: application/json, or a form
};
struct HttpReply {
    int status = 0;
    std::string body;
    std::string error;   // empty when the service answered, whatever it said
};
using HttpCall = std::function<HttpReply(const HttpRequest& request)>;
HttpCall UltraNetCall();

// ----- what a call returns -----
// `code` is the account's error ("bad_code", "code_sent", "no_such_key",
// "invalid_token", ...), or one of this client's: "network" when the account
// could not be reached, "parse" when its answer was not what an account
// answers, "signed_out" when there is no session or the account no longer
// knows it, "cancelled" and "timeout" for a browser sign-in that was called
// off or not finished, "denied" when the person said no. `message` is for
// the person.
struct Error {
    std::string code;
    std::string message;
    int status = 0;
};

template <typename T>
struct Result {
    std::optional<T> value;
    Error error;
    explicit operator bool() const { return value.has_value(); }
    const T& Value() const { return *value; }
    static Result Succeed(T v) { Result r; r.value = std::move(v); return r; }
    static Result Fail(Error e) { Result r; r.error = std::move(e); return r; }
};

struct Done {};   // the value of a call that answers nothing but success

// ----- what the account describes -----
// What the account says about itself (<account>/.well-known/openid-configuration):
// where an application signs a person in, and the pages a person is sent to.
struct Service {
    std::string issuer;
    std::string authorizationEndpoint, tokenEndpoint, userinfoEndpoint, revocationEndpoint;
    std::string signupPage;    // where a person registers; empty when the account names none
    std::string accountPage;   // the profile: the name, the password, closing the account
};

// The person, as the account tells an application that signed them in.
struct Profile {
    std::string id;            // the subject: the same for every application of ours, never the address
    std::string email, displayName;
    bool emailVerified = false;
};

// The host's name, for the label of what an application leaves with the
// account ("UltraAuthenticator - dana-laptop").
std::string DefaultDeviceName();

// Where a recovery code can be sent: the channel ("email") and the address
// masked ("an***@example.org").
struct Channel {
    std::string channel;
    std::string to;
};

// A recovery key an application left with the account. Never its secret.
struct RecoveryKey {
    std::string id, app, label, createdAt, releasedAt;
    int releases = 0;
};

// What anyone holding a recovery key's id may learn: whose application it
// is for, and where a code would go.
struct RecoveryKeyInfo {
    std::string id, app, label;
    std::vector<Channel> channels;
};

// ----- the session on disk -----
// What a machine keeps of being signed in: the account it came from, the
// access token and until when it is good, the refresh token that gets the
// next one, and who it is for. In UltraAccount's data folder, readable by
// the owner alone: the tokens sign in as the person.
struct Session {
    std::string url;            // the account (the issuer)
    std::string token;          // the access token
    std::string refreshToken;
    int64_t expiresAt = 0;      // when the access token runs out, seconds since 1970; 0: not known
    std::string userId, email, displayName;

    bool SignedIn() const { return !url.empty() && (!token.empty() || !refreshToken.empty()); }
    // Whether the access token is good for `margin` more seconds.
    bool Fresh(int64_t now, int64_t margin = 60) const { return !token.empty() && (expiresAt == 0 || expiresAt - margin > now); }

    static std::string Path();                       // <data>/UltraAccount/session.json
    static Session Load(const std::string& path = Path());
    bool Save(const std::string& path = Path()) const;
    static void Clear(const std::string& path = Path());
};

// How a browser sign-in starts at the account. Either way it ends the same:
// the person allows the application, and the application is signed in to the
// account they went on with.
enum class SignInStart {
    // The account asks which account: one of those signed in in the browser,
    // another one, or a new one (OpenID Connect's prompt=select_account).
    // With nobody signed in there it is the sign-in page.
    ChooseAccount,
    // The account's sign-up page (prompt=create). The person registers,
    // confirms the address from the mail in the same browser, and comes back
    // signed in to the new account - which takes a mail, so the wait is long.
    CreateAccount,
};
// How long a browser sign-in waits for the person, by how it starts.
inline constexpr int kSignInTimeoutMs = 10 * 60 * 1000;
inline constexpr int kCreateAccountTimeoutMs = 30 * 60 * 1000;

// ----- the client -----
class Client {
public:
    explicit Client(std::string serviceUrl = kDefaultServiceUrl, HttpCall call = UltraNetCall());

    const std::string& Url() const { return url_; }

    // What the account says about itself; asked once and remembered.
    Result<Service> Discover() const;

    // ----- signing in -----
    // The whole browser sign-in, in one blocking call - for a worker thread,
    // never the window's: listens on a port of this machine, hands the
    // account's sign-in address to `openUrl` (from the calling thread; the
    // caller opens it in the browser), waits for the person to come back,
    // exchanges the code and asks who signed in. `isCancelled` is asked a
    // few times a second and ends the wait as "cancelled". The session is
    // returned, not saved. `timeoutMs` 0: as long as `start` usually takes
    // (kSignInTimeoutMs, kCreateAccountTimeoutMs).
    Result<Session> SignIn(const std::function<void(const std::string& url)>& openUrl,
                           const std::function<bool()>& isCancelled = {}, SignInStart start = SignInStart::ChooseAccount,
                           int timeoutMs = 0) const;
    // The session with an access token that is good for the next minute at
    // least: as it is, or with the next tokens for its refresh token (which
    // that spends - save what comes back, or use CurrentSession, which
    // does). "signed_out" when the account no longer takes the refresh token.
    Result<Session> Renewed(const Session& session) const;
    // The tokens given back: the account ends this sign-in's access. The
    // caller clears the session whatever this answers.
    Result<Done> SignOut(const Session& session) const;

    // ----- signed in -----
    Result<Profile> GetProfile(const std::string& token) const;
    Result<std::vector<RecoveryKey>> RecoveryKeys(const std::string& token) const;
    // The key is 32 bytes as 64 hex digits; the answer has the id the
    // application keeps to ask for it again.
    Result<RecoveryKey> StoreRecoveryKey(const std::string& token, const std::string& app, const std::string& label,
                                         const std::string& secretHex) const;
    Result<Done> DeleteRecoveryKey(const std::string& token, const std::string& id) const;

    // ----- recovering a key (anyone holding its id) -----
    Result<RecoveryKeyInfo> GetRecoveryKeyInfo(const std::string& id) const;
    // The masked address the code went to.
    Result<std::string> SendRecoveryCode(const std::string& id, const std::string& channel) const;
    // The key, 64 hex digits. The caller wipes the string once it has it.
    Result<std::string> ReleaseRecoveryKey(const std::string& id, const std::string& code) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& url, const std::string& token,
                            const std::string& body, const std::string& contentType) const;
    // The account's own JSON service, <account>/v1.
    Result<std::string> AskApi(const std::string& method, const std::string& path, const std::string& token,
                               const std::string& jsonBody) const;

    struct Remembered;
    std::string url_;
    HttpCall call_;
    std::shared_ptr<Remembered> remembered_;   // the discovery document, shared by copies
};

// The machine's session, ready to use: read from `path`, its access token
// renewed when it has run out, and written back. What an application calls
// before it asks the account anything:
//
//   auto session = UltraAccount::CurrentSession();
//   if (session) UltraAccount::Client(session.Value().url).RecoveryKeys(session.Value().token);
//
// Applications on one machine share the session and a refresh token is good
// once, so the renewal is made by one of them at a time (a lock file beside
// the session). "signed_out" when nobody is signed in or the account no
// longer knows the session - which is then removed; "network" when the
// account could not be asked, the session kept.
Result<Session> CurrentSession(const HttpCall& call = UltraNetCall(), const std::string& path = Session::Path());

// A message for the person from an error, in their language where the
// account's own description is missing.
std::string Describe(const Error& error);

} // namespace UltraAccount

#endif // ULTRAACCOUNTCLIENT_H

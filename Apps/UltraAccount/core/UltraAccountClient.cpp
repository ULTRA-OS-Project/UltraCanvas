// Apps/UltraAccount/core/UltraAccountClient.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraAccountClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasInstanceLock.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetOAuth2.h"
#include "UltraNet/UltraNetResultText.h"

#include <cctype>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraAccount {

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

// A path segment, and a value of a form: the ids the service hands out are
// letters, digits and dashes, but one read from a vault file is untrusted.
std::string Segment(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

std::string Serialize(const JSONValue& v) {
    return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions());
}

JSONValue Object(std::initializer_list<std::pair<const char*, std::string>> fields) {
    JSONValue v = JSONValue::MakeObject();
    for (const auto& field : fields) v.Set(field.first, JSONValue(field.second));
    return v;
}

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

Error ParseError() {
    return Error{"parse", Tr("The account service's answer could not be read"), 0};
}

constexpr const char* kJson = "application/json";
constexpr const char* kForm = "application/x-www-form-urlencoded";

int64_t Now() {
    return static_cast<int64_t>(std::time(nullptr));
}

Profile ProfileOf(const JSONValue& v) {
    Profile p;
    p.id = v.Get("sub").GetString();
    p.email = v.Get("email").GetString();
    p.displayName = v.Get("name").GetString();
    p.emailVerified = v.Get("email_verified").GetBoolean(false);
    return p;
}

// The tokens of a token endpoint's answer, onto the session they are for.
bool TakeTokens(const JSONValue& v, Session& session) {
    const std::string access = v.Get("access_token").GetString();
    if (access.empty()) return false;
    session.token = access;
    const std::string refresh = v.Get("refresh_token").GetString();
    if (!refresh.empty()) session.refreshToken = refresh;
    const int64_t seconds = v.Get("expires_in").GetInteger(0);
    session.expiresAt = seconds > 0 ? Now() + seconds : 0;
    return true;
}

RecoveryKey RecoveryKeyOf(const JSONValue& v) {
    RecoveryKey k;
    k.id = v.Get("id").GetString();
    k.app = v.Get("app").GetString();
    k.label = v.Get("label").GetString();
    k.createdAt = v.Get("created_at").GetString();
    k.releasedAt = v.Get("released_at").GetString();
    k.releases = static_cast<int>(v.Get("releases").GetInteger(0));
    return k;
}

std::vector<Channel> ChannelsOf(const JSONValue& v) {
    std::vector<Channel> out;
    if (!v.IsArray()) return out;
    for (const JSONValue& c : v.GetElements()) out.push_back(Channel{c.Get("channel").GetString(), c.Get("to").GetString()});
    return out;
}

std::string ReadWhole(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

template <typename T, typename F>
Result<T> Map(const Result<std::string>& body, F&& read) {
    if (!body) return Result<T>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<T>::Fail(ParseError());
    return Result<T>::Succeed(read(*v));
}

Result<Done> Nothing(const Result<std::string>& body) {
    if (!body) return Result<Done>::Fail(body.error);
    return Result<Done>::Succeed(Done{});
}

} // namespace

// The addresses a token-carrying request may go to, and a page the browser
// is sent to: https, or http on this machine for a developer's portal. And
// nothing but the characters an address is written with: the account's
// document names some of these, and one that is opened in the browser is
// handed to the system - where a quote, a dollar sign or a backslash would
// mean something else than an address.
bool MayCarryASignIn(const std::string& url) {
    for (unsigned char c : url) {
        if (c <= 0x20 || c >= 0x7F || c == '"' || c == '\'' || c == '$' || c == '`' || c == '\\' || c == '<' || c == '>' ||
            c == '{' || c == '}' || c == '|' || c == '^') {
            return false;
        }
    }
    if (url.rfind("https://", 0) == 0) return url.size() > 8;
    for (const char* local : {"http://127.0.0.1", "http://localhost"}) {
        const std::string prefix = local;
        if (url.rfind(prefix, 0) != 0) continue;
        if (url.size() == prefix.size() || url[prefix.size()] == ':' || url[prefix.size()] == '/') return true;
    }
    return false;
}

// ===========================================================================
// The HTTP call, the machine
// ===========================================================================
HttpCall UltraNetCall() {
    return [](const HttpRequest& asked) {
        HttpReply out;
        if (!UltraNet_IsInitialized()) UltraNet_Initialize();
        UltraNetHttpRequest request;
        request.url = asked.url;
        request.method = asked.method == "POST" ? UltraNetHttpMethod::Post : asked.method == "PUT" ? UltraNetHttpMethod::Put
                       : asked.method == "DELETE" ? UltraNetHttpMethod::Delete : UltraNetHttpMethod::Get;
        request.options.httpsOnlyRedirects = true;
        request.options.maxReceiveSize = asked.largest > 0 ? asked.largest : int64_t(1) << 20;
        if (asked.largest > 0) {
            request.options.timeoutMs = -1;
            request.options.stallTimeoutMs = 30000;
        }
        request.headers.Set("Accept", kJson);
        if (!asked.authorization.empty()) request.headers.Set("Authorization", asked.authorization);
        if (asked.method == "POST" || asked.method == "PUT") {
            request.headers.Set("Content-Type", asked.contentType.empty() ? kJson : asked.contentType);
            request.body.assign(asked.body.begin(), asked.body.end());
        }
        UltraNetResponse response;
        const UltraNetResult r = UltraNet_HttpRequest(request, response);
        out.status = response.statusCode;
        out.body = response.GetBodyAsString();
        if (!r && r.code != UltraNetResultCode::HttpError) out.error = UltraNet_FailureText(r);
        if (!response.IsComplete()) out.error = UltraNet_FailureText(response);
        return out;
    };
}

std::string DefaultDeviceName() {
#ifdef _WIN32
    wchar_t name[256];
    DWORD size = 256;
    if (GetComputerNameW(name, &size)) return UltraCanvas::PathUtf8Detail::Utf16ToUtf8(std::wstring(name, size));
#else
    char name[256];
    if (gethostname(name, sizeof name) == 0) { name[sizeof name - 1] = 0; if (name[0]) return name; }
#endif
    return Tr("This machine");
}

// ===========================================================================
// The session on disk
// ===========================================================================
std::string Session::Path() {
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasDataFolder(kDataFolderName) / "session.json");
}

Session Session::Load(const std::string& path) {
    Session s;
    std::optional<JSONValue> v = ParseObject(ReadWhole(UltraCanvas::PathFromUtf8(path)));
    if (!v) return s;
    // A file of the earlier account service has a "token" and no
    // "access_token": that service is gone, and so is its session.
    s.url = TrimSlash(v->Get("url").GetString());
    s.token = v->Get("access_token").GetString();
    s.refreshToken = v->Get("refresh_token").GetString();
    s.expiresAt = v->Get("expires_at").GetInteger(0);
    s.userId = v->Get("user_id").GetString();
    s.email = v->Get("email").GetString();
    s.displayName = v->Get("name").GetString();
    return s;
}

bool Session::Save(const std::string& path) const {
    const fs::path file = UltraCanvas::PathFromUtf8(path);
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    JSONValue v = Object({{"url", TrimSlash(url)}, {"access_token", token}, {"refresh_token", refreshToken},
                          {"user_id", userId}, {"email", email}, {"name", displayName}});
    v.Set("expires_at", JSONValue(expiresAt));
    const fs::path temporary = UltraCanvas::PathFromUtf8(path + ".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        // Owner-only before the tokens are in it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        const std::string text = Serialize(v) + "\n";
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) return false;
    }
    fs::rename(temporary, file, ec);
    return !ec;
}

void Session::Clear(const std::string& path) {
    std::error_code ec;
    fs::remove(UltraCanvas::PathFromUtf8(path), ec);
}

// ===========================================================================
// The client
// ===========================================================================
struct Client::Remembered {
    std::mutex mutex;
    std::optional<Service> service;
};

Client::Client(std::string serviceUrl, HttpCall call)
    : url_(TrimSlash(std::move(serviceUrl))), call_(std::move(call)), remembered_(std::make_shared<Remembered>()) {}

Result<std::string> Client::Ask(const std::string& method, const std::string& url, const std::string& token,
                                const std::string& body, const std::string& contentType) const {
    using R = Result<std::string>;
    if (url_.empty()) return R::Fail(Error{"network", Tr("No account service is set"), 0});
    if (!MayCarryASignIn(url_) || !MayCarryASignIn(url)) {
        // The session's tokens travel in these requests.
        return R::Fail(Error{"network", Tr("The account service must be an https:// address"), 0});
    }
    if (!call_) return R::Fail(Error{"network", Tr("The account service could not be reached"), 0});
    HttpRequest request;
    request.method = method;
    request.url = url;
    if (!token.empty()) request.authorization = "Bearer " + token;
    request.body = body;
    request.contentType = contentType;
    const HttpReply reply = call_(request);
    if (!reply.error.empty() || reply.status == 0) {
        return R::Fail(Error{"network", Tr("The account service could not be reached"), reply.status});
    }
    if (reply.status < 200 || reply.status >= 300) {
        std::optional<JSONValue> v = ParseObject(reply.body);
        Error e{v ? v->Get("error").GetString() : std::string(), v ? v->Get("error_description").GetString() : std::string(), reply.status};
        if (e.code.empty()) e.code = "http_" + std::to_string(reply.status);
        if (e.message.empty()) e.message = TrF("The account service answered HTTP {0}", reply.status);
        return R::Fail(e);
    }
    return R::Succeed(reply.body);
}

Result<std::string> Client::AskApi(const std::string& method, const std::string& path, const std::string& token,
                                   const std::string& jsonBody) const {
    return Ask(method, url_ + "/v1" + path, token, jsonBody, kJson);
}

Result<Service> Client::Discover() const {
    using R = Result<Service>;
    {
        std::lock_guard<std::mutex> lock(remembered_->mutex);
        if (remembered_->service) return R::Succeed(*remembered_->service);
    }
    const Result<std::string> body = Ask("GET", url_ + "/.well-known/openid-configuration", {}, {}, {});
    if (!body) {
        Error e = body.error;
        // Not an account at all - the store's root where the account has a
        // host of its own, a mistyped --service: say so, not "HTTP 404".
        if (e.status == 404) e.message = TrF("No ULTRA OS account answers at {0}", url_);
        return R::Fail(e);
    }
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return R::Fail(ParseError());
    Service s;
    s.issuer = TrimSlash(v->Get("issuer").GetString());
    s.authorizationEndpoint = v->Get("authorization_endpoint").GetString();
    s.tokenEndpoint = v->Get("token_endpoint").GetString();
    s.userinfoEndpoint = v->Get("userinfo_endpoint").GetString();
    s.revocationEndpoint = v->Get("revocation_endpoint").GetString();
    s.signupPage = v->Get("ultraos_signup_page").GetString();
    s.accountPage = v->Get("ultraos_account_page").GetString();
    // The document is the account's only if it names the address it was
    // read from (OpenID Connect Discovery, 4.3), and what it names must be
    // as safe to send a token to as the account itself.
    if (s.issuer != url_ || !MayCarryASignIn(s.authorizationEndpoint) || !MayCarryASignIn(s.tokenEndpoint) || !MayCarryASignIn(s.userinfoEndpoint)) {
        return R::Fail(ParseError());
    }
    if (!s.revocationEndpoint.empty() && !MayCarryASignIn(s.revocationEndpoint)) s.revocationEndpoint.clear();
    if (!s.signupPage.empty() && !MayCarryASignIn(s.signupPage)) s.signupPage.clear();
    if (!s.accountPage.empty() && !MayCarryASignIn(s.accountPage)) s.accountPage.clear();
    std::lock_guard<std::mutex> lock(remembered_->mutex);
    remembered_->service = s;
    return R::Succeed(s);
}

Result<Session> Client::SignIn(const std::function<void(const std::string& url)>& openUrl, const std::function<bool()>& isCancelled,
                               SignInStart start, int timeoutMs) const {
    using R = Result<Session>;
    const Result<Service> service = Discover();
    if (!service) return R::Fail(service.error);

    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    UltraNetOAuth2Config config;
    config.authorizationEndpoint = service.Value().authorizationEndpoint;
    config.tokenEndpoint = service.Value().tokenEndpoint;
    config.clientId = kClientId;
    {
        std::istringstream words(kScopes);
        for (std::string scope; words >> scope;) config.scopes.push_back(scope);
    }
    // Port 0: whatever port is free. The account takes any port of this
    // machine for a client registered with http://127.0.0.1/callback.
    config.redirectUri = "http://127.0.0.1:0/callback";
    // Which page of the account the browser opens on: its chooser, or its
    // sign-up page. The request is the same otherwise, and so is its end.
    const bool create = start == SignInStart::CreateAccount;
    config.extraAuthParams["prompt"] = create ? "create" : "select_account";
    if (timeoutMs <= 0) timeoutMs = create ? kCreateAccountTimeoutMs : kSignInTimeoutMs;
    UltraNetOAuth2Token token;
    const UltraNetResult flow = UltraNet_OAuth2AuthorizeInteractive(config, openUrl, token, timeoutMs, isCancelled);
    if (!flow) {
        if (flow.code == UltraNetResultCode::Cancelled) return R::Fail(Error{"cancelled", Tr("The sign-in was cancelled"), 0});
        if (flow.code == UltraNetResultCode::Timeout || flow.code == UltraNetResultCode::ConnectionTimeout) {
            return R::Fail(Error{"timeout", Tr("The sign-in was not finished in the browser in time"), 0});
        }
        if (flow.message.find("access_denied") != std::string::npos) {
            return R::Fail(Error{"denied", Tr("The sign-in was declined in the browser"), 0});
        }
        return R::Fail(Error{"sign_in_failed", TrF("The sign-in did not work: {0}", UltraNet_SignInText(flow)), flow.httpStatus});
    }
    if (!token.IsValid()) return R::Fail(ParseError());

    Session session;
    session.url = url_;
    session.token = token.accessToken;
    session.refreshToken = token.refreshToken;
    session.expiresAt = token.expiresInSeconds > 0 ? Now() + token.expiresInSeconds : 0;
    const Result<Profile> who = GetProfile(session.token);
    if (!who) return R::Fail(who.error);
    session.userId = who.Value().id;
    session.email = who.Value().email;
    session.displayName = who.Value().displayName;
    return R::Succeed(session);
}

Result<Session> Client::Renewed(const Session& session) const {
    using R = Result<Session>;
    const Error signedOut{"signed_out", Tr("You are signed out of your UltraAccount: sign in again"), 0};
    if (!session.SignedIn()) return R::Fail(signedOut);
    if (session.Fresh(Now())) return R::Succeed(session);
    if (session.refreshToken.empty()) return R::Fail(signedOut);
    const Result<Service> service = Discover();
    if (!service) return R::Fail(service.error);
    const std::string form = "grant_type=refresh_token&refresh_token=" + Segment(session.refreshToken) + "&client_id=" + Segment(kClientId);
    const Result<std::string> body = Ask("POST", service.Value().tokenEndpoint, {}, form, kForm);
    if (!body) {
        // The refresh token ran out, was used, or was taken back - a new
        // password, the access taken back on the account's page.
        if (body.error.code == "invalid_grant" || body.error.code == "invalid_client") return R::Fail(signedOut);
        return R::Fail(body.error);
    }
    std::optional<JSONValue> v = ParseObject(body.Value());
    Session renewed = session;
    if (!v || !TakeTokens(*v, renewed)) return R::Fail(ParseError());
    return R::Succeed(renewed);
}

Result<Done> Client::SignOut(const Session& session) const {
    const Result<Service> service = Discover();
    if (!service) return Result<Done>::Fail(service.error);
    if (service.Value().revocationEndpoint.empty()) return Result<Done>::Succeed(Done{});
    // The refresh token takes the whole sign-in with it; without one, the
    // access token alone.
    const std::string& value = session.refreshToken.empty() ? session.token : session.refreshToken;
    if (value.empty()) return Result<Done>::Succeed(Done{});
    return Nothing(Ask("POST", service.Value().revocationEndpoint, {}, "token=" + Segment(value) + "&client_id=" + Segment(kClientId), kForm));
}

Result<Profile> Client::GetProfile(const std::string& token) const {
    const Result<Service> service = Discover();
    if (!service) return Result<Profile>::Fail(service.error);
    return Map<Profile>(Ask("GET", service.Value().userinfoEndpoint, token, {}, {}), ProfileOf);
}

Result<std::vector<RecoveryKey>> Client::RecoveryKeys(const std::string& token) const {
    return Map<std::vector<RecoveryKey>>(AskApi("GET", "/me/recovery-keys", token, {}), [](const JSONValue& v) {
        std::vector<RecoveryKey> out;
        if (v.Get("recovery_keys").IsArray()) {
            for (const JSONValue& k : v.Get("recovery_keys").GetElements()) out.push_back(RecoveryKeyOf(k));
        }
        return out;
    });
}

Result<RecoveryKey> Client::StoreRecoveryKey(const std::string& token, const std::string& app, const std::string& label,
                                             const std::string& secretHex) const {
    return Map<RecoveryKey>(AskApi("POST", "/me/recovery-keys", token,
                                   Serialize(Object({{"app", app}, {"label", label}, {"secret", secretHex}}))),
                            [](const JSONValue& v) { return RecoveryKeyOf(v.Get("recovery_key")); });
}

Result<Done> Client::DeleteRecoveryKey(const std::string& token, const std::string& id) const {
    return Nothing(AskApi("DELETE", "/me/recovery-keys/" + Segment(id), token, {}));
}

Result<RecoveryKeyInfo> Client::GetRecoveryKeyInfo(const std::string& id) const {
    return Map<RecoveryKeyInfo>(AskApi("GET", "/recovery-keys/" + Segment(id), {}, {}), [](const JSONValue& v) {
        RecoveryKeyInfo info;
        info.id = v.Get("id").GetString();
        info.app = v.Get("app").GetString();
        info.label = v.Get("label").GetString();
        info.channels = ChannelsOf(v.Get("channels"));
        return info;
    });
}

Result<std::string> Client::SendRecoveryCode(const std::string& id, const std::string& channel) const {
    return Map<std::string>(AskApi("POST", "/recovery-keys/" + Segment(id) + "/code", {}, Serialize(Object({{"channel", channel}}))),
                            [](const JSONValue& v) { return v.Get("to").GetString(); });
}

Result<std::string> Client::ReleaseRecoveryKey(const std::string& id, const std::string& code) const {
    return Map<std::string>(AskApi("POST", "/recovery-keys/" + Segment(id) + "/release", {}, Serialize(Object({{"code", code}}))),
                            [](const JSONValue& v) { return v.Get("secret").GetString(); });
}

// ===========================================================================
// The machine's session, renewed by one application at a time
// ===========================================================================
Result<Session> CurrentSession(const HttpCall& call, const std::string& path) {
    using R = Result<Session>;
    // This process's threads one at a time, then the machine's processes: a
    // refresh token is good once, and two renewals with the same one would
    // end the sign-in for both (the account takes the second for a copy).
    static std::mutex inProcess;
    std::lock_guard<std::mutex> guard(inProcess);
    UltraCanvas::InstanceLock lock;
    for (int tries = 0; tries < 300; ++tries) {
        // Held elsewhere: another application is renewing right now - a
        // moment's work. No backend, or no file: go on without.
        if (lock.Acquire(path + ".lock") != UltraCanvas::InstanceLockResult::HeldElsewhere) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    const Session saved = Session::Load(path);   // after the lock: what the other application wrote
    if (!saved.SignedIn()) {
        return R::Fail(Error{"signed_out", Tr("Not signed in to an UltraAccount on this machine"), 0});
    }
    if (saved.Fresh(Now())) return R::Succeed(saved);
    const Result<Session> renewed = Client(saved.url, call).Renewed(saved);
    if (!renewed) {
        if (renewed.error.code == "signed_out") Session::Clear(path);
        return renewed;
    }
    // The old refresh token is spent: if the new one cannot be written, the
    // session works until the access token runs out and is then signed out.
    renewed.Value().Save(path);
    return renewed;
}

std::string Describe(const Error& error) {
    if (!error.message.empty()) return error.message;
    if (error.code == "network") return Tr("The account service could not be reached");
    return Tr("The account service refused the request");
}

} // namespace UltraAccount

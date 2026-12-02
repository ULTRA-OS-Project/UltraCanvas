// Tests/UltraAccountClientTests.cpp
// The client of the ULTRA OS account (Apps/UltraAccount/core/
// UltraAccountClient.h), against an account answered from a table: what the
// account says about itself and what the client refuses to believe, an
// access token renewed with the refresh token and the session written back,
// a session the account no longer knows removed, and the recovery keys'
// addresses and bodies. Nothing here touches the network; the browser
// sign-in itself is UltraNet's (Tests/UltraNet/test_oauth2.cpp) and the
// portal's (Server/UltraStorePortal/tests/test_recovery.py).
//
// Self-contained: no test framework, no window.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "../Apps/UltraAccount/core/UltraAccountClient.h"

#include "../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraAccount;
namespace fs = std::filesystem;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static const std::string kAccount = "https://account.ultraos.example";

static std::string Discovery(const std::string& issuer = kAccount, const std::string& tokenEndpoint = kAccount + "/oauth/token") {
    return "{\"issuer\":\"" + issuer + "\",\"authorization_endpoint\":\"" + kAccount + "/oauth/authorize\",\"token_endpoint\":\"" +
           tokenEndpoint + "\",\"userinfo_endpoint\":\"" + kAccount + "/oauth/userinfo\",\"revocation_endpoint\":\"" + kAccount +
           "/oauth/revoke\",\"ultraos_signup_page\":\"" + kAccount + "/signup/\",\"ultraos_account_page\":\"" + kAccount + "/\"}";
}

// An account answered from a function, with everything asked written down.
struct FakeAccount {
    std::vector<HttpRequest> asked;
    std::function<HttpReply(const HttpRequest&)> answer;

    HttpCall Call() {
        return [this](const HttpRequest& request) {
            asked.push_back(request);
            if (request.url == kAccount + "/.well-known/openid-configuration") return HttpReply{200, Discovery(), ""};
            return answer ? answer(request) : HttpReply{404, "{}", ""};
        };
    }
    int Count(const std::string& url) const {
        int n = 0;
        for (const HttpRequest& request : asked) n += request.url == url ? 1 : 0;
        return n;
    }
    const HttpRequest* Last(const std::string& url) const {
        for (auto it = asked.rbegin(); it != asked.rend(); ++it) if (it->url == url) return &*it;
        return nullptr;
    }
};

static std::string TempFile(const std::string& name) {
    const fs::path folder = fs::temp_directory_path() / "ultraaccount-client-tests";
    fs::create_directories(folder);
    const fs::path file = folder / name;
    std::error_code ec;
    fs::remove(file, ec);
    return UltraCanvas::PathToUtf8(file);
}

static std::string ReadText(const std::string& path) {
    std::ifstream in(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

static Session SignedIn(int64_t expiresIn) {
    Session s;
    s.url = kAccount;
    s.token = "access-1";
    s.refreshToken = "refresh-1";
    s.expiresAt = static_cast<int64_t>(std::time(nullptr)) + expiresIn;
    s.userId = "sub-1";
    s.email = "dana@example.org";
    s.displayName = "Dana";
    return s;
}

static void TestDiscovery() {
    std::printf("discovery\n");
    FakeAccount account;
    Client client(kAccount + "/", account.Call());   // a trailing slash is the same account
    const auto service = client.Discover();
    Check(static_cast<bool>(service), "the account's document is read");
    if (service) {
        Check(service.Value().issuer == kAccount, "the issuer");
        Check(service.Value().tokenEndpoint == kAccount + "/oauth/token", "the token endpoint");
        Check(service.Value().signupPage == kAccount + "/signup/", "the page to register on");
        Check(service.Value().accountPage == kAccount + "/", "the account's page");
    }
    client.Discover();
    Client copy = client;
    copy.Discover();
    Check(account.Count(kAccount + "/.well-known/openid-configuration") == 1, "asked once, remembered by the client and its copies");

    // A document that names another issuer is not this account's.
    int calls = 0;
    Client impostor(kAccount, [&](const HttpRequest&) { ++calls; return HttpReply{200, Discovery("https://elsewhere.example"), ""}; });
    Check(impostor.Discover().error.code == "parse", "another issuer's document is refused");
    // Nor is one that would send the tokens over plain http.
    Client plain(kAccount, [](const HttpRequest&) { return HttpReply{200, Discovery(kAccount, "http://account.ultraos.example/oauth/token"), ""}; });
    Check(plain.Discover().error.code == "parse", "an http token endpoint is refused");
    // Nor one whose pages are not addresses: what the browser is sent to is
    // handed to the system, and must be nothing but an address.
    Client quoted(kAccount, [](const HttpRequest&) {
        std::string document = Discovery();
        const std::string page = kAccount + "/signup/";
        document.replace(document.find(page), page.size(), kAccount + "/signup/$(touch x)");
        return HttpReply{200, document, ""};
    });
    const auto careful = quoted.Discover();
    Check(careful && careful.Value().signupPage.empty() && careful.Value().accountPage == kAccount + "/", "a page that is not an address is dropped");
    Client shell(kAccount, [](const HttpRequest&) { return HttpReply{200, Discovery(kAccount, kAccount + "/oauth/token`id`"), ""}; });
    Check(shell.Discover().error.code == "parse", "an endpoint that is not an address is refused");
    // Not an account at all.
    Client store(kAccount, [](const HttpRequest&) { return HttpReply{404, "<html>Not Found</html>", ""}; });
    const auto missing = store.Discover();
    Check(!missing && missing.error.status == 404 && missing.error.message.find(kAccount) != std::string::npos,
          "an address without an account says which address");
    // Unreachable.
    Client offline(kAccount, [](const HttpRequest&) { return HttpReply{0, "", "no route"}; });
    Check(offline.Discover().error.code == "network", "an account that cannot be reached is a network error");

    // The account is https, or this machine.
    int asked = 0;
    const HttpCall counting = [&](const HttpRequest&) { ++asked; return HttpReply{200, "{}", ""}; };
    Check(Client("http://account.ultraos.example", counting).Discover().error.code == "network", "http is refused");
    Check(Client("http://127.0.0.1.attacker.example", counting).Discover().error.code == "network", "a host that only begins like this machine is refused");
    Check(Client("", counting).Discover().error.code == "network", "no address is refused");
    Check(asked == 0, "and none of them was asked anything");
    Client local("http://127.0.0.1:8000", [](const HttpRequest& request) {
        const std::string root = "http://127.0.0.1:8000";
        if (request.url != root + "/.well-known/openid-configuration") return HttpReply{404, "{}", ""};
        return HttpReply{200, "{\"issuer\":\"" + root + "\",\"authorization_endpoint\":\"" + root + "/oauth/authorize\",\"token_endpoint\":\"" + root +
                                  "/oauth/token\",\"userinfo_endpoint\":\"" + root + "/oauth/userinfo\"}", ""};
    });
    Check(static_cast<bool>(local.Discover()), "a developer's portal on this machine is an account");
}

static void TestRenewal() {
    std::printf("renewal\n");
    FakeAccount account;
    account.answer = [](const HttpRequest& request) {
        if (request.url == kAccount + "/oauth/token") {
            return HttpReply{200, "{\"access_token\":\"access-2\",\"refresh_token\":\"refresh-2\",\"expires_in\":3600,\"token_type\":\"Bearer\"}", ""};
        }
        return HttpReply{404, "{}", ""};
    };
    Client client(kAccount, account.Call());

    const auto kept = client.Renewed(SignedIn(3600));
    Check(kept && kept.Value().token == "access-1" && account.Count(kAccount + "/oauth/token") == 0, "a token that is still good is kept, and nothing asked");

    const int64_t before = static_cast<int64_t>(std::time(nullptr));
    const auto renewed = client.Renewed(SignedIn(-10));
    Check(static_cast<bool>(renewed), "a token that ran out is renewed");
    if (renewed) {
        Check(renewed.Value().token == "access-2" && renewed.Value().refreshToken == "refresh-2", "the next tokens are the session's");
        Check(renewed.Value().expiresAt >= before + 3600 && renewed.Value().expiresAt <= before + 3605, "and until when they are good");
        Check(renewed.Value().email == "dana@example.org" && renewed.Value().userId == "sub-1", "who it is for stays");
    }
    const HttpRequest* asked = account.Last(kAccount + "/oauth/token");
    Check(asked && asked->method == "POST" && asked->contentType == "application/x-www-form-urlencoded" && asked->authorization.empty(),
          "the token endpoint is asked with a form and no bearer");
    Check(asked && asked->body == "grant_type=refresh_token&refresh_token=refresh-1&client_id=ultraaccount", "the form names the grant, the token and the client");

    // A session that expires within the minute is renewed too.
    Check(client.Renewed(SignedIn(30)).Value().token == "access-2", "a token good for less than a minute is renewed");

    // The account no longer takes the refresh token.
    FakeAccount gone;
    gone.answer = [](const HttpRequest&) { return HttpReply{400, "{\"error\":\"invalid_grant\",\"error_description\":\"The refresh token is wrong\"}", ""}; };
    Check(Client(kAccount, gone.Call()).Renewed(SignedIn(-10)).error.code == "signed_out", "a refused refresh token is signed out");
    Session noRefresh = SignedIn(-10);
    noRefresh.refreshToken.clear();
    Check(Client(kAccount, gone.Call()).Renewed(noRefresh).error.code == "signed_out", "an expired token without a refresh token is signed out");
    Check(client.Renewed(Session{}).error.code == "signed_out", "no session is signed out");
    // The account could not be asked: that is not being signed out.
    FakeAccount down;
    down.answer = [](const HttpRequest&) { return HttpReply{0, "", "timeout"}; };
    Check(Client(kAccount, down.Call()).Renewed(SignedIn(-10)).error.code == "network", "an unreachable account is a network error");
    FakeAccount broken;
    broken.answer = [](const HttpRequest&) { return HttpReply{200, "{\"token_type\":\"Bearer\"}", ""}; };
    Check(Client(kAccount, broken.Call()).Renewed(SignedIn(-10)).error.code == "parse", "an answer without a token is not one");
}

static void TestSessionFile() {
    std::printf("the session on disk\n");
    const std::string path = TempFile("session.json");
    Check(!Session::Load(path).SignedIn(), "no file is no session");
    Check(SignedIn(3600).Save(path), "a session is written");
    const Session loaded = Session::Load(path);
    Check(loaded.SignedIn() && loaded.token == "access-1" && loaded.refreshToken == "refresh-1" && loaded.email == "dana@example.org" &&
          loaded.displayName == "Dana" && loaded.userId == "sub-1" && loaded.url == kAccount && loaded.expiresAt == SignedIn(3600).expiresAt,
          "and read back whole");
#ifndef _WIN32
    const fs::perms perms = fs::status(UltraCanvas::PathFromUtf8(path)).permissions();
    Check((perms & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none, "readable by its owner alone");
#endif
    // What the earlier account service's application left behind.
    {
        std::ofstream old(UltraCanvas::PathFromUtf8(path), std::ios::binary | std::ios::trunc);
        old << "{\"url\":\"https://store.ultraos.eu/account\",\"token\":\"us_old\",\"user_id\":\"u-1\",\"email\":\"dana@example.org\",\"device_id\":\"d-1\"}";
    }
    Check(!Session::Load(path).SignedIn(), "a file of the earlier account service is no session");

    // CurrentSession: fresh as it is.
    FakeAccount account;
    account.answer = [](const HttpRequest& request) {
        if (request.url == kAccount + "/oauth/token") return HttpReply{200, "{\"access_token\":\"access-2\",\"refresh_token\":\"refresh-2\",\"expires_in\":3600}", ""};
        return HttpReply{404, "{}", ""};
    };
    Check(CurrentSession(account.Call(), path).error.code == "signed_out", "nobody signed in: signed_out");
    SignedIn(3600).Save(path);
    auto current = CurrentSession(account.Call(), path);
    Check(current && current.Value().token == "access-1" && account.asked.empty(), "a good session is handed out as it is");
    // Run out: renewed, and written back for the next application.
    SignedIn(-10).Save(path);
    current = CurrentSession(account.Call(), path);
    Check(current && current.Value().token == "access-2", "a session that ran out is renewed");
    Check(Session::Load(path).refreshToken == "refresh-2" && Session::Load(path).token == "access-2", "and the next tokens are on disk");
    const size_t askedSoFar = account.asked.size();
    current = CurrentSession(account.Call(), path);
    Check(current && current.Value().token == "access-2" && account.asked.size() == askedSoFar, "the next application finds it renewed and asks nothing");
    // The account could not be asked: the session stays.
    FakeAccount down;
    down.answer = [](const HttpRequest&) { return HttpReply{0, "", "timeout"}; };
    SignedIn(-10).Save(path);
    Check(CurrentSession(down.Call(), path).error.code == "network" && Session::Load(path).SignedIn(), "an unreachable account keeps the session");
    // The account no longer knows it: removed.
    FakeAccount gone;
    gone.answer = [](const HttpRequest&) { return HttpReply{400, "{\"error\":\"invalid_grant\"}", ""}; };
    Check(CurrentSession(gone.Call(), path).error.code == "signed_out", "a session the account no longer knows is signed out");
    Check(!fs::exists(UltraCanvas::PathFromUtf8(path)), "and its file removed");
    Check(ReadText(path).empty(), "nothing of the tokens is left");
    Session::Clear(path);
    Session::Clear(path + ".lock");
}

static void TestSignedIn() {
    std::printf("signed in\n");
    FakeAccount account;
    account.answer = [](const HttpRequest& request) {
        if (request.url == kAccount + "/oauth/userinfo") {
            if (request.authorization != "Bearer access-1") return HttpReply{401, "{\"error\":\"invalid_token\",\"error_description\":\"The access token is wrong\"}", ""};
            return HttpReply{200, "{\"sub\":\"sub-1\",\"name\":\"Dana\",\"email\":\"dana@example.org\",\"email_verified\":true}", ""};
        }
        if (request.url == kAccount + "/oauth/revoke") return HttpReply{200, "{}", ""};
        if (request.url == kAccount + "/v1/me/recovery-keys" && request.method == "GET") {
            return HttpReply{200, "{\"recovery_keys\":[{\"id\":\"e-1\",\"app\":\"UltraAuthenticator\",\"label\":\"dana-laptop\",\"created_at\":\"2026-12-02T10:00:00+00:00\","
                                  "\"released_at\":\"\",\"releases\":0}],\"channels\":[{\"channel\":\"email\",\"to\":\"da***@example.org\"}]}", ""};
        }
        if (request.url == kAccount + "/v1/me/recovery-keys" && request.method == "POST") {
            return HttpReply{201, "{\"recovery_key\":{\"id\":\"e-2\",\"app\":\"UltraAuthenticator\",\"label\":\"dana-laptop\",\"created_at\":\"2026-12-02T10:00:00+00:00\","
                                  "\"released_at\":\"\",\"releases\":0},\"channels\":[]}", ""};
        }
        if (request.url == kAccount + "/v1/me/recovery-keys/e-2" && request.method == "DELETE") return HttpReply{200, "{\"deleted\":true}", ""};
        if (request.url == kAccount + "/v1/recovery-keys/e-2" && request.method == "GET") {
            return HttpReply{200, "{\"id\":\"e-2\",\"app\":\"UltraAuthenticator\",\"label\":\"dana-laptop\",\"channels\":[{\"channel\":\"email\",\"to\":\"da***@example.org\"}]}", ""};
        }
        if (request.url == kAccount + "/v1/recovery-keys/e-2/code") return HttpReply{200, "{\"sent\":true,\"channel\":\"email\",\"to\":\"da***@example.org\"}", ""};
        if (request.url == kAccount + "/v1/recovery-keys/e-2/release") {
            if (request.body.find("\"123456\"") == std::string::npos) return HttpReply{400, "{\"error\":\"bad_code\",\"error_description\":\"The code is wrong or has run out: ask for a new one\"}", ""};
            return HttpReply{200, "{\"secret\":\"c3c3\",\"app\":\"UltraAuthenticator\"}", ""};
        }
        return HttpReply{404, "{\"error\":\"no_such_key\",\"error_description\":\"No such recovery key\"}", ""};
    };
    Client client(kAccount, account.Call());

    const auto who = client.GetProfile("access-1");
    Check(who && who.Value().id == "sub-1" && who.Value().email == "dana@example.org" && who.Value().displayName == "Dana" && who.Value().emailVerified,
          "the account says who signed in");
    const auto stranger = client.GetProfile("nonsense");
    Check(!stranger && stranger.error.status == 401 && stranger.error.code == "invalid_token", "a wrong token is refused as the account says");

    const auto keys = client.RecoveryKeys("access-1");
    Check(keys && keys.Value().size() == 1 && keys.Value()[0].id == "e-1" && keys.Value()[0].label == "dana-laptop", "the recovery keys are listed");
    Check(account.Last(kAccount + "/v1/me/recovery-keys")->authorization == "Bearer access-1", "with the session's token");

    const auto stored = client.StoreRecoveryKey("access-1", "UltraAuthenticator", "dana-laptop", "c3c3");
    Check(stored && stored.Value().id == "e-2", "a key is stored (201) and its id handed back");
    const HttpRequest* post = account.Last(kAccount + "/v1/me/recovery-keys");
    Check(post && post->contentType == "application/json" && post->body.find("\"secret\"") != std::string::npos && post->body.find("\"app\"") != std::string::npos,
          "as JSON naming the app and the secret");
    Check(static_cast<bool>(client.DeleteRecoveryKey("access-1", "e-2")), "and removed");

    const auto info = client.GetRecoveryKeyInfo("e-2");
    Check(info && info.Value().app == "UltraAuthenticator" && info.Value().channels.size() == 1 && info.Value().channels[0].to == "da***@example.org",
          "anyone holding the id learns what it is for and where a code goes");
    Check(account.Last(kAccount + "/v1/recovery-keys/e-2")->authorization.empty(), "without a token");
    const auto sent = client.SendRecoveryCode("e-2", "email");
    Check(sent && sent.Value() == "da***@example.org", "a code is sent");
    const auto wrong = client.ReleaseRecoveryKey("e-2", "000000");
    Check(!wrong && wrong.error.code == "bad_code" && Describe(wrong.error).find("wrong") != std::string::npos, "a wrong code is the account's error, in its words");
    const auto released = client.ReleaseRecoveryKey("e-2", "123456");
    Check(released && released.Value() == "c3c3", "the right code releases the key");

    // An id read from a vault file is untrusted: it stays one path segment.
    client.GetRecoveryKeyInfo("../../oauth/token?x=1");
    Check(account.asked.back().url == kAccount + "/v1/recovery-keys/..%2F..%2Foauth%2Ftoken%3Fx%3D1", "an id cannot leave its place in the address");

    Check(static_cast<bool>(client.SignOut(SignedIn(3600))), "signing out gives the tokens back");
    const HttpRequest* revoke = account.Last(kAccount + "/oauth/revoke");
    Check(revoke && revoke->body == "token=refresh-1&client_id=ultraaccount", "the refresh token, which takes the sign-in with it");
}

int main() {
    TestDiscovery();
    TestRenewal();
    TestSessionFile();
    TestSignedIn();
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

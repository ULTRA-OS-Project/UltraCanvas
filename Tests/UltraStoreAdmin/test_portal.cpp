// Tests/UltraStoreAdmin/test_portal.cpp
// What waits for the operator at the portal: the sign-in and what it sends,
// the list read, what is new since the last look, the session's end, the
// addresses a password and a browser may go to, and the file it is kept in.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "admin_helpers.h"

#include "PortalQueue.h"

#include <map>

using namespace UltraStoreAdmin;
using namespace admin_test;
using UltraStore::HttpReply;

namespace {

// A portal that answers from a map ("GET <url>") and notes what it was asked.
struct FakePortal {
    std::map<std::string, HttpReply> answers;
    std::vector<std::string> asked;   // "<bearer>|GET <url>|<body>"
    PortalClient::Connect Connect() {
        return [this](const std::string& bearer) {
            return [this, bearer](const std::string& method, const std::string& url, const std::string& body) {
                asked.push_back(bearer + "|" + method + " " + url + "|" + body);
                const auto it = answers.find(method + " " + url);
                return it == answers.end() ? HttpReply{0, {}, "no answer"} : it->second;
            };
        };
    }
};

const char* kList = R"({"count": 4, "url": "https://store.example/operator/", "groups": [
  {"kind": "ads", "name": "Ads to confirm", "count": 2, "oldest": "2026-12-20T09:00:00Z", "yours": true, "url": "https://store.example/operator/promote/ads/",
   "items": [{"id": "ad-1-a", "title": "Posters", "by": "Harbour Print", "since": "2026-12-20T09:00:00Z", "url": "https://store.example/operator/promote/ads/1/"},
             {"id": "ad-2-a", "title": "Aura lamp", "by": "Acme", "since": "2026-12-26T09:00:00Z", "url": "https://store.example/operator/promote/ads/2/"}]},
  {"kind": "apps", "name": "App releases", "count": 0, "oldest": null, "yours": true, "url": "https://store.example/operator/", "items": []},
  {"kind": "reports", "name": "Reports", "count": 2, "oldest": "2026-12-27T08:00:00Z", "yours": false, "url": "https://store.example/operator/reports/",
   "items": [{"id": "report-7", "title": "org.acme.lamp", "by": "", "since": "2026-12-27T08:00:00Z", "url": "https://store.example/operator/reports/7/"}]}],
  "notices": [{"kind": "policy", "text": "No policy is in force.", "url": "https://store.example/operator/promote/policy/"}]})";

} // namespace

TEST(what_waits_is_read_and_counted_for_the_role) {
    const auto list = ParseWaiting(kList);
    REQUIRE(list.Ok());
    REQUIRE_EQ(list.Value().count, 4);
    REQUIRE_EQ(list.Value().Yours(), 2);          // the reports are somebody else's to decide
    REQUIRE_EQ(list.Value().groups.size(), size_t(3));
    REQUIRE_EQ(list.Value().groups[0].items[1].by, std::string("Acme"));
    REQUIRE_EQ(list.Value().groups[1].oldest, std::string());
    REQUIRE_EQ(list.Value().notices[0].kind, std::string("policy"));
    REQUIRE(ParseWaiting("[]").error.code == UltraStore::ErrorCode::ParseError);
    REQUIRE(ParseWaiting("<html>").error.code == UltraStore::ErrorCode::ParseError);
    REQUIRE(ParseWaiting("{}").error.code == UltraStore::ErrorCode::ParseError);
}

TEST(each_entry_is_told_once_and_again_when_it_is_sent_again) {
    auto list = ParseWaiting(kList).Value();
    std::set<std::string> told;
    REQUIRE_EQ(NewSince(list, told).size(), size_t(2));   // the operator's own, not the reports
    REQUIRE(NewSince(list, told).empty());
    list.groups[0].items[0].id = "ad-1-b";                // changed and sent again
    const auto fresh = NewSince(list, told);
    REQUIRE_EQ(fresh.size(), size_t(1));
    REQUIRE_EQ(fresh[0].title, std::string("Posters"));
    REQUIRE(!told.count("ad-1-a"));                       // what no longer waits is forgotten
}

TEST(how_long_it_waits) {
    REQUIRE_EQ(DaysWaiting("2026-12-20T09:00:00Z", "2026-12-27"), 7);
    REQUIRE_EQ(DaysWaiting("2026-12-31T23:59:00Z", "2027-01-01"), 1);
    REQUIRE_EQ(DaysWaiting("2026-12-27T09:00:00Z", "2026-12-27"), 0);
    REQUIRE_EQ(DaysWaiting("2027-01-01T09:00:00Z", "2026-12-27"), 0);
    REQUIRE_EQ(DaysWaiting("", "2026-12-27"), 0);
}

TEST(an_operator_signs_in_asks_and_signs_out) {
    FakePortal portal;
    portal.answers["POST https://store.example/v1/operators/signin"] =
        {200, R"({"token": "tok", "hours": 12, "operator": {"name": "Olivia", "role": "admin"}})", {}};
    const auto session = PortalClient("https://store.example/", {}, portal.Connect()).SignIn("o@example.org", "secret", "123 456");
    REQUIRE(session.Ok());
    REQUIRE_EQ(session.Value().token, std::string("tok"));
    REQUIRE_EQ(session.Value().name, std::string("Olivia"));
    REQUIRE(portal.asked[0].rfind("|POST ", 0) == 0);     // no bearer goes with a sign-in
    REQUIRE(portal.asked[0].find("\"totp\"") != std::string::npos);
    REQUIRE(portal.asked[0].find("123456") != std::string::npos);
    PortalClient("https://store.example", {}, portal.Connect()).SignIn("o@example.org", "secret", "abcd-efgh");
    REQUIRE(portal.asked[1].find("\"recovery_code\"") != std::string::npos);

    const PortalClient client("https://store.example", "tok", portal.Connect());
    portal.answers["GET https://store.example/v1/operators/waiting"] = {200, kList, {}};
    REQUIRE_EQ(client.Waiting().Value().Yours(), 2);
    REQUIRE(portal.asked[2].rfind("tok|GET ", 0) == 0);
    portal.answers["POST https://store.example/v1/operators/signout"] = {200, R"({"signed_out": true})", {}};
    REQUIRE(client.SignOut().Ok());
}

TEST(what_the_portal_refuses_is_said_in_its_words) {
    FakePortal portal;
    const PortalClient client("https://store.example", "tok", portal.Connect());
    REQUIRE(client.Waiting().error.code == UltraStore::ErrorCode::NetworkError);
    REQUIRE(!client.SignOut().Ok());
    portal.answers["GET https://store.example/v1/operators/waiting"] = {401, R"({"error": "unauthorized"})", {}};
    REQUIRE_EQ(client.Waiting().error.detail, std::string("signed_out"));
    portal.answers["GET https://store.example/v1/operators/waiting"] = {404, "Not Found", {}};
    REQUIRE(client.Waiting().error.code == UltraStore::ErrorCode::NotFound);
    portal.answers["POST https://store.example/v1/operators/signin"] =
        {401, R"({"error": "two_factor_required", "error_description": "The code is missing."})", {}};
    const auto refused = client.SignIn("o@example.org", "secret");
    REQUIRE_EQ(refused.error.detail, std::string("two_factor_required"));
    REQUIRE_EQ(refused.error.message, std::string("The code is missing."));
    REQUIRE_EQ(PortalClient("https://store.example", {}, portal.Connect()).Waiting().error.detail, std::string("signed_out"));
}

TEST(a_password_goes_over_https_and_only_the_portals_pages_open) {
    REQUIRE_EQ(PortalAddress(" https://store.example/ "), std::string("https://store.example"));
    REQUIRE_EQ(PortalAddress("http://127.0.0.1:8123"), std::string("http://127.0.0.1:8123"));
    REQUIRE_EQ(PortalAddress("http://localhost"), std::string("http://localhost"));
    for (const char* bad : {"http://store.example", "store.example", "", "ftp://store.example", "https://", "http://localhost.example.org",
                            "https://me:pass@store.example", "http://127.0.0.1@store.example"})
        REQUIRE_EQ(PortalAddress(bad), std::string());
    FakePortal portal;
    REQUIRE(!PortalClient("http://store.example", {}, portal.Connect()).SignIn("o@example.org", "secret").Ok());
    REQUIRE(portal.asked.empty());                        // nothing was sent
    REQUIRE(IsPortalPage("https://store.example", "https://Store.example/operator/"));
    for (const char* bad : {"https://store.example.org/", "http://store.example/", "https://store.example@evil.example/", "javascript:alert(1)", "file:///etc/passwd", ""})
        REQUIRE(!IsPortalPage("https://store.example", bad));
}

TEST(the_session_is_kept_in_the_users_own_file) {
    const std::string dir = TempDir("portal"), file = Join(dir, "portal.json");
    REQUIRE_EQ(PortalSettings::Load(file).url, std::string(kDefaultPortalUrl));
    PortalSettings s;
    s.url = "https://store.example"; s.email = "o@example.org"; s.token = "tok"; s.name = "Olivia"; s.role = "admin"; s.offer = false;
    REQUIRE(s.Save(file));
    const PortalSettings read = PortalSettings::Load(file);
    REQUIRE_EQ(read.url + read.email + read.token + read.name + read.role, std::string("https://store.exampleo@example.orgtokOliviaadmin"));
    REQUIRE(!read.offer);
#ifndef _WIN32
    const auto mode = std::filesystem::status(UltraCanvas::PathFromUtf8(file)).permissions();
    REQUIRE((mode & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none);
#endif
    WriteFile(file, "not json");
    REQUIRE(PortalSettings::Load(file).token.empty());
    RemoveDir(dir);
}

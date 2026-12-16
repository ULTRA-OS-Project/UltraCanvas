// Tests/UltraNewsAdminClientTest.cpp
// ULTRA OS News Admin's client (Apps/UltraNewsAdmin/core) against the news
// service's answers, with no network: an HTTP call that answers from what the
// test expects - who the bearer is, the list, a post saved and published, a
// refusal and a session that is over - and the times the editor shows and
// sends (UTC on the wire, the person's own zone in the fields).
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "NewsAdminClient.h"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraNewsAdmin;

namespace {
int g_failures = 0;
void Check(bool ok, const std::string& what) {
    std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!ok) ++g_failures;
}

struct Fake {
    std::vector<UltraAccount::HttpRequest> asked;
    int status = 200;
    std::string body;
    HttpCall Call() {
        return [this](const UltraAccount::HttpRequest& request) {
            asked.push_back(request);
            return HttpReply{status, body, {}};
        };
    }
};

const char* kPost = R"({"id": 7, "slug": "ultra-os-13", "title": "ULTRA OS 1.3", "summary": "Out today.",
    "category": "release", "category_name": "Release", "pinned": true, "published": "2026-12-16T10:00:00Z",
    "expires": "", "updated": "2026-12-16T10:05:00Z", "url": "https://store.ultraos.eu/news/ultra-os-13/",
    "link": "https://ultraos.eu/1.3", "state": "live", "body": "Lots.", "own_link": "https://ultraos.eu/1.3",
    "author": "Rita", "created": "2026-12-15T08:00:00Z"})";
} // namespace

void TestClient() {
    std::cout << "The client\n";
    Fake fake;
    NewsAdminClient service("https://store.example/news/", "secret", fake.Call());

    fake.body = R"({"id": "4", "email": "rita@example.org", "name": "Rita", "role": "reviewer", "may_write": true})";
    const auto me = service.Me();
    Check(me && me.Value().name == "Rita" && me.Value().role == "reviewer" && me.Value().mayWrite, "who the bearer is");
    Check(fake.asked.back().url == "https://store.example/news/v1/admin/me" && fake.asked.back().authorization == "Bearer secret",
          "the address and the bearer");

    fake.body = std::string(R"({"posts": [)") + kPost + R"(], "total": 1})";
    PostFilter filter;
    filter.state = "live";
    filter.query = "1.3 out";
    const auto posts = service.Posts(filter);
    Check(posts && posts.Value().size() == 1, "the list");
    Check(fake.asked.back().url == "https://store.example/news/v1/admin/posts?state=live&q=1.3%20out", "the filter in the query");
    const Post& p = posts.Value()[0];
    Check(p.id == 7 && p.slug == "ultra-os-13" && p.category == "release" && p.pinned && p.state == "live" && p.Readable() &&
              p.body == "Lots." && p.link == "https://ultraos.eu/1.3" && p.author == "Rita" && p.publishedAt == "2026-12-16T10:00:00Z",
          "a post read");

    Post fresh;
    fresh.title = "Hello";
    fresh.summary = "First.";
    fresh.category = "announcement";
    fake.status = 201;
    fake.body = kPost;
    Check(service.Save(fresh, true) && fake.asked.back().method == "POST" && fake.asked.back().url == "https://store.example/news/v1/admin/posts",
          "a new post is a POST");
    const std::string sent = fake.asked.back().body;
    Check(sent.find("\"publish\":true") != std::string::npos && sent.find("\"slug\"") == std::string::npos &&
              sent.find("\"published_at\":\"\"") != std::string::npos,
          "publish now; no address: the service makes one");
    fake.status = 200;
    Check(service.Save(p) && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/news/v1/admin/posts/7" &&
              fake.asked.back().body.find("\"publish\"") == std::string::npos,
          "a post that has an id is a PUT");
    Check(service.Unpublish(7) && fake.asked.back().url == "https://store.example/news/v1/admin/posts/7/unpublish", "withdrawn");
    Check(service.Publish(7) && fake.asked.back().url == "https://store.example/news/v1/admin/posts/7/publish", "published");
    fake.body = R"({"deleted": 7})";
    Check(service.Delete(7) && fake.asked.back().method == "DELETE", "deleted");

    fake.status = 403;
    fake.body = R"({"error": "forbidden", "error_description": "The role auditor reads the news and changes nothing"})";
    const auto refused = service.Save(p);
    Check(!refused && refused.error.code == "forbidden" && refused.error.status == 403 &&
              refused.error.message == "The role auditor reads the news and changes nothing",
          "a refusal, in the service's words");
    fake.status = 401;
    fake.body = R"({"error": "unauthorized", "error_description": "The session is over: sign in again"})";
    Check(!service.Me() && service.Me().error.status == 401, "a session that is over");
    fake.status = 200;
    fake.body = "<html>gateway</html>";
    Check(!service.Posts() && service.Posts().error.code == "parse", "an answer that is no answer");
    Check(!NewsAdminClient("https://store.example/news", "").Me(), "no token, no call");
}

void TestTimes() {
    std::cout << "Times\n";
    const auto t = ParseIsoUtc("2026-12-16T10:00:00Z");
    Check(t && *t == 1797415200, "ISO UTC to seconds");
    Check(FormatIsoUtc(1797415200) == "2026-12-16T10:00:00Z", "and back");
    Check(ParseIsoUtc("2026-12-16T11:30:00+01:30") == t, "an offset");
    Check(ParseIsoUtc("2026-12-16T10:00:00.123456Z") == t, "a fraction of a second");
    Check(!ParseIsoUtc("tomorrow") && !ParseIsoUtc("2026-13-01T00:00:00Z"), "what is no time");
    // The field is the machine's own zone: whatever it is, a field read back is the same time.
    const auto iso = IsoOfLocalField(LocalFieldOf("2026-12-16T10:00:00Z"));
    Check(iso && *iso == "2026-12-16T10:00:00Z", "a field in the local zone round trips");
    const auto summer = IsoOfLocalField(LocalFieldOf("2026-07-01T06:15:00Z"));
    Check(summer && *summer == "2026-07-01T06:15:00Z", "and in summer");
    Check(IsoOfLocalField("") == std::optional<std::string>(""), "an empty field: none");
    Check(IsoOfLocalField("2026-12-24").has_value() && IsoOfLocalField("2026-12-24T09:00").has_value(), "a day, or a T between");
    Check(!IsoOfLocalField("24.12.2026") && !IsoOfLocalField("2026-12-24 9 o'clock"), "a field that is no time");
    Check(LocalFieldOf("").empty(), "no time, an empty field");
}

void TestSettings() {
    std::cout << "Settings\n";
    const std::string path = "UltraNewsAdminClientTest.settings.json";
    NewsAdminSettings s;
    s.url = "https://news.example/news/";
    s.token = "t";
    s.email = "rita@example.org";
    Check(s.Save(path), "saved");
    const NewsAdminSettings read = NewsAdminSettings::Load(path);
    Check(read.url == "https://news.example/news" && read.token == "t" && read.email == "rita@example.org" &&
              read.signInUrl == kDefaultSignInUrl,
          "read back");
    std::remove(path.c_str());
    Check(NewsAdminSettings::Load(path).url == kDefaultServiceUrl, "no file: the defaults");
}

int main() {
    TestClient();
    TestTimes();
    TestSettings();
    std::cout << (g_failures == 0 ? "All ULTRA OS News Admin client tests passed\n" : "ULTRA OS News Admin client tests FAILED\n");
    return g_failures == 0 ? 0 : 1;
}

// Tests/UltraNewsAdminClientTest.cpp
// ULTRA OS News Admin's client (Apps/UltraNewsAdmin/core) against the news
// service's answers, with no network: an HTTP call that answers from what the
// test expects - who the bearer is, the list, a post saved and published, a
// refusal and a session that is over - and the times the editor shows and
// sends (UTC on the wire, the person's own zone in the fields).
// Version: 1.1.0 - pictures: added, captioned, removed, the cover, the text's picture lines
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

void TestPictures() {
    std::cout << "Pictures\n";
    Fake fake;
    NewsAdminClient service("https://store.example/news", "secret", fake.Call());

    const std::string withPictures = R"J({"id": 7, "slug": "p", "title": "T", "summary": "S", "state": "draft", "cover": 31,
        "image": {"id": 31}, "pictures": [{"id": 31, "caption": "The desktop", "width": 640, "height": 360,
        "url": "https://store.example/media/news/a.webp", "thumb": "https://store.example/media/news/a-320.webp",
        "small": "https://store.example/media/news/a-144.webp", "markup": "![The desktop](picture:31)"},
        {"id": 32, "caption": "", "width": 800, "height": 600, "url": "u", "thumb": "t", "small": "s", "markup": "![](picture:32)"}]})J";
    const std::optional<Post> post = ParsePost(withPictures);
    Check(post && post->cover == 31 && post->pictures.size() == 2 && post->pictures[0].caption == "The desktop" &&
              post->pictures[0].width == 640 && post->pictures[0].widgetUrl.find("-144.webp") != std::string::npos &&
              post->pictures[1].markup == "![](picture:32)",
          "a post's pictures and its cover read");
    Check(NewsAdminClient::SaveBody(*post, false).find("\"cover\":31") != std::string::npos, "the cover sent with the post");
    Post bare;
    Check(NewsAdminClient::SaveBody(bare, false).find("\"cover\":null") != std::string::npos, "no cover: null");

    fake.status = 201;
    fake.body = R"J({"id": 33, "caption": "A chart", "width": 10, "height": 10, "url": "u", "thumb": "t", "small": "s",
        "markup": "![A chart](picture:33)"})J";
    const std::string bytes = std::string("\x89PNG\r\n\x1a\n", 8) + std::string("\0\0data", 6);
    const auto added = service.AddPicture(7, bytes, "C:/Shots/Chart.PNG", "A chart");
    const UltraAccount::HttpRequest& sent = fake.asked.back();
    Check(added && added.Value().id == 33 && sent.method == "POST" && sent.url == "https://store.example/news/v1/admin/posts/7/pictures",
          "a picture added to a post");
    Check(sent.contentType.rfind("multipart/form-data; boundary=", 0) == 0, "as multipart/form-data");
    const std::string boundary = sent.contentType.substr(sent.contentType.find('=') + 1);
    Check(sent.body.find("--" + boundary + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"picture.png\"\r\n"
                         "Content-Type: image/png\r\n\r\n" + bytes + "\r\n") != std::string::npos &&
              sent.body.find("name=\"caption\"\r\n\r\nA chart\r\n") != std::string::npos &&
              sent.body.find("Chart.PNG") == std::string::npos && sent.body.size() > bytes.size(),
          "the bytes as they are, the caption, never the file's own name");
    Check(sent.body.rfind("--" + boundary + "--\r\n") == sent.body.size() - boundary.size() - 6, "the last boundary closes it");
    const size_t before = fake.asked.size();
    Check(!service.AddPicture(7, bytes, "notes.txt", "") && fake.asked.size() == before, "a text file is no picture: nothing sent");
    Check(PictureTypeOf("a.jpeg") == "image/jpeg" && PictureTypeOf("b.WebP") == "image/webp" && PictureTypeOf("c.gif").empty(),
          "the picture types by name");

    fake.status = 200;
    Check(service.SetCaption(33, "The chart") && fake.asked.back().method == "PUT" &&
              fake.asked.back().url == "https://store.example/news/v1/admin/pictures/33" &&
              fake.asked.back().body.find("The chart") != std::string::npos,
          "a caption changed");
    fake.body = kPost;
    Check(service.SetCover(7, 31) && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/news/v1/admin/posts/7" &&
              fake.asked.back().body == "{\"cover\":31}",
          "the cover set, nothing else sent");
    Check(service.SetCover(7, 0) && fake.asked.back().body == "{\"cover\":null}", "no cover");
    fake.body = R"J({"deleted": 33})J";
    Check(service.DeletePicture(33) && fake.asked.back().method == "DELETE", "a picture removed");
    fake.body = "\x89PNG...";
    const auto file = service.Fetch("https://store.example/media/news/a-320.webp");
    Check(file && file.Value() == "\x89PNG..." && fake.asked.back().authorization.empty(), "a picture fetched, with no bearer");
    fake.status = 404;
    Check(!service.Fetch("https://store.example/media/gone.webp"), "a picture that is gone");

    std::cout << "The text's pictures\n";
    const auto blocks = BlocksOf("First line\nsecond line\n\n  ![A chart](picture:33)  \r\nAfter it.\n\n\n![no](picture:x)\n![](picture:9)");
    Check(blocks.size() == 5, "paragraphs and pictures");
    Check(!blocks[0].picture && blocks[0].text == "First line\nsecond line", "a line break stays in the paragraph");
    Check(blocks[1].picture && blocks[1].pictureId == 33 && blocks[1].caption == "A chart", "a picture on a line of its own");
    Check(!blocks[2].picture && blocks[2].text == "After it.", "the text after it");
    Check(!blocks[3].picture && blocks[3].text == "![no](picture:x)", "a line that is no picture stays text");
    Check(blocks[4].picture && blocks[4].pictureId == 9 && blocks[4].caption.empty(), "a picture with no caption");
    Check(BlocksOf("").empty() && BlocksOf("\n\n").empty(), "no text, no blocks");
    Check(PictureLine(12, " A [b] c\n") == "![A [b  c](picture:12)", "the line a picture is put in with");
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
    TestPictures();
    TestTimes();
    TestSettings();
    std::cout << (g_failures == 0 ? "All ULTRA OS News Admin client tests passed\n" : "ULTRA OS News Admin client tests FAILED\n");
    return g_failures == 0 ? 0 : 1;
}

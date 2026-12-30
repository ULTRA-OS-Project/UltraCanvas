// Tests/UltraCloud/test_dropbox.cpp
// Dropbox provider against a fake HTTP function: paths, paged listing, the
// upload arg header, share links incl. the "already exists" fallback.
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_request_body.h"

#include <UltraCloud/UltraCloudDropbox.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud;

namespace {
UltraNetResult Ok() { UltraNetResult r; r.success = true; return r; }
UltraNetResult Fail(const std::string& m) { UltraNetResult r; r.success = false; r.message = m; return r; }
void Answer(UltraNetResponse& resp, int status, const std::string& body) {
    resp.statusCode = status; resp.body.assign(body.begin(), body.end());
}
// Uploads name their file rather than carry its bytes: read either way.
std::string Body(const UltraNetHttpRequest& req) { return RequestBody(req); }
} // namespace

TEST(dropbox_paths) {
    REQUIRE_EQ(DropboxPath("/"), std::string(""));
    REQUIRE_EQ(DropboxPath(""), std::string(""));
    REQUIRE_EQ(DropboxPath("Docs/a.pdf"), std::string("/Docs/a.pdf"));
}

TEST(dropbox_list_follows_cursor) {
    std::vector<std::string> urls;
    HttpFn fake = [&urls](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        urls.push_back(req.url);
        REQUIRE_EQ(req.headers.Get("Authorization"), std::string("Bearer tok"));
        if (req.url.find("list_folder/continue") != std::string::npos) {
            REQUIRE(Body(req).find("\"cursor\"") != std::string::npos);
            Answer(resp, 200, R"({"entries":[{".tag":"file","name":"b.txt","path_display":"/Docs/b.txt","size":5,"server_modified":"2026-09-04T10:00:00Z"}],"has_more":false})");
        } else {
            REQUIRE(Body(req).find("\"path\":\"/Docs\"") != std::string::npos);
            Answer(resp, 200, R"({"entries":[{".tag":"folder","name":"Sub","path_display":"/Docs/Sub"},{".tag":"file","name":"a.txt","path_display":"/Docs/a.txt","size":3}],"cursor":"c1","has_more":true})");
        }
        return Ok();
    };
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    std::vector<Entry> entries;
    REQUIRE(dropbox.List(a, c, "/Docs", entries));
    REQUIRE_EQ(urls.size(), (size_t)2);
    REQUIRE_EQ(entries.size(), (size_t)3);
    REQUIRE(entries[0].isDirectory);
    REQUIRE_EQ(entries[0].path, std::string("/Docs/Sub"));
    REQUIRE_EQ(entries[2].name, std::string("b.txt"));
    REQUIRE_EQ(entries[2].size, (int64_t)5);
}

TEST(dropbox_upload_sends_api_arg_header) {
    std::string argHeader, url, contentType;
    HttpFn fake = [&](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        url = req.url; argHeader = req.headers.Get("Dropbox-API-Arg");
        contentType = req.headers.Get("Content-Type");
        REQUIRE_EQ(Body(req), std::string("hello"));
        Answer(resp, 200, R"({"name":"x.txt"})");
        return Ok();
    };
    const std::string dir = (std::filesystem::temp_directory_path() / "ultracloud-dropbox").string();
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
    std::ofstream(UltraCanvas::PathFromUtf8(dir + "/x.txt")) << "hello";
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    REQUIRE(dropbox.Upload(a, c, dir + "/x.txt", "/Shared/x.txt"));
    REQUIRE(url.find("content.dropboxapi.com/2/files/upload") != std::string::npos);
    REQUIRE(argHeader.find("\"path\":\"/Shared/x.txt\"") != std::string::npos);
    REQUIRE(argHeader.find("\"mode\":\"overwrite\"") != std::string::npos);
    REQUIRE_EQ(contentType, std::string("application/octet-stream"));
}

TEST(dropbox_share_link_and_existing_link_fallback) {
    int calls = 0;
    HttpFn fake = [&calls](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        ++calls;
        if (req.url.find("create_shared_link_with_settings") != std::string::npos) {
            if (Body(req).find("/new.pdf") != std::string::npos) {
                REQUIRE(Body(req).find("\"requested_visibility\":\"public\"") != std::string::npos);
                Answer(resp, 200, R"({"url":"https://www.dropbox.com/scl/fi/abc/new.pdf?dl=0","id":"id:1"})");
                return Ok();
            }
            Answer(resp, 409, R"({"error_summary":"shared_link_already_exists/..","error":{".tag":"shared_link_already_exists"}})");
            return Fail("HTTP 409");
        }
        if (req.url.find("list_shared_links") != std::string::npos) {
            Answer(resp, 200, R"({"links":[{"url":"https://www.dropbox.com/scl/fi/old/old.pdf?dl=0","id":"id:2"}]})");
            return Ok();
        }
        Answer(resp, 500, "");
        return Fail("unexpected");
    };
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    ShareLink link;
    REQUIRE(dropbox.CreateShareLink(a, c, "/new.pdf", {}, link));
    REQUIRE_EQ(link.id, std::string("id:1"));
    REQUIRE(dropbox.CreateShareLink(a, c, "/old.pdf", {}, link));
    REQUIRE_EQ(link.url, std::string("https://www.dropbox.com/scl/fi/old/old.pdf?dl=0"));
    REQUIRE_EQ(link.id, std::string("id:2"));
    REQUIRE_EQ(calls, 3);
}

// A team can let links end by itself; the answer says when, and so does the
// list a link made earlier comes from.
TEST(dropbox_link_ends_when_dropbox_says) {
    std::string expires = R"(,"expires":"2027-01-15T08:00:00Z")";
    HttpFn fake = [&](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        const std::string link = R"({"url":"https://www.dropbox.com/scl/fi/abc/a.pdf?dl=0","id":"id:1")" + expires + "}";
        if (req.url.find("list_shared_links") != std::string::npos) {
            Answer(resp, 200, R"({"links":[)" + link + "]}");
            return Ok();
        }
        if (Body(req).find("/old.pdf") != std::string::npos) {
            Answer(resp, 409, R"({"error_summary":"shared_link_already_exists/.."})");
            return Fail("HTTP 409");
        }
        Answer(resp, 200, link);
        return Ok();
    };
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    ShareLinkOptions opts; opts.expiresAt = 1'900'000'000;
    ShareLink link;
    REQUIRE(dropbox.CreateShareLink(a, c, "/new.pdf", {}, link));      // nobody asked for an end
    REQUIRE_EQ(link.expiresAt, int64_t{1'800'000'000});
    REQUIRE(dropbox.CreateShareLink(a, c, "/new.pdf", opts, link));
    REQUIRE_EQ(link.expiresAt, int64_t{1'800'000'000});
    REQUIRE(dropbox.CreateShareLink(a, c, "/old.pdf", {}, link));
    REQUIRE_EQ(link.expiresAt, int64_t{1'800'000'000});
    expires.clear();
    REQUIRE(dropbox.CreateShareLink(a, c, "/new.pdf", {}, link));
    REQUIRE_EQ(link.expiresAt, int64_t{0});
    REQUIRE(dropbox.CreateShareLink(a, c, "/new.pdf", opts, link));    // no word of it: as asked
    REQUIRE_EQ(link.expiresAt, int64_t{1'900'000'000});
    REQUIRE(dropbox.CreateShareLink(a, c, "/old.pdf", opts, link));    // the old link, which never got to hear it
    REQUIRE_EQ(link.expiresAt, int64_t{0});
}

TEST(dropbox_mkdir_conflict_is_ok_and_account_info) {
    HttpFn fake = [](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        if (req.url.find("create_folder_v2") != std::string::npos) {
            Answer(resp, 409, R"({"error_summary":"path/conflict/folder/..."})");
            return Fail("HTTP 409");
        }
        Answer(resp, 200, R"({"email":"erika@example.com","name":{"display_name":"Erika"}})");
        return Ok();
    };
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    REQUIRE(dropbox.MakeDirectory(a, c, "/Shared"));
    std::string user, name;
    REQUIRE(dropbox.AccountInfo(a, c, user, name));
    REQUIRE_EQ(user, std::string("erika@example.com"));
    REQUIRE_EQ(name, std::string("Erika"));
}

TEST(dropbox_large_upload_uses_a_session) {
    std::vector<std::string> endpoints, args, bodies;
    HttpFn fake = [&](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
        endpoints.push_back(req.url.substr(req.url.find("/2/") + 3));
        args.push_back(req.headers.Get("Dropbox-API-Arg"));
        bodies.push_back(Body(req));
        Answer(resp, 200, endpoints.back() == "files/upload_session/start"
                              ? R"({"session_id":"sess-1"})" : R"({"name":"big.bin"})");
        return Ok();
    };
    // 25 bytes with a 10-byte chunk and a 20-byte simple limit → start(10) + append(10) + finish(5).
    const std::string dir = (std::filesystem::temp_directory_path() / "ultracloud-dropbox").string();
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
    std::ofstream(UltraCanvas::PathFromUtf8(dir + "/big.bin"), std::ios::binary) << "0123456789abcdefghijKLMNO";
    DropboxProvider dropbox(fake);
    dropbox.SetUploadLimits(/*simple=*/20, /*chunk=*/10);
    Account a; Credentials c; c.token = "tok";
    REQUIRE(dropbox.Upload(a, c, dir + "/big.bin", "/Shared/big.bin"));
    REQUIRE_EQ(endpoints.size(), (size_t)3);
    REQUIRE_EQ(endpoints[0], std::string("files/upload_session/start"));
    REQUIRE_EQ(endpoints[1], std::string("files/upload_session/append_v2"));
    REQUIRE_EQ(endpoints[2], std::string("files/upload_session/finish"));
    REQUIRE_EQ(bodies[0], std::string("0123456789"));
    REQUIRE_EQ(bodies[1], std::string("abcdefghij"));
    REQUIRE_EQ(bodies[2], std::string("KLMNO"));
    REQUIRE(args[1].find("\"session_id\":\"sess-1\"") != std::string::npos);
    REQUIRE(args[1].find("\"offset\":10") != std::string::npos);
    REQUIRE(args[2].find("\"offset\":20") != std::string::npos);
    REQUIRE(args[2].find("\"commit\":{") != std::string::npos);
    REQUIRE(args[2].find("\"path\":\"/Shared/big.bin\"") != std::string::npos);
    REQUIRE(args[2].find("\"mode\":\"overwrite\"") != std::string::npos);

    // A file exactly two chunks long ends with an empty finish.
    endpoints.clear(); bodies.clear();
    std::ofstream(UltraCanvas::PathFromUtf8(dir + "/two.bin"), std::ios::binary) << "0123456789abcdefghij0123456789";
    REQUIRE(dropbox.Upload(a, c, dir + "/two.bin", "/two.bin"));
    REQUIRE_EQ(endpoints.size(), (size_t)3);
    REQUIRE_EQ(bodies[2], std::string("0123456789"));
}

// A download its caller called off (UltraNet_SetThreadAbortCheck: UltraFiler
// stopping a preview copy nobody waits for any more) ends as Cancelled, not
// as a network failure - even when the service had already answered 200 and
// the body was cut short - and nothing is written.
TEST(dropbox_a_download_called_off_is_cancelled) {
    HttpFn fake = [](const UltraNetHttpRequest&, UltraNetResponse& resp) {
        resp.statusCode = 200;
        resp.transferError = "Callback aborted";
        UltraNetResult r;
        r.success = false;
        r.code = UltraNetResultCode::Cancelled;
        r.message = "Callback aborted";
        return r;
    };
    DropboxProvider dropbox(fake);
    Account a; Credentials c; c.token = "tok";
    const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / "ultracloud-dropbox-cancel";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::string target = UltraCanvas::PathToUtf8(dir / "big.mp4");
    const Result r = dropbox.Download(a, c, "/big.mp4", target);
    REQUIRE(r.code == ResultCode::Cancelled);
    REQUIRE(!std::filesystem::exists(dir / "big.mp4"));
    std::filesystem::remove_all(dir);
}

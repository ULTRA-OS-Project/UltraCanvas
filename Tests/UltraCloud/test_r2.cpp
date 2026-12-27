// Tests/UltraCloud/test_r2.cpp
// Cloudflare R2: the signature against the examples Amazon publishes for it,
// the bucket's address, and the provider against a small S3 API in this file -
// folders made of keys, uploads whole and in parts, renames and deletes of
// folders, what a failure leaves behind, and links. The last test runs against
// a real bucket, or a stand-in, when it is told where one is
// (ULTRACLOUD_TEST_R2_URL, _KEY_ID, _SECRET).
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "test_request_body.h"

#include <UltraCloud/UltraCloudAccounts.h>
#include <UltraCloud/UltraCloudAwsSignature.h>
#include <UltraCloud/UltraCloudR2.h>
#include <UltraCloud/UltraCloudSecrets.h>
#include <UltraCloud/UltraCloudService.h>

#include <UltraNet/UltraNetCore.h>
#include <UltraNet/UltraNetUrl.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasFileTimes.h"
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud;
namespace fs = std::filesystem;

namespace {

constexpr const char* kEndpoint = "https://0123456789abcdef0123456789abcdef.eu.r2.cloudflarestorage.com";

Account Bucket() {
    Account a;
    a.providerId = "r2";
    a.serverUrl = std::string(kEndpoint) + "/photos";
    a.username = "key-id";
    return a;
}
Credentials Keys() { Credentials c; c.username = "key-id"; c.password = "secret"; return c; }

// A bucket's S3 API, as much of it as the provider uses. It takes what it is
// asked literally: a header it needs and does not get is a refusal.
struct FakeR2 {
    struct Kept { std::string bytes, type, mtime, storageClass; };
    std::map<std::string, Kept> kept;
    std::map<std::string, std::pair<Kept, std::map<int, std::string>>> uploads;
    std::vector<std::string> asked;     // "PUT Docs/a.txt", "POST big?uploads"
    std::vector<std::string> unsigned_; // requests without a signature, or with other credentials
    std::string last;                   // the last URL
    std::size_t page = 1000;
    std::string refuse;                 // a request to refuse with a 500, as in `asked`
    std::string errorIn200;             // a request to answer 200 with an <Error>

    static std::string Error(const std::string& code, const std::string& message) {
        return "<?xml version=\"1.0\"?><Error><Code>" + code + "</Code><Message>" + message +
               "</Message></Error>";
    }

    HttpFn Http() {
        return [this](const UltraNetHttpRequest& req, UltraNetResponse& resp) {
            std::string body;
            const int status = Answer(req, resp, body);
            resp.statusCode = status;
            const std::vector<uint8_t> bytes(body.begin(), body.end());
            if (req.onHeaders) req.onHeaders(resp);
            if (req.onDataChunk) req.onDataChunk(bytes);
            else if (req.method != UltraNetHttpMethod::Head) resp.body = bytes;
            UltraNetResult r;
            r.success = status > 0 && status < 400;
            if (!r.success) r.message = "HTTP " + std::to_string(status);
            return r;
        };
    }

    int Answer(const UltraNetHttpRequest& req, UltraNetResponse& resp, std::string& out) {
        last = req.url;
        const std::string root = std::string(kEndpoint) + "/photos";
        if (req.url.rfind(root, 0) != 0) { out = Error("NoSuchBucket", "The specified bucket does not exist."); return 404; }
        const std::size_t q = req.url.find('?');
        std::string key = UltraNet_UrlDecode(req.url.substr(root.size(), q == std::string::npos ? q : q - root.size()));
        if (!key.empty()) key.erase(0, 1);
        std::map<std::string, std::string> query;
        for (std::string rest = q == std::string::npos ? "" : req.url.substr(q + 1); !rest.empty();) {
            const std::string one = rest.substr(0, rest.find('&'));
            rest = one.size() == rest.size() ? "" : rest.substr(one.size() + 1);
            query[one.substr(0, one.find('='))] = UltraNet_UrlDecode(one.substr(one.find('=') + 1));
        }
        const std::string method = req.method == UltraNetHttpMethod::Put ? "PUT"
                : req.method == UltraNetHttpMethod::Post ? "POST" : req.method == UltraNetHttpMethod::Head ? "HEAD"
                : req.method == UltraNetHttpMethod::Delete ? "DELETE" : "GET";
        std::string line = method + " " + key;
        if (query.count("uploads")) line += "?uploads";
        if (query.count("partNumber")) line += "?part" + query["partNumber"];
        else if (query.count("uploadId")) line += "?upload";
        asked.push_back(line);
        if (req.headers.Get("Authorization").find("Credential=key-id/") == std::string::npos ||
            !req.options.credentials.username.empty())
            unsigned_.push_back(line);
        if (line == refuse) { out = Error("InternalError", "We encountered an internal error."); return 500; }
        if (line == errorIn200) { out = Error("InternalError", "We encountered an internal error."); return 200; }

        const std::string bytes = RequestBody(req);
        if ((method == "PUT" || method == "POST") && bytes.empty() && req.bodyFilePath.empty() &&
            req.headers.Get("Content-Length") != "0") {   // the transport writes one for a body only
            out = Error("MissingContentLength", "no"); return 411;
        }
        const std::string declared = req.headers.Get("x-amz-content-sha256");
        if (declared != AwsHash(bytes.data(), bytes.size())) { out = Error("XAmzContentSHA256Mismatch", "no"); return 400; }
        const std::string source = UltraNet_UrlDecode(req.headers.Get("x-amz-copy-source"));
        const std::string from = source.empty() ? "" : source.substr(std::string("/photos/").size());
        const bool onlyNew = req.headers.Get("If-None-Match") == "*" ||
                             req.headers.Get("cf-copy-destination-if-none-match") == "*";
        const Kept described{"", req.headers.Get("Content-Type"), req.headers.Get("x-amz-meta-mtime"),
                             req.headers.Get("x-amz-storage-class")};

        if (method == "GET" && key.empty()) { out = Listing(query); return 200; }
        if (method == "GET" || method == "HEAD") {
            const auto it = kept.find(key);
            if (it == kept.end()) { out = Error("NoSuchKey", "The specified key does not exist."); return 404; }
            resp.headers.Set("Content-Length", std::to_string(it->second.bytes.size()));
            resp.headers.Set("Content-Type", it->second.type);
            resp.headers.Set("Last-Modified", "Wed, 03 Sep 2025 10:00:00 GMT");
            if (!it->second.mtime.empty()) resp.headers.Set("X-Amz-Meta-Mtime", it->second.mtime);
            if (it->second.storageClass != "STANDARD") resp.headers.Set("x-amz-storage-class", it->second.storageClass);
            out = it->second.bytes;
            return 200;
        }
        if (method == "DELETE") {
            if (query.count("uploadId")) uploads.erase(query["uploadId"]); else kept.erase(key);
            return 204;
        }
        if (method == "POST" && query.count("uploads")) {
            if (onlyNew && kept.count(key)) { out = Error("PreconditionFailed", "no"); return 412; }
            uploads["u&1"] = {described, {}};
            out = "<InitiateMultipartUploadResult><UploadId>u&amp;1</UploadId></InitiateMultipartUploadResult>";
            return 200;
        }
        if (method == "POST") {
            auto& [object, parts] = uploads.at(query["uploadId"]);
            std::string whole;
            for (const auto& [number, part] : parts) {
                if (bytes.find("<PartNumber>" + std::to_string(number) + "</PartNumber><ETag>&quot;e" +
                               std::to_string(number) + "&quot;</ETag>") == std::string::npos) {
                    out = Error("InvalidPart", "no"); return 400;
                }
                // R2: all alike but the last.
                if (number < static_cast<int>(parts.size()) && part.size() != parts.at(1).size()) {
                    out = Error("InvalidPart", "All non-trailing parts must have the same size."); return 400;
                }
                whole += part;
            }
            object.bytes = whole;
            kept[key] = object;
            uploads.erase(query["uploadId"]);
            out = "<CompleteMultipartUploadResult/>";
            return 200;
        }
        std::string sent = bytes;
        if (!from.empty()) {
            if (!kept.count(from)) { out = Error("NoSuchKey", "no"); return 404; }
            sent = kept[from].bytes;
            if (const std::string range = req.headers.Get("x-amz-copy-source-range"); !range.empty()) {
                const int64_t a = std::atoll(range.c_str() + 6), b = std::atoll(range.c_str() + range.find('-') + 1);
                sent = sent.substr(static_cast<std::size_t>(a), static_cast<std::size_t>(b - a + 1));
            }
        }
        if (query.count("partNumber")) {
            const int number = std::atoi(query["partNumber"].c_str());
            uploads.at(query["uploadId"]).second[number] = sent;
            const std::string tag = "\"e" + std::to_string(number) + "\"";
            if (from.empty()) resp.headers.Set("ETag", tag);
            else out = "<CopyPartResult><ETag>&quot;e" + std::to_string(number) + "&quot;</ETag></CopyPartResult>";
            return 200;
        }
        if (onlyNew && kept.count(key)) { out = Error("PreconditionFailed", "no"); return 412; }
        Kept object = from.empty() ? described : kept[from];
        object.bytes = sent;
        object.storageClass = described.storageClass;
        kept[key] = object;
        if (!from.empty()) out = "<CopyObjectResult><ETag>\"x\"</ETag></CopyObjectResult>";
        return 200;
    }

    std::string Listing(std::map<std::string, std::string>& query) {
        const std::string prefix = query["prefix"], delimiter = query["delimiter"];
        const std::size_t most = std::min<std::size_t>(page, std::strtoul(query["max-keys"].c_str(), nullptr, 10));
        const auto written = [](std::string key) {   // encoding-type=url
            std::string out;
            for (const char c : key) out += c == ' ' ? "+" : c == '/' ? "/" : UltraNet_UrlEncode(std::string(1, c));
            return out;
        };
        std::string rows, before, next, lastKey;
        std::size_t count = 0;
        for (const auto& [key, object] : kept) {
            if (key.rfind(prefix, 0) != 0 || key <= query["continuation-token"]) continue;
            const std::size_t cut = delimiter.empty() ? std::string::npos : key.find(delimiter, prefix.size());
            const std::string folder = cut == std::string::npos ? "" : key.substr(0, cut + 1);
            if (!folder.empty() && folder == before) { lastKey = key; continue; }
            if (count == most) { next = lastKey; break; }
            ++count;
            lastKey = key;
            before = folder;
            rows += folder.empty()
                    ? "<Contents><Key>" + written(key) + "</Key><LastModified>2025-09-03T10:00:00.123Z</LastModified>"
                      "<Size>" + std::to_string(object.bytes.size()) + "</Size><StorageClass>" + object.storageClass +
                      "</StorageClass></Contents>"
                    : "<CommonPrefixes><Prefix>" + written(folder) + "</Prefix></CommonPrefixes>";
        }
        return "<?xml version=\"1.0\"?><ListBucketResult xmlns=\"http://s3.amazonaws.com/doc/2006-03-01/\">"
               "<Name>photos</Name><EncodingType>url</EncodingType>" + rows +
               (next.empty() ? "" : "<NextContinuationToken>" + next + "</NextContinuationToken>") + "</ListBucketResult>";
    }
    void Put(const std::string& key, const std::string& bytes, const std::string& storageClass = "STANDARD") {
        kept[key] = {bytes, "text/plain", "1600000000", storageClass};
    }
    std::string Keys() const {
        std::string out;
        for (const auto& [key, object] : kept) out += (out.empty() ? "" : " ") + key;
        return out;
    }
};

struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& name) : path(fs::temp_directory_path() / ("uctest-r2-" + name)) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
    std::string File(const std::string& name) const { return UltraCanvas::PathToUtf8(path / UltraCanvas::PathFromUtf8(name)); }
    std::string Write(const std::string& name, const std::string& text, int64_t modified = 0) const {
        { std::ofstream(path / UltraCanvas::PathFromUtf8(name), std::ios::binary) << text; }
        if (modified) {
            UltraCanvas::FileTimes times;
            times.modified = UltraCanvas::FileTimes::FromSeconds(modified);
            UltraCanvas::SetFileTimes(File(name), times);
        }
        return File(name);
    }
    std::string Read(const std::string& name) const {
        std::ifstream in(path / UltraCanvas::PathFromUtf8(name), std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }
    int64_t Modified(const std::string& name) const {
        UltraCanvas::FileTimes times;
        UltraCanvas::GetFileTimes(File(name), times);
        return UltraCanvas::FileTimes::ToSeconds(times.modified);
    }
};

std::string Names(const std::vector<Entry>& entries) {
    std::string out;
    for (const Entry& e : entries) out += (out.empty() ? "" : " ") + e.path + (e.isDirectory ? "/" : "");
    return out;
}

// Amazon's own examples (Signature Version 4, "Examples: Signature
// Calculations"): 24 May 2013, us-east-1.
constexpr int64_t kExampleTime = 1369353600;
AwsKey ExampleKey() {
    return {"AKIAIOSFODNN7EXAMPLE", "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", "us-east-1"};
}
std::string ExampleSignature(const std::string& pathAndQuery, const std::string& range = "") {
    UltraNetHttpRequest req;
    req.url = "https://examplebucket.s3.amazonaws.com" + pathAndQuery;
    if (!range.empty()) req.headers.Set("Range", range);
    if (!AwsSignRequest(req, ExampleKey(), AwsHash("", 0), kExampleTime)) return "none";
    const std::string auth = req.headers.Get("Authorization");
    return auth.substr(auth.rfind('=') + 1);
}

} // namespace

// ---- The signature -----------------------------------------------------------

TEST(r2_signature_matches_amazons_examples) {
    REQUIRE_EQ(ExampleSignature("/test.txt", "bytes=0-9"),
               std::string("f0e8bdb87c964420e857bd35b5d6ed310bd44f0170aba48dd91039c6036bdb41"));
    REQUIRE_EQ(ExampleSignature("/?" + AwsQuery({{"lifecycle", ""}})),
               std::string("fea454ca298b7da1c68078a5d1bdbfbbe0d65c699e0f91ac7a200a0136783543"));
    REQUIRE_EQ(ExampleSignature("/?" + AwsQuery({{"prefix", "J"}, {"max-keys", "2"}})),
               std::string("34b48302e7b5fa45bde8084f4b7868a86f0a534bc59db6670ed5711ef69dc6f7"));
    const std::string link = AwsPresignUrl("https://examplebucket.s3.amazonaws.com/test.txt", ExampleKey(),
                                           86400, kExampleTime);
    REQUIRE_EQ(link, std::string("https://examplebucket.s3.amazonaws.com/test.txt?X-Amz-Algorithm=AWS4-HMAC-SHA256"
               "&X-Amz-Credential=AKIAIOSFODNN7EXAMPLE%2F20130524%2Fus-east-1%2Fs3%2Faws4_request"
               "&X-Amz-Date=20130524T000000Z&X-Amz-Expires=86400&X-Amz-SignedHeaders=host"
               "&X-Amz-Signature=aeeed9bbccd4d02ee5c0109b86d86835f995330da4c265957d157751f604d404"));
}

TEST(r2_hash_of_a_range_of_a_file) {
    TempDir dir("hash");
    const std::string text(3 * 1024 * 1024 + 7, 'x');
    const std::string file = dir.Write("a", "ab" + text);
    REQUIRE_EQ(AwsHashFile(file, 2, static_cast<int64_t>(text.size())), AwsHash(text.data(), text.size()));
    REQUIRE_EQ(AwsHashFile(file, 0, 0), AwsHash("", 0));
    REQUIRE_EQ(AwsHashFile(file, 0, static_cast<int64_t>(text.size()) + 3), std::string());   // past the end
    REQUIRE_EQ(AwsHashFile(dir.File("none"), 0, 1), std::string());
}

// ---- The address -------------------------------------------------------------

TEST(r2_address_of_a_bucket) {
    R2Address a;
    REQUIRE(R2AddressOf(" ABC.r2.cloudflarestorage.com/my-bucket/ ", a));
    REQUIRE_EQ(a.endpoint, std::string("https://abc.r2.cloudflarestorage.com"));
    REQUIRE_EQ(a.bucket, std::string("my-bucket"));
    REQUIRE(R2AddressOf("https://abc.eu.r2.cloudflarestorage.com/b1", a));
    REQUIRE_EQ(a.endpoint, std::string("https://abc.eu.r2.cloudflarestorage.com"));
    REQUIRE(R2AddressOf("http://127.0.0.1:9000/files", a));
    REQUIRE_EQ(a.endpoint, std::string("http://127.0.0.1:9000"));

    for (const char* wrong : {"", "https://abc.r2.cloudflarestorage.com", "https://abc.r2.cloudflarestorage.com/",
                              "http://abc.r2.cloudflarestorage.com/b", "https://files.example.org/b",
                              "https://pub-1.r2.dev/b", "https://r2.cloudflarestorage.com.example.org/b",
                              "https://abc.r2.cloudflarestorage.com/b/folder", "https://abc.r2.cloudflarestorage.com/B",
                              "ftp://abc.r2.cloudflarestorage.com/b", "http://localhost.example.org/b"}) {
        const Result r = R2AddressOf(wrong, a);
        REQUIRE(r.code == ResultCode::InvalidArgument);
        REQUIRE(r.message.find("<bucket>") != std::string::npos);
        REQUIRE_EQ(a.bucket, std::string());
    }
}

TEST(r2_accounts_of_two_buckets_with_one_key_are_two) {
    const std::string url = kEndpoint;
    REQUIRE(MakeAccountId("r2", "k", url + "/one") != MakeAccountId("r2", "k", url + "/two"));
    REQUIRE_EQ(MakeAccountId("r2", "k", "https://abc.r2.cloudflarestorage.com/one"),
               std::string("r2-k-abc-r2-cloudflarestorage-com-one"));

    FakeR2 fake;
    RegisterProvider(std::make_shared<R2Provider>(fake.Http()));
    AccountStore accounts;
    REQUIRE(accounts.Open("uctest-r2", ":memory:"));
    MemorySecretStore secrets;
    CloudService cloud(accounts, secrets);
    Account a = Bucket();
    Result r = cloud.AddAccount(a, Keys(), true);
    RegisterProvider(std::make_shared<R2Provider>());   // the real one back for the other tests
    REQUIRE(r);
    REQUIRE_EQ(a.displayName, std::string("Cloudflare R2 (photos)"));
}

// ---- Signing in ----------------------------------------------------------------

TEST(r2_verify_asks_for_the_bucket_and_signs) {
    FakeR2 fake;
    R2Provider r2(fake.Http());
    REQUIRE(r2.Verify(Bucket(), Keys()));
    REQUIRE_EQ(fake.last, std::string(kEndpoint) + "/photos?encoding-type=url&list-type=2&max-keys=1");
    REQUIRE(fake.unsigned_.empty());

    Account other = Bucket();
    other.serverUrl = std::string(kEndpoint) + "/none";
    const Result r = r2.Verify(other, Keys());
    REQUIRE(r.code == ResultCode::NotFound);
    REQUIRE(r.message.find("The specified bucket does not exist.") != std::string::npos);

    // Nothing to sign with: nothing is sent.
    const std::size_t before = fake.asked.size();
    REQUIRE(r2.Verify(Bucket(), Credentials{}).code == ResultCode::AuthFailed);
    other.serverUrl = "https://files.example.org";
    REQUIRE(r2.Verify(other, Keys()).code == ResultCode::InvalidArgument);
    REQUIRE_EQ(fake.asked.size(), before);
}

// ---- Folders ---------------------------------------------------------------------

TEST(r2_list_makes_folders_of_the_keys) {
    FakeR2 fake;
    for (const char* key : {"Docs/", "Docs/a + b & c.txt", "Docs/sub/deep/x", "Docs/Größe.txt", "Docs//lost", "top.txt", "Docs2/y"})
        fake.Put(key, "12345");
    R2Provider r2(fake.Http());
    for (const std::size_t page : {std::size_t{1000}, std::size_t{1}}) {
        fake.page = page;
        std::vector<Entry> entries;
        REQUIRE(r2.List(Bucket(), Keys(), "/", entries));
        REQUIRE_EQ(Names(entries), std::string("/Docs/ /Docs2/ /top.txt"));
        REQUIRE(r2.List(Bucket(), Keys(), "/Docs", entries));
        REQUIRE_EQ(Names(entries), std::string("/Docs/sub/ /Docs/Größe.txt /Docs/a + b & c.txt"));
        REQUIRE_EQ(entries[2].name, std::string("a + b & c.txt"));
        REQUIRE_EQ(entries[2].size, (int64_t)5);
        REQUIRE_EQ(entries[2].modified, std::string("2025-09-03T10:00:00Z"));
    }
    std::vector<Entry> none;
    REQUIRE(r2.List(Bucket(), Keys(), "/Empty", none));
    REQUIRE(none.empty());
}

TEST(r2_make_directory) {
    FakeR2 fake;
    R2Provider r2(fake.Http());
    REQUIRE(r2.MakeDirectory(Bucket(), Keys(), "/New folder"));
    REQUIRE(r2.MakeDirectory(Bucket(), Keys(), "/New folder/"));   // there already
    REQUIRE_EQ(fake.Keys(), std::string("New folder/"));
    REQUIRE_EQ(fake.kept["New folder/"].storageClass, std::string("STANDARD"));
    std::vector<Entry> entries;
    REQUIRE(r2.List(Bucket(), Keys(), "/", entries));
    REQUIRE_EQ(Names(entries), std::string("/New folder/"));
}

// ---- Transfers -------------------------------------------------------------------

TEST(r2_upload_goes_to_standard_storage_with_its_date_and_type) {
    TempDir dir("up");
    FakeR2 fake;
    R2Provider r2(fake.Http());
    REQUIRE(r2.Upload(Bucket(), Keys(), dir.Write("a", "hello", 1500000000), "/Größe/Report 1.PDF"));
    const FakeR2::Kept& object = fake.kept.at("Größe/Report 1.PDF");
    REQUIRE_EQ(object.bytes, std::string("hello"));
    REQUIRE_EQ(object.type, std::string("application/pdf"));
    REQUIRE_EQ(object.storageClass, std::string("STANDARD"));
    REQUIRE_EQ(object.mtime, std::string("1500000000"));
    REQUIRE(fake.unsigned_.empty());

    REQUIRE(r2.Upload(Bucket(), Keys(), dir.Write("empty", ""), "/empty"));
    REQUIRE_EQ(fake.kept.at("empty").type, std::string("application/octet-stream"));
    REQUIRE(r2.Upload(Bucket(), Keys(), dir.File("missing"), "/x").code == ResultCode::IoError);
}

TEST(r2_large_upload_goes_in_parts) {
    TempDir dir("parts");
    FakeR2 fake;
    R2Provider r2(fake.Http());
    r2.SetUploadLimits(10, 10);
    const std::string text = "0123456789abcdefghijKLMNO";
    REQUIRE(r2.Upload(Bucket(), Keys(), dir.Write("a", text, 1500000000), "/big.mp4"));
    REQUIRE_EQ(fake.asked.size(), (std::size_t)5);
    REQUIRE_EQ(fake.asked.front(), std::string("POST big.mp4?uploads"));
    REQUIRE_EQ(fake.asked[3], std::string("PUT big.mp4?part3"));
    REQUIRE_EQ(fake.asked.back(), std::string("POST big.mp4?upload"));
    const FakeR2::Kept& object = fake.kept.at("big.mp4");
    REQUIRE_EQ(object.bytes, text);
    REQUIRE_EQ(object.storageClass, std::string("STANDARD"));
    REQUIRE_EQ(object.mtime, std::string("1500000000"));
    REQUIRE_EQ(object.type, std::string("video/mp4"));

    // More than 10,000 parts of that size: larger ones, whole MiB.
    fake.asked.clear();
    r2.SetUploadLimits(1, 2);
    REQUIRE(r2.Upload(Bucket(), Keys(), dir.Write("b", std::string(20001, 'x')), "/b"));
    REQUIRE_EQ(fake.asked.size(), (std::size_t)3);
    REQUIRE_EQ(fake.kept.at("b").bytes.size(), (std::size_t)20001);
}

TEST(r2_failed_upload_in_parts_is_ended) {
    TempDir dir("fail");
    const std::string file = dir.Write("a", std::string(25, 'x'));
    for (const char* at : {"PUT a?part2", "POST a?upload"})
        for (const bool in200 : {false, true}) {
            FakeR2 fake;
            (in200 ? fake.errorIn200 : fake.refuse) = at;
            R2Provider r2(fake.Http());
            r2.SetUploadLimits(10, 10);
            const Result r = r2.Upload(Bucket(), Keys(), file, "/a");
            REQUIRE(r.code == ResultCode::Server);
            REQUIRE(r.message.find("We encountered an internal error.") != std::string::npos);
            REQUIRE_EQ(fake.asked.back(), std::string("DELETE a?upload"));
            REQUIRE(fake.uploads.empty());
            REQUIRE(fake.kept.empty());
        }

    // Called off by the thread: the upload is still ended.
    FakeR2 fake;
    R2Provider r2(fake.Http());
    r2.SetUploadLimits(10, 10);
    const std::function<bool()> before = UltraNet_SetThreadAbortCheck([&fake] { return fake.asked.size() >= 2; });
    const Result r = r2.Upload(Bucket(), Keys(), file, "/a");
    const bool kept = UltraNet_ThreadAbortRequested();   // the check is the thread's own again
    UltraNet_SetThreadAbortCheck(before);
    REQUIRE(r.code == ResultCode::Cancelled);
    REQUIRE(kept);
    REQUIRE_EQ(fake.asked.back(), std::string("DELETE a?upload"));
}

TEST(r2_download_keeps_the_date) {
    TempDir dir("down");
    FakeR2 fake;
    fake.Put("Docs/a.txt", "hello");
    fake.Put("Docs/b.txt", "world");
    fake.kept["Docs/b.txt"].mtime = "";
    fake.kept["Docs/a.txt"].mtime = "1500000000.123456789";   // as rclone writes it
    R2Provider r2(fake.Http());
    REQUIRE(r2.Download(Bucket(), Keys(), "/Docs/a.txt", dir.File("a")));
    REQUIRE_EQ(dir.Read("a"), std::string("hello"));
    REQUIRE_EQ(dir.Modified("a"), (int64_t)1500000000);
    REQUIRE(r2.Download(Bucket(), Keys(), "/Docs/b.txt", dir.File("b")));
    REQUIRE_EQ(dir.Modified("b"), (int64_t)1756893600);   // when it was uploaded
    REQUIRE(r2.Download(Bucket(), Keys(), "/none", dir.File("c")).code == ResultCode::NotFound);
    REQUIRE(!fs::exists(dir.path / "c"));
    REQUIRE(fake.unsigned_.empty());
}

// ---- Changing what is there ----------------------------------------------------

TEST(r2_delete_a_file_and_a_folder) {
    FakeR2 fake;
    for (const char* key : {"D/", "D/a", "D/s/b", "D2/c", "D"}) fake.Put(key, "x");
    fake.page = 1;
    R2Provider r2(fake.Http());
    REQUIRE(r2.Delete(Bucket(), Keys(), "/D", false));
    REQUIRE_EQ(fake.Keys(), std::string("D/ D/a D/s/b D2/c"));
    REQUIRE(r2.Delete(Bucket(), Keys(), "/D", true));
    REQUIRE_EQ(fake.Keys(), std::string("D2/c"));
    REQUIRE_EQ(fake.asked.back(), std::string("DELETE D/"));   // the folder after what is in it
    REQUIRE(r2.Delete(Bucket(), Keys(), "/D", true));          // gone with its last file
    REQUIRE(r2.Delete(Bucket(), Keys(), "/", true).code == ResultCode::InvalidArgument);
    REQUIRE_EQ(fake.Keys(), std::string("D2/c"));
}

TEST(r2_rename_a_file) {
    FakeR2 fake;
    fake.Put("Docs/a ü.txt", "hello", "STANDARD_IA");
    fake.Put("Docs/b.txt", "taken");
    fake.Put("Docs/folder/x", "taken");
    R2Provider r2(fake.Http());
    REQUIRE(r2.Rename(Bucket(), Keys(), "/Docs/a ü.txt", "c.txt"));
    REQUIRE_EQ(fake.Keys(), std::string("Docs/b.txt Docs/c.txt Docs/folder/x"));
    REQUIRE_EQ(fake.kept["Docs/c.txt"].bytes, std::string("hello"));
    REQUIRE_EQ(fake.kept["Docs/c.txt"].mtime, std::string("1600000000"));
    REQUIRE_EQ(fake.kept["Docs/c.txt"].storageClass, std::string("STANDARD_IA"));   // the class it was in

    for (const char* taken : {"b.txt", "folder"})
        REQUIRE(r2.Rename(Bucket(), Keys(), "/Docs/c.txt", taken).code == ResultCode::InvalidArgument);
    REQUIRE(r2.Rename(Bucket(), Keys(), "/Docs/none", "d").code == ResultCode::NotFound);
    REQUIRE(r2.Rename(Bucket(), Keys(), "/Docs/c.txt", "../d").code == ResultCode::InvalidArgument);
    REQUIRE(r2.Rename(Bucket(), Keys(), "/", "d").code == ResultCode::InvalidArgument);
    const std::size_t before = fake.asked.size();
    REQUIRE(r2.Rename(Bucket(), Keys(), "/Docs/c.txt", "c.txt"));
    REQUIRE_EQ(fake.asked.size(), before);
    REQUIRE_EQ(fake.Keys(), std::string("Docs/b.txt Docs/c.txt Docs/folder/x"));
}

TEST(r2_rename_a_large_file_copies_in_parts) {
    FakeR2 fake;
    fake.Put("a", "0123456789abcdefghijKLMNO");
    R2Provider r2(fake.Http());
    r2.SetCopyLimits(10, 10);
    REQUIRE(r2.Rename(Bucket(), Keys(), "/a", "b"));
    REQUIRE_EQ(fake.Keys(), std::string("b"));
    REQUIRE_EQ(fake.kept["b"].bytes, std::string("0123456789abcdefghijKLMNO"));
    REQUIRE_EQ(fake.kept["b"].type, std::string("text/plain"));
    REQUIRE_EQ(fake.kept["b"].mtime, std::string("1600000000"));
    REQUIRE_EQ(fake.kept["b"].storageClass, std::string("STANDARD"));
}

TEST(r2_rename_a_folder_is_whole_or_not_at_all) {
    for (const std::string& trouble : {std::string(), std::string("PUT New/s/b")}) {
        FakeR2 fake;
        for (const char* key : {"Old/", "Old/a", "Old/s/b", "Older/c"}) fake.Put(key, key);
        fake.page = 2;
        fake.errorIn200 = trouble;
        R2Provider r2(fake.Http());
        const Result r = r2.Rename(Bucket(), Keys(), "/Old", "New");
        REQUIRE_EQ(r.IsOk(), trouble.empty());
        REQUIRE_EQ(fake.Keys(), std::string(trouble.empty() ? "New/ New/a New/s/b Older/c" : "Old/ Old/a Old/s/b Older/c"));
        if (r) REQUIRE_EQ(fake.kept["New/s/b"].bytes, std::string("Old/s/b"));
        REQUIRE(r2.Rename(Bucket(), Keys(), r ? "/New" : "/Old", "Older").code == ResultCode::InvalidArgument);
    }
}

// ---- Links -----------------------------------------------------------------------

TEST(r2_links) {
    FakeR2 fake;
    fake.Put("Docs/Größe 1.pdf", "x");
    R2Provider r2(fake.Http());
    Account a = Bucket();
    ShareLink link;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));

    // No public address: signed, for as long as R2 allows, and it says so.
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", {}, link));
    REQUIRE(link.url.rfind(std::string(kEndpoint) + "/photos/Docs/Gr%C3%B6%C3%9Fe%201.pdf?X-Amz-Algorithm=", 0) == 0);
    REQUIRE(link.url.find("&X-Amz-Expires=604800&") != std::string::npos);
    REQUIRE(link.url.find("secret") == std::string::npos);
    REQUIRE(link.expiresAt >= now + 604800 && link.expiresAt <= now + 604810);

    ShareLinkOptions options;
    options.expiresAt = now + 3600;
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", options, link));
    REQUIRE_EQ(link.expiresAt, options.expiresAt);
    options.expiresAt = now + 30 * 86400;   // sooner than asked, and it says so
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", options, link));
    REQUIRE(link.expiresAt < options.expiresAt);

    // A public address: a link that stays, unless an expiry is asked for.
    a.publicBaseUrl = " files.example.org/";
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", {}, link));
    REQUIRE_EQ(link.url, std::string("https://files.example.org/Docs/Gr%C3%B6%C3%9Fe%201.pdf"));
    REQUIRE_EQ(link.expiresAt, (int64_t)0);
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", options, link));
    REQUIRE(link.url.find("X-Amz-Signature=") != std::string::npos);

    REQUIRE(r2.CreateShareLink(a, Keys(), "/none", {}, link).code == ResultCode::NotFound);
    REQUIRE_EQ(link.url, std::string());
    options.expiresAt = now - 1;
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", options, link).code == ResultCode::InvalidArgument);
    options = {};
    options.password = "p";
    REQUIRE(r2.CreateShareLink(a, Keys(), "/Docs/Größe 1.pdf", options, link).code == ResultCode::Unsupported);
}

// ---- A real one --------------------------------------------------------------------

// Works in a folder of its own, "uctest-<time>", and removes it.
TEST(r2_against_a_real_bucket) {
    const char* url = std::getenv("ULTRACLOUD_TEST_R2_URL");
    const char* id = std::getenv("ULTRACLOUD_TEST_R2_KEY_ID");
    const char* secret = std::getenv("ULTRACLOUD_TEST_R2_SECRET");
    if (!url || !id || !secret) return;
    TempDir dir("live");
    Account a;
    a.providerId = "r2"; a.serverUrl = url; a.username = id;
    Credentials c;
    c.password = secret;
    R2Provider r2;
    r2.SetUploadLimits(6 * 1024 * 1024, 5 * 1024 * 1024);
    r2.SetCopyLimits(6 * 1024 * 1024, 5 * 1024 * 1024);
    const auto ok = [](const Result& r) { if (!r) throw ultracloud_test::Failure{r.message}; };
    const std::string name = "uctest-" + std::to_string(std::time(nullptr)), root = "/" + name;
    std::string large(11 * 1024 * 1024 + 3, 'x');
    for (std::size_t i = 0; i < large.size(); i += 1000) large[i] = static_cast<char>('a' + i / 1000 % 26);

    ok(r2.Verify(a, c));
    ok(r2.MakeDirectory(a, c, root));
    ok(r2.MakeDirectory(a, c, root));
    ok(r2.Upload(a, c, dir.Write("small", "hello", 1500000000), root + "/s/Größe + 1.txt"));
    ok(r2.Upload(a, c, dir.Write("empty", ""), root + "/s/empty"));
    ok(r2.Upload(a, c, dir.Write("large", large, 1500000000), root + "/s/large"));
    std::vector<Entry> entries;
    ok(r2.List(a, c, root, entries));
    REQUIRE_EQ(Names(entries), root + "/s/");
    ok(r2.List(a, c, root + "/s", entries));
    REQUIRE_EQ(Names(entries), root + "/s/Größe + 1.txt " + root + "/s/empty " + root + "/s/large");
    REQUIRE_EQ(entries[2].size, static_cast<int64_t>(large.size()));

    ok(r2.Rename(a, c, root + "/s", "t"));
    ok(r2.Rename(a, c, root + "/t/Größe + 1.txt", "b.txt"));
    REQUIRE(r2.Rename(a, c, root + "/t/b.txt", "empty").code == ResultCode::InvalidArgument);
    ok(r2.Download(a, c, root + "/t/b.txt", dir.File("b")));
    REQUIRE_EQ(dir.Read("b"), std::string("hello"));
    REQUIRE_EQ(dir.Modified("b"), (int64_t)1500000000);
    ok(r2.Download(a, c, root + "/t/large", dir.File("l")));
    REQUIRE(dir.Read("l") == large);
    REQUIRE_EQ(dir.Modified("l"), (int64_t)1500000000);

    ShareLink link;
    ok(r2.CreateShareLink(a, c, root + "/t/b.txt", {}, link));
    UltraNetHttpRequest get;
    get.url = link.url;
    UltraNetResponse answer;
    REQUIRE(UltraNet_HttpRequest(get, answer));
    REQUIRE_EQ(std::string(answer.body.begin(), answer.body.end()), std::string("hello"));

    ok(r2.Delete(a, c, root, true));
    ok(r2.List(a, c, "/", entries));
    for (const Entry& e : entries) REQUIRE(e.name != name);
    c.password = "wrong";
    REQUIRE(r2.Verify(a, c).code == ResultCode::AuthFailed);
}

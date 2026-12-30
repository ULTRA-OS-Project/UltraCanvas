// UltraCloud/providers/UltraCloudR2.cpp
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudR2.h>
#include <UltraCloud/UltraCloudAwsSignature.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudWebDav.h>   // NormalizePath, EncodePath, PublicFolderLink

#include <UltraNet/UltraNetCore.h>   // UltraNet_SetThreadAbortCheck
#include <UltraNet/UltraNetUrl.h>

#include "core/UltraCloudInternal.h"
#include "../../UltraCanvas/include/HTMLReader/HTMLDocument.h"   // HTML::DecodeEntities / EscapeText

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <map>

namespace UltraCloud {

using namespace internal;

namespace {

constexpr const char* kHost = ".r2.cloudflarestorage.com";
constexpr const char* kStandard = "STANDARD";
constexpr const char* kFileDate = "x-amz-meta-mtime";
constexpr int64_t kMostParts = 10000;
// How long R2 may take over a request that has it copy or assemble a file.
constexpr int kAssembleMs = 600000;

std::string Trimmed(const std::string& s) {
    const std::size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

AwsKey KeyOf(const Account& account, const Credentials& credentials) {
    AwsKey key;
    key.accessKeyId = Trimmed(credentials.username.empty() ? account.username : credentials.username);
    key.secretAccessKey = Trimmed(credentials.password);
    return key;
}

int64_t Now() { return static_cast<int64_t>(std::time(nullptr)); }

// "/Docs/a.txt" -> "Docs/a.txt"; the root is "".
std::string KeyOfPath(const std::string& path) { return NormalizePath(path).substr(1); }
// What the keys in a folder start with: "Docs/"; "" for the root.
std::string PrefixOfPath(const std::string& path) {
    const std::string key = KeyOfPath(path);
    return key.empty() ? key : key + "/";
}

std::string ObjectUrl(const R2Address& where, const std::string& key) {
    return where.endpoint + "/" + where.bucket + (key.empty() ? "" : "/" + EncodePath(key));
}

// The text of the first <name> in xml[from, to), "" when there is none; `end`
// is left behind it. The S3 API writes its elements without a prefix.
std::string Element(const std::string& xml, const std::string& name, std::size_t from = 0,
                    std::size_t to = std::string::npos, std::size_t* end = nullptr) {
    const std::string open = "<" + name + ">", close = "</" + name + ">";
    if (end) *end = std::string::npos;
    const std::size_t start = xml.find(open, from);
    if (start == std::string::npos || start >= to) return {};
    const std::size_t stop = xml.find(close, start);
    if (stop == std::string::npos || stop >= to) return {};
    if (end) *end = stop + close.size();
    return xml.substr(start + open.size(), stop - start - open.size());
}

std::string ElementText(const std::string& xml, const std::string& name) {
    return UltraCanvas::HTML::DecodeEntities(Element(xml, name));
}

// A key of a listing asked for with encoding-type=url, which writes a blank
// as "+"; `encoded` false when the server left the keys as they are.
std::string ListedKey(const std::string& xml, const std::string& name, bool encoded) {
    std::string key = ElementText(xml, name);
    if (!encoded) return key;
    std::replace(key.begin(), key.end(), '+', ' ');
    return UltraNet_UrlDecode(key);
}

// A copy, or the end of an upload in parts, can fail after R2 has begun its
// answer: a 200 with an <Error> in it.
Result InAnswer(const Result& r, const UltraNetResponse& response, const std::string& body,
                const LocalisedText& what) {
    if (!r || body.find("<Error>") == std::string::npos) return r;
    return Result::Error(ResultCode::Server, Failed(what, ElementText(body, "Message")), response.statusCode);
}

// What a browser is told a file is, when it opens a link: a PDF or a picture
// shown rather than saved. Anything else is saved.
std::string ContentTypeOf(const std::string& path) {
    static const std::map<std::string, std::string> kTypes = {
        {"txt", "text/plain; charset=utf-8"}, {"md", "text/markdown; charset=utf-8"},
        {"csv", "text/csv; charset=utf-8"},   {"html", "text/html"}, {"htm", "text/html"},
        {"css", "text/css"},          {"js", "text/javascript"},     {"json", "application/json"},
        {"xml", "application/xml"},   {"pdf", "application/pdf"},    {"zip", "application/zip"},
        {"png", "image/png"},         {"jpg", "image/jpeg"},         {"jpeg", "image/jpeg"},
        {"gif", "image/gif"},         {"webp", "image/webp"},        {"avif", "image/avif"},
        {"svg", "image/svg+xml"},     {"ico", "image/x-icon"},       {"woff2", "font/woff2"},
        {"mp3", "audio/mpeg"},        {"ogg", "audio/ogg"},          {"wav", "audio/wav"},
        {"flac", "audio/flac"},       {"mp4", "video/mp4"},          {"webm", "video/webm"},
        {"docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document"},
        {"xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"},
        {"pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation"},
    };
    const std::string name = Leaf(path);
    const std::size_t dot = name.rfind('.');
    std::string ending = dot == std::string::npos ? "" : name.substr(dot + 1);
    for (char& c : ending) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const auto it = kTypes.find(ending);
    return it == kTypes.end() ? "application/octet-stream" : it->second;
}

// Clearing up after a transfer that was called off: the check that called it
// off would call off the clearing up as well.
class ClearingUp {
public:
    ClearingUp() : check_(UltraNet_SetThreadAbortCheck({})) {}
    ~ClearingUp() { UltraNet_SetThreadAbortCheck(std::move(check_)); }
    ClearingUp(const ClearingUp&) = delete;
    ClearingUp& operator=(const ClearingUp&) = delete;
private:
    std::function<bool()> check_;
};

// The size of the parts `total` bytes go in: `wanted`, or whole MiB more
// where that would make too many. R2 wants them all alike but the last.
int64_t PartSizeFor(int64_t total, int64_t wanted) {
    constexpr int64_t kMiB = 1024 * 1024;
    if (total <= wanted * kMostParts) return wanted;
    return ((total + kMostParts - 1) / kMostParts + kMiB - 1) / kMiB * kMiB;
}

} // namespace

Result R2AddressOf(const std::string& serverUrl, R2Address& out) {
    out = R2Address{};
    auto wrong = [](const std::string& why) {
        const std::string address = "https://<account id>" + std::string(kHost) + "/<bucket>";
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText(why + " - the address is " + address,
                                           TrF("the address of an R2 bucket is {0}", address)));
    };
    std::string url = Trimmed(serverUrl);
    if (url.find("://") == std::string::npos) url = "https://" + url;
    const std::size_t start = url.find("://") + 3;
    const std::string scheme = url.substr(0, start);
    const std::size_t slash = url.find('/', start);
    std::string host = url.substr(start, slash == std::string::npos ? slash : slash - start);
    for (char& c : host) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    const std::string name = host.substr(0, host.rfind(':'));
    const bool here = name == "localhost" || name == "127.0.0.1";
    const std::string ending = kHost;
    if (!here && (host.size() <= ending.size() ||
                  host.compare(host.size() - ending.size(), ending.size(), ending) != 0))
        return wrong("\"" + host + "\" is not R2's S3 API");
    if (scheme != "https://" && !(here && scheme == "http://"))
        return wrong("R2 is reached over https");

    std::string bucket = slash == std::string::npos ? "" : url.substr(slash + 1);
    while (!bucket.empty() && bucket.back() == '/') bucket.pop_back();
    if (bucket.empty()) return wrong("the bucket is missing");
    for (const char c : bucket)
        if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '-')
            return wrong("\"" + bucket + "\" is not a bucket's name");
    out.endpoint = scheme + host;
    out.bucket = bucket;
    return Result::Ok();
}

ProviderCapabilities R2Provider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true; c.upload = true; c.modify = true;
    c.shareLinks = true; c.expiringLinks = true;
    c.needsServerUrl = true;
    return c;
}

Result R2Provider::Sign(const Account& account, const Credentials& credentials,
                        const std::string& key, const Params& params,
                        const std::string& payloadHash, UltraNetHttpRequest& request) {
    R2Address where;
    Result r = R2AddressOf(account.serverUrl, where);
    if (!r) return r;
    const AwsKey signingKey = KeyOf(account, credentials);
    if (signingKey.accessKeyId.empty() || signingKey.secretAccessKey.empty())
        return Result::Error(ResultCode::AuthFailed,
                             LocalisedText("R2 signs in with an Access Key ID and a Secret Access Key",
                                           Tr("Enter the Access Key ID and the Secret Access Key.")));
    request.url = ObjectUrl(where, key);
    if (!params.empty()) request.url += "?" + AwsQuery(params);
    const std::string hash = payloadHash.empty() ? AwsHash(request.body.data(), request.body.size())
                                                 : payloadHash;
    if (hash.empty() || !AwsSignRequest(request, signingKey, hash, Now()))
        return Result::Error(ResultCode::Unsupported,
                             LocalisedText("this build has no cryptography to sign a request to R2 with",
                                           Tr("This cloud service cannot do that.")));
    // An object as it is stored, at its real size, not packed for the way.
    // Unsigned: what is between here and R2 may rewrite this header.
    if (!key.empty()) request.headers.Set("Accept-Encoding", "identity");
    return Result::Ok();
}

Result R2Provider::Ask(const Account& account, const Credentials& credentials, const std::string& key,
                       const Params& params, UltraNetHttpRequest request, UltraNetResponse& response,
                       const LocalisedText& what, const std::string& payloadHash) const {
    Result r = Sign(account, credentials, key, params, payloadHash, request);
    if (!r) return r;
    // The signature is the sign-in: Send is given no credentials to add.
    const UltraNetResult net = Send(Credentials{}, std::move(request), response);
    return FromHttp(net, response, what);
}

Result R2Provider::Verify(const Account& account, const Credentials& credentials) {
    // What a token for one bucket may do; it may not list the buckets.
    Page page;
    return ListPage(account, credentials, "", false, "", 1, page,
                    TrBoth("sign in to {0}", "Cloudflare R2"));
}

Result R2Provider::ListPage(const Account& account, const Credentials& credentials,
                            const std::string& prefix, bool folders, std::string next,
                            int most, Page& out, const LocalisedText& what) const {
    out = Page{};
    Params params = {{"list-type", "2"}, {"encoding-type", "url"}, {"max-keys", std::to_string(most)}};
    if (!prefix.empty()) params.push_back({"prefix", prefix});
    if (folders) params.push_back({"delimiter", "/"});
    if (!next.empty()) params.push_back({"continuation-token", next});
    UltraNetResponse resp;
    Result r = Ask(account, credentials, "", params, {}, resp, what);
    if (!r) return r;

    const std::string xml = BodyText(resp);
    if (xml.find("<ListBucketResult") == std::string::npos)
        return Result::Error(ResultCode::Server,
                             Failed(what, LocalisedText("the answer is no listing",
                                                        Tr("The server answered with an error."))),
                             resp.statusCode);
    const bool encoded = Element(xml, "EncodingType") == "url";
    std::size_t at = 0;
    for (;;) {
        const std::string row = Element(xml, "Contents", at, std::string::npos, &at);
        if (at == std::string::npos) break;
        Object o;
        o.key = ListedKey(row, "Key", encoded);
        o.size = std::strtoll(Element(row, "Size").c_str(), nullptr, 10);
        o.modified = Rfc3339(ParseRfc3339(Element(row, "LastModified")));
        o.storageClass = Element(row, "StorageClass");
        out.objects.push_back(std::move(o));
    }
    for (at = 0;;) {
        const std::string row = Element(xml, "CommonPrefixes", at, std::string::npos, &at);
        if (at == std::string::npos) break;
        out.folders.push_back(ListedKey(row, "Prefix", encoded));
    }
    out.next = ElementText(xml, "NextContinuationToken");
    return Result::Ok();
}

Result R2Provider::ListAll(const Account& account, const Credentials& credentials,
                           const std::string& prefix, std::vector<Object>& out,
                           const LocalisedText& what) const {
    out.clear();
    Page page;
    do {
        Result r = ListPage(account, credentials, prefix, false, page.next, 1000, page, what);
        if (!r) return r;
        out.insert(out.end(), page.objects.begin(), page.objects.end());
    } while (!page.next.empty());
    return Result::Ok();
}

Result R2Provider::List(const Account& account, const Credentials& credentials,
                        const std::string& path, std::vector<Entry>& out) {
    out.clear();
    const std::string folder = NormalizePath(path), prefix = PrefixOfPath(path);
    std::size_t nameless = 0;
    auto add = [&](std::string name, bool isDirectory) -> Entry* {
        // "a//b" and "/a" are keys too, but no path leads to them.
        if (name.empty()) { ++nameless; return nullptr; }
        Entry e;
        e.path = (folder == "/" ? "" : folder) + "/" + name;
        e.name = std::move(name);
        e.isDirectory = isDirectory;
        out.push_back(std::move(e));
        return &out.back();
    };
    Page page;
    int number = 1;
    do {
        if (number > 1)
            LogToThread(LogKind::Step, "The listing continues - page " + std::to_string(number) +
                                       " (" + std::to_string(out.size()) + " entries so far)");
        Result r = ListPage(account, credentials, prefix, true, page.next, 1000, page, "list " + folder);
        if (!r) return r;
        ++number;
        for (const std::string& key : page.folders)
            add(key.substr(prefix.size(), key.size() - prefix.size() - 1), true);
        for (const Object& o : page.objects) {
            if (o.key == prefix) continue;   // the folder itself, made as one
            if (Entry* e = add(o.key.substr(prefix.size()), false)) {
                e->size = o.size;
                e->modified = o.modified;
            }
        }
    } while (!page.next.empty());
    if (nameless)
        LogToThread(LogKind::Step, std::to_string(nameless) +
                                   " entries without a name (an empty part in their key) are left out");
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });
    return Result::Ok();
}

Result R2Provider::MakeDirectory(const Account& account, const Credentials& credentials,
                                 const std::string& path) {
    if (NormalizePath(path) == "/") return Result::Ok();
    UltraNetHttpRequest req;
    req.method = UltraNetHttpMethod::Put;
    req.headers.Set("Content-Type", "application/x-directory");
    req.headers.Set("x-amz-storage-class", kStandard);
    req.headers.Set("If-None-Match", "*");
    UltraNetResponse resp;
    Result r = Ask(account, credentials, PrefixOfPath(path), {}, req, resp,
                   TrBoth("create folder {0}", path));
    if (resp.statusCode == 412) return Result::Ok();   // there already
    return r;
}

Result R2Provider::Upload(const Account& account, const Credentials& credentials,
                          const std::string& localPath, const std::string& remotePath) {
    const LocalisedText what = TrBoth("upload {0}", remotePath);
    const std::string key = KeyOfPath(remotePath);
    if (key.empty())
        return Result::Error(ResultCode::InvalidArgument,
                             Failed(what, LocalisedText("no name for the file",
                                                        Tr("The address, path or name is not valid."))));
    const int64_t total = FileSize(localPath);
    if (total < 0) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));

    UltraNetHttpRequest object;
    object.headers.Set("Content-Type", ContentTypeOf(remotePath));
    object.headers.Set("x-amz-storage-class", kStandard);
    int64_t modified = 0, created = 0;   // the file keeps its own date
    LocalFileDates(localPath, modified, created);
    if (modified > 0) object.headers.Set(kFileDate, std::to_string(modified));

    std::string hash;
    const FillPart fill = [&](int64_t offset, int64_t length, UltraNetHttpRequest& req) {
        hash = AwsHashFile(localPath, offset, length);
        if (hash.empty())
            return UltraNet_ThreadAbortRequested()
                           ? Result::Error(ResultCode::Cancelled, Failed(what, TrBoth("called off")))
                           : Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
        req.headers.Set("x-amz-content-sha256", hash);
        req.bodyFilePath = localPath;
        req.bodyFileOffset = offset;
        req.bodyFileLength = length;
        // As long as the file is large: no whole-transfer limit, a stall limit.
        req.options.timeoutMs = -1;
        req.options.stallTimeoutMs = 60000;
        return Result::Ok();
    };
    if (total > singleUploadLimit_) {
        object.method = UltraNetHttpMethod::Post;
        return InParts(account, credentials, key, total, PartSizeFor(total, partSize_), object, fill, what);
    }
    object.method = UltraNetHttpMethod::Put;
    Result r = fill(0, total, object);
    if (!r) return r;
    UltraNetResponse resp;
    return Ask(account, credentials, key, {}, object, resp, what, hash);
}

Result R2Provider::InParts(const Account& account, const Credentials& credentials,
                           const std::string& key, int64_t total, int64_t partSize,
                           const UltraNetHttpRequest& create, const FillPart& fill,
                           const LocalisedText& what) const {
    UltraNetResponse resp;
    Result r = Ask(account, credentials, key, {{"uploads", ""}}, create, resp, what);
    if (!r) return r;
    const std::string upload = ElementText(BodyText(resp), "UploadId");
    if (upload.empty())
        return Result::Error(ResultCode::Server,
                             Failed(what, LocalisedText("no upload in the answer",
                                                        Tr("the service opened no upload"))),
                             resp.statusCode);

    std::string parts;
    int number = 0;
    for (int64_t offset = 0; r && offset < total; offset += partSize) {
        ++number;
        UltraNetHttpRequest req;
        req.method = UltraNetHttpMethod::Put;
        req.headers.Set("Content-Type", "application/octet-stream");   // or the transport thinks of one
        r = fill(offset, std::min(partSize, total - offset), req);
        if (!r) break;
        r = Ask(account, credentials, key,
                {{"partNumber", std::to_string(number)}, {"uploadId", upload}}, req, resp, what,
                req.headers.Get("x-amz-content-sha256"));
        const std::string body = BodyText(resp);
        r = InAnswer(r, resp, body, what);
        // In a header for bytes that were sent, in the body for a copy.
        std::string tag = resp.headers.Get("ETag");
        if (tag.empty()) tag = ElementText(body, "ETag");
        if (r && tag.empty())
            r = Result::Error(ResultCode::Server,
                              Failed(what, LocalisedText("part " + std::to_string(number) + " was not confirmed",
                                                         Tr("The server answered with an error."))),
                              resp.statusCode);
        parts += "<Part><PartNumber>" + std::to_string(number) + "</PartNumber><ETag>" +
                 UltraCanvas::HTML::EscapeText(tag) + "</ETag></Part>";
    }
    if (r) {
        UltraNetHttpRequest done;
        done.method = UltraNetHttpMethod::Post;
        done.headers.Set("Content-Type", "application/xml");
        done.body = Bytes("<CompleteMultipartUpload xmlns=\"http://s3.amazonaws.com/doc/2006-03-01/\">" +
                          parts + "</CompleteMultipartUpload>");
        done.options.timeoutMs = kAssembleMs;
        r = Ask(account, credentials, key, {{"uploadId", upload}}, done, resp, what);
        r = InAnswer(r, resp, BodyText(resp), what);
    }
    if (!r) {
        // The parts are stored, and charged for, until the upload is ended;
        // R2 does that itself after seven days if this does not get through.
        ClearingUp clearing;
        UltraNetHttpRequest end;
        end.method = UltraNetHttpMethod::Delete;
        end.options.timeoutMs = 15000;
        Ask(account, credentials, key, {{"uploadId", upload}}, end, resp, "end the " + what.english);
    }
    return r;
}

Result R2Provider::Download(const Account& account, const Credentials& credentials,
                            const std::string& remotePath, const std::string& localPath) {
    const LocalisedText what = TrBoth("download {0}", remotePath);
    UltraNetHttpRequest req;
    Result r = Sign(account, credentials, KeyOfPath(remotePath), {}, "", req);
    if (!r) return r;
    UltraNetResponse answer;
    r = DownloadToFile(Credentials{}, std::move(req), localPath, what, &answer);
    if (!r) return r;
    int64_t modified = std::strtoll(answer.headers.Get(kFileDate).c_str(), nullptr, 10);
    if (modified <= 0) modified = ParseHttpDate(answer.headers.Get("Last-Modified"));
    GiveFileDates(localPath, modified, 0);
    return r;
}

Result R2Provider::DeleteKey(const Account& account, const Credentials& credentials,
                             const std::string& key, const LocalisedText& what) const {
    UltraNetHttpRequest req;
    req.method = UltraNetHttpMethod::Delete;
    UltraNetResponse resp;
    return Ask(account, credentials, key, {}, req, resp, what);
}

Result R2Provider::Delete(const Account& account, const Credentials& credentials,
                          const std::string& path, bool isDirectory) {
    const LocalisedText what = TrBoth("delete {0}", path);
    if (NormalizePath(path) == "/")
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText("refusing to delete the root", Tr("the top folder cannot be deleted")));
    if (!isDirectory) return DeleteKey(account, credentials, KeyOfPath(path), what);
    // None is no failure: the folder went with its last file.
    std::vector<Object> all;
    Result r = ListAll(account, credentials, PrefixOfPath(path), all, what);
    // Backwards, so that the folder's own object, the first, goes last.
    for (auto it = all.rbegin(); r && it != all.rend(); ++it)
        r = DeleteKey(account, credentials, it->key, what);
    return r;
}

Result R2Provider::Copy(const Account& account, const Credentials& credentials, const Object& from,
                        const std::string& to, const LocalisedText& what) const {
    R2Address where;
    Result r = R2AddressOf(account.serverUrl, where);
    if (!r) return r;
    const std::string source = "/" + where.bucket + "/" + EncodePath(from.key);
    const std::string storageClass = from.storageClass.empty() ? kStandard : from.storageClass;
    UltraNetResponse resp;
    if (from.size <= singleCopyLimit_) {
        UltraNetHttpRequest req;   // the type and the date are copied along
        req.method = UltraNetHttpMethod::Put;
        req.headers.Set("x-amz-copy-source", source);
        req.headers.Set("x-amz-storage-class", storageClass);
        req.headers.Set("cf-copy-destination-if-none-match", "*");
        req.options.timeoutMs = kAssembleMs;
        r = Ask(account, credentials, to, {}, req, resp, what);
        return InAnswer(r, resp, BodyText(resp), what);
    }
    // In parts, which copy the bytes alone: the rest is read and set again.
    UltraNetHttpRequest head;
    head.method = UltraNetHttpMethod::Head;
    r = Ask(account, credentials, from.key, {}, head, resp, what);
    if (!r) return r;
    UltraNetHttpRequest object;
    object.method = UltraNetHttpMethod::Post;
    object.headers.Set("x-amz-storage-class", storageClass);
    object.headers.Set("If-None-Match", "*");
    for (const auto& [name, value] : resp.headers.Entries()) {
        std::string lower = name;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower.rfind("x-amz-meta-", 0) == 0 || lower == "content-type" || lower == "cache-control" ||
            lower == "content-disposition" || lower == "content-encoding" || lower == "content-language")
            object.headers.Set(lower, value);
    }
    const FillPart fill = [&source](int64_t offset, int64_t length, UltraNetHttpRequest& req) {
        req.headers.Set("x-amz-copy-source", source);
        req.headers.Set("x-amz-copy-source-range", "bytes=" + std::to_string(offset) + "-" +
                                                   std::to_string(offset + length - 1));
        req.options.timeoutMs = kAssembleMs;
        return Result::Ok();
    };
    return InParts(account, credentials, to, from.size, PartSizeFor(from.size, copyPartSize_), object,
                   fill, what);
}

Result R2Provider::Rename(const Account& account, const Credentials& credentials,
                          const std::string& path, const std::string& newName) {
    const LocalisedText what = TrBoth("rename {0}", path);
    const std::string from = NormalizePath(path);
    if (from == "/")
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText("refusing to rename the root", Tr("the top folder cannot be renamed")));
    if (newName.empty() || newName.find('/') != std::string::npos)
        return Result::Error(ResultCode::InvalidArgument,
                             newName.empty() ? TrBoth("no new name given")
                                             : TrBoth("a new name cannot contain '/'"));
    if (newName == Leaf(from)) return Result::Ok();
    const std::string to = (Parent(from) == "/" ? "" : Parent(from)) + "/" + newName;

    // Whether a file or a folder has a name: `file` is filled for a file.
    auto look = [&](const std::string& at, Object& file, bool& folder) {
        file = Object{};
        folder = false;
        UltraNetHttpRequest head;
        head.method = UltraNetHttpMethod::Head;
        UltraNetResponse resp;
        Result r = Ask(account, credentials, KeyOfPath(at), {}, head, resp, what);
        if (r) {
            file.key = KeyOfPath(at);
            file.size = std::strtoll(resp.headers.Get("Content-Length").c_str(), nullptr, 10);
            file.storageClass = resp.headers.Get("x-amz-storage-class");
            return r;
        }
        if (resp.statusCode != 404) return r;
        Page page;
        r = ListPage(account, credentials, PrefixOfPath(at), false, "", 1, page, what);
        folder = r && !page.objects.empty();
        return r;
    };
    Object file, taken;
    bool folder = false, takenFolder = false;
    Result r = look(from, file, folder);
    if (!r) return r;
    if (file.key.empty() && !folder)
        return Result::Error(ResultCode::NotFound,
                             Failed(what, LocalisedText("not found",
                                                        Tr("The file or folder was not found on the server."))));
    r = look(to, taken, takenFolder);
    if (!r) return r;
    if (!taken.key.empty() || takenFolder)
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText(what.english + ": there is already \"" + newName + "\"",
                                           TrF("Cannot rename: \"{0}\" already exists", newName)));

    std::vector<Object> all = {file};
    if (folder) {
        r = ListAll(account, credentials, PrefixOfPath(from), all, what);
        if (!r) return r;
    }
    const std::size_t oldLength = KeyOfPath(from).size();
    auto newKey = [&](const Object& o) { return KeyOfPath(to) + o.key.substr(oldLength); };
    std::size_t copied = 0;
    for (; copied < all.size(); ++copied) {
        r = Copy(account, credentials, all[copied], newKey(all[copied]), what);
        if (!r) break;
    }
    if (!r) {
        ClearingUp clearing;
        while (copied > 0) DeleteKey(account, credentials, newKey(all[--copied]), "undo the " + what.english);
        return r;
    }
    // All of it is there under the new name. One that cannot be removed under
    // the old one is reported; nothing is lost.
    for (auto it = all.rbegin(); r && it != all.rend(); ++it)
        r = DeleteKey(account, credentials, it->key,
                      LocalisedText(what.english + ", removing the old name", what.local));
    return r;
}

Result R2Provider::CreateShareLink(const Account& account, const Credentials& credentials,
                                   const std::string& remotePath,
                                   const ShareLinkOptions& options, ShareLink& out) {
    out = ShareLink{};
    const LocalisedText what = TrBoth("share {0}", remotePath);
    if (!options.password.empty())
        return Result::Error(ResultCode::Unsupported,
                             LocalisedText("R2's links take no password", Tr("This cloud service cannot do that.")));
    const int64_t now = Now();
    if (options.expiresAt > 0 && options.expiresAt <= now)
        return Result::Error(ResultCode::InvalidArgument,
                             Failed(what, LocalisedText("the expiry has passed", Tr("the end date has passed"))));
    // A link to nothing looks like any other: ask whether the file is there.
    UltraNetHttpRequest head;
    head.method = UltraNetHttpMethod::Head;
    UltraNetResponse resp;
    Result r = Ask(account, credentials, KeyOfPath(remotePath), {}, head, resp, what);
    if (!r) return r;

    std::string publicUrl = Trimmed(account.publicBaseUrl);
    if (options.expiresAt == 0 && !publicUrl.empty()) {
        if (publicUrl.find("://") == std::string::npos) publicUrl = "https://" + publicUrl;
        out.url = PublicFolderLink(publicUrl, remotePath);
        return Result::Ok();
    }
    R2Address where;
    r = R2AddressOf(account.serverUrl, where);
    if (!r) return r;
    const int64_t seconds = options.expiresAt > 0 ? std::min(options.expiresAt - now, kLongestLinkSeconds)
                                                  : kLongestLinkSeconds;
    out.url = AwsPresignUrl(ObjectUrl(where, KeyOfPath(remotePath)), KeyOf(account, credentials),
                            seconds, now);
    out.expiresAt = now + seconds;
    return Result::Ok();
}

} // namespace UltraCloud

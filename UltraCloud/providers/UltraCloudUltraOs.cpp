// UltraCloud/providers/UltraCloudUltraOs.cpp
// Version: 0.3.0 - GetPlanPass
// Version: 0.2.1 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.2.0 - HandOver, TakeBack, FetchHandedOver
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudUltraOs.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudWebDav.h>   // NormalizePath

#include "core/UltraCloudInternal.h"
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace UltraCloud::internal;

namespace UltraCloud {

namespace {

std::string AddressOf(std::string given, const char* environment, const char* production) {
    if (given.empty())
        if (const char* set = std::getenv(environment)) given = set;
    if (given.empty()) given = production;
    while (!given.empty() && given.back() == '/') given.pop_back();
    return given;
}

std::string Joined(const std::string& folder, const std::string& name) {
    return NormalizePath(folder == "/" ? "/" + name : folder + "/" + name);
}

std::string PathBody(const std::string& path) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("path", NormalizePath(path));
    return ToJson(body);
}

// The request a link of the portal's stands for. The headers are part of what
// was signed and go out as they are - but for the length, which the transport
// writes itself from the file it sends.
UltraNetHttpRequest RequestOf(const JSONValue& link) {
    UltraNetHttpRequest req;
    req.url = link["url"].GetString();
    req.method = link["method"].GetString() == "PUT" ? UltraNetHttpMethod::Put
                                                     : UltraNetHttpMethod::Get;
    for (const auto& header : link["headers"].GetMembers())
        if (header.first != "Content-Length") req.headers.Set(header.first, header.second.GetString());
    return req;
}

// A link is followed over TLS, as the portal is asked - in the clear only to
// a portal that is asked in the clear, on a developer's machine.
bool LinkIsGood(const JSONValue& link, const std::string& storeUrl) {
    const std::string url = link["url"].GetString();
    return url.rfind("https://", 0) == 0 ||
           (storeUrl.rfind("http://", 0) == 0 && url.rfind("http://", 0) == 0);
}

} // namespace

UltraOsProvider::UltraOsProvider(HttpFn http, OAuthHooks hooks, std::string accountUrl,
                                 std::string storeUrl)
    : OAuthProviderBase(std::move(http), std::move(hooks)),
      accountUrl_(AddressOf(std::move(accountUrl), "ULTRACLOUD_ULTRAOS_ACCOUNT_URL", kAccountUrl)),
      storeUrl_(AddressOf(std::move(storeUrl), "ULTRACLOUD_ULTRAOS_STORE_URL", kStoreUrl)) {}

ProviderCapabilities UltraOsProvider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true; c.upload = true; c.modify = true;
    c.needsOAuth = true;
    return c;
}

UltraNetOAuth2Config UltraOsProvider::OAuthConfig(const OAuthApp& app) const {
    UltraNetOAuth2Config cfg;
    cfg.authorizationEndpoint = accountUrl_ + "/oauth/authorize";
    cfg.tokenEndpoint = accountUrl_ + "/oauth/token";
    cfg.clientId = app.clientId;
    cfg.clientSecret = app.clientSecret;
    cfg.redirectUri = app.redirectUri;
    cfg.scopes = {"openid", "profile", "email", "offline_access", "cloud_storage"};
    // Which of the accounts signed in in this browser, another, or a new one.
    cfg.extraAuthParams["prompt"] = "select_account";
    cfg.usePkce = true;
    return cfg;
}

Result UltraOsProvider::Ask(const Credentials& credentials, const std::string& endpoint,
                            const std::string& jsonBody, UltraNetResponse& response,
                            const LocalisedText& what) {
    UltraNetHttpRequest req;
    req.url = storeUrl_ + "/v1/storage/" + endpoint;
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(jsonBody);
    UltraNetResult net = Send(credentials, req, response);
    return FromHttp(net, response, what);
}

Result UltraOsProvider::Verify(const Account& account, const Credentials& credentials) {
    UltraNetHttpRequest req;
    req.url = storeUrl_ + "/v1/storage";
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("sign in to {0}", LocalisedText("the ULTRA OS Cloud", "ULTRA OS Cloud")));
    if (!r) return r;
    if (!ParseJson(BodyText(resp))["connected"].GetBoolean(false))
        return Result::Error(ResultCode::Unsupported,
                             TrBoth("there is no cloud storage at {0} yet", storeUrl_));
    std::vector<Entry> top;
    return List(account, credentials, "/", top);   // the token may ask for the files
}

Result UltraOsProvider::AccountInfo(const Account&, const Credentials& credentials,
                                    std::string& username, std::string& displayName) {
    UltraNetHttpRequest req;
    req.url = accountUrl_ + "/oauth/userinfo";
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("read the account"));
    if (!r) return r;
    const JSONValue v = ParseJson(BodyText(resp));
    username = v["email"].GetString();
    displayName = v["name"].GetString();
    return Result::Ok();
}

Result UltraOsProvider::GetUsage(const Account&, const Credentials& credentials,
                                 StorageUsage& out) {
    out = StorageUsage{};
    UltraNetHttpRequest req;
    req.url = storeUrl_ + "/v1/storage";
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("read the storage used"));
    if (!r) return r;
    const JSONValue v = ParseJson(BodyText(resp));
    out.usedBytes = v["used_bytes"].GetInteger(StorageUsage::kUnknown);
    out.limitBytes = v["limit_bytes"].GetInteger(StorageUsage::kUnknown);
    out.moreUrl = v["url"].GetString();
    out.handOverBytes = v["chatcube"]["file_bytes"].GetInteger(0);
    if (out.usedBytes < 0)
        return Result::Error(ResultCode::Unsupported, LocalisedText("the store does not say how much is used",
                                           Tr("the server does not say how much is used")));
    return Result::Ok();
}

Result UltraOsProvider::GetPlanPass(const Account&, const Credentials& credentials,
                                    const std::string& subject, std::string& pass) {
    pass.clear();
    JSONValue body = JSONValue::MakeObject();
    body.Set("chatcube_id", subject);
    UltraNetHttpRequest req;
    req.url = storeUrl_ + "/v1/chatcube/plan-pass";
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(ToJson(body));
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    // (What the account pays for is the account's to say: "read the account".)
    Result r = FromHttp(net, resp, TrBoth("read the account"));
    const JSONValue answered = ParseJson(BodyText(resp));
    if (!r) {
        // The account pays for nothing now: the sign-in is a good one.
        if (answered["error"].GetString() == "plan_required") r.code = ResultCode::NotInPlan;
        return r;
    }
    pass = answered["plan_pass"].GetString();
    return pass.empty() ? Result::Error(ResultCode::Server, "read the account: no pass in the answer") : Result::Ok();
}

Result UltraOsProvider::List(const Account&, const Credentials& credentials,
                             const std::string& path, std::vector<Entry>& out) {
    out.clear();
    const std::string folder = NormalizePath(path);
    JSONValue body = JSONValue::MakeObject();
    body.Set("path", folder);
    for (int page = 1;; ++page) {
        UltraNetResponse resp;
        Result r = Ask(credentials, "list", ToJson(body), resp, TrBoth("list {0}", folder));
        if (!r) return r;
        const JSONValue v = ParseJson(BodyText(resp));
        if (!v["folder"].GetBoolean(true))
            return Result::Error(ResultCode::InvalidArgument,
                                 Failed(TrBoth("list {0}", folder), TrBoth("this is a file")));
        const JSONValue& items = v["items"];
        for (std::size_t i = 0; i < items.GetSize(); ++i) {
            Entry e;
            e.name = items[i]["name"].GetString();
            e.path = Joined(folder, e.name);
            e.isDirectory = items[i]["folder"].GetBoolean(false);
            e.size = items[i]["size"].GetInteger(0);
            e.modified = items[i]["modified"].GetString();
            out.push_back(std::move(e));
        }
        const int64_t next = v["next"].GetInteger(0);
        if (next <= 0) break;
        body.Set("after", next);
        LogToThread(LogKind::Step, "The listing continues - page " + std::to_string(page + 1) +
                                   " (" + std::to_string(out.size()) + " entries so far)");
    }
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });
    return Result::Ok();
}

Result UltraOsProvider::MakeDirectory(const Account&, const Credentials& credentials,
                                      const std::string& path) {
    UltraNetResponse resp;   // one that is there already is the answer too
    return Ask(credentials, "folder", PathBody(path), resp, TrBoth("create folder {0}", path));
}

Result UltraOsProvider::Upload(const Account&, const Credentials& credentials,
                               const std::string& localPath, const std::string& remotePath) {
    const int64_t total = FileSize(localPath);
    if (total < 0) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
    const LocalisedText what = TrBoth("upload {0}", remotePath);

    JSONValue body = JSONValue::MakeObject();
    body.Set("path", NormalizePath(remotePath));
    body.Set("size", total);
    int64_t modified = 0, created = 0;   // the file keeps its own date
    LocalFileDates(localPath, modified, created);
    if (modified > 0) body.Set("modified", Rfc3339(modified));
    UltraNetResponse asked;
    Result r = Ask(credentials, "upload", ToJson(body), asked, what);
    if (!r) {
        if (asked.statusCode == 413) r.code = ResultCode::InvalidArgument;   // no storage to buy helps
        return r;
    }
    const JSONValue link = ParseJson(BodyText(asked));
    const std::string upload = link["upload"].GetString();
    if (upload.empty() || !LinkIsGood(link, storeUrl_))
        return Result::Error(ResultCode::Server, Failed(what, TrBoth("no link in the answer")));
    JSONValue which = JSONValue::MakeObject();
    which.Set("upload", upload);

    UltraNetHttpRequest put = RequestOf(link);
    // The body goes out under this type, not under one the transport thinks
    // of; it is not one of the signed headers.
    put.headers.Set("Content-Type", "application/octet-stream");
    put.bodyFilePath = localPath;
    put.bodyFileOffset = 0;
    put.bodyFileLength = total;
    // As long as the file is large: no whole-transfer limit, a stall limit.
    put.options.timeoutMs = -1;
    put.options.stallTimeoutMs = 60000;
    UltraNetResponse stored;
    const UltraNetResult net = Send(Credentials{}, put, stored);   // without the account's token
    r = FromHttp(net, stored, what);
    // 412: the link was used - by this request, whose answer was lost before
    // it was sent again. Whether the file is there is the portal's to say.
    if (!r && stored.statusCode != 412) {
        // The object storage's refusal is not one of the person's sign-in.
        if (r.code == ResultCode::AuthFailed) r.code = ResultCode::Server;
        UltraNetResponse ignored;
        Ask(credentials, "cancel", ToJson(which), ignored, "cancel " + remotePath);
        return r;
    }
    // The file is there; saying so must not fail because it took longer than
    // the sign-in's token lasts - all of it would be sent once more.
    UltraNetResponse finished;
    r = Ask(credentials, "finish", ToJson(which), finished, what);
    Credentials fresh = credentials;
    if (r.code == ResultCode::AuthFailed && finished.statusCode == 401 && RenewThreadCredentials(fresh)) {
        finished = {};
        r = Ask(fresh, "finish", ToJson(which), finished, what);
    }
    return r;
}

Result UltraOsProvider::Download(const Account&, const Credentials& credentials,
                                 const std::string& remotePath, const std::string& localPath) {
    const LocalisedText what = TrBoth("download {0}", remotePath);
    UltraNetResponse asked;
    Result r = Ask(credentials, "download", PathBody(remotePath), asked, what);
    if (!r) return r;
    const JSONValue link = ParseJson(BodyText(asked));
    if (!LinkIsGood(link, storeUrl_))
        return Result::Error(ResultCode::Server, Failed(what, TrBoth("no link in the answer")));
    r = DownloadToFile(Credentials{}, RequestOf(link), localPath, what);   // without the account's token
    if (!r && r.code == ResultCode::AuthFailed) r.code = ResultCode::Server;
    if (r) GiveFileDates(localPath, ParseRfc3339(link["modified"].GetString()), 0);
    return r;
}

Result UltraOsProvider::HandOver(const Account&, const Credentials& credentials,
                                 const std::string& remotePath, std::string& word) {
    const std::string what = "hand over " + remotePath;
    UltraNetResponse answered;
    Result r = Ask(credentials, "share", PathBody(remotePath), answered, what);
    if (!r) {
        // Refused for what the account has or what the file is: the sign-in
        // is a good one.
        const std::string error = ParseJson(BodyText(answered))["error"].GetString();
        if (error == "not_in_plan" || error == "too_large") r.code = ResultCode::NotInPlan;
        else if (error == "stopped") r.code = ResultCode::InvalidArgument;
        return r;
    }
    word = ParseJson(BodyText(answered))["share"].GetString();
    return word.empty() ? Result::Error(ResultCode::Server, what + ": no word in the answer") : Result::Ok();
}

Result UltraOsProvider::TakeBack(const Account&, const Credentials& credentials,
                                 const std::string& remotePath) {
    UltraNetResponse answered;
    return Ask(credentials, "unshare", PathBody(remotePath), answered, "take back " + remotePath);
}

Result UltraOsProvider::FetchHandedOver(const std::string& word, int64_t expectedBytes,
                                        const std::string& localPath) {
    const std::string what = "fetch a file";
    JSONValue body = JSONValue::MakeObject();
    body.Set("share", word);
    UltraNetResponse answered;
    Result r = Ask(Credentials{}, "shared", ToJson(body), answered, what);
    if (!r) {
        if (answered.statusCode == 410) r.code = ResultCode::NotFound;   // it was there
        return r;
    }
    const JSONValue link = ParseJson(BodyText(answered));
    if (!LinkIsGood(link, storeUrl_))
        return Result::Error(ResultCode::Server, what + ": no link in the answer");
    if (link["size"].GetInteger(-1) != expectedBytes)
        return Result::Error(ResultCode::NotFound, what + ": the file there is another one");

    // What is there already is of this file, or longer than it and of none.
    namespace fs = std::filesystem;
    const fs::path place = UltraCanvas::PathFromUtf8(localPath);
    const auto fileBytes = [&place]() -> int64_t {
        std::error_code ec;
        const auto size = fs::file_size(place, ec);
        return ec ? -1 : static_cast<int64_t>(size);
    };
    if (fileBytes() == expectedBytes) return Result::Ok();
    if (fileBytes() > expectedBytes) {
        std::error_code ec;
        fs::remove(place, ec);
    }
    const bool before = SetThreadDownloadContinues(true);
    r = DownloadToFile(Credentials{}, RequestOf(link), localPath, what);
    SetThreadDownloadContinues(before);
    if (!r) {
        if (r.code == ResultCode::AuthFailed) r.code = ResultCode::Server;
        return r;
    }
    if (fileBytes() == expectedBytes) return Result::Ok();
    std::error_code ec;
    fs::remove(place, ec);
    return Result::Error(ResultCode::Server, what + ": what came is not as long as the file");
}

Result UltraOsProvider::Delete(const Account&, const Credentials& credentials,
                               const std::string& path, bool) {
    UltraNetResponse resp;
    return Ask(credentials, "delete", PathBody(path), resp, TrBoth("delete {0}", path));
}

Result UltraOsProvider::Rename(const Account&, const Credentials& credentials,
                               const std::string& path, const std::string& newName) {
    if (newName.empty() || newName.find('/') != std::string::npos)
        return Result::Error(ResultCode::InvalidArgument, TrBoth("not a name: {0}", newName));
    const std::string from = NormalizePath(path);
    JSONValue body = JSONValue::MakeObject();
    body.Set("from", from);
    body.Set("to", Joined(Parent(from), newName));
    UltraNetResponse resp;
    return Ask(credentials, "move", ToJson(body), resp, TrBoth("rename {0}", path));
}

Result UltraOsProvider::CreateShareLink(const Account&, const Credentials&, const std::string&,
                                        const ShareLinkOptions&, ShareLink&) {
    return Result::Error(ResultCode::Unsupported, LocalisedText("the ULTRA OS Cloud has no links to share yet",
                                       TrF("{0} has no links to share", "ULTRA OS Cloud")));
}

} // namespace UltraCloud

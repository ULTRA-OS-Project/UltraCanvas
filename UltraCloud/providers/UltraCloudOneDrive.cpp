// UltraCloud/providers/UltraCloudOneDrive.cpp
// Version: 0.8.0 - a link ends when Graph says (an organisation's default)
// Version: 0.7.1 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.7.0 - GetUsage
// Version: 0.6.0 - a transfer keeps the file's dates: fileSystemInfo sent with an
//                  upload, read back after a download
// Version: 0.5.0 - a download is written to disk as it arrives (DownloadToFile),
//                  an upload sent from the file as it goes (bodyFilePath)
// Version: 0.4.0 - each further page of a listing is logged
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudOneDrive.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudWebDav.h>   // NormalizePath / EncodePath

#include "core/UltraCloudInternal.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud::internal;

namespace UltraCloud {

namespace {
const char* kGraph = "https://graph.microsoft.com/v1.0";

Entry EntryFrom(const JSONValue& item, const std::string& folder) {
    Entry e;
    e.name = item["name"].GetString();
    e.path = (folder == "/" ? "" : folder) + "/" + e.name;
    e.isDirectory = item.Contains("folder");
    e.size = item["size"].GetInteger(0);
    e.modified = item["lastModifiedDateTime"].GetString();
    return e;
}
} // namespace

std::string OneDriveItemUrl(const std::string& path, const std::string& suffix) {
    const std::string p = NormalizePath(path);
    std::string url = std::string(kGraph) + "/me/drive/root";
    if (p != "/") url += ":" + EncodePath(p) + ":";
    if (!suffix.empty()) url += "/" + suffix;
    return url;
}

ProviderCapabilities OneDriveProvider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true; c.upload = true; c.shareLinks = true;
    c.passwordProtectedLinks = true; c.expiringLinks = true;   // personal accounts
    c.needsOAuth = true;
    return c;
}

UltraNetOAuth2Config OneDriveProvider::OAuthConfig(const OAuthApp& app) const {
    UltraNetOAuth2Config cfg;
    cfg.authorizationEndpoint = "https://login.microsoftonline.com/common/oauth2/v2.0/authorize";
    cfg.tokenEndpoint = "https://login.microsoftonline.com/common/oauth2/v2.0/token";
    cfg.clientId = app.clientId;
    cfg.clientSecret = app.clientSecret;
    cfg.redirectUri = app.redirectUri;
    cfg.scopes = {"Files.ReadWrite", "User.Read", "offline_access"};
    cfg.usePkce = true;
    return cfg;
}

Result OneDriveProvider::Verify(const Account&, const Credentials& credentials) {
    UltraNetHttpRequest req;
    req.url = std::string(kGraph) + "/me/drive";
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    return FromHttp(net, resp, TrBoth("sign in to {0}", "OneDrive"));
}

Result OneDriveProvider::AccountInfo(const Account&, const Credentials& credentials,
                                     std::string& username, std::string& displayName) {
    UltraNetHttpRequest req;
    req.url = std::string(kGraph) + "/me";
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("read the {0} account", "OneDrive"));
    if (!r) return r;
    JSONValue v = ParseJson(BodyText(resp));
    username = v["userPrincipalName"].GetString(v["mail"].GetString());
    displayName = v["displayName"].GetString();
    return Result::Ok();
}

Result OneDriveProvider::GetUsage(const Account&, const Credentials& credentials,
                                  StorageUsage& out) {
    out = StorageUsage{};
    UltraNetHttpRequest req;
    req.url = std::string(kGraph) + "/me/drive" + Query({{"$select", "quota"}});
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("read the storage used"));
    if (!r) return r;
    const JSONValue v = ParseJson(BodyText(resp));
    const JSONValue& quota = v["quota"];
    out.usedBytes = quota["used"].GetInteger(StorageUsage::kUnknown);
    const int64_t total = quota["total"].GetInteger(0);
    if (total > 0) out.limitBytes = total;
    if (out.usedBytes < 0)
        return Result::Error(ResultCode::Unsupported,
                             TrBoth("{0} does not say how much is used", "OneDrive"));
    return Result::Ok();
}

Result OneDriveProvider::List(const Account&, const Credentials& credentials,
                              const std::string& path, std::vector<Entry>& out) {
    out.clear();
    const std::string folder = NormalizePath(path);
    std::string url = OneDriveItemUrl(folder, "children")
                    + Query({{"$select", "name,size,lastModifiedDateTime,folder,file"}, {"$top", "200"}});
    int page = 1;
    while (!url.empty()) {
        UltraNetHttpRequest req;
        req.url = url;
        UltraNetResponse resp;
        UltraNetResult net = Send(credentials, req, resp);
        Result r = FromHttp(net, resp, TrBoth("list {0}", path));
        if (!r) return r;
        JSONValue v = ParseJson(BodyText(resp));
        const JSONValue& items = v["value"];
        for (std::size_t i = 0; i < items.GetSize(); ++i) out.push_back(EntryFrom(items[i], folder));
        url = v["@odata.nextLink"].GetString();
        if (!url.empty())
            LogToThread(LogKind::Step, "The listing continues - page " + std::to_string(++page) +
                                       " (" + std::to_string(out.size()) + " entries so far)");
    }
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });
    return Result::Ok();
}

Result OneDriveProvider::MakeDirectory(const Account&, const Credentials& credentials,
                                       const std::string& path) {
    const std::string p = NormalizePath(path);
    if (p == "/") return Result::Ok();
    JSONValue body = JSONValue::MakeObject();
    body.Set("name", Leaf(p));
    body.Set("folder", JSONValue::MakeObject());
    body.Set("@microsoft.graph.conflictBehavior", "fail");
    UltraNetHttpRequest req;
    req.url = OneDriveItemUrl(Parent(p), "children");
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(ToJson(body));
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("create folder {0}", path));
    if (!r && resp.statusCode == 409) return Result::Ok();   // already there
    return r;
}

namespace {
// The file's own dates as OneDrive keeps them: fileSystemInfo is the date
// the file had on the client, which OneDrive shows - and keeps the creation
// date too. Empty when the local file gives none.
JSONValue FileSystemInfoFor(const std::string& localPath) {
    int64_t modified = 0, created = 0;
    LocalFileDates(localPath, modified, created);
    JSONValue info = JSONValue::MakeObject();
    if (modified > 0) info.Set("lastModifiedDateTime", Rfc3339(modified));
    if (created > 0) info.Set("createdDateTime", Rfc3339(created));
    return info;
}
} // namespace

Result OneDriveProvider::Upload(const Account&, const Credentials& credentials,
                                const std::string& localPath, const std::string& remotePath) {
    const int64_t total = FileSize(localPath);
    if (total < 0) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
    const LocalisedText what = TrBoth("upload {0}", remotePath);

    // The bytes are read from the file as they are sent, here and in the
    // chunks below.
    if (total <= simpleUploadLimit_) {
        UltraNetHttpRequest req;
        req.url = OneDriveItemUrl(remotePath, "content");
        req.method = UltraNetHttpMethod::Put;
        req.headers.Set("Content-Type", "application/octet-stream");
        req.bodyFilePath = localPath;
        UltraNetResponse resp;
        UltraNetResult net = Send(credentials, req, resp);
        Result r = FromHttp(net, resp, what);
        // A simple upload carries no metadata: the file's dates follow in an
        // update of the item. Best effort - the bytes are there.
        const JSONValue info = FileSystemInfoFor(localPath);
        if (r && info.GetSize() > 0) {
            JSONValue patch = JSONValue::MakeObject();
            patch.Set("fileSystemInfo", info);
            UltraNetHttpRequest dated;
            dated.url = OneDriveItemUrl(remotePath, "");
            dated.method = UltraNetHttpMethod::Custom;
            dated.customMethod = "PATCH";
            dated.headers.Set("Content-Type", "application/json");
            dated.body = Bytes(ToJson(patch));
            UltraNetResponse datedResp;
            Send(credentials, dated, datedResp);
        }
        return r;
    }

    // Large file: an upload session, then the bytes in chunks streamed from
    // disk against the pre-authorised session URL (no bearer token there).
    JSONValue item = JSONValue::MakeObject();
    item.Set("@microsoft.graph.conflictBehavior", "replace");
    // The file's dates go with the session's item.
    const JSONValue info = FileSystemInfoFor(localPath);
    if (info.GetSize() > 0) item.Set("fileSystemInfo", info);
    JSONValue body = JSONValue::MakeObject();
    body.Set("item", item);
    UltraNetHttpRequest open;
    open.url = OneDriveItemUrl(remotePath, "createUploadSession");
    open.method = UltraNetHttpMethod::Post;
    open.headers.Set("Content-Type", "application/json");
    open.body = Bytes(ToJson(body));
    UltraNetResponse openResp;
    UltraNetResult net = Send(credentials, open, openResp);
    Result r = FromHttp(net, openResp, what);
    if (!r) return r;
    const std::string uploadUrl = ParseJson(BodyText(openResp))["uploadUrl"].GetString();
    if (uploadUrl.empty())
        return Result::Error(ResultCode::Server,
                             Failed(what,
                                    LocalisedText("no upload session", Tr("the service opened no upload"))));

    for (int64_t offset = 0; offset < total; offset += chunkSize_) {
        const int64_t length = std::min(chunkSize_, total - offset);
        UltraNetHttpRequest put;
        put.url = uploadUrl;
        put.method = UltraNetHttpMethod::Put;
        put.headers.Set("Content-Range", ContentRange(offset, length, total));
        put.headers.Set("Content-Type", "application/octet-stream");
        put.bodyFilePath = localPath;
        put.bodyFileOffset = offset;
        put.bodyFileLength = length;
        put.options.timeoutMs = 600000;
        UltraNetResponse putResp;
        UltraNetResult cnet = http_(put, putResp);   // session URL carries its own auth
        Result cr = FromHttp(cnet, putResp, what);
        if (!cr) return cr;
    }
    return Result::Ok();
}

Result OneDriveProvider::Download(const Account&, const Credentials& credentials,
                                  const std::string& remotePath, const std::string& localPath) {
    UltraNetHttpRequest req;
    req.url = OneDriveItemUrl(remotePath, "content");   // 302 to the bytes; followed
    // Written to disk as it arrives, not held in memory first.
    Result r = DownloadToFile(credentials, std::move(req), localPath, TrBoth("download {0}", remotePath));
    // The copy keeps the file's dates, asked of the item. Best effort: a
    // refusal here leaves the file downloaded, dated now.
    if (r) {
        UltraNetHttpRequest asked;
        asked.url = OneDriveItemUrl(remotePath, "") + Query({{"$select", "fileSystemInfo"}});
        UltraNetResponse answer;
        UltraNetResult net = Send(credentials, asked, answer);
        if (FromHttp(net, answer, "dates of " + remotePath)) {
            const JSONValue item = ParseJson(BodyText(answer));
            const JSONValue& info = item["fileSystemInfo"];
            if (info.IsObject())
                GiveFileDates(localPath, ParseRfc3339(info["lastModifiedDateTime"].GetString()),
                              ParseRfc3339(info["createdDateTime"].GetString()));
        }
    }
    return r;
}

Result OneDriveProvider::CreateShareLink(const Account&, const Credentials& credentials,
                                         const std::string& remotePath,
                                         const ShareLinkOptions& options, ShareLink& out) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", options.readOnly ? "view" : "edit");
    body.Set("scope", "anonymous");
    if (!options.password.empty()) body.Set("password", options.password);
    if (options.expiresAt > 0)     body.Set("expirationDateTime", Rfc3339(options.expiresAt));
    UltraNetHttpRequest req;
    req.url = OneDriveItemUrl(remotePath, "createLink");
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(ToJson(body));
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("share {0}", remotePath));
    if (!r) return r;
    JSONValue v = ParseJson(BodyText(resp));
    const std::string url = v["link"]["webUrl"].GetString();
    if (url.empty())
        return Result::Error(ResultCode::Server,
                             Failed(TrBoth("share {0}", remotePath), TrBoth("no link in the answer")));
    out = ShareLink{};
    out.url = url;
    out.id = v["id"].GetString();
    out.expiresAt = LinkEnd(v["expirationDateTime"], options.expiresAt);
    return Result::Ok();
}

} // namespace UltraCloud

// UltraCloud/providers/UltraCloudDropbox.cpp
// Version: 0.8.0 - a link ends when Dropbox says (a team's default, a link made earlier)
// Version: 0.7.1 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.7.0 - GetUsage
// Version: 0.6.0 - a transfer keeps the file's date: client_modified on an upload,
//                  Dropbox-API-Result's on a download
// Version: 0.5.0 - a download is written to disk as it arrives (DownloadToFile),
//                  an upload sent from the file as it goes (bodyFilePath)
// Version: 0.4.0 - each further page of a listing is logged
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudDropbox.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudWebDav.h>   // NormalizePath

#include "core/UltraCloudInternal.h"

#include <algorithm>
#include <fstream>
#include <string>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud::internal;

namespace UltraCloud {

namespace {
const char* kApi     = "https://api.dropboxapi.com/2/";
const char* kContent = "https://content.dropboxapi.com/2/";

Entry EntryFrom(const JSONValue& e) {
    Entry out;
    out.name = e["name"].GetString();
    out.path = NormalizePath(e["path_display"].GetString(e["path_lower"].GetString()));
    out.isDirectory = e[".tag"].GetString() == "folder";
    out.size = e["size"].GetInteger(0);
    out.modified = e["server_modified"].GetString();
    return out;
}
} // namespace

std::string DropboxPath(const std::string& path) {
    const std::string p = NormalizePath(path);
    return p == "/" ? "" : p;
}

ProviderCapabilities DropboxProvider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true; c.upload = true; c.shareLinks = true;
    c.passwordProtectedLinks = true; c.expiringLinks = true;   // paid plans
    c.needsOAuth = true;
    return c;
}

UltraNetOAuth2Config DropboxProvider::OAuthConfig(const OAuthApp& app) const {
    UltraNetOAuth2Config cfg;
    cfg.authorizationEndpoint = "https://www.dropbox.com/oauth2/authorize";
    cfg.tokenEndpoint = "https://api.dropboxapi.com/oauth2/token";
    cfg.clientId = app.clientId;
    cfg.clientSecret = app.clientSecret;
    cfg.redirectUri = app.redirectUri;
    cfg.scopes = {"account_info.read", "files.metadata.read", "files.content.read",
                  "files.content.write", "sharing.read", "sharing.write"};
    cfg.extraAuthParams["token_access_type"] = "offline";
    cfg.usePkce = true;
    return cfg;
}

Result DropboxProvider::Rpc(const Credentials& credentials, const std::string& endpoint,
                            const std::string& jsonBody, UltraNetResponse& response,
                            const LocalisedText& what) {
    UltraNetHttpRequest req;
    req.url = std::string(kApi) + endpoint;
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(jsonBody);
    UltraNetResult net = Send(credentials, req, response);
    return FromHttp(net, response, what);
}

Result DropboxProvider::ContentFromFile(const Credentials& credentials,
                                        const std::string& endpoint, const std::string& apiArg,
                                        const std::string& localPath, int64_t offset,
                                        int64_t length, UltraNetResponse& response,
                                        const LocalisedText& what) {
    UltraNetHttpRequest req;
    req.url = std::string(kContent) + endpoint;
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Dropbox-API-Arg", apiArg);
    req.headers.Set("Content-Type", "application/octet-stream");
    req.bodyFilePath = localPath;
    req.bodyFileOffset = offset;
    req.bodyFileLength = length;
    // Up to 150 MB in one request: no whole-transfer limit, a stall limit.
    req.options.timeoutMs = -1;
    req.options.stallTimeoutMs = 30000;
    UltraNetResult net = Send(credentials, req, response);
    return FromHttp(net, response, what);
}

Result DropboxProvider::Verify(const Account&, const Credentials& credentials) {
    UltraNetResponse resp;
    return Rpc(credentials, "users/get_current_account", "null", resp, TrBoth("sign in to {0}", "Dropbox"));
}

Result DropboxProvider::AccountInfo(const Account&, const Credentials& credentials,
                                    std::string& username, std::string& displayName) {
    UltraNetResponse resp;
    Result r = Rpc(credentials, "users/get_current_account", "null", resp, TrBoth("read the {0} account", "Dropbox"));
    if (!r) return r;
    JSONValue v = ParseJson(BodyText(resp));
    username = v["email"].GetString();
    displayName = v["name"]["display_name"].GetString();
    return Result::Ok();
}

Result DropboxProvider::GetUsage(const Account&, const Credentials& credentials,
                                 StorageUsage& out) {
    out = StorageUsage{};
    UltraNetResponse resp;
    Result r = Rpc(credentials, "users/get_space_usage", "null", resp, TrBoth("read the storage used"));
    if (!r) return r;
    const JSONValue v = ParseJson(BodyText(resp));
    const JSONValue& allocation = v["allocation"];
    out.usedBytes = v["used"].GetInteger(StorageUsage::kUnknown);
    int64_t limit = allocation["allocated"].GetInteger(StorageUsage::kUnknown);
    if (allocation[".tag"].GetString() == "team") {
        // A member's own limit inside the team's space; 0 is none, and then
        // what counts is the space the team shares.
        const int64_t own = allocation["user_within_team_space_allocated"].GetInteger(0);
        if (own > 0) limit = own;
        else out.usedBytes = allocation["used"].GetInteger(out.usedBytes);
    }
    if (limit > 0) out.limitBytes = limit;
    if (out.usedBytes < 0)
        return Result::Error(ResultCode::Unsupported,
                             TrBoth("{0} does not say how much is used", "Dropbox"));
    return Result::Ok();
}

Result DropboxProvider::List(const Account&, const Credentials& credentials,
                             const std::string& path, std::vector<Entry>& out) {
    out.clear();
    UltraNetResponse resp;
    JSONValue arg = JSONValue::MakeObject();
    arg.Set("path", DropboxPath(path));
    Result r = Rpc(credentials, "files/list_folder", ToJson(arg), resp, TrBoth("list {0}", path));
    if (!r) return r;
    int page = 1;
    while (true) {
        JSONValue v = ParseJson(BodyText(resp));
        const JSONValue& entries = v["entries"];
        for (std::size_t i = 0; i < entries.GetSize(); ++i) out.push_back(EntryFrom(entries[i]));
        if (!v["has_more"].GetBoolean(false)) break;
        LogToThread(LogKind::Step, "The listing continues - page " + std::to_string(++page) +
                                   " (" + std::to_string(out.size()) + " entries so far)");
        JSONValue cont = JSONValue::MakeObject();
        cont.Set("cursor", v["cursor"].GetString());
        resp = UltraNetResponse{};
        r = Rpc(credentials, "files/list_folder/continue", ToJson(cont), resp, TrBoth("list {0}", path));
        if (!r) return r;
    }
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });
    return Result::Ok();
}

Result DropboxProvider::MakeDirectory(const Account&, const Credentials& credentials,
                                      const std::string& path) {
    UltraNetResponse resp;
    JSONValue arg = JSONValue::MakeObject();
    arg.Set("path", DropboxPath(path));
    arg.Set("autorename", false);
    Result r = Rpc(credentials, "files/create_folder_v2", ToJson(arg), resp, TrBoth("create folder {0}", path));
    // Already there: Dropbox answers 409 with a path/conflict error.
    if (!r && resp.statusCode == 409 && BodyText(resp).find("conflict") != std::string::npos)
        return Result::Ok();
    return r;
}

Result DropboxProvider::Upload(const Account&, const Credentials& credentials,
                               const std::string& localPath, const std::string& remotePath) {
    const int64_t total = FileSize(localPath);
    if (total < 0) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
    const LocalisedText what = TrBoth("upload {0}", remotePath);

    JSONValue commit = JSONValue::MakeObject();
    commit.Set("path", DropboxPath(remotePath));
    commit.Set("mode", "overwrite");
    commit.Set("mute", true);
    // The file keeps its own date: Dropbox shows client_modified as the
    // file's date (it keeps no creation date). Whole seconds, as it asks.
    int64_t modified = 0, created = 0;
    LocalFileDates(localPath, modified, created);
    if (modified > 0) commit.Set("client_modified", Rfc3339(modified));

    // Every body below is read from the file as it is sent: memory stays at
    // libcurl's buffer, whatever the size of the file or the chunk.
    if (total <= simpleUploadLimit_) {
        UltraNetResponse resp;
        return ContentFromFile(credentials, "files/upload", ToJson(commit), localPath, 0, total,
                               resp, what);
    }

    // Upload session: start carries the first chunk, append_v2 the middle
    // ones, finish the last one together with the commit.
    int64_t offset = std::min(chunkSize_, total);
    JSONValue startArg = JSONValue::MakeObject();
    startArg.Set("close", false);
    UltraNetResponse startResp;
    Result r = ContentFromFile(credentials, "files/upload_session/start", ToJson(startArg),
                               localPath, 0, offset, startResp, what);
    if (!r) return r;
    const std::string sessionId = ParseJson(BodyText(startResp))["session_id"].GetString();
    if (sessionId.empty())
        return Result::Error(ResultCode::Server,
                             Failed(what,
                                    LocalisedText("no upload session", Tr("the service opened no upload"))));

    auto cursor = [&sessionId](int64_t at) {
        JSONValue c = JSONValue::MakeObject();
        c.Set("session_id", sessionId);
        c.Set("offset", at);
        return c;
    };
    while (total - offset > chunkSize_) {
        JSONValue appendArg = JSONValue::MakeObject();
        appendArg.Set("cursor", cursor(offset));
        appendArg.Set("close", false);
        UltraNetResponse appendResp;
        r = ContentFromFile(credentials, "files/upload_session/append_v2", ToJson(appendArg),
                            localPath, offset, chunkSize_, appendResp, what);
        if (!r) return r;
        offset += chunkSize_;
    }
    JSONValue finishArg = JSONValue::MakeObject();
    finishArg.Set("cursor", cursor(offset));
    finishArg.Set("commit", commit);
    UltraNetResponse finishResp;
    return ContentFromFile(credentials, "files/upload_session/finish", ToJson(finishArg),
                           localPath, offset, total - offset, finishResp, what);
}

Result DropboxProvider::Download(const Account&, const Credentials& credentials,
                                 const std::string& remotePath, const std::string& localPath) {
    JSONValue arg = JSONValue::MakeObject();
    arg.Set("path", DropboxPath(remotePath));
    UltraNetHttpRequest req;
    req.url = std::string(kContent) + "files/download";
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Dropbox-API-Arg", ToJson(arg));
    // Written to disk as it arrives, not held in memory first.
    UltraNetResponse answer;
    Result r = DownloadToFile(credentials, std::move(req), localPath, TrBoth("download {0}", remotePath),
                              &answer);
    // The copy keeps the file's date: the metadata rides in this header.
    if (r) {
        const JSONValue meta = ParseJson(answer.headers.Get("Dropbox-API-Result"));
        if (meta.IsObject())
            GiveFileDates(localPath, ParseRfc3339(meta["client_modified"].GetString()), 0);
    }
    return r;
}

Result DropboxProvider::CreateShareLink(const Account&, const Credentials& credentials,
                                        const std::string& remotePath,
                                        const ShareLinkOptions& options, ShareLink& out) {
    JSONValue settings = JSONValue::MakeObject();
    settings.Set("requested_visibility", options.password.empty() ? "public" : "password");
    settings.Set("audience", "public");
    settings.Set("access", options.readOnly ? "viewer" : "editor");
    if (!options.password.empty()) settings.Set("link_password", options.password);
    if (options.expiresAt > 0)     settings.Set("expires", Rfc3339(options.expiresAt));
    JSONValue arg = JSONValue::MakeObject();
    arg.Set("path", DropboxPath(remotePath));
    arg.Set("settings", settings);

    UltraNetResponse resp;
    Result r = Rpc(credentials, "sharing/create_shared_link_with_settings", ToJson(arg), resp,
                   TrBoth("share {0}", remotePath));
    if (!r) {
        // A link already exists for the file: fetch it instead of failing.
        if (resp.statusCode == 409 &&
            BodyText(resp).find("shared_link_already_exists") != std::string::npos) {
            JSONValue q = JSONValue::MakeObject();
            q.Set("path", DropboxPath(remotePath));
            q.Set("direct_only", true);
            UltraNetResponse listResp;
            Result lr = Rpc(credentials, "sharing/list_shared_links", ToJson(q), listResp,
                            TrBoth("share {0}", remotePath));
            if (!lr) return lr;
            JSONValue v = ParseJson(BodyText(listResp));
            const JSONValue& links = v["links"];
            if (links.GetSize() == 0)
                return Result::Error(ResultCode::Server,
                                     Failed(TrBoth("share {0}", remotePath),
                                            LocalisedText("no link returned", Tr("no link in the answer"))));
            out = ShareLink{};
            out.url = links[0]["url"].GetString();
            out.id = links[0]["id"].GetString();
            out.expiresAt = LinkEnd(links[0]["expires"], 0);   // its own, not the one asked for now
            return Result::Ok();
        }
        return r;
    }
    JSONValue v = ParseJson(BodyText(resp));
    if (v["url"].GetString().empty())
        return Result::Error(ResultCode::Server,
                             Failed(TrBoth("share {0}", remotePath), TrBoth("no link in the answer")));
    out = ShareLink{};
    out.url = v["url"].GetString();
    out.id = v["id"].GetString();
    out.expiresAt = LinkEnd(v["expires"], options.expiresAt);
    return Result::Ok();
}

} // namespace UltraCloud

// UltraCloud/providers/UltraCloudGoogleDrive.cpp
// Version: 0.7.1 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.7.0 - GetUsage
// Version: 0.6.0 - a transfer keeps the file's dates: modifiedTime / createdTime
//                  sent with an upload, read back after a download
// Version: 0.5.0 - a download is written to disk as it arrives (DownloadToFile),
//                  an upload sent from the file as it goes (bodyFilePath)
// Version: 0.4.0 - each further page of a listing is logged
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudGoogleDrive.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudWebDav.h>   // NormalizePath

#include "core/UltraCloudInternal.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

using namespace UltraCloud::internal;

namespace UltraCloud {

namespace {
const char* kApi    = "https://www.googleapis.com/drive/v3";
const char* kUpload = "https://www.googleapis.com/upload/drive/v3";
const char* kFolderMime = "application/vnd.google-apps.folder";

std::vector<std::string> Segments(const std::string& path) {
    std::vector<std::string> out;
    std::stringstream ss(NormalizePath(path));
    std::string seg;
    while (std::getline(ss, seg, '/')) if (!seg.empty()) out.push_back(seg);
    return out;
}

std::string EscapeQuery(const std::string& s) {
    std::string out;
    for (char c : s) { if (c == '\\' || c == '\'') out.push_back('\\'); out.push_back(c); }
    return out;
}
} // namespace

std::string GoogleDriveChildQuery(const std::string& parentId, const std::string& name) {
    return "'" + EscapeQuery(parentId) + "' in parents and name = '" + EscapeQuery(name)
         + "' and trashed = false";
}

ProviderCapabilities GoogleDriveProvider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true; c.upload = true; c.shareLinks = true;
    c.passwordProtectedLinks = false; c.expiringLinks = false;   // not for "anyone" links
    c.needsOAuth = true;
    return c;
}

UltraNetOAuth2Config GoogleDriveProvider::OAuthConfig(const OAuthApp& app) const {
    UltraNetOAuth2Config cfg;
    cfg.authorizationEndpoint = "https://accounts.google.com/o/oauth2/v2/auth";
    cfg.tokenEndpoint = "https://oauth2.googleapis.com/token";
    cfg.clientId = app.clientId;
    cfg.clientSecret = app.clientSecret;
    cfg.redirectUri = app.redirectUri;
    cfg.scopes = {"https://www.googleapis.com/auth/drive"};
    cfg.extraAuthParams["access_type"] = "offline";
    cfg.extraAuthParams["prompt"] = "consent";
    cfg.usePkce = true;
    return cfg;
}

namespace {
// The file's own dates in Drive metadata: modifiedTime always writable,
// createdTime only when the file is created (a replaced file keeps its own).
void SetDriveDates(JSONValue& meta, const std::string& localPath, bool creating) {
    int64_t modified = 0, created = 0;
    LocalFileDates(localPath, modified, created);
    if (modified > 0) meta.Set("modifiedTime", Rfc3339(modified));
    if (creating && created > 0) meta.Set("createdTime", Rfc3339(created));
}
} // namespace

Result GoogleDriveProvider::GetJson(const Credentials& credentials, const std::string& url,
                                    JSONValue& out, const LocalisedText& what) {
    UltraNetHttpRequest req;
    req.url = url;
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, what);
    if (!r) return r;
    out = ParseJson(BodyText(resp));
    return Result::Ok();
}

Result GoogleDriveProvider::FindChild(const Credentials& credentials, const std::string& parentId,
                                      const std::string& name, std::string& id, std::string& mimeType) {
    JSONValue v;
    Result r = GetJson(credentials,
        std::string(kApi) + "/files" + Query({{"q", GoogleDriveChildQuery(parentId, name)},
                                             {"fields", "files(id,mimeType)"}, {"pageSize", "1"}}),
        v, TrBoth("look up {0}", name));
    if (!r) return r;
    const JSONValue& files = v["files"];
    if (files.GetSize() == 0)
        return Result::Error(ResultCode::NotFound,
                             TrBoth("no such entry: {0}", name));
    id = files[0]["id"].GetString();
    mimeType = files[0]["mimeType"].GetString();
    return Result::Ok();
}

Result GoogleDriveProvider::ResolveId(const Credentials& credentials, const std::string& path,
                                      std::string& id) {
    id = "root";
    for (const auto& seg : Segments(path)) {
        std::string next, mime;
        Result r = FindChild(credentials, id, seg, next, mime);
        if (!r) return r;
        id = next;
    }
    return Result::Ok();
}

Result GoogleDriveProvider::Verify(const Account&, const Credentials& credentials) {
    JSONValue v;
    return GetJson(credentials, std::string(kApi) + "/about" + Query({{"fields", "user"}}), v,
                   "sign in to Google Drive");
}

Result GoogleDriveProvider::AccountInfo(const Account&, const Credentials& credentials,
                                        std::string& username, std::string& displayName) {
    JSONValue v;
    Result r = GetJson(credentials, std::string(kApi) + "/about" + Query({{"fields", "user"}}), v,
                       "read Google account");
    if (!r) return r;
    username = v["user"]["emailAddress"].GetString();
    displayName = v["user"]["displayName"].GetString();
    return Result::Ok();
}

Result GoogleDriveProvider::GetUsage(const Account&, const Credentials& credentials,
                                     StorageUsage& out) {
    out = StorageUsage{};
    JSONValue v;
    Result r = GetJson(credentials,
                       std::string(kApi) + "/about" + Query({{"fields", "storageQuota"}}), v,
                       "read the storage used");
    if (!r) return r;
    // Google writes its 64-bit numbers as strings. No "limit": the account
    // has none.
    const JSONValue& quota = v["storageQuota"];
    auto number = [&quota](const char* name) {
        const std::string text = quota[name].GetString();
        return text.empty() ? StorageUsage::kUnknown
                            : static_cast<int64_t>(std::strtoll(text.c_str(), nullptr, 10));
    };
    out.usedBytes = number("usage");
    out.limitBytes = number("limit");
    if (out.usedBytes < 0)
        return Result::Error(ResultCode::Unsupported,
                             TrBoth("{0} does not say how much is used", "Google"));
    out.unlimited = out.limitBytes < 0;
    return Result::Ok();
}

Result GoogleDriveProvider::List(const Account&, const Credentials& credentials,
                                 const std::string& path, std::vector<Entry>& out) {
    out.clear();
    const std::string folder = NormalizePath(path);
    std::string folderId;
    Result rid = ResolveId(credentials, folder, folderId);
    if (!rid) return rid;

    std::string pageToken;
    int page = 1;
    do {
        std::vector<std::pair<std::string, std::string>> params = {
            {"q", "'" + EscapeQuery(folderId) + "' in parents and trashed = false"},
            {"fields", "nextPageToken,files(id,name,mimeType,size,modifiedTime)"},
            {"pageSize", "200"}};
        if (!pageToken.empty()) params.push_back({"pageToken", pageToken});
        JSONValue v;
        Result r = GetJson(credentials, std::string(kApi) + "/files" + Query(params), v, TrBoth("list {0}", path));
        if (!r) return r;
        const JSONValue& files = v["files"];
        for (std::size_t i = 0; i < files.GetSize(); ++i) {
            const JSONValue& f = files[i];
            Entry e;
            e.name = f["name"].GetString();
            e.path = (folder == "/" ? "" : folder) + "/" + e.name;
            e.isDirectory = f["mimeType"].GetString() == kFolderMime;
            e.size = f["size"].IsString() ? std::strtoll(f["size"].GetString().c_str(), nullptr, 10)
                                          : f["size"].GetInteger(0);
            e.modified = f["modifiedTime"].GetString();
            out.push_back(std::move(e));
        }
        pageToken = v["nextPageToken"].GetString();
        if (!pageToken.empty())
            LogToThread(LogKind::Step, "The listing continues - page " + std::to_string(++page) +
                                       " (" + std::to_string(out.size()) + " entries so far)");
    } while (!pageToken.empty());

    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });
    return Result::Ok();
}

Result GoogleDriveProvider::MakeDirectory(const Account&, const Credentials& credentials,
                                          const std::string& path) {
    const std::string p = NormalizePath(path);
    if (p == "/") return Result::Ok();
    std::string parentId;
    Result rp = ResolveId(credentials, Parent(p), parentId);
    if (!rp) return rp;
    std::string existing, mime;
    if (FindChild(credentials, parentId, Leaf(p), existing, mime)) return Result::Ok();

    JSONValue body = JSONValue::MakeObject();
    body.Set("name", Leaf(p));
    body.Set("mimeType", kFolderMime);
    JSONValue parents = JSONValue::MakeArray();
    parents.Append(parentId);
    body.Set("parents", parents);
    UltraNetHttpRequest req;
    req.url = std::string(kApi) + "/files";
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(ToJson(body));
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    return FromHttp(net, resp, TrBoth("create folder {0}", path));
}

Result GoogleDriveProvider::UploadResumable(const Credentials& credentials,
                                            const std::string& localPath, int64_t total,
                                            const std::string& name, const std::string& parentId,
                                            const std::string& existingId, const LocalisedText& what) {
    // Open the session: a create (metadata with the parent) or an update in place.
    UltraNetHttpRequest open;
    if (existingId.empty()) {
        JSONValue meta = JSONValue::MakeObject();
        meta.Set("name", name);
        JSONValue parents = JSONValue::MakeArray();
        parents.Append(parentId);
        meta.Set("parents", parents);
        SetDriveDates(meta, localPath, true);
        open.url = std::string(kUpload) + "/files" + Query({{"uploadType", "resumable"}});
        open.method = UltraNetHttpMethod::Post;
        open.headers.Set("Content-Type", "application/json; charset=UTF-8");
        open.body = Bytes(ToJson(meta));
    } else {
        open.url = std::string(kUpload) + "/files/" + existingId + Query({{"uploadType", "resumable"}});
        open.method = UltraNetHttpMethod::Custom;
        open.customMethod = "PATCH";
        JSONValue meta = JSONValue::MakeObject();
        SetDriveDates(meta, localPath, false);
        if (meta.GetSize() > 0) {
            open.headers.Set("Content-Type", "application/json; charset=UTF-8");
            open.body = Bytes(ToJson(meta));
        }
    }
    open.headers.Set("X-Upload-Content-Type", "application/octet-stream");
    open.headers.Set("X-Upload-Content-Length", std::to_string(total));
    UltraNetResponse openResp;
    UltraNetResult net = Send(credentials, open, openResp);
    Result r = FromHttp(net, openResp, what);
    if (!r) return r;
    const std::string sessionUri = openResp.headers.Get("Location");
    if (sessionUri.empty())
        return Result::Error(ResultCode::Server,
                             Failed(what,
                                    LocalisedText("no upload session", Tr("the service opened no upload"))));

    // The chunks. Google answers 308 (Resume Incomplete) to every chunk but
    // the last, which must not be followed as a redirect.
    // Each chunk is read from the file as it is sent.
    for (int64_t offset = 0; offset < total; offset += chunkSize_) {
        const int64_t length = std::min(chunkSize_, total - offset);
        UltraNetHttpRequest put;
        put.url = sessionUri;
        put.method = UltraNetHttpMethod::Put;
        put.headers.Set("Content-Range", ContentRange(offset, length, total));
        put.headers.Set("Content-Type", "application/octet-stream");
        put.bodyFilePath = localPath;
        put.bodyFileOffset = offset;
        put.bodyFileLength = length;
        put.options.followRedirects = false;
        put.options.timeoutMs = 600000;
        UltraNetResponse putResp;
        UltraNetResult pnet = Send(credentials, put, putResp);
        if (putResp.statusCode == 308) continue;   // more to come
        Result pr = FromHttp(pnet, putResp, what);
        if (!pr) return pr;
    }
    return Result::Ok();
}

Result GoogleDriveProvider::Upload(const Account&, const Credentials& credentials,
                                   const std::string& localPath, const std::string& remotePath) {
    const int64_t total = FileSize(localPath);
    if (total < 0) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
    const std::string p = NormalizePath(remotePath);
    const LocalisedText what = TrBoth("upload {0}", remotePath);
    std::string parentId;
    Result rp = ResolveId(credentials, Parent(p), parentId);
    if (!rp) return rp;
    std::string existing, mime;
    if (!FindChild(credentials, parentId, Leaf(p), existing, mime)) existing.clear();

    if (total > simpleUploadLimit_)
        return UploadResumable(credentials, localPath, total, Leaf(p), parentId, existing, what);

    UltraNetHttpRequest req;
    if (!existing.empty()) {
        // Same name already there: replace its content in place, read from
        // the file as it is sent.
        req.url = std::string(kUpload) + "/files/" + existing + Query({{"uploadType", "media"}});
        req.method = UltraNetHttpMethod::Custom;
        req.customMethod = "PATCH";
        req.headers.Set("Content-Type", "application/octet-stream");
        req.bodyFilePath = localPath;
    } else {
        // A multipart body frames the bytes between the metadata and the
        // closing boundary, so it is put together in memory - at most
        // simpleUploadLimit_ (5 MB); anything larger went resumable above.
        std::ifstream is(UltraCanvas::PathFromUtf8(localPath), std::ios::binary);
        if (!is) return Result::Error(ResultCode::IoError, TrBoth("cannot read {0}", localPath));
        std::string data((std::istreambuf_iterator<char>(is)), std::istreambuf_iterator<char>());
        JSONValue meta = JSONValue::MakeObject();
        meta.Set("name", Leaf(p));
        JSONValue parents = JSONValue::MakeArray();
        parents.Append(parentId);
        meta.Set("parents", parents);
        SetDriveDates(meta, localPath, true);
        const std::string boundary = "ultracloud_multipart_boundary";
        std::string body;
        body += "--" + boundary + "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n";
        body += ToJson(meta) + "\r\n";
        body += "--" + boundary + "\r\nContent-Type: application/octet-stream\r\n\r\n";
        body += data + "\r\n--" + boundary + "--\r\n";
        req.url = std::string(kUpload) + "/files" + Query({{"uploadType", "multipart"}});
        req.method = UltraNetHttpMethod::Post;
        req.headers.Set("Content-Type", "multipart/related; boundary=" + boundary);
        req.body = Bytes(body);
    }
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, what);
    // Replaced in place (uploadType=media carries no metadata): the file's
    // date follows in a metadata update. Best effort - the bytes are there.
    if (r && !existing.empty()) {
        JSONValue meta = JSONValue::MakeObject();
        SetDriveDates(meta, localPath, false);
        if (meta.GetSize() > 0) {
            UltraNetHttpRequest dated;
            dated.url = std::string(kApi) + "/files/" + existing;
            dated.method = UltraNetHttpMethod::Custom;
            dated.customMethod = "PATCH";
            dated.headers.Set("Content-Type", "application/json; charset=UTF-8");
            dated.body = Bytes(ToJson(meta));
            UltraNetResponse datedResp;
            Send(credentials, dated, datedResp);
        }
    }
    return r;
}

Result GoogleDriveProvider::Download(const Account&, const Credentials& credentials,
                                     const std::string& remotePath, const std::string& localPath) {
    std::string id;
    Result rid = ResolveId(credentials, remotePath, id);
    if (!rid) return rid;
    UltraNetHttpRequest req;
    req.url = std::string(kApi) + "/files/" + id + Query({{"alt", "media"}});
    // Written to disk as it arrives, not held in memory first.
    Result r = DownloadToFile(credentials, std::move(req), localPath, TrBoth("download {0}", remotePath));
    // The copy keeps the file's dates, asked of its metadata. Best effort:
    // a refusal here leaves the file downloaded, dated now.
    if (r) {
        JSONValue meta;
        if (GetJson(credentials, std::string(kApi) + "/files/" + id +
                                         Query({{"fields", "modifiedTime,createdTime"}}),
                    meta, "dates of " + remotePath))
            GiveFileDates(localPath, ParseRfc3339(meta["modifiedTime"].GetString()),
                          ParseRfc3339(meta["createdTime"].GetString()));
    }
    return r;
}

Result GoogleDriveProvider::CreateShareLink(const Account&, const Credentials& credentials,
                                            const std::string& remotePath,
                                            const ShareLinkOptions& options, ShareLink& out) {
    std::string id;
    Result rid = ResolveId(credentials, remotePath, id);
    if (!rid) return rid;

    JSONValue perm = JSONValue::MakeObject();
    perm.Set("role", options.readOnly ? "reader" : "writer");
    perm.Set("type", "anyone");
    UltraNetHttpRequest req;
    req.url = std::string(kApi) + "/files/" + id + "/permissions";
    req.method = UltraNetHttpMethod::Post;
    req.headers.Set("Content-Type", "application/json");
    req.body = Bytes(ToJson(perm));
    UltraNetResponse resp;
    UltraNetResult net = Send(credentials, req, resp);
    Result r = FromHttp(net, resp, TrBoth("share {0}", remotePath));
    if (!r) return r;
    const std::string permissionId = ParseJson(BodyText(resp))["id"].GetString();

    JSONValue file;
    Result rl = GetJson(credentials, std::string(kApi) + "/files/" + id + Query({{"fields", "webViewLink"}}),
                        file, TrBoth("share {0}", remotePath));
    if (!rl) return rl;
    const std::string url = file["webViewLink"].GetString();
    if (url.empty())
        return Result::Error(ResultCode::Server,
                             Failed(TrBoth("share {0}", remotePath), TrBoth("no link in the answer")));
    out = ShareLink{};
    out.url = url;
    out.id = permissionId;
    return Result::Ok();
}

} // namespace UltraCloud

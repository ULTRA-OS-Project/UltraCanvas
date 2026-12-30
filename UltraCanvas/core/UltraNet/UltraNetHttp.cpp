// core/UltraNet/UltraNetHttp.cpp
// Synchronous HTTP verbs + UltraNetHttpHeaders. Uses ultranet_internal helpers
// from UltraNetHttpEasy.h to keep option-setting logic in one place.
// Async lives in UltraNetHttpAsync.cpp.
// Version: 0.5.1 - not for a request that pins a key or reads the server's
//                  certificate (PoolFor): a TLS session resumed from the pool
//                  shows no certificate, so trust on first use could not learn it
// Version: 0.5.0 - every synchronous transfer attaches this thread's
//                  connection pool (ThreadHttpShare), so a run of calls reuses
//                  the connection instead of a handshake each
// Version: 0.4.0 - a body sent from a file as it goes (bodyFilePath)
// Version: 0.3.0 (Stage 2)
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraNet/UltraNetHttp.h"
#include "UltraNetHttpEasy.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <memory>
#include <utility>
#include "../../include/UltraCanvasPathUtf8.h"

namespace {
    bool IEquals(const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a[i])) !=
                std::tolower(static_cast<unsigned char>(b[i]))) return false;
        }
        return true;
    }
}

// ============================================================================
// UltraNetHttpHeaders — case-insensitive header bag
// ============================================================================
void UltraNetHttpHeaders::Add(const std::string& name, const std::string& value) {
    entries_.emplace_back(name, value);
}

void UltraNetHttpHeaders::Set(const std::string& name, const std::string& value) {
    Remove(name);
    entries_.emplace_back(name, value);
}

void UltraNetHttpHeaders::Remove(const std::string& name) {
    entries_.erase(
        std::remove_if(entries_.begin(), entries_.end(),
                       [&](const auto& kv) { return IEquals(kv.first, name); }),
        entries_.end());
}

std::string UltraNetHttpHeaders::Get(const std::string& name) const {
    for (const auto& kv : entries_) if (IEquals(kv.first, name)) return kv.second;
    return {};
}

std::vector<std::string>
UltraNetHttpHeaders::GetAll(const std::string& name) const {
    std::vector<std::string> out;
    for (const auto& kv : entries_) if (IEquals(kv.first, name)) out.push_back(kv.second);
    return out;
}

bool UltraNetHttpHeaders::Has(const std::string& name) const {
    for (const auto& kv : entries_) if (IEquals(kv.first, name)) return true;
    return false;
}

// ============================================================================
// Synchronous request — single source of truth for the sync path
// ============================================================================
namespace {

    // This thread's connection pool for a request - none for one that checks
    // the server's certificate itself (a pinned key, or the certificate read
    // back to trust it on first use): a connection or TLS session resumed
    // from the pool shows no certificate, so a key could not be learned, and
    // a pin is promised to be checked on every handshake. Such requests are
    // one-offs to a device, which the pool would not speed up anyway.
    CURLSH* PoolFor(const UltraNetHttpOptions& options) {
        if (!options.pinnedPublicKey.empty() || options.capturePeerCertificate) return nullptr;
        return ultranet_internal::ThreadHttpShare();
    }

    UltraNetResult PerformSync(const UltraNetHttpRequest& request,
                               UltraNetResponse& outResponse,
                               ultranet_internal::WriteSink& sink,
                               const std::vector<uint8_t>* readBody) {
        if (!UltraNet_IsInitialized()) {
            UltraNetResult r = UltraNet_Initialize();
            if (!r) return r;
        }
        if (request.url.empty()) {
            return UltraNetResult::Error(UltraNetResultCode::InvalidUrl,
                                         "URL is empty");
        }
        const UltraNetConfig cfg = UltraNet_GetConfig();

        std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy(
            curl_easy_init(), curl_easy_cleanup);
        if (!easy) {
            return UltraNetResult::Error(UltraNetResultCode::InsufficientMemory,
                                         "curl_easy_init() failed");
        }

        // This thread's connection pool, so a run of calls (a mailbox sync, a
        // cloud-drive listing) reuses one connection instead of a fresh TCP+TLS
        // handshake each. Null when libcurl cannot make one — then no reuse —
        // and for a request that checks the certificate itself (PoolFor).
        if (CURLSH* share = PoolFor(request.options))
            curl_easy_setopt(easy.get(), CURLOPT_SHARE, share);

        // The body goes to the file when the options name one, not to
        // response.body as well; the file is closed before this returns.
        const UltraNetResult opened =
            ultranet_internal::OpenOutputFile(request.options, sink);
        if (!opened) return opened;
        if (sink.ownsFile) sink.body = nullptr;

        curl_slist* slist = ultranet_internal::ConfigureEasyHandle(
            easy.get(), request, cfg, &sink, &outResponse);
        std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>
            slistGuard(slist, curl_slist_free_all);

        // The body: read from a file as it is sent when the request names
        // one, else the bytes it carries.
        ultranet_internal::BodyFileSource bodyFile;
        const UltraNetResult bodyOpened = ultranet_internal::OpenBodyFile(request, bodyFile);
        if (!bodyOpened) {
            sink.CloseFile();
            return bodyOpened;
        }
        if (bodyFile.file) {
            ultranet_internal::ApplyBodyFile(easy.get(), &bodyFile);
        } else if (readBody && !readBody->empty()) {
            curl_easy_setopt(easy.get(), CURLOPT_POSTFIELDSIZE_LARGE,
                             static_cast<curl_off_t>(readBody->size()));
            curl_easy_setopt(easy.get(), CURLOPT_POSTFIELDS, readBody->data());
        }

        CURLcode rc = curl_easy_perform(easy.get());
        sink.CloseFile();
        return ultranet_internal::FinalizeFromEasy(
            easy.get(), rc, request.url, outResponse, sink);
    }
}

UltraNetResult UltraNet_HttpRequest(const UltraNetHttpRequest& request,
                                    UltraNetResponse& outResponse) {
    outResponse = {};
    ultranet_internal::WriteSink sink;
    sink.body = &outResponse.body;
    return PerformSync(request, outResponse, sink, &request.body);
}

UltraNetResult UltraNet_HttpGet(const std::string& url,
                                UltraNetResponse& outResponse,
                                const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Get; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpPost(const std::string& url,
                                 const std::vector<uint8_t>& body,
                                 UltraNetResponse& outResponse,
                                 const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Post;
    req.body = body; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpPut(const std::string& url,
                                const std::vector<uint8_t>& body,
                                UltraNetResponse& outResponse,
                                const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Put;
    req.body = body; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpDelete(const std::string& url,
                                   UltraNetResponse& outResponse,
                                   const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Delete; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpHead(const std::string& url,
                                 UltraNetResponse& outResponse,
                                 const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Head; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpPatch(const std::string& url,
                                  const std::vector<uint8_t>& body,
                                  UltraNetResponse& outResponse,
                                  const UltraNetHttpOptions& options) {
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Patch;
    req.body = body; req.options = options;
    return UltraNet_HttpRequest(req, outResponse);
}

UltraNetResult UltraNet_HttpDownloadFile(const std::string& url,
                                         const std::string& localPath,
                                         const UltraNetHttpOptions& options) {
    if (localPath.empty()) {
        return UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                     "localPath is empty");
    }
    // A GET into the file: the output-file path of PerformSync, with its
    // download timeouts and the resume option, is the whole implementation.
    UltraNetHttpRequest req;
    req.url = url; req.method = UltraNetHttpMethod::Get; req.options = options;
    req.options.outputFilePath = localPath;

    UltraNetResponse resp;
    ultranet_internal::WriteSink sink;
    return PerformSync(req, resp, sink, nullptr);
}

namespace {
    std::size_t ReadFromFile(char* buffer, std::size_t size, std::size_t nmemb,
                             void* userdata) {
        std::FILE* fp = static_cast<std::FILE*>(userdata);
        return std::fread(buffer, 1, size * nmemb, fp);
    }
}

UltraNetResult UltraNet_HttpUploadFile(const std::string& url,
                                       const std::string& localPath,
                                       UltraNetResponse& outResponse,
                                       const UltraNetHttpOptions& options) {
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    outResponse = {};

    std::FILE* fp = UltraCanvas::OpenFileUtf8(localPath, "rb");
    if (!fp) {
        return UltraNetResult::Error(UltraNetResultCode::NotFound,
                                     "cannot open local file for read");
    }
    std::fseek(fp, 0, SEEK_END);
    const curl_off_t size = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);

    UltraNetHttpRequest req;
    req.url     = url;
    req.method  = UltraNetHttpMethod::Put;
    req.options = options;
    req.bodyFilePath = localPath;   // it has a body, read below

    const UltraNetConfig cfg = UltraNet_GetConfig();
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy(
        curl_easy_init(), curl_easy_cleanup);
    if (!easy) {
        std::fclose(fp);
        return UltraNetResult::Error(UltraNetResultCode::InsufficientMemory,
                                     "curl_easy_init() failed");
    }
    if (CURLSH* share = PoolFor(options))
        curl_easy_setopt(easy.get(), CURLOPT_SHARE, share);

    ultranet_internal::WriteSink sink;
    sink.body = &outResponse.body;
    curl_slist* slist = ultranet_internal::ConfigureEasyHandle(
        easy.get(), req, cfg, &sink, &outResponse);
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>
        slistGuard(slist, curl_slist_free_all);

    // Upload streams from disk via libcurl's read callback — constant memory
    // regardless of file size.
    curl_easy_setopt(easy.get(), CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(easy.get(), CURLOPT_READFUNCTION, &ReadFromFile);
    curl_easy_setopt(easy.get(), CURLOPT_READDATA, fp);
    curl_easy_setopt(easy.get(), CURLOPT_INFILESIZE_LARGE,
                     static_cast<curl_off_t>(size > 0 ? size : 0));

    CURLcode rc = curl_easy_perform(easy.get());
    std::fclose(fp);
    return ultranet_internal::FinalizeFromEasy(
        easy.get(), rc, url, outResponse, sink);
}

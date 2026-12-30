// core/UltraNet/UltraNetHttpEasy.h
// Private helpers shared by UltraNetHttp.cpp (sync) and
// UltraNetHttpAsync.cpp (async). Not part of the public include surface.
// Version: 0.6.0 - ApplyCaTrust (the WebSocket's trust too); WriteSink::curlError
// Version: 0.5.0 - ThreadHttpShare / CloseKeptHttpPools: a per-thread HTTP
//                  connection pool for the synchronous verbs
// Version: 0.4.0 - BodyFileSource: a request body read from a file
// Version: 0.3.0 (Stage 2)
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"

#include <curl/curl.h>

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ultranet_internal {

    // Body sink for libcurl WRITEFUNCTION. Either accumulates bytes into a
    // std::vector, streams to a FILE*, or fires a per-chunk callback for
    // streaming use cases (SSE, chunked LLM tokens). When onChunk is set,
    // the body / file accumulators are bypassed. maxBytes==0 means unlimited.
    //
    // The struct also carries the per-request progress callbacks. They live
    // here (rather than in a separate struct) so a single XFERINFODATA
    // pointer can carry everything libcurl needs from us.
    //
    // It is also the HEADERDATA: the header callback fills `response` and
    // fires `onHeaders` once the final response's header block is complete,
    // and it knows the resume offset so a resumed download that the server
    // answers with 200 (the whole body) starts its file over.
    struct WriteSink {
        std::vector<uint8_t>* body = nullptr;
        std::FILE* file = nullptr;
        // Set when the sink opened the file itself (OpenOutputFile): the
        // path, to start the file over, and the duty to close it.
        std::string outputPath;
        bool ownsFile = false;
        std::function<void(const std::vector<uint8_t>&)> onChunk;
        std::function<void(int64_t, int64_t)> perRequestDownload;
        std::function<void(int64_t, int64_t)> perRequestUpload;
        std::function<bool(const UltraNetResponse&)> onHeaders;
        UltraNetResponse* response = nullptr;
        int64_t maxBytes = 0;
        int64_t received = 0;
        // Bytes the caller already holds (a partial file, resumeFromOffset):
        // the Range start, and added to every progress figure.
        int64_t resumeOffset = 0;
        bool followRedirects = false;
        bool httpsOnlyRedirects = false;
        int  stallTimeoutMs = 0;        // as applied to the handle
        bool exceededLimit = false;
        bool headersAborted = false;    // onHeaders returned false
        bool headersReported = false;
        bool writeFailed = false;       // a short fwrite: disk full, say
        // CURLOPT_ERRORBUFFER: curl's specific reason for a failure, which
        // FinalizeFromEasy reports instead of the bare error class.
        char curlError[CURL_ERROR_SIZE] = {};

        // Closes the file when the sink owns it. Safe to call twice.
        void CloseFile();
        // Truncates the owned file and forgets the resume offset: the server
        // ignored the range and is sending the whole body.
        bool RestartFile();
    };

    // A request body read from a file as libcurl sends it
    // (UltraNetHttpRequest::bodyFilePath): the open file and the range of it
    // that is the body. Owns the file.
    struct BodyFileSource {
        std::FILE* file = nullptr;
        int64_t start = 0;      // where the range begins in the file
        int64_t length = 0;     // how long it is
        int64_t sent = 0;       // how much of it libcurl has read so far
        BodyFileSource() = default;
        BodyFileSource(const BodyFileSource&) = delete;
        BodyFileSource& operator=(const BodyFileSource&) = delete;
        ~BodyFileSource() { Close(); }
        void Close();
    };

    // Opens request.bodyFilePath into `source` and settles the range: Ok and
    // nothing done when the request names no file; an error when the file
    // cannot be opened or is shorter than the range asks for.
    UltraNetResult OpenBodyFile(const UltraNetHttpRequest& request,
                                BodyFileSource& source);
    // Points `easy` at `source` for its request body: the read callback, a
    // seek callback (libcurl rewinds for a redirect or an authentication
    // retry) and the body's size, so it is sent with a Content-Length.
    void ApplyBodyFile(CURL* easy, BodyFileSource* source);

    // Opens options.outputFilePath into the sink when it is set: truncated,
    // or appended with resumeOutputFile, in which case the file's size
    // becomes sink.resumeOffset. Does nothing when the option is empty.
    UltraNetResult OpenOutputFile(const UltraNetHttpOptions& options,
                                  WriteSink& sink);

    // libcurl callbacks. Public so other TUs can wire them on custom easy
    // handles, though ConfigureEasyHandle does this automatically. Both
    // take the WriteSink as userdata.
    std::size_t WriteCallback(char* data, std::size_t size,
                              std::size_t nmemb, void* userdata);
    std::size_t HeaderCallback(char* data, std::size_t size,
                               std::size_t nmemb, void* userdata);

    // Maps a libcurl error code (plus the HTTP status, if any) to an
    // UltraNetResultCode. Used by both sync and async finalisation.
    UltraNetResultCode MapCurlError(CURLcode rc, long httpStatus);

    // The trust anchors for `easy`: `caBundlePath` when given (UltraNetConfig::
    // caBundlePath), else what this system has (a CA file or directory, the
    // Android system store in memory, nothing on iOS / Schannel), plus the
    // Windows store and best-effort revocation (UltraNetCurlTls.h). Every
    // libcurl handle UltraNet opens for HTTP or a WebSocket goes through it.
    void ApplyCaTrust(CURL* easy, const std::string& caBundlePath);

    // Configures every option on `easy` from the request + global config
    // (method, headers, body, timeouts, TLS, proxy, auth, sink, callbacks).
    // Returns the curl_slist of HTTP headers; the caller owns it and must
    // free with curl_slist_free_all. The request body is NOT attached here
    // (callers do that with POSTFIELDS for sync; async stores a copy), but
    // `request` has to name it: one with neither body nor bodyFilePath goes
    // out as empty, a PUT, POST or PATCH with "Content-Length: 0".
    curl_slist* ConfigureEasyHandle(CURL* easy,
                                    const UltraNetHttpRequest& request,
                                    const UltraNetConfig& config,
                                    WriteSink* sink,
                                    UltraNetResponse* responseForHeaders);

    // Populates `response` from completed easy handle and builds an
    // UltraNetResult from (rc, status). Does NOT free the easy handle.
    UltraNetResult FinalizeFromEasy(CURL* easy,
                                    CURLcode rc,
                                    const std::string& url,
                                    UltraNetResponse& response,
                                    const WriteSink& sink);

    // Reads transfer stats (bytes / duration / speed / redirects) from
    // a libcurl easy handle. Safe to call mid-transfer.
    UltraNetTransferStats ReadTransferStats(CURL* easy);

    // This thread's HTTP connection pool, as a libcurl share object to attach
    // with CURLOPT_SHARE (null when libcurl cannot make one — reuse is lost,
    // nothing else). The synchronous verbs make a fresh easy handle per call
    // and free it, taking its pooled connection with it; a share holds the
    // connection cache (plus DNS and TLS-session cache) so the next call on the
    // same thread reuses the connection instead of a full TCP+TLS handshake.
    // One per thread because libcurl does not support one connection pool
    // across threads running transfers at once — and a worker making call after
    // call (a mailbox sync, a cloud-drive listing) is exactly the case worth
    // speeding up. See the FTP plug-in's KeptPools for the same pattern.
    CURLSH* ThreadHttpShare();

    // Closes every thread's HTTP pool. Called by UltraNet_Shutdown before
    // curl_global_cleanup so no kept connection outlives libcurl.
    void CloseKeptHttpPools();

} // namespace ultranet_internal

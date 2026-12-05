// Apps/FontFinder/core/MirrorClient.cpp
// See MirrorClient.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "MirrorClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"

#include <atomic>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace FontFinder {

using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

const char* const kCatalogFile = "catalog.json";
const char* const kSignatureFile = "catalog.json.sig";
const char* const kStateFile = "state.json";
const char* const kAssetFolder = "mirror";

bool ReadWhole(const fs::path& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) return false;
    out = buffer.str();
    return true;
}

// Written beside the file and renamed over it, so a reader sees the old
// bytes or the new ones, never half of them.
bool WriteWhole(const fs::path& path, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    fs::path temp = path;
    temp += ".part";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out) return false;
    }
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

std::string NowIso() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buffer;
}

// A name no other download running at the same moment has.
std::string UniqueSuffix() {
    static std::atomic<uint64_t> counter{0};
    const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    return "." + std::to_string(static_cast<uint64_t>(ticks)) + "-" + std::to_string(++counter) + ".part";
}

std::string HttpProblem(const FetchResult& result) {
    if (!result.error.empty()) return result.error;
    return "HTTP " + std::to_string(result.status);
}

} // namespace

Fetcher HttpFetcher() {
    return [](const FetchRequest& request) {
        FetchResult out;
        if (!UltraNet_IsInitialized()) UltraNet_Initialize();
        UltraNetHttpOptions options;
        options.httpsOnlyRedirects = true;
        if (!request.etag.empty()) options.headers.Set("If-None-Match", request.etag);
        if (!request.outputFile.empty()) {
            options.outputFilePath = request.outputFile;
            options.stallTimeoutMs = 30000;
        } else {
            options.maxReceiveSize = int64_t(64) << 20;   // a catalogue is a few MB; 64 MB is a fault
        }
        UltraNetResponse response;
        const UltraNetResult r = UltraNet_HttpGet(request.url, response, options);
        out.status = response.statusCode;
        out.etag = response.headers.Get("ETag");
        if (!r && r.code != UltraNetResultCode::HttpError) {
            out.error = r.message.empty() ? std::string("no answer") : r.message;
            return out;
        }
        if (!response.IsComplete()) {
            out.error = response.transferError;
            return out;
        }
        if (request.outputFile.empty()) out.body = response.GetBodyAsString();
        return out;
    };
}

MirrorClient::MirrorClient(MirrorConfig config, Fetcher fetcher)
    : config_(std::move(config)), fetcher_(std::move(fetcher)) {}

bool MirrorClient::IsLocalSource(const std::string& source) {
    if (source.rfind("file://", 0) == 0) return true;
    return source.find("://") == std::string::npos && !source.empty();
}

std::string MirrorClient::LocalFolderOf(const std::string& source) {
    if (source.rfind("file://", 0) != 0) return source;
    std::string path = source.substr(7);
    // file:///C:/fonts on Windows: the drive after the slash.
    if (path.size() >= 3 && path[0] == '/' && path[2] == ':') path.erase(0, 1);
    return path;
}

std::string MirrorClient::SourceUrl(const std::string& source, const std::string& path) const {
    std::string base = source;
    while (!base.empty() && base.back() == '/') base.pop_back();
    return base + "/" + path;
}

std::string MirrorClient::Source() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return source_;
}

std::string MirrorClient::FetchedAt() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return fetchedAt_;
}

void MirrorClient::SetSource(const std::string& source, const std::string& fetchedAt) {
    std::lock_guard<std::mutex> lock(mutex_);
    source_ = source;
    fetchedAt_ = fetchedAt;
}

bool MirrorClient::ReadFromSource(const std::string& source, const std::string& path, const std::string& etag,
                                  FetchResult& result) const {
    result = FetchResult{};
    if (IsLocalSource(source)) {
        if (ReadWhole(PathFromUtf8(LocalFolderOf(source)) / PathFromUtf8(path), result.body)) {
            result.status = 200;
            return true;
        }
        result.error = TrF("{0} could not be read.", path);
        return false;
    }
    FetchRequest request;
    request.url = SourceUrl(source, path);
    request.etag = etag;
    result = fetcher_(request);
    return result.error.empty() && (result.status == 200 || result.status == 304);
}

bool MirrorClient::LoadCached(FontCatalog& out, std::string& error) {
    error.clear();
    const fs::path dir = PathFromUtf8(config_.cacheDir);
    std::string catalog, signature, state;
    if (config_.cacheDir.empty() || !ReadWhole(dir / kCatalogFile, catalog) ||
        !ReadWhole(dir / kSignatureFile, signature)) {
        error = Tr("No font list has been loaded yet.");
        return false;
    }
    // Checked again: the cache is a folder any program of the user's can write to.
    if (!VerifyCatalogSignature(catalog, signature, config_.keys, error)) return false;
    if (!ParseFontCatalog(catalog, out, error)) return false;
    std::string source, fetchedAt;
    if (ReadWhole(dir / kStateFile, state)) {
        const UltraCanvas::JSONValue v = UltraCanvas::JSON::Parse(state);
        source = v.Get("source").GetString();
        fetchedAt = v.Get("fetchedAt").GetString();
    }
    SetSource(source, fetchedAt);
    return true;
}

bool MirrorClient::Refresh(FontCatalog& out, std::string& error, bool* changed) {
    error.clear();
    if (changed) *changed = true;
    if (config_.sources.empty()) {
        error = Tr("No font server is set up in this FontFinder.");
        return false;
    }
    const fs::path dir = PathFromUtf8(config_.cacheDir);

    // What the cache holds, for If-None-Match against the source it came from.
    std::string cachedSource, cachedEtag, cachedCatalog, cachedSignature;
    {
        std::string state;
        if (!config_.cacheDir.empty() && ReadWhole(dir / kStateFile, state) &&
            ReadWhole(dir / kCatalogFile, cachedCatalog) && ReadWhole(dir / kSignatureFile, cachedSignature)) {
            const UltraCanvas::JSONValue v = UltraCanvas::JSON::Parse(state);
            cachedSource = v.Get("source").GetString();
            cachedEtag = v.Get("etag").GetString();
        }
    }

    std::string lastError;
    for (const std::string& source : config_.sources) {
        const bool local = IsLocalSource(source);
        const std::string etag = (!local && source == cachedSource) ? cachedEtag : std::string();
        FetchResult catalog;
        if (!ReadFromSource(source, kCatalogFile, etag, catalog)) {
            lastError = TrF("The font server {0} could not be reached: {1}", source, HttpProblem(catalog));
            continue;
        }
        std::string catalogBytes, signatureBytes, newEtag = catalog.etag;
        bool notModified = false;
        if (catalog.status == 304) {
            notModified = true;
            catalogBytes = cachedCatalog;
            signatureBytes = cachedSignature;
            if (newEtag.empty()) newEtag = cachedEtag;
        } else {
            catalogBytes = std::move(catalog.body);
            FetchResult signature;
            if (!ReadFromSource(source, kSignatureFile, std::string(), signature)) {
                lastError = TrF("The font server {0} could not be reached: {1}", source, HttpProblem(signature));
                continue;
            }
            signatureBytes = std::move(signature.body);
        }
        std::string problem;
        FontCatalog parsed;
        if (!VerifyCatalogSignature(catalogBytes, signatureBytes, config_.keys, problem) ||
            !ParseFontCatalog(catalogBytes, parsed, problem)) {
            lastError = problem;
            continue;
        }
        const std::string fetchedAt = NowIso();
        if (!config_.cacheDir.empty()) {
            // The signature before the catalogue, as the mirror writes them:
            // a reader that sees the new signature and the old catalogue
            // refuses both and fetches again.
            if (!notModified) {
                WriteWhole(dir / kSignatureFile, signatureBytes);
                WriteWhole(dir / kCatalogFile, catalogBytes);
            }
            UltraCanvas::JSONValue state = UltraCanvas::JSONValue::MakeObject();
            state.Set("source", source);
            state.Set("etag", local ? std::string() : newEtag);
            state.Set("fetchedAt", fetchedAt);
            WriteWhole(dir / kStateFile, UltraCanvas::JSON::Serialize(state));
        }
        SetSource(source, fetchedAt);
        if (changed) *changed = !notModified;
        out = std::move(parsed);
        return true;
    }
    error = lastError;
    return false;
}

std::string MirrorClient::CachedAssetPath(const std::string& mirrorPath) const {
    if (config_.cacheDir.empty()) return {};
    const fs::path path = PathFromUtf8(config_.cacheDir) / kAssetFolder / PathFromUtf8(mirrorPath);
    std::error_code ec;
    return fs::is_regular_file(path, ec) ? PathToUtf8(path) : std::string();
}

bool MirrorClient::FetchAsset(const std::string& mirrorPath, const std::string& sha256, std::string& localPath,
                              std::string& error) const {
    error.clear();
    localPath.clear();
    if (!IsMirrorPathOf(mirrorPath, sha256)) {
        error = TrF("{0} is not a file of the font server.", mirrorPath);
        return false;
    }
    if (config_.cacheDir.empty()) {
        error = Tr("FontFinder has no folder to keep downloads in.");
        return false;
    }
    const fs::path target = PathFromUtf8(config_.cacheDir) / kAssetFolder / PathFromUtf8(mirrorPath);
    std::error_code ec;
    if (fs::is_regular_file(target, ec)) {
        if (HashMatches(Sha256HexOfFile(PathToUtf8(target)), sha256)) {
            localPath = PathToUtf8(target);
            return true;
        }
        fs::remove(target, ec);   // damaged in the cache: fetched again
    }
    const std::string source = Source();
    if (source.empty()) {
        error = Tr("No font list has been loaded yet.");
        return false;
    }
    fs::create_directories(target.parent_path(), ec);
    fs::path temp = target;
    temp += UniqueSuffix();
    if (IsLocalSource(source)) {
        fs::copy_file(PathFromUtf8(LocalFolderOf(source)) / PathFromUtf8(mirrorPath), temp,
                      fs::copy_options::overwrite_existing, ec);
        if (ec) {
            fs::remove(temp, ec);
            error = TrF("{0} could not be read.", mirrorPath);
            return false;
        }
    } else {
        FetchRequest request;
        request.url = SourceUrl(source, mirrorPath);
        request.outputFile = PathToUtf8(temp);
        const FetchResult result = fetcher_(request);
        if (!result.error.empty() || result.status != 200) {
            fs::remove(temp, ec);
            error = TrF("{0} could not be downloaded: {1}", mirrorPath, HttpProblem(result));
            return false;
        }
    }
    if (!HashMatches(Sha256HexOfFile(PathToUtf8(temp)), sha256)) {
        fs::remove(temp, ec);
        error = TrF("{0} arrived damaged or changed, so it was not used.", mirrorPath);
        return false;
    }
    fs::rename(temp, target, ec);
    if (ec) {
        // Another download of the same file got there first: it is the same bytes.
        std::error_code ignored;
        fs::remove(temp, ignored);
        if (!fs::is_regular_file(target, ignored)) {
            error = TrF("{0} could not be saved.", mirrorPath);
            return false;
        }
    }
    localPath = PathToUtf8(target);
    return true;
}

} // namespace FontFinder

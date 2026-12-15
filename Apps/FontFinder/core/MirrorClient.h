// Apps/FontFinder/core/MirrorClient.h
// The font mirror, as FontFinder reaches it (Server/FontMirror/README.md):
// the signed catalogue, and the files it names - previews, licence texts and
// the fonts themselves - each stored under its SHA-256.
//
// A source is a mirror's base address (https://.../v1) or a folder holding
// a mirror (a path, or a file:// URL): the builder's output can be tried
// without a server. Refresh() asks the sources in turn and takes the first
// whose catalogue checks against a trusted key; the catalogue, its signature
// and the source it came from are kept in the cache folder, so the next
// start shows the fonts at once and works offline (LoadCached checks the
// cached copy's signature again). A catalogue that has not changed is not
// sent again (If-None-Match).
//
// FetchAsset() gives a local copy of one of the mirror's files: from the
// cache when it is there and still hashes to its name, else downloaded from
// the source the catalogue came from, checked against the SHA-256 the
// catalogue gives, and only then put in the cache. A file that does not
// match is thrown away, never installed or shown.
//
// FetchAsset may run on several worker threads at once; Refresh and
// LoadCached belong to one thread (the UI's) and run while no FetchAsset is.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontCatalog.h"
#include "FontVerify.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace FontFinder {

struct FetchRequest {
    std::string url;
    std::string etag;         // If-None-Match, when not empty
    std::string outputFile;   // write the body to this file (UTF-8 path) rather than into `body`
};

struct FetchResult {
    int status = 0;           // the HTTP status; 0 when no answer came
    std::string body;
    std::string etag;
    std::string error;        // why the transfer failed; empty when it finished
};

// How a URL is fetched. The default is UltraNet; the tests hand their own.
using Fetcher = std::function<FetchResult(const FetchRequest&)>;
Fetcher HttpFetcher();

struct MirrorConfig {
    std::vector<std::string> sources;   // tried in order
    PublicKeys keys;                    // a catalogue must be signed by one of these
    std::string cacheDir;               // UTF-8; created on demand
};

class MirrorClient {
public:
    explicit MirrorClient(MirrorConfig config, Fetcher fetcher = HttpFetcher());

    // The catalogue kept from the last Refresh, its signature checked again.
    // false when there is none, or it no longer checks.
    bool LoadCached(FontCatalog& out, std::string& error);

    // The catalogue from the first source that gives a good one, kept in the
    // cache. `changed` is false when the server said it had not changed.
    // false, with the last source's problem in `error`, when none did.
    bool Refresh(FontCatalog& out, std::string& error, bool* changed = nullptr);

    // A local copy of the mirror file at `mirrorPath`, which hashes to
    // `sha256` (see the top of this file). `localPath` is UTF-8.
    bool FetchAsset(const std::string& mirrorPath, const std::string& sha256, std::string& localPath,
                    std::string& error) const;
    // The cached copy's path when it is there (not checked); "" otherwise.
    std::string CachedAssetPath(const std::string& mirrorPath) const;

    // The source the catalogue came from; "" before one was loaded.
    std::string Source() const;
    // When the cached catalogue was fetched (ISO 8601, UTC); "" when never.
    std::string FetchedAt() const;
    const MirrorConfig& Config() const { return config_; }

    // A source that is a folder on this computer, and that folder.
    static bool IsLocalSource(const std::string& source);
    static std::string LocalFolderOf(const std::string& source);

private:
    std::string SourceUrl(const std::string& source, const std::string& path) const;
    bool ReadFromSource(const std::string& source, const std::string& path, const std::string& etag,
                        FetchResult& result) const;
    void SetSource(const std::string& source, const std::string& fetchedAt);

    MirrorConfig config_;
    Fetcher fetcher_;
    mutable std::mutex mutex_;
    std::string source_;
    std::string fetchedAt_;
};

} // namespace FontFinder

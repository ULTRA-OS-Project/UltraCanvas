// Apps/UltraPress/engine/UltraPressDeploy.cpp
// See UltraPressDeploy.h.
// Version: 0.8.3 - the summary and the errors of an upload through Tr
// Version: 0.8.2 - relative paths through SitePathText
// Version: 0.5.1 - prune
// Version: 0.5.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressDeploy.h"
#include "UltraPressModel.h"      // SitePathText

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace UltraPress {

const char* const kDeployManifestName = ".ultrapress-deploy.json";

std::string DeployResult::Summary() const {
    std::string summary = TrF("{0} uploaded, {1} unchanged, {2} failed", uploaded.size(), unchanged.size(), failed.size());
    if (!notTried.empty()) summary += ", " + TrF("{0} not tried", notTried.size());
    if (!removed.empty() || !notRemoved.empty()) summary += ", " + TrF("{0} removed", removed.size());
    if (!notRemoved.empty()) summary += ", " + TrF("{0} not removed", notRemoved.size());
    return summary;
}

std::string Fingerprint(const std::string& path) {
    std::ifstream in(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!in) return "";
    uint64_t hash = 1469598103934665603ULL;      // FNV-1a 64: offset basis
    uint64_t size = 0;
    char buffer[65536];
    while (in.read(buffer, sizeof buffer) || in.gcount() > 0) {
        const std::streamsize got = in.gcount();
        for (std::streamsize i = 0; i < got; ++i) {
            hash ^= static_cast<unsigned char>(buffer[i]);
            hash *= 1099511628211ULL;             // FNV prime
        }
        size += static_cast<uint64_t>(got);
    }
    char out[48];
    std::snprintf(out, sizeof out, "%llu-%016llx", static_cast<unsigned long long>(size),
                  static_cast<unsigned long long>(hash));
    return out;
}

std::string JoinRemote(const std::string& root, const std::string& relative) {
    std::string base = root.empty() ? "/" : root;
    if (base.front() != '/') base.insert(base.begin(), '/');
    while (base.size() > 1 && base.back() == '/') base.pop_back();
    if (relative.empty()) return base;
    return base == "/" ? "/" + relative : base + "/" + relative;
}

namespace {

// The manifest: {"targets": {"<hostKey>": {"<relative>": "<fingerprint>"}}}.
using Fingerprints = std::map<std::string, std::string>;

Fingerprints ReadManifest(const fs::path& file, const std::string& hostKey) {
    Fingerprints known;
    std::error_code ec;
    if (!fs::exists(file, ec)) return known;
    UltraCanvas::JSONParseResult parsed;
    const JSONValue json = UltraCanvas::JSON::ParseFile(UltraCanvas::PathToUtf8(file), &parsed);
    if (!parsed.success) return known;
    for (const JSONValue::Member& member : json["targets"][hostKey].GetMembers()) {
        known[member.first] = member.second.GetString();
    }
    return known;
}

bool WriteManifest(const fs::path& file, const std::string& hostKey, const Fingerprints& current) {
    JSONValue json;
    std::error_code ec;
    if (fs::exists(file, ec)) {
        UltraCanvas::JSONParseResult parsed;
        json = UltraCanvas::JSON::ParseFile(UltraCanvas::PathToUtf8(file), &parsed);
        if (!parsed.success || !json.IsObject()) json = JSONValue();
    }
    JSONValue targets = json["targets"].IsObject() ? json["targets"] : JSONValue::MakeObject();
    JSONValue files = JSONValue::MakeObject();
    for (const auto& [relative, fingerprint] : current) files.Set(relative, fingerprint);
    targets.Set(hostKey, files);
    json = JSONValue::MakeObject();
    json.Set("generator", "UltraPress");
    json.Set("targets", targets);
    UltraCanvas::JSONSerializeOptions pretty;
    pretty.pretty = true;
    pretty.indentWidth = 2;
    return UltraCanvas::JSON::SerializeToFile(UltraCanvas::PathToUtf8(file), json, pretty);
}

// The relative path with '/' between the parts, whatever the platform uses
// (SitePathText: a '\' in a name stays one off Windows, so the file opened
// for the upload is the file listed).
std::string RelativeOf(const fs::path& root, const fs::path& file) {
    return SitePathText(UltraCanvas::PathToUtf8(file.lexically_relative(root)));
}

} // namespace

DeployResult DeployFolder(const std::string& outputDirectory, const Uploader& uploader,
                          const std::string& hostKey, const DeployOptions& options) {
    DeployResult result;
    const fs::path root = UltraCanvas::PathFromUtf8(outputDirectory);
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        result.errors.push_back(TrF("{0}: not a folder", outputDirectory));
        return result;
    }
    if (!uploader.upload) {
        result.errors.push_back(Tr("no uploader"));
        return result;
    }
    const fs::path manifestFile = root / kDeployManifestName;
    const Fingerprints known = options.force ? Fingerprints() : ReadManifest(manifestFile, hostKey);

    // Every file, in path order, with its fingerprint.
    std::vector<std::pair<std::string, std::string>> files;    // relative, fingerprint
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(root, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().filename() == kDeployManifestName) continue;
        const std::string relative = RelativeOf(root, entry.path());
        files.emplace_back(relative, Fingerprint(UltraCanvas::PathToUtf8(entry.path())));
    }
    std::sort(files.begin(), files.end());

    Fingerprints current;
    // The folders asked for, by remote path: the root's own levels first
    // (a WebDAV PUT into a collection that is not there is a 409), then
    // each folder under it, outermost first, each once.
    std::set<std::string> made;
    auto ensureFolder = [&](const std::string& remoteFolder) {
        if (!uploader.makeDirectory) return;
        std::string path;
        size_t from = 1;
        for (size_t slash = remoteFolder.find('/', from); ; slash = remoteFolder.find('/', from)) {
            path = remoteFolder.substr(0, slash);
            from = slash + 1;
            if (path.size() > 1 && made.insert(path).second) {
                std::string error;
                if (uploader.makeDirectory(path, error)) ++result.directoriesCreated;
            }
            if (slash == std::string::npos) break;
        }
    };
    size_t index = 0;
    const size_t total = files.size();
    int failuresInARow = 0;
    for (const auto& [relative, fingerprint] : files) {
        ++index;
        auto it = known.find(relative);
        if (it != known.end() && !fingerprint.empty() && it->second == fingerprint) {
            result.unchanged.push_back(relative);
            current[relative] = fingerprint;
            continue;
        }
        if (options.stopAfterFailures > 0 && failuresInARow >= options.stopAfterFailures) {
            result.notTried.push_back(relative);
            continue;
        }
        if (options.onProgress) options.onProgress(relative, index, total);
        const size_t lastSlash = relative.rfind('/');
        ensureFolder(JoinRemote(options.remoteRoot, lastSlash == std::string::npos ? std::string() : relative.substr(0, lastSlash)));
        std::string error;
        const std::string local = UltraCanvas::PathToUtf8(root / UltraCanvas::PathFromUtf8(relative));
        if (uploader.upload(local, JoinRemote(options.remoteRoot, relative), error)) {
            result.uploaded.push_back(relative);
            current[relative] = fingerprint;
            failuresInARow = 0;
        } else {
            result.failed.push_back(relative);
            result.errors.push_back(relative + ": " + (error.empty() ? Tr("upload failed") : error));
            ++failuresInARow;
        }
    }
    if (!result.notTried.empty()) {
        result.errors.push_back(UltraCanvas::LocalisationDetail::Substitute(
            TrN("stopped after {0} failures in a row; {n} file left for the next publish",
                "stopped after {0} failures in a row; {n} files left for the next publish",
                static_cast<long long>(result.notTried.size())),
            {std::to_string(options.stopAfterFailures)}));
    }
    // What the host still has from an earlier upload and the output no
    // longer writes: pruned, or remembered until it is.
    std::set<std::string> present;
    for (const auto& [relative, fingerprint] : files) present.insert(relative);
    std::vector<std::string> stale;
    for (const auto& [relative, fingerprint] : known) {
        if (!present.count(relative)) stale.push_back(relative);
    }
    for (const std::string& relative : result.notTried) {
        if (known.count(relative)) current[relative] = known.at(relative);
    }
    if (options.prune && uploader.remove) {
        std::set<std::string> emptied;    // folders a removed file lived in
        for (const std::string& relative : stale) {
            std::string error;
            if (uploader.remove(JoinRemote(options.remoteRoot, relative), false, error)) {
                result.removed.push_back(relative);
                for (size_t slash = relative.rfind('/'); slash != std::string::npos; slash = relative.rfind('/', slash - 1)) {
                    emptied.insert(relative.substr(0, slash));
                    if (slash == 0) break;
                }
            } else {
                result.notRemoved.push_back(relative);
                result.errors.push_back(TrF("{0}: not removed: {1}", relative, error.empty() ? Tr("the host refused") : error));
                current[relative] = known.at(relative);
            }
        }
        // A folder is removed when no file of the output lives in it any
        // more, innermost first; one the host will not remove (not empty
        // after all, or a provider without the verb) is left without a word.
        std::vector<std::string> folders(emptied.begin(), emptied.end());
        std::sort(folders.begin(), folders.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
        for (const std::string& folder : folders) {
            bool inUse = false;
            for (const std::string& relative : present) {
                if (relative.compare(0, folder.size() + 1, folder + "/") == 0) { inUse = true; break; }
            }
            if (inUse) continue;
            std::string error;
            uploader.remove(JoinRemote(options.remoteRoot, folder), true, error);
        }
    } else {
        for (const std::string& relative : stale) current[relative] = known.at(relative);
        if (options.prune && !stale.empty()) {
            result.notRemoved = stale;
            result.errors.push_back(TrN("this host cannot delete: {n} file the site no longer has is still on it",
                                        "this host cannot delete: {n} files the site no longer has are still on it",
                                        static_cast<long long>(stale.size())));
        }
    }
    if (!WriteManifest(manifestFile, hostKey, current)) {
        result.errors.push_back(TrF("cannot write {0} - the next publish uploads everything again",
                                    UltraCanvas::PathToUtf8(manifestFile)));
    }
    result.ok = result.failed.empty() && result.notTried.empty() && result.notRemoved.empty();
    return result;
}

} // namespace UltraPress

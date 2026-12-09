// Apps/FontFinder/core/FontInstaller.cpp
// See FontInstaller.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontInstaller.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUserFonts.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace FontFinder {

using UltraCanvas::JSONValue;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

const char* const kManifestFile = "installed.json";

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

std::string FileNameOf(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).filename());
}

} // namespace

InstallManifest::InstallManifest(std::string folder) : folder_(std::move(folder)) {
    if (folder_.empty()) folder_ = DefaultFolder();
}

std::string InstallManifest::DefaultFolder() {
    const fs::path folder = UltraCanvas::UltraCanvasDataFolder("FontFinder");
    return folder.empty() ? std::string() : PathToUtf8(folder);
}

bool InstallManifest::Load(std::string& error) {
    error.clear();
    families_.clear();
    if (folder_.empty()) return true;
    const fs::path file = PathFromUtf8(folder_) / kManifestFile;
    std::error_code ec;
    if (!fs::exists(file, ec)) return true;
    UltraCanvas::JSONParseResult parse;
    const JSONValue root = UltraCanvas::JSON::ParseFile(PathToUtf8(file), &parse);
    if (!parse.success || !root.IsObject()) {
        error = Tr("The list of fonts FontFinder installed could not be read.");
        return false;
    }
    for (const JSONValue& f : root.Get("families").GetElements()) {
        InstalledFamilyRecord record;
        record.id = f.Get("id").GetString();
        record.name = f.Get("name").GetString();
        record.installedAt = f.Get("installedAt").GetString();
        for (const JSONValue& x : f.Get("files").GetElements()) {
            InstalledFontFile file;
            file.name = x.Get("name").GetString();
            file.path = x.Get("path").GetString();
            file.sha256 = x.Get("sha256").GetString();
            if (!file.path.empty()) record.files.push_back(file);
        }
        if (!record.id.empty() && !record.files.empty()) families_.push_back(std::move(record));
    }
    return true;
}

bool InstallManifest::Save(std::string& error) const {
    error.clear();
    if (folder_.empty()) {
        error = Tr("FontFinder has no folder to keep its settings in.");
        return false;
    }
    JSONValue root = JSONValue::MakeObject();
    root.Set("format", "fontfinder-installed");
    root.Set("version", 1);
    JSONValue families = JSONValue::MakeArray();
    for (const InstalledFamilyRecord& record : families_) {
        JSONValue f = JSONValue::MakeObject();
        f.Set("id", record.id);
        f.Set("name", record.name);
        f.Set("installedAt", record.installedAt);
        JSONValue files = JSONValue::MakeArray();
        for (const InstalledFontFile& file : record.files) {
            JSONValue x = JSONValue::MakeObject();
            x.Set("name", file.name);
            x.Set("path", file.path);
            x.Set("sha256", file.sha256);
            files.Append(std::move(x));
        }
        f.Set("files", std::move(files));
        families.Append(std::move(f));
    }
    root.Set("families", std::move(families));

    std::error_code ec;
    const fs::path folder = PathFromUtf8(folder_);
    fs::create_directories(folder, ec);
    const fs::path file = folder / kManifestFile;
    fs::path temp = file;
    temp += ".part";
    UltraCanvas::JSONSerializeOptions options;
    options.pretty = true;
    options.indentWidth = 2;
    if (!UltraCanvas::JSON::SerializeToFile(PathToUtf8(temp), root, options)) {
        fs::remove(temp, ec);
        error = Tr("The list of fonts FontFinder installed could not be saved.");
        return false;
    }
    fs::rename(temp, file, ec);
    if (ec) {
        fs::remove(temp, ec);
        error = Tr("The list of fonts FontFinder installed could not be saved.");
        return false;
    }
    return true;
}

const InstalledFamilyRecord* InstallManifest::Find(const std::string& id) const {
    for (const InstalledFamilyRecord& record : families_)
        if (record.id == id) return &record;
    return nullptr;
}

void InstallManifest::Put(InstalledFamilyRecord record) {
    for (InstalledFamilyRecord& existing : families_) {
        if (existing.id == record.id) {
            existing = std::move(record);
            return;
        }
    }
    families_.push_back(std::move(record));
}

void InstallManifest::Remove(const std::string& id) {
    families_.erase(std::remove_if(families_.begin(), families_.end(),
                                   [&id](const InstalledFamilyRecord& r) { return r.id == id; }),
                    families_.end());
}

bool InstallManifest::Prune() {
    bool dropped = false;
    for (InstalledFamilyRecord& record : families_) {
        const size_t before = record.files.size();
        record.files.erase(std::remove_if(record.files.begin(), record.files.end(),
                                          [](const InstalledFontFile& f) {
                                              std::error_code ec;
                                              return !fs::is_regular_file(PathFromUtf8(f.path), ec);
                                          }),
                           record.files.end());
        dropped = dropped || record.files.size() != before;
    }
    const size_t before = families_.size();
    families_.erase(std::remove_if(families_.begin(), families_.end(),
                                   [](const InstalledFamilyRecord& r) { return r.files.empty(); }),
                    families_.end());
    return dropped || families_.size() != before;
}

bool NeedsUpdate(const InstalledFamilyRecord& record, const FontFamilyEntry& family) {
    std::vector<std::pair<std::string, std::string>> installed, listed;
    for (const InstalledFontFile& file : record.files) installed.emplace_back(file.name, file.sha256);
    for (const FontFileEntry& file : family.files) listed.emplace_back(file.name, file.sha256);
    std::sort(installed.begin(), installed.end());
    std::sort(listed.begin(), listed.end());
    return installed != listed;
}

InstallOutcome InstallFamily(const MirrorClient& mirror, const FontFamilyEntry& family,
                             const InstalledFamilyRecord* previous,
                             const std::function<void(int, int)>& progress) {
    InstallOutcome outcome;
    if (!UltraCanvas::UserFontInstallAvailable()) {
        outcome.error = Tr("Fonts cannot be installed on this computer.");
        return outcome;
    }
    const int total = static_cast<int>(family.files.size());
    std::vector<std::string> installedNow;   // taken away again on a failure

    auto rollBack = [&installedNow]() {
        for (const std::string& path : installedNow) {
            std::string ignored;
            UltraCanvas::UninstallUserFontFile(path, ignored);
        }
    };

    outcome.record.id = family.id;
    outcome.record.name = family.name;
    int done = 0;
    for (const FontFileEntry& file : family.files) {
        std::string local, error;
        if (!mirror.FetchAsset(file.path, file.sha256, local, error)) {
            rollBack();
            outcome.error = error;
            return outcome;
        }
        // A file FontFinder installed before under this name - the family's
        // previous version - may be replaced; anything else of that name
        // is the user's.
        bool ours = false;
        if (previous) {
            for (const InstalledFontFile& old : previous->files)
                if (FileNameOf(old.path) == file.name) ours = true;
        }
        UltraCanvas::UserFontInstallOptions options;
        options.fileName = file.name;
        options.replaceExisting = ours;
        options.makeAvailableHere = false;
        UltraCanvas::UserFontInstallResult result;
        if (!UltraCanvas::InstallUserFontFile(local, options, result, error)) {
            rollBack();
            outcome.error = error;
            return outcome;
        }
        // A copy that was there already, the same bytes, stays on a failure:
        // it was installed before this call.
        if (!result.alreadyInstalled && !result.replaced) installedNow.push_back(result.installedPath);
        outcome.record.files.push_back({file.name, result.installedPath, file.sha256});
        outcome.paths.push_back(result.installedPath);
        ++done;
        if (progress) progress(done, total);
    }

    // Files of the previous version the new one no longer has.
    if (previous) {
        for (const InstalledFontFile& old : previous->files) {
            const bool kept = std::any_of(outcome.record.files.begin(), outcome.record.files.end(),
                                          [&old](const InstalledFontFile& f) { return f.path == old.path; });
            if (kept) continue;
            std::string ignored;
            UltraCanvas::UninstallUserFontFile(old.path, ignored);
        }
    }
    outcome.record.installedAt = NowIso();
    outcome.ok = true;
    return outcome;
}

bool UninstallFamily(const InstalledFamilyRecord& record, std::vector<InstalledFontFile>& remaining,
                     std::string& error) {
    remaining.clear();
    error.clear();
    for (const InstalledFontFile& file : record.files) {
        std::error_code ec;
        if (!fs::exists(PathFromUtf8(file.path), ec)) continue;   // gone already
        std::string problem;
        if (!UltraCanvas::UninstallUserFontFile(file.path, problem)) {
            remaining.push_back(file);
            if (error.empty()) error = problem;
        }
    }
    if (!remaining.empty() && error.empty())
        error = TrF("{0} could not be removed completely.", record.name);
    return remaining.empty();
}

} // namespace FontFinder

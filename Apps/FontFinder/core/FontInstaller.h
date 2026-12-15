// Apps/FontFinder/core/FontInstaller.h
// Installing a family for the user, and taking it away again, through
// UltraCanvasUserFonts (no administrator rights: the user's own font
// folder). Each of the family's files is fetched from the mirror and checked
// against its SHA-256 (MirrorClient::FetchAsset), then installed under the
// name the catalogue gives it.
//
// The manifest (installed.json in FontFinder's data folder) records which
// files FontFinder put there, so Remove takes away exactly those and never
// a font the user installed another way. A family updated on the mirror is
// installed over the files FontFinder installed before; a file of the same
// name the user installed themselves is left alone, and the install stops
// with that said.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontCatalog.h"
#include "MirrorClient.h"

#include <functional>
#include <string>
#include <vector>

namespace FontFinder {

struct InstalledFontFile {
    std::string name;     // as the catalogue named it
    std::string path;     // where it is installed (UTF-8)
    std::string sha256;
};

struct InstalledFamilyRecord {
    std::string id;
    std::string name;
    std::string installedAt;   // ISO 8601, UTC
    std::vector<InstalledFontFile> files;
};

class InstallManifest {
public:
    // <folder>/installed.json; the folder is FontFinder's data folder.
    explicit InstallManifest(std::string folder = std::string());

    static std::string DefaultFolder();

    bool Load(std::string& error);
    bool Save(std::string& error) const;

    const std::vector<InstalledFamilyRecord>& Families() const { return families_; }
    const InstalledFamilyRecord* Find(const std::string& id) const;
    void Put(InstalledFamilyRecord record);   // replaces the record of that id
    void Remove(const std::string& id);
    // Files the user deleted by hand are forgotten, and a family with none
    // left with them. true when something was dropped.
    bool Prune();

    const std::string& Folder() const { return folder_; }

private:
    std::string folder_;
    std::vector<InstalledFamilyRecord> families_;
};

struct InstallOutcome {
    bool ok = false;
    std::string error;                 // a sentence a person reads
    InstalledFamilyRecord record;      // what is installed now, on success
    std::vector<std::string> paths;    // the files to make available in this program
};

// Installs every file of `family` (see the top of this file). `previous` is
// the manifest's record of the family, or null. `progress` hears (files
// done, files in all) after each file. Runs on any thread; makes nothing
// available in the running program (the caller does that on the UI thread
// with RegisterFontFile, from `paths`). On a failure the files this call
// installed are taken away again.
InstallOutcome InstallFamily(const MirrorClient& mirror, const FontFamilyEntry& family,
                             const InstalledFamilyRecord* previous,
                             const std::function<void(int, int)>& progress = {});

// Whether the list has another version of a family FontFinder installed:
// its files, by name and content, are not the ones installed.
bool NeedsUpdate(const InstalledFamilyRecord& record, const FontFamilyEntry& family);

// Takes away the files FontFinder installed for a family. Those that could
// not be removed (in use by a program on Windows) are left in `remaining`,
// and `error` says so.
bool UninstallFamily(const InstalledFamilyRecord& record, std::vector<InstalledFontFile>& remaining,
                     std::string& error);

} // namespace FontFinder

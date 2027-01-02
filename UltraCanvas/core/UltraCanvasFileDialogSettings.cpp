// core/UltraCanvasFileDialogSettings.cpp
// FileDialog.conf: what the framework's file dialog remembers. See
// UltraCanvasFileDialogSettings.h.
// Author: UltraCanvas Framework

#include "UltraCanvasFileDialogSettings.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasDebug.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>

namespace UltraCanvas {

    namespace {
        // The default size until 2027. Every close wrote the size the dialog
        // had, so a file from then that says this was never told one by its
        // user; such a file has no "size.mode".
        constexpr int kFormerDefaultWidth = 900;
        constexpr int kFormerDefaultHeight = 560;
        constexpr int kMinColumn = 44;     // the Filer widget's own minimum
        constexpr int kMaxColumn = 2000;
        constexpr int kViewCount = 6;
        constexpr int kSortFieldCount = 5;

        const char* ScopeName(LastFolderScope scope) {
            return scope == LastFolderScope::Global ? "global" : "individual";
        }

        bool ParseScope(const std::string& text, LastFolderScope& out) {
            if (text == "global") { out = LastFolderScope::Global; return true; }
            if (text == "individual") { out = LastFolderScope::Individual; return true; }
            return false;
        }

        const char* SizingName(FileDialogSizing sizing) {
            return sizing == FileDialogSizing::PercentOfScreen ? "percent" : "custom";
        }

        // An application name inside a key: "app.<name>.folder". A name
        // carrying the separators would make the line unreadable, so those
        // characters are dropped from it.
        std::string KeySafe(const std::string& name) {
            std::string out;
            for (char c : name)
                if (c != '=' && c != '\n' && c != '\r') out += c;
            return out;
        }

        bool ParseInt(const std::string& text, int& out) {
            try {
                size_t used = 0;
                const int v = std::stoi(text, &used);
                if (used != text.size()) return false;
                out = v;
                return true;
            } catch (...) {
                return false;
            }
        }
    } // namespace

    LastFolderScope FileDialogSettings::EffectiveScope(const std::string& appName) const {
        if (lastFolderMode == LastFolderScope::Global) return LastFolderScope::Global;
        auto it = apps.find(KeySafe(appName));
        return it == apps.end() ? LastFolderScope::Individual : it->second.scope;
    }

    std::string FileDialogSettings::LastFolderFor(const std::string& appName) const {
        if (EffectiveScope(appName) == LastFolderScope::Global) return globalFolder;
        // An application switched to its own folder starts from the shared
        // one until it has used a folder of its own.
        auto it = apps.find(KeySafe(appName));
        if (it == apps.end() || it->second.lastFolder.empty()) return globalFolder;
        return it->second.lastFolder;
    }

    void FileDialogSettings::SetLastFolderFor(const std::string& appName,
                                              const std::string& folder) {
        const std::string key = KeySafe(appName);
        // Every application that used the dialog gets its row, so the
        // settings can list it whichever scope it runs under.
        FileDialogAppSettings& app = apps[key];
        if (EffectiveScope(key) == LastFolderScope::Global) {
            globalFolder = folder;
        } else {
            app.lastFolder = folder;
        }
    }

    Size2Di FileDialogSettings::SizeOn(const Size2Di& screen, const Size2Di& fallback) const {
        const bool screenKnown = screen.width > 0 && screen.height > 0;
        Size2Di size = HasCustomSize() ? Size2Di(width, height) : fallback;
        if (!screenKnown) return size;
        if (sizing == FileDialogSizing::PercentOfScreen)
            size = Size2Di(screen.width * percent / 100, screen.height * percent / 100);
        return Size2Di(std::max(kMinWidth, std::min(size.width, screen.width)),
                       std::max(kMinHeight, std::min(size.height, screen.height)));
    }

    std::filesystem::path FileDialogSettings::FilePath() {
        const std::filesystem::path folder = UltraCanvasSettingsFolder();
        if (folder.empty()) return {};
        return folder / "FileDialog.conf";
    }

    FileDialogSettings FileDialogSettings::Load() {
        FileDialogSettings s;
        const std::filesystem::path path = FilePath();
        if (path.empty()) return s;
        std::ifstream in(path);
        if (!in) {
            // No file yet is the normal first run. A file that is there and
            // will not open (permissions, a folder of that name) is not, and
            // the dialog would otherwise silently open with the defaults
            // every time; said once, as every open would say the same.
            std::error_code ec;
            if (std::filesystem::exists(path, ec)) {
                static bool reported = false;
                if (!reported) {
                    reported = true;
                    debugOutput << "UltraCanvasFileDialog: could not read "
                                << PathToUtf8(path) << "; opening with the default view, size and folder"
                                << std::endl;
                }
            }
            return s;
        }
        bool saysHowToSize = false;
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = line.substr(0, eq);
            const std::string value = line.substr(eq + 1);

            // Per application: app.<name>.scope / app.<name>.folder. The name
            // may itself hold dots, so the suffix is matched from the end.
            if (key.rfind("app.", 0) == 0) {
                const size_t dot = key.rfind('.');
                if (dot <= 4) continue;
                const std::string name = key.substr(4, dot - 4);
                const std::string field = key.substr(dot + 1);
                if (field == "scope") {
                    LastFolderScope scope;
                    if (ParseScope(value, scope)) s.apps[name].scope = scope;
                } else if (field == "folder") {
                    s.apps[name].lastFolder = value;
                }
                continue;
            }
            if (key == "lastfolder.mode") {
                ParseScope(value, s.lastFolderMode);
                continue;
            }
            if (key == "size.mode") {
                saysHowToSize = true;
                if (value == "percent") s.sizing = FileDialogSizing::PercentOfScreen;
                continue;
            }
            // "folder" is the global folder (also what the first version of
            // this file wrote, before there were per-application folders).
            if (key == "folder") {
                s.globalFolder = value;
                continue;
            }

            int n = 0;
            if (!ParseInt(value, n)) continue;
            if (key == "view" && n >= 0 && n < kViewCount) s.view = n;
            else if (key == "sort.field" && n >= 0 && n < kSortFieldCount) s.sortField = n;
            else if (key == "sort.ascending") s.sortAscending = n != 0;
            else if (key == "size.percent" && n >= kMinPercent && n <= kMaxPercent) s.percent = n;
            else if (key == "width" && n >= kMinWidth && n <= kMaxSide) s.width = n;
            else if (key == "height" && n >= kMinHeight && n <= kMaxSide) s.height = n;
            else if (n >= kMinColumn && n <= kMaxColumn) {
                if (key == "column.size") s.sizeColumn = n;
                else if (key == "column.type") s.typeColumn = n;
                else if (key == "column.modified") s.modifiedColumn = n;
            }
        }
        if (!saysHowToSize && s.width == kFormerDefaultWidth && s.height == kFormerDefaultHeight)
            s.width = s.height = 0;
        return s;
    }

    bool FileDialogSettings::Save() const {
        const std::filesystem::path path = FilePath();
        if (path.empty()) return false;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        // Written beside the file and renamed over it, so an application
        // reading it at the same moment sees the old file or the new one,
        // never half of one.
        std::filesystem::path temp = path;
        temp += ".tmp";
        {
            std::ofstream out(temp, std::ios::trunc);
            if (!out) return false;
            out << "view=" << view << "\n"
                << "sort.field=" << sortField << "\n"
                << "sort.ascending=" << (sortAscending ? 1 : 0) << "\n"
                << "size.mode=" << SizingName(sizing) << "\n"
                << "size.percent=" << percent << "\n"
                << "width=" << width << "\n"
                << "height=" << height << "\n"
                << "column.size=" << sizeColumn << "\n"
                << "column.type=" << typeColumn << "\n"
                << "column.modified=" << modifiedColumn << "\n"
                << "lastfolder.mode=" << ScopeName(lastFolderMode) << "\n";
            if (!globalFolder.empty()) out << "folder=" << globalFolder << "\n";
            for (const auto& [name, app] : apps) {
                out << "app." << name << ".scope=" << ScopeName(app.scope) << "\n";
                if (!app.lastFolder.empty())
                    out << "app." << name << ".folder=" << app.lastFolder << "\n";
            }
            if (!out) return false;
        }
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            std::filesystem::remove(temp, ec);
            return false;
        }
        return true;
    }

    bool FileDialogSettings::Update(const std::function<void(FileDialogSettings&)>& change) {
        const FileDialogSettings before = Load();
        FileDialogSettings s = before;
        if (change) change(s);
        // Nothing changed: no temp file, no rename, nothing for another
        // application reading the file to race with.
        if (s == before) return true;
        return s.Save();
    }

    const std::vector<std::string>& KnownFileDialogApplications() {
        // The applications that keep native dialogs off (main.cpp: no
        // SetUseNativeDialogs(true)), by the name they pass to
        // UltraCanvasApplication::Initialize.
        static const std::vector<std::string> kApps = {
            "AnchorPoint", "EmailCleaner", "UltraAI", "UltraAuthenticator",
            "UltraCleaner", "UltraFIBU", "UltraMail", "UltraPassword", "UltraSocial",
            "UltraWinManager",
        };
        return kApps;
    }

} // namespace UltraCanvas

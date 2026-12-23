// OS/WASM/UltraCanvasWASMFileLoader.cpp
// WebAssembly implementation of UltraCanvasFileLoader's platform parts:
// NotifyRecentFile and ListSystemRecentFiles, and the browser's side of the file dialogs
// (UltraCanvasWASMFileLoader.h) - Open through the browser's file picker,
// Save as a download of what the application writes.
//
// NotifyRecentFile: the browser keeps no cross-application recent-files list
// a page could feed (files never leave the Emscripten virtual filesystem), so
// it is deliberately a no-op. Without this file every application that pulls
// in the file loader fails to link: the core calls the function
// unconditionally and each OS/<Platform>/ directory supplies its own
// definition. ListSystemRecentFiles is empty for the same reason: a page is
// shown no list of what other programs opened.
// Version: 1.2.0 - ListSystemRecentFiles (empty: the browser shows a page no such list)
// Version: 1.1.0 - the file dialogs in the browser: Open through the browser's file picker, Save as
//                  a download of each write of the file (WASMFileDialogs)
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework

#include "UltraCanvasWASMFileLoader.h"
#include "UltraCanvasWASMSupport.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <emscripten/eventloop.h>

#include <sys/stat.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>

namespace UltraCanvas {

    void UltraCanvasFileLoader::NotifyRecentFile(const std::string&) {}

    std::vector<SystemRecentFile> UltraCanvasFileLoader::ListSystemRecentFiles(size_t) {
        return {};
    }

namespace WASMFileDialogs {
namespace {

    // ===== THE WATCH =====
    // The paths the dialogs handed out, and what of each was last seen and
    // last downloaded. Main thread only: the dialogs run there, and so does
    // the interval that looks.
    struct FileState {
        bool exists = false;
        long long size = 0;
        long long mtimeNs = 0;
        bool operator==(const FileState& o) const {
            return exists == o.exists && size == o.size && mtimeNs == o.mtimeNs;
        }
        bool operator!=(const FileState& o) const { return !(*this == o); }
    };

    struct WatchedFile {
        std::string path;
        std::string downloadName;
        FileState delivered;      // as picked, or as last downloaded
        FileState lastLook;       // as the last look found it
    };

    std::vector<WatchedFile>& Watched() {
        static std::vector<WatchedFile> files;
        return files;
    }

    FileState Look(const std::string& path) {
        FileState state;
        struct stat st {};
        if (::stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return state;
        state.exists = true;
        state.size = static_cast<long long>(st.st_size);
        state.mtimeNs = static_cast<long long>(st.st_mtim.tv_sec) * 1000000000LL + st.st_mtim.tv_nsec;
        return state;
    }

    void Download(const WatchedFile& file) {
        std::ifstream in(file.path, std::ios::binary);
        if (!in) return;
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                         std::istreambuf_iterator<char>());
        if (!WASMBrowser::DownloadFile(file.downloadName, bytes)) {
            debugOutput << "UltraCanvas WASM: the download of " << file.downloadName
                        << " did not start" << std::endl;
        }
    }

    // One look at every watched path: a file that has changed since it was
    // last delivered, and has not changed since the look before, is complete
    // - it is downloaded, and that is what it is compared with next.
    void LookAtWatched(void*) {
        for (WatchedFile& file : Watched()) {
            const FileState now = Look(file.path);
            if (now.exists && now != file.delivered && now == file.lastLook) {
                Download(file);
                file.delivered = now;
            }
            file.lastLook = now;
        }
    }

    void Watch(const std::string& path, const std::string& downloadName) {
        static bool looking = false;
        if (!looking) {
            looking = true;
            emscripten_set_interval(LookAtWatched, 500.0, nullptr);
        }
        WatchedFile file;
        file.path = path;
        file.downloadName = downloadName;
        file.delivered = Look(path);    // a picked file as it came; a save's path: none yet
        file.lastLook = file.delivered;
        Watched().push_back(std::move(file));
    }

    // ===== NAMES =====
    std::string LastComponent(const std::string& name) {
        const size_t cut = name.find_last_of("/\\");
        return cut == std::string::npos ? name : name.substr(cut + 1);
    }

    bool IsAllFiles(const FileFilter& filter) {
        return filter.extensions.empty() ||
               std::find(filter.extensions.begin(), filter.extensions.end(), "*") != filter.extensions.end();
    }

    // The type a save under `name` is written as: the offered type whose
    // extension the name ends in, else the first that names one; null when
    // every type offered takes all files.
    const FileFilter* TypeFor(const std::string& name, const std::vector<FileFilter>& filters) {
        const int index = FindFilterForName(name, filters);
        if (index >= 0) return &filters[static_cast<size_t>(index)];
        for (const FileFilter& filter : filters) {
            if (!IsAllFiles(filter)) return &filter;
        }
        return nullptr;
    }

    std::string WithExtension(const std::string& name, const FileDialogOptions& opts) {
        std::string result = name;
        if (const FileFilter* type = TypeFor(name, opts.filters)) {
            result = ApplySaveExtension(result, *type, opts.filters);
        }
        return ApplyDefaultExtension(result, opts.defaultExtension);
    }

    // The picker's accepted types: every offered extension, dotted.
    std::string AcceptList(const std::vector<FileFilter>& filters) {
        std::string accept;
        for (const FileFilter& filter : filters) {
            if (IsAllFiles(filter)) continue;
            for (const std::string& ext : filter.extensions) {
                if (ext.empty()) continue;
                if (!accept.empty()) accept += ",";
                accept += (ext[0] == '.' ? "" : ".") + ext;
            }
        }
        return accept;
    }

    // The offered types as the question lists them: ".png, .jpg, ..." -
    // the first few, which is what tells a visitor the name decides the type.
    std::string TypeList(const std::vector<FileFilter>& filters) {
        std::vector<std::string> seen;
        for (const FileFilter& filter : filters) {
            if (IsAllFiles(filter)) continue;
            for (const std::string& ext : filter.extensions) {
                const std::string dotted = (!ext.empty() && ext[0] == '.') ? ext : "." + ext;
                if (std::find(seen.begin(), seen.end(), dotted) == seen.end()) seen.push_back(dotted);
            }
        }
        std::string list;
        const size_t shown = std::min<size_t>(seen.size(), 8);
        for (size_t i = 0; i < shown; ++i) list += (i ? ", " : "") + seen[i];
        if (seen.size() > shown) list += ", ...";
        return list;
    }

    int NextSerial() {
        static int serial = 0;
        return ++serial;
    }

} // namespace

    std::string SuggestedName(const FileDialogOptions& opts) {
        std::string name = LastComponent(opts.defaultFileName);
        if (name.empty()) name = Tr("Untitled");
        return WithExtension(name, opts);
    }

    std::string DownloadName(const std::string& typed, const FileDialogOptions& opts) {
        // One component: a typed path keeps its last part.
        std::string name = LastComponent(typed);
        while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
        if (name.empty()) return {};
        return WithExtension(name, opts);
    }

    void Open(const FileDialogOptions& opts, bool multiple,
              std::function<void(DialogResult, const std::vector<std::string>&)> onResult) {
        // A folder of its own per pick: two picks of a "photo.png" from two
        // folders must not land on one another.
        const std::string folder = "/tmp/picked/" + std::to_string(NextSerial());
        WASMBrowser::PickFilesAsync(
            AcceptList(opts.filters), multiple,
            [onResult](const std::vector<std::string>& paths) {
                for (const std::string& path : paths) Watch(path, LastComponent(path));
                if (onResult) onResult(paths.empty() ? DialogResult::Cancel : DialogResult::OK, paths);
            },
            folder);
    }

    void Save(const FileDialogOptions& opts,
              std::function<void(DialogResult, const std::string&)> onResult) {
        const std::string types = TypeList(opts.filters);
        InputDialogConfig config;
        config.title = opts.title.empty() ? Tr("Save as") : opts.title;
        // "File name (.png, .jpg). The file goes to your browser's downloads."
        // The extension list is the same in every language, so it is not part
        // of a translated text.
        config.inputLabel = Tr("File name") + (types.empty() ? std::string() : " (" + types + ")") +
                            ". " + Tr("The file goes to your browser's downloads.");
        config.defaultValue = SuggestedName(opts);
        config.inputType = InputType::Text;
        const FileDialogOptions kept = opts;
        UltraCanvasDialogManager::ShowInputDialog(
            config,
            [kept, onResult](DialogResult result, const std::string& typed) {
                const std::string name = result == DialogResult::OK ? DownloadName(typed, kept) : std::string();
                if (name.empty()) {
                    if (onResult) onResult(DialogResult::Cancel, std::string());
                    return;
                }
                const std::string folder = "/tmp/downloads/" + std::to_string(NextSerial());
                if (!WASMFileSystem::CreateDirectory(folder)) {
                    debugOutput << "UltraCanvas WASM: Save could not make " << folder << std::endl;
                    if (onResult) onResult(DialogResult::Cancel, std::string());
                    return;
                }
                const std::string path = folder + "/" + name;
                Watch(path, name);
                if (onResult) onResult(DialogResult::OK, path);
            },
            opts.parentWindow);
    }

} // namespace WASMFileDialogs
} // namespace UltraCanvas

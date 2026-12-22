// Apps/UltraFiler/UltraFilerSystemRecents.h
// The system's own recent-files list, made ready for UltraFiler's History
// view. UltraCanvasFileLoader::ListSystemRecentFiles() says what the platform
// lists as used lately in any program - Explorer's Recent on Windows, the
// freedesktop recent-files list on Linux, Spotlight's "last used" on macOS;
// SortSystemRecents() turns that into the three lists the view shows
// (UltraFilerHistory::SetSystemItems):
//   Files    every listed file that is still on disk;
//   Apps     the ones that are applications (the caller's test decides);
//   Folders  the folder each listed file lives in. That is the History's own
//            rule for a folder - it is remembered once work was done in it,
//            and a file used there is work - while a folder the system saw
//            merely opened was looked into, and stays out as it does when it
//            is browsed in UltraFiler.
// Everything here touches the disk - one status per entry - and an entry on
// a share that is gone can take the system many seconds to give up on, so it
// runs on a worker thread, never on the UI thread. A root that turned out to
// be unreachable is asked once, not once per file below it.
// Version: 1.0.0
// Last Modified: 2026-12-18
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerHistory.h"
#include "UltraCanvasFileLoader.h"   // SystemRecentFile
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <functional>
#include <string>
#include <system_error>
#include <unordered_set>
#include <vector>

namespace UltraCanvas {

// ===== THE THREE LISTS =====
// Indexed like UltraFilerHistory's own (FilerHistoryKind), each newest first.
struct FilerSystemRecents {
    std::vector<FilerHistoryItem> lists[kFilerHistoryKindCount];
};

// Is this path an application - something that is started, not opened?
// `isDirectory` is what the disk says of it: an application bundle is a
// directory. Called on the worker thread.
using FilerApplicationTest = std::function<bool(const std::string& path, bool isDirectory)>;

// `recent` as ListSystemRecentFiles() gives it, newest first. Each list ends
// up with at most `limitPerKind` entries.
inline FilerSystemRecents SortSystemRecents(const std::vector<SystemRecentFile>& recent,
                                            size_t limitPerKind,
                                            const FilerApplicationTest& isApplication) {
    namespace fs = std::filesystem;
    FilerSystemRecents sorted;
    std::vector<FilerHistoryItem>& files =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::File)];
    std::vector<FilerHistoryItem>& folders =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::Folder)];
    std::vector<FilerHistoryItem>& apps =
            sorted.lists[static_cast<size_t>(FilerHistoryKind::App)];

    // Roots ("C:\", "\\server\share\", "/") by whether anything answered
    // under them: a file that is not there is either gone, or its whole
    // drive is - and a drive that is gone costs a timeout per question.
    std::unordered_set<std::string> reachableRoots;
    std::unordered_set<std::string> unreachableRoots;
    std::unordered_set<std::string> listedFolders;

    for (const SystemRecentFile& entry : recent) {
        if (files.size() >= limitPerKind && apps.size() >= limitPerKind) break;
        if (entry.path.empty()) continue;

        const fs::path path = PathFromUtf8(entry.path);
        const fs::path rootPath = path.root_path();
        const std::string root = PathToUtf8(rootPath);
        if (unreachableRoots.count(root)) continue;

        std::error_code ec;
        const fs::file_status status = fs::status(path, ec);
        if (ec || !fs::exists(status)) {
            if (!reachableRoots.count(root)) {
                std::error_code rootError;
                if (rootPath.empty() || !fs::exists(rootPath, rootError) || rootError)
                    unreachableRoots.insert(root);
                else
                    reachableRoots.insert(root);
            }
            continue;
        }
        reachableRoots.insert(root);

        const bool isDirectory = fs::is_directory(status);
        const bool application = isApplication && isApplication(entry.path, isDirectory);
        // A folder the system saw opened: looked into, not worked in.
        if (isDirectory && !application) continue;

        FilerHistoryItem item;
        item.path = entry.path;
        item.lastUsed = entry.lastUsed;
        std::vector<FilerHistoryItem>& list = application ? apps : files;
        if (list.size() < limitPerKind) list.push_back(item);
        // Starting an application is no work done in the folder it is
        // installed in.
        if (application) continue;

        // The folder the file lives in, once - at its newest file's date,
        // which is the first one met.
        if (folders.size() >= limitPerKind) continue;
        const std::string folder = PathToUtf8(path.parent_path());
        if (folder.empty()) continue;
        if (!listedFolders.insert(UltraFilerHistory::PathKey(folder)).second) continue;
        FilerHistoryItem folderItem;
        folderItem.path = folder;
        folderItem.lastUsed = entry.lastUsed;
        folders.push_back(std::move(folderItem));
    }
    return sorted;
}

} // namespace UltraCanvas

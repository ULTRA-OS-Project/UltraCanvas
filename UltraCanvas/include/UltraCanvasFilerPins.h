// include/UltraCanvasFilerPins.h
// The folders pinned into UltraFiler's folder tree - its "Pinned" section,
// filled by Pin > Treeview or a folder dropped on it - for the framework's
// file dialog (UltraCanvasFileDialog), which shows them at the top of its own
// tree, so a folder pinned once is at hand in every application's Open and
// Save.
//
// UltraFiler keeps all its pins in favorites.txt in its folder of the
// UltraCanvas settings folder (UltraFilerFavorites.h): one per line,
// "kind<TAB>pinned at (epoch seconds)<TAB>path", the path UTF-8 and the rest
// of the line, '#' a comment. The tree's are kind "tree"; "file", "folder"
// and "app" fill UltraFiler's Favorites view and are not read here. This only
// reads: pinning and unpinning stay UltraFiler's.
//
// doc-check: example
//   for (const std::string& folder : UltraCanvas::ReadFilerTreePins()) {
//       // a folder that exists, in the order it was pinned
//   }
//
// Version: 1.1.0 - UltraFiler keeps a pin whose drive is not connected, so one that does not answer
//                  must not hold the dialog up: FoldersThatAnswer
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPathUtf8.h"        // PathFromUtf8, PathToUtf8
#include "UltraCanvasSettingsFolder.h"  // UltraCanvasSettingsFolder

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace UltraCanvas {

    // Where UltraFiler keeps its pins (UltraFilerFavorites::GetFavoritesPath);
    // empty when the environment names no home for the settings folder.
    inline std::filesystem::path FilerPinsFile() {
        const std::filesystem::path shared = UltraCanvasSettingsFolder();
        if (shared.empty()) return {};
        return shared / "UltraFiler" / "favorites.txt";
    }

    // Those of `folders` that are there, in their order. A network drive that
    // is switched off can take the system many seconds to give up on, so each
    // drive (each root: "C:\\", "\\\\server\\share\\", "/") is asked on a thread of
    // its own and one that has not answered after `patience` counts as not
    // there. The threads are left to finish by themselves.
    inline std::vector<std::string> FoldersThatAnswer(
            const std::vector<std::string>& folders,
            std::chrono::milliseconds patience = std::chrono::milliseconds(700)) {
        struct Answers {
            std::mutex mutex;
            std::condition_variable changed;
            std::vector<char> isThere;
            size_t drivesAsked = 0;
        };
        auto answers = std::make_shared<Answers>();
        answers->isThere.assign(folders.size(), 0);

        std::map<std::string, std::vector<std::pair<size_t, std::filesystem::path>>> drives;
        for (size_t i = 0; i < folders.size(); ++i) {
            const std::filesystem::path folder = PathFromUtf8(folders[i]);
            drives[PathToUtf8(folder.root_path())].emplace_back(i, folder);
        }
        const auto ask = [answers](const std::vector<std::pair<size_t, std::filesystem::path>>& onDrive) {
            for (const auto& [index, folder] : onDrive) {
                std::error_code ec;
                const bool isThere = std::filesystem::is_directory(folder, ec) && !ec;
                std::lock_guard<std::mutex> lock(answers->mutex);
                answers->isThere[index] = isThere;
            }
            std::lock_guard<std::mutex> lock(answers->mutex);
            ++answers->drivesAsked;
            answers->changed.notify_all();
        };
        for (const auto& drive : drives) {
#ifdef __EMSCRIPTEN__
            ask(drive.second);   // a page's own files: nothing to wait for
#else
            std::thread(ask, drive.second).detach();
#endif
        }

        std::vector<std::string> there;
        std::unique_lock<std::mutex> lock(answers->mutex);
        answers->changed.wait_for(lock, patience,
                                  [&] { return answers->drivesAsked == drives.size(); });
        for (size_t i = 0; i < folders.size(); ++i)
            if (answers->isThere[i]) there.push_back(folders[i]);
        return there;
    }

    // The folders pinned into UltraFiler's tree, in the order they were
    // pinned, each once. A pin whose folder is not there now (or is no longer
    // a folder) is left out - UltraFiler shows it greyed out, but a dialog has
    // no use for a folder it cannot open; no file, no pins.
    inline std::vector<std::string> ReadFilerTreePins(const std::filesystem::path& file = FilerPinsFile()) {
        std::vector<std::string> folders;
        if (file.empty()) return folders;
        std::ifstream in(file);
        if (!in.is_open()) return folders;

        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            const size_t t1 = line.find('\t');
            if (t1 == std::string::npos || line.compare(0, t1, "tree") != 0) continue;
            const size_t t2 = line.find('\t', t1 + 1);
            if (t2 == std::string::npos) continue;
            std::string path = line.substr(t2 + 1);
            if (path.empty() || std::find(folders.begin(), folders.end(), path) != folders.end())
                continue;
            folders.push_back(std::move(path));
        }
        return FoldersThatAnswer(folders);
    }

}  // namespace UltraCanvas

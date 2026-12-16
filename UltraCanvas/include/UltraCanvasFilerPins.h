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
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPathUtf8.h"        // PathFromUtf8
#include "UltraCanvasSettingsFolder.h"  // UltraCanvasSettingsFolder

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace UltraCanvas {

    // Where UltraFiler keeps its pins (UltraFilerFavorites::GetFavoritesPath);
    // empty when the environment names no home for the settings folder.
    inline std::filesystem::path FilerPinsFile() {
        const std::filesystem::path shared = UltraCanvasSettingsFolder();
        if (shared.empty()) return {};
        return shared / "UltraFiler" / "favorites.txt";
    }

    // The folders pinned into UltraFiler's tree, in the order they were
    // pinned, each once. A pin whose folder is gone (or is no longer a
    // folder) is left out, as UltraFiler leaves it out of its own tree; no
    // file, no pins.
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
            std::error_code ec;
            if (!std::filesystem::is_directory(PathFromUtf8(path), ec) || ec) continue;
            folders.push_back(std::move(path));
        }
        return folders;
    }

}  // namespace UltraCanvas

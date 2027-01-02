// include/UltraCanvasFilerHome.h
// How UltraFiler shows the user's home folder, so the framework's file dialog
// (UltraCanvasFileDialog) shows the same behind its house button: which of
// its folders are listed - the main ones alone, or all of them - and the
// picture each main folder carries.
//
// UltraFiler's Settings > Display > Home folder decides the first. It is
// "display.home.content" in config.ini in UltraFiler's folder of the
// UltraCanvas settings folder: "predefined" lists the main folders and the
// files, "all" everything. This only reads it; changing it stays
// UltraFiler's (UltraFilerSettings.h).
//
// doc-check: example
//   void ShowHomeAsUltraFilerDoes(UltraCanvas::UltraCanvasFilerWidget& listing,
//                                 const std::string& home) {
//       if (UltraCanvas::FilerHomeShowsMainFoldersOnly())
//           listing.SetCuratedHomeFolder(home, UltraCanvas::FilerHomeMainFolders(home));
//   }
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPathUtf8.h"        // PathFromUtf8, PathToUtf8
#include "UltraCanvasSettingsFolder.h"  // UltraCanvasSettingsFolder
#include "UltraCanvasUtils.h"           // UserFolderKind, GetWellKnownUserFolders

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace UltraCanvas {

    // What the home folder lists until the user says otherwise. A Windows
    // profile carries a dozen system folders ("3D Objects", "Saved Games",
    // the sync clients), so there it is the main folders alone; a Linux or
    // macOS home folder is the user's own, and shows everything.
#if defined(_WIN32) || defined(_WIN64)
    constexpr bool kFilerHomeMainFoldersOnlyDefault = true;
#else
    constexpr bool kFilerHomeMainFoldersOnlyDefault = false;
#endif

    // The well-known folders that are the home folder's main ones, the way
    // the Explorer and Finder sidebars have them.
    inline bool IsFilerHomeMainFolder(UserFolderKind kind) {
        switch (kind) {
            case UserFolderKind::Desktop:
            case UserFolderKind::Documents:
            case UserFolderKind::Downloads:
            case UserFolderKind::Music:
            case UserFolderKind::Pictures:
            case UserFolderKind::Videos:
                return true;
            default:
                return false;
        }
    }

    // The picture of a well-known folder, in the folder tree and in the
    // listing alike: a file in media/icons.
    inline const char* UserFolderIconFile(UserFolderKind kind) {
        switch (kind) {
            case UserFolderKind::Desktop:   return "user-desktop.svg";
            case UserFolderKind::Documents: return "folder-documents.svg";
            case UserFolderKind::Downloads: return "folder-download.svg";
            case UserFolderKind::Music:     return "folder-music.svg";
            case UserFolderKind::Pictures:  return "folder-images.svg";
            case UserFolderKind::Videos:    return "folder-videos.svg";
            default:                        return "folder-brown.svg";
        }
    }

    // The paths of the main folders, where the platform puts them: a
    // Documents moved into OneDrive is listed by its real path. One that
    // resolves to the home folder itself is left out.
    inline std::vector<std::string> FilerHomeMainFolders(const std::string& home) {
        const auto normal = [](const std::string& utf8) {
            std::filesystem::path p = PathFromUtf8(utf8).lexically_normal();
            if (!p.has_filename() && p.has_relative_path()) p = p.parent_path();
            return p;
        };
        std::vector<std::string> folders;
        for (const UserFolderInfo& folder : GetWellKnownUserFolders())
            if (IsFilerHomeMainFolder(folder.kind) && normal(folder.path) != normal(home))
                folders.push_back(folder.path);
        return folders;
    }

    // Where UltraFiler keeps its settings; empty when the environment names
    // no home for the settings folder.
    inline std::filesystem::path FilerSettingsFile() {
        const std::filesystem::path shared = UltraCanvasSettingsFolder();
        if (shared.empty()) return {};
        return shared / "UltraFiler" / "config.ini";
    }

    // UltraFiler's "display.home.content": true for the main folders alone.
    // The platform's default where the file, or the line in it, is not there.
    inline bool FilerHomeShowsMainFoldersOnly(const std::filesystem::path& file = FilerSettingsFile()) {
        bool mainOnly = kFilerHomeMainFoldersOnlyDefault;
        if (file.empty()) return mainOnly;
        std::ifstream in(file);
        if (!in.is_open()) return mainOnly;
        const auto trimmed = [](const std::string& text) {
            const char* blanks = " \t\r";
            const size_t from = text.find_first_not_of(blanks);
            if (from == std::string::npos) return std::string();
            return text.substr(from, text.find_last_not_of(blanks) - from + 1);
        };
        std::string line;
        while (std::getline(in, line)) {
            const size_t equals = line.find('=');
            if (equals == std::string::npos) continue;
            if (trimmed(line.substr(0, equals)) != "display.home.content") continue;
            mainOnly = trimmed(line.substr(equals + 1)) == "predefined";
        }
        return mainOnly;
    }

}  // namespace UltraCanvas

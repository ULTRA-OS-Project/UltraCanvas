// include/UltraCanvasFolderAccess.h
// Folders the user picked, kept reachable from one launch to the next.
//
// On iOS an app sees its own container and nothing else. A folder elsewhere -
// in iCloud Drive, On My iPhone outside the app, another app's documents, a
// server the Files app knows - is reachable only through the document picker
// (UltraCanvasNativeDialogs::SelectFolder), and only until the app quits.
// Remember keeps that access as a security-scoped bookmark, and Restore opens
// it again at the next start, so a path such a folder had can be listed, read
// and written as any other.
//
// Everywhere else a folder is reachable by its path alone: Supported() is
// false, Remember answers false and Restore an empty list, and nothing is
// stored.
//
//     const std::string path = UltraCanvasNativeDialogs::SelectFolder();
//     if (!path.empty() && FolderAccess::Remember(path)) places.push_back(path);
//     ...
//     for (const std::string& path : FolderAccess::Restore()) places.push_back(path);
//
// The bookmarks are the program's own state (iOS: its user defaults), never a
// file the user sees. All calls belong on the UI thread.
//
// Version: 1.0.0
// Last Modified: 2026-12-10
// Author: UltraCanvas Framework
#pragma once

#include <string>
#include <vector>

namespace UltraCanvas {
namespace FolderAccess {

    // True where a picked folder is reachable only through what the picker
    // granted (iOS), so remembering it means something.
    bool Supported();

    // Keeps the access to `path` - a folder SelectFolder returned during
    // this launch - for the launches after it. Remembering one again is
    // harmless. False when the system refused a bookmark (the folder stays
    // reachable until the app quits) or where nothing needs one.
    bool Remember(const std::string& path);

    // Stops keeping `path`, and ends the access this launch had to it.
    void Forget(const std::string& path);

    // The remembered folders, in the order they were remembered, each with
    // its access opened again and under the path it has now (a folder
    // renamed or moved in the Files app comes back under its new one). A
    // bookmark that no longer leads anywhere - the folder deleted, its
    // provider removed - is forgotten. The first call opens them; later ones
    // answer from what is open.
    std::vector<std::string> Restore();

} // namespace FolderAccess
} // namespace UltraCanvas

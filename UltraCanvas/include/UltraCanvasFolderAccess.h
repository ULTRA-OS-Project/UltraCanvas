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
// file the user sees. Remember, Forget, Restore and Download belong on the UI
// thread; the cloud-file calls below say where they may run.
//
// Files a cloud provider has not put on the device. iCloud keeps a file it
// has not downloaded as a hidden stand-in, ".Report.pdf.icloud";
// ReadCloudPlaceholder reads one as the file it stands for (a file display
// lists it under its own name), NeedsDownload says whether a path is such a
// file, and Download fetches it - through a coordinated read, which makes
// iCloud or any other provider (a server the Files app knows) deliver it.
//
//     if (FolderAccess::NeedsDownload(path)) {
//         FolderAccess::Download(path, [path](bool ok, const std::string& why) {
//             if (ok) Open(path); else Report(why);
//         });
//     }
//
// A worker that copies files - which may not be on the device either - waits
// for each one with DownloadNow, which the operation's Cancel can stop.
//
// Version: 1.2.0 - DownloadNow: a worker thread waits for a file to arrive (copy, move);
//                  CloudPlaceholderPath: the stand-in's path for a file's
// Version: 1.1.0 - ReadCloudPlaceholder, NeedsDownload, Download: iCloud files not on the device
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <functional>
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

    // An iCloud placeholder - a hidden ".<name>.icloud" file, the stand-in
    // iCloud keeps for a file it has not downloaded - read as what it stands
    // for: true with the file's name and size (from the placeholder's
    // property list, else the name from the file name and a size of 0).
    // False for any other file. Reads the file; no Apple API, so it answers
    // on every platform (a Mac disk copied elsewhere carries them too).
    bool ReadCloudPlaceholder(const std::string& placeholderPath,
                              std::string& name, uint64_t& size);

    // The stand-in iCloud would keep for the file `path` while it is not on
    // the device: ".<name>.icloud" in the same folder. Only the path - it may
    // not exist. Every platform, any thread.
    std::string CloudPlaceholderPath(const std::string& path);

    // Is `path` a file a cloud provider keeps elsewhere and has not put on
    // this device - its placeholder beside it, or a provider that says it is
    // not downloaded? Always false where Download has nothing to do. Any
    // thread.
    bool NeedsDownload(const std::string& path);

    // Fetches `path` to the device, off the UI thread. `done` runs on the UI
    // thread: true once the file can be read, or false and why (offline, the
    // provider refused, five minutes without an answer). Where nothing needs
    // downloading `done` runs at once with true.
    void Download(const std::string& path,
                  std::function<void(bool ok, const std::string& error)> done);

    // Download for a worker thread - never the UI thread, which it would hold
    // up: fetches `path` and returns once it is here (true) or could not come
    // (false, and `error` says why). `cancelled`, asked a few times a second
    // while it waits, stops it early when it answers true (the operation's
    // Cancel); five minutes without an answer stop it too. Where nothing
    // needs downloading it returns true at once.
    bool DownloadNow(const std::string& path, std::string& error,
                     const std::function<bool()>& cancelled = {});

} // namespace FolderAccess
} // namespace UltraCanvas

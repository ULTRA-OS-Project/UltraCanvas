// OS/WASM/UltraCanvasWASMFileLoader.h
// The browser's side of UltraCanvasFileLoader's file dialogs, for the core's
// UltraCanvasFileLoader.cpp under __EMSCRIPTEN__ (an internal header: an
// application calls the loader, never this).
//
// A page cannot hand a path on the visitor's disk to the program, nor take
// one back, so the dialogs work with copies in the virtual file system:
//
//   Open      the browser's file picker; each picked file is copied to
//             /tmp/picked/<n>/<its name> and that path is what the dialog
//             answers. The application reads it as any file.
//   Save      asks for a file name (the application's input dialog: the
//             browser's prompt with native dialogs, the framework's without)
//             and answers /tmp/downloads/<n>/<that name>. When the
//             application has written the file there, the browser downloads
//             it under that name - the visitor's "save to disk". The loader
//             asks for a picture's save settings in between (AskSaveSettings);
//             nothing is written, and so downloaded, when they are cancelled.
//
// Every path either dialog hands out stays watched for the page's life: each
// time the application writes the file again - Save after Save As, or Save
// on a picked file - the new contents are downloaded again. A write counts
// once the file's size and time have held still for one look (twice a
// second), so a file written in pieces is downloaded whole.
//
// Select Folder has no browser road and still reports Cancel.
// Version: 1.0.1 - says where a picture's save settings are asked for
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasFileLoader.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace WASMFileDialogs {

    // The browser's file picker for `opts` (its filters become the picker's
    // accepted types). `onResult` gets OK and the copies' paths, or Cancel
    // and none, later - from the browser's main thread between frames.
    void Open(const FileDialogOptions& opts, bool multiple,
              std::function<void(DialogResult, const std::vector<std::string>&)> onResult);

    // Asks for the name to save under and answers the path to write it to,
    // as above. Cancel when the visitor dismisses the question or gives no
    // name.
    void Save(const FileDialogOptions& opts,
              std::function<void(DialogResult, const std::string&)> onResult);

    // The download name the Save question suggests for `opts`: its default
    // file name's last component, "Untitled" when it has none, with the
    // extension of the type that name has (or of the first type offered)
    // and else opts.defaultExtension. Exposed for the tests.
    std::string SuggestedName(const FileDialogOptions& opts);

    // The name typed, made into the download's name for `opts`: path
    // separators taken out, the extension of an offered type kept, and else
    // the suggested type's added (ApplySaveExtension, then
    // ApplyDefaultExtension). Empty when nothing usable is left.
    std::string DownloadName(const std::string& typed, const FileDialogOptions& opts);

} // namespace WASMFileDialogs
} // namespace UltraCanvas

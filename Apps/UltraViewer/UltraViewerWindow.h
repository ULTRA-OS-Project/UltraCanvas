// Apps/UltraViewer/UltraViewerWindow.h
// UltraViewer - universal media viewer main window: one full-window
// UltraCanvasMediaViewer, which brings its own folder breadcrumb, toolbar
// rows (open / navigation / slideshow / zoom / rotate / adjust / save),
// adjustments panel, display views for every media kind and the bottom info
// bar. The window merely hosts it and feeds it the paths from the command
// line (or drag & drop, which the viewer widget handles itself).
//
// Media kinds displayed, all through the viewer widget:
//   - bitmaps and vector graphics (JPEG/PNG/WebP/AVIF/HEIC/SVG/… via the
//     image pipeline)
//   - video and audio with full player transport controls (play / pause /
//     seek / scrub / volume) through UltraCanvasVideoPlayerElement /
//     UltraCanvasAudioPlayerElement
//   - documents (PDF via MuPDF)
//   - e-books (EPUB / FB2 / MOBI / AZW) in the reading widget
//   - spreadsheets (ODS / CSV / TSV)
//   - 3D models (STL)
//   - text / source / markdown
//   - UltraCanvas Document containers (*.ucd): embedded preview thumbnail +
//     container details until the UCD v2 engine lands
// Version: 1.4.0 - ShownSoundLength: the same question for a sound
// Version: 1.3.0 - ShownImageSize: the picture on show and its size (MobilePC's emulator test
//                  asks it after handing UltraViewer a picture)
// Version: 1.2.0 - ShowSettings: the gear in the info bar opens UltraViewer's settings
//                  (how long before Unlock's passwords are forgotten), kept in
//                  UltraViewerSettings
// Version: 1.1.0 - ShowPaths / BringForward: a second start's files are shown
//                  in this window, which comes to the front
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraViewerSettings.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraViewerWindow {
public:
    // Creates the window and the media viewer, then opens `paths`:
    // none  -> empty viewer (use the Open button or drop files onto it)
    // one   -> a folder browses that folder; a file browses its folder with
    //          the file shown first
    // many  -> exactly those files as the playlist (folders are expanded)
    bool Initialize(const std::vector<std::string>& paths);
    void Show();

    // Shows `paths` in place of what the viewer shows now, by the same rule
    // as Initialize (and a drop on the viewer); empty does nothing. A viewer
    // holds nothing unsaved - its adjustments are a view of the file, which
    // Open and a drop replace the same way - so nothing is asked first.
    void ShowPaths(const std::vector<std::string>& paths);
    // Restores the window when minimised and raises it with the keyboard focus.
    void BringForward();
    // Whether the viewer shows `path` as a picture it has decoded, and the
    // picture's size in pixels. False while it is still loading, and for a
    // file it could not read or that is not a picture. A host that started
    // UltraViewer with a picture asks this until it holds - MobilePC logs the
    // answer, and its emulator test waits for that line.
    bool ShownImageSize(const std::string& path, int& width, int& height) const;
    // The same for a sound: whether the viewer shows `path` as one it could
    // open, and its length in seconds.
    bool ShownSoundLength(const std::string& path, double& seconds) const;

    // The settings dialog, over the window: how long the viewer may be left
    // alone before it forgets the passwords Unlock was given. A choice
    // applies at once and is saved; Close only closes.
    void ShowSettings();

private:
    // What the settings say, on the viewer.
    void ApplySettings();

    std::shared_ptr<UltraCanvasWindow>      window;
    std::shared_ptr<UltraCanvasMediaViewer> viewer;
    UltraViewerSettings                     settings;
};

} // namespace UltraCanvas

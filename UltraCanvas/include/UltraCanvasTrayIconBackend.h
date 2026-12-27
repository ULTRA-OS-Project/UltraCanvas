// include/UltraCanvasTrayIconBackend.h
// Internal contract between UltraCanvasTrayIcon and its per-platform
// backend. Applications include UltraCanvasTrayIcon.h instead; this header
// exists so OS/<Platform>/UltraCanvas*TrayIcon.* and the shared core in
// core/UltraCanvasTrayIcon.cpp agree on one set of entry points.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASTRAYICONBACKEND_H
#define ULTRACANVASTRAYICONBACKEND_H

#include <functional>
#include <string>
#include <vector>

// A platform has a native backend when its OS/<Platform> file is compiled
// in; everything else links the fallback in core/UltraCanvasTrayIcon.cpp,
// which shows nothing and says so.
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__FreeBSD__) || \
    defined(__OpenBSD__) || defined(__NetBSD__) || defined(_WIN32)
    #define ULTRACANVAS_TRAYICON_NATIVE 1
#elif defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_OSX
        #define ULTRACANVAS_TRAYICON_NATIVE 1
    #endif
#endif

namespace UltraCanvas {
namespace TrayIconBackend {

    // What the icon is: everything a backend shows, as plain data - the menu
    // without its callbacks, which stay with the shared core.
    struct MenuLine {
        std::string label;
        bool enabled = true;
        bool checkable = false;
        bool checked = false;
        bool separator = false;
    };
    struct Description {
        std::string id;         // the program's name
        std::string iconFile;   // a picture file, UTF-8
        std::string tooltip;
        std::vector<MenuLine> menu;
    };

    // What happened to it, from any thread: a click (`menuIndex` -1) or
    // menu line `menuIndex` chosen. The shared core takes it to the UI thread.
    using EventCallback = std::function<void(int menuIndex)>;

    struct Native;   // a backend's own state, one per shown icon

    // The icon on the screen, or nullptr with `error` set.
    Native* Create(const Description& description, EventCallback onEvent, std::string& error);
    // A changed tooltip, picture or menu. `iconChanged`: the file is another
    // (or was rewritten), so the picture is read again.
    void Update(Native* native, const Description& description, bool iconChanged);
    // Takes it away; no event arrives once this returns.
    void Destroy(Native* native);
    bool Available(std::string& reason);

} // namespace TrayIconBackend
} // namespace UltraCanvas

#endif // ULTRACANVASTRAYICONBACKEND_H

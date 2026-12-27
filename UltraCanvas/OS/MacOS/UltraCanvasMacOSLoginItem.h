// OS/MacOS/UltraCanvasMacOSLoginItem.h
// The application itself as the system's login item, SMAppService's
// mainAppService (macOS 13+): UltraCanvasLaunchAtLogin's backend in the
// macOS App Sandbox (UltraCanvasMacOSLaunchAtLogin.cpp). Not for callers.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include <string>

namespace UltraCanvas {
namespace MacOSLoginItem {

    // Whether this macOS has SMAppService (13 and later, and an SDK with it).
    bool Available();

    // Whether the application is a login item the person has allowed.
    bool IsEnabled();

    // Makes the application a login item, or takes it out of the list. When
    // the person switched it off in System Settings before, macOS asks them
    // there again: the Login Items page is opened, and true is returned - the
    // item is then on once they allow it. False with the system's reason in
    // `error` when macOS refused.
    bool Set(bool enabled, std::string& error);

} // namespace MacOSLoginItem
} // namespace UltraCanvas

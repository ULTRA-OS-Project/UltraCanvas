// OS/Linux/UltraCanvasLinuxLauncherEntry.h
// INTERNAL: the number on the application's icon in a Linux panel or dock -
// UltraCanvasWindowBase::SetBadgeCount on X11 and on Wayland. Linux has no
// badge of its own; what the panels read is the Unity launcher API: the
// signal com.canonical.Unity.LauncherEntry.Update on the session bus, which
// names the application by its desktop entry ("application://ChatCube.desktop")
// and carries "count" and "count-visible". KDE Plasma's task manager, the
// GNOME Dash to Dock / Ubuntu Dock, Plank, Latte and elementary's dock show
// it on the application's icon; a panel without it shows nothing (the
// window's title still says the number where the application puts it
// there). The number belongs to the application, not to one window - as
// the Dock's on macOS - so any of its windows sets it. Not a public header.
// Version: 1.1.0 - SessionBusAvailable
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#pragma once

#include <string>

namespace UltraCanvas {
namespace LinuxLauncherEntry {

    // The desktop entry the panels know the application by, as a file name
    // ("ChatCube.desktop"): $FLATPAK_ID.desktop inside a Flatpak; else the
    // entry named after the application ("<appName>.desktop", or in lower
    // case) in the applications folders of $XDG_DATA_HOME and
    // $XDG_DATA_DIRS; else the entry there whose StartupWMClass= is the
    // application's name (the window's WM_CLASS); else "<appName>.desktop".
    // Found once and kept.
    std::string DesktopFileId(const std::string& appName);

    // Shows `count` on the application's icon; 0 or less takes it away.
    // Sends only when the number changes. Without a session bus (no
    // DBUS_SESSION_BUS_ADDRESS and no $XDG_RUNTIME_DIR/bus) it does nothing -
    // GIO would otherwise try to start one.
    void SetCount(const std::string& appName, int count);

    // Whether there is a session bus to ask, without starting one.
    bool SessionBusAvailable();

} // namespace LinuxLauncherEntry
} // namespace UltraCanvas

// Apps/UltraDesktop/ui/UltraDesktopAppProperties.h
// An application's Properties, from the Apps window's right-click menu: what
// it is and where it is defined - its program, the shortcut or desktop entry
// it was read from, the command, the folder it starts in, its categories -
// with a button that opens the folder it is in, and how it starts: as
// administrator (Windows: the UAC prompt; Linux: pkexec) and, on Windows, in a
// compatibility mode (Windows 95 ... Windows 8, handed to the program as
// __COMPAT_LAYER for its start alone; the registry is not touched).
// UltraCanvasDesktopShell::LaunchApplication starts it that way
// (DesktopLaunchOptions); the desktop keeps the choice
// (DesktopSettings::appStartOptions).
//
// The window's elements, for a test: "appProps:name", "appProps:program",
// "appProps:shortcut", "appProps:entryFile", "appProps:command",
// "appProps:folder", "appProps:categories" (each row only where the entry
// has it), "appProps:openLocation", "appProps:admin", "appProps:compat" (the
// checkbox) and "appProps:compatMode" (its list; both only where
// CompatibilityModes() has any), "appProps:ok", "appProps:cancel".
// Version: 1.0.0
// Last Modified: 2026-12-13
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraDesktop {

struct AppPropertiesRequest {
    UltraCanvas::UCDesktopEntry entry;
    // How it starts now.
    UltraCanvas::DesktopLaunchOptions options;
    // Dropped on the Apps window by the person (DesktopSettings::addedApps),
    // not installed: the type row says so.
    bool added = false;
    // OK with the options chosen; Cancel calls nothing.
    std::function<void(const UltraCanvas::DesktopLaunchOptions&)> onSave;
};

// Opens the Properties window over `parent` and returns it (null when no
// window could be made). The caller keeps it while it wants to find it again;
// closing it is the window's own business.
std::shared_ptr<UltraCanvas::UltraCanvasWindow> ShowAppProperties(UltraCanvas::UltraCanvasWindowBase* parent,
                                                                  const AppPropertiesRequest& request);

// The folder Properties' "Open file location" opens: the shortcut's or the
// desktop entry's, else the program's. "" when the entry names no file (a
// Microsoft Store application).
std::string AppLocationFolder(const UltraCanvas::UCDesktopEntry& entry);

} // namespace UltraDesktop

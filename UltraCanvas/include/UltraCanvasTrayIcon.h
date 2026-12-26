// include/UltraCanvasTrayIcon.h
// A program's own icon in the system's notification area - the tray at the
// end of the taskbar on Windows, the menu bar's right end on macOS, the
// StatusNotifierItem area of KDE, Xfce, Cinnamon, MATE, UltraDesktop and
// GNOME with the AppIndicator extension on Linux - with a tooltip, a menu
// and a click that brings the program forward.
//
// It is the program's side of what UltraCanvasTrayHost (UltraCanvasDesktopShell.h)
// is the desktop's side of: a program that keeps running without a window
// (UltraClipboard in the background) shows that it runs, and how to reach
// or end it, here.
//
// doc-check: UltraCanvas::UltraCanvasApplication app;
// doc-check: void ShowMainWindow();
// doc-check: void SetRecording(bool on);
// doc-check: example
//   UltraCanvas::UltraCanvasTrayIcon tray;
//   tray.onActivate = []() { ShowMainWindow(); };   // a left click (Windows, Linux)
//   tray.SetMenu({UltraCanvas::TrayMenuEntry::Item("Open", []() { ShowMainWindow(); }),
//                 UltraCanvas::TrayMenuEntry::Separator(),
//                 UltraCanvas::TrayMenuEntry::Check("Recording", true, []() { SetRecording(false); }),
//                 UltraCanvas::TrayMenuEntry::Item("Quit", [&app]() { app.RequestExit(); })});
//   std::string why;
//   if (!tray.Show("UltraClipboard", "media/appicon/UltraClipboard.png", "UltraClipboard", &why)) {
//       // no notification area on this desktop: `why` says so; the program carries on without
//   }
//
// What each system does with it:
//   - Linux and the BSDs: a StatusNotifierItem on the D-Bus session bus,
//     with its menu as a com.canonical.dbusmenu - the protocol KDE wrote and
//     libappindicator and Qt's QSystemTrayIcon speak. The desktop draws the
//     menu from the entries handed over. Show() fails where no desktop hosts
//     such icons (no org.kde.StatusNotifierWatcher on the bus: GNOME without
//     the AppIndicator extension, a bare window manager); a host that starts
//     later - or a desktop that restarts - gets the icon again by itself.
//     The bus is served on a thread of the icon's own.
//   - Windows: Shell_NotifyIcon, with the menu as a pop-up menu on a right
//     click. Explorer starting again (TaskbarCreated) puts the icon back.
//   - macOS: an NSStatusItem in the menu bar. A click opens the menu, as
//     every menu-bar item does, so onActivate is never called there: give
//     the menu an entry that does the same.
//   - Elsewhere (Android, iOS, WebAssembly): Show() fails and says so.
//
// The callbacks - onActivate and every entry's onSelect - run on the UI
// thread (UltraCanvasApplicationBase::PostToUIThread), never during a call
// of this class and never after it is destroyed. Without an application
// they run on the thread that serves the icon. Call the methods from the UI
// thread.
// Version: 1.0.0 - the icon, its tooltip, its menu (items, check marks, separators) and its click
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASTRAYICON_H
#define ULTRACANVASTRAYICON_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// One line of the icon's menu.
struct TrayMenuEntry {
    std::string label;                 // the text, as it reads (no mnemonic marks)
    std::function<void()> onSelect;    // when it is chosen; on the UI thread
    bool enabled = true;
    bool checkable = false;            // shows a check mark, `checked` or not
    bool checked = false;
    bool separator = false;            // a line; everything else is ignored

    static TrayMenuEntry Item(const std::string& label, std::function<void()> onSelect, bool enabled = true);
    static TrayMenuEntry Check(const std::string& label, bool checked, std::function<void()> onSelect);
    static TrayMenuEntry Separator();
};

struct TrayIconState;   // the shared core's, in core/UltraCanvasTrayIcon.cpp

class UltraCanvasTrayIcon {
public:
    UltraCanvasTrayIcon();
    ~UltraCanvasTrayIcon();   // takes the icon away
    UltraCanvasTrayIcon(const UltraCanvasTrayIcon&) = delete;
    UltraCanvasTrayIcon& operator=(const UltraCanvasTrayIcon&) = delete;

    // Puts the icon in the notification area. `id` names the program (its
    // name: "UltraClipboard"); `iconFile` is a picture (PNG), drawn at the
    // sizes the system asks for; `tooltip` is what resting the pointer on it
    // shows. False, with the reason in `error`, where the system shows no
    // such icons now. Calling it again while shown changes the picture and
    // the tooltip.
    bool Show(const std::string& id, const std::string& iconFile, const std::string& tooltip,
              std::string* error = nullptr);
    // Takes it away again. Safe when not shown.
    void Hide();
    bool IsShown() const;

    // While shown or before: the next Show uses them.
    void SetTooltip(const std::string& tooltip);
    void SetMenu(std::vector<TrayMenuEntry> menu);

    // A left click on the icon (a double-click is two); Windows and Linux.
    std::function<void()> onActivate;

    // Whether this system has a notification area to show an icon in, as
    // far as can be told without showing one; `reason` says why not.
    static bool IsAvailable(std::string* reason = nullptr);

private:
    std::shared_ptr<TrayIconState> state;
};

} // namespace UltraCanvas

#endif // ULTRACANVASTRAYICON_H

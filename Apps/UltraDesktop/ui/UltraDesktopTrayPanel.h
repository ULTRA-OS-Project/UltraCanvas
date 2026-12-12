// Apps/UltraDesktop/ui/UltraDesktopTrayPanel.h
// The panel behind the info bar's "Other" button: the other programs' tray
// icons. A program's icon is not on the bar by itself - a dozen programs
// would fill it - but waits here, one row each: a click on the row is a
// click on the icon, a right click opens the program's menu, and the
// switch "On the bar" gives the icon a place of its own on the info bar
// (DesktopSettings::trayOnBar) or takes it back. What the icons are and
// what a click does is the caller's (UltraDesktopWindow::OpenTrayPanel);
// this class only shows them.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPopupPanel.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasContainer;
}

namespace UltraDesktop {

struct TrayPanelEntry {
    std::string id;         // the icon's, for a click (DesktopTrayIcon::id)
    std::string program;    // what the choice is kept by (DesktopSettings::TrayProgram)
    std::string name;       // shown: the program's name
    std::string detail;     // the icon's tooltip, the row's
    std::string iconFile;   // "" for a program without a picture
    bool onBar = false;
};

struct TrayPanelHooks {
    // All on the UI thread.
    std::function<std::vector<TrayPanelEntry>()> list;
    std::function<void(const std::string& id)> click;       // the left click; the panel has closed
    std::function<void(const std::string& id)> menu;        // the right click; the panel has closed
    std::function<void(const std::string& program, bool onBar)> setOnBar;
};

class UltraDesktopTrayPanel : public UltraDesktopPopupPanel {
public:
    explicit UltraDesktopTrayPanel(TrayPanelHooks hooks);

    // The icons changed: the rows again, while the panel is open. It closes
    // itself when none is left.
    void Refresh();

protected:
    void Build(UltraCanvas::UltraCanvasWindow& window) override;
    void Unbuild() override;

private:
    void Later(std::function<void()> task);

    TrayPanelHooks hooks_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> list_;
    std::string shown_;     // what the rows show: built again only when it changed
};

} // namespace UltraDesktop

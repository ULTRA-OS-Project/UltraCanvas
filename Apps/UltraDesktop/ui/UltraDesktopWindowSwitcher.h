// Apps/UltraDesktop/ui/UltraDesktopWindowSwitcher.h
// The overview Alt+Tab opens: every open window of the virtual desktop in
// view as a tile - its icon and title over a picture of it - in the middle
// of the screen, the most recently used first. Each further Tab with Alt held
// moves to the next tile (Shift+Tab, the arrow keys: back and around);
// letting go of Alt brings the chosen window forward, as do Enter and a
// click on a tile; Escape and a click elsewhere close it and change nothing.
//
// The picture is live where the compositor draws one (UltraCanvasDesktopShell
// ::ShowWindowThumbnail: Windows' DWM, minimized windows included), else
// captured on a worker thread (CaptureWindowImage), else the application's
// icon. The overview is a window of its own that takes the keyboard focus -
// it has to see Alt go up; the desktop opens it from its Alt+Tab shortcut
// (UltraDesktopWindow::SwitchWindows), whose further presses arrive through
// Step. Alt+Tab is what it comes with: with another combination
// (SetShortcut) that one's key and modifiers do what Tab and Alt do here.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasKeyShortcut.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    struct UCEvent;
}

namespace UltraDesktop {

class UltraDesktopPanelWork;

struct SwitcherItem {
    uint64_t id = 0;
    std::string title;
    std::string iconFile;   // "" for none: the application's letter
    std::string letter;     // shown when there is no icon and no picture
    bool minimized = false;
};

class UltraDesktopWindowSwitcher {
public:
    UltraDesktopWindowSwitcher();
    ~UltraDesktopWindowSwitcher();
    UltraDesktopWindowSwitcher(const UltraDesktopWindowSwitcher&) = delete;
    UltraDesktopWindowSwitcher& operator=(const UltraDesktopWindowSwitcher&) = delete;

    // Opens the overview of `items` with `selected` chosen, in the middle of
    // `area` (the desktop's monitor, screen pixels). `scale`: physical
    // pixels per logical pixel. An open overview is replaced.
    void Show(const std::vector<SwitcherItem>& items, int selected, int areaX, int areaY, int areaW, int areaH,
              float scale);
    // Alt+Tab again (+1) or Alt+Shift+Tab (-1): the next tile, round.
    void Step(int delta);
    // The combination that opens it, for the next Show: its key steps on, and
    // letting go of its Super, Ctrl or Alt chooses. One that has none of them
    // (F12, or Super alone) leaves the overview open until Enter or a click.
    void SetShortcut(const UltraCanvas::KeyShortcut& shortcut) { shortcut_ = shortcut; }
    void Close();
    bool IsOpen() const { return window_ != nullptr; }

    // A window was chosen: bring it forward. The overview has closed.
    std::function<void(uint64_t windowId)> onChoose;

private:
    struct Tile {
        SwitcherItem item;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> box;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> frame;   // where the picture goes
        std::shared_ptr<UltraCanvas::UltraCanvasImageElement> picture;
        uint64_t thumbnail = 0;   // a live compositor thumbnail in the frame, 0 for none
    };
    bool OnEvent(const UltraCanvas::UCEvent& event);
    void Select(int index);
    int TileAt(float x, float y) const;
    void PlacePictures();
    void HideThumbnails();
    // Closes the overview after the event in hand, then brings the chosen
    // window forward (`choose`) or not.
    void Finish(bool choose);
    bool HoldsOpen(UltraCanvas::UCKeys key) const;   // a modifier of the shortcut

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::vector<Tile> tiles_;
    int selected_ = -1;
    UltraCanvas::KeyShortcut shortcut_ = UltraCanvas::KeyShortcut::Parse("Alt+Tab");
    bool focused_ = false;      // it had the focus: losing it closes it
    bool finishing_ = false;
    bool picturesPlaced_ = false;
    // Work that finishes after the overview closed (or was replaced) is
    // dropped: each Show starts a new generation.
    uint64_t generation_ = 0;
    // Expires with the overview: a timer it started can run out after it.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    std::unique_ptr<UltraDesktopPanelWork> work_;
};

} // namespace UltraDesktop

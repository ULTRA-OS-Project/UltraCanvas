// Apps/UltraDesktop/ui/UltraDesktopTaskbarDrops.h
// Files dropped on a button of the taskbar: the button under the drag is lit
// when its application opens files, and gets them when they are let go.
//
// It works through an event filter of the window the buttons are in (Watch):
// a drag over the window sends no enter or leave for its elements, so what is
// under the pointer now says which button is lit and which no longer is.
//
// Only files: a Save dialog's file icon (UltraCanvasFileDragIcon) has none
// and is for a folder, so no button is lit for it and none takes it.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraDesktop {

class UltraDesktopTaskbarDrops {
public:
    struct Target {
        // Whether the button's application opens files, asked when a drag
        // comes over it. One that does not stays unlit, and `open` is called
        // all the same: it says so.
        std::function<bool()> takesFiles;
        // The files that were dropped on it, as UTF-8 paths.
        std::function<void(const std::vector<std::string>&)> open;
    };

    // The button takes files from here on, for as long as it is there.
    void Add(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button, Target target);
    // The window the buttons are in. Once is enough, and again does nothing.
    void Watch(UltraCanvas::UltraCanvasWindowBase* window);

private:
    struct Entry {
        std::weak_ptr<UltraCanvas::UltraCanvasButton> button;
        Target target;
    };
    bool OnDrag(const UltraCanvas::UCEvent& event);
    void Light(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button);   // null: none

    std::map<const UltraCanvas::UltraCanvasUIElement*, Entry> targets_;
    std::vector<std::weak_ptr<UltraCanvas::UltraCanvasWindowBase>> watched_;
    const UltraCanvas::UltraCanvasUIElement* over_ = nullptr;   // the button the drag is over, compared only
    std::weak_ptr<UltraCanvas::UltraCanvasButton> lit_;
};

} // namespace UltraDesktop

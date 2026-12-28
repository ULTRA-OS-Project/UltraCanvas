// Apps/UltraSnip/ui/UltraSnipScreenChooser.h
// Which screen a whole-screen snip takes, when more than one monitor is
// connected: a small window over the frozen, dimmed screen with one panel a
// monitor - drawn as a monitor, a laptop or a tablet with its part of the
// capture on it, its number and its name under it - and All, the whole
// capture. A click, or the key of the number (A or Enter for All), chooses;
// Escape or closing the window gives up.
// Version: 0.2.0 - the screens as what they are, with their names (UltraCanvasScreenPicture.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraSnipCapture.h"

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
}

namespace UltraSnip {

class UltraSnipScreenChooser {
public:
    UltraSnipScreenChooser();
    ~UltraSnipScreenChooser();
    UltraSnipScreenChooser(const UltraSnipScreenChooser&) = delete;
    UltraSnipScreenChooser& operator=(const UltraSnipScreenChooser&) = delete;

    // Opens the panels for `screens` (ScreensInShot of `shot`) and All, at
    // the centre of the monitor the mouse pointer is on. False when the
    // window could not be made.
    bool Open(const UltraCanvas::DesktopScreenImage& shot, const std::vector<SnipScreen>& screens);
    void Close();
    bool IsOpen() const { return window_ != nullptr; }
    // Above the dimmed screen again, after a click on it raised that
    void Raise();

    // The choice: a monitor's rectangle, or the whole capture for All, in
    // the capture's pixels. Called with the window closed already; the
    // chooser may be destroyed from a task posted to the UI thread, not from
    // inside the callback.
    std::function<void(const UltraCanvas::Rect2Di&)> onChosen;
    std::function<void()> onCancelled;

private:
    void Choose(int index);   // -1: All
    void Cancel();
    bool OnKey(const UltraCanvas::UCEvent& event);
    void PlaceOnPointerScreen();

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasButton>> panels_;
    std::vector<SnipScreen> screens_;
    UltraCanvas::Rect2Di all_;
};

} // namespace UltraSnip

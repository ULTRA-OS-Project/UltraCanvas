// Apps/UltraDesktop/ui/UltraDesktopClockSettings.h
// The clock's settings window, which a right click on the toolbar's clock
// opens: on the left the clock as the bar shows it, larger, on the bar's own
// ground, with today in words under it; on the right every design as a small
// clock that keeps time, and under them the seconds, 12 or 24 hours, the name
// of the day and the date - the choices written as they will look today.
// Every change shows on the bar at once.
//
// The window's elements, for a test: "clockSet.preview" (the clock),
// "clockSet.today", "clockSet.designs" (the gallery), "clockSet.seconds",
// "clockSet.hours", "clockSet.weekday", "clockSet.date", "clockSet.reset",
// "clockSet.close".
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopSettings.h"
#include "UltraDesktopToolbarClock.h"

#include "UltraCanvasTimer.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>

namespace UltraCanvas {
class UltraCanvasContainer;
class UltraCanvasGalleryPicker;
class UltraCanvasLabel;
class UltraCanvasSegmentedControl;
class UltraCanvasSwitch;
class UltraCanvasUIElement;
class UltraCanvasWindowBase;
}

namespace UltraDesktop {

class UltraDesktopClockSettings {
public:
    ~UltraDesktopClockSettings();

    // On the monitor of `over`, the desktop's window. `place` and `colors`:
    // as the clock is on that screen's bar. `onChange` runs with the new
    // settings at every change.
    void Open(UltraCanvas::UltraCanvasWindowBase* over, const ClockSettings& settings, ClockPlace place,
              const ClockColors& colors, std::function<void(const ClockSettings&)> onChange);
    // To the front, and onto the monitor of `over` when it is on another.
    void Raise(UltraCanvas::UltraCanvasWindowBase* over = nullptr);
    void Close();
    bool IsOpen() const { return open_; }

private:
    bool open_ = false;
    bool filling_ = false;   // the controls are being set, nobody chose anything
    ClockSettings settings_;
    std::function<void(const ClockSettings&)> onChange_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::unique_ptr<UltraDesktopToolbarClock> preview_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> today_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> time_;
    std::shared_ptr<UltraCanvas::UltraCanvasGalleryPicker> designs_;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> seconds_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> hours_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> weekday_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> date_;
    UltraCanvas::TimerId timer_ = 0;
    long long ticked_ = -1;   // the second the small clocks last showed

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildPreview(ClockPlace place, const ClockColors& colors);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildChoices(const ClockColors& colors);
    // The controls as settings_ say.
    void Fill();
    void Changed();
    void Tick();
    void Forget();
};

} // namespace UltraDesktop

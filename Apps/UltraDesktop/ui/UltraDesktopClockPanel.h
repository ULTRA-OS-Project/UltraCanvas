// Apps/UltraDesktop/ui/UltraDesktopClockPanel.h
// The clock panel: what a click on the bar's clock opens - the time large,
// as an analog clock face and a digital one (both the framework's gauge
// element in its clock modes, which tick by themselves), today's date in
// words, and the month on the framework's calendar view with today marked.
// The face has the design, the seconds and the hours of the bar's clock
// (ClockSettings); a button opens the window that sets them. The time itself
// is the system's.
// Version: 0.2.0 - SetClock, onSettings; TodayInWords in UltraDesktopToolbarClock.h
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPopupPanel.h"
#include "UltraDesktopSettings.h"

#include <functional>

namespace UltraDesktop {

class UltraDesktopClockPanel : public UltraDesktopPopupPanel {
public:
    UltraDesktopClockPanel();
    // How the bar's clock looks; for the next Open.
    void SetClock(const ClockSettings& clock) { clock_ = clock; }
    // The "Clock settings..." button; the panel closes before it runs.
    std::function<void()> onSettings;

protected:
    void Build(UltraCanvas::UltraCanvasWindow& window) override;

private:
    ClockSettings clock_;
};

} // namespace UltraDesktop

// Apps/UltraDesktop/ui/UltraDesktopClockFace.h
// The clock card's designs beside the plain one, which is the framework's
// gauge as an analog clock (GaugeMode::AnalogClock):
//   "station"  a railway station's clock: a white dial with bars for the
//              hours and the minutes, broad hands and a red second hand;
//   "minimal"  no numbers: a thin ring with a mark at each quarter, two
//              round-ended hands, and the seconds as a dot on the ring;
//   "roman"    an ivory dial with Roman numerals and slender hands;
//   "digital"  the hours and the minutes on two tiles, as the desktop's
//              formats write a time (12 or 24 hours), the seconds as a line;
//   "rings"    the hours, minutes and seconds as three rings that fill, with
//              the time in the middle.
// Each fills the element, whatever its size, and keeps time by itself.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasTimer.h"
#include "UltraCanvasUIElement.h"

#include <string>
#include <utility>
#include <vector>

namespace UltraDesktop {

// Every design a clock card can have, the plain "classic" first: what the
// settings call it (DesktopWidget::display) and its name.
std::vector<std::pair<std::string, std::string>> ClockDesigns();

class ClockFace : public UltraCanvas::UltraCanvasUIElement {
public:
    ClockFace(const std::string& id, const std::string& design, float width, float height);
    ~ClockFace() override;

    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    std::string design_;
    UltraCanvas::TimerId timer_ = UltraCanvas::InvalidTimerId;
    int drawn_ = -1;   // the second of the day last drawn (the minute, without seconds)
};

} // namespace UltraDesktop

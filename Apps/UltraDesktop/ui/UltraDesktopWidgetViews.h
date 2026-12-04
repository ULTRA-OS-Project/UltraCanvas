// Apps/UltraDesktop/ui/UltraDesktopWidgetViews.h
// The pieces of the weather that the weather panel and the widget board both
// show, built from the framework's elements in the panels' colours
// (UltraDesktopPanelTheme): the reading now - the picture, the temperature
// large, the words and the details - and the days ahead, a row each. Also
// where the weather pictures are and what a day of the forecast is called.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopWidgetFeeds.h"

#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

// The picture for a WMO code: media/icons/weather/<WeatherIconName>.svg.
std::string WeatherIconPath(int code, bool day);

// "Today", "Tomorrow", or the short day name ("Fr") for "2026-12-04";
// `today` is today's date as the service writes it (the forecast's first day).
std::string ForecastDayName(const std::string& isoDate, const std::string& today);

// The reading now: the picture, "3°", "Overcast", "Feels like -1° · Wind 12 km/h · Humidity 81 %".
std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildWeatherNow(const std::string& id,
                                                                   const WeatherReport& report, float width,
                                                                   float pictureSize = 64.0f);
// The days ahead, at most `maxDays`: day, picture, the chance of rain, high / low.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildWeatherDays(const std::string& id,
                                                                    const WeatherReport& report, float width,
                                                                    size_t maxDays = 7);

// A text field in the panels' colours: inset, the edge, the accent when focused.
void StyleWidgetInput(UltraCanvas::UltraCanvasTextInput& input);

// A price as people read it, in their own number format: "189.84".
std::string FormatPrice(double value);
// "+1.25 (+0.66 %)", "-3.10 (-1.20 %)".
std::string FormatPriceChange(double change, double percent);

} // namespace UltraDesktop

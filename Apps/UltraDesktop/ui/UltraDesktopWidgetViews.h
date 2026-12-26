// Apps/UltraDesktop/ui/UltraDesktopWidgetViews.h
// The pieces of the weather that the weather panel and the widget board both
// show, built from the framework's elements in the panels' colours
// (UltraDesktopPanelTheme): the reading now - the picture, the temperature
// large, the words and the details - and the days ahead, a row each. Also
// where the weather pictures are and what a day of the forecast is called,
// the graph of a load the system monitor and the memory card draw, and the
// month of a stock index the board's indexes card draws, the scale of a map's
// colours, the years of the CO2 level and the pictures of the Earth, decoded.
// Version: 0.9.0 - PlaceSearchLanguage
// Version: 0.8.0 - PricePlaces: a price of less than one with four figures
// Version: 0.7.0 - EarthImage
// Version: 0.6.0 - BuildDayGraph over years, lines with gaps
// Version: 0.5.0 - BuildDayGraph: several lines over the same days (BuildIndexGraph is one);
//                  BuildColourScale; FormatMoment; prices of a few dollars with three places
// Version: 0.4.0 - BuildIndexGraph: a month of closes on the chart engine's line chart;
//                  FormatIndexLevel, FormatPercentChange, FormatDay
// Version: 0.3.0 - UsageGraph: several loads, a line each (the memory card)
// Version: 0.2.0 - UsageGraph: a load of 0..100 over the last readings
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopWidgetFeeds.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasUIElement.h"

#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

// A picture of the Earth (EarthPicture::bytes) to draw; nullptr when it cannot
// be read. The space around a globe, a very dark gray in the services' JPEGs,
// is black in it.
std::shared_ptr<UltraCanvas::UCImage> EarthImage(const EarthView& view, const std::string& bytes);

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

// A load of 0..100 over the last readings, oldest first, as a line with the
// area under it tinted, on the panels' inset ground with quarter lines. The
// newest reading is at the right edge; the readings fill from there, so a
// graph that has just started is short on the left, not stretched.
class UsageGraph : public UltraCanvas::UltraCanvasUIElement {
public:
    UsageGraph(const std::string& id, float width, float height, size_t capacity);
    void Show(const std::deque<double>& values);
    // Several loads on the one scale: a line each, later ones over earlier
    // ones, and no tint - areas would cover each other.
    struct Load {
        std::deque<double> values;
        UltraCanvas::Color color;
    };
    void Show(std::vector<Load> loads);
    void SetLineColor(const UltraCanvas::Color& color);   // of the one load
    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    std::vector<Load> loads_;
    size_t capacity_;
    UltraCanvas::Color line_;
};

// The language a place search answers in: the desktop's, "en" for none.
std::string PlaceSearchLanguage();

// A text field in the panels' colours: inset, the edge, the accent when focused.
void StyleWidgetInput(UltraCanvas::UltraCanvasTextInput& input);

// The decimals of a price: two, none from 1000 on, and below one as many as
// show four of its figures ("0.8173", "0.05022").
int PricePlaces(double price);
// A price as people read it, in their own number format: "189.84".
std::string FormatPrice(double value);
// "+1.25 (+0.66 %)", "-3.10 (-1.20 %)".
std::string FormatPriceChange(double change, double percent, int places = 2);
// "+0.66 %", "-1.20 %".
std::string FormatPercentChange(double percent, int places = 2);
// An index's level or a commodity's price, always with two places:
// "6,932.05"; and the places a commodity needs, three below 20 (copper, gas).
std::string FormatIndexLevel(double value, int places = 2);
int CommodityPlaces(double price);
// "2026-12-04" as a date in the person's own format; any other text as it is.
std::string FormatDay(const std::string& isoDate);
// "2026-12-24T16:00:00Z" as a date and a time of day where the person is; a
// day alone as FormatDay.
std::string FormatMoment(const std::string& iso);

// Values over the same days, a line each, on `ground` (what lies behind the
// graph), with the levels at the left and the first, middle and last day
// below. The levels start near the lowest value, not at zero. Pointing
// anywhere over a day names it and each line's value, with `places` decimals.
// A "day" of four digits is a year: every fortieth and the last are named.
struct DayLine {
    std::string name;
    std::vector<double> values;   // one for each day; NaN, or none any more, where the line has none
    UltraCanvas::Color color;
};
std::shared_ptr<UltraCanvas::UltraCanvasUIElement> BuildDayGraph(const std::string& id,
                                                                 const std::vector<std::string>& isoDays,
                                                                 const std::vector<DayLine>& lines, float width,
                                                                 float height, const UltraCanvas::Color& ground,
                                                                 int places = 2);
// The colour of a graph's line: one for every index, as the day's change
// beside the name says up or down.
UltraCanvas::Color GraphLineColor();

// The closes of `quote` as a line over their days (BuildDayGraph): an index
// moves by a few percent in a month. Needs two closes.
std::shared_ptr<UltraCanvas::UltraCanvasUIElement> BuildIndexGraph(const std::string& id, const StockQuote& quote,
                                                                   const std::string& name, float width, float height,
                                                                   const UltraCanvas::Color& ground, int places = 2);

// What a map's colours mean: the colours in a row, evenly spaced, and the
// words for both ends (and the middle, when there are) under them.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildColourScale(const std::string& id,
                                                                    const std::vector<UltraCanvas::Color>& colours,
                                                                    const std::string& low, const std::string& middle,
                                                                    const std::string& high);

} // namespace UltraDesktop

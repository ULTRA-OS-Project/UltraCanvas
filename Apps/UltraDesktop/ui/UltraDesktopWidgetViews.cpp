// Apps/UltraDesktop/ui/UltraDesktopWidgetViews.cpp
// The weather's shared pieces. See the header.
// Version: 0.10.1 - the corners are the theme's
// Version: 0.10.0 - PlaceSearchLanguage
// Version: 0.9.0 - a price of less than one with four figures
// Version: 0.8.1 - as many decimals beside a graph's lines as tell them apart
// Version: 0.8.0 - a picture of the Earth, with the space around a globe black (EarthImage)
// Version: 0.7.0 - a text too long for its place is drawn smaller, not cut
// Version: 0.6.0 - a graph over years, lines with gaps; a graph of many days answers for the day
//                  pointed at, not for one beside it
// Version: 0.5.0 - several lines on one graph (BuildDayGraph), the scale of a map's colours
// Version: 0.4.0 - a stock index's month (BuildIndexGraph)
// Version: 0.3.0 - UsageGraph draws several loads, a line each
// Version: 0.2.0 - UsageGraph
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetViews.h"
#include "UltraDesktopCurrencies.h"   // RatePlaces
#include "UltraDesktopPanelTheme.h"

#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineLineChart.h"
#include "UltraCanvasConfig.h"   // GetResourcesDir
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtils.h"    // NormalizePath
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// 0 = Sunday for a Gregorian date (Sakamoto's method); -1 for a date that is not one.
int WeekdayOf(const std::string& isoDate) {
    if (isoDate.size() < 10 || isoDate[4] != '-' || isoDate[7] != '-') return -1;
    int y = std::atoi(isoDate.substr(0, 4).c_str());
    const int m = std::atoi(isoDate.substr(5, 2).c_str());
    const int d = std::atoi(isoDate.substr(8, 2).c_str());
    if (y < 1 || m < 1 || m > 12 || d < 1 || d > 31) return -1;
    static const int kOffsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + kOffsets[m - 1] + d) % 7;
}

std::string ShortDayName(int weekday) {
    switch (weekday) {
        case 0: return TrC("weekday", "Su");
        case 1: return TrC("weekday", "Mo");
        case 2: return TrC("weekday", "Tu");
        case 3: return TrC("weekday", "We");
        case 4: return TrC("weekday", "Th");
        case 5: return TrC("weekday", "Fr");
        default: return TrC("weekday", "Sa");
    }
}

std::shared_ptr<UltraCanvasLabel> TextLabel(const std::string& id, const std::string& text, float width,
                                            float height, float size, const Color& color) {
    auto label = CreateLabel(id, 0, 0, width, height, text);
    label->SetFontSize(size);
    // A text too long for its place in this language is smaller, not cut.
    label->SetMinFontSize(std::max(6.5f, size * 0.7f));
    label->SetTextColor(color);
    label->SetPadding(0);
    label->layoutItem.SetFlexShrink(0.0f);
    return label;
}

std::shared_ptr<UltraCanvasImageElement> Picture(const std::string& id, const std::string& path, float size) {
    auto picture = CreateImageElement(id, size, size);
    picture->SetElementSize(Size2Df(size, size));
    picture->SetFitMode(ImageFitMode::Contain);
    picture->LoadFromFile(path);
    picture->layoutItem.SetFlexShrink(0.0f);
    return picture;
}

// Closes by the day on the framework's line chart, at a card's size: small
// labels, three days named under the line instead of all of them, and a day
// that is pointed at anywhere over the plot, not only on the line.
class DayGraph : public UltraCanvasEngineLineChart {
public:
    DayGraph(const std::string& id, float width, float height)
        : UltraCanvasEngineLineChart(id, 0, 0, static_cast<int>(width), static_cast<int>(height)) {
        axisFontSize = 8.0f;
        targetTickCount = 4;
        tickLength = 3.0;
        tickLabelGap = 3.0;
        layoutItem.SetFlexShrink(0.0f);
    }

    // After the theme, which brings its own.
    void SetAxisInk(const Color& labels, const Color& rules) {
        axisLabelColor = labels;
        axisLineColor = rules;
        axisTickColor = rules;
    }

    void DescribeAxes(ChartAxisSet& axes) override {
        UltraCanvasEngineLineChart::DescribeAxes(axes);
        if (axes.Count() < 2) return;
        double lowest = std::numeric_limits<double>::max(), highest = std::numeric_limits<double>::lowest();
        for (const EngineLineSeries& line : GetSeries()) {
            for (double value : line.values) {
                if (std::isnan(value)) continue;
                lowest = std::min(lowest, value);
                highest = std::max(highest, value);
            }
        }
        if (lowest > highest) return;
        // The labels in the person's number format. A whole level needs no
        // decimals beside the line unless the levels lie close together.
        const bool close = highest - lowest < 10;
        // And as many decimals as tell the lines apart: a dirham moves
        // between 3.6725 and 3.6735 to the dollar, a yen is 0.0058 euros. The
        // lines are 1, 2 or 5 of a power of ten apart; the engine settles
        // where only after this, so a copy of the axis is asked.
        ChartAxis settled = axes.At(0);
        settled.Finalize();
        const std::vector<ChartTick> lineTicks = settled.GenerateTicks(targetTickCount);
        const double apart = lineTicks.size() < 2 ? 1 : std::fabs(lineTicks[1].value - lineTicks[0].value);
        const int decimals =
                apart > 0 ? std::clamp(static_cast<int>(std::ceil(-std::log10(apart) - 1e-6)), 2, 10) : 2;
        axes.At(0).formatter = [close, decimals](double value) {
            const bool whole = std::fabs(value - std::round(value)) < 1e-6;
            return UltraLocalisation::FormatNumber(value, whole && !close ? 0 : decimals);
        };
        axes.At(1).tickValues = named;
    }

    // Which days are named under the lines, and what pointing at each says.
    void SetDays(std::vector<double> namedDays, std::vector<std::string> dayTooltips) {
        named = std::move(namedDays);
        tooltips = std::move(dayTooltips);
    }

    void RenderChartContent(IRenderContext* ctx, const ChartEngineFrame& frame) override {
        UltraCanvasEngineLineChart::RenderChartContent(ctx, frame);
        if (!frame.axes || !frame.projection || frame.axes->Count() < 2 || tooltips.size() < 2) return;
        // Each day's whole column answers for it. The points' own regions,
        // which are wider than a day when there are many, lie under these.
        const double half = frame.plotArea.width / static_cast<double>(tooltips.size() - 1) / 2.0;
        for (size_t i = 0; i < tooltips.size(); ++i) {
            for (size_t s = 0; s < GetSeries().size(); ++s) {
                const std::vector<double>& values = GetSeries()[s].values;
                if (i >= values.size() || std::isnan(values[i])) continue;
                const Point2Dd at = frame.projection->ToScreen(ChartNormalizedPoint(
                        frame.axes->At(1).Normalize(static_cast<double>(i)), frame.axes->At(0).Normalize(values[i])));
                // The line chart's number for this point, so that it is the one marked.
                AddHitRegion(Rect2Dd(at.x - half, frame.plotArea.y, half * 2.0, frame.plotArea.height),
                             static_cast<int64_t>(s) * 1000000 + static_cast<int64_t>(i), tooltips[i]);
                break;
            }
        }
    }

private:
    std::vector<double> named;
    std::vector<std::string> tooltips;
};

} // namespace

std::string WeatherIconPath(int code, bool day) {
    return NormalizePath(GetResourcesDir() + "media/icons/weather/" + WeatherIconName(code, day) + ".svg");
}

std::string ForecastDayName(const std::string& isoDate, const std::string& today) {
    if (!today.empty() && isoDate == today) return Tr("Today");
    const int weekday = WeekdayOf(isoDate);
    const int todayWeekday = WeekdayOf(today);
    if (todayWeekday >= 0 && weekday == (todayWeekday + 1) % 7) return Tr("Tomorrow");
    return weekday >= 0 ? ShortDayName(weekday) : isoDate;
}

std::shared_ptr<UltraCanvasContainer> BuildWeatherNow(const std::string& id, const WeatherReport& report,
                                                      float width, float pictureSize) {
    const PanelPalette& colors = PanelColors();
    auto row = CreateContainer(id, 0, 0, 0, 0);
    row->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0.0f);
    row->AddChild(Picture(id + ".picture", WeatherIconPath(report.code, report.day), pictureSize));

    const float textWidth = std::max(60.0f, width - pictureSize - 12);
    auto texts = CreateContainer(id + ".texts", 0, 0, 0, 0);
    texts->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    texts->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    auto temperature = TextLabel(id + ".temperature", FormatTemperature(report.temperature), textWidth, 34, 24.0f,
                                 colors.text);
    temperature->SetFontWeight(FontWeight::Bold);
    texts->AddChild(temperature);
    texts->AddChild(TextLabel(id + ".words", WeatherWords(report.code), textWidth, 18, 11.0f, colors.text));
    std::string details = TrF("Feels like {0}", FormatTemperature(report.feelsLike));
    details += " \xC2\xB7 " + TrF("Wind {0} {1}", static_cast<long>(std::lround(report.wind)), report.windUnit);
    if (report.humidity >= 0) {
        details += " \xC2\xB7 " + TrF("Humidity {0}", UltraLocalisation::FormatPercent(report.humidity / 100.0, 0));
    }
    auto detail = TextLabel(id + ".details", details, textWidth, 30, 8.5f, colors.muted);
    detail->SetWrap(TextWrap::WrapWord);
    texts->AddChild(detail);
    row->AddChild(texts);
    return row;
}

std::shared_ptr<UltraCanvasContainer> BuildWeatherDays(const std::string& id, const WeatherReport& report,
                                                       float width, size_t maxDays) {
    const PanelPalette& colors = PanelColors();
    auto list = CreateContainer(id, 0, 0, 0, 0);
    list->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list->layoutItem.SetFlexShrink(0.0f);
    const std::string today = report.days.empty() ? std::string() : report.days.front().date;
    const float rangeWidth = 74;
    const float rainWidth = 46;
    const float nameWidth = std::max(40.0f, width - 26 - rangeWidth - rainWidth - 3 * 8 - 16);
    for (size_t i = 0; i < report.days.size() && i < maxDays; ++i) {
        const WeatherDay& day = report.days[i];
        const std::string rowId = id + ".day" + std::to_string(i);
        auto row = CreateContainer(rowId, 0, 0, 0, 30);
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(30));
        row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexShrink(0.0f);
        row->SetBackgroundColor(i == 0 ? colors.rowHighlighted : colors.row);
        row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
        row->SetPadding(2, 8);
        auto name = TextLabel(rowId + ".name", ForecastDayName(day.date, today), nameWidth, 20, 10.0f, colors.text);
        name->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
        name->SetTooltip(WeatherWords(day.code));
        row->AddChild(name);
        auto picture = Picture(rowId + ".picture", WeatherIconPath(day.code, true), 22);
        picture->SetTooltip(WeatherWords(day.code));
        row->AddChild(picture);
        auto rain = TextLabel(rowId + ".rain",
                              day.precipitationChance > 0
                                      ? UltraLocalisation::FormatPercent(day.precipitationChance / 100.0, 0)
                                      : std::string(),
                              rainWidth, 20, 8.5f, colors.link);
        rain->SetAlignment(TextAlignment::Right);
        rain->SetTooltip(Tr("Chance of rain or snow"));
        row->AddChild(rain);
        auto range = TextLabel(rowId + ".range", FormatTemperature(day.high) + " / " + FormatTemperature(day.low),
                               rangeWidth, 20, 10.0f, colors.text);
        range->SetAlignment(TextAlignment::Right);
        row->AddChild(range);
        list->AddChild(row);
    }
    return list;
}

UsageGraph::UsageGraph(const std::string& id, float width, float height, size_t capacity)
    : UltraCanvasUIElement(id, 0, 0, width, height), capacity_(std::max<size_t>(2, capacity)),
      line_(Color(64, 156, 255)) {
    layoutItem.SetFlexShrink(0.0f);
}

void UsageGraph::Show(const std::deque<double>& values) {
    Show(std::vector<Load>{{values, line_}});
}

void UsageGraph::Show(std::vector<Load> loads) {
    loads_ = std::move(loads);
    for (Load& load : loads_) {
        while (load.values.size() > capacity_) load.values.pop_front();
    }
    RequestRedraw();
}

void UsageGraph::SetLineColor(const Color& color) {
    line_ = color;
    if (loads_.size() == 1) loads_.front().color = color;
    RequestRedraw();
}

void UsageGraph::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    const double w = GetWidth();
    const double h = GetHeight();
    if (w <= 0 || h <= 0) return;
    const PanelPalette& colors = PanelColors();
    ctx->PushState();
    ctx->SetFillPaint(colors.inset);
    ctx->FillRoundedRectangle(Rect2Dd(0, 0, w, h), 6);
    ctx->SetStrokePaint(colors.edge);
    ctx->SetStrokeWidth(1.0);
    for (int i = 1; i < 4; ++i) {
        const double y = std::floor(h * i / 4.0) + 0.5;
        ctx->DrawLine(Point2Dd(0, y), Point2Dd(w, y));
    }
    // The newest at the right edge, one step per reading the graph keeps.
    const double step = (w - 2.0) / static_cast<double>(capacity_ - 1);
    const double top = 3.0;
    const bool alone = loads_.size() == 1;
    for (const Load& load : loads_) {
        if (load.values.empty()) continue;
        std::vector<Point2Dd> line;
        const size_t count = load.values.size();
        for (size_t i = 0; i < count; ++i) {
            const double x = w - 1.0 - static_cast<double>(count - 1 - i) * step;
            const double value = std::clamp(load.values[i], 0.0, 100.0);
            line.emplace_back(x, h - 1.0 - value / 100.0 * (h - top - 1.0));
        }
        if (line.size() == 1) line.insert(line.begin(), Point2Dd(line.front().x - step, line.front().y));
        if (alone) {
            std::vector<Point2Dd> area = line;
            area.emplace_back(line.back().x, h);
            area.emplace_back(line.front().x, h);
            ctx->SetFillPaint(Color(load.color.r, load.color.g, load.color.b, 56));
            ctx->FillLinePath(area);
        }
        ctx->SetStrokePaint(load.color);
        // Without a tint under it a line carries its colour by itself.
        ctx->SetStrokeWidth(alone ? 1.5 : 2.0);
        ctx->DrawLinePath(line, false);
    }
    ctx->PopState();
}

std::string PlaceSearchLanguage() {
    std::string language = UltraLocalisation::CurrentLanguage();
    const size_t cut = language.find_first_of("-_");
    if (cut != std::string::npos) language.resize(cut);
    return language.empty() ? "en" : language;
}

void StyleWidgetInput(UltraCanvasTextInput& input) {
    const PanelPalette& colors = PanelColors();
    TextInputStyle style = input.GetStyle();
    style.backgroundColor = colors.inset;
    style.borderColor = colors.edge;
    style.focusBorderColor = UltraCanvasTheme::Current().roles.accent;
    style.textColor = colors.text;
    style.placeholderColor = colors.muted;
    style.caretColor = colors.text;
    style.borderRadius = static_cast<int>(ThemeRadius::Control);
    style.paddingLeft = 8;
    input.SetStyle(style);
}

int PricePlaces(double price) {
    const double size = std::fabs(price);
    if (size >= 1000) return 0;
    return size >= 1 || size <= 0 ? 2 : RatePlaces(size);
}

std::string FormatPrice(double value) { return UltraLocalisation::FormatNumber(value, PricePlaces(value)); }

std::string FormatPriceChange(double change, double percent, int places) {
    const std::string sign = change > 0 ? "+" : "";
    const std::string percentSign = percent > 0 ? "+" : "";
    return sign + UltraLocalisation::FormatNumber(change, places) + " (" + percentSign +
           UltraLocalisation::FormatPercent(percent / 100.0, 2) + ")";
}

std::string FormatPercentChange(double percent, int places) {
    return (percent > 0 ? "+" : "") + UltraLocalisation::FormatPercent(percent / 100.0, places);
}

std::string FormatIndexLevel(double value, int places) { return UltraLocalisation::FormatNumber(value, places); }

int CommodityPlaces(double price) { return std::fabs(price) < 20 ? 3 : 2; }

std::string FormatDay(const std::string& isoDate) {
    if (WeekdayOf(isoDate) < 0) return isoDate;
    std::tm day{};
    day.tm_year = std::atoi(isoDate.substr(0, 4).c_str()) - 1900;
    day.tm_mon = std::atoi(isoDate.substr(5, 2).c_str()) - 1;
    day.tm_mday = std::atoi(isoDate.substr(8, 2).c_str());
    day.tm_wday = WeekdayOf(isoDate);
    return UltraLocalisation::FormatDate(day, UltraLocalisation::DateStyle::Short);
}

std::shared_ptr<UCImage> EarthImage(const EarthView& view, const std::string& bytes) {
    auto image = UCImageRaster::LoadFromMemory(std::vector<uint8_t>(bytes.begin(), bytes.end()));
    if (!image || !image->IsValid()) return nullptr;
    if (!view.globe) return image;
    const int width = image->GetWidth();
    const int height = image->GetHeight();
    // A pixmap of this picture's own, not the shared one others may draw.
    const auto pixels = image->CreatePixmap(width, height, ImageFitMode::Fill);
    uint32_t* data = pixels ? pixels->GetPixelData() : nullptr;
    if (!data) return image;
    // Space is 1 of 255, with the JPEG's noise up to 8 and beside the Earth a
    // little more. Black below kBlack, and up to kFade it fades into the
    // picture, so the night side has no edge. Deep sea by day is lighter.
    constexpr int kBlack = 6;
    constexpr int kFade = 18;
    const size_t count = static_cast<size_t>(pixels->GetRawWidth()) * static_cast<size_t>(pixels->GetRawHeight());
    for (size_t i = 0; i < count; ++i) {
        const int red = (data[i] >> 16) & 0xFF;
        const int green = (data[i] >> 8) & 0xFF;
        const int blue = data[i] & 0xFF;
        const int brightest = std::max({red, green, blue});
        if (brightest >= kFade) continue;
        const int share = std::max(brightest - kBlack, 0);
        const auto dimmed = [share](int value) {
            return static_cast<uint32_t>(value * share / (kFade - kBlack));
        };
        data[i] = 0xFF000000u | dimmed(red) << 16 | dimmed(green) << 8 | dimmed(blue);
    }
    auto black = UCImageRaster::FromBgra(reinterpret_cast<const uint8_t*>(data), pixels->GetRawWidth(),
                                         pixels->GetRawHeight(), pixels->GetRawWidth() * 4, true);
    return black ? black : image;
}

std::string FormatMoment(const std::string& iso) {
    const long long moment = MomentSeconds(iso);
    if (iso.size() <= 10 || moment < 0) return FormatDay(iso);
    return UltraLocalisation::FormatDateTime(static_cast<std::time_t>(moment));
}

Color GraphLineColor() { return PanelColors().light ? Color(37, 125, 224) : Color(51, 140, 237); }

std::shared_ptr<UltraCanvasUIElement> BuildIndexGraph(const std::string& id, const StockQuote& quote,
                                                      const std::string& name, float width, float height,
                                                      const Color& ground, int places) {
    return BuildDayGraph(id, quote.closeDays, {{name, quote.closes, GraphLineColor()}}, width, height, ground, places);
}

std::shared_ptr<UltraCanvasContainer> BuildColourScale(const std::string& id, const std::vector<Color>& colours,
                                                       const std::string& low, const std::string& middle,
                                                       const std::string& high) {
    const PanelPalette& colors = PanelColors();
    auto scale = CreateContainer(id, 0, 0, 0, 0);
    scale->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    scale->layoutItem.SetFlexShrink(0.0f);
    auto bar = CreateContainer(id + ".Bar", 0, 0, 0, 8);
    bar->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(8));
    bar->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    bar->layoutItem.SetFlexShrink(0.0f);
    for (size_t i = 0; i < colours.size(); ++i) {
        auto swatch = CreateContainer(id + ".Colour" + std::to_string(i), 0, 0, 0, 8);
        swatch->SetBackgroundColor(colours[i]);
        swatch->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        bar->AddChild(swatch);
    }
    scale->AddChild(bar);
    auto words = CreateContainer(id + ".Words", 0, 0, 0, 14);
    words->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(14));
    words->layout.SetFlexRow()
            .SetFlexAlignItems(CSSLayout::AlignItems::Center)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    words->layoutItem.SetFlexShrink(0.0f);
    // As wide as their text: a wider label would set an Arabic word at its
    // other end, away from the colour it names.
    auto word = [&](const char* name, const std::string& text) {
        auto label = TextLabel(id + name, text, 0, 14, 8.0f, colors.muted);
        label->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(14));
        label->SetWrap(TextWrap::WrapNone);
        words->AddChild(label);
    };
    word(".Low", low);
    if (!middle.empty()) word(".Middle", middle);
    word(".High", high);
    scale->AddChild(words);
    return scale;
}

std::shared_ptr<UltraCanvasUIElement> BuildDayGraph(const std::string& id, const std::vector<std::string>& isoDays,
                                                    const std::vector<DayLine>& lines, float width, float height,
                                                    const Color& ground, int places) {
    const PanelPalette& colors = PanelColors();
    auto graph = std::make_shared<DayGraph>(id, width, height);
    graph->SetTheme(colors.light ? "Light" : "Dark");
    graph->SetBackgroundColor(ground);
    graph->SetPlotAreaColor(ground);
    graph->SetGridColor(colors.edge);
    graph->SetAxisInk(colors.muted, colors.edge);
    graph->SetShowMarkers(false);
    graph->SetMarkerRadius(3.0f);
    graph->SetLineWidth(2.0f);
    graph->SetShowValueLabels(false);
    graph->SetCategoryPadding(0.0);
    graph->SetAnimateOnDataChange(false);
    graph->SetEnableTooltips(true);
    auto isYear = [&isoDays](size_t i) { return i < isoDays.size() && isoDays[i].size() == 4; };
    std::vector<std::string> days;
    std::vector<EngineLineSeries> series;
    for (const DayLine& line : lines) {
        for (size_t i = days.size(); i < line.values.size(); ++i) {
            days.push_back(i >= isoDays.size() ? std::to_string(i + 1) : isYear(i) ? isoDays[i] : FormatDay(isoDays[i]));
        }
        EngineLineSeries drawn;
        drawn.name = line.name;
        drawn.values = line.values;
        drawn.color = line.color;
        drawn.inLegend = false;             // a card names its lines itself, smaller
        series.push_back(std::move(drawn));
    }
    std::vector<std::string> tooltips;
    std::vector<double> named;
    for (size_t i = 0; i < days.size(); ++i) {
        std::string tip = lines.size() == 1 ? lines.front().name + "\n" + days[i] : days[i];
        double said = std::nan("");
        for (const DayLine& line : lines) {
            // A line that only runs on to where the next begins adds nothing.
            if (i >= line.values.size() || std::isnan(line.values[i]) || line.values[i] == said) continue;
            said = line.values[i];
            tip += (lines.size() == 1 ? ": " : "\n" + line.name + ": ") + UltraLocalisation::FormatNumber(said, places);
        }
        tooltips.push_back(std::move(tip));
        const bool last = i + 1 == days.size();
        const bool name = isYear(i) ? std::atoi(days[i].c_str()) % 40 == 0 || i == 0 : i == 0 || (i >= 4 && i == (days.size() - 1) / 2);
        // The last always; the one before it gives way when they would touch.
        if (last && isYear(i) && !named.empty() && static_cast<double>(i) - named.back() < 15 && named.size() > 1) {
            named.pop_back();
        }
        if (name || last) named.push_back(static_cast<double>(i));
    }
    graph->SetDays(std::move(named), std::move(tooltips));
    graph->SetCategories(days);
    graph->SetSeries(series);
    return graph;
}

} // namespace UltraDesktop

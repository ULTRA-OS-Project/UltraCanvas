// Apps/UltraDesktop/ui/UltraDesktopWidgetViews.cpp
// The weather's shared pieces. See the header.
// Version: 0.4.0 - a stock index's month (BuildIndexGraph)
// Version: 0.3.0 - UsageGraph draws several loads, a line each
// Version: 0.2.0 - UsageGraph
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetViews.h"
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

// A month of closes on the framework's line chart, at a card's size: small
// labels, three days named under the line instead of all of them, and a day
// that is pointed at anywhere over the plot, not only on the line.
class IndexGraph : public UltraCanvasEngineLineChart {
public:
    IndexGraph(const std::string& id, float width, float height)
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
        if (axes.Count() < 2 || GetSeries().empty()) return;
        const std::vector<double>& closes = GetSeries().front().values;
        const auto [lowest, highest] = std::minmax_element(closes.begin(), closes.end());
        if (lowest == closes.end()) return;
        // The labels in the person's number format. A whole level needs no
        // decimals beside the line unless the levels lie close together.
        const bool close = *highest - *lowest < 10;
        axes.At(0).formatter = [close](double value) {
            const bool whole = std::fabs(value - std::round(value)) < 1e-6;
            return UltraLocalisation::FormatNumber(value, whole && !close ? 0 : 2);
        };
        const size_t last = closes.size() - 1;
        std::vector<double> days = {0.0};
        if (last >= 8) days.push_back(static_cast<double>(last / 2));
        if (last > 0) days.push_back(static_cast<double>(last));
        axes.At(1).tickValues = std::move(days);
    }

    void RenderChartContent(IRenderContext* ctx, const ChartEngineFrame& frame) override {
        UltraCanvasEngineLineChart::RenderChartContent(ctx, frame);
        if (!frame.axes || !frame.projection || frame.axes->Count() < 2 || GetSeries().empty()) return;
        // Each day's column answers with what its point on the line says.
        const std::vector<double>& closes = GetSeries().front().values;
        if (closes.size() < 2) return;
        struct Column {
            int64_t id;
            double x;
            std::string tooltip;
        };
        std::vector<Column> columns;
        for (size_t i = 0; i < closes.size(); ++i) {
            const Point2Dd at = frame.projection->ToScreen(ChartNormalizedPoint(
                    frame.axes->At(1).Normalize(static_cast<double>(i)), frame.axes->At(0).Normalize(closes[i])));
            Column column;
            column.id = HitRegionAt(at, &column.tooltip);
            column.x = at.x;
            if (column.id >= 0) columns.push_back(std::move(column));
        }
        const double half = frame.plotArea.width / static_cast<double>(closes.size() - 1) / 2.0;
        for (const Column& column : columns) {
            AddHitRegion(Rect2Dd(column.x - half, frame.plotArea.y, half * 2.0, frame.plotArea.height), column.id,
                         column.tooltip);
        }
    }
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
        row->SetBorders(0, Colors::Transparent, 6);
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

void StyleWidgetInput(UltraCanvasTextInput& input) {
    const PanelPalette& colors = PanelColors();
    TextInputStyle style = input.GetStyle();
    style.backgroundColor = colors.inset;
    style.borderColor = colors.edge;
    style.focusBorderColor = UltraCanvasTheme::Current().roles.accent;
    style.textColor = colors.text;
    style.placeholderColor = colors.muted;
    style.caretColor = colors.text;
    style.borderRadius = 6;
    style.paddingLeft = 8;
    input.SetStyle(style);
}

std::string FormatPrice(double value) {
    return UltraLocalisation::FormatNumber(value, std::fabs(value) >= 1000 ? 0 : 2);
}

std::string FormatPriceChange(double change, double percent) {
    const std::string sign = change > 0 ? "+" : "";
    const std::string percentSign = percent > 0 ? "+" : "";
    return sign + UltraLocalisation::FormatNumber(change, 2) + " (" + percentSign +
           UltraLocalisation::FormatPercent(percent / 100.0, 2) + ")";
}

std::string FormatPercentChange(double percent) {
    return (percent > 0 ? "+" : "") + UltraLocalisation::FormatPercent(percent / 100.0, 2);
}

std::string FormatIndexLevel(double value) { return UltraLocalisation::FormatNumber(value, 2); }

std::string FormatDay(const std::string& isoDate) {
    if (WeekdayOf(isoDate) < 0) return isoDate;
    std::tm day{};
    day.tm_year = std::atoi(isoDate.substr(0, 4).c_str()) - 1900;
    day.tm_mon = std::atoi(isoDate.substr(5, 2).c_str()) - 1;
    day.tm_mday = std::atoi(isoDate.substr(8, 2).c_str());
    day.tm_wday = WeekdayOf(isoDate);
    return UltraLocalisation::FormatDate(day, UltraLocalisation::DateStyle::Short);
}

std::shared_ptr<UltraCanvasUIElement> BuildIndexGraph(const std::string& id, const StockQuote& quote,
                                                      const std::string& name, float width, float height,
                                                      const Color& ground) {
    const PanelPalette& colors = PanelColors();
    auto graph = std::make_shared<IndexGraph>(id, width, height);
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
    std::vector<std::string> days;
    for (size_t i = 0; i < quote.closes.size(); ++i) {
        days.push_back(i < quote.closeDays.size() ? FormatDay(quote.closeDays[i]) : std::to_string(i + 1));
    }
    EngineLineSeries line;
    line.name = name;
    line.values = quote.closes;
    // One colour for every index: the day's change beside the name says up or down.
    line.color = colors.light ? Color(37, 125, 224) : Color(51, 140, 237);
    graph->SetCategories(days);
    graph->SetSeries({line});
    return graph;
}

} // namespace UltraDesktop

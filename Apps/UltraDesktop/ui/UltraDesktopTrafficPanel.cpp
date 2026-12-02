// Apps/UltraDesktop/ui/UltraDesktopTrafficPanel.cpp
// The traffic panel. See the header.
// Version: 0.3.1 - the two colours are the ones the icons take on the bars
// Version: 0.3.0 - the totals of the span under the two rates
// Version: 0.2.0 - SetSpan
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopTrafficPanel.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 360;
constexpr int kPanelHeight = 326;
constexpr int kInner = kPanelWidth - 28;
constexpr int kGraphHeight = 120;

// The two directions' colours, the same on a dark and a light panel.
const Color kDownColor(kTrafficDownRgb[0], kTrafficDownRgb[1], kTrafficDownRgb[2]);
const Color kUpColor(kTrafficUpRgb[0], kTrafficUpRgb[1], kTrafficUpRgb[2]);

std::string Rate(double bytesPerSecond) {
    return TrF("{0}/s", UltraLocalisation::FormatFileSize(
                                static_cast<unsigned long long>(std::max(0.0, bytesPerSecond))));
}

std::string SpanLabel(int minutes) {
    switch (minutes) {
        case 15: return Tr("15 min");
        case 30: return Tr("30 min");
        case 60: return Tr("60 min");
        default: return Tr("2 hours");
    }
}
} // namespace

// The graph: the download rate as a filled line, the upload rate as a line
// over it, on a scale from zero to the highest rate in the span. A gap where
// the desktop has no sample.
class TrafficGraph : public UltraCanvasUIElement {
public:
    TrafficGraph() : UltraCanvasUIElement("traffic.graph", 0, 0, kInner, kGraphHeight) {}

    void Show(TrafficColumns columns) {
        columns_ = std::move(columns);
        RequestRedraw();
    }
    // One column for every two pixels: a 2 s sample is never thinner.
    int Columns() const { return std::max(1, static_cast<int>(GetWidth() > 0 ? GetWidth() : kInner) / 2); }

    void Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) override {
        const double w = GetWidth();
        const double h = GetHeight();
        if (w <= 0 || h <= 0) return;
        const PanelPalette& colors = PanelColors();
        ctx->PushState();
        ctx->SetFillPaint(colors.inset);
        ctx->FillRoundedRectangle(Rect2Dd(0, 0, w, h), 6);
        // Quarter lines.
        ctx->SetStrokePaint(colors.edge);
        ctx->SetStrokeWidth(1.0);
        for (int i = 1; i < 4; ++i) {
            const double y = std::floor(h * i / 4.0) + 0.5;
            ctx->DrawLine(Point2Dd(0, y), Point2Dd(w, y));
        }
        const double top = 6.0;                 // the peak stops short of the box's edge
        const double scale = columns_.peak > 0 ? (h - top - 1.0) / columns_.peak : 0.0;
        Draw(ctx, columns_.down, kDownColor, true, w, h, scale);
        Draw(ctx, columns_.up, kUpColor, false, w, h, scale);
        ctx->PopState();
    }

private:
    // Each run of columns that have a sample is one line; `filled`: with the
    // area under it tinted.
    static void Draw(IRenderContext* ctx, const std::vector<double>& values, const Color& color, bool filled,
                     double w, double h, double scale) {
        const size_t count = values.size();
        if (count == 0) return;
        const double step = w / static_cast<double>(count);
        size_t i = 0;
        while (i < count) {
            if (values[i] < 0) {
                ++i;
                continue;
            }
            std::vector<Point2Dd> line;
            for (; i < count && values[i] >= 0; ++i) {
                line.emplace_back((static_cast<double>(i) + 0.5) * step, h - 1.0 - values[i] * scale);
            }
            if (line.size() == 1) line.emplace_back(line.front().x + step, line.front().y);
            if (filled) {
                std::vector<Point2Dd> area = line;
                area.emplace_back(line.back().x, h);
                area.emplace_back(line.front().x, h);
                ctx->SetFillPaint(Color(color.r, color.g, color.b, 56));
                ctx->FillLinePath(area);
            }
            ctx->SetStrokePaint(color);
            ctx->SetStrokeWidth(1.5);
            ctx->DrawLinePath(line, false);
        }
    }

    TrafficColumns columns_;
};

UltraDesktopTrafficPanel::UltraDesktopTrafficPanel(std::function<const TrafficHistory&()> history, int minutes,
                                                   std::function<void(int)> onSpan,
                                                   std::function<void()> onMonitor)
    : UltraDesktopPopupPanel(Tr("Network traffic"), kPanelWidth, kPanelHeight),
      history_(std::move(history)),
      minutes_(IsTrafficSpan(minutes) ? minutes : kTrafficSpans[0]),
      onSpan_(std::move(onSpan)),
      onMonitor_(std::move(onMonitor)) {}

UltraDesktopTrafficPanel::~UltraDesktopTrafficPanel() = default;

void UltraDesktopTrafficPanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    auto title = CreateLabel("traffic.title", 0, 0, kInner, 22, Tr("Network traffic"));
    title->SetFontSize(11.5f);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(PanelColors().text);
    title->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(title);

    // The two rates now, each in its line's colour.
    auto rates = std::make_shared<UltraCanvasContainer>("traffic.rates");
    rates->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    rates->layoutItem.SetFlexShrink(0.0f);
    const auto rate = [&rates](const std::string& id, const Color& color) {
        auto label = CreateLabel(id, 0, 0, (kInner - 10) / 2, 24, "");
        label->SetFontSize(12.0f);
        label->SetFontWeight(FontWeight::Bold);
        label->SetTextColor(color);
        label->layoutItem.SetFlexGrow(1.0f);
        rates->AddChild(label);
        return label;
    };
    down_ = rate("traffic.down", kDownColor);
    up_ = rate("traffic.up", kUpColor);
    window.AddChild(rates);

    // Under each rate, small: how much came in and went out in the span.
    auto totals = std::make_shared<UltraCanvasContainer>("traffic.totals");
    totals->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    totals->layoutItem.SetFlexShrink(0.0f);
    totals->SetMargin(-6, 0, 0, 0);   // close under its rate
    const auto total = [&totals](const std::string& id) {
        auto label = CreateLabel(id, 0, 0, (kInner - 10) / 2, 16, "");
        label->SetFontSize(9.0f);
        label->SetTextColor(PanelColors().muted);
        label->layoutItem.SetFlexGrow(1.0f);
        totals->AddChild(label);
        return label;
    };
    downTotal_ = total("traffic.downTotal");
    upTotal_ = total("traffic.upTotal");
    window.AddChild(totals);

    graph_ = std::make_shared<TrafficGraph>();
    graph_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(graph_);

    peak_ = CreateLabel("traffic.peak", 0, 0, kInner, 16, "");
    peak_->SetFontSize(9.0f);
    peak_->SetTextColor(PanelColors().muted);
    peak_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(peak_);

    // The span: one click, kept for the next opening.
    auto spans = CreateSegmentedControl("traffic.spans", 0, 0, kInner, 28);
    {
        // The panel's colours (dark or light), not the theme's light buttons.
        SegmentedControlStyle style = spans->GetStyle();
        style.normalColor = PanelColors().raised;
        style.hoverColor = PanelColors().raisedHover;
        style.normalTextColor = PanelColors().text;
        style.hoverTextColor = PanelColors().text;
        style.borderColor = PanelColors().edge;
        style.separatorColor = PanelColors().edge;
        spans->SetStyle(style);
    }
    int chosen = 0;
    for (size_t i = 0; i < std::size(kTrafficSpans); ++i) {
        spans->AddSegment(SpanLabel(kTrafficSpans[i]));
        if (kTrafficSpans[i] == minutes_) chosen = static_cast<int>(i);
    }
    spans->SetSelectedIndex(chosen);
    spans->layoutItem.SetFlexShrink(0.0f);
    spans->onSegmentSelected = [this](int index) {
        if (index < 0 || index >= static_cast<int>(std::size(kTrafficSpans))) return;
        if (minutes_ == kTrafficSpans[index]) return;
        minutes_ = kTrafficSpans[index];
        Refresh();
        if (onSpan_) onSpan_(minutes_);
    };
    window.AddChild(spans);
    spans_ = spans;

    auto monitor = std::make_shared<UltraCanvasButton>("traffic.monitor", 0, 0, kInner, 28,
                                                       Tr("Network monitor..."));
    monitor->layoutItem.SetFlexShrink(0.0f);
    {
        ButtonStyle style = monitor->GetStyle();
        style.normalColor = PanelColors().raised;
        style.hoverColor = PanelColors().raisedHover;
        style.normalTextColor = PanelColors().text;
        style.hoverTextColor = PanelColors().text;
        style.borderColor = PanelColors().edge;
        monitor->SetStyle(style);
    }
    monitor->onClick = [this]() {
        if (onMonitor_) onMonitor_();
        CloseSoon();
    };
    window.AddChild(monitor);

    Refresh();
}

void UltraDesktopTrafficPanel::Unbuild() {
    down_.reset();
    up_.reset();
    downTotal_.reset();
    upTotal_.reset();
    peak_.reset();
    graph_.reset();
    spans_.reset();
}

void UltraDesktopTrafficPanel::SetSpan(int minutes) {
    if (!IsTrafficSpan(minutes) || minutes == minutes_) return;
    minutes_ = minutes;
    if (spans_) {
        for (size_t i = 0; i < std::size(kTrafficSpans); ++i) {
            if (kTrafficSpans[i] == minutes) spans_->SetSelectedIndex(static_cast<int>(i));
        }
    }
    Refresh();
}

void UltraDesktopTrafficPanel::Refresh() {
    if (!IsOpen() && !graph_) return;
    if (!graph_ || !history_) return;
    const TrafficHistory& history = history_();
    const TrafficSample latest = history.Latest();
    down_->SetText(TrF("Download: {0}", Rate(latest.down)));
    up_->SetText(TrF("Upload: {0}", Rate(latest.up)));
    const auto now = std::chrono::steady_clock::now();
    const TrafficTotals sums = SumTraffic(history.Samples(), now, minutes_);
    downTotal_->SetText(TrF("{0} in the last {1}", UltraLocalisation::FormatFileSize(sums.down), SpanLabel(minutes_)));
    upTotal_->SetText(TrF("{0} in the last {1}", UltraLocalisation::FormatFileSize(sums.up), SpanLabel(minutes_)));
    TrafficColumns columns =
        LayOutTraffic(history.Samples(), now, minutes_, graph_->Columns());
    peak_->SetText(history.Samples().empty() ? Tr("No reading yet")
                                             : TrF("Highest in this time: {0}", Rate(columns.peak)));
    graph_->Show(std::move(columns));
}

} // namespace UltraDesktop

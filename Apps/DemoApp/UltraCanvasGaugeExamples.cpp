// Apps/DemoApp/UltraCanvasGaugeExamples.cpp
// Comprehensive examples of gauge element modes using UltraCanvas layout managers
// Version: 2.9.0 - the Clocks tab: every clock design (SetClockDesign), the seconds and the hours
// Version: 2.8.1 - the generated-code window opens over the demo's window, on its monitor
// Version: 2.8.0 - the shared page look (UltraCanvasDemoPageKit): title and
//                  description above the tabs, which sit in a card as wide as the
//                  page; every label wraps and is as tall as its text
// Version: 2.7.1
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
// V2.7.1 changelog: the cards and their gauges have no size of their own -
//   they were built at 272 x 374 (kCardW / kCardH) and placed in 1fr grid
//   cells of about 180 x 247, so that size was never the one they had.
// V2.7.0 changelog: Download Progress card demonstrates the new LinearBar
//   low-value warnings: red circle at 0% (ShowZeroValueWarning) and a red
//   blinking fill at or below 10% (LowLevelWarning + LowLevelLimit).
// V2.6.0 changelog: Round Gauges showcase grid — dropped the redundant value
//   label under each card's slider (round gauges already show the value in the
//   ring centre), moved the slider to the card bottom and tightened the card
//   padding so the nine gauges roughly double in radius. The Dots preset now
//   uses 12 bordered dots, with its null/zero position at the bottom of the
//   circle and dot colour driven by the value (green->yellow->orange->red).
// V2.5.0 changelog: Round Gauges playground packed tighter — panel row gap
//   8->2 and panel slider boxes 22->16px (handle height) so slider-to-title
//   spacing matches the dropdowns and the gauge-to-first-label margin is 2px.
//   The reclaimed vertical space lets the playground ring flex-grow, more than
//   doubling its radius (height-limited radius ~30px -> ~100px).
// V2.4.0 changelog: Added a dedicated "Round Gauges" tab — an interactive
//   playground (value/width/segment-count sliders + indicator-style,
//   segment-style and surface-fill dropdowns) plus a 2x3 showcase of round-gauge
//   style presets (solid arc, segmented blocks, dashed bars, dots, straight &
//   waved liquid fills).
// V2.3.0 changelog: Removed Speed sub-dial config (V2.6.1 dark renderer omits it).
// V2.2.0 changelog: Speedometer demo tuned for the V2.6.0 dark automotive look —
//   set value to 109, dropped colored range arcs (renderer now uses graduated
//   tick colors), sub-dial relabeled MPH and recentred.

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include <sstream>
#include <iomanip>
#include <vector>
#include <cmath>
#include <ctime>
#include <string>

namespace UltraCanvas {

// =============================================================================
// LAYOUT CONSTANTS (V2.1)
// =============================================================================

namespace {
    constexpr float kSliderH = 22;
    constexpr float kCardPadding = 10;

    // A value / info line under a gauge: centred, grey, as tall as its text.
    inline std::shared_ptr<UltraCanvasLabel> MakeValueLabel(const std::string& id,
                                                            const std::string& text) {
        auto label = DemoKit::CreateText(id, text);
        label->SetAlignment(TextAlignment::Center, VerticalAlignment::Top);
        label->SetFontSize(11);
        label->SetTextColor(DemoKit::Themed(Color(100, 100, 115, 255)));
        return label;
    }

    // A tab's title: wraps, as tall as its text.
    inline std::shared_ptr<UltraCanvasLabel> MakeTabTitle(const std::string& id,
                                                          const std::string& text) {
        auto title = DemoKit::CreateHeading(id, text);
        title->SetTextColor(DemoKit::Themed(Color(50, 50, 75, 255)));
        return title;
    }

    // A tab's page: no size of its own, the tabbed container gives it one.
    inline std::shared_ptr<UltraCanvasContainer> MakeTab(const std::string& id) {
        auto tab = std::make_shared<UltraCanvasContainer>(id);
        tab->SetBackgroundColor(DemoKit::Themed(Color(240, 241, 248, 255)));
        tab->SetPadding(12);
        return tab;
    }

    // ===== CSS-layout helpers (replace the old box/grid layout managers) =====
    inline void SetVBox(const std::shared_ptr<UltraCanvasContainer>& c, float gap) {
        c->layout.SetFlexColumn().SetFlexGap(gap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    inline void SetHBox(const std::shared_ptr<UltraCanvasContainer>& c, float gap) {
        c->layout.SetFlexRow().SetFlexGap(gap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    }
    // Add a flex child with the given grow factor, stretched on the cross axis.
    inline void AddFlex(const std::shared_ptr<UltraCanvasContainer>& parent,
                        const std::shared_ptr<UltraCanvasUIElement>& child, float grow) {
        child->layoutItem.SetFlexGrow(grow).SetFlexShrink(grow > 0 ? 1.f : 0.f)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        parent->AddChild(child);
    }
    // 3-column x 2-row equal (1fr) grid.
    inline void SetGrid2x3(const std::shared_ptr<UltraCanvasContainer>& c, float gap) {
        using namespace CSSLayout;
        auto fr = [] { return GridTrackSize{GridTrackSizeKind::Fr, Dimension::Fr(1)}; };
        c->layout.SetGrid()
                 .SetGridColumns({fr(), fr(), fr()})
                 .SetGridRows({fr(), fr()})
                 .SetGridGap(gap)
                 .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                 .SetGridAlignItems(CSSLayout::AlignItems::Stretch);
    }
    // 3-column x 3-row equal (1fr) grid.
    inline void SetGrid3x3(const std::shared_ptr<UltraCanvasContainer>& c, float gap) {
        using namespace CSSLayout;
        auto fr = [] { return GridTrackSize{GridTrackSizeKind::Fr, Dimension::Fr(1)}; };
        c->layout.SetGrid()
                 .SetGridColumns({fr(), fr(), fr()})
                 .SetGridRows({fr(), fr(), fr()})
                 .SetGridGap(gap)
                 .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                 .SetGridAlignItems(CSSLayout::AlignItems::Stretch);
    }
    inline void AddGrid(const std::shared_ptr<UltraCanvasContainer>& parent,
                        const std::shared_ptr<UltraCanvasUIElement>& child, int row, int col) {
        child->layoutItem.SetGridRowColSimplified(row, col);
        parent->AddChild(child);
    }
}

// =============================================================================
// HELPER: Create gauge + slider + label card
// =============================================================================

// The card has no size of its own: it is placed in a stretching 1fr grid cell
// (SetGrid2x3 / SetGrid3x3), and the cell is its size.
static std::shared_ptr<UltraCanvasContainer> CreateGaugeCard(
    const std::string& id,
    std::shared_ptr<UltraCanvasGaugeDiagramElement> gauge,
    float sliderMin, float sliderMax, float sliderInit,
    const std::string& valueSuffix,
    int decimals = 0,
    float sliderStep = -1.0f,
    bool showValueLabel = true) {

    auto card = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 0);
    card->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
    card->SetBorders(1.0f, Color(218, 219, 228, 255));
    // Label-less showcase cards use tighter padding/row-gap so the enlarged gauge
    // gets the maximum possible diameter.
    card->SetPadding(showValueLabel ? kCardPadding : 6.0f);

    SetVBox(card, showValueLabel ? 8.0f : 6.0f);

    // Gauge takes the upper portion (grows); the engine sizes it to its flex cell.
    auto gaugeWrap = std::make_shared<UltraCanvasContainer>(id + "_GW", 0, 0, 0, 0);
    SetVBox(gaugeWrap, 0);
    AddFlex(gaugeWrap, gauge, 1);
    AddFlex(card, gaugeWrap, 1);

    // Slider for interactive control. When the value label is hidden the slider
    // becomes the card's bottom row, so the gauge above reclaims that space.
    auto slider = std::make_shared<UltraCanvasSlider>(id + "_Sl", 0, 0, 0, kSliderH);
    slider->SetOrientation(SliderOrientation::Horizontal);
    slider->SetRange(sliderMin, sliderMax);
    slider->SetValue(sliderInit);
    if (sliderStep >= 0.0f) slider->SetStep(sliderStep);
    AddFlex(card, slider, 0);

    // Value display label below slider (optional — round gauges already draw the
    // value in their centre, so the showcase cards drop it to enlarge the gauge).
    std::shared_ptr<UltraCanvasLabel> valueLabel;
    if (showValueLabel) {
        std::ostringstream initVal;
        initVal << std::fixed << std::setprecision(decimals) << sliderInit << " " << valueSuffix;
        valueLabel = MakeValueLabel(id + "_V", initVal.str());
        AddFlex(card, valueLabel, 0);
    }

    auto gaugePtr = gauge.get();
    auto labelPtr = valueLabel ? valueLabel.get() : nullptr;
    slider->onValueChanged = [gaugePtr, labelPtr, valueSuffix, decimals](float val) {
        gaugePtr->SetValue(static_cast<double>(val));
        if (labelPtr) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(decimals) << val << " " << valueSuffix;
            labelPtr->SetText(oss.str());
        }
    };

    gauge->SetValue(static_cast<double>(sliderInit));

    return card;
}

// =============================================================================
// TAB 1: ANALOG GAUGES
// =============================================================================

static std::shared_ptr<UltraCanvasContainer> BuildAnalogTab() {
    auto tab = MakeTab("AnalogTab");

    SetVBox(tab, 10);

    AddFlex(tab, MakeTabTitle("AnaTitle",
            Tr("Analog Gauges - Speedometer, Semicircular, Compass, Clock, Stopwatch")), 0);

    auto gridContainer = std::make_shared<UltraCanvasContainer>("AnaGrid");
    SetGrid2x3(gridContainer, 12);

    // --- Speedometer with RPM sub-dial ---
    auto speedo = CreateGaugeDiagramElement("speedo", 0, 0, 0, 0);
    speedo->SetMode(GaugeMode::Speedometer);
    speedo->SetTitle(Tr("Speed"));
    speedo->SetUnit("km/h");
    speedo->SetMaxValue(240.0);
    speedo->SetMajorTickCount(6);
    speedo->SetValue(109.0);  // V2.2: non-zero so the orange needle + LCD read like the photo
    // V2.3: sub-dial removed for the dark Speedometer (V2.6.1 renderer omits it).

    auto speedoCard = CreateGaugeCard("speedo_c", speedo, 0.0f, 240.0f, 0.0f, "km/h");
    AddGrid(gridContainer, speedoCard, 0, 0);

    // --- Semicircular Sales Assessment ---
    auto semi = CreateGaugeDiagramElement("semi", 0, 0, 0, 0);
    semi->SetMode(GaugeMode::Semicircular);
    semi->SetTitle(Tr("Sales Assessment"));
    semi->SetUnit("k$");
    semi->SetMinValue(0.0);
    semi->SetMaxValue(100.0);
    semi->SetMajorTickCount(5);
    semi->AddRange(GaugeRangeSegment(0.0, 50.0, Color(100, 180, 255, 255), ""));
    semi->AddRange(GaugeRangeSegment(50.0, 100.0, Color(80, 200, 120, 255), ""));

    auto semiCard = CreateGaugeCard("semi_c", semi, 0.0f, 100.0f, 73.0f, "k$");
    AddGrid(gridContainer, semiCard, 0, 1);

    auto compass = CreateGaugeDiagramElement("compass", 0, 0, 0, 0);
    compass->SetMode(GaugeMode::Compass);
    compass->SetTitle(Tr("Wind Direction"));
    compass->SetMaxValue(360.0);
    compass->SetNeedleStyle(GaugeNeedleStyle::Thin);

    GaugeSubDial wind;
    wind.enabled = true;
    wind.mode = GaugeMode::Semicircular;
    wind.title = Tr("Wind");
    wind.minValue = 0.0;
    wind.maxValue = 25.0;
    wind.currentValue = 12.0;
    wind.unit = "m/s";
    compass->SetSubDial(wind);

    auto compassCard = CreateGaugeCard("compass_c", compass, 0.0f, 360.0f, 120.0f, "\xC2\xB0");
    AddGrid(gridContainer, compassCard, 0, 2);

    // --- Analog Clock ---
    auto clock = CreateGaugeDiagramElement("clock", 0, 0, 0, 0);
    clock->SetMode(GaugeMode::AnalogClock);
    clock->SetTitle(Tr("Clock"));

    auto clockCard = std::make_shared<UltraCanvasContainer>("clock_c", 0, 0, 0, 0);
    clockCard->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
    clockCard->SetBorders(1.0f, Color(218, 219, 228, 255));
    clockCard->SetPadding(kCardPadding);
    SetVBox(clockCard, 6);
    AddFlex(clockCard, clock, 1);
    auto clockInfo = MakeValueLabel("clockI", Tr("Live system time"));
    AddFlex(clockCard, clockInfo, 0);
    AddGrid(gridContainer, clockCard, 1, 0);

    // --- Stopwatch ---
    auto stopwatch = CreateGaugeDiagramElement("sw", 0, 0, 0, 0);
    stopwatch->SetMode(GaugeMode::Stopwatch);
    stopwatch->SetTitle(Tr("Stopwatch"));
    stopwatch->SetMaxValue(60.0);
    stopwatch->SetMajorTickCount(12);

    GaugeSubDial mins;
    mins.enabled = true;
    mins.mode = GaugeMode::Semicircular;
    mins.title = "min";
    mins.minValue = 0.0;
    mins.maxValue = 30.0;
    mins.currentValue = 0.0;
    mins.unit = "m";
    stopwatch->SetSubDial(mins);

    auto swCard = std::make_shared<UltraCanvasContainer>("sw_c", 0, 0, 0, 0);
    swCard->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
    swCard->SetBorders(1.0f, Color(218, 219, 228, 255));
    swCard->SetPadding(kCardPadding);
    {
        SetVBox(swCard, 6);
        auto swGaugeWrap = std::make_shared<UltraCanvasContainer>("sw_GW", 0, 0, 0, 0);
        SetVBox(swGaugeWrap, 0);
        AddFlex(swGaugeWrap, stopwatch, 1);
        AddFlex(swCard, swGaugeWrap, 1);

        // Start/Stop/Reset buttons: each as wide as its text, at least the
        // old 80 px; they share the row and wrap when the card is narrow.
        auto swBtnContainer = std::make_shared<UltraCanvasContainer>("sw_Btns");
        SetHBox(swBtnContainer, 6);
        swBtnContainer->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
        auto makeSwButton = [](const std::string& id, const std::string& text) {
            auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, 0, 26, text);
            CSSLayout::BoxConstraints limits;
            limits.minWidth = CSSLayout::Dimension::Px(80);
            button->boxConstraints = limits;
            return button;
        };
        auto swStart = makeSwButton("sw_Start", Tr("Start"));
        auto swStop = makeSwButton("sw_Stop", Tr("Stop"));
        auto swReset = makeSwButton("sw_Reset", Tr("Reset"));
        AddFlex(swBtnContainer, swStart, 1);
        AddFlex(swBtnContainer, swStop, 1);
        AddFlex(swBtnContainer, swReset, 1);
        AddFlex(swCard, swBtnContainer, 0);

        // Value label
        auto swValue = MakeValueLabel("sw_V", "14.90 s");
        AddFlex(swCard, swValue, 0);

        auto swGaugePtr = stopwatch.get();
        auto swLabelPtr = swValue.get();
        swStart->SetOnClick([swGaugePtr] { swGaugePtr->StopwatchStart(); });
        swStop->SetOnClick([swGaugePtr] { swGaugePtr->StopwatchStop(); });
        swReset->SetOnClick([swGaugePtr] {
            swGaugePtr->StopwatchReset();
        });
        stopwatch->onGaugeValueChange = [swLabelPtr](double val) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << val << " s";
            swLabelPtr->SetText(oss.str());
        };
        stopwatch->SetValue(14.9);
    }
    AddGrid(gridContainer, swCard, 1, 1);

    // --- Quadrant Power ---
    auto quad = CreateGaugeDiagramElement("quad", 0, 0, 0, 0);
    quad->SetMode(GaugeMode::Quadrant);
    quad->SetTitle(Tr("Power"));
    quad->SetUnit("kW");
    quad->SetMaxValue(50.0);
    quad->SetMajorTickCount(5);
    quad->AddRange(GaugeRangeSegment(0.0, 30.0, Color(0, 200, 140, 255)));
    quad->AddRange(GaugeRangeSegment(30.0, 50.0, Color(255, 160, 60, 255)));

    auto quadCard = CreateGaugeCard("quad_c", quad, 0.0f, 50.0f, 0.0f, "kW", 1);
    AddGrid(gridContainer, quadCard, 1, 2);

    AddFlex(tab, gridContainer, 1);
    return tab;
}

// =============================================================================
// TAB: CLOCKS - every design of GaugeMode::AnalogClock
// =============================================================================

static std::shared_ptr<UltraCanvasContainer> BuildClocksTab() {
    auto tab = MakeTab("ClocksTab");
    SetVBox(tab, 10);
    AddFlex(tab, MakeTabTitle("ClkTitle", Tr("Clock Designs - one setter, the time kept by the element")), 0);

    auto grid = std::make_shared<UltraCanvasContainer>("ClkGrid");
    {
        using namespace CSSLayout;
        const auto fr = [] { return GridTrackSize{GridTrackSizeKind::Fr, Dimension::Fr(1)}; };
        grid->layout.SetGrid()
                .SetGridColumns({fr(), fr(), fr(), fr()})
                .SetGridRows({fr(), fr(), fr()})
                .SetGridGap(12)
                .SetGridJustifyItems(CSSLayout::JustifyItems::Stretch)
                .SetGridAlignItems(CSSLayout::AlignItems::Stretch);
    }
    const auto makeCard = [&grid](const std::string& id, int cell) {
        auto card = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, 0);
        card->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
        card->SetBorders(1.0f, Color(218, 219, 228, 255));
        card->SetPadding(kCardPadding);
        SetVBox(card, 6);
        AddGrid(grid, card, cell / 4, cell % 4);
        return card;
    };

    auto clocks = std::make_shared<std::vector<std::weak_ptr<UltraCanvasGaugeDiagramElement>>>();
    int cell = 0;
    for (const GaugeClockDesign design : GetGaugeClockDesigns()) {
        const std::string id = "clk_" + GetGaugeClockDesignId(design);
        auto card = makeCard(id + "_c", cell++);
        auto clock = CreateGaugeDiagramElement(id, 0, 0, 0, 0);
        clock->SetMode(GaugeMode::AnalogClock);
        clock->SetClockDesign(design);
        clock->SetClockCompact(true);
        clocks->push_back(clock);
        AddFlex(card, clock, 1);
        AddFlex(card, MakeValueLabel(id + "_n", GetGaugeClockDesignName(design)), 0);
    }

    // What every design takes: the seconds, and 12 or 24 hours for the ones
    // with figures.
    auto options = makeCard("clk_options", cell);
    options->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    auto seconds = UltraCanvasSwitch::Create("clk_seconds", 0, 0, Tr("Show the seconds"), true);
    seconds->onStateChanged = [clocks](CheckedState, CheckedState now) {
        for (const auto& weak : *clocks) {
            if (auto clock = weak.lock()) clock->SetClockSeconds(now == CheckedState::Checked);
        }
    };
    AddFlex(options, seconds, 0);
    auto hours = CreateSegmentedControl("clk_hours", 0, 0, 0, 28);
    hours->AddSegment(Tr("24 hours"));
    hours->AddSegment(Tr("12 hours"));
    SegmentedControlStyle captions = hours->GetStyle();
    captions.minFontSize = 8.0f;
    hours->SetStyle(captions);
    hours->SetSelectedIndex(FormatGaugeClockTime(std::tm{}).size() > 5 ? 1 : 0);   // as the region has it
    hours->onSegmentSelected = [clocks](int index) {
        for (const auto& weak : *clocks) {
            if (auto clock = weak.lock()) {
                clock->SetClockHours(index == 1 ? GaugeClockHours::Twelve : GaugeClockHours::TwentyFour);
            }
        }
    };
    AddFlex(options, hours, 0);

    AddFlex(tab, grid, 1);
    return tab;
}

// =============================================================================
// TAB 2: PROGRESS & LINEAR GAUGES
// =============================================================================

static std::shared_ptr<UltraCanvasContainer> BuildProgressTab() {
    auto tab = MakeTab("ProgTab");

    SetVBox(tab, 10);

    AddFlex(tab, MakeTabTitle("ProgTitle",
            Tr("Progress & Linear Gauges - Bar, LED, Segmented, Multi-Pointer, With Arrow")), 0);

    auto gridContainer = std::make_shared<UltraCanvasContainer>("ProgGrid");
    SetGrid2x3(gridContainer, 12);

    // --- Linear Bar download progress ---
    auto bar = CreateGaugeDiagramElement("bar", 0, 0, 0, 0);
    bar->SetMode(GaugeMode::LinearBar);
    bar->SetTitle(Tr("Download Progress"));
    bar->SetUnit("%");
    bar->SetGaugeColor(Color(0, 140, 255, 255));
    bar->SetShowZeroValueWarning(true);  // 0%: red circle instead of no fill
    bar->SetLowLevelWarning(true);       // blink the fill red...
    bar->SetLowLevelLimit(10.0);         // ...while the value is <= 10%
    auto barCard = CreateGaugeCard("bar_c", bar, 0.0f, 100.0f, 65.0f, "%");
    AddGrid(gridContainer, barCard, 0, 0);

    // --- LED Segmented VU Meter ---
    auto led = CreateGaugeDiagramElement("led", 0, 0, 0, 0);
    led->SetMode(GaugeMode::LinearLED);
    led->SetOrientation(GaugeOrientation::Vertical);
    led->SetTitle(Tr("VU Meter"));
    led->SetSegmentCount(20);
    led->SetUnit("%");
    led->SetSegmentCount(16);
    led->SetGaugeColor(Color(0, 200, 255, 255));
    led->AddRange(GaugeRangeSegment(0.0, 80.0, Color(0, 200, 255, 255)));
    led->AddRange(GaugeRangeSegment(80.0, 100.0, Color(255, 100, 80, 255)));
    auto ledCard = CreateGaugeCard("led_c", led, 0.0f, 100.0f, 65.0f, "%");
    AddGrid(gridContainer, ledCard, 0, 1);

    // --- Segmented Brick Revenue ---
    auto brick = CreateGaugeDiagramElement("brick", 0, 0, 0, 0);
    brick->SetMode(GaugeMode::LinearSegmented);
    brick->SetTitle(Tr("Revenue"));
    brick->SetUnit("M$");
    brick->SetMaxValue(20.0);
    brick->SetSegmentCount(20);
    brick->AddRange(GaugeRangeSegment(0.0, 10.0, Color(255, 140, 80, 255)));
    brick->AddRange(GaugeRangeSegment(10.0, 20.0, Color(0, 180, 220, 255)));
    brick->SetDecimalPlaces(2);
    auto brickCard = CreateGaugeCard("brick_c", brick, 0.0f, 20.0f, 12.45f, "M$", 2);
    AddGrid(gridContainer, brickCard, 0, 2);

    // --- Multi-pointer Recipe Layers ---
    auto multi = CreateGaugeDiagramElement("multi", 0, 0, 0, 0);
    multi->SetMode(GaugeMode::LinearMultiPointer);
    multi->SetOrientation(GaugeOrientation::Vertical);
    multi->SetTitle(Tr("Recipe Layers"));
    multi->SetUnit("ml");
    multi->SetMaxValue(2000.0);
    multi->SetGaugeColor(Color(0, 160, 255, 255));
    multi->AddExternalPointer(GaugeExternalPointer(1500.0, Color(0, 160, 255, 255), Tr("Base")));
    multi->AddExternalPointer(GaugeExternalPointer(1660.0, Color(255, 180, 60, 255), Tr("Fill")));
    multi->AddExternalPointer(GaugeExternalPointer(2000.0, Color(180, 180, 190, 255), Tr("Max")));
    auto multiCard = CreateGaugeCard("multi_c", multi, 0.0f, 2000.0f, 1500.0f, "ml");
    AddGrid(gridContainer, multiCard, 1, 0);

    // --- Linear With Arrow Glucose ---
    auto arrow = CreateGaugeDiagramElement("arrow", 0, 0, 0, 0);
    arrow->SetMode(GaugeMode::LinearWithArrow);
    arrow->SetOrientation(GaugeOrientation::Vertical);
    arrow->SetTitle(Tr("Glucose Level"));
    arrow->SetUnit("mmol/l");
    arrow->SetMaxValue(15.0);
    arrow->SetDecimalPlaces(1);
    arrow->AddRange(GaugeRangeSegment(0.0, 5.6, Color(80, 200, 120, 255), Tr("Normal")));
    arrow->AddRange(GaugeRangeSegment(5.6, 7.0, Color(255, 190, 60, 255), Tr("Borderline")));
    arrow->AddRange(GaugeRangeSegment(7.0, 15.0, Color(255, 100, 80, 255), Tr("Elevated")));
    auto arrowCard = CreateGaugeCard("arrow_c", arrow, 0.0f, 15.0f, 5.7f, "mmol/l", 1);
    AddGrid(gridContainer, arrowCard, 1, 1);

    // --- Linear Scale Radio Tuner ---
    auto scale = CreateGaugeDiagramElement("scale", 0, 0, 0, 0);
    scale->SetMode(GaugeMode::LinearScale);
    scale->SetTitle(Tr("Radio Tuner"));
    scale->SetUnit("MHz");
    scale->SetMinValue(180.0);
    scale->SetMaxValue(970.0);
    scale->AddThreshold(GaugeThreshold(180.0, Color(180, 180, 190, 255), "Galaxy"));
    scale->AddThreshold(GaugeThreshold(571.0, Color(180, 180, 190, 255), "Dukes"));
    scale->AddThreshold(GaugeThreshold(780.0, Color(180, 180, 190, 255), "Frasier"));
    scale->AddThreshold(GaugeThreshold(970.0, Color(180, 180, 190, 255), "Simpsons"));
    auto scaleCard = CreateGaugeCard("scale_c", scale, 180.0f, 970.0f, 571.0f, "MHz");
    AddGrid(gridContainer, scaleCard, 1, 2);

    AddFlex(tab, gridContainer, 1);
    return tab;
}

// =============================================================================
// TAB 3: SPECIALIZED GAUGES
// =============================================================================

static std::shared_ptr<UltraCanvasContainer> BuildSpecializedTab() {
    auto tab = MakeTab("SpecTab");

    SetVBox(tab, 10);

    AddFlex(tab, MakeTabTitle("SpecTitle",
            Tr("Specialized Gauges - Battery, Thermometer, Cylinder, Digital Clock, Digital")), 0);

    auto gridContainer = std::make_shared<UltraCanvasContainer>("SpecGrid");
    SetGrid2x3(gridContainer, 12);

    // --- Battery Bar pointer ---
    auto bat1 = CreateGaugeDiagramElement("bat1", 0, 0, 0, 0);
    bat1->SetMode(GaugeMode::Battery);
    bat1->SetTitle(Tr("Battery (Bar)"));
    bat1->SetBatteryStyle(GaugeBatteryStyle::BarPointer);
    bat1->SetShowBolt(true);
    auto bat1Card = CreateGaugeCard("bat1_c", bat1, 0.0f, 100.0f, 75.0f, "%");
    AddGrid(gridContainer, bat1Card, 0, 0);

    // --- Battery LED ---
    auto bat2 = CreateGaugeDiagramElement("bat2", 0, 0, 0, 0);
    bat2->SetMode(GaugeMode::Battery);
    bat2->SetTitle(Tr("Battery (LED)"));
    bat2->SetBatteryStyle(GaugeBatteryStyle::LedPointer);
    bat2->SetSegmentCount(10);
    auto bat2Card = CreateGaugeCard("bat2_c", bat2, 0.0f, 100.0f, 100.0f, "%");
    AddGrid(gridContainer, bat2Card, 0, 1);

    // --- Thermometer ---
    auto thermo = CreateGaugeDiagramElement("thermo", 0, 0, 0, 0);
    thermo->SetMode(GaugeMode::Thermometer);
    thermo->SetTitle(Tr("Temperature"));
    thermo->SetUnit("C");
    thermo->SetMinValue(-25.0);
    thermo->SetMaxValue(25.0);
    thermo->SetGaugeColor(Color(0, 180, 255, 255));
    thermo->SetDecimalPlaces(0);
    auto thermoCard = CreateGaugeCard("thermo_c", thermo, -25.0f, 25.0f, 12.0f, "C");
    AddGrid(gridContainer, thermoCard, 0, 2);

    // --- Cylinder Water ---
    auto cyl = CreateGaugeDiagramElement("cyl", 0, 0, 0, 0);
    cyl->SetMode(GaugeMode::Cylinder);
    cyl->SetTitle(Tr("Water"));
    cyl->SetUnit("ml");
    cyl->SetMaxValue(1000.0);
    cyl->SetGaugeColor(Color(0, 200, 200, 255));
    auto cylCard = CreateGaugeCard("cyl_c", cyl, 0.0f, 1000.0f, 1000.0f, "ml");
    AddGrid(gridContainer, cylCard, 1, 0);

    // --- Digital Clock (LED-style live clock) ---
    auto dclock = CreateGaugeDiagramElement("dclock", 0, 0, 0, 0);
    dclock->SetMode(GaugeMode::Digital);
    dclock->SetTitle(Tr("Clock"));
    dclock->SetDigitalClock(true);
    // Prefer an LED-style font if installed; fall back to Monospace otherwise.
    dclock->SetDigitalFontFamily("DSEG7 Classic,DSEG7 Modern,Digital-7,Monospace");
    dclock->SetGaugeColor(Color(0, 230, 80, 255)); // classic LED green
    auto dclockCard = std::make_shared<UltraCanvasContainer>("dclock_c", 0, 0, 0, 0);
    dclockCard->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
    dclockCard->SetBorders(1.0f, Color(218, 219, 228, 255));
    dclockCard->SetPadding(kCardPadding);
    SetVBox(dclockCard, 8);
    {
        auto dclockWrap = std::make_shared<UltraCanvasContainer>("dclock_GW", 0, 0, 0, 0);
        SetVBox(dclockWrap, 0);
        AddFlex(dclockWrap, dclock, 1);
        AddFlex(dclockCard, dclockWrap, 1);
        auto dclockInfo = MakeValueLabel("dclock_V", Tr("Live HH:MM:SS"));
        AddFlex(dclockCard, dclockInfo, 0);
    }
    AddGrid(gridContainer, dclockCard, 1, 1);

    // --- Digital LED ---
    auto digital = CreateGaugeDiagramElement("digital", 0, 0, 0, 0);
    digital->SetMode(GaugeMode::Digital);
    digital->SetTitle(Tr("LED Display"));
    digital->SetUnit("Hz");
    digital->SetMaxValue(9999.0);
    digital->SetDecimalPlaces(1);
    digital->SetShowGlow(true);
    digital->AddRange(GaugeRangeSegment(0.0, 5000.0, Color(0, 180, 255, 255)));
    digital->AddRange(GaugeRangeSegment(5000.0, 8000.0, Color(255, 200, 60, 255)));
    digital->AddRange(GaugeRangeSegment(8000.0, 9999.0, Color(255, 80, 80, 255)));
    auto digCard = CreateGaugeCard("dig_c", digital, 0.0f, 9999.0f, 1234.5f, "Hz", 1);
    AddGrid(gridContainer, digCard, 1, 2);

    AddFlex(tab, gridContainer, 1);
    return tab;
}

// =============================================================================
// TAB 4: ROUND GAUGES (configurable circular rings)
// =============================================================================

namespace {
    // A small captioned label above a control. It has no height of its own:
    // it wraps and is as tall as its lines, so neither the descenders nor a
    // longer translation are cut by the control below.
    inline std::shared_ptr<UltraCanvasLabel> MakeCaption(const std::string& id,
                                                         const std::string& text) {
        auto lbl = DemoKit::CreateText(id, text);
        lbl->SetFontSize(11);
        lbl->SetTextColor(DemoKit::Themed(Color(90, 90, 110, 255)));
        return lbl;
    }

    // Build `n` evenly spaced spectrum colours (blue -> cyan -> green -> yellow ->
    // red). Used to demo the Spectrum ring's up-to-100-colour fade: low values read
    // "cold" blue, high values "hot" red, with fine colour resolution in between.
    std::vector<Color> MakeSpectrumColors(int n) {
        auto hsv = [](float h, float s, float v) -> Color {
            float c = v * s;
            float x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
            float m = v - c;
            float r = 0, g = 0, b = 0;
            if (h <  60)      { r = c; g = x; b = 0; }
            else if (h < 120) { r = x; g = c; b = 0; }
            else if (h < 180) { r = 0; g = c; b = x; }
            else if (h < 240) { r = 0; g = x; b = c; }
            else if (h < 300) { r = x; g = 0; b = c; }
            else              { r = c; g = 0; b = x; }
            return Color(static_cast<uint8_t>((r + m) * 255.0f),
                         static_cast<uint8_t>((g + m) * 255.0f),
                         static_cast<uint8_t>((b + m) * 255.0f), 255);
        };
        std::vector<Color> out;
        out.reserve(std::max(1, n));
        for (int i = 0; i < n; i++) {
            float t = (n <= 1) ? 0.0f : static_cast<float>(i) / static_cast<float>(n - 1);
            out.push_back(hsv(240.0f * (1.0f - t), 0.90f, 0.95f));  // 240 (blue) -> 0 (red)
        }
        return out;
    }

    // ---- C++ code generation for the interactive playground gauge -------------
    // These turn the live gauge configuration into copy-pasteable source so the
    // "Code" button can show exactly how to reproduce the current choices.
    inline std::string ColorCode(const Color& c) {
        std::ostringstream o;
        o << "Color(" << (int)c.r << ", " << (int)c.g << ", " << (int)c.b << ", " << (int)c.a << ")";
        return o.str();
    }
    inline std::string FloatCode(float v) {
        std::ostringstream o; o << std::fixed << std::setprecision(1) << v << "f"; return o.str();
    }
    inline const char* RingStyleName(GaugeRingStyle s) {
        switch (s) {
            case GaugeRingStyle::SolidArc:      return "GaugeRingStyle::SolidArc";
            case GaugeRingStyle::Segmented:     return "GaugeRingStyle::Segmented";
            case GaugeRingStyle::Dashed:        return "GaugeRingStyle::Dashed";
            case GaugeRingStyle::SegmentedRing: return "GaugeRingStyle::SegmentedRing";
            case GaugeRingStyle::Spectrum:      return "GaugeRingStyle::Spectrum";
        }
        return "GaugeRingStyle::SolidArc";
    }
    inline const char* SegStyleName(GaugeRingSegmentStyle s) {
        switch (s) {
            case GaugeRingSegmentStyle::Bars:   return "GaugeRingSegmentStyle::Bars";
            case GaugeRingSegmentStyle::Dots:   return "GaugeRingSegmentStyle::Dots";
            case GaugeRingSegmentStyle::Blocks: return "GaugeRingSegmentStyle::Blocks";
        }
        return "GaugeRingSegmentStyle::Blocks";
    }
    inline const char* FillStyleName(GaugeFillStyle s) {
        switch (s) {
            case GaugeFillStyle::NoFill:        return "GaugeFillStyle::NoFill";
            case GaugeFillStyle::StraightLevel: return "GaugeFillStyle::StraightLevel";
            case GaugeFillStyle::WavedLevel:    return "GaugeFillStyle::WavedLevel";
        }
        return "GaugeFillStyle::NoFill";
    }
    inline const char* CenterContentName(GaugeRingCenterContent c) {
        switch (c) {
            case GaugeRingCenterContent::TextLabel: return "GaugeRingCenterContent::TextLabel";
            case GaugeRingCenterContent::Icon:      return "GaugeRingCenterContent::Icon";
            case GaugeRingCenterContent::NoContent: return "GaugeRingCenterContent::NoContent";
        }
        return "GaugeRingCenterContent::NoContent";
    }
    inline const char* RingIconName(GaugeRingIcon i) {
        return i == GaugeRingIcon::Bolt ? "GaugeRingIcon::Bolt" : "GaugeRingIcon::Battery";
    }

    // Emit C++ that recreates the round gauge for the current playground choices.
    std::string GenerateGaugeCode(const UltraCanvasGaugeDiagramElement* g) {
        const GaugeRingStyle style = g->GetRingStyle();
        std::ostringstream o;
        o << "// C++ generated from the current Round Gauges playground choices.\n";
        o << "// Drop this into a function that returns/adds the gauge element.\n\n";
        o << "auto gauge = CreateGaugeDiagramElement(\"gauge\", 0, 0, 272, 374);\n";
        o << "gauge->SetMode(GaugeMode::CircularRing);\n";
        o << "gauge->SetRingStyle(" << RingStyleName(style) << ");\n";
        o << "gauge->SetRingThickness(" << FloatCode(g->GetRingThickness()) << ");\n";

        if (style == GaugeRingStyle::Segmented || style == GaugeRingStyle::Dashed) {
            o << "gauge->SetRingSegmentStyle(" << SegStyleName(g->GetRingSegmentStyle()) << ");\n";
            o << "gauge->SetRingSegmentCount(" << g->GetRingSegmentCount() << ");\n";
        } else if (style == GaugeRingStyle::SegmentedRing) {
            o << "gauge->SetRingSegmentCount(" << g->GetRingSegmentCount() << ");\n";
            o << "gauge->SetRingSegmentRounded(" << (g->GetRingSegmentRounded() ? "true" : "false") << ");\n";
            o << "gauge->SetRingBorder(" << (g->GetRingBorder() ? "true" : "false") << ");\n";
        }

        o << "gauge->SetFillStyle(" << FillStyleName(g->GetFillStyle()) << ");\n";
        o << "gauge->SetGaugeColor(" << ColorCode(g->GetGaugeColor()) << ");\n";
        o << "gauge->SetTrackColor(" << ColorCode(g->GetTrackColor()) << ");\n";
        o << "gauge->SetRingFaded(" << (g->GetRingFaded() ? "true" : "false") << ");\n";
        o << "gauge->SetFillFaded(" << (g->GetFillFaded() ? "true" : "false") << ");\n";

        if (style == GaugeRingStyle::Spectrum) {
            const auto& cols = g->GetRingGradientColors();
            o << "\nstd::vector<Color> spectrum = {\n";
            for (size_t i = 0; i < cols.size(); i++) {
                o << (i % 4 == 0 ? "    " : " ") << ColorCode(cols[i]) << ",";
                if (i % 4 == 3) o << "\n";
            }
            if (cols.size() % 4 != 0) o << "\n";
            o << "};\n";
            o << "gauge->SetRingGradientColors(spectrum);  // up to 100 colours\n\n";
        }

        const GaugeRingCenterContent cc = g->GetRingCenterContent();
        if (cc == GaugeRingCenterContent::TextLabel) {
            o << "gauge->SetRingCenterLabel(\"" << g->GetRingCenterLabel() << "\");\n";
        } else if (cc == GaugeRingCenterContent::Icon) {
            o << "gauge->SetRingCenterIcon(" << RingIconName(g->GetRingCenterIcon()) << ");\n";
        }
        o << "gauge->SetRingCenterContent(" << CenterContentName(cc) << ");\n";

        if (!g->GetUnit().empty()) o << "gauge->SetUnit(\"" << g->GetUnit() << "\");\n";
        o << "gauge->SetValue(" << g->GetValue() << ");\n";
        return o.str();
    }

    // Open a popup window showing `code` in an editable, syntax-highlighted text
    // area. The window is kept alive by a static handle (one popup at a time) and
    // closes on Escape.
    void ShowGaugeCodePopup(const std::string& code) {
        static std::shared_ptr<UltraCanvasWindow> codeWindow;
        WindowConfig wc;
        wc.title = Tr("Generated C++ - Round Gauge");
        wc.width = 760;
        wc.height = 560;
        wc.resizable = true;
        wc.type = WindowType::Standard;
        codeWindow = CreateWindow(wc);
        if (!codeWindow || !codeWindow->IsCreated()) return;
        codeWindow->CenterOnActiveWindow();   // over the demo's window, on its monitor

        auto editor = std::make_shared<UltraCanvasTextArea>("GaugeCodeEditor");
        editor->layout.display = CSSLayout::DisplayType::Block;
        editor->size.width = CSSLayout::Dimension::Vw(100);
        editor->size.height = CSSLayout::Dimension::Vh(100);
        editor->SetText(code);
        editor->SetShowLineNumbers(true);
        editor->SetHighlightSyntax(true);
        editor->SetProgrammingLanguageByExtension("cpp");
        editor->SetFontSize(12);
        // Editable on purpose (not read-only) so the code can be tweaked/copied.

        codeWindow->SetEventCallback([](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
                if (auto tw = event.targetWindow.lock()) static_cast<UltraCanvasWindow*>(tw.get())->Close();
                return true;
            }
            return false;
        });
        codeWindow->AddChild(editor);
        codeWindow->Show();
    }

    // Apply a named style preset to a CircularRing gauge (used by the showcase cards).
    void ApplyRoundPreset(const std::shared_ptr<UltraCanvasGaugeDiagramElement>& g,
                          GaugeRingStyle rs, GaugeRingSegmentStyle ss,
                          GaugeFillStyle fs, float thickness, int segCount,
                          const Color& color) {
        g->SetMode(GaugeMode::CircularRing);
        g->SetRingStyle(rs);
        g->SetRingSegmentStyle(ss);
        g->SetFillStyle(fs);
        g->SetRingThickness(thickness);
        g->SetRingSegmentCount(segCount);
        g->SetGaugeColor(color);
    }
}

static std::shared_ptr<UltraCanvasContainer> BuildRoundGaugesTab() {
    auto tab = MakeTab("RoundTab");
    SetVBox(tab, 10);

    AddFlex(tab, MakeTabTitle("RoundTitle",
            Tr("Round Gauges - ring width, indicator/segment style, surface fill, centre content & faded colours")), 0);

    // Body: interactive playground (left) + style showcase grid (right).
    auto body = std::make_shared<UltraCanvasContainer>("RoundBody");
    SetHBox(body, 12);

    // ---------------------------------------------------------------------
    // LEFT: interactive playground card with full controls
    // ---------------------------------------------------------------------
    auto panel = std::make_shared<UltraCanvasContainer>("RoundPanel", 0, 0, 320, 0);
    panel->size.width = CSSLayout::Dimension::Px(320);
    panel->SetBackgroundColor(DemoKit::Themed(Color(255, 255, 255, 255)));
    panel->SetBorders(1.0f, Color(218, 219, 228, 255));
    panel->SetPadding(kCardPadding);
    // Tight 2px row gap: it both makes the caption-to-control spacing uniform
    // (sliders no longer sit farther from their titles than the dropdowns do)
    // and frees the vertical space that lets the gauge below grow — the gauge
    // wrap flex-grows into the reclaimed room, more than doubling the ring
    // radius. The 2px gap also gives the gauge-to-first-label margin asked for.
    SetVBox(panel, 2);

    // Panel sliders use a box height equal to the slider handle (16px) instead
    // of kSliderH (22px). At 22px the 16px handle was vertically centred, adding
    // ~3px of dead space above it that made each slider sit lower than its
    // caption; at 16px the handle fills the box, so slider-to-title spacing
    // matches the dropdown-to-title spacing exactly.
    constexpr float kPanelSliderH = 16.0f;

    auto playGauge = CreateGaugeDiagramElement("round_play", 0, 0, 0, 0);
    playGauge->SetMode(GaugeMode::CircularRing);
    // No title on the playground gauge: it lets the ring use the full panel
    // height so the main gauge stays clearly the largest one on the tab.
    playGauge->SetUnit("%");
    playGauge->SetGaugeColor(Color(0, 200, 140, 255));
    playGauge->SetRingThickness(10.0f);
    playGauge->SetRingStyle(GaugeRingStyle::SolidArc);
    playGauge->SetRingGradientColors(MakeSpectrumColors(100));  // used by the Spectrum style
    playGauge->SetValue(74.0);

    auto gaugeWrap = std::make_shared<UltraCanvasContainer>("round_play_GW", 0, 0, 0, 0);
    SetVBox(gaugeWrap, 0);
    AddFlex(gaugeWrap, playGauge, 1);
    AddFlex(panel, gaugeWrap, 1);

    auto gPtr = playGauge.get();

    // "Code" button — a small bordered button overlaid at the bottom-right of the
    // gauge display (over the choices below). It generates the C++ for the current
    // choices and shows it in a popup window with an editable text area.
    // As wide as its text, at least the old 50 px.
    auto codeBtn = std::make_shared<UltraCanvasButton>("round_codebtn", 0, 0, 0, 20, Tr("Code"));
    {
        CSSLayout::BoxConstraints limits;
        limits.minWidth = CSSLayout::Dimension::Px(50);
        codeBtn->boxConstraints = limits;
    }
    codeBtn->SetFontSize(10.0f);
    codeBtn->SetBorder(1.0f, Color(150, 150, 165, 255));
    codeBtn->SetColors(Color(255, 255, 255, 235), Color(235, 238, 245, 255));
    codeBtn->SetTextColors(Color(70, 70, 90, 255));
    codeBtn->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute)
                       .SetPositionInsets(CSSLayout::Position{
                           CSSLayout::Dimension::Auto(),   // top
                           CSSLayout::Dimension::Px(6),    // right
                           CSSLayout::Dimension::Px(6),    // bottom
                           CSSLayout::Dimension::Auto()}); // left
    codeBtn->SetOnClick([gPtr]() { ShowGaugeCodePopup(GenerateGaugeCode(gPtr)); });
    gaugeWrap->AddChild(codeBtn);

    // --- Value slider ---
    auto valSlider = std::make_shared<UltraCanvasSlider>("round_val", 0, 0, 0, kPanelSliderH);
    valSlider->SetOrientation(SliderOrientation::Horizontal);
    valSlider->SetRange(0.0f, 100.0f);
    valSlider->SetValue(74.0f);
    auto valCap = MakeCaption("round_val_cap", TrF("Value: {0} %", 74));
    auto valCapPtr = valCap.get();
    valSlider->onValueChanged = [gPtr, valCapPtr](float v) {
        gPtr->SetValue(static_cast<double>(v));
        valCapPtr->SetText(TrF("Value: {0} %", std::lround(v)));
    };
    AddFlex(panel, valCap, 0);
    AddFlex(panel, valSlider, 0);

    // --- Indicator width slider ---
    auto widthSlider = std::make_shared<UltraCanvasSlider>("round_width", 0, 0, 0, kPanelSliderH);
    widthSlider->SetOrientation(SliderOrientation::Horizontal);
    widthSlider->SetRange(2.0f, 24.0f);
    widthSlider->SetValue(10.0f);
    auto widthCap = MakeCaption("round_width_cap", TrF("Indicator width: {0} px", 10));
    auto widthCapPtr = widthCap.get();
    widthSlider->onValueChanged = [gPtr, widthCapPtr](float v) {
        gPtr->SetRingThickness(v);
        widthCapPtr->SetText(TrF("Indicator width: {0} px", std::lround(v)));
    };
    AddFlex(panel, widthCap, 0);
    AddFlex(panel, widthSlider, 0);

    // --- Indicator style dropdown ---
    // (Determines whether the segment-options group below is active.)
    auto styleCap = MakeCaption("round_style_cap", Tr("Indicator style"));
    AddFlex(panel, styleCap, 0);
    auto styleDrop = std::make_shared<UltraCanvasDropdown>("round_style", 0, 0, 0, 26);
    styleDrop->AddItem(Tr("Solid line arc"));
    styleDrop->AddItem(Tr("Segmented"));
    styleDrop->AddItem(Tr("Dashed / ticks"));
    styleDrop->AddItem(Tr("Segmented ring (chunky)"));
    styleDrop->AddItem(Tr("Spectrum (100 colours)"));
    styleDrop->SetSelectedIndex(0);
    AddFlex(panel, styleDrop, 0);   // onSelectionChanged wired up once the group exists

    // ===== Segment-options group =====
    // These controls only affect the segmented indicator styles (Segmented,
    // Dashed and Segmented ring). They are grouped here under one header and
    // disabled together whenever a non-segmented style (Solid arc / Spectrum)
    // is selected.
    auto segGroupHeader = MakeCaption("round_seg_group", Tr("Segment options"));
    segGroupHeader->SetFontWeight(FontWeight::Bold);
    AddFlex(panel, segGroupHeader, 0);

    // --- Segment count slider ---
    auto countSlider = std::make_shared<UltraCanvasSlider>("round_count", 0, 0, 0, kPanelSliderH);
    countSlider->SetOrientation(SliderOrientation::Horizontal);
    countSlider->SetRange(4.0f, 72.0f);
    countSlider->SetValue(36.0f);
    countSlider->SetStep(1.0f);
    auto countCap = MakeCaption("round_count_cap", TrF("Segment count: {0}", 36));
    auto countCapPtr = countCap.get();
    countSlider->onValueChanged = [gPtr, countCapPtr](float v) {
        gPtr->SetRingSegmentCount(static_cast<int>(v));
        countCapPtr->SetText(TrF("Segment count: {0}", static_cast<int>(v)));
    };
    AddFlex(panel, countCap, 0);
    AddFlex(panel, countSlider, 0);

    // --- Segment style dropdown (Segmented / Dashed) ---
    auto segCap = MakeCaption("round_seg_cap", Tr("Segment style (Segmented / Dashed)"));
    AddFlex(panel, segCap, 0);
    auto segDrop = std::make_shared<UltraCanvasDropdown>("round_seg", 0, 0, 0, 26);
    segDrop->AddItem(Tr("Blocks (rounded chunks)"));
    segDrop->AddItem(Tr("Bars (radial ticks)"));
    segDrop->AddItem(Tr("Dots"));
    segDrop->SetSelectedIndex(0);
    segDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        switch (idx) {
            case 1: gPtr->SetRingSegmentStyle(GaugeRingSegmentStyle::Bars); break;
            case 2: gPtr->SetRingSegmentStyle(GaugeRingSegmentStyle::Dots); break;
            default: gPtr->SetRingSegmentStyle(GaugeRingSegmentStyle::Blocks); break;
        }
    };
    AddFlex(panel, segDrop, 0);

    // --- Segment ends dropdown (Segmented ring) ---
    auto endsCap = MakeCaption("round_ends_cap", Tr("Segment ends (Segmented ring)"));
    AddFlex(panel, endsCap, 0);
    auto endsDrop = std::make_shared<UltraCanvasDropdown>("round_ends", 0, 0, 0, 26);
    endsDrop->AddItem(Tr("Rounded"));
    endsDrop->AddItem(Tr("Sharp"));
    endsDrop->SetSelectedIndex(0);
    endsDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        gPtr->SetRingSegmentRounded(idx == 0);
    };
    AddFlex(panel, endsDrop, 0);

    // --- Border dropdown (Segmented ring) ---
    auto borderCap = MakeCaption("round_border_cap", Tr("Segment border (Segmented ring)"));
    AddFlex(panel, borderCap, 0);
    auto borderDrop = std::make_shared<UltraCanvasDropdown>("round_border", 0, 0, 0, 26);
    borderDrop->AddItem(Tr("Off"));
    borderDrop->AddItem(Tr("On"));
    borderDrop->SetSelectedIndex(0);
    borderDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        gPtr->SetRingBorder(idx == 1);
    };
    AddFlex(panel, borderDrop, 0);

    // Enable/disable the whole segment-options group from the indicator style.
    std::vector<UltraCanvasUIElement*> segGroup = {
        segGroupHeader.get(), countCap.get(), countSlider.get(),
        segCap.get(), segDrop.get(), endsCap.get(), endsDrop.get(),
        borderCap.get(), borderDrop.get()
    };
    auto setSegGroupEnabled = [segGroup](bool en) {
        for (auto* e : segGroup) e->SetDisabled(!en);
    };
    // Segmented (1), Dashed (2) and Segmented ring (3) use the segment options;
    // Solid arc (0) and Spectrum (4) do not.
    styleDrop->onSelectionChanged = [gPtr, setSegGroupEnabled](int idx, const DropdownItem&) {
        switch (idx) {
            case 1: gPtr->SetRingStyle(GaugeRingStyle::Segmented); break;
            case 2: gPtr->SetRingStyle(GaugeRingStyle::Dashed); break;
            case 3: gPtr->SetRingStyle(GaugeRingStyle::SegmentedRing); break;
            case 4: gPtr->SetRingStyle(GaugeRingStyle::Spectrum); break;
            default: gPtr->SetRingStyle(GaugeRingStyle::SolidArc); break;
        }
        setSegGroupEnabled(idx == 1 || idx == 2 || idx == 3);
    };
    // Initial style is Solid arc, so the segment options start disabled.
    setSegGroupEnabled(false);

    // --- Surface fill dropdown ---
    auto fillCap = MakeCaption("round_fill_cap", Tr("Surface fill"));
    AddFlex(panel, fillCap, 0);
    auto fillDrop = std::make_shared<UltraCanvasDropdown>("round_fill", 0, 0, 0, 26);
    fillDrop->AddItem(Tr("None (open centre)"));
    fillDrop->AddItem(Tr("Straight liquid line"));
    fillDrop->AddItem(Tr("Waved liquid line"));
    fillDrop->SetSelectedIndex(0);
    fillDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        switch (idx) {
            case 1: gPtr->SetFillStyle(GaugeFillStyle::StraightLevel); break;
            case 2: gPtr->SetFillStyle(GaugeFillStyle::WavedLevel); break;
            default: gPtr->SetFillStyle(GaugeFillStyle::NoFill); break;
        }
    };
    AddFlex(panel, fillDrop, 0);

    // --- Centre content dropdown ---
    auto centerCap = MakeCaption("round_center_cap", Tr("Centre content"));
    AddFlex(panel, centerCap, 0);
    auto centerDrop = std::make_shared<UltraCanvasDropdown>("round_center", 0, 0, 0, 26);
    centerDrop->AddItem(Tr("Value only"));
    centerDrop->AddItem(Tr("Text label"));
    centerDrop->AddItem(Tr("Battery icon"));
    centerDrop->AddItem(Tr("Bolt icon"));
    centerDrop->SetSelectedIndex(0);
    centerDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        switch (idx) {
            case 1:
                gPtr->SetRingCenterLabel(Tr("Battery"));
                gPtr->SetRingCenterContent(GaugeRingCenterContent::TextLabel);
                break;
            case 2:
                gPtr->SetRingCenterIcon(GaugeRingIcon::Battery);
                gPtr->SetRingCenterContent(GaugeRingCenterContent::Icon);
                break;
            case 3:
                gPtr->SetRingCenterIcon(GaugeRingIcon::Bolt);
                gPtr->SetRingCenterContent(GaugeRingCenterContent::Icon);
                break;
            default:
                gPtr->SetRingCenterContent(GaugeRingCenterContent::NoContent);
                break;
        }
    };
    AddFlex(panel, centerDrop, 0);

    // --- Faded colours dropdown ---
    auto fadeCap = MakeCaption("round_fade_cap", Tr("Faded colours"));
    AddFlex(panel, fadeCap, 0);
    auto fadeDrop = std::make_shared<UltraCanvasDropdown>("round_fade", 0, 0, 0, 26);
    fadeDrop->AddItem(Tr("Off"));
    fadeDrop->AddItem(Tr("Ring"));
    fadeDrop->AddItem(Tr("Fill"));
    fadeDrop->AddItem(Tr("Ring + Fill"));
    fadeDrop->SetSelectedIndex(0);
    fadeDrop->onSelectionChanged = [gPtr](int idx, const DropdownItem&) {
        gPtr->SetRingFaded(idx == 1 || idx == 3);
        gPtr->SetFillFaded(idx == 2 || idx == 3);
    };
    AddFlex(panel, fadeDrop, 0);

    AddFlex(body, panel, 0);

    // ---------------------------------------------------------------------
    // RIGHT: showcase grid of style presets (each a value-controllable card)
    // ---------------------------------------------------------------------
    auto grid = std::make_shared<UltraCanvasContainer>("RoundGrid", 0, 0, 0, 0);
    SetGrid3x3(grid, 12);

    // 1) Thick solid round gauge
    auto g1 = CreateGaugeDiagramElement("rp1", 0, 0, 0, 0);
    ApplyRoundPreset(g1, GaugeRingStyle::SolidArc, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::NoFill, 16.0f, 36, Color(160, 230, 40, 255));
    g1->SetTitle(Tr("Solid Arc"));
    g1->SetUnit("%");
    g1->SetTrackColor(Color(50, 60, 30, 255));
    AddGrid(grid, CreateGaugeCard("rp1_c", g1, 0.0f, 100.0f, 74.0f, "%", 0, -1.0f, false), 0, 0);

    // 2) Spectrum fade through 100 colours (maximum-indication option)
    auto g2 = CreateGaugeDiagramElement("rp2", 0, 0, 0, 0);
    ApplyRoundPreset(g2, GaugeRingStyle::Spectrum, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::NoFill, 16.0f, 12, Color(160, 230, 40, 255));
    g2->SetRingGradientColors(MakeSpectrumColors(100));  // up to 100 colour stops
    g2->SetTitle(Tr("Spectrum (100 colours)"));
    g2->SetUnit("%");
    AddGrid(grid, CreateGaugeCard("rp2_c", g2, 0.0f, 100.0f, 72.0f, "%", 0, -1.0f, false), 0, 1);

    // 3) Dashed radial bars (tachymeter)
    auto g3 = CreateGaugeDiagramElement("rp3", 0, 0, 0, 0);
    ApplyRoundPreset(g3, GaugeRingStyle::Dashed, GaugeRingSegmentStyle::Bars,
                     GaugeFillStyle::NoFill, 14.0f, 60, Color(40, 130, 245, 255));
    g3->SetTitle(Tr("Dashed Bars"));
    g3->SetUnit("%");
    g3->SetTrackColor(Color(40, 46, 60, 255));
    AddGrid(grid, CreateGaugeCard("rp3_c", g3, 0.0f, 100.0f, 62.0f, "%", 0, -1.0f, false), 0, 2);

    // 4) Dots ring — 12 dots, each with a small border, the null (zero) position
    // at the bottom of the circle, and dot colour driven by the current value
    // (green when high, fading through yellow/orange to red when low).
    auto g4 = CreateGaugeDiagramElement("rp4", 0, 0, 0, 0);
    ApplyRoundPreset(g4, GaugeRingStyle::Segmented, GaugeRingSegmentStyle::Dots,
                     GaugeFillStyle::NoFill, 12.0f, 12, Color(120, 90, 240, 255));
    g4->SetRingStartAngleDeg(90.0f);     // value 0 sits at the bottom (6 o'clock)
    g4->SetRingValueColorBands(true);    // green -> yellow -> orange -> red by value
    g4->SetTitle(Tr("Dots"));
    g4->SetUnit("%");
    AddGrid(grid, CreateGaugeCard("rp4_c", g4, 0.0f, 100.0f, 55.0f, "%", 0, -1.0f, false), 1, 0);

    // 5) Straight liquid fill with faded fill colour
    auto g5 = CreateGaugeDiagramElement("rp5", 0, 0, 0, 0);
    ApplyRoundPreset(g5, GaugeRingStyle::SolidArc, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::StraightLevel, 8.0f, 36, Color(0, 150, 230, 255));
    g5->SetFillFaded(true);
    g5->SetTitle(Tr("Straight Fill (faded)"));
    g5->SetUnit("%");
    AddGrid(grid, CreateGaugeCard("rp5_c", g5, 0.0f, 100.0f, 60.0f, "%", 0, -1.0f, false), 1, 1);

    // 6) Waved liquid fill (battery look) with faded fill colour
    auto g6 = CreateGaugeDiagramElement("rp6", 0, 0, 0, 0);
    ApplyRoundPreset(g6, GaugeRingStyle::SolidArc, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::WavedLevel, 8.0f, 36, Color(255, 90, 30, 255));
    g6->SetFillFaded(true);
    g6->SetTitle(Tr("Waved Fill (faded)"));
    g6->SetUnit("%");
    AddGrid(grid, CreateGaugeCard("rp6_c", g6, 0.0f, 100.0f, 18.0f, "%", 0, -1.0f, false), 1, 2);

    // 7) Segmented ring, rounded ends + battery icon centre (reference image 1)
    auto g7 = CreateGaugeDiagramElement("rp7", 0, 0, 0, 0);
    ApplyRoundPreset(g7, GaugeRingStyle::SegmentedRing, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::NoFill, 18.0f, 8, Color(0, 220, 0, 255));
    g7->SetRingSegmentRounded(true);
    g7->SetRingCenterIcon(GaugeRingIcon::Battery);
    g7->SetRingCenterContent(GaugeRingCenterContent::Icon);
    g7->SetTitle(Tr("Segmented Ring + Icon"));
    AddGrid(grid, CreateGaugeCard("rp7_c", g7, 0.0f, 100.0f, 75.0f, "", 0, -1.0f, false), 2, 0);

    // 8) Segmented ring, sharp ends + text label centre (reference image 2)
    auto g8 = CreateGaugeDiagramElement("rp8", 0, 0, 0, 0);
    ApplyRoundPreset(g8, GaugeRingStyle::SegmentedRing, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::NoFill, 18.0f, 8, Color(0, 220, 0, 255));
    g8->SetRingSegmentRounded(false);
    g8->SetRingCenterLabel(Tr("Battery"));
    g8->SetRingCenterContent(GaugeRingCenterContent::TextLabel);
    g8->SetTitle(Tr("Segmented Ring + Label"));
    AddGrid(grid, CreateGaugeCard("rp8_c", g8, 0.0f, 100.0f, 75.0f, "", 0, -1.0f, false), 2, 1);

    // 9) Faded ring colour (soft two-tone gradient sweep)
    auto g9 = CreateGaugeDiagramElement("rp9", 0, 0, 0, 0);
    ApplyRoundPreset(g9, GaugeRingStyle::SolidArc, GaugeRingSegmentStyle::Blocks,
                     GaugeFillStyle::NoFill, 14.0f, 36, Color(120, 200, 40, 255));
    g9->SetRingFaded(true);
    g9->SetTrackColor(Color(60, 70, 35, 255));
    g9->SetTitle(Tr("Faded Ring"));
    g9->SetUnit("%");
    AddGrid(grid, CreateGaugeCard("rp9_c", g9, 0.0f, 100.0f, 47.0f, "%", 0, -1.0f, false), 2, 2);

    AddFlex(body, grid, 1);
    AddFlex(tab, body, 1);
    return tab;
}

// =============================================================================
// MAIN ENTRY POINT
// =============================================================================

std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateGaugeExamples() {
    auto page = DemoKit::CreatePage("GaugeExamples", Tr("Gauges"),
            Tr("Mode-driven gauges: analog dials, progress/LED bars, "
            "circular rings, batteries, thermometers, clocks and digital panels"));

    auto card = DemoKit::AddCard(page, "GaugeCard");

    // The tabs keep their 860 px height and take the page's width, at least
    // the 920 px the 3-column grids were laid out for (a narrower window
    // scrolls instead of squeezing the gauges).
    auto tabs = std::make_shared<UltraCanvasTabbedContainer>(
        "GaugeTabs", 0, 0, 920, 860);
    DemoKit::StyleTabs(tabs);
    tabs->SetTabHeight(32);
    DemoKit::AddStretched(card, tabs);
    CSSLayout::BoxConstraints limits;
    limits.minWidth = CSSLayout::Dimension::Px(920);
    tabs->boxConstraints = limits;

    tabs->AddTab(Tr("Round Gauges"), BuildRoundGaugesTab());
    tabs->AddTab(Tr("Progress & Linear"), BuildProgressTab());
    tabs->AddTab(Tr("Specialized"), BuildSpecializedTab());
    tabs->AddTab(Tr("Analog"), BuildAnalogTab());
    tabs->AddTab(Tr("Clocks"), BuildClocksTab());
    tabs->SetActiveTab(0);

    return page;
}

} // namespace UltraCanvas

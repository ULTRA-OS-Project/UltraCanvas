// Apps/UltraDesktop/ui/UltraDesktopClockPanel.cpp
// The clock panel. See the header.
// Version: 0.3.0 - the face in the design of the bar's clock; a button to its settings
// Version: 0.2.0 - the face, its hands and ticks in the panel colours (a dark
//                  face in a dark look); the figures' panel keeps its display look
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopClockPanel.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopToolbarClock.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr int kPanelWidth = 320;
constexpr int kPanelHeight = 600;
// The figures: a seven-segment display, green on black in either look.
const Color kDigitsGround(20, 20, 20, 255);
const Color kDigitsLit(120, 220, 160, 255);
const Color kDigitsText(220, 220, 220, 255);

} // namespace

UltraDesktopClockPanel::UltraDesktopClockPanel() : UltraDesktopPopupPanel(Tr("Clock"), kPanelWidth, kPanelHeight) {}

void UltraDesktopClockPanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(10, 12, 12, 12);

    // The face: the gauge's analog clock, ticking on its own timer.
    auto face = CreateGaugeDiagramElement("clock.face", 0, 0, kPanelWidth - 24, 250);
    face->SetMode(GaugeMode::AnalogClock);
    // The face in the panel's raised colour, the hands in its text colour
    // and the ticks and numbers muted: dark on light, or light on dark.
    face->SetBackgroundColor(PanelColors().raised);
    face->SetTextColor(PanelColors().text);
    face->SetClockHandColor(PanelColors().text);
    face->SetClockTickColor(PanelColors().muted);
    face->SetTrackColor(PanelColors().row);
    face->SetGaugeColor(PanelColors().link);
    face->SetShowLabels(true);
    // The bar's design; a line of figures is what stands under the face, so
    // for those the plain dial.
    const GaugeClockDesign design = ClockDesignOf(clock_);
    face->SetClockDesign(IsGaugeClockDial(design) ? design : GaugeClockDesign::Classic);
    face->SetClockSeconds(clock_.seconds);
    face->SetClockHours(ClockHoursOf(clock_));
    face->layoutItem.SetFlexShrink(0.0f);
    face->SetElementSize(Size2Df(static_cast<float>(kPanelWidth - 24), 250));
    window.AddChild(face);

    // The same time in figures: the gauge's digital panel in clock mode.
    auto digits = CreateGaugeDiagramElement("clock.digits", 0, 0, kPanelWidth - 24, 72);
    digits->SetMode(GaugeMode::Digital);
    digits->SetDigitalClock(true);
    digits->SetClockSeconds(clock_.seconds);
    digits->SetClockHours(ClockHoursOf(clock_));
    digits->SetDigitalFontFamily("DSEG7 Classic,DSEG7 Modern,Digital-7,Monospace");
    digits->SetGaugeColor(kDigitsLit);
    digits->SetBackgroundColor(kDigitsGround);
    digits->SetTextColor(kDigitsText);   // on its own black ground, not the panel's
    digits->layoutItem.SetFlexShrink(0.0f);
    digits->SetElementSize(Size2Df(static_cast<float>(kPanelWidth - 24), 72));
    window.AddChild(digits);

    auto today = CreateLabel("clock.today", 0, 0, kPanelWidth - 24, 24, TodayInWords());
    today->SetFontSize(12.0f);
    today->SetTextColor(PanelColors().text);
    today->SetAlignment(TextAlignment::Center);
    today->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(today);

    // The month, today marked. Looking at other months is allowed; nothing
    // is chosen here, so a click changes nothing.
    const std::tm now = ClockNow();
    auto month = std::make_shared<UltraCanvasCalendarView>("clock.month", 0, 0, kPanelWidth - 24, 220);
    month->SetFirstDayOfWeek(1);
    month->SetSelectedDate(UCDate(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday));
    month->SetVisibleMonth(now.tm_year + 1900, now.tm_mon + 1);
    month->SetShowFooter(false);
    month->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    month->SetElementSize(Size2Df(static_cast<float>(kPanelWidth - 24), 220));
    window.AddChild(month);

    auto foot = CreateContainer("clock.foot", 0, 0, 0, 0);
    foot->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    foot->layoutItem.SetFlexShrink(0.0f);
    auto settings = std::make_shared<UltraCanvasButton>("clock.settings", 0, 0, 170, 26, Tr("Clock settings..."));
    settings->SetStyle(ButtonStyle::FromTheme());
    settings->layoutItem.SetFlexShrink(0.0f);
    settings->onClick = [this]() {
        CloseSoon();
        if (onSettings) onSettings();
    };
    foot->AddChild(settings);
    auto hint = CreateLabel("clock.hint", Tr("Escape closes"));
    hint->SetFontSize(8.5f);
    hint->SetTextColor(PanelColors().muted);
    hint->SetAlignment(TextAlignment::Right);
    hint->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    foot->AddChild(hint);
    window.AddChild(foot);
}

} // namespace UltraDesktop

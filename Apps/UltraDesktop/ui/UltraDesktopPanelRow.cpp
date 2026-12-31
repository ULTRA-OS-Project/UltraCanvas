// Apps/UltraDesktop/ui/UltraDesktopPanelRow.cpp
// The Wi-Fi and Bluetooth panels' rows and status line. See the header.
// Version: 0.3.1 - the corners are the theme's
// Version: 0.3.0 - The signal's bar has five sections
// Version: 0.2.0 - A signal's strength as a bar of four sections under a row's button
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopPanelRow.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasUIElement.h"

#include <algorithm>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kRowPadding = 4;   // above and below
constexpr int kRowLine = 26;     // the name and the buttons
constexpr int kRowBetween = 2;
constexpr int kRowDetail = 16;
static_assert(kPanelRowHeight == 2 * kRowPadding + kRowLine + kRowBetween + kRowDetail, "the row's parts make its height");

constexpr int kSignalSections = 5;
constexpr int kSignalStep = 100 / kSignalSections;   // the percent a section stands for
constexpr int kSignalSectionGap = 2;

constexpr int kMessageLines = 2;      // kept free, so the foot does not jump when a text comes
constexpr int kMessageMostLines = 5;
constexpr int kMessageLine = 17;      // a line of the status line's font
} // namespace

PanelRow MakePanelRow(const std::string& id, const std::string& name, const std::string& detail, bool highlighted) {
    PanelRow made;
    made.row = CreateContainer(id, 0, 0, 0, kPanelRowHeight);
    made.row->layout.SetFlexColumn().SetFlexGap(kRowBetween).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    made.row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kPanelRowHeight));
    made.row->layoutItem.SetFlexShrink(0.0f);
    made.row->SetBackgroundColor(highlighted ? PanelColors().rowHighlighted : PanelColors().row);
    made.row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
    made.row->SetPadding(kRowPadding, 8);

    // The name, which gives way to the buttons beside it...
    made.line = CreateContainer(id + ".line", 0, 0, 0, kRowLine);
    made.line->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    made.line->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowLine));
    made.line->layoutItem.SetFlexShrink(0.0f);
    made.name = CreateLabel(id + ".name", 0, 0, 150, 18, name);
    made.name->SetTextColor(PanelColors().text);
    made.name->SetFontSize(10.0f);
    if (highlighted) made.name->SetFontWeight(FontWeight::Bold);
    made.name->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    made.line->AddChild(made.name);
    made.row->AddChild(made.line);

    // ...and under both, at the row's whole width, what there is to say.
    made.detail = CreateLabel(id + ".detail", 0, 0, 150, kRowDetail, detail);
    made.detail->SetTextColor(PanelColors().muted);
    made.detail->SetFontSize(8.5f);
    made.detail->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowDetail));
    made.detail->layoutItem.SetFlexShrink(0.0f);
    made.row->AddChild(made.detail);
    return made;
}

int SignalSections(int percent) {
    if (percent <= 0) return 0;
    return std::clamp((percent + kSignalStep - 1) / kSignalStep, 1, kSignalSections);
}

void MakeRoomForSignal(const PanelRow& row) {
    row.row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kSignalRowHeight));
    // The line holds the bar too. What stands in it stays at its top, as
    // tall as the line was, so name and buttons are level as before.
    row.line->SetElementSize(CSSLayout::Dimension::Auto(),
                             CSSLayout::Dimension::Px(kRowLine + kSignalBarGap + kSignalBarHeight));
    row.line->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
    row.name->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowLine));
}

void AddButtonOverSignal(const PanelRow& row, const std::string& id,
                         const std::shared_ptr<UltraCanvasUIElement>& button, int percent) {
    auto column = CreateContainer(id, 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(kSignalBarGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexShrink(0.0f);
    column->AddChild(button);

    auto bar = CreateContainer(id + ".bar", 0, 0, 0, kSignalBarHeight);
    bar->layout.SetFlexRow().SetFlexGap(kSignalSectionGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    bar->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kSignalBarHeight));
    bar->layoutItem.SetFlexShrink(0.0f);
    const int lit = SignalSections(percent);
    for (int section = 0; section < kSignalSections; ++section) {
        auto part = CreateContainer(id + ".bar" + std::to_string(section), 0, 0, 0, kSignalBarHeight);
        part->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kSignalBarHeight));
        part->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        part->SetBackgroundColor(section < lit ? PanelColors().active : PanelColors().edge);
        part->SetBorders(0, Colors::Transparent, kSignalBarHeight / 2);
        bar->AddChild(part);
    }
    column->AddChild(bar);
    row.line->AddChild(column);
}

std::shared_ptr<UltraCanvasLabel> MakePanelMessage(const std::string& id, int width) {
    auto message = CreateLabel(id, 0, 0, width, kMessageLines * kMessageLine, "");
    message->SetFontSize(9.0f);
    message->SetTextColor(PanelColors().muted);
    message->SetWrap(TextWrap::WrapWord);
    // As tall as its text, between two lines and five.
    message->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(width)), CSSLayout::Dimension::Auto());
    CSSLayout::BoxConstraints limits;
    limits.minHeight = CSSLayout::Dimension::Px(kMessageLines * kMessageLine);
    limits.maxHeight = CSSLayout::Dimension::Px(kMessageMostLines * kMessageLine);
    message->boxConstraints = limits;
    message->layoutItem.SetFlexShrink(0.0f);
    return message;
}

void SetPanelMessage(UltraCanvasLabel& message, const std::string& text, bool error) {
    message.SetText(text);
    message.SetTextColor(error ? PanelColors().error : PanelColors().muted);
    message.SetTooltip(text);
    message.InvalidateLayout();
}

} // namespace UltraDesktop

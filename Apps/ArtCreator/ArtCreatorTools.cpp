// Apps/ArtCreator/ArtCreatorTools.cpp
// ArtCreator tool implementations: selector, shape editor, pen, freehand,
// line, rectangle, ellipse, quick shape, spiral, wave, speech bubble, crop, text, fill, transparency, shadow,
// feather, zoom, push - the line gallery's named choices, and the option
// widget helpers they share with the window.
// Version: 1.12.0 - options shown as what they do: the line's arrowheads, profile, brush and dashes (a new
//                  option) as rendered samples in their lists, a bevel's profile and a colour run
//                  likewise; a choice of a few as a switch of icons, a yes-or-no as an icon that
//                  stays pressed
// Version: 1.11.0 - cropping as the Selector's middle handles: a click on the selected picture steps
//                  Scale, Crop, Rotate, the handles switch (three icons) stands in both tools'
//                  options, and the Crop tool's handles are crop marks, not squares
// Version: 1.10.0 - the tools' options are cells of the option bar (ArtOptionBar), two rows of them,
//                  not rows of a card: every ArtOptionWidgets helper makes either
// Version: 1.9.1 - the Speech Bubble's Tail option adds Swept and Flush (the flush tail's first tip
//                 straight down from the body's left side; no bend grip)
// Version: 1.9.0 - option dropdowns, checkboxes and length fields in the labels' 11 pt (SetFontSize, kept
//                 through a theme change); the line width row (a field from 0.25 pt and a sample at the zoom); the
//                 Spiral and Wave tools, whose options reshape the selected spirals and waves,
//                 and a wave's grip that sets the length of a full wave; the Speech Bubble tool,
//                 its tail's tip a grip, its tail straight, curved (a second grip bends it) or a
//                 thought bubble's shrinking dots (how many an option), its body rounded, oval
//                 or a cloud of puffs; the Crop tool (a picture's crop as a ClipView keyhole,
//                 eight handles, the whole picture faint while dragging); a double-click on a
//                 picture with the Selector crops it
// Version: 1.8.0 - rounded corners: Rectangle and Quick Shape share a Rounded corners section (a
//                 switch and the radius in the page's unit) that rounds new shapes and the
//                 selected ones, and two round grips on a shape's first corner that round
//                 its corners when dragged along its sides
// Version: 1.7.0 - the Text tool types on the page (requestText at a point or in the clicked
//                 text), its options on the window's text bar instead of a card; a
//                 double-click on a text with the Selector opens it for typing
// Version: 1.6.1 - the icon bars' dividers take their room from the toolbar's groupSpacing
// Version: 1.6.0 - the Selector turns the selection by the rotation handle (the frame hidden
//                 while it turns, the angle in the status line), a Dial / Stem switch for
//                 that handle, a moved rotation centre goes with a moved selection, and the
//                 edge handles skew along the frame's own edges
// Version: 1.5.0 - the Selector's sections each in a rounded framed group box, captioned
//                 small at the right of its top line; Scale / Rotate with icons; 1 px
//                 above and below the icon bars
// Version: 1.4.0 - the Selector's panel: a Scale / Rotate switch that follows the handles,
//                 Arrange, Align and Distribute as flat icon bars greyed until the
//                 selection is large enough; quieter captions with air above them, and
//                 text buttons sharing their row's width equally
// Version: 1.3.0 - the selector's handles keep the aspect ratio under the transform bar's lock
//                 (an edge handle scales both ways about its middle; shift frees a corner)
// Version: 1.2.2 - the arrow keys nudge by one icon pixel in icon mode
// Version: 1.2.1 - the Shape Editor button reads "Line / curve", not "Line ⇄ curve"
// Version: 1.2.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ArtCreatorTools.h"
#include "ArtCreatorCorners.h"
#include "ArtCreatorShapes.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasStrokePreview.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasRasterLayer.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "DataFormats/UltraCanvasVectorFractal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace UltraCanvas {

using namespace VectorStorage;
using namespace VectorEdit;

// ===========================================================================
// THE OPTION BAR
// ===========================================================================

ArtOptionBar::ArtOptionBar(const std::string& id)
    : UltraCanvasContainer(id, 0, 0, 0, kHeight) {   // as wide as what is in it
    layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

void ArtOptionBar::BeforeAdding() {
    if (dividerDue && added > 0) {
        // A hairline between two groups, a little shorter than the rows.
        auto line = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-div" + std::to_string(added), 0, 0, 1, kHeight - 8);
        line->SetBackgroundColor(ArtLook(Color(196, 198, 204, 255)));
        line->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        AddChild(line);
    }
    dividerDue = false;
    ++added;
}

void ArtOptionBar::AddCell(const std::shared_ptr<UltraCanvasUIElement>& cell) {
    if (!cell) return;
    if (!column || inColumn >= 2) {
        BeforeAdding();
        column = std::make_shared<UltraCanvasContainer>(GetIdentifier() + "-col" + std::to_string(columns++), 0, 0, 0, kHeight);
        // Both cells as wide as the wider: their captions take up the
        // difference, so the controls of a column end on one line.
        column->layout.SetFlexColumn().SetFlexGap(kRowGap)
                      .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        column->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        AddChild(column);
        inColumn = 0;
    }
    column->AddChild(cell);
    ++inColumn;
}

void ArtOptionBar::AddTall(const std::shared_ptr<UltraCanvasUIElement>& element) {
    if (!element) return;
    column = nullptr;
    BeforeAdding();
    element->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    AddChild(element);
}

void ArtOptionBar::Reset() {
    ClearChildren();
    column = nullptr;
    inColumn = 0;
    columns = 0;
    added = 0;
    dividerDue = false;
    InvalidateLayout();
}

ArtOptionStrip::ArtOptionStrip(const std::string& id, float height)
    : UltraCanvasContainer(id, 0, 0, 0, height) {
    layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    // What the bar leaves, whatever the groups would take: they scroll.
    layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    CSSLayout::BoxConstraints limits;
    limits.minWidth = CSSLayout::Dimension::Px(0);
    boxConstraints = limits;
}

int ArtOptionStrip::Hidden(bool right) const {
    const int position = horizontalScrollbar->GetScrollPosition();
    return right ? std::max(0, horizontalScrollbar->GetMaxScrollPosition() - position) : position;
}

void ArtOptionStrip::Step(int direction) {
    const int page = std::max(80, static_cast<int>(GetWidth() * 0.7f));
    if (ScrollByHorizontal(direction < 0 ? -page : page)) RequestRedraw();
}

void ArtOptionStrip::ScrollToStart() {
    if (ScrollToHorizontal(0)) RequestRedraw();
}

bool ArtOptionStrip::OnEvent(const UCEvent& event) {
    // The wheel over the strip - where no field took it for its own value -
    // moves the groups along.
    if ((event.type == UCEventType::MouseWheel || event.type == UCEventType::MouseWheelHorizontal) &&
        Contains(event.pointer) && event.wheelDelta != 0 && (Hidden(false) > 0 || Hidden(true) > 0)) {
        const bool back = event.type == UCEventType::MouseWheel ? event.wheelDelta > 0 : event.wheelDelta < 0;
        if (ScrollByHorizontal(back ? -60 : 60)) RequestRedraw();
        return true;
    }
    return UltraCanvasContainer::OnEvent(event);
}

void ArtOptionStrip::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasContainer::Render(ctx, dirtyRect);
    // After the layout the paint ran on: what is hidden at either end now.
    const int left = Hidden(false), right = Hidden(true);
    if (left != lastLeft || right != lastRight) {
        lastLeft = left;
        lastRight = right;
        if (onEndsChanged) onEndsChanged();
    }
}

// ===========================================================================
// OPTION WIDGET HELPERS
// ===========================================================================

namespace ArtOptionWidgets {

namespace {
    constexpr float kRowH = 24.0f;
    constexpr float kButtonH = 26.0f;
    constexpr float kIconButton = 28.0f;   // a 24 px icon and 2 px around it
    constexpr float kLabelW = 70.0f;
    // In the option bar: a row's height, and the fields' widths
    constexpr float kCellH = ArtOptionBar::kRowHeight;
    constexpr float kCellIconButton = 22.0f;   // a 16 px icon and 3 px either side
    constexpr float kCellSlider = 84.0f;
    constexpr float kCellDropdown = 116.0f;
    constexpr float kCellField = 84.0f;

    // The option bar `panel` is, or null for a card.
    ArtOptionBar* BarOf(UltraCanvasContainer& panel) { return dynamic_cast<ArtOptionBar*>(&panel); }

    std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float height = kRowH) {
        auto row = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, height);
        row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return row;
    }

    // A row of a card, or a cell of the option bar: a caption and what it
    // captions side by side, as wide as they are.
    std::shared_ptr<UltraCanvasContainer> MakeRowFor(UltraCanvasContainer& panel, const std::string& id, float height = kRowH) {
        if (!BarOf(panel)) return MakeRow(id, height);
        auto cell = std::make_shared<UltraCanvasContainer>(id, 0, 0, 0, kCellH);
        cell->layout.SetFlexRow().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        cell->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return cell;
    }

    // The caption of a row: a fixed column in a card, so the fields of
    // several rows line up; in a cell as wide as its text, taking what the
    // column's wider cell leaves.
    std::shared_ptr<UltraCanvasLabel> MakeCaption(UltraCanvasContainer& panel, const std::string& id,
                                                  const std::string& text, float cardWidth = kLabelW) {
        if (!BarOf(panel)) {
            auto lbl = CreateLabel(id, 0, 0, cardWidth, kRowH, text);
            lbl->SetFontSize(11);
            lbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            return lbl;
        }
        auto lbl = CreateLabel(id, text);
        lbl->SetFontSize(11);
        lbl->layoutItem.SetFlexGrow(1).SetFlexShrink(0);
        return lbl;
    }

    // Into a card as its next row, into the option bar as its next cell.
    void Place(UltraCanvasContainer& panel, const std::shared_ptr<UltraCanvasUIElement>& made) {
        if (ArtOptionBar* bar = BarOf(panel)) bar->AddCell(made);
        else panel.AddChild(made);
    }

    // The 16 px drawing of an icon: the file of its name under 16/ beside
    // it, or nothing when there is none.
    std::string SmallIcon(const std::string& iconPath) {
        const size_t slash = iconPath.find_last_of("/\\");
        if (slash == std::string::npos) return {};
        const std::string menuSized = iconPath.substr(0, slash + 1) + "16/" + iconPath.substr(slash + 1);
        std::error_code ec;
        return std::filesystem::exists(PathFromUtf8(menuSized), ec) ? menuSized : std::string();
    }
}

std::string FormatValue(float v, bool integer) {
    char buf[32];
    if (integer) std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::lround(v)));
    else std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

void AddSliderRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                  float minVal, float maxVal, float value, float step, bool integer,
                  const std::function<void(float)>& onChange, float labelWidth) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->AddChild(MakeCaption(panel, id + "-label", label, labelWidth > 0 ? labelWidth : kLabelW));
    auto slider = CreateHorizontalSlider(id + "-slider", 0, 0, inBar ? kCellSlider : 100, inBar ? kCellH : kRowH, minVal, maxVal);
    slider->SetStep(step);
    slider->SetValue(value);
    slider->SetValueDisplay(SliderValueDisplay::NoDisplay);
    if (inBar) slider->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    else slider->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(slider);
    auto val = CreateLabel(id + "-value", 0, 0, inBar ? 38 : 40, inBar ? kCellH : kRowH, FormatValue(value, integer));
    val->SetFontSize(11);
    val->SetAlignment(TextAlignment::Right);
    val->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->AddChild(val);
    auto valPtr = val.get();
    slider->onValueChanging = [valPtr, integer](float v) { valPtr->SetText(FormatValue(v, integer)); };
    slider->onValueChanged = [valPtr, integer, onChange](float v) {
        valPtr->SetText(FormatValue(v, integer));
        if (onChange) onChange(integer ? std::round(v) : v);
    };
    Place(panel, row);
}

void AddCheckbox(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                 bool checked, const std::function<void(bool)>& onChange) {
    const bool inBar = BarOf(panel) != nullptr;
    auto cb = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 0, inBar ? kCellH : kRowH, label);
    cb->SetFontSize(11.0f);    // the labels' size
    cb->SetChecked(checked);
    cb->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    cb->onStateChanged = [onChange](CheckedState, CheckedState n) {
        if (onChange) onChange(n == CheckedState::Checked);
    };
    Place(panel, cb);
}

void AddDropdown(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                 const std::vector<std::string>& items, int selected,
                 const std::function<void(int)>& onChange) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->AddChild(MakeCaption(panel, id + "-label", label));
    auto dd = CreateDropdown(id + "-dropdown", 0, 0, inBar ? kCellDropdown : 120, inBar ? kCellH : kRowH);
    dd->SetFontSize(11.0f);    // the labels' size
    for (const auto& it : items) dd->AddItem(it);
    dd->SetSelectedIndex(std::clamp(selected, 0, static_cast<int>(items.size()) - 1), false);
    dd->onSelectionChanged = [onChange](int index, const DropdownItem&) { if (onChange) onChange(index); };
    if (inBar) dd->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    else dd->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(dd);
    Place(panel, row);
}

void AddCaption(UltraCanvasContainer& panel, const std::string& id, const std::string& text) {
    // A section heading inside a card: the card caption's grey, so the
    // controls under it are what reads first, and a little air above it
    // when it starts a new section rather than the card.
    if (ArtOptionBar* bar = BarOf(panel)) {
        // In the option bar a caption is a cell of words: a hint, or the
        // name of what the cells beside it set.
        auto cell = MakeRowFor(panel, id + "-cell");
        auto lbl = CreateLabel(id, text);
        lbl->SetFontSize(11);
        lbl->SetTextColor(ArtLook(Colors::SectionCardCaption));
        lbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        cell->AddChild(lbl);
        bar->AddCell(cell);
        return;
    }
    auto lbl = CreateLabel(id, 0, 0, 0, 18, text);
    lbl->SetFontSize(11);
    lbl->SetFontWeight(FontWeight::Bold);
    lbl->SetTextColor(ArtLook(Colors::SectionCardCaption));
    if (!panel.GetChildren().empty()) lbl->SetMargin(5, 0, 0, 0);
    lbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    panel.AddChild(lbl);
}

void AddButtonRow(UltraCanvasContainer& panel, const std::string& id,
                  const std::vector<std::pair<std::string, std::function<void()>>>& buttons) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row", kButtonH);
    int i = 0;
    for (const auto& b : buttons) {
        auto btn = std::make_shared<UltraCanvasButton>(id + "-" + std::to_string(i++), 0, 0, 0, inBar ? kCellH : kButtonH, b.first);
        ButtonStyle st = btn->GetStyle();
        st.fontSize = 11.0f;
        st.cornerRadius = 5.0f;
        btn->SetStyle(st);
        if (inBar) btn->SetPadding(1, 8);
        btn->onClick = b.second;
        // From a zero basis, so the row's buttons are equally wide whatever
        // their captions, not each its text's width plus a share. In the
        // option bar each is as wide as its caption.
        if (inBar) btn->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        else btn->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->AddChild(btn);
    }
    Place(panel, row);
}

std::vector<std::shared_ptr<UltraCanvasButton>> AddIconBar(UltraCanvasContainer& panel, const std::string& id,
                                                           const std::vector<IconAction>& items) {
    if (ArtOptionBar* optionBar = BarOf(panel)) {
        // A cell of flat buttons a row high, each round the 16 px drawing
        // of its icon; a hairline where the card's bar has a divider.
        auto cell = MakeRowFor(panel, id);
        cell->layout.SetFlexGap(2);
        std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
        const UltraCanvasTheme& look = UltraCanvasTheme::Current();
        int i = 0;
        for (const auto& item : items) {
            if (item.icon.empty()) {
                auto line = std::make_shared<UltraCanvasContainer>(id + "-sep" + std::to_string(i++), 0, 0, 1, kCellH - 8);
                line->SetBackgroundColor(ArtLook(Color(196, 198, 204, 255)));
                line->SetMargin(0, 3, 0, 3);
                line->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                cell->AddChild(line);
                continue;
            }
            auto b = std::make_shared<UltraCanvasButton>(id + "-" + std::to_string(i++), 0, 0, kCellIconButton, kCellH, "");
            const std::string menuSized = SmallIcon(item.icon);
            b->SetIcon(menuSized.empty() ? item.icon : menuSized);
            b->SetIconSize(menuSized.empty() ? 18 : 16, menuSized.empty() ? 18 : 16);
            b->SetTooltip(item.tooltip);
            b->SetPadding(2);
            b->onClick = item.action;
            b->SetAcceptsFocus(false);   // the canvas keeps the keys
            b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            ButtonStyle flat = b->GetStyle();
            flat.normalColor = Colors::Transparent;
            flat.borderWidth = 0;
            flat.cornerRadius = 5.0f;
            flat.hoverColor = look.dark ? Color(255, 255, 255, 24) : Color(0, 0, 0, 18);
            flat.pressedColor = look.dark ? Color(255, 255, 255, 40) : Color(0, 0, 0, 30);
            b->SetStyle(flat);
            b->SetUseIconAsMask(look.dark);
            if (look.dark) b->SetIconMaskColor(look.roles.ink);
            cell->AddChild(b);
            buttons.push_back(b);
        }
        optionBar->AddCell(cell);
        return buttons;
    }
    auto bar = std::make_shared<UltraCanvasToolbar>(id, 0, 0, 0, kIconButton);
    ToolbarAppearance app = bar->GetAppearance();
    app.showIconLabels = false;
    app.style = ToolbarStyle::Flat;
    app.itemSpacing = 2.0f;
    // 7 px from a group's last button to the divider and on to the next
    // group's first: the 2 px gap plus 5 px the toolbar puts either side of
    // its separators for this.
    app.groupSpacing = 14.0f;
    // The card's own white behind the buttons.
    auto* card = dynamic_cast<UltraCanvasGroupBox*>(&panel);
    app.backgroundColor = card ? card->GetVisualStyle().backgroundColor : Colors::SectionCardBackground;
    app.hoverBackgroundColor = ArtLook(Colors::ListRowHover);
    app.activeBackgroundColor = ArtLook(Colors::ListRowSelected);
    bar->SetAppearance(app);
    // 1 px above and below the buttons rather than the toolbar's 3: the
    // section around the bar already gives it room.
    bar->SetPadding(1, 5);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
    int i = 0;
    for (const auto& item : items) {
        if (item.icon.empty()) {
            // A divider between two groups (groupSpacing gives it its room).
            bar->AddSeparator(id + "-sep" + std::to_string(i++));
            continue;
        }
        auto b = bar->AddButton(id + "-" + std::to_string(i++), "", item.icon, item.action);
        b->SetTooltip(item.tooltip);
        // Flat, as UltraPaint's and the Layers card's, and just round their
        // 24 px icons, which stay on whole pixels at that size.
        b->SetPadding(2);
        b->SetElementSize(Size2Df(kIconButton, kIconButton));
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        ButtonStyle flat = b->GetStyle();
        flat.cornerRadius = 6.0f;
        flat.pressedColor = ArtLook(Colors::ListRowSelected);
        b->SetStyle(flat);
        // The icons are drawn dark grey: under a dark look, in the ink.
        const UltraCanvasTheme& look = UltraCanvasTheme::Current();
        b->SetUseIconAsMask(look.dark);
        if (look.dark) b->SetIconMaskColor(look.roles.ink);
        buttons.push_back(b);
    }
    panel.AddChild(bar);
    return buttons;
}

std::shared_ptr<UltraCanvasContainer> AddSection(UltraCanvasContainer& panel, const std::string& id,
                                                 const std::string& title) {
    if (ArtOptionBar* bar = BarOf(panel)) {
        // A bar of its own inside the bar, a hairline before it and one
        // before whatever follows; its buttons and fields say what it is.
        bar->EndGroup();
        auto section = std::make_shared<ArtOptionBar>(id);
        bar->AddTall(section);
        bar->EndGroup();
        return section;
    }
    auto box = CreateGroupBox(id, 0, 0, 0, 0, title);
    GroupBoxVisualStyle st = GroupBoxVisualStyle::SectionCard();
    // Small, regular-weight grey: the caption names the section, the
    // buttons in it are what reads first.
    st.titleFont.fontSize = 9.5f;
    st.titleFont.fontWeight = FontWeight::Normal;
    st.titleColor = ArtLook(Colors::SectionCardCaption);
    st.contentPadding = 6.0f;
    // A rounded frame on a light fill, the caption in the top line at the
    // right.
    box->SetFrameStyle(GroupBoxFrameStyle::Framed);
    box->SetTitleAlignment(GroupBoxTitleAlignment::Right);
    st.cornerRadius = 10.0f;
    st.backgroundColor = GroupBoxVisualStyle::SectionPageColor();
    st.titleIndent = 10.0f;
    st.titleGap = 3.0f;
    st.titleVerticalPadding = 0.0f;
    box->SetVisualStyle(st);
    box->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    box->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    panel.AddChild(box);
    return box;
}

namespace {
    // The line width rows on screen, so a width typed in one card, a zoom or
    // a line colour reaches them all.
    struct LineWidthRow {
        std::weak_ptr<UltraCanvasSpinner> field;
        std::weak_ptr<UltraCanvasStrokePreview> preview;
    };
    struct LineWidthRows {
        std::vector<LineWidthRow> rows;
        double zoom = 1.0;              // the view's, last given
        Color colour = Colors::Black;   // the line colour, last given
    };
    LineWidthRows& LineWidthState() {
        static LineWidthRows state;
        return state;
    }
    constexpr float kMinLineWidth = 0.25f;   // a hairline
    constexpr float kMaxLineWidth = 400.0f;
}

double LineWidthStep(double widthPt) {
    if (widthPt < 1.0 - 1e-6) return 0.25;
    if (widthPt < 4.0 - 1e-6) return 0.5;
    if (widthPt < 12.0 - 1e-6) return 1.0;
    if (widthPt < 40.0 - 1e-6) return 2.0;
    return 5.0;
}

void AddLineWidthRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                     float widthPt, double zoom, const Color& colour,
                     const std::function<void(float, bool)>& onChange) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->AddChild(MakeCaption(panel, id + "-label", label));

    auto field = CreateSpinner(id + "-field", 0, 0, inBar ? kCellField : 80, inBar ? kCellH : kRowH);
    field->SetDecimals(2);
    field->SetSnapToStep(false);
    field->SetRange(kMinLineWidth, kMaxLineWidth);
    field->SetValue(std::max(kMinLineWidth, widthPt));
    field->SetStep(LineWidthStep(field->GetValue()));
    field->SetSuffix(" pt");
    field->SetLayout(SpinnerLayout::UpDownRight);
    field->SetButtonThickness(14.0f);
    field->SetFontSize(11.0f);
    field->SetTooltip(Tr("Line width in points, from a 0.25 pt hairline"));
    if (inBar) field->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    else field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(field);

    auto preview = CreateStrokePreview(id + "-preview", inBar ? 40 : 54, (inBar ? kCellH : kRowH) - 2);
    preview->SetStrokeWidth(static_cast<float>(field->GetValue() * zoom));
    preview->SetStrokeColor(colour);
    preview->SetTooltip(Tr("The line as wide as it shows at this zoom"));
    preview->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->AddChild(preview);

    // A held arrow's steps are one undo step; the run ends when it is let go.
    struct Run { bool stepping = false; bool open = false; };
    auto run = std::make_shared<Run>();
    auto* fieldPtr = field.get();
    field->onValueChanging = [run](double) { run->stepping = true; };
    field->onValueChanged = [run, fieldPtr, onChange](double v) {
        const bool step = run->stepping;
        run->stepping = false;
        const float width = std::clamp(static_cast<float>(v), kMinLineWidth, kMaxLineWidth);
        fieldPtr->SetStep(LineWidthStep(width));
        RefreshLineWidthRows(width, LineWidthState().zoom, LineWidthState().colour);
        if (onChange) onChange(width, step && run->open);
        if (step) run->open = true;
    };
    field->onStepsFinished = [run](double) { run->open = false; };

    LineWidthState().zoom = zoom;
    LineWidthState().colour = colour;
    auto& rows = LineWidthState().rows;
    rows.erase(std::remove_if(rows.begin(), rows.end(), [](const LineWidthRow& r) { return r.field.expired(); }), rows.end());
    rows.push_back({field, preview});
    Place(panel, row);
}

void RefreshLineWidthRows(float widthPt, double zoom, const Color& colour) {
    const float width = std::max(kMinLineWidth, widthPt);
    LineWidthState().zoom = zoom;
    LineWidthState().colour = colour;
    for (const auto& r : LineWidthState().rows) {
        if (auto f = r.field.lock()) {
            if (std::fabs(f->GetValue() - width) > 1e-4) f->SetValue(width);
            f->SetStep(LineWidthStep(width));
        }
        if (auto p = r.preview.lock()) {
            p->SetStrokeWidth(static_cast<float>(width * zoom));
            p->SetStrokeColor(colour);
        }
    }
}

void AddLengthRow(UltraCanvasContainer& panel, const std::string& id, const std::string& label,
                  double valuePt, double minPt, double perUnit, const std::string& symbol,
                  const std::string& tooltip, const std::function<void(double, bool)>& onChange) {
    if (perUnit <= 0) perUnit = 1.0;
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->AddChild(MakeCaption(panel, id + "-label", label));

    auto field = CreateSpinner(id + "-field", 0, 0, inBar ? kCellField + 6 : 90, inBar ? kCellH : kRowH);
    field->SetDecimals(perUnit >= 20 ? 2 : 1);
    field->SetSnapToStep(false);
    field->SetRange(minPt / perUnit, 100000 / perUnit);
    field->SetStep(perUnit >= 20 ? 0.1 : 1.0);
    field->SetValue(std::max(minPt, valuePt) / perUnit);
    field->SetSuffix(" " + symbol);
    field->SetLayout(SpinnerLayout::UpDownRight);
    field->SetButtonThickness(14.0f);
    field->SetFontSize(11.0f);
    if (!tooltip.empty()) field->SetTooltip(tooltip);
    if (inBar) field->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    else field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(field);

    // A held arrow's steps are one undo step; the run ends when it is let go.
    struct Run { bool stepping = false; bool open = false; };
    auto run = std::make_shared<Run>();
    field->onValueChanging = [run](double) { run->stepping = true; };
    field->onValueChanged = [run, onChange, perUnit, minPt](double v) {
        const bool step = run->stepping;
        run->stepping = false;
        if (onChange) onChange(std::max(minPt, v * perUnit), step && run->open);
        if (step) run->open = true;
    };
    field->onStepsFinished = [run](double) { run->open = false; };
    Place(panel, row);
}

std::shared_ptr<UltraCanvasSegmentedControl> AddSwitch(UltraCanvasContainer& panel, const std::string& id,
                                                       const std::vector<std::string>& items, int selected,
                                                       const std::function<void(int)>& onChange,
                                                       const std::vector<std::string>& icons) {
    const bool inBar = BarOf(panel) != nullptr;
    auto sw = CreateSegmentedControl(id, 0, 0, 0, inBar ? kCellH : kButtonH);
    SegmentedControlStyle st = sw->GetStyle();
    st.fontSize = 11.0f;
    st.cornerRadius = 5.0f;
    st.paddingVertical = inBar ? 2 : 3;
    st.iconAsMask = true;
    st.iconSpacing = 5;
    sw->SetStyle(st);
    sw->SetWidthMode(SegmentWidthMode::Equal);
    for (size_t i = 0; i < items.size(); ++i) {
        if (i < icons.size() && !icons[i].empty()) sw->AddSegment(items[i], icons[i]);
        else sw->AddSegment(items[i]);
    }
    sw->SetSelectedIndex(std::clamp(selected, 0, static_cast<int>(items.size()) - 1));
    sw->onSegmentSelected = [onChange](int index) { if (onChange) onChange(index); };
    sw->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    Place(panel, sw);
    return sw;
}

std::shared_ptr<UltraCanvasDropdown> AddPictureDropdown(UltraCanvasContainer& panel, const std::string& id,
                                                        const std::string& label, const std::vector<std::string>& names,
                                                        const std::vector<std::shared_ptr<UCImage>>& pictures, int selected,
                                                        const std::function<void(int)>& onChange,
                                                        float pictureWidth, bool asMask, bool showNames) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->AddChild(MakeCaption(panel, id + "-label", label));
    // The picture, the arrow beside it and a little air; with the names,
    // room for the longest of a short list too.
    const float width = pictureWidth + (showNames ? 108.0f : 30.0f);
    auto dd = CreateDropdown(id + "-dropdown", 0, 0, width, inBar ? kCellH : kRowH);
    dd->SetFontSize(11.0f);    // the labels' size
    DropdownStyle st = dd->GetStyle();
    st.iconWidth = pictureWidth;
    st.iconSize = ArtOptionPreviews::kHeight;
    st.iconsAsMask = asMask;
    st.buttonShowsText = showNames;
    st.listShowsText = showNames;
    st.paddingLeft = 5.0f;
    dd->SetStyle(st);
    // The style above is the shape; the colours stay the look's.
    if (UltraCanvasUIElement::FollowThemeByDefault()) dd->SetFollowTheme(true);
    for (size_t i = 0; i < names.size(); ++i) {
        DropdownItem item(names[i]);
        if (i < pictures.size()) item.picture = pictures[i];
        // The name to the pointer, where the row does not read it out.
        if (!showNames) item.tooltip = names[i];
        dd->AddItem(item);
    }
    if (selected >= 0) dd->SetSelectedIndex(std::min(selected, static_cast<int>(names.size()) - 1), false);
    dd->SetTooltip(label);
    dd->onSelectionChanged = [onChange](int index, const DropdownItem&) { if (onChange) onChange(index); };
    if (inBar) dd->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    else dd->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(dd);
    Place(panel, row);
    return dd;
}

std::shared_ptr<UltraCanvasSegmentedControl> AddIconSwitch(UltraCanvasContainer& panel, const std::string& id,
                                                           const std::string& label, const std::vector<std::string>& icons,
                                                           const std::vector<std::string>& names, int selected,
                                                           const std::function<void(int)>& onChange) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    if (!label.empty()) row->AddChild(MakeCaption(panel, id + "-label", label));
    // A segment a square and a little: 26 px each, whatever the look's font.
    const float width = 26.0f * static_cast<float>(icons.size()) + 2.0f;
    auto sw = CreateSegmentedControl(id, 0, 0, width, inBar ? kCellH : kButtonH);
    SegmentedControlStyle st = sw->GetStyle();
    st.fontSize = 11.0f;
    st.cornerRadius = 5.0f;
    st.paddingVertical = inBar ? 2 : 3;
    st.iconAsMask = true;
    sw->SetStyle(st);
    sw->SetWidthMode(SegmentWidthMode::Equal);
    for (size_t i = 0; i < icons.size(); ++i) {
        sw->AddSegment("", icons[i]);
        if (i < names.size()) sw->SetSegmentTooltip(static_cast<int>(i), names[i]);
    }
    sw->SetSelectedIndex(std::clamp(selected, 0, static_cast<int>(icons.size()) - 1));
    sw->onSegmentSelected = [onChange](int index) { if (onChange) onChange(index); };
    sw->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->AddChild(sw);
    Place(panel, row);
    return sw;
}

std::vector<std::shared_ptr<UltraCanvasButton>> AddIconToggles(UltraCanvasContainer& panel, const std::string& id,
                                                               const std::string& label, const std::vector<IconToggle>& toggles) {
    const bool inBar = BarOf(panel) != nullptr;
    auto row = MakeRowFor(panel, id + "-row");
    row->layout.SetFlexGap(3);
    if (!label.empty()) row->AddChild(MakeCaption(panel, id + "-label", label));
    const UltraCanvasTheme& look = UltraCanvasTheme::Current();
    std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
    int i = 0;
    for (const auto& t : toggles) {
        auto b = std::make_shared<UltraCanvasButton>(id + "-" + std::to_string(i++), 0, 0, 26, inBar ? kCellH : kButtonH, "");
        b->SetIcon(t.icon);
        b->SetIconSize(16, 16);
        b->SetTooltip(t.tooltip);
        b->SetPadding(2);
        b->SetCanToggled(true);
        b->SetPressed(t.on);
        b->SetAcceptsFocus(false);   // the canvas keeps the keys
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // On is the accent, as a wash: as the tool in use in the palette.
        ButtonStyle st = b->GetStyle();
        st.cornerRadius = 5.0f;
        st.hoverColor = look.dark ? Color(255, 255, 255, 24) : Color(0, 0, 0, 18);
        st.pressedColor = look.roles.accent.WithAlpha(look.dark ? 110 : 70);
        b->SetStyle(st);
        b->SetUseIconAsMask(true);
        b->SetIconMaskColor(look.roles.ink);
        const auto changed = t.onChange;
        b->onToggle = [changed](bool on) { if (changed) changed(on); };
        row->AddChild(b);
        buttons.push_back(b);
    }
    Place(panel, row);
    return buttons;
}

} // namespace ArtOptionWidgets

// ===========================================================================
// SHARED HELPERS
// ===========================================================================

namespace ArtToolHelpers {

void ApplyNewShapeStyle(VectorElement& element, const ArtToolContext& ctx) {
    const ArtToolOptions& o = *ctx.options;
    if (o.shapeFill && ctx.fillColor) element.Style.Fill = ctx.fillColor();
    else element.Style.Fill.reset();
    if (o.shapeStroke && o.strokeWidth > 0 && ctx.lineColor) {
        StrokeData st;
        st.Fill = ctx.lineColor();
        st.Width = o.strokeWidth;
        st.LineJoin = StrokeLineJoin::Round;
        st.LineCap = StrokeLineCap::Round;
        ArtLineGallery::ApplyToStroke(st, o);
        element.Style.Stroke = st;
    } else {
        element.Style.Stroke.reset();
    }
}

void AddNewElement(ArtToolContext& ctx, const std::string& label, const std::shared_ptr<VectorElement>& element) {
    if (!element || !ctx.history || !ctx.activeLayer) return;
    if (element->Id.empty()) element->Id = GenerateId();
    const std::string id = element->Id;
    ctx.history->Record(label, [&]() {
        if (auto layer = ctx.activeLayer()) layer->AddChild(element);
    });
    // The history's snapshot replaced the objects: select the live one.
    if (ctx.selection && ctx.getDocument) {
        if (auto doc = ctx.getDocument())
            if (auto fresh = doc->FindElementById(id)) ctx.selection->Set(fresh);
    }
}

Rect2Dd DragRect(const Point2Dd& from, const Point2Dd& to, bool square, bool fromCentre) {
    double w = to.x - from.x, h = to.y - from.y;
    if (square) {
        const double s = std::max(std::fabs(w), std::fabs(h));
        w = w < 0 ? -s : s;
        h = h < 0 ? -s : s;
    }
    if (fromCentre) return Rect2Dd(from.x - std::fabs(w), from.y - std::fabs(h), 2 * std::fabs(w), 2 * std::fabs(h));
    return Rect2Dd(std::min(from.x, from.x + w), std::min(from.y, from.y + h), std::fabs(w), std::fabs(h));
}


void WrapInContainer(const std::shared_ptr<VectorGroup>& container, const std::shared_ptr<VectorGroup>& parent, int index,
                     const std::vector<ElementPtr>& members) {
    if (!container || !parent) return;
    index = std::max(0, std::min(index, static_cast<int>(parent->Children.size())));
    parent->Children.insert(parent->Children.begin() + index, container);
    container->Parent = parent;
    int i = 0;
    for (const auto& m : SortByDrawingOrder(members)) if (m && m != container) ReparentElement(m, container, i++);
}

const std::vector<std::string>& ColourBlendNames() {
    static const std::vector<std::string> names = { Tr("Fade"), Tr("Rainbow"), Tr("Alt rainbow"), Tr("Constant") };
    return names;
}

const std::vector<std::string>& BevelKindNames() {
    static const std::vector<std::string> names = { Tr("Flat"), Tr("Round"), Tr("Half round"), Tr("Frame"), Tr("Mesa 1"), Tr("Mesa 2"), Tr("Smooth 1"), Tr("Smooth 2"),
                                                    Tr("Point 1"), Tr("Point 2a"), Tr("Point 2b"), Tr("Ruffle 2a"), Tr("Ruffle 2b"), Tr("Ruffle 3a"), Tr("Ruffle 3b") };
    return names;
}

} // namespace ArtToolHelpers

// ===========================================================================
// LINE GALLERY
// ===========================================================================
namespace ArtLineGallery {

const std::vector<std::string>& ArrowheadNames() {
    static const std::vector<std::string> names = { Tr("None"), Tr("Triangle"), Tr("Open arrow"), Tr("Circle"), Tr("Square"), Tr("Diamond"), Tr("Bar"),
                                                    Tr("Xara straight"), Tr("Xara angled"), Tr("Xara rounded"), Tr("Xara spot"), Tr("Xara diamond"),
                                                    Tr("Xara feather"), Tr("Xara feather 2"), Tr("Xara hollow diamond") };
    return names;
}
const std::vector<std::string>& ProfileNames() {
    static const std::vector<std::string> names = { Tr("Constant"), Tr("Taper to end"), Tr("Taper from start"), Tr("Taper both ends"), Tr("Bulge") };
    return names;
}
const std::vector<std::string>& BrushNames() {
    static const std::vector<std::string> names = { Tr("None"), Tr("Dots"), Tr("Dashes"), Tr("Hearts") };
    return names;
}
const std::vector<std::string>& DashNames() {
    static const std::vector<std::string> names = { Tr("Solid"), Tr("Dotted"), Tr("Dashed"), Tr("Dash-dot"), Tr("Long dashes") };
    return names;
}

namespace {
    // The patterns in line widths: a dash's length, then the gap to the
    // next. Dotted is round dots - dashes of no length under round caps, a
    // dot's width between two - and the dot of dash-dot is one too; the
    // dashes of the others are the lengths they say, with round caps as
    // well, which every line here has (the cap's half width either end is
    // taken off the dash and put on the gap).
    const std::vector<std::vector<double>>& DashPatterns() {
        static const std::vector<std::vector<double>> patterns = {
            {},
            {0.0, 2.0},
            {3.0, 3.0},
            {3.0, 3.0, 0.0, 3.0},
            {7.0, 3.0},
        };
        return patterns;
    }
}

std::vector<double> Dashes(int index, float width) {
    const auto& patterns = DashPatterns();
    if (index <= 0 || index >= static_cast<int>(patterns.size())) return {};
    std::vector<double> dashes = patterns[static_cast<size_t>(index)];
    for (double& d : dashes) d *= std::max(0.05f, width);
    return dashes;
}

void SetWidth(StrokeData& stroke, float width) {
    if (!stroke.DashArray.empty() && stroke.Width > 1e-6f) {
        const double k = width / stroke.Width;
        for (double& d : stroke.DashArray) d *= k;
        stroke.DashOffset *= k;
    }
    stroke.Width = width;
}

std::vector<WidthSample> Profile(int index) {
    switch (index) {
        case 1: return {{0.0f, 1.0f}, {1.0f, 0.0f}};
        case 2: return {{0.0f, 0.0f}, {1.0f, 1.0f}};
        case 3: return {{0.0f, 0.0f}, {0.5f, 1.0f}, {1.0f, 0.0f}};
        case 4: return {{0.0f, 0.35f}, {0.5f, 1.0f}, {1.0f, 0.35f}};
        default: return {};
    }
}

std::optional<BrushData> Brush(int index) {
    if (index <= 0) return std::nullopt;
    BrushData b;
    b.Stamp = std::make_shared<VectorGroup>();
    b.Stamp->Id = "brush-stamp";
    switch (index) {
        case 1: {   // dots
            auto dot = std::make_shared<VectorCircle>();
            dot->Center = Point2Dd(0, 0);
            dot->Radius = 5;
            dot->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(dot);
            b.Spacing = 1.6f;
            break;
        }
        case 2: {   // dashes
            auto dash = std::make_shared<VectorRect>();
            dash->Bounds = Rect2Dd(0, 0, 14, 5);
            dash->RadiusX = dash->RadiusY = 2.5f;
            dash->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(dash);
            b.Spacing = 1.5f;
            break;
        }
        default: {  // hearts
            auto heart = std::make_shared<VectorPath>();
            heart->MoveTo(0, 6);
            heart->CurveTo(-8, -2, -8, -10, -3, -10);
            heart->CurveTo(-1, -10, 0, -8, 0, -7);
            heart->CurveTo(0, -8, 1, -10, 3, -10);
            heart->CurveTo(8, -10, 8, -2, 0, 6);
            heart->ClosePath();
            heart->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(heart);
            b.Spacing = 1.3f;
            break;
        }
    }
    return b;
}

void ApplyToStroke(StrokeData& stroke, const ArtToolOptions& o) {
    stroke.StartArrow.Kind = static_cast<ArrowheadKind>(std::clamp(o.lineStartArrow, 0, ArrowheadKindCount - 1));
    stroke.StartArrow.Scale = o.lineArrowScale;
    stroke.EndArrow.Kind = static_cast<ArrowheadKind>(std::clamp(o.lineEndArrow, 0, ArrowheadKindCount - 1));
    stroke.EndArrow.Scale = o.lineArrowScale;
    stroke.WidthProfile = Profile(o.lineProfile);
    // A pattern of the line's own (-1: one this gallery does not have, as
    // an imported drawing's) stays; a choice here replaces it. Round caps
    // make the dots, and the dashes' ends.
    if (o.lineDash >= 0) {
        stroke.DashArray = Dashes(o.lineDash, stroke.Width);
        stroke.DashOffset = 0.0;
        if (!stroke.DashArray.empty()) stroke.LineCap = StrokeLineCap::Round;
    }
    stroke.Brush = Brush(o.lineBrush);
    // The brush stamps take the line's colour.
    if (stroke.Brush && stroke.Brush->Stamp) {
        if (auto* c = std::get_if<Color>(&stroke.Fill))
            for (auto& child : stroke.Brush->Stamp->Children) if (child) child->Style.Fill = *c;
    }
}

void ReadFromStroke(const StrokeData& stroke, ArtToolOptions& o) {
    o.lineStartArrow = static_cast<int>(stroke.StartArrow.Kind);
    o.lineEndArrow = static_cast<int>(stroke.EndArrow.Kind);
    o.lineArrowScale = stroke.StartArrow.IsSet() ? stroke.StartArrow.Scale : stroke.EndArrow.IsSet() ? stroke.EndArrow.Scale : o.lineArrowScale;
    o.lineProfile = 0;
    for (int i = 1; i <= 4; ++i) {
        const auto p = Profile(i);
        if (p.size() != stroke.WidthProfile.size()) continue;
        bool same = true;
        for (size_t k = 0; k < p.size(); ++k)
            if (std::fabs(p[k].T - stroke.WidthProfile[k].T) > 1e-4f || std::fabs(p[k].Factor - stroke.WidthProfile[k].Factor) > 1e-4f) same = false;
        if (same) { o.lineProfile = i; break; }
    }
    // The dashes, measured in line widths against the gallery's patterns.
    o.lineDash = stroke.DashArray.empty() ? 0 : -1;
    if (!stroke.DashArray.empty() && stroke.Width > 1e-6f) {
        const auto& patterns = DashPatterns();
        for (size_t i = 1; i < patterns.size(); ++i) {
            if (patterns[i].size() != stroke.DashArray.size()) continue;
            bool same = true;
            for (size_t k = 0; k < patterns[i].size(); ++k)
                if (std::fabs(patterns[i][k] - stroke.DashArray[k] / stroke.Width) > 0.05) same = false;
            if (same) { o.lineDash = static_cast<int>(i); break; }
        }
    }
    o.lineBrush = 0;
    if (stroke.HasBrush() && stroke.Brush->Stamp && !stroke.Brush->Stamp->Children.empty()) {
        const auto& first = stroke.Brush->Stamp->Children.front();
        o.lineBrush = first->Type == VectorElementType::Circle ? 1
                    : first->Type == VectorElementType::Rectangle || first->Type == VectorElementType::RoundedRectangle ? 2 : 3;
    }
}

} // namespace ArtLineGallery

// ===========================================================================
// OPTIONS AS PICTURES
// ===========================================================================

namespace ArtOptionPreviews {

namespace {
    // The drawing at two pixels a unit - a sharp picture on a screen of
    // either density - as an image.
    std::shared_ptr<UCImage> Rendered(const VectorDocument& doc) {
        VectorRasterOptions options;
        options.width = static_cast<int>(std::lround(doc.Size.width * 2));
        options.height = static_cast<int>(std::lround(doc.Size.height * 2));
        std::string error;
        auto layer = RasterizeVectorDocument(doc, options, error);
        if (!layer || layer->GetWidth() <= 0 || layer->GetHeight() <= 0) return nullptr;
        return UCImage::FromRgba(layer->Row(0), layer->GetWidth(), layer->GetHeight());
    }

    std::shared_ptr<VectorDocument> Sheet(float width) {
        auto doc = std::make_shared<VectorDocument>();
        doc->Size = Size2Dd{width, kHeight};
        doc->ViewBox = Rect2Dd(0, 0, width, kHeight);
        doc->AddLayer("Layer 1");
        return doc;
    }

    // A line across the sample's box, black, `width` wide, as the options
    // make it; `left` and `right` are where it starts and ends, so an
    // arrowhead has the room it needs at its end.
    std::shared_ptr<UCImage> Line(const ArtToolOptions& o, float width, double left, double right) {
        auto doc = Sheet(kLineWidth);
        auto line = std::make_shared<VectorPath>();
        line->MoveTo(left, kHeight / 2);
        line->LineTo(right, kHeight / 2);
        StrokeData stroke;
        stroke.Fill = Color(0, 0, 0, 255);
        stroke.Width = width;
        stroke.LineCap = StrokeLineCap::Round;
        stroke.LineJoin = StrokeLineJoin::Round;
        ArtLineGallery::ApplyToStroke(stroke, o);
        line->Style.Stroke = stroke;
        doc->Layers.front()->AddChild(line);
        return Rendered(*doc);
    }

    template <typename Make>
    std::vector<std::shared_ptr<UCImage>> Each(size_t count, Make make) {
        std::vector<std::shared_ptr<UCImage>> pictures;
        pictures.reserve(count);
        for (size_t i = 0; i < count; ++i) pictures.push_back(make(static_cast<int>(i)));
        return pictures;
    }
}

std::vector<std::shared_ptr<UCImage>> Arrowheads(bool atStart) {
    auto make = [](bool start) {
        return Each(ArtLineGallery::ArrowheadNames().size(), [start](int kind) {
            ArtToolOptions o;
            (start ? o.lineStartArrow : o.lineEndArrow) = kind;
            o.lineArrowScale = 1.6f;   // large enough to tell one head from the next
            // The head at the end it belongs to, the line's other end plain.
            return Line(o, 2.0f, start ? 16.0 : 4.0, start ? kLineWidth - 4.0 : kLineWidth - 16.0);
        });
    };
    static const auto starts = make(true);
    static const auto ends = make(false);
    return atStart ? starts : ends;
}

std::vector<std::shared_ptr<UCImage>> Profiles() {
    static const auto pictures = Each(ArtLineGallery::ProfileNames().size(), [](int profile) {
        ArtToolOptions o;
        o.lineProfile = profile;
        return Line(o, 9.0f, 6.0, kLineWidth - 6.0);   // wide enough to show where it thins
    });
    return pictures;
}

std::vector<std::shared_ptr<UCImage>> Brushes() {
    static const auto pictures = Each(ArtLineGallery::BrushNames().size(), [](int brush) {
        ArtToolOptions o;
        o.lineBrush = brush;
        return Line(o, brush == 0 ? 2.0f : 7.0f, 6.0, kLineWidth - 6.0);
    });
    return pictures;
}

std::vector<std::shared_ptr<UCImage>> Dashes() {
    static const auto pictures = Each(ArtLineGallery::DashNames().size(), [](int dash) {
        ArtToolOptions o;
        o.lineDash = dash;
        return Line(o, 2.5f, 4.0, kLineWidth - 4.0);
    });
    return pictures;
}

std::vector<std::shared_ptr<UCImage>> Bevels() {
    static const auto pictures = Each(ArtToolHelpers::BevelKindNames().size(), [](int kind) {
        auto doc = Sheet(kTileWidth);
        auto slab = std::make_shared<VectorRect>();
        slab->Bounds = Rect2Dd(1, 1, kTileWidth - 2, kHeight - 2);
        slab->Style.Fill = Color(150, 160, 178, 255);
        BevelEffect bevel;
        bevel.Kind = static_cast<BevelKind>(kind);
        bevel.Indent = 5.0f;
        bevel.Contrast = 0.7f;
        slab->Effects.Bevel = bevel;
        doc->Layers.front()->AddChild(slab);
        return Rendered(*doc);
    });
    return pictures;
}

std::vector<std::shared_ptr<UCImage>> ColourBlends() {
    static const auto pictures = Each(ArtToolHelpers::ColourBlendNames().size(), [](int kind) {
        // A blend of two bars, as the Blend tool makes one: the steps
        // between are the run of colours.
        auto doc = Sheet(kTileWidth);
        auto bar = [](double x, const Color& colour) {
            auto r = std::make_shared<VectorRect>();
            r->Bounds = Rect2Dd(x, 2, 4, kHeight - 4);
            r->Style.Fill = colour;
            return r;
        };
        auto blend = std::make_shared<VectorBlend>();
        blend->Steps = 5;
        blend->ColourEffect = static_cast<ColourBlendKind>(kind);
        blend->AddChild(bar(1, Color(226, 60, 48, 255)));
        blend->AddChild(bar(kTileWidth - 5, Color(40, 92, 222, 255)));
        doc->Layers.front()->AddChild(blend);
        return Rendered(*doc);
    });
    return pictures;
}

} // namespace ArtOptionPreviews

void ArtApplyBitmapFill(VectorElement& element, const ArtPicture& picture) {
    if (!picture.Valid()) return;
    const Rect2Dd b = element.GetBoundingBox();
    const double pw = picture.width, ph = picture.height;
    // One copy covers the box: the larger of the two scales, centred.
    double k = 1.0;
    if (b.width > 0 && b.height > 0) k = std::max(b.width / pw, b.height / ph);
    const double w = pw * k, h = ph * k;
    const double x = b.x + (b.width - w) / 2, y = b.y + (b.height - h) / 2;
    element.Style.Fill = MakeBitmapFill(picture.source, picture.mimeType, pw, ph,
                                        Point2Dd(x, y), Point2Dd(x + w, y), Point2Dd(x, y + h));
}

void ArtApplyFractalFill(VectorElement& element, uint32_t seed, float graininess, const Color& colour) {
    const Rect2Dd b = element.GetBoundingBox();
    const double side = std::max(1.0, std::max(b.width, b.height));
    FractalParameters fp;
    fp.Seed = seed;
    fp.Graininess = graininess;
    fp.StartColour = colour;
    fp.EndColour = Color(255, 255, 255, 255);
    element.Style.Fill = MakeFractalFill(fp, Point2Dd(b.x, b.y), Point2Dd(b.x + side, b.y), Point2Dd(b.x, b.y + side));
}

ArtPicture ArtBitmapFillPicture(const VectorElement& element) {
    ArtPicture p;
    const PatternData* pattern = PatternOf(element.Style.Fill);
    const VectorImage* image = pattern ? BitmapFillImage(*pattern) : nullptr;
    if (!image) return p;
    p.source = image->Source;
    p.mimeType = image->MimeType;
    const Rect2Dd vb = pattern->ViewBox.width > 0 ? pattern->ViewBox : image->Bounds;
    p.width = static_cast<int>(std::lround(vb.width));
    p.height = static_cast<int>(std::lround(vb.height));
    return p;
}

using namespace ArtOptionWidgets;
using namespace ArtToolHelpers;

namespace {

    std::vector<Point2Dd> ToView(const VectorViewTransform& v, const std::vector<Point2Dd>& pts) {
        std::vector<Point2Dd> out;
        out.reserve(pts.size());
        for (const auto& p : pts) out.push_back(v.DocToView(p));
        return out;
    }

    void DrawViewSquare(IRenderContext* ctx, const Point2Dd& c, double size, const Color& fill, const Color& border) {
        const Rect2Dd r(c.x - size / 2, c.y - size / 2, size, size);
        ctx->SetFillPaint(fill);
        ctx->FillRectangle(r);
        ctx->SetStrokePaint(border);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRectangle(r);
    }

    // Re-finds the elements of a selection after a history snapshot.
    void ReselectByIds(ArtToolContext& ctx, const std::vector<std::string>& ids) {
        if (!ctx.selection || !ctx.getDocument) return;
        auto doc = ctx.getDocument();
        if (!doc) return;
        std::vector<ElementPtr> fresh;
        for (const auto& id : ids) if (auto e = doc->FindElementById(id)) fresh.push_back(e);
        ctx.selection->Set(fresh);
    }

    // The 16 px drawing of an option's choice: media/icons/artcreator/16/
    // opt-<name>.svg.
    std::string OptionIcon(const ArtToolContext& ctx, const std::string& name) {
        const std::string file = "16/opt-" + name + ".svg";
        return ctx.iconPath ? ctx.iconPath(file) : file;
    }
    std::vector<std::string> OptionIcons(const ArtToolContext& ctx, std::initializer_list<const char*> names) {
        std::vector<std::string> paths;
        for (const char* name : names) paths.push_back(OptionIcon(ctx, name));
        return paths;
    }

    // Whether the selection is what the Crop tool crops: one picture, or one
    // cropped picture (CropTool, below).
    bool SelectionCanBeCropped(ArtToolContext& ctx);

    // What the handles round the selection do: Scale and Rotate are the
    // Selector's two sets of handles, Crop - of a picture, the part of it
    // that shows made smaller without scaling it - is the Crop tool's. The
    // one switch stands in the options of both tools, so cropping reads as a
    // third way of the Selector's and either of the others is one click
    // back; a click on the selected object steps through the same three
    // (Scale, Crop for a picture, Rotate). `lit` is the segment for the tool
    // and handles in use.
    enum HandlesSwitchSegment { kHandlesScale = 0, kHandlesCrop = 1, kHandlesRotate = 2 };

    // From the Crop tool to the Selector with these handles showing. The
    // Selector always starts on its Scale handles, so Rotate is set once it
    // is the tool, and its options built again to show it.
    void BackToSelector(ArtToolContext& ctx, VectorHandleMode handles) {
        if (!ctx.selectTool) return;
        ctx.selectTool(ArtToolId::Selector);
        if (handles == VectorHandleMode::Scale) return;
        ctx.canvas->SetHandleMode(handles);
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    std::shared_ptr<UltraCanvasSegmentedControl> AddHandlesSwitch(ArtToolContext& ctx, UltraCanvasContainer& section,
                                                                 const std::string& id, int lit) {
        using namespace ArtOptionWidgets;
        const auto icon = [&ctx](const char* file) {
            return ctx.iconPath ? ctx.iconPath((std::string("16/") + file).c_str()) : std::string(file);
        };
        const bool cropping = lit == kHandlesCrop;
        // Three icons and no words, so the switch is no wider than the two it
        // had; each says what it is as the pointer rests on it. Rotate's edge
        // handles skew: the tooltip says so, the icon only names the corners'.
        auto handles = AddSwitch(section, id, { "", "", "" }, lit,
            [&ctx, cropping](int i) {
                if (i == kHandlesCrop) {
                    if (!cropping && ctx.selectTool && SelectionCanBeCropped(ctx)) ctx.selectTool(ArtToolId::Crop);
                    return;
                }
                const VectorHandleMode handles = i == kHandlesRotate ? VectorHandleMode::Rotate : VectorHandleMode::Scale;
                if (cropping) BackToSelector(ctx, handles);
                else ctx.canvas->SetHandleMode(handles);
            },
            { icon("scale.svg"), icon("crop.svg"), icon("rotate.svg") });
        handles->SetSegmentTooltip(kHandlesScale, Tr("Scale: the handles resize the selection"));
        handles->SetSegmentTooltip(kHandlesCrop, Tr("Crop: the handles set the part of a picture that shows"));
        handles->SetSegmentTooltip(kHandlesRotate, Tr("Rotate: the handles turn and shear the selection"));
        return handles;
    }

// ===========================================================================
// SELECTOR
// ===========================================================================

class SelectorTool : public ArtTool {
public:
    SelectorTool() : ArtTool(ArtToolId::Selector, Tr("Selector"), "selector.svg", 'V',
                             Tr("Click to select, drag to move, drag a handle to scale; click again for rotate / skew")) {}

    UCMouseCursor Cursor() const override { return UCMouseCursor::Arrow; }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        pressDoc = e.snapped;
        lastDoc = e.snapped;
        dragged = false;
        auto* canvas = ctx.canvas;
        const VectorHandle h = canvas->HitTestHandle(e.view);
        if (h != VectorHandle::NoHandle && h != VectorHandle::Body) {
            activeHandle = h;
            accumulated = 0;
            handleAngle = canvas->RotationHandleAngle();
            startAngle = handleAngle;
            if (canvas->GetHandleMode() == VectorHandleMode::Rotate) BeginSkew(canvas, h);
            ctx.history->BeginEdit(canvas->GetHandleMode() == VectorHandleMode::Rotate
                                   ? (h == VectorHandle::Center ? Tr("Move Centre") : Tr("Rotate")) : Tr("Scale"));
            canvas->SetDraggedHandle(h);
            return;
        }
        auto hit = canvas->HitTest(e.doc, 4.0);
        if (hit) {
            ElementPtr target = (e.ctrl && hit->element) ? hit->element : (hit->topLevel ? hit->topLevel : hit->element);
            if (e.shift) ctx.selection->Toggle(target);
            else if (!ctx.selection->Contains(target)) ctx.selection->Set(target);
            else if (h == VectorHandle::Body) toggleModePending = true;
            moving = !ctx.selection->Empty();
            if (moving) ctx.history->BeginEdit(Tr("Move"));
        } else {
            if (!e.shift) ctx.selection->Clear();
            canvas->SetHandleMode(VectorHandleMode::Scale);
            SyncModeSwitch(ctx);
            marquee = true;
        }
    }

    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        dragged = true;
        if (activeHandle != VectorHandle::NoHandle) { DragHandle(ctx, e); return; }
        if (moving) {
            double dx = e.snapped.x - lastDoc.x, dy = e.snapped.y - lastDoc.y;
            if (e.ctrl) { if (std::fabs(e.snapped.x - pressDoc.x) > std::fabs(e.snapped.y - pressDoc.y)) dy = pressDoc.y - lastDoc.y; else dx = pressDoc.x - lastDoc.x; }
            TranslateElements(ctx.selection->Elements(), dx, dy);
            // A moved rotation centre goes with the objects.
            if (ctx.canvas->HasRotationCenter()) {
                const Point2Dd c = ctx.canvas->GetRotationCenter();
                ctx.canvas->SetRotationCenter(Point2Dd(c.x + dx, c.y + dy));
            }
            lastDoc = Point2Dd(lastDoc.x + dx, lastDoc.y + dy);
            ctx.canvas->Refresh();
        } else if (marquee) {
            currentDoc = e.doc;
            ctx.canvas->Refresh();
        }
    }

    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto* canvas = ctx.canvas;
        if (activeHandle != VectorHandle::NoHandle) {
            activeHandle = VectorHandle::NoHandle;
            canvas->SetDraggedHandle(VectorHandle::NoHandle);
            canvas->SetRotationHandleAngle(std::nullopt);
            if (dragged) ctx.history->EndEdit(); else ctx.history->CancelEdit();
            if (ctx.setStatus) ctx.setStatus(name + ": " + hint);
        } else if (moving) {
            moving = false;
            if (dragged) ctx.history->EndEdit();
            else {
                ctx.history->CancelEdit();
                if (toggleModePending) {
                    // The next handles: scale, crop (a picture's), rotate,
                    // and round again. Cropping is the Crop tool's, whose
                    // click on the picture goes on to Rotate.
                    toggleModePending = false;
                    if (canvas->GetHandleMode() == VectorHandleMode::Scale && SelectionCanBeCropped(ctx) && ctx.selectTool) {
                        ctx.selectTool(ArtToolId::Crop);
                        return;
                    }
                    canvas->SetHandleMode(canvas->GetHandleMode() == VectorHandleMode::Scale
                                          ? VectorHandleMode::Rotate : VectorHandleMode::Scale);
                    SyncModeSwitch(ctx);
                }
            }
            toggleModePending = false;
        } else if (marquee) {
            marquee = false;
            if (dragged) {
                const Rect2Dd r = DragRect(pressDoc, e.doc, false, false);
                auto found = canvas->ElementsIn(r, true);
                if (e.shift) for (auto& el : found) ctx.selection->Add(el);
                else ctx.selection->Set(found);
            }
            canvas->Refresh();
        }
    }

    void OnHover(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        const VectorHandle h = ctx.canvas->HitTestHandle(e.view);
        UCMouseCursor c = UCMouseCursor::Arrow;
        const bool rotate = ctx.canvas->GetHandleMode() == VectorHandleMode::Rotate;
        switch (h) {
            case VectorHandle::TopLeft: case VectorHandle::BottomRight: c = rotate ? UCMouseCursor::Cross : UCMouseCursor::SizeNWSE; break;
            case VectorHandle::TopRight: case VectorHandle::BottomLeft: c = rotate ? UCMouseCursor::Cross : UCMouseCursor::SizeNESW; break;
            case VectorHandle::Top: case VectorHandle::Bottom: c = rotate ? UCMouseCursor::SizeWE : UCMouseCursor::SizeNS; break;
            case VectorHandle::Left: case VectorHandle::Right: c = rotate ? UCMouseCursor::SizeNS : UCMouseCursor::SizeWE; break;
            case VectorHandle::Center: c = UCMouseCursor::SizeAll; break;
            case VectorHandle::Rotation: c = UCMouseCursor::Hand; break;
            case VectorHandle::Body: c = UCMouseCursor::SizeAll; break;
            default: break;
        }
        ctx.canvas->SetToolCursor(c);
    }

    void OnDoubleClick(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) return;
        // A text opens for typing where it lies, with the Text tool.
        if (hit->element->Type == VectorElementType::Text) {
            auto text = std::static_pointer_cast<VectorText>(hit->element);
            if (ctx.selectTool) ctx.selectTool(ArtToolId::Text);
            if (ctx.requestText) ctx.requestText(e.doc, text);
            return;
        }
        // A picture (or a cropped one) opens for cropping, with the Crop tool.
        if (hit->element->Type == VectorElementType::Image) {
            const ElementPtr parent = ParentOf(hit->element);
            const bool cropped = parent && parent->Type == VectorElementType::ClipView;
            ctx.selection->Set(cropped ? parent : hit->element);
            if (ctx.selectTool) ctx.selectTool(ArtToolId::Crop);
            return;
        }
        ctx.selection->Set(hit->element);
        if (ctx.selectTool) ctx.selectTool(ArtToolId::ShapeEditor);
    }

    bool OnKey(ArtToolContext& ctx, const UCEvent& k) override {
        if (k.virtualKey == UCKeys::Escape) { ctx.selection->Clear(); return true; }
        const double step = k.shift ? 10.0 : 1.0;
        double dx = 0, dy = 0;
        if (k.virtualKey == UCKeys::Left) dx = -step; else if (k.virtualKey == UCKeys::Right) dx = step;
        else if (k.virtualKey == UCKeys::Up) dy = -step; else if (k.virtualKey == UCKeys::Down) dy = step;
        if ((dx != 0 || dy != 0) && !ctx.selection->Empty()) {
            // a screen pixel, or in icon mode one of the icon's pixels
            const double s = ctx.iconPixel > 0 ? ctx.iconPixel : ctx.canvas->PixelsToDoc(1.0);
            ctx.history->Record(Tr("Nudge"), [&]() { TranslateElements(ctx.selection->Elements(), dx * s, dy * s); }, true);
            return true;
        }
        return false;
    }

    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!marquee || !dragged) return;
        const Rect2Dd r = v.DocToView(DragRect(pressDoc, currentDoc, false, false));
        ctx->SetFillPaint(Color(30, 100, 220, 30));
        ctx->FillRectangle(r);
        ctx->SetStrokePaint(Color(30, 100, 220, 200));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        ctx->DrawRectangle(r);
        ctx->SetLineDash(UCDashPattern());
    }

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        const auto icon = [&ctx](const char* file) { return ctx.iconPath ? ctx.iconPath(file) : std::string(file); };
        // Which handles a click on the selection shows; a second click on it
        // switches them too, and the switch follows (SyncModeSwitch).
        auto handles = AddSection(panel, "ac-sel-handles", Tr("Handles"));
        // Crop is for a picture: greyed for anything else (UpdateButtons).
        modeSwitch = AddHandlesSwitch(ctx, *handles, "ac-sel-mode",
                                      ctx.canvas->GetHandleMode() == VectorHandleMode::Rotate ? kHandlesRotate : kHandlesScale);
        // How Rotate shows its handle: a ring of degrees round the centre,
        // or a stem from it to just beyond the frame. Kept in the settings.
        auto handleStyle = AddSwitch(*handles, "ac-sel-rothandle", { Tr("Dial"), Tr("Stem") },
                  ctx.canvas->GetRotationHandleStyle() == VectorRotationHandleStyle::Stem ? 1 : 0,
                  [&ctx](int i) {
                      const auto style = i == 1 ? VectorRotationHandleStyle::Stem : VectorRotationHandleStyle::Dial;
                      if (ctx.setRotationHandleStyle) ctx.setRotationHandleStyle(style);
                      else ctx.canvas->SetRotationHandleStyle(style);
                  });
        handleStyle->SetTooltip(Tr("Rotation handle: a dial of degrees round the centre, or a stem to a knob beyond the frame"));
        // The order in the stack above, the spacing below it.
        auto arrange = AddSection(panel, "ac-sel-arrange", Tr("Arrange"));
        arrangeButtons = AddIconBar(*arrange, "ac-sel-z", {
            { icon("to-front.svg"), Tr("Bring to front"), [&ctx]() { Reorder(ctx, ZOrderMove::ToFront, Tr("Bring to Front")); } },
            { icon("forward.svg"), Tr("Bring forward"), [&ctx]() { Reorder(ctx, ZOrderMove::Forward, Tr("Bring Forward")); } },
            { icon("backward.svg"), Tr("Send backward"), [&ctx]() { Reorder(ctx, ZOrderMove::Backward, Tr("Send Backward")); } },
            { icon("to-back.svg"), Tr("Send to back"), [&ctx]() { Reorder(ctx, ZOrderMove::ToBack, Tr("Send to Back")); } },
        });
        distributeButtons = AddIconBar(*arrange, "ac-sel-di", {
            { icon("distribute-h.svg"), Tr("Horizontal centres evenly"), [&ctx]() { Distribute(ctx, DistributeMode::HorizontalCenters); } },
            { icon("distribute-v.svg"), Tr("Vertical centres evenly"), [&ctx]() { Distribute(ctx, DistributeMode::VerticalCenters); } },
            { "", "", nullptr },
            { icon("space-h.svg"), Tr("Equal horizontal gaps"), [&ctx]() { Distribute(ctx, DistributeMode::HorizontalGaps); } },
            { icon("space-v.svg"), Tr("Equal vertical gaps"), [&ctx]() { Distribute(ctx, DistributeMode::VerticalGaps); } },
        });
        // Across in the upper row, down in the lower.
        auto alignBox = AddSection(panel, "ac-sel-align", Tr("Align"));
        auto align = AddIconBar(*alignBox, "ac-sel-al", {
            { icon("align-left.svg"), Tr("Align left edges"), [&ctx]() { Align(ctx, AlignMode::Left); } },
            { icon("align-hcentre.svg"), Tr("Align horizontal centres"), [&ctx]() { Align(ctx, AlignMode::HorizontalCenter); } },
            { icon("align-right.svg"), Tr("Align right edges"), [&ctx]() { Align(ctx, AlignMode::Right); } },
            { "", "", nullptr },
            { icon("align-page.svg"), Tr("Centre on page"), [&ctx]() { CentreOnPage(ctx); } },
        });
        // The page centres a single object too; the edges need two.
        pageButton = align.back();
        align.pop_back();
        alignButtons = align;
        const auto down = AddIconBar(*alignBox, "ac-sel-alv", {
            { icon("align-top.svg"), Tr("Align top edges"), [&ctx]() { Align(ctx, AlignMode::Top); } },
            { icon("align-vcentre.svg"), Tr("Align vertical centres"), [&ctx]() { Align(ctx, AlignMode::VerticalCenter); } },
            { icon("align-bottom.svg"), Tr("Align bottom edges"), [&ctx]() { Align(ctx, AlignMode::Bottom); } },
        });
        alignButtons.insert(alignButtons.end(), down.begin(), down.end());
        UpdateButtons(ctx);
    }

    void OnSelectionChanged(ArtToolContext& ctx) override { UpdateButtons(ctx); }

private:
    // Arrange needs one object, Align two and Distribute three: until the
    // selection has them the buttons are greyed rather than doing nothing.
    void UpdateButtons(ArtToolContext& ctx) {
        const size_t n = ctx.selection ? ctx.selection->Count() : 0;
        auto enable = [](const std::vector<std::shared_ptr<UltraCanvasButton>>& buttons, bool on) {
            for (const auto& b : buttons) if (b && b->IsDisabled() == on) b->SetDisabled(!on);
        };
        enable(arrangeButtons, n >= 1);
        enable({ pageButton }, n >= 1);
        enable(alignButtons, n >= 2);
        enable(distributeButtons, n >= 3);
        // Crop: with one picture selected.
        if (modeSwitch) {
            const bool picture = SelectionCanBeCropped(ctx);
            if (modeSwitch->IsSegmentEnabled(kHandlesCrop) != picture) modeSwitch->SetSegmentEnabled(kHandlesCrop, picture);
        }
    }

    void SyncModeSwitch(ArtToolContext& ctx) {
        const int index = ctx.canvas->GetHandleMode() == VectorHandleMode::Rotate ? kHandlesRotate : kHandlesScale;
        if (modeSwitch && modeSwitch->GetSelectedIndex() != index) modeSwitch->SetSelectedIndex(index);
    }

    // As the Arrange menu's: inside one history edit, the selection found
    // again in the snapshot afterwards.
    static void Reorder(ArtToolContext& ctx, ZOrderMove move, const std::string& label) {
        if (ctx.selection->Empty()) return;
        auto ids = ctx.selection->Ids();
        ctx.history->Record(label, [&]() { ReorderElements(ctx.selection->Elements(), move); });
        ReselectByIds(ctx, ids);
    }

    static void Align(ArtToolContext& ctx, AlignMode mode) {
        if (ctx.selection->Count() < 2) return;
        auto ids = ctx.selection->Ids();
        ctx.history->Record(Tr("Align"), [&]() { AlignElements(ctx.selection->Elements(), mode); });
        ReselectByIds(ctx, ids);
    }

    static void CentreOnPage(ArtToolContext& ctx) {
        auto doc = ctx.getDocument ? ctx.getDocument() : nullptr;
        if (ctx.selection->Empty() || !doc) return;
        auto ids = ctx.selection->Ids();
        const Rect2Dd page(0, 0, doc->Size.width, doc->Size.height);
        ctx.history->Record(Tr("Centre on Page"), [&]() {
            AlignElements(ctx.selection->Elements(), AlignMode::HorizontalCenter, page);
            AlignElements(ctx.selection->Elements(), AlignMode::VerticalCenter, page);
        });
        ReselectByIds(ctx, ids);
    }

    static void Distribute(ArtToolContext& ctx, DistributeMode mode) {
        if (ctx.selection->Count() < 3) return;
        auto ids = ctx.selection->Ids();
        ctx.history->Record(Tr("Distribute"), [&]() { DistributeElements(ctx.selection->Elements(), mode); });
        ReselectByIds(ctx, ids);
    }

    void DragHandle(ArtToolContext& ctx, const VectorPointerEvent& e) {
        auto* canvas = ctx.canvas;
        const Rect2Dd cur = canvas->SelectionBounds();
        if (cur.width <= 0 || cur.height <= 0) return;
        if (canvas->GetHandleMode() == VectorHandleMode::Rotate) {
            if (activeHandle == VectorHandle::Center) { canvas->SetRotationCenter(e.snapped); return; }
            const Point2Dd c = canvas->GetRotationCenter();
            const bool corner = activeHandle == VectorHandle::TopLeft || activeHandle == VectorHandle::TopRight ||
                                activeHandle == VectorHandle::BottomLeft || activeHandle == VectorHandle::BottomRight;
            if (activeHandle == VectorHandle::Rotation) {
                // The handle points at the pointer: the selection turns by
                // what that moves it. Ctrl holds it to 15 degree angles.
                const double dx = e.doc.x - c.x, dy = e.doc.y - c.y;
                if (std::hypot(dx, dy) < 1e-9) return;
                double target = std::atan2(-dx, -dy) * kRadToDeg;   // counter-clockwise from up
                if (e.ctrl) target = std::round(target / 15.0) * 15.0;
                const double turn = std::remainder(target - handleAngle, 360.0);
                if (std::fabs(turn) > 1e-9) RotateElements(ctx.selection->Elements(), -turn / kRadToDeg, c);
                handleAngle += turn;
                ShowTurn(ctx);
                lastDoc = e.doc;
                canvas->Refresh();
                return;
            }
            if (corner) {
                const double a0 = std::atan2(lastDoc.y - c.y, lastDoc.x - c.x);
                double a1 = std::atan2(e.doc.y - c.y, e.doc.x - c.x);
                if (e.ctrl) {   // constrain to 15 degree steps of the total angle
                    const double total = std::atan2(e.doc.y - c.y, e.doc.x - c.x) - std::atan2(pressDoc.y - c.y, pressDoc.x - c.x);
                    const double stepped = std::round(total / (M_PI / 12)) * (M_PI / 12);
                    a1 = a0 + (stepped - accumulated);
                    accumulated = stepped;
                }
                RotateElements(ctx.selection->Elements(), a1 - a0, c);
                // The context's angles run clockwise, the handle's counter.
                handleAngle -= (a1 - a0) * kRadToDeg;
                ShowTurn(ctx);
            } else if (skewReady) {
                // Edge handles skew along the frame's own edges: the dragged
                // handle follows the pointer along its edge, the centre stays.
                const Point2Dd moved = skewToFrame.Transform(Point2Dd(e.doc.x - pressDoc.x, e.doc.y - pressDoc.y));
                const double total = skewAlongTop ? moved.x / skewHandleOffset : moved.y / skewHandleOffset;
                const double step = total - skewApplied;
                if (std::fabs(step) > 1e-12) {
                    const Matrix3x3 shear = skewAlongTop ? Matrix3x3::FromValues(1, step, 0, 1, 0, 0)
                                                         : Matrix3x3::FromValues(1, 0, step, 1, 0, 0);
                    TransformElements(ctx.selection->Elements(),
                                      Matrix3x3::Translate(skewCentre.x, skewCentre.y) * skewFromFrame * shear *
                                      skewToFrame * Matrix3x3::Translate(-skewCentre.x, -skewCentre.y));
                    skewApplied = total;
                }
            }
            lastDoc = e.doc;
            canvas->Refresh();
            return;
        }
        double sx = 1, sy = 1;
        Point2Dd pivot(cur.x, cur.y);
        const bool left = activeHandle == VectorHandle::TopLeft || activeHandle == VectorHandle::Left || activeHandle == VectorHandle::BottomLeft;
        const bool right = activeHandle == VectorHandle::TopRight || activeHandle == VectorHandle::Right || activeHandle == VectorHandle::BottomRight;
        const bool top = activeHandle == VectorHandle::TopLeft || activeHandle == VectorHandle::Top || activeHandle == VectorHandle::TopRight;
        const bool bottom = activeHandle == VectorHandle::BottomLeft || activeHandle == VectorHandle::Bottom || activeHandle == VectorHandle::BottomRight;
        if (right) { pivot.x = cur.x; sx = (e.snapped.x - cur.x) / cur.width; }
        if (left) { pivot.x = cur.x + cur.width; sx = (pivot.x - e.snapped.x) / cur.width; }
        if (bottom) { pivot.y = cur.y; sy = (e.snapped.y - cur.y) / cur.height; }
        if (top) { pivot.y = cur.y + cur.height; sy = (pivot.y - e.snapped.y) / cur.height; }
        const bool corner = (left || right) && (top || bottom);
        if (e.ctrl) {   // about the centre
            pivot = Point2Dd(cur.x + cur.width / 2, cur.y + cur.height / 2);
            if (left || right) sx = 2 * sx - 1;
            if (top || bottom) sy = 2 * sy - 1;
        }
        // Width and height alike: with the transform bar's ratio lock, or
        // shift on a corner (shift frees a corner while the lock is on). An
        // edge handle under the lock scales the other way by as much, about
        // the middle of its edge.
        if (corner && (ctx.lockAspectRatio != e.shift)) {
            sx = sy = std::max(sx, sy);
        } else if (!corner && ctx.lockAspectRatio) {
            if (left || right) { sy = sx; if (!e.ctrl) pivot.y = cur.y + cur.height / 2; }
            else               { sx = sy; if (!e.ctrl) pivot.x = cur.x + cur.width / 2; }
        }
        if (std::fabs(sx) < 0.01 || std::fabs(sy) < 0.01 || !std::isfinite(sx) || !std::isfinite(sy)) return;
        ScaleElements(ctx.selection->Elements(), sx, sy, pivot);
        canvas->Refresh();
    }

    // While the selection turns the rotation handle shows the angle, and
    // the status line the angle and the turn so far.
    void ShowTurn(ArtToolContext& ctx) {
        ctx.canvas->SetRotationHandleAngle(handleAngle);
        if (!ctx.setStatus) return;
        double shown = std::remainder(handleAngle, 360.0);
        if (std::fabs(shown) < 0.05) shown = 0;
        char angle[32], turn[32];
        std::snprintf(angle, sizeof(angle), "%.1f", shown);
        std::snprintf(turn, sizeof(turn), "%+.1f", handleAngle - startAngle);
        ctx.setStatus(TrF("Rotate: {0}\xC2\xB0 ({1}\xC2\xB0)", angle, turn));
    }

    static constexpr double kRadToDeg = 180.0 / M_PI;

    // An edge handle of the Rotate handles skews in the frame's own axes -
    // its top edge across, its left edge down - as the frame stood when the
    // drag began: the top and bottom handles slide along the top edge, the
    // side handles along the side edges, about the rotation centre. The
    // axes are kept for the whole drag, so the steps add up exactly.
    void BeginSkew(UltraCanvasVectorCanvas* canvas, VectorHandle h) {
        skewReady = false;
        const bool topOrBottom = h == VectorHandle::Top || h == VectorHandle::Bottom;
        if (!topOrBottom && h != VectorHandle::Left && h != VectorHandle::Right) return;
        const auto f = canvas->SelectionFrame();
        const Point2Dd across(f[1].x - f[0].x, f[1].y - f[0].y), down(f[3].x - f[0].x, f[3].y - f[0].y);
        skewFromFrame = Matrix3x3::FromValues(across.x, down.x, across.y, down.y, 0, 0);
        if (std::fabs(skewFromFrame.Determinant()) < 1e-12) return;
        skewToFrame = skewFromFrame.Inverse();
        skewCentre = canvas->GetRotationCenter();
        // How far the dragged edge lies from the centre across the frame:
        // a shift of the pointer along the edge over it is the shear.
        const int a = h == VectorHandle::Top ? 0 : h == VectorHandle::Right ? 1 : h == VectorHandle::Bottom ? 2 : 3;
        const Point2Dd mid((f[a].x + f[(a + 1) % 4].x) / 2 - skewCentre.x, (f[a].y + f[(a + 1) % 4].y) / 2 - skewCentre.y);
        const Point2Dd local = skewToFrame.Transform(mid);
        skewAlongTop = topOrBottom;
        skewHandleOffset = topOrBottom ? local.y : local.x;
        skewApplied = 0;
        // An edge through the centre has nothing to lean about.
        skewReady = std::fabs(skewHandleOffset) > 1e-6;
    }

    bool moving = false, marquee = false, dragged = false, toggleModePending = false;
    VectorHandle activeHandle = VectorHandle::NoHandle;
    // The panel's widgets from the last BuildOptions (the panel owns them too).
    std::shared_ptr<UltraCanvasSegmentedControl> modeSwitch;
    std::vector<std::shared_ptr<UltraCanvasButton>> arrangeButtons, alignButtons, distributeButtons;
    std::shared_ptr<UltraCanvasButton> pageButton;
    double accumulated = 0;
    // The way the rotation handle points while the selection turns, and
    // where it pointed when the drag began (degrees, counter-clockwise).
    double handleAngle = 0, startAngle = 0;
    // The skew of an edge handle (BeginSkew).
    bool skewReady = false, skewAlongTop = true;
    Matrix3x3 skewFromFrame, skewToFrame;
    Point2Dd skewCentre;
    double skewHandleOffset = 1, skewApplied = 0;
    Point2Dd pressDoc, lastDoc, currentDoc;
};

// ===========================================================================
// SHAPE EDITOR (nodes and handles)
// ===========================================================================

class ShapeEditorTool : public ArtTool {
public:
    ShapeEditorTool() : ArtTool(ArtToolId::ShapeEditor, Tr("Shape Editor"), "shape-editor.svg", 'F',
                                Tr("Drag nodes and handles; click a line to select it, double-click it to add a node")) {}

    void Activate(ArtToolContext& ctx) override { Load(ctx); }
    void Deactivate(ArtToolContext&) override { path = nullptr; bezier = UltraCanvasBezierPath(); selectedNodes.clear(); }
    void OnSelectionChanged(ArtToolContext& ctx) override { Load(ctx); }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        dragged = false;
        dragMode = DragMode::NoDrag;
        if (!path) {
            // Pick a shape to edit.
            auto hit = ctx.canvas->HitTest(e.doc, 4.0);
            if (hit && hit->element && hit->element->Type != VectorElementType::Text && hit->element->Type != VectorElementType::Image)
                ctx.selection->Set(hit->element);
            Load(ctx);
            return;
        }
        const double tol = ctx.canvas->PixelsToDoc(6.0);
        const Point2Dd local = path->GlobalToLocal(e.doc);
        lastLocal = local;
        // Handles of the selected nodes first.
        if (selectedNodes.size() == 1) {
            const auto [si, ni] = selectedNodes.front();
            const BezierNode& n = bezier.subpaths[si].nodes[ni];
            if (n.handleOutActive && std::hypot(n.handleOut.x - local.x, n.handleOut.y - local.y) <= tol) { dragMode = DragMode::HandleOut; Begin(ctx, Tr("Move Handle")); return; }
            if (n.handleInActive && std::hypot(n.handleIn.x - local.x, n.handleIn.y - local.y) <= tol) { dragMode = DragMode::HandleIn; Begin(ctx, Tr("Move Handle")); return; }
        }
        if (auto node = bezier.HitTestNode(local, tol)) {
            if (e.shift) {
                auto it = std::find(selectedNodes.begin(), selectedNodes.end(), *node);
                if (it == selectedNodes.end()) selectedNodes.push_back(*node); else selectedNodes.erase(it);
            } else if (std::find(selectedNodes.begin(), selectedNodes.end(), *node) == selectedNodes.end()) {
                selectedNodes = {*node};
            }
            dragMode = DragMode::Nodes;
            Begin(ctx, Tr("Move Node"));
            ctx.canvas->Refresh();
            return;
        }
        if (auto seg = bezier.HitTestOutline(local, tol)) {
            selectedSegment = {seg->subpath, seg->segment};
            segmentT = seg->t;
            selectedNodes.clear();
            dragMode = DragMode::Segment;
            Begin(ctx, Tr("Drag Line"));
            ctx.canvas->Refresh();
            return;
        }
        // Elsewhere: another shape, or nothing.
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (hit && hit->element && hit->element != path) { ctx.selection->Set(hit->element); Load(ctx); }
        else { selectedNodes.clear(); selectedSegment = {-1, -1}; ctx.canvas->Refresh(); }
    }

    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!path || dragMode == DragMode::NoDrag) return;
        dragged = true;
        const Point2Dd local = path->GlobalToLocal(e.snapped);
        const Point2Dd delta(local.x - lastLocal.x, local.y - lastLocal.y);
        switch (dragMode) {
            case DragMode::Nodes:
                for (const auto& [si, ni] : selectedNodes) {
                    BezierNode& n = bezier.subpaths[si].nodes[ni];
                    bezier.subpaths[si].MoveAnchor(ni, Point2Dd(n.anchor.x + delta.x, n.anchor.y + delta.y));
                }
                break;
            case DragMode::HandleIn:
            case DragMode::HandleOut: {
                const auto [si, ni] = selectedNodes.front();
                bezier.subpaths[si].MoveHandle(ni, dragMode == DragMode::HandleOut, local);
                break;
            }
            case DragMode::Segment:
                if (selectedSegment.first >= 0)
                    bezier.subpaths[selectedSegment.first].DragSegment(selectedSegment.second, segmentT, delta);
                break;
            default: break;
        }
        lastLocal = local;
        Store();
        ctx.canvas->Refresh();
    }

    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!path || dragMode == DragMode::NoDrag) return;
        dragMode = DragMode::NoDrag;
        if (dragged) End(ctx); else ctx.history->CancelEdit();
    }

    void OnDoubleClick(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!path) return;
        const double tol = ctx.canvas->PixelsToDoc(6.0);
        const Point2Dd local = path->GlobalToLocal(e.doc);
        if (bezier.HitTestNode(local, tol)) return;
        if (auto seg = bezier.HitTestOutline(local, tol)) {
            Begin(ctx, Tr("Add Node"));
            const int idx = bezier.subpaths[seg->subpath].InsertNodeAt(seg->segment, seg->t);
            selectedNodes = {{seg->subpath, idx}};
            Store();
            End(ctx);
        }
    }

    bool OnKey(ArtToolContext& ctx, const UCEvent& k) override {
        if (!path) return false;
        if ((k.virtualKey == UCKeys::Delete || k.virtualKey == UCKeys::Backspace) && !selectedNodes.empty()) {
            DeleteSelectedNodes(ctx);
            return true;
        }
        if (k.virtualKey == UCKeys::Escape) { selectedNodes.clear(); ctx.canvas->Refresh(); return true; }
        return false;
    }

    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!path) return;
        const Color nodeFill(255, 255, 255, 255), nodeSel(30, 100, 220, 255), handleCol(120, 120, 130, 255);
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern());
        for (size_t si = 0; si < bezier.subpaths.size(); ++si) {
            const auto& sp = bezier.subpaths[si];
            // Handles of the selected nodes.
            for (const auto& [ssi, ni] : selectedNodes) {
                if (static_cast<size_t>(ssi) != si || ni < 0 || ni >= static_cast<int>(sp.nodes.size())) continue;
                const BezierNode& n = sp.nodes[ni];
                const Point2Dd a = v.DocToView(path->LocalToGlobal(n.anchor));
                ctx->SetStrokePaint(handleCol);
                if (n.handleInActive) {
                    const Point2Dd h = v.DocToView(path->LocalToGlobal(n.handleIn));
                    ctx->DrawLine(a, h);
                    ctx->SetFillPaint(nodeFill); ctx->FillCircle(h, 3.5); ctx->DrawCircle(h, 3.5);
                }
                if (n.handleOutActive) {
                    const Point2Dd h = v.DocToView(path->LocalToGlobal(n.handleOut));
                    ctx->DrawLine(a, h);
                    ctx->SetFillPaint(nodeFill); ctx->FillCircle(h, 3.5); ctx->DrawCircle(h, 3.5);
                }
            }
            for (size_t ni = 0; ni < sp.nodes.size(); ++ni) {
                const bool sel = std::find(selectedNodes.begin(), selectedNodes.end(),
                                           std::make_pair(static_cast<int>(si), static_cast<int>(ni))) != selectedNodes.end();
                const Point2Dd a = v.DocToView(path->LocalToGlobal(sp.nodes[ni].anchor));
                DrawViewSquare(ctx, a, sel ? 8.0 : 6.0, sel ? nodeSel : nodeFill, nodeSel);
            }
        }
    }

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        // The selected nodes in the first group, the whole path in the second.
        AddButtonRow(panel, "ac-se-type", {
            {Tr("Corner"), [this, &ctx]() { SetType(ctx, BezierNodeType::Corner); }},
            {Tr("Smooth"), [this, &ctx]() { SetType(ctx, BezierNodeType::Smooth); }},
            {Tr("Symmetric"), [this, &ctx]() { SetType(ctx, BezierNodeType::Symmetric); }},
        });
        AddButtonRow(panel, "ac-se-ops", {
            {Tr("Delete node"), [this, &ctx]() { DeleteSelectedNodes(ctx); }},
            {Tr("Line / curve"), [this, &ctx]() { ToggleSegmentCurve(ctx); }},   // the UI font has no "⇄"
        });
        auto whole = AddSection(panel, "ac-se-pathbox", Tr("Path"));
        AddButtonRow(*whole, "ac-se-path", {
            {Tr("Close / open"), [this, &ctx]() { ToggleClosed(ctx); }},
        });
        AddButtonRow(*whole, "ac-se-path2", {
            {Tr("Reverse"), [this, &ctx]() { if (!path) return; Begin(ctx, Tr("Reverse")); for (auto& s : bezier.subpaths) s.Reverse(); Store(); End(ctx); }},
        });
    }

private:
    enum class DragMode { NoDrag, Nodes, HandleIn, HandleOut, Segment };

    // The selected element as an editable path (a shape is converted once
    // the user edits it).
    void Load(ArtToolContext& ctx) {
        path = nullptr;
        bezier = UltraCanvasBezierPath();
        selectedNodes.clear();
        selectedSegment = {-1, -1};
        if (!ctx.selection || ctx.selection->Count() != 1) { if (ctx.canvas) ctx.canvas->Refresh(); return; }
        ElementPtr e = ctx.selection->First();
        if (!e) return;
        if (e->Type != VectorElementType::Path) {
            if (!OutlineOf(*e)) { if (ctx.canvas) ctx.canvas->Refresh(); return; }
            const std::string id = e->Id;
            ctx.history->Record(Tr("Convert to Editable Shape"), [&]() { ConvertToPath(e); });
            auto doc = ctx.getDocument ? ctx.getDocument() : nullptr;
            e = doc ? doc->FindElementById(id) : nullptr;
            if (e) ctx.selection->Set(e);   // re-enters through OnSelectionChanged
            return;
        }
        path = std::dynamic_pointer_cast<VectorPath>(e);
        if (path) bezier = UltraCanvasBezierPath::FromPathData(path->Path);
        if (ctx.canvas) ctx.canvas->Refresh();
    }

    void Begin(ArtToolContext& ctx, const std::string& label) { ctx.history->BeginEdit(label); editing = true; }

    void Store() {
        if (!path) return;
        path->Path = bezier.ToPathData();
        path->Path.InvalidateCache();
    }

    void End(ArtToolContext& ctx) {
        if (!editing) return;
        editing = false;
        const std::string id = path ? path->Id : "";
        auto keepNodes = selectedNodes;
        ctx.history->EndEdit();
        // The snapshot replaced the element: find it again, keep the nodes.
        auto doc = ctx.getDocument ? ctx.getDocument() : nullptr;
        if (doc && !id.empty()) {
            if (auto fresh = doc->FindElementById(id)) {
                if (!ctx.selection->Contains(fresh)) ctx.selection->Set(fresh);
                path = std::dynamic_pointer_cast<VectorPath>(fresh);
                if (path) bezier = UltraCanvasBezierPath::FromPathData(path->Path);
                selectedNodes = keepNodes;
            }
        }
        ctx.canvas->Refresh();
    }

    void SetType(ArtToolContext& ctx, BezierNodeType type) {
        if (!path || selectedNodes.empty()) return;
        Begin(ctx, Tr("Node Type"));
        for (const auto& [si, ni] : selectedNodes) bezier.subpaths[si].SetNodeType(ni, type);
        Store();
        End(ctx);
    }

    void DeleteSelectedNodes(ArtToolContext& ctx) {
        if (!path || selectedNodes.empty()) return;
        Begin(ctx, Tr("Delete Node"));
        auto nodes = selectedNodes;
        std::sort(nodes.begin(), nodes.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
        for (const auto& [si, ni] : nodes) bezier.subpaths[si].RemoveNode(ni);
        for (auto it = bezier.subpaths.begin(); it != bezier.subpaths.end();)
            if (it->nodes.size() < 2) it = bezier.subpaths.erase(it); else ++it;
        selectedNodes.clear();
        Store();
        End(ctx);
    }

    void ToggleSegmentCurve(ArtToolContext& ctx) {
        if (!path || selectedSegment.first < 0) return;
        auto& sp = bezier.subpaths[selectedSegment.first];
        const int seg = selectedSegment.second;
        if (seg < 0 || seg >= sp.SegmentCount()) return;
        Begin(ctx, Tr("Line / Curve"));
        BezierNode& a = sp.nodes[seg];
        BezierNode& b = sp.nodes[(seg + 1) % sp.nodes.size()];
        if (sp.SegmentIsLine(seg)) {
            a.handleOut = Point2Dd(a.anchor.x + (b.anchor.x - a.anchor.x) / 3, a.anchor.y + (b.anchor.y - a.anchor.y) / 3);
            b.handleIn = Point2Dd(b.anchor.x - (b.anchor.x - a.anchor.x) / 3, b.anchor.y - (b.anchor.y - a.anchor.y) / 3);
            a.handleOutActive = b.handleInActive = true;
        } else {
            a.handleOutActive = b.handleInActive = false;
        }
        Store();
        End(ctx);
    }

    void ToggleClosed(ArtToolContext& ctx) {
        if (!path || bezier.subpaths.empty()) return;
        Begin(ctx, Tr("Close / Open Path"));
        for (auto& s : bezier.subpaths) s.closed = !s.closed;
        Store();
        End(ctx);
    }

    std::shared_ptr<VectorPath> path;
    UltraCanvasBezierPath bezier;
    std::vector<std::pair<int, int>> selectedNodes;
    std::pair<int, int> selectedSegment{-1, -1};
    double segmentT = 0.5;
    DragMode dragMode = DragMode::NoDrag;
    bool dragged = false, editing = false;
    Point2Dd lastLocal;
};

// ===========================================================================
// PEN
// ===========================================================================

class PenTool : public ArtTool {
public:
    PenTool() : ArtTool(ArtToolId::Pen, Tr("Pen"), "pen.svg", 'P',
                        Tr("Click for corners, drag for curves; click the first node to close, Enter or double-click to finish")) {}

    void Deactivate(ArtToolContext& ctx) override { Finish(ctx, false); }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        const double tol = ctx.canvas->PixelsToDoc(6.0);
        if (!drawing.nodes.empty() && std::hypot(e.doc.x - drawing.nodes.front().anchor.x, e.doc.y - drawing.nodes.front().anchor.y) <= tol && drawing.nodes.size() > 1) {
            drawing.closed = true;
            Finish(ctx, true);
            return;
        }
        BezierNode n;
        n.anchor = n.handleIn = n.handleOut = e.snapped;
        drawing.nodes.push_back(n);
        dragging = true;
        ctx.canvas->Refresh();
    }

    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!dragging || drawing.nodes.empty()) return;
        BezierNode& n = drawing.nodes.back();
        n.type = BezierNodeType::Symmetric;
        n.handleOut = e.snapped;
        n.handleOutActive = true;
        n.handleIn = Point2Dd(2 * n.anchor.x - e.snapped.x, 2 * n.anchor.y - e.snapped.y);
        n.handleInActive = drawing.nodes.size() > 1;
        ctx.canvas->Refresh();
    }

    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override { dragging = false; ctx.canvas->Refresh(); }
    void OnHover(ArtToolContext& ctx, const VectorPointerEvent& e) override { hover = e.snapped; if (!drawing.nodes.empty()) ctx.canvas->Refresh(); }
    void OnDoubleClick(ArtToolContext& ctx, const VectorPointerEvent&) override { Finish(ctx, true); }

    bool OnKey(ArtToolContext& ctx, const UCEvent& k) override {
        if (k.virtualKey == UCKeys::Escape) { Finish(ctx, false); return true; }
        if (k.virtualKey == UCKeys::Enter || k.virtualKey == UCKeys::Return) { Finish(ctx, true); return true; }
        if (k.virtualKey == UCKeys::Backspace && !drawing.nodes.empty()) { drawing.nodes.pop_back(); ctx.canvas->Refresh(); return true; }
        return false;
    }

    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (drawing.nodes.empty()) return;
        UltraCanvasBezierSubpath preview = drawing;
        if (!dragging) {
            BezierNode n; n.anchor = n.handleIn = n.handleOut = hover;
            preview.nodes.push_back(n);
        }
        ctx->PushState();
        ctx->Translate(v.originX, v.originY);
        ctx->Scale(v.zoom, v.zoom);
        ctx->ClearPath();
        preview.BuildPath(ctx);
        ctx->SetStrokePaint(Color(30, 100, 220, 220));
        ctx->SetStrokeWidth(1.5 / v.zoom);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
        ctx->PopState();
        for (const auto& n : drawing.nodes) {
            const Point2Dd a = v.DocToView(n.anchor);
            DrawViewSquare(ctx, a, 6.0, Colors::White, Color(30, 100, 220, 255));
            if (n.handleOutActive) { ctx->SetStrokePaint(Color(120, 120, 130, 255)); ctx->DrawLine(a, v.DocToView(n.handleOut)); ctx->DrawLine(a, v.DocToView(n.handleIn)); }
        }
    }

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddIconToggles(panel, "ac-pen-paint", "", {
            { OptionIcon(ctx, "fill"), Tr("Fill with the fill colour"), o.shapeFill, [&o](bool v) { o.shapeFill = v; } },
            { OptionIcon(ctx, "line"), Tr("Line with the line colour"), o.shapeStroke, [&o](bool v) { o.shapeStroke = v; } },
        });
        AddLineWidthRow(panel, "ac-pen-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
    }

private:
    void Finish(ArtToolContext& ctx, bool keep) {
        dragging = false;
        if (keep && drawing.nodes.size() >= 2) {
            UltraCanvasBezierPath bp;
            bp.subpaths.push_back(drawing);
            auto p = std::make_shared<VectorPath>();
            p->Path = bp.ToPathData();
            ApplyNewShapeStyle(*p, ctx);
            if (!drawing.closed) p->Style.Fill.reset();
            AddNewElement(ctx, Tr("Pen"), p);
        }
        drawing = UltraCanvasBezierSubpath();
        if (ctx.canvas) ctx.canvas->Refresh();
    }

    UltraCanvasBezierSubpath drawing;
    bool dragging = false;
    Point2Dd hover;
};

// ===========================================================================
// FREEHAND
// ===========================================================================

class FreehandTool : public ArtTool {
public:
    FreehandTool() : ArtTool(ArtToolId::Freehand, Tr("Freehand"), "freehand.svg", 'N', Tr("Draw a line by hand; it is smoothed on release")) {}

    void OnPress(ArtToolContext&, const VectorPointerEvent& e) override { points.clear(); points.push_back(e.doc); }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override { points.push_back(e.doc); ctx.canvas->Refresh(); }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (points.size() < 2) { points.clear(); return; }
        const double tol = ctx.canvas->PixelsToDoc(std::max(0.1f, ctx.options->freehandSmoothing));
        const bool close = std::hypot(e.doc.x - points.front().x, e.doc.y - points.front().y) <= ctx.canvas->PixelsToDoc(8.0) && points.size() > 5;
        auto bp = UltraCanvasBezierPath::FromPolyline(points, close, tol);
        points.clear();
        if (bp.Empty()) { ctx.canvas->Refresh(); return; }
        auto p = std::make_shared<VectorPath>();
        p->Path = bp.ToPathData();
        ApplyNewShapeStyle(*p, ctx);
        if (!close) p->Style.Fill.reset();
        AddNewElement(ctx, Tr("Freehand"), p);
    }
    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (points.size() < 2) return;
        ctx->SetStrokePaint(Color(40, 40, 40, 200));
        ctx->SetStrokeWidth(1.5);
        ctx->SetLineDash(UCDashPattern());
        ctx->DrawLinePath(ToView(v, points), false);
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddSliderRow(panel, "ac-fh-smooth", Tr("Smoothing"), 0, 12, o.freehandSmoothing, 0.5f, false, [&o](float v) { o.freehandSmoothing = v; });
        AddLineWidthRow(panel, "ac-fh-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
        AddIconToggles(panel, "ac-fh-paint", "", {
            { OptionIcon(ctx, "fill"), Tr("Fill a closed stroke"), o.shapeFill, [&o](bool v) { o.shapeFill = v; } },
        });
    }
private:
    std::vector<Point2Dd> points;
};

// ===========================================================================
// LINE, RECTANGLE, ELLIPSE, QUICK SHAPE
// ===========================================================================

// The unit lengths are typed in (the page's, or icon pixels): document
// points per unit and its symbol.
static void PageUnit(ArtToolContext& ctx, double& perUnit, std::string& symbol) {
    perUnit = 1.0;
    symbol = "pt";
    if (ctx.lengthUnit) ctx.lengthUnit(perUnit, symbol);
    if (perUnit <= 0) perUnit = 1.0;
}

// A length as the page's unit shows it.
static std::string FormatLength(ArtToolContext& ctx, double points) {
    double perUnit = 1.0;
    std::string symbol;
    PageUnit(ctx, perUnit, symbol);
    return UltraLocalisation::FormatNumber(points / perUnit, perUnit >= 20 ? 2 : 1) + " " + symbol;
}

// A shape's outline drawn over the canvas (the preview while dragging).
static void StrokePath(IRenderContext* ctx, const VectorViewTransform& v, const PathData& path) {
    using VectorConverter::PathOps::FlatSeg;
    ctx->ClearPath();
    for (const auto& s : VectorConverter::PathOps::NormalizePath(path)) {
        if (s.kind == FlatSeg::Move) { const Point2Dd p = v.DocToView(s.p[0]); ctx->MoveTo(p.x, p.y); }
        else if (s.kind == FlatSeg::Line) { const Point2Dd p = v.DocToView(s.p[0]); ctx->LineTo(p.x, p.y); }
        else {
            const Point2Dd a = v.DocToView(s.p[0]), b = v.DocToView(s.p[1]), c = v.DocToView(s.p[2]);
            ctx->BezierCurveTo(a.x, a.y, b.x, b.y, c.x, c.y);
        }
        if (s.closeAfter) ctx->ClosePath();
    }
    ctx->StrokePathPreserve();
    ctx->ClearPath();
}

class DragShapeTool : public ArtTool {
public:
    using ArtTool::ArtTool;
    void OnPress(ArtToolContext&, const VectorPointerEvent& e) override { start = e.snapped; current = start; dragging = true; }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override { current = e.snapped; shift = e.shift; ctrl = e.ctrl; ctx.canvas->Refresh(); }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        dragging = false;
        current = e.snapped; shift = e.shift; ctrl = e.ctrl;
        if (std::hypot(current.x - start.x, current.y - start.y) < ctx.canvas->PixelsToDoc(3.0)) { ctx.canvas->Refresh(); return; }
        Create(ctx);
        ctx.canvas->Refresh();
    }
    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!dragging) return;
        ctx->SetStrokePaint(Color(30, 100, 220, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        Preview(tctx, ctx, v);
        ctx->SetLineDash(UCDashPattern());
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddIconToggles(panel, "ac-shape-paint", "", {
            { OptionIcon(ctx, "fill"), Tr("Fill with the fill colour"), o.shapeFill, [&o](bool v) { o.shapeFill = v; } },
            { OptionIcon(ctx, "line"), Tr("Line with the line colour"), o.shapeStroke, [&o](bool v) { o.shapeStroke = v; } },
        });
        AddLineWidthRow(panel, "ac-shape-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
        ExtraOptions(ctx, panel);
    }
protected:
    virtual void Create(ArtToolContext& ctx) = 0;
    virtual void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) = 0;
    virtual void ExtraOptions(ArtToolContext&, UltraCanvasContainer&) {}
    Rect2Dd Box() const { return DragRect(start, current, shift, ctrl); }
    Point2Dd start, current;
    bool dragging = false, shift = false, ctrl = false;
};

class LineTool : public DragShapeTool {
public:
    LineTool() : DragShapeTool(ArtToolId::Line, Tr("Straight Line"), "line.svg", 'L', Tr("Drag a straight line; shift constrains to 45°")) {}
protected:
    Point2Dd EndPoint() const {
        if (!shift) return current;
        const double dx = current.x - start.x, dy = current.y - start.y;
        const double len = std::hypot(dx, dy);
        const double a = std::round(std::atan2(dy, dx) / (M_PI / 4)) * (M_PI / 4);
        return Point2Dd(start.x + len * std::cos(a), start.y + len * std::sin(a));
    }
    void Create(ArtToolContext& ctx) override {
        auto l = std::make_shared<VectorLine>();
        l->Start = start; l->End = EndPoint();
        ApplyNewShapeStyle(*l, ctx);
        l->Style.Fill.reset();
        if (!l->Style.Stroke.has_value()) { StrokeData st; st.Fill = ctx.lineColor ? ctx.lineColor() : Colors::Black; st.Width = std::max(0.5f, ctx.options->strokeWidth); l->Style.Stroke = st; }
        AddNewElement(ctx, Tr("Line"), l);
    }
    void Preview(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        ctx->DrawLine(v.DocToView(start), v.DocToView(EndPoint()));
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddLineWidthRow(panel, "ac-line-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
    }
};

// Rectangle and Quick Shape round corners, as Xara's curved corners: the
// Rounded corners section's switch and radius apply to the shapes drawn next and
// to the selected rectangles, polygons and stars at once, and each of those
// shows two round grips on the sides of its first corner, where the
// rounding starts. Dragging a grip along its side rounds every corner of
// that shape. A polygon or a star rounded becomes a path of straight sides
// and circular fillets (ArtCreatorCorners.h), which reads back as its
// corners and radius, so it stays roundable after a save.
class CornerShapeTool : public DragShapeTool {
public:
    using DragShapeTool::DragShapeTool;

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (auto grip = GripAt(ctx, e.view)) {
            radiusDrag = *grip;
            pressAlong = Along(*grip, e.doc);
            radiusMoved = false;
            return;
        }
        DragShapeTool::OnPress(ctx, e);
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (radiusDrag) { DragRadius(ctx, e.doc); return; }
        DragShapeTool::OnDrag(ctx, e);
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (radiusDrag) {
            DragRadius(ctx, e.doc);
            const double radius = dragRadius;
            const bool moved = radiusMoved;
            radiusDrag.reset();
            radiusMoved = false;
            if (moved) {
                ctx.history->EndEdit();
                // What was dragged is what the next shape gets.
                ArtToolOptions& o = *ctx.options;
                o.roundCorners = radius > 0;
                if (radius > 0) o.cornerRadius = static_cast<float>(radius);
                if (ctx.refreshOptions) ctx.refreshOptions();
            }
            ctx.canvas->Refresh();
            return;
        }
        DragShapeTool::OnRelease(ctx, e);
    }
    void OnHover(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        const bool onGrip = GripAt(ctx, e.view).has_value();
        ctx.canvas->SetToolCursor(onGrip ? UCMouseCursor::Hand : Cursor());
        if (onGrip != overGrip && ctx.setStatus)
            ctx.setStatus(onGrip ? Tr("Drag along the side to round the corners") : hint);
        overGrip = onGrip;
    }
    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        DragShapeTool::DrawOverlay(tctx, ctx, v);
        if (dragging) return;
        ctx->SetLineDash(UCDashPattern());
        ctx->SetStrokeWidth(1.0);
        for (const Grip& g : Grips(tctx)) {
            const Point2Dd p = v.DocToView(g.shown);
            ctx->SetFillPaint(Color(30, 100, 220, 255));
            ctx->SetStrokePaint(Colors::White);
            ctx->FillCircle(p, kGripRadius);
            ctx->DrawCircle(p, kGripRadius);
        }
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.canvas) ctx.canvas->Refresh();
        if (radiusDrag || applyingOptions || !ctx.selection || ctx.selection->Count() != 1) return;
        // One rectangle, polygon or star selected: the section shows its
        // corners, as the Line card shows a selected line's.
        auto shape = ArtCorners::CornerShapeOf(*ctx.selection->First());
        if (!shape) return;
        ArtToolOptions& o = *ctx.options;
        const bool round = shape->radius > 1e-6;
        const bool changed = round != o.roundCorners || (round && std::fabs(o.cornerRadius - shape->radius) > 1e-3);
        if (!changed) return;
        o.roundCorners = round;
        if (round) o.cornerRadius = static_cast<float>(shape->radius);
        if (ctx.refreshOptions) ctx.refreshOptions();
    }

protected:
    // The radius a new shape gets.
    static double NewRadius(const ArtToolOptions& o) { return o.roundCorners ? std::max(0.0f, o.cornerRadius) : 0.0; }

    // The Rounded corners section: the switch (an icon button that stays pressed
    // while corners are rounded) and the radius in the page's unit.
    void CornerOptions(ArtToolContext& ctx, UltraCanvasContainer& panel) {
        ArtToolOptions& o = *ctx.options;
        auto section = AddSection(panel, "ac-corners", Tr("Rounded corners"));
        // In the option bar the switch stands beside a cell of the caption
        // and the field; in a card the three are one row.
        auto* bar = dynamic_cast<ArtOptionBar*>(section.get());
        auto row = std::make_shared<UltraCanvasContainer>("ac-corners-row", 0, 0, 0, bar ? ArtOptionBar::kRowHeight : 28);
        row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        if (!bar) {
            row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            section->AddChild(row);
        }

        auto toggle = std::make_shared<UltraCanvasButton>("ac-corners-round", 0, 0, 28, 28, "");
        if (ctx.iconPath) toggle->SetIcon(ctx.iconPath("round-corners.svg"));
        toggle->SetIconSize(20, 20);
        toggle->SetCanToggled(true);
        toggle->SetPressed(o.roundCorners);
        toggle->SetTooltip(Tr("Round the corners of rectangles, polygons and stars"));
        ButtonStyle st = toggle->GetStyle();
        st.cornerRadius = 6.0f;
        st.pressedColor = ArtLook(Colors::ListRowSelected);
        toggle->SetStyle(st);
        const UltraCanvasTheme& look = UltraCanvasTheme::Current();
        toggle->SetUseIconAsMask(look.dark);
        if (look.dark) toggle->SetIconMaskColor(look.roles.ink);
        toggle->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        if (bar) bar->AddTall(toggle);
        else row->AddChild(toggle);

        // Sizeless: as wide as its text in any language.
        auto caption = CreateLabel("ac-corners-label", Tr("Corner radius"));
        caption->SetFontSize(11);
        caption->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(caption);

        double perUnit = 1.0;
        std::string symbol = "pt";
        if (ctx.lengthUnit) ctx.lengthUnit(perUnit, symbol);
        if (perUnit <= 0) perUnit = 1.0;
        auto field = CreateSpinner("ac-corners-radius", 0, 0, 90, bar ? ArtOptionBar::kRowHeight : 24);
        field->SetDecimals(perUnit >= 20 ? 2 : 1);
        field->SetSnapToStep(false);
        field->SetRange(0, 100000 / perUnit);
        field->SetStep(perUnit >= 20 ? 0.1 : 1.0);
        field->SetValue(o.cornerRadius / perUnit);
        field->SetSuffix(" " + symbol);
        field->SetLayout(SpinnerLayout::UpDownRight);
        field->SetButtonThickness(14.0f);
        field->SetFontSize(11.0f);
        field->SetTooltip(Tr("How round the corners are: the radius of each rounded corner"));
        field->SetDisabled(!o.roundCorners);
        if (bar) field->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        else field->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        row->AddChild(field);
        if (bar) bar->AddCell(row);

        auto* fieldPtr = field.get();
        toggle->onToggle = [this, &ctx, &o, fieldPtr](bool on) {
            o.roundCorners = on;
            fieldPtr->SetDisabled(!on);
            ApplyToSelection(ctx, NewRadius(o), false);
        };
        // A held arrow's steps are one undo step, as the transform bar's.
        field->onValueChanging = [this](double) { fieldStepping = true; };
        field->onValueChanged = [this, &ctx, &o, perUnit](double v) {
            const bool step = fieldStepping;
            fieldStepping = false;
            o.cornerRadius = static_cast<float>(std::max(0.0, v * perUnit));
            if (!o.roundCorners) return;
            const bool applied = ApplyToSelection(ctx, NewRadius(o), step && fieldRunOpen);
            if (step && applied) fieldRunOpen = true;
        };
        field->onStepsFinished = [this](double) { fieldRunOpen = false; };
    }

private:
    static constexpr double kGripRadius = 4.0;     // view pixels
    static constexpr double kGripOffset = 10.0;    // view pixels from a sharp corner
    static constexpr size_t kMostGrips = 64;       // selected shapes that show grips

    // A grip on one side of a shape's first corner, in document space.
    struct Grip {
        std::string id;              // the element's
        ArtCorners::CornerShape shape;
        Point2Dd corner;             // the sharp corner
        Point2Dd along;              // unit direction of the side, away from the corner
        Point2Dd shown;              // where the grip is drawn
        double reach = 0;            // how far the rounding reaches along the side now
        double docPerLocal = 1;      // document units per element unit along the side
        double halfTan = 1;          // tan(half the corner's angle), local
        double most = 0;             // the largest useful radius
    };

    std::vector<Grip> Grips(ArtToolContext& ctx) const {
        std::vector<Grip> grips;
        if (!ctx.selection || !ctx.canvas) return grips;
        for (const auto& e : ctx.selection->Elements()) {
            if (!e || grips.size() >= 2 * kMostGrips) break;
            auto shape = ArtCorners::CornerShapeOf(*e);
            if (!shape || shape->corners.size() < 3) continue;
            const auto& c = shape->corners;
            const size_t n = c.size();
            const double angle = ArtCorners::Detail::CornerAngle(c[n - 1], c[0], c[1]);
            if (angle > ArtCorners::kPi - 1e-6 || angle < 1e-6) continue;
            const double t = ArtCorners::TangentLength(c, 0, shape->radius);
            const Point2Dd cornerDoc = e->LocalToGlobal(c[0]);
            for (const Point2Dd& other : { c[n - 1], c[1] }) {
                const Point2Dd otherDoc = e->LocalToGlobal(other);
                const double sideDoc = std::hypot(otherDoc.x - cornerDoc.x, otherDoc.y - cornerDoc.y);
                const double sideLocal = std::hypot(other.x - c[0].x, other.y - c[0].y);
                if (sideDoc < 1e-9 || sideLocal < 1e-9) continue;
                Grip g;
                g.id = e->Id;
                g.shape = *shape;
                g.corner = cornerDoc;
                g.along = Point2Dd((otherDoc.x - cornerDoc.x) / sideDoc, (otherDoc.y - cornerDoc.y) / sideDoc);
                g.docPerLocal = sideDoc / sideLocal;
                g.halfTan = std::tan(angle / 2.0);
                g.most = ArtCorners::MaxCornerRadius(c);
                g.reach = t * g.docPerLocal;
                // A sharp corner's grip sits a little way along its side,
                // clear of the corner and of the selection's handle there.
                const double shown = std::max(g.reach, std::min(ctx.canvas->PixelsToDoc(kGripOffset), sideDoc / 2));
                g.shown = Point2Dd(cornerDoc.x + g.along.x * shown, cornerDoc.y + g.along.y * shown);
                grips.push_back(std::move(g));
            }
        }
        return grips;
    }

    std::optional<Grip> GripAt(ArtToolContext& ctx, const Point2Di& view) const {
        if (!ctx.canvas) return std::nullopt;
        const double reach = kGripRadius + 3.0;
        for (const Grip& g : Grips(ctx)) {
            const Point2Dd p = ctx.canvas->DocToView(g.shown);
            if (std::hypot(p.x - view.x, p.y - view.y) <= reach) return g;
        }
        return std::nullopt;
    }

    // How far a document point lies along a grip's side from its corner.
    static double Along(const Grip& g, const Point2Dd& doc) {
        return (doc.x - g.corner.x) * g.along.x + (doc.y - g.corner.y) * g.along.y;
    }

    void DragRadius(ArtToolContext& ctx, const Point2Dd& doc) {
        if (!radiusDrag) return;
        const Grip& g = *radiusDrag;
        // The rounding follows the pointer along the side from where the
        // grip was taken.
        const double reachDoc = std::max(0.0, g.reach + Along(g, doc) - pressAlong);
        double radius = reachDoc / g.docPerLocal * g.halfTan;
        radius = std::clamp(radius, 0.0, g.most);
        if (!radiusMoved && std::fabs(Along(g, doc) - pressAlong) < ctx.canvas->PixelsToDoc(1.0)) return;
        auto doc_ = ctx.getDocument ? ctx.getDocument() : nullptr;
        ElementPtr e = doc_ ? doc_->FindElementById(g.id) : nullptr;
        if (!e) return;
        if (!radiusMoved) { ctx.history->BeginEdit(Tr("Round Corners")); radiusMoved = true; }
        dragRadius = radius;
        ElementPtr now = ApplyRadius(e, g.shape, radius);
        if (now != e && ctx.selection) {
            // A polygon became a path: select the path in its place.
            std::vector<ElementPtr> list = ctx.selection->Elements();
            std::replace(list.begin(), list.end(), e, now);
            ctx.selection->Set(list);
        }
        if (ctx.setStatus) ctx.setStatus(TrF("Corner radius {0}", FormatLength(ctx, radius)));
        ctx.canvas->Refresh();
    }

    // Rounds every corner of `element` to `radius`; returns the element now
    // in the document (a polygon rounded is replaced by a path).
    static ElementPtr ApplyRadius(const ElementPtr& element, const ArtCorners::CornerShape& shape, double radius) {
        if (auto r = std::dynamic_pointer_cast<VectorRect>(element)) {
            const float most = static_cast<float>(std::min(r->Bounds.width, r->Bounds.height) / 2);
            r->RadiusX = r->RadiusY = std::clamp(static_cast<float>(radius), 0.0f, std::max(0.0f, most));
            return element;
        }
        if (auto p = std::dynamic_pointer_cast<VectorPath>(element)) {
            p->Path = ArtCorners::RoundedPolygonPath(shape.corners, radius);
            p->Path.InvalidateCache();
            return element;
        }
        if (element->Type == VectorElementType::Polygon) {
            if (radius <= 0) return element;
            auto path = ConvertToPath(element);   // keeps its effects
            if (!path) return element;
            path->Path = ArtCorners::RoundedPolygonPath(shape.corners, radius);
            path->Path.InvalidateCache();
            return path;
        }
        return element;
    }

    // The selected rectangles, polygons and stars rounded to `radius` in one
    // undo step (merged into the last with `merge`); false when none is
    // selected.
    bool ApplyToSelection(ArtToolContext& ctx, double radius, bool merge) {
        if (!ctx.selection || !ctx.history) return false;
        std::vector<std::pair<ElementPtr, ArtCorners::CornerShape>> shapes;
        for (const auto& e : ctx.selection->Elements())
            if (e)
                if (auto s = ArtCorners::CornerShapeOf(*e)) shapes.emplace_back(e, *s);
        if (shapes.empty()) return false;
        const std::vector<std::string> ids = ctx.selection->Ids();
        applyingOptions = true;
        ctx.history->Record(Tr("Round Corners"), [&]() {
            for (auto& [e, s] : shapes) ApplyRadius(e, s, radius);
        }, merge);
        // A polygon turned into a path is a new object: select it again.
        if (auto doc = ctx.getDocument ? ctx.getDocument() : nullptr) {
            std::vector<ElementPtr> list;
            for (const auto& id : ids)
                if (auto e = doc->FindElementById(id)) list.push_back(e);
            ctx.selection->Set(list);
        }
        applyingOptions = false;
        if (ctx.canvas) ctx.canvas->Refresh();
        return true;
    }

    std::optional<Grip> radiusDrag;
    double pressAlong = 0;
    double dragRadius = 0;
    bool radiusMoved = false;
    bool overGrip = false;
    bool applyingOptions = false;
    bool fieldStepping = false, fieldRunOpen = false;
};

class RectangleTool : public CornerShapeTool {
public:
    RectangleTool() : CornerShapeTool(ArtToolId::Rectangle, Tr("Rectangle"), "rectangle.svg", 'R', Tr("Drag a rectangle; shift for a square, ctrl from the centre")) {}
protected:
    void Create(ArtToolContext& ctx) override {
        auto r = std::make_shared<VectorRect>();
        r->Bounds = Box();
        const double most = std::min(r->Bounds.width, r->Bounds.height) / 2;
        r->RadiusX = r->RadiusY = static_cast<float>(std::min(NewRadius(*ctx.options), most));
        ApplyNewShapeStyle(*r, ctx);
        AddNewElement(ctx, Tr("Rectangle"), r);
    }
    void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        const Rect2Dd r = v.DocToView(Box());
        const double radius = std::min(NewRadius(*tctx.options) * v.zoom, std::min(r.width, r.height) / 2);
        if (radius > 0) ctx->DrawRoundedRectangle(r, radius);
        else ctx->DrawRectangle(r);
    }
    void ExtraOptions(ArtToolContext& ctx, UltraCanvasContainer& panel) override {
        CornerOptions(ctx, panel);
    }
};

class EllipseTool : public DragShapeTool {
public:
    EllipseTool() : DragShapeTool(ArtToolId::Ellipse, Tr("Ellipse"), "ellipse.svg", 'E', Tr("Drag an ellipse; shift for a circle, ctrl from the centre")) {}
protected:
    void Create(ArtToolContext& ctx) override {
        const Rect2Dd b = Box();
        auto e = std::make_shared<VectorEllipse>();
        e->Center = {b.x + b.width / 2, b.y + b.height / 2};
        e->RadiusX = static_cast<float>(b.width / 2);
        e->RadiusY = static_cast<float>(b.height / 2);
        ApplyNewShapeStyle(*e, ctx);
        AddNewElement(ctx, Tr("Ellipse"), e);
    }
    void Preview(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        ctx->DrawEllipse(v.DocToView(Box()));
    }
};

class QuickShapeTool : public CornerShapeTool {
public:
    QuickShapeTool() : CornerShapeTool(ArtToolId::QuickShape, Tr("Quick Shape"), "quickshape.svg", 'Q', Tr("Drag from the centre outwards for a polygon or a star; shift stands it upright")) {}
protected:
    std::vector<Point2Dd> Points(const ArtToolOptions& o) const {
        std::vector<Point2Dd> pts;
        const double r = std::hypot(current.x - start.x, current.y - start.y);
        const int n = std::max(3, o.quickShapeSides);
        // Shift: a star's point, or an odd polygon's corner, straight up; an
        // even polygon (square, hexagon, octagon) sits on a flat side instead.
        const double upright = (!o.quickShapeStar && n % 2 == 0) ? -M_PI / 2 + M_PI / n : -M_PI / 2;
        const double a0 = shift ? upright : std::atan2(current.y - start.y, current.x - start.x);
        const int count = o.quickShapeStar ? 2 * n : n;
        for (int i = 0; i < count; ++i) {
            const double a = a0 + i * 2 * M_PI / count;
            const double rr = (o.quickShapeStar && (i % 2 == 1)) ? r * o.quickShapeInner : r;
            pts.emplace_back(start.x + rr * std::cos(a), start.y + rr * std::sin(a));
        }
        return pts;
    }
    void Create(ArtToolContext& ctx) override {
        const std::string label = ctx.options->quickShapeStar ? Tr("Star") : Tr("Polygon");
        const double radius = NewRadius(*ctx.options);
        if (radius > 0) {
            // Rounded: straight sides and a circular fillet at each corner.
            auto path = std::make_shared<VectorPath>();
            path->Path = ArtCorners::RoundedPolygonPath(Points(*ctx.options), radius);
            ApplyNewShapeStyle(*path, ctx);
            AddNewElement(ctx, label, path);
            return;
        }
        auto p = std::make_shared<VectorPolygon>();
        p->Points = Points(*ctx.options);
        ApplyNewShapeStyle(*p, ctx);
        AddNewElement(ctx, label, p);
    }
    void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        const double radius = NewRadius(*tctx.options);
        if (radius > 0) StrokePath(ctx, v, ArtCorners::RoundedPolygonPath(Points(*tctx.options), radius));
        else ctx->DrawLinePath(ToView(v, Points(*tctx.options)), true);
    }
    void ExtraOptions(ArtToolContext& ctx, UltraCanvasContainer& panel) override {
        ArtToolOptions& o = *ctx.options;
        // Polygon: a regular n-gon (8 corners is an octagon). Star: n points,
        // every other corner pulled in to the inner radius.
        AddIconSwitch(panel, "ac-qs-kind", Tr("Shape"), OptionIcons(ctx, {"polygon", "star"}), {Tr("Polygon"), Tr("Star")}, o.quickShapeStar ? 1 : 0,
                    [&o](int i) { o.quickShapeStar = i == 1; });
        AddSliderRow(panel, "ac-qs-sides", Tr("Corners"), 3, 24, static_cast<float>(o.quickShapeSides), 1, true, [&o](float v) { o.quickShapeSides = static_cast<int>(v); });
        AddSliderRow(panel, "ac-qs-inner", Tr("Depth"), 0.1f, 0.95f, o.quickShapeInner, 0.05f, false, [&o](float v) { o.quickShapeInner = v; });
        CornerOptions(ctx, panel);
    }
};

// ===========================================================================
// SPIRAL, WAVE, SPEECH BUBBLE
// ===========================================================================

// A spiral, a wave or a speech bubble is a path made from a few numbers
// (ArtCreatorShapes.h). The numbers are remembered against the path, so the
// tool's options reshape the selected ones as they change, and one selected
// shows its numbers in them. A tool may give each selected one a round grip
// (a wave's length, a bubble's tail tip) that reshapes it when dragged.
template <class Spec>
class PresetPathTool : public DragShapeTool {
public:
    using DragShapeTool::DragShapeTool;

    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.canvas) ctx.canvas->Refresh();
        if (applying || gripDrag || !ctx.selection || ctx.selection->Count() != 1) return;
        auto p = std::dynamic_pointer_cast<VectorPath>(ctx.selection->First());
        if (!p) return;
        auto spec = SpecOf(p->Path);
        if (spec && ReadOptions(*spec, *ctx.options) && ctx.refreshOptions) ctx.refreshOptions();
    }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (auto grip = GripAt(ctx, e.view)) {
            gripDrag = *grip;
            gripPressed = grip->spec;
            gripPress = grip->path->GlobalToLocal(e.doc);
            gripMoved = false;
            return;
        }
        DragShapeTool::OnPress(ctx, e);
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (gripDrag) { DragGrip(ctx, e); return; }
        DragShapeTool::OnDrag(ctx, e);
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (gripDrag) {
            DragGrip(ctx, e);
            const Spec spec = gripDrag->spec;
            const bool moved = gripMoved;
            gripDrag.reset();
            gripMoved = false;
            if (moved) {
                ctx.history->EndEdit();
                if (GripDone(spec, *ctx.options) && ctx.refreshOptions) ctx.refreshOptions();
            }
            ctx.canvas->Refresh();
            return;
        }
        DragShapeTool::OnRelease(ctx, e);
    }
    void OnHover(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        const auto grip = GripAt(ctx, e.view);
        const int onGrip = grip ? grip->index : -1;
        ctx.canvas->SetToolCursor(grip ? UCMouseCursor::Hand : Cursor());
        if (onGrip != overGrip && ctx.setStatus) ctx.setStatus(grip ? GripHint(onGrip) : hint);
        overGrip = onGrip;
    }
    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        DragShapeTool::DrawOverlay(tctx, ctx, v);
        if (dragging) return;
        ctx->SetStrokeWidth(1.0);
        for (const Grip& g : Grips(tctx)) {
            DrawGripGuide(ctx, v, g);
            ctx->SetLineDash(UCDashPattern());
            const Point2Dd b = v.DocToView(g.shown);
            const bool hollow = GripHollow(g.index);
            ctx->SetFillPaint(hollow ? Colors::White : Color(30, 100, 220, 255));
            ctx->SetStrokePaint(hollow ? Color(30, 100, 220, 255) : Colors::White);
            ctx->FillCircle(b, kGripRadius);
            ctx->DrawCircle(b, kGripRadius);
        }
    }

protected:
    virtual std::optional<Spec> SpecOf(const PathData& path) const = 0;
    virtual PathData Make(const Spec& spec) const = 0;
    // The options set from a selected one's numbers; true when any changed.
    virtual bool ReadOptions(const Spec& spec, ArtToolOptions& o) const = 0;
    // The undo step's name for a change.
    virtual std::string EditLabel() const = 0;

    struct Grip {
        std::shared_ptr<VectorPath> path;
        Spec spec;
        int index = 0;       // which of the shape's grips
        Point2Dd shown;      // document space
    };
    // Where a shape's grips are, in its own (local) space; none by default.
    virtual std::vector<Point2Dd> GripsOf(const Spec&) const { return {}; }
    // The shape with its grip `index` dragged from `pressLocal` to
    // `local`, from what it was when the grip was taken.
    virtual void MoveGrip(Spec&, const Spec& /*pressed*/, int /*index*/, const Point2Dd& /*pressLocal*/,
                          const Point2Dd& /*local*/, bool /*shift*/) const {}
    virtual std::string GripHint(int /*index*/) const { return hint; }
    // A grip drawn white with a blue ring (a secondary one) rather than solid.
    virtual bool GripHollow(int /*index*/) const { return false; }
    virtual std::string GripStatus(ArtToolContext&, const Spec&) const { return {}; }
    // The options after a grip drag; true when any changed.
    virtual bool GripDone(const Spec&, ArtToolOptions&) const { return false; }
    // What a grip draws besides itself (in view space).
    virtual void DrawGripGuide(IRenderContext*, const VectorViewTransform&, const Grip&) const {}

    // A new one, in the options' fill and line; an open one (`open`) is a
    // line in the line colour and width, unfilled.
    void AddNew(ArtToolContext& ctx, const std::string& label, const Spec& spec, bool open) {
        auto p = std::make_shared<VectorPath>();
        p->Path = Make(spec);
        ArtShapes::Remember(p->Path, spec);
        ApplyNewShapeStyle(*p, ctx);
        if (open) {
            p->Style.Fill.reset();
            if (!p->Style.Stroke.has_value()) {
                StrokeData st;
                st.Fill = ctx.lineColor ? ctx.lineColor() : Colors::Black;
                st.Width = std::max(0.25f, ctx.options->strokeWidth);
                p->Style.Stroke = st;
            }
        }
        AddNewElement(ctx, label, p);
    }

    // Reshapes a path to `spec`, remembering what it was made from.
    void Reshape(VectorPath& p, const Spec& spec) const {
        p.Path = Make(spec);
        p.Path.InvalidateCache();
        ArtShapes::Remember(p.Path, spec);
    }

    std::vector<std::pair<std::shared_ptr<VectorPath>, Spec>> Selected(ArtToolContext& ctx) const {
        std::vector<std::pair<std::shared_ptr<VectorPath>, Spec>> found;
        if (!ctx.selection) return found;
        for (const auto& e : ctx.selection->Elements())
            if (auto p = std::dynamic_pointer_cast<VectorPath>(e))
                if (auto spec = SpecOf(p->Path)) found.emplace_back(p, *spec);
        return found;
    }

    // The selected ones changed by `change` in one undo step (merged into
    // the last with `merge`).
    void ApplyToSelection(ArtToolContext& ctx, const std::function<void(Spec&)>& change, bool merge = false) {
        auto shapes = Selected(ctx);
        if (shapes.empty() || !ctx.history) return;
        applying = true;
        ctx.history->Record(EditLabel(), [&]() {
            for (auto& [p, spec] : shapes) { change(spec); Reshape(*p, spec); }
        }, merge);
        applying = false;
        if (ctx.canvas) ctx.canvas->Refresh();
    }

    bool applying = false;

private:
    static constexpr double kGripRadius = 4.0;     // view pixels
    static constexpr size_t kMostGrips = 64;       // grips shown, over all selected shapes

    std::vector<Grip> Grips(ArtToolContext& ctx) const {
        std::vector<Grip> grips;
        for (auto& [p, spec] : Selected(ctx)) {
            if (grips.size() >= kMostGrips) break;
            const auto at = GripsOf(spec);
            for (size_t i = 0; i < at.size(); ++i)
                grips.push_back({p, spec, static_cast<int>(i), p->LocalToGlobal(at[i])});
        }
        return grips;
    }

    // The grip under the pointer; of two on top of each other, the last
    // drawn (the one on top).
    std::optional<Grip> GripAt(ArtToolContext& ctx, const Point2Di& view) const {
        if (!ctx.canvas) return std::nullopt;
        const double reach = kGripRadius + 3.0;
        const auto grips = Grips(ctx);
        for (auto g = grips.rbegin(); g != grips.rend(); ++g) {
            const Point2Dd p = ctx.canvas->DocToView(g->shown);
            if (std::hypot(p.x - view.x, p.y - view.y) <= reach) return *g;
        }
        return std::nullopt;
    }

    void DragGrip(ArtToolContext& ctx, const VectorPointerEvent& e) {
        if (!gripDrag) return;
        Grip& g = *gripDrag;
        const Point2Dd local = g.path->GlobalToLocal(e.doc);
        if (!gripMoved && std::hypot(local.x - gripPress.x, local.y - gripPress.y) < ctx.canvas->PixelsToDoc(1.0)) return;
        auto docPtr = ctx.getDocument ? ctx.getDocument() : nullptr;
        auto path = docPtr ? std::dynamic_pointer_cast<VectorPath>(docPtr->FindElementById(g.path->Id)) : nullptr;
        if (!path) return;
        if (!gripMoved) { ctx.history->BeginEdit(EditLabel()); gripMoved = true; }
        MoveGrip(g.spec, gripPressed, g.index, gripPress, local, e.shift);
        g.path = path;
        Reshape(*path, g.spec);
        const std::string status = GripStatus(ctx, g.spec);
        if (!status.empty() && ctx.setStatus) ctx.setStatus(status);
        ctx.canvas->Refresh();
    }

    std::optional<Grip> gripDrag;
    Spec gripPressed{};
    Point2Dd gripPress;
    bool gripMoved = false;
    int overGrip = -1;      // the grip under the pointer, -1 none
};

class SpiralTool : public PresetPathTool<ArtShapes::SpiralSpec> {
public:
    SpiralTool() : PresetPathTool(ArtToolId::Spiral, Tr("Spiral"), "spiral.svg", 'S',
                                  Tr("Drag from the centre out to the spiral's outer end; shift turns it in steps of 15°")) {}

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddLineWidthRow(panel, "ac-spiral-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
        AddSliderRow(panel, "ac-spiral-turns", Tr("Turns"), 0.5f, 20.0f, o.spiralTurns, 0.25f, false,
                     [this, &ctx, &o](float v) {
                         o.spiralTurns = v;
                         ApplyToSelection(ctx, [v](ArtShapes::SpiralSpec& s) { s.turns = v; });
                     });
        AddIconSwitch(panel, "ac-spiral-spacing", Tr("Spacing"), OptionIcons(ctx, {"spiral-even", "spiral-widening"}), {Tr("Even"), Tr("Widening")}, o.spiralWidening ? 1 : 0,
                    [this, &ctx, &o](int i) {
                        o.spiralWidening = i == 1;
                        ApplyToSelection(ctx, [i](ArtShapes::SpiralSpec& s) { s.widening = i == 1; });
                    });
        AddIconSwitch(panel, "ac-spiral-way", Tr("Direction"), OptionIcons(ctx, {"turn-cw", "turn-ccw"}), {Tr("Clockwise"), Tr("Anticlockwise")}, o.spiralClockwise ? 0 : 1,
                    [this, &ctx, &o](int i) {
                        o.spiralClockwise = i == 0;
                        ApplyToSelection(ctx, [i](ArtShapes::SpiralSpec& s) { s.clockwise = i == 0; });
                    });
        // Where it starts, in % of its radius: 0 at the very centre.
        AddSliderRow(panel, "ac-spiral-inner", Tr("Inner %"), 0.0f, 90.0f, o.spiralInner * 100.0f, 5.0f, true,
                     [this, &ctx, &o](float v) {
                         o.spiralInner = v / 100.0f;
                         const double inner = o.spiralInner;
                         ApplyToSelection(ctx, [inner](ArtShapes::SpiralSpec& s) { s.inner = inner; });
                     });
    }

protected:
    std::optional<ArtShapes::SpiralSpec> SpecOf(const PathData& path) const override { return ArtShapes::SpiralOf(path); }
    PathData Make(const ArtShapes::SpiralSpec& spec) const override { return ArtShapes::SpiralPath(spec); }
    bool ReadOptions(const ArtShapes::SpiralSpec& s, ArtToolOptions& o) const override {
        const bool changed = std::fabs(o.spiralTurns - s.turns) > 1e-4 || o.spiralWidening != s.widening ||
                             o.spiralClockwise != s.clockwise || std::fabs(o.spiralInner - s.inner) > 1e-4;
        o.spiralTurns = static_cast<float>(s.turns);
        o.spiralWidening = s.widening;
        o.spiralClockwise = s.clockwise;
        o.spiralInner = static_cast<float>(s.inner);
        return changed;
    }

    ArtShapes::SpiralSpec SpecNow(const ArtToolOptions& o) const {
        ArtShapes::SpiralSpec s;
        s.centre = start;
        s.radius = std::hypot(current.x - start.x, current.y - start.y);
        double a = std::atan2(current.y - start.y, current.x - start.x);
        if (shift) a = std::round(a / (M_PI / 12)) * (M_PI / 12);
        s.endAngle = a;
        s.turns = o.spiralTurns;
        s.widening = o.spiralWidening;
        s.clockwise = o.spiralClockwise;
        s.inner = o.spiralInner;
        return s;
    }
    void Create(ArtToolContext& ctx) override { AddNew(ctx, Tr("Spiral"), SpecNow(*ctx.options), true); }
    std::string EditLabel() const override { return Tr("Change Spiral"); }
    void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        StrokePath(ctx, v, Make(SpecNow(*tctx.options)));
    }
};

// A wave fills the rectangle dragged: its middle line the axis, its height
// the crests'. Each selected wave shows a round grip on its axis where its
// first full wave ends; dragging it along sets the length of a full wave.
class WaveTool : public PresetPathTool<ArtShapes::WaveSpec> {
public:
    WaveTool() : PresetPathTool(ArtToolId::Wave, Tr("Wave"), "wave.svg", 'A',
                                Tr("Drag a rectangle for a wave; drag the round grip on a wave's middle line to set the length of a full wave")) {}

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddLineWidthRow(panel, "ac-wave-width", Tr("Line width"), o.strokeWidth, ctx.canvas ? ctx.canvas->GetZoom() : 1.0,
                        ctx.lineColor ? ctx.lineColor() : Colors::Black, [&o](float v, bool) { o.strokeWidth = v; });
        AddIconSwitch(panel, "ac-wave-form", Tr("Form"), OptionIcons(ctx, {"wave-sine", "wave-triangle", "wave-square", "wave-saw"}), {Tr("Sine"), Tr("Triangle"), Tr("Square"), Tr("Sawtooth")},
                    std::clamp(o.waveForm, 0, ArtShapes::WaveFormCount - 1),
                    [this, &ctx, &o](int i) {
                        o.waveForm = i;
                        ApplyToSelection(ctx, [i](ArtShapes::WaveSpec& w) { w.form = static_cast<ArtShapes::WaveForm>(i); });
                    });
        double perUnit = 1.0;
        std::string symbol;
        PageUnit(ctx, perUnit, symbol);
        AddLengthRow(panel, "ac-wave-length", Tr("Length"), o.waveLength, 0.5, perUnit, symbol,
                     Tr("The length of one full wave; or drag the round grip on a selected wave"),
                     [this, &ctx, &o](double pt, bool merge) {
                         o.waveLength = static_cast<float>(pt);
                         ApplyToSelection(ctx, [pt](ArtShapes::WaveSpec& w) { w.length = pt; }, merge);
                     });
        // The height rising and falling along the wave, down to the lowest
        // (in % of the full height) and back over the oscillation's length.
        auto section = AddSection(panel, "ac-wave-osc", Tr("Oscillation"));
        AddIconToggles(*section, "ac-wave-oscillate", "", {
            { OptionIcon(ctx, "wave-oscillate"), Tr("Oscillating height"), o.waveOscillate,
              [this, &ctx, &o](bool on) {
                  o.waveOscillate = on;
                  const double oscillation = o.waveOscillation, lowest = on ? o.waveMinHeight : 1.0;
                  ApplyToSelection(ctx, [oscillation, lowest](ArtShapes::WaveSpec& w) {
                      w.oscillation = oscillation;
                      w.minHeight = lowest;
                  });
              } },
        });
        AddLengthRow(*section, "ac-wave-osc-length", Tr("Length"), o.waveOscillation, 1.0, perUnit, symbol,
                     Tr("How long one rise and fall of the height is"),
                     [this, &ctx, &o](double pt, bool merge) {
                         o.waveOscillation = static_cast<float>(pt);
                         if (!o.waveOscillate) return;
                         ApplyToSelection(ctx, [pt](ArtShapes::WaveSpec& w) { w.oscillation = pt; }, merge);
                     });
        AddSliderRow(*section, "ac-wave-osc-min", Tr("Lowest %"), 0.0f, 100.0f, o.waveMinHeight * 100.0f, 5.0f, true,
                     [this, &ctx, &o](float v) {
                         o.waveMinHeight = v / 100.0f;
                         if (!o.waveOscillate) return;
                         const double lowest = o.waveMinHeight;
                         ApplyToSelection(ctx, [lowest](ArtShapes::WaveSpec& w) { w.minHeight = lowest; });
                     });
    }

protected:
    std::optional<ArtShapes::WaveSpec> SpecOf(const PathData& path) const override { return ArtShapes::WaveOf(path); }
    PathData Make(const ArtShapes::WaveSpec& spec) const override { return ArtShapes::WavePath(spec); }
    bool ReadOptions(const ArtShapes::WaveSpec& w, ArtToolOptions& o) const override {
        const bool oscillating = w.minHeight < 1.0 - 1e-6;
        bool changed = o.waveForm != static_cast<int>(w.form) || std::fabs(o.waveLength - w.length) > 1e-3 ||
                       o.waveOscillate != oscillating;
        o.waveForm = static_cast<int>(w.form);
        o.waveLength = static_cast<float>(w.length);
        o.waveOscillate = oscillating;
        if (oscillating) {
            changed = changed || std::fabs(o.waveOscillation - w.oscillation) > 1e-3 || std::fabs(o.waveMinHeight - w.minHeight) > 1e-4;
            o.waveOscillation = static_cast<float>(w.oscillation);
            o.waveMinHeight = static_cast<float>(w.minHeight);
        }
        return changed;
    }

    // The box dragged; a flat drag makes a wave a quarter as high as long.
    Rect2Dd WaveBox(ArtToolContext& ctx) const {
        Rect2Dd b = Box();
        if (ctx.canvas && b.height < ctx.canvas->PixelsToDoc(2.0)) {
            const double h = b.width / 4;
            b.y += b.height / 2 - h / 2;
            b.height = h;
        }
        return b;
    }
    ArtShapes::WaveSpec SpecNow(ArtToolContext& ctx) const {
        const ArtToolOptions& o = *ctx.options;
        ArtShapes::WaveSpec w;
        w.box = WaveBox(ctx);
        w.form = static_cast<ArtShapes::WaveForm>(std::clamp(o.waveForm, 0, ArtShapes::WaveFormCount - 1));
        w.length = o.waveLength;
        w.oscillation = o.waveOscillation;
        w.minHeight = o.waveOscillate ? o.waveMinHeight : 1.0;
        return w;
    }
    void Create(ArtToolContext& ctx) override { AddNew(ctx, Tr("Wave"), SpecNow(ctx), true); }
    void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        const ArtShapes::WaveSpec w = SpecNow(tctx);
        ctx->DrawRectangle(v.DocToView(w.box));
        ctx->SetLineDash(UCDashPattern());
        StrokePath(ctx, v, Make(w));
    }

    std::string EditLabel() const override { return Tr("Change Wave"); }

    // The grip: on the axis where the first full wave ends.
    std::vector<Point2Dd> GripsOf(const ArtShapes::WaveSpec& w) const override {
        return {Point2Dd(w.box.x + std::max(w.length, ArtShapes::MinWaveLength(w.box)), w.box.y + w.box.height / 2)};
    }
    void MoveGrip(ArtShapes::WaveSpec& w, const ArtShapes::WaveSpec& pressed, int, const Point2Dd& pressLocal,
                  const Point2Dd& local, bool) const override {
        // The grip follows the pointer along the wave from where it was taken.
        const double least = ArtShapes::MinWaveLength(pressed.box);
        const double from = std::max(pressed.length, least);
        w.length = std::clamp(from + (local.x - pressLocal.x), least, std::max(least, 4 * pressed.box.width));
    }
    std::string GripHint(int) const override { return Tr("Drag along the wave to set the length of a full wave"); }
    std::string GripStatus(ArtToolContext& ctx, const ArtShapes::WaveSpec& w) const override {
        return TrF("Wave length {0}", FormatLength(ctx, w.length));
    }
    // What was dragged is what the next wave gets.
    bool GripDone(const ArtShapes::WaveSpec& w, ArtToolOptions& o) const override {
        const bool changed = std::fabs(o.waveLength - w.length) > 1e-4;
        o.waveLength = static_cast<float>(w.length);
        return changed;
    }
    // One full wave marked along the axis, from its start to the grip.
    void DrawGripGuide(IRenderContext* ctx, const VectorViewTransform& v, const Grip& g) const override {
        const Point2Dd a = v.DocToView(g.path->LocalToGlobal(Point2Dd(g.spec.box.x, g.spec.box.y + g.spec.box.height / 2)));
        const Point2Dd b = v.DocToView(g.shown);
        ctx->SetStrokePaint(Color(30, 100, 220, 200));
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        ctx->DrawLine(a, b);
        ctx->SetLineDash(UCDashPattern());
        ctx->SetFillPaint(Color(30, 100, 220, 255));
        ctx->FillCircle(a, 2.0);
    }
};

// A speech bubble: the rectangle dragged is its body (a rounded rectangle,
// an oval or a cloud), its tail pointing down and to the left at first. A selected
// bubble shows a round grip at its tail's tip; dragging it points the tail
// (into the body, no tail). A curved or swept tail, or a thought bubble's
// row of dots, has a second, hollow grip at its middle that bends it; a
// flush tail starts straight down from the body's left side.
class BubbleTool : public PresetPathTool<ArtShapes::BubbleSpec> {
public:
    BubbleTool() : PresetPathTool(ArtToolId::Bubble, Tr("Speech Bubble"), "bubble.svg", 'U',
                                  Tr("Drag a speech bubble; drag the round grip at its tail's tip to point it. "
                                     "Shift for a square, ctrl from the centre")) {}

protected:
    std::optional<ArtShapes::BubbleSpec> SpecOf(const PathData& path) const override { return ArtShapes::BubbleOf(path); }
    PathData Make(const ArtShapes::BubbleSpec& spec) const override { return ArtShapes::BubblePath(spec); }
    std::string EditLabel() const override { return Tr("Change Speech Bubble"); }
    bool ReadOptions(const ArtShapes::BubbleSpec& b, ArtToolOptions& o) const override {
        const bool changed = o.bubbleBody != static_cast<int>(b.body) || std::fabs(o.bubbleRadius - b.radius) > 1e-3 ||
                             std::fabs(o.bubbleTailWidth - b.tailWidth) > 1e-3 ||
                             o.bubbleTail != static_cast<int>(b.tail) || o.bubbleDots != b.dots;
        o.bubbleBody = static_cast<int>(b.body);
        o.bubbleTail = static_cast<int>(b.tail);
        o.bubbleDots = b.dots;
        o.bubbleRadius = static_cast<float>(b.radius);
        o.bubbleTailWidth = static_cast<float>(b.tailWidth);
        return changed;
    }

    ArtShapes::BubbleSpec SpecNow(const ArtToolOptions& o) const {
        ArtShapes::BubbleSpec b;
        b.box = Box();
        b.body = BodyKind(o.bubbleBody);
        b.dots = std::clamp(o.bubbleDots, 1, ArtShapes::MostBubbleDots);
        b.radius = o.bubbleRadius;
        b.tailWidth = o.bubbleTailWidth;
        b.tail = TailKind(o.bubbleTail);
        // A flush tail straight down from a rounded body's left side, a
        // quarter of its height; out of an oval or a cloud, down from near
        // its left.
        if (b.tail != ArtShapes::BubbleTail::Flush)
            b.tip = Point2Dd(b.box.x + b.box.width * 0.25, b.box.y + b.box.height * 1.5);
        else if (b.body == ArtShapes::BubbleBody::Rounded)
            b.tip = Point2Dd(b.box.x, b.box.y + b.box.height * 1.25);
        else
            b.tip = Point2Dd(b.box.x + b.box.width * 0.15, b.box.y + b.box.height * 1.3);
        if (ArtShapes::BubbleTailBends(b.tail)) b.bend = ArtShapes::DefaultBubbleBend(b);
        return b;
    }
    static ArtShapes::BubbleBody BodyKind(int i) {
        return static_cast<ArtShapes::BubbleBody>(std::clamp(i, 0, ArtShapes::BubbleBodyCount - 1));
    }
    static ArtShapes::BubbleTail TailKind(int i) {
        return static_cast<ArtShapes::BubbleTail>(std::clamp(i, 0, ArtShapes::BubbleTailCount - 1));
    }
    void Create(ArtToolContext& ctx) override { AddNew(ctx, Tr("Speech Bubble"), SpecNow(*ctx.options), false); }
    void Preview(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        StrokePath(ctx, v, Make(SpecNow(*tctx.options)));
    }

    void ExtraOptions(ArtToolContext& ctx, UltraCanvasContainer& panel) override {
        ArtToolOptions& o = *ctx.options;
        AddIconSwitch(panel, "ac-bubble-body", Tr("Body"), OptionIcons(ctx, {"bubble-rounded", "bubble-oval", "bubble-cloud"}), {Tr("Rounded"), Tr("Oval"), Tr("Cloud")}, o.bubbleBody,
                    [this, &ctx, &o](int i) {
                        o.bubbleBody = i;
                        ApplyToSelection(ctx, [i](ArtShapes::BubbleSpec& b) { b.body = BodyKind(i); });
                    });
        AddIconSwitch(panel, "ac-bubble-tail-kind", Tr("Tail"), OptionIcons(ctx, {"tail-straight", "tail-curved", "tail-dots", "tail-swept", "tail-flush"}),
                    {Tr("Straight"), Tr("Curved"), Tr("Thought dots"), Tr("Swept"), Tr("Flush")},
                    o.bubbleTail, [this, &ctx, &o](int i) {
                        o.bubbleTail = i;
                        ApplyToSelection(ctx, [i](ArtShapes::BubbleSpec& b) {
                            const bool wasSwept = b.tail == ArtShapes::BubbleTail::Swept;
                            b.tail = TailKind(i);
                            // A tail that had no bend gets one to drag; into or
                            // out of swept, whose bend is much smaller, a new one.
                            const bool swept = b.tail == ArtShapes::BubbleTail::Swept;
                            if (ArtShapes::BubbleTailBends(b.tail) &&
                                (std::hypot(b.bend.x, b.bend.y) < 1e-9 || wasSwept != swept))
                                b.bend = ArtShapes::DefaultBubbleBend(b);
                        });
                    });
        AddSliderRow(panel, "ac-bubble-dots", Tr("Dots"), 1.0f, static_cast<float>(ArtShapes::MostBubbleDots),
                     static_cast<float>(o.bubbleDots), 1.0f, true, [this, &ctx, &o](float v) {
                         const int n = std::clamp(static_cast<int>(std::lround(v)), 1, ArtShapes::MostBubbleDots);
                         if (n == o.bubbleDots) return;
                         o.bubbleDots = n;
                         ApplyToSelection(ctx, [n](ArtShapes::BubbleSpec& b) { b.dots = n; });
                     });
        double perUnit = 1.0;
        std::string symbol;
        PageUnit(ctx, perUnit, symbol);
        AddLengthRow(panel, "ac-bubble-radius", Tr("Radius"), o.bubbleRadius, 0.0, perUnit, symbol,
                     Tr("How round the body's corners are (a rounded body), or how big a cloud's puffs are"),
                     [this, &ctx, &o](double pt, bool merge) {
                         o.bubbleRadius = static_cast<float>(pt);
                         ApplyToSelection(ctx, [pt](ArtShapes::BubbleSpec& b) { b.radius = pt; }, merge);
                     });
        AddLengthRow(panel, "ac-bubble-tail", Tr("Tail width"), o.bubbleTailWidth, 0.0, perUnit, symbol,
                     Tr("How wide the tail is where it meets the body, or the largest dot"),
                     [this, &ctx, &o](double pt, bool merge) {
                         o.bubbleTailWidth = static_cast<float>(pt);
                         ApplyToSelection(ctx, [pt](ArtShapes::BubbleSpec& b) { b.tailWidth = pt; }, merge);
                     });
    }

    // The tip, then (a curved tail or dots that show) the bend at the middle.
    std::vector<Point2Dd> GripsOf(const ArtShapes::BubbleSpec& b) const override {
        std::vector<Point2Dd> grips{b.tip};
        if (ArtShapes::BubbleTailBends(b.tail)) {
            const auto tail = ArtShapes::BubbleTailOf(b);
            if (tail.any) grips.push_back(ArtShapes::BubbleBendHandle(b, tail));
        }
        return grips;
    }
    void MoveGrip(ArtShapes::BubbleSpec& b, const ArtShapes::BubbleSpec& pressed, int index, const Point2Dd& pressLocal,
                  const Point2Dd& local, bool) const override {
        const Point2Dd by(local.x - pressLocal.x, local.y - pressLocal.y);
        if (index != 0) {
            b.bend = Point2Dd(pressed.bend.x + by.x, pressed.bend.y + by.y);
            return;
        }
        b.tip = Point2Dd(pressed.tip.x + by.x, pressed.tip.y + by.y);
        // The bend turns and stretches with the tail, keeping its shape.
        const auto was = ArtShapes::BubbleTailOf(pressed);
        b.bend = pressed.bend;
        const auto now = ArtShapes::BubbleTailOf(b);
        const Point2Dd u(pressed.tip.x - was.base.x, pressed.tip.y - was.base.y);
        const Point2Dd w(b.tip.x - now.base.x, b.tip.y - now.base.y);
        const double uu = u.x * u.x + u.y * u.y;
        if (!was.any || !now.any || uu < 1e-12) return;
        // bend * (w / u), as complex numbers.
        const double re = (w.x * u.x + w.y * u.y) / uu, im = (w.y * u.x - w.x * u.y) / uu;
        b.bend = Point2Dd(pressed.bend.x * re - pressed.bend.y * im, pressed.bend.x * im + pressed.bend.y * re);
    }
    std::string GripHint(int index) const override {
        return index == 0 ? Tr("Drag to point the tail; into the bubble for none") : Tr("Drag to bend the tail");
    }
    bool GripHollow(int index) const override { return index > 0; }
    // A dashed line from the body's centre to the tip, so a tail drawn
    // into the body can still be found.
    void DrawGripGuide(IRenderContext* ctx, const VectorViewTransform& v, const Grip& g) const override {
        if (g.index != 0) return;
        const Rect2Dd& r = g.spec.box;
        const Point2Dd c = v.DocToView(g.path->LocalToGlobal(Point2Dd(r.x + r.width / 2, r.y + r.height / 2)));
        ctx->SetStrokePaint(Color(30, 100, 220, 140));
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        ctx->DrawLine(c, v.DocToView(g.shown));
    }
};

// ===========================================================================
// CROP
// ===========================================================================

// Crops a picture without throwing any of it away: the part shown is the
// rectangle keyhole of a ClipView around the picture, in the picture's own
// space (a turned or skewed picture crops along its own edges), so every
// format that keeps a ClipView keeps the crop and it can be widened again.
// The selected picture (or cropped picture) shows its crop's frame with
// eight handles: a corner sets the width and the height, a side one of
// them; a drag inside the frame moves it over the picture. While a handle
// or the frame is dragged, the whole picture shows at 30 % (70 %
// transparent) around the part that stays. Cropped back to the whole
// picture, it is a plain picture again.
class CropTool : public ArtTool {
public:
    CropTool() : ArtTool(ArtToolId::Crop, Tr("Crop"), "crop.svg", 'X',
                         Tr("Drag a handle of the selected picture to crop it, or inside its frame to move the crop; "
                            "click a picture to select it")) {}

    void Activate(ArtToolContext& ctx) override { if (ctx.canvas) ctx.canvas->Refresh(); }
    void Deactivate(ArtToolContext&) override { EndGhost(); drag.reset(); }
    void OnSelectionChanged(ArtToolContext& ctx) override { if (ctx.canvas) ctx.canvas->Refresh(); }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (auto t = Current(ctx)) {
            const int handle = HandleAt(ctx, *t, e.view);
            const Point2Dd local = t->image->GlobalToLocal(e.doc);
            if (handle >= 0 || Inside(t->crop, local)) {
                drag = Drag{handle >= 0 ? handle : kMove, t->crop, local, false, t->top->Id};
                BeginGhost(*t);
                return;
            }
        }
        // Elsewhere: select what was clicked (a picture shows its handles).
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (hit && hit->element) ctx.selection->Set(hit->topLevel ? hit->topLevel : hit->element);
        else ctx.selection->Clear();
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!drag) return;
        auto t = Current(ctx);
        if (!t) return;
        const Point2Dd local = t->image->GlobalToLocal(e.doc);
        if (!drag->moved) {
            const Point2Dd a = ctx.canvas->DocToView(t->image->LocalToGlobal(drag->pressLocal));
            const Point2Dd b = ctx.canvas->DocToView(e.doc);
            if (std::hypot(a.x - b.x, a.y - b.y) < 2.0) return;
            ctx.history->BeginEdit(Tr("Crop"));
            drag->moved = true;
        }
        SetCrop(ctx, *t, NewCrop(*drag, local, t->image->Bounds));
        if (auto now = Current(ctx); now && ctx.setStatus) ctx.setStatus(CropStatus(ctx, *now));
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!drag) return;
        if (drag->moved) {
            bool changed = false;
            if (auto t = Current(ctx)) {
                const Rect2Dd crop = NewCrop(*drag, t->image->GlobalToLocal(e.doc), t->image->Bounds);
                changed = !Same(crop, drag->pressCrop, t->image->Bounds);
                SetCrop(ctx, *t, crop);
                // Back to the whole picture: a plain picture again.
                if (auto now = Current(ctx); now && now->clip && Same(now->crop, now->image->Bounds, now->image->Bounds)) Uncrop(ctx, *now);
            }
            if (changed) {
                ctx.history->EndEdit();
            } else {
                // Dragged and back, or against the picture's edge: no step.
                ctx.history->CancelEdit();
                ReselectByIds(ctx, {drag->pressId});
            }
        }
        // A click on the picture, nothing dragged: the next handles, the
        // Selector's Rotate (as its own click steps from Scale to here).
        const bool clicked = !drag->moved && drag->handle == kMove;
        drag.reset();
        EndGhost();
        ctx.canvas->Refresh();
        if (clicked) BackToSelector(ctx, VectorHandleMode::Rotate);
    }
    void OnHover(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        UCMouseCursor cursor = Cursor();
        if (auto t = Current(ctx)) {
            const int handle = HandleAt(ctx, *t, e.view);
            if (handle >= 0) cursor = HandleCursor(handle);
            else if (Inside(t->crop, t->image->GlobalToLocal(e.doc))) cursor = UCMouseCursor::SizeAll;
        }
        ctx.canvas->SetToolCursor(cursor);
    }
    UCMouseCursor Cursor() const override { return UCMouseCursor::Arrow; }

    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        auto t = Current(tctx);
        if (!t) return;
        // The whole picture, faint, while the crop is dragged.
        if (drag && ghost && ghostRenderer) {
            ctx->PushState();
            ctx->Translate(v.originX, v.originY);
            ctx->Scale(v.zoom, v.zoom);
            ghostRenderer->RenderElement(ctx, *ghost);
            ctx->PopState();
            ctx->SetAlpha(1.0);
        }
        std::vector<Point2Dd> frame;
        for (int i : {0, 2, 4, 6}) frame.push_back(v.DocToView(t->image->LocalToGlobal(HandleLocal(t->crop, i))));
        ctx->SetLineDash(UCDashPattern());
        ctx->SetStrokeWidth(1.0);
        ctx->SetStrokePaint(Color(30, 100, 220, 255));
        ctx->DrawLinePath(frame, true);
        // The picture's own edge while dragging, so its limit shows.
        if (drag) {
            std::vector<Point2Dd> whole;
            for (int i : {0, 2, 4, 6}) whole.push_back(v.DocToView(t->image->LocalToGlobal(HandleLocal(t->image->Bounds, i))));
            ctx->SetStrokePaint(Color(30, 100, 220, 120));
            ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
            ctx->DrawLinePath(whole, true);
            ctx->SetLineDash(UCDashPattern());
        }
        // The handles are crop marks, not the Selector's squares, so the
        // frame says what a drag does to it: an angle bracket at each corner
        // and a bar on the middle of each side, heavy, in the frame's blue
        // on a white edge that shows on any picture. They follow the frame's
        // own sides (a turned picture's are turned) and shorten with it.
        const double side = std::min(std::hypot(frame[1].x - frame[0].x, frame[1].y - frame[0].y),
                                     std::hypot(frame[3].x - frame[0].x, frame[3].y - frame[0].y));
        const double arm = std::clamp(side * 0.28, 5.0, 14.0);
        auto towards = [arm](const Point2Dd& from, const Point2Dd& to) {
            const double d = std::hypot(to.x - from.x, to.y - from.y);
            if (d < 1e-6) return from;
            return Point2Dd(from.x + (to.x - from.x) / d * arm, from.y + (to.y - from.y) / d * arm);
        };
        std::vector<std::vector<Point2Dd>> marks;
        for (int c = 0; c < 4; ++c) {
            const Point2Dd& corner = frame[c];
            const Point2Dd& next = frame[(c + 1) % 4];
            marks.push_back({ towards(corner, frame[(c + 3) % 4]), corner, towards(corner, next) });
            const Point2Dd middle((corner.x + next.x) / 2, (corner.y + next.y) / 2);
            marks.push_back({ towards(middle, corner), towards(middle, next) });
        }
        ctx->SetLineCap(LineCap::Square);
        ctx->SetLineJoin(LineJoin::Miter);
        for (const bool edge : { true, false }) {
            ctx->SetStrokeWidth(edge ? 6.0 : 4.0);
            ctx->SetStrokePaint(edge ? Colors::White : Color(30, 100, 220, 255));
            for (const auto& mark : marks) ctx->DrawLinePath(mark, false);
        }
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineCap(LineCap::Butt);
    }

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        // The Selector's handles switch with Crop lit: Scale or Rotate goes
        // back to the Selector with those handles. Kept by the tool, since
        // the bar it stands in is emptied while its click is still running.
        auto handles = AddSection(panel, "ac-crop-handles", Tr("Handles"));
        modeSwitch = AddHandlesSwitch(ctx, *handles, "ac-crop-mode", kHandlesCrop);
        AddButtonRow(*handles, "ac-crop-actions", {
            {Tr("Show whole picture"), [this, &ctx]() {
                auto t = Current(ctx);
                if (!t || !t->clip) return;
                ctx.history->Record(Tr("Crop"), [&]() { Uncrop(ctx, *t); });
                ctx.canvas->Refresh();
            }},
        });
        AddCaption(panel, "ac-crop-help", Tr("Drag the handles to crop a picture"));
    }

    // Whether the selection is one picture, or one cropped picture.
    static bool Crops(ArtToolContext& ctx) { return Current(ctx).has_value(); }


private:
    static constexpr int kMove = 8;           // the frame dragged, not a handle
    static constexpr double kHandleReach = 9.0;   // view pixels: the crop marks' arms

    struct Target {
        ElementPtr top;                          // the picture, or the clip view round it
        std::shared_ptr<VectorImage> image;
        std::shared_ptr<VectorClipView> clip;    // none: not cropped yet
        std::shared_ptr<VectorRect> keyhole;
        Rect2Dd crop;                            // the part shown, in the picture's space
    };
    struct Drag {
        int handle;
        Rect2Dd pressCrop;
        Point2Dd pressLocal;
        bool moved;
        std::string pressId;     // what was selected (for a drag that changed nothing)
    };

    // A picture, or a clip view of a rectangle and a picture (a cropped
    // picture), or the picture inside one.
    static std::optional<Target> TargetOf(const ElementPtr& e) {
        if (!e) return std::nullopt;
        if (auto image = std::dynamic_pointer_cast<VectorImage>(e)) {
            if (auto clip = std::dynamic_pointer_cast<VectorClipView>(ParentOf(e)))
                if (auto t = TargetOf(clip)) return t;
            if (image->Bounds.width <= 0 || image->Bounds.height <= 0) return std::nullopt;
            return Target{e, image, nullptr, nullptr, image->Bounds};
        }
        auto clip = std::dynamic_pointer_cast<VectorClipView>(e);
        if (!clip || clip->Keyholes != 1 || clip->Children.size() != 2) return std::nullopt;
        auto keyhole = std::dynamic_pointer_cast<VectorRect>(clip->Children[0]);
        auto image = std::dynamic_pointer_cast<VectorImage>(clip->Children[1]);
        if (!keyhole || !image || image->Bounds.width <= 0 || image->Bounds.height <= 0) return std::nullopt;
        // The keyhole's corners in the picture's space.
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (int i : {0, 2, 4, 6}) {
            const Point2Dd p = image->GlobalToLocal(keyhole->LocalToGlobal(HandleLocal(keyhole->Bounds, i)));
            x0 = std::min(x0, p.x); y0 = std::min(y0, p.y);
            x1 = std::max(x1, p.x); y1 = std::max(y1, p.y);
        }
        return Target{clip, image, clip, keyhole, Rect2Dd(x0, y0, x1 - x0, y1 - y0)};
    }

    static std::optional<Target> Current(ArtToolContext& ctx) {
        if (!ctx.selection || ctx.selection->Count() != 1) return std::nullopt;
        return TargetOf(ctx.selection->First());
    }

    // The handles clockwise from the top left corner: corners even, sides odd.
    static Point2Dd HandleLocal(const Rect2Dd& r, int i) {
        static const double xs[8] = {0, 0.5, 1, 1, 1, 0.5, 0, 0};
        static const double ys[8] = {0, 0, 0, 0.5, 1, 1, 1, 0.5};
        return Point2Dd(r.x + xs[i] * r.width, r.y + ys[i] * r.height);
    }
    static UCMouseCursor HandleCursor(int i) {
        switch (i) {
            case 0: case 4: return UCMouseCursor::SizeNWSE;
            case 2: case 6: return UCMouseCursor::SizeNESW;
            case 1: case 5: return UCMouseCursor::SizeNS;
            default:        return UCMouseCursor::SizeWE;
        }
    }
    static bool Inside(const Rect2Dd& r, const Point2Dd& p) {
        return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height;
    }
    // Two crops alike, to a millionth of the picture.
    static bool Same(const Rect2Dd& a, const Rect2Dd& b, const Rect2Dd& whole) {
        const double eps = 1e-6 * std::max(whole.width, whole.height);
        return std::fabs(a.x - b.x) <= eps && std::fabs(a.y - b.y) <= eps &&
               std::fabs(a.width - b.width) <= eps && std::fabs(a.height - b.height) <= eps;
    }

    int HandleAt(ArtToolContext& ctx, const Target& t, const Point2Di& view) const {
        for (int i = 0; i < 8; ++i) {
            const Point2Dd p = ctx.canvas->DocToView(t.image->LocalToGlobal(HandleLocal(t.crop, i)));
            if (std::hypot(p.x - view.x, p.y - view.y) <= kHandleReach) return i;
        }
        return -1;
    }

    // The crop after a drag to `local`, inside the picture and never
    // thinner than a two-hundredth of it.
    static Rect2Dd NewCrop(const Drag& d, const Point2Dd& local, const Rect2Dd& whole) {
        const double dx = local.x - d.pressLocal.x, dy = local.y - d.pressLocal.y;
        const double wx0 = whole.x, wy0 = whole.y, wx1 = whole.x + whole.width, wy1 = whole.y + whole.height;
        double x0 = d.pressCrop.x, y0 = d.pressCrop.y, x1 = x0 + d.pressCrop.width, y1 = y0 + d.pressCrop.height;
        if (d.handle == kMove) {
            const double mx = std::clamp(dx, wx0 - x0, wx1 - x1), my = std::clamp(dy, wy0 - y0, wy1 - y1);
            return Rect2Dd(x0 + mx, y0 + my, x1 - x0, y1 - y0);
        }
        const double least = std::max(whole.width, whole.height) / 200;
        const int h = d.handle;
        if (h == 0 || h == 6 || h == 7) x0 = std::clamp(x0 + dx, wx0, std::max(wx0, x1 - least));
        if (h == 2 || h == 3 || h == 4) x1 = std::clamp(x1 + dx, std::min(wx1, x0 + least), wx1);
        if (h == 0 || h == 1 || h == 2) y0 = std::clamp(y0 + dy, wy0, std::max(wy0, y1 - least));
        if (h == 4 || h == 5 || h == 6) y1 = std::clamp(y1 + dy, std::min(wy1, y0 + least), wy1);
        return Rect2Dd(x0, y0, x1 - x0, y1 - y0);
    }

    // Shows `crop` of the picture: wraps a plain picture in a clip view
    // first (inside an open history edit).
    static void SetCrop(ArtToolContext& ctx, Target t, const Rect2Dd& crop) {
        if (!t.clip) {
            auto parent = ParentOf(t.image);
            if (!parent) return;
            auto clip = std::make_shared<VectorClipView>();
            clip->Id = GenerateId("crop");
            clip->Keyholes = 1;
            auto keyhole = std::make_shared<VectorRect>();
            keyhole->Id = GenerateId("crop-frame");
            keyhole->Style.Fill = Color(0, 0, 0, 255);
            keyhole->Style.Stroke.reset();
            WrapInContainer(clip, parent, IndexInParent(t.image), {});
            clip->AddChild(keyhole);
            ReparentElement(t.image, clip, 1);
            ctx.selection->Set(clip);
            t.clip = clip;
            t.keyhole = keyhole;
        }
        // The keyhole lies in the picture's space: the same transform.
        t.keyhole->Transform = t.image->Transform;
        t.keyhole->Bounds = crop;
    }

    // The picture freed of its clip view, whole (inside a history edit).
    static void Uncrop(ArtToolContext& ctx, const Target& t) {
        if (!t.clip) return;
        DeleteElements({t.keyhole});
        UngroupElements({t.clip});
        ctx.selection->Set(t.image);
    }

    // The crop's size as the page's unit shows it.
    static std::string CropStatus(ArtToolContext& ctx, const Target& t) {
        const Point2Dd a = t.image->LocalToGlobal(HandleLocal(t.crop, 0));
        const Point2Dd b = t.image->LocalToGlobal(HandleLocal(t.crop, 2));
        const Point2Dd c = t.image->LocalToGlobal(HandleLocal(t.crop, 6));
        return TrF("Crop {0} x {1}", FormatLength(ctx, std::hypot(b.x - a.x, b.y - a.y)),
                   FormatLength(ctx, std::hypot(c.x - a.x, c.y - a.y)));
    }

    // The faint whole picture: a copy placed in document space, drawn by a
    // renderer of its own (which keeps the decoded picture for the drag).
    void BeginGhost(const Target& t) {
        auto copy = std::static_pointer_cast<VectorImage>(t.image->Clone());
        Matrix3x3 m = ParentToDocument(t.image);
        if (t.image->Transform) m = m * *t.image->Transform;
        copy->Transform = m;
        copy->Effects = VectorEffects();
        copy->Style.Opacity = 0.3f;
        ghost = copy;
        ghostRenderer = std::make_unique<VectorRenderer>();
        VectorRenderOptions opts = ghostRenderer->GetOptions();
        opts.ClipToViewport = false;
        opts.EnableCulling = false;
        ghostRenderer->SetOptions(opts);
    }
    void EndGhost() {
        ghost.reset();
        ghostRenderer.reset();
    }

    std::optional<Drag> drag;
    std::shared_ptr<VectorImage> ghost;
    std::unique_ptr<VectorRenderer> ghostRenderer;
    std::shared_ptr<UltraCanvasSegmentedControl> modeSwitch;   // from the last BuildOptions
};

bool SelectionCanBeCropped(ArtToolContext& ctx) { return CropTool::Crops(ctx); }


// ===========================================================================
// TEXT
// ===========================================================================

class TextTool : public ArtTool {
public:
    TextTool() : ArtTool(ArtToolId::Text, Tr("Text"), "text.svg", 'T',
                         Tr("Click on the page and type, or click a text to edit it; the bar above sets its font, "
                            "size, style, alignment and spacing. Escape, Ctrl+Enter or a click outside finishes")) {}
    UCMouseCursor Cursor() const override { return UCMouseCursor::Text; }
    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!ctx.requestText) return;
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (hit && hit->element && hit->element->Type == VectorElementType::Text) {
            ctx.requestText(e.doc, std::static_pointer_cast<VectorText>(hit->element));
            return;
        }
        ctx.requestText(e.snapped, nullptr);
    }
    // Its options are on the window's text bar, which shows while the tool
    // is active: no Tool Options card.
};

// ===========================================================================
// FILL
// ===========================================================================

class FillTool : public ArtTool {
public:
    FillTool() : ArtTool(ArtToolId::Fill, Tr("Fill"), "fill.svg", 'G',
                         Tr("Drag across a shape for a gradient from the fill colour, or a bitmap fill with Bitmap; drag the handles to adjust")) {}

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        target = nullptr;
        draggingEnd = -1;
        draggingCorner = -1;
        moved = false;
        const double tol = ctx.canvas->PixelsToDoc(7.0);
        // The handles of the selected shape's fill first.
        if (auto sel = SingleSelected(ctx)) {
            Point2Dd a, b;
            if (GradientEnds(*sel, a, b)) {
                if (std::hypot(e.doc.x - b.x, e.doc.y - b.y) <= tol) { target = sel; draggingEnd = 1; ctx.history->BeginEdit(Tr("Fill")); return; }
                if (std::hypot(e.doc.x - a.x, e.doc.y - a.y) <= tol) { target = sel; draggingEnd = 0; ctx.history->BeginEdit(Tr("Fill")); return; }
            }
            Point2Dd c[3];
            if (BitmapCorners(*sel, c[0], c[1], c[2])) {
                for (int i : {1, 2, 0}) {
                    if (std::hypot(e.doc.x - c[i].x, e.doc.y - c[i].y) <= tol) {
                        target = sel;
                        draggingCorner = i;
                        for (int k = 0; k < 3; ++k) cornersAtPress[k] = c[k];
                        startDoc = e.snapped;
                        ctx.history->BeginEdit(Tr("Bitmap fill"));
                        return;
                    }
                }
            }
        }
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) return;
        ElementPtr el = hit->element;
        if (IsGroupType(el->Type) || el->Type == VectorElementType::Image) return;
        ctx.selection->Set(el);
        startDoc = e.snapped;
        if (ctx.options->fillKind == 3) {
            if (!ctx.options->fillPicture.Valid()) {
                if (ctx.setStatus) ctx.setStatus(Tr("Choose a picture for the bitmap fill first"));
                if (ctx.choosePicture) {
                    std::string id = el->Id;
                    ArtToolContext* c = &ctx;
                    ctx.choosePicture([c, id](const ArtPicture& picture) {
                        c->options->fillPicture = picture;
                        if (c->refreshOptions) c->refreshOptions();
                    });
                }
                return;
            }
            target = el;
            ctx.history->BeginEdit(Tr("Bitmap fill"));
            ArtApplyBitmapFill(*target, ctx.options->fillPicture);
            ctx.canvas->Refresh();
            return;
        }
        if (ctx.options->fillKind == 4) {
            target = el;
            ctx.history->BeginEdit(Tr("Fractal fill"));
            ArtApplyFractalFill(*target, ctx.options->fractalSeed, ctx.options->fractalGraininess,
                                ctx.fillColor ? ctx.fillColor() : Colors::Black);
            ctx.canvas->Refresh();
            return;
        }
        target = el;
        ctx.history->BeginEdit(Tr("Fill"));
        if (ctx.options->fillKind == 0) {
            if (ctx.fillColor) target->Style.Fill = ctx.fillColor();
            ctx.canvas->Refresh();
        }
    }

    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target) return;
        moved = true;
        if (draggingCorner >= 0) {
            Point2Dd c[3] = {cornersAtPress[0], cornersAtPress[1], cornersAtPress[2]};
            const double dx = e.snapped.x - startDoc.x, dy = e.snapped.y - startDoc.y;
            if (draggingCorner == 0) {
                // The square moves the whole tile.
                for (auto& p : c) { p.x += dx; p.y += dy; }
            } else {
                c[draggingCorner] = Point2Dd(cornersAtPress[draggingCorner].x + dx, cornersAtPress[draggingCorner].y + dy);
                if (e.shift) {
                    // Shift keeps the picture's shape: the other edge turns
                    // and scales with this one.
                    const int other = draggingCorner == 1 ? 2 : 1;
                    const Point2Dd o0(cornersAtPress[1].x - c[0].x, cornersAtPress[1].y - c[0].y);
                    const Point2Dd o1(c[draggingCorner].x - c[0].x, c[draggingCorner].y - c[0].y);
                    const Point2Dd before = draggingCorner == 1 ? o0
                        : Point2Dd(cornersAtPress[2].x - c[0].x, cornersAtPress[2].y - c[0].y);
                    const double l0 = std::hypot(before.x, before.y), l1 = std::hypot(o1.x, o1.y);
                    if (l0 > 1e-9) {
                        const double k = l1 / l0;
                        const double turn = std::atan2(o1.y, o1.x) - std::atan2(before.y, before.x);
                        const Point2Dd v(cornersAtPress[other].x - c[0].x, cornersAtPress[other].y - c[0].y);
                        const double cs = std::cos(turn), sn = std::sin(turn);
                        c[other] = Point2Dd(c[0].x + k * (v.x * cs - v.y * sn), c[0].y + k * (v.x * sn + v.y * cs));
                    }
                }
            }
            SetBitmapCorners(*target, c[0], c[1], c[2]);
        } else if (draggingEnd >= 0) {
            Point2Dd a, b;
            if (GradientEnds(*target, a, b)) {
                if (draggingEnd == 0) a = e.snapped; else b = e.snapped;
                SetGradientEnds(*target, a, b);
            }
        } else if (ctx.options->fillKind == 3 || ctx.options->fillKind == 4) {
            // A drag lays the picture's top edge from the press to here; its
            // side follows at a right angle, the picture's shape kept (a
            // fractal cloud's tile is square).
            const ArtPicture& pic = ctx.options->fillPicture;
            const bool fractal = ctx.options->fillKind == 4;
            const double dx = e.snapped.x - startDoc.x, dy = e.snapped.y - startDoc.y;
            const double len = std::hypot(dx, dy);
            if (len > ctx.canvas->PixelsToDoc(3.0) && (fractal || pic.Valid())) {
                const double k = fractal ? 1.0 : static_cast<double>(pic.height) / pic.width;
                const Point2Dd tl = startDoc, tr = e.snapped, bl(startDoc.x - dy * k, startDoc.y + dx * k);
                SetBitmapCorners(*target, tl, tr, bl);
            }
        } else if (ctx.options->fillKind != 0) {
            ApplyGradient(ctx, *target, startDoc, e.snapped);
        }
        ctx.canvas->Refresh();
    }

    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        const bool applied = ctx.options->fillKind == 0 ||
                             ((ctx.options->fillKind == 3 || ctx.options->fillKind == 4) && draggingCorner < 0 && draggingEnd < 0);
        if (moved || applied) ctx.history->EndEdit(); else ctx.history->CancelEdit();
        moved = false;
        target = nullptr;
        draggingCorner = -1;
        ReselectByIds(ctx, {id});
    }

    void Activate(ArtToolContext& ctx) override { OnSelectionChanged(ctx); }

    void OnSelectionChanged(ArtToolContext& ctx) override {
        // A bitmap-filled shape's picture becomes the one the tool paints
        // with, as the colour picker shows a flat fill's colour.
        if (auto sel = SingleSelected(ctx)) {
            // A fractal cloud's seed and graininess, likewise.
            if (const PatternData* pattern = PatternOf(sel->Style.Fill); pattern && pattern->Fractal) {
                if (ctx.options->fractalSeed != pattern->Fractal->Seed ||
                    ctx.options->fractalGraininess != pattern->Fractal->Graininess) {
                    ctx.options->fractalSeed = pattern->Fractal->Seed;
                    ctx.options->fractalGraininess = pattern->Fractal->Graininess;
                    if (ctx.refreshOptions) ctx.refreshOptions();
                }
                return;
            }
            ArtPicture p = ArtBitmapFillPicture(*sel);
            if (p.Valid() && p.source != ctx.options->fillPicture.source) {
                ctx.options->fillPicture = p;
                if (ctx.refreshOptions) ctx.refreshOptions();
            }
        }
    }

    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        auto sel = target ? target : SingleSelected(tctx);
        if (!sel) return;
        Point2Dd a, b;
        if (GradientEnds(*sel, a, b)) {
            const Point2Dd va = v.DocToView(a), vb = v.DocToView(b);
            ctx->SetStrokePaint(Color(30, 100, 220, 220));
            ctx->SetStrokeWidth(1.0);
            ctx->SetLineDash(UCDashPattern());
            ctx->DrawLine(va, vb);
            DrawViewSquare(ctx, va, 8.0, Colors::White, Color(30, 100, 220, 255));
            ctx->SetFillPaint(Colors::White);
            ctx->FillCircle(vb, 4.5);
            ctx->DrawCircle(vb, 4.5);
            return;
        }
        Point2Dd c[3];
        if (!BitmapCorners(*sel, c[0], c[1], c[2])) return;
        // The tile's frame, its corner square (moves it) and the two edge
        // ends (stretch and turn it).
        const Point2Dd tl = v.DocToView(c[0]), tr = v.DocToView(c[1]), bl = v.DocToView(c[2]);
        const Point2Dd br(tr.x + bl.x - tl.x, tr.y + bl.y - tl.y);
        ctx->SetStrokePaint(Color(30, 100, 220, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        ctx->DrawLine(tr, br);
        ctx->DrawLine(br, bl);
        ctx->SetLineDash(UCDashPattern());
        ctx->DrawLine(tl, tr);
        ctx->DrawLine(tl, bl);
        DrawViewSquare(ctx, tl, 8.0, Colors::White, Color(30, 100, 220, 255));
        ctx->SetFillPaint(Colors::White);
        for (const Point2Dd& p : {tr, bl}) {
            ctx->FillCircle(p, 4.5);
            ctx->DrawCircle(p, 4.5);
        }
    }

    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        ArtToolContext* c = &ctx;
        AddIconSwitch(panel, "ac-fill-kind", Tr("Fill type"), OptionIcons(ctx, {"fill", "fill-linear", "fill-radial", "fill-bitmap", "fill-cloud"}),
                    { Tr("Flat"), Tr("Linear"), Tr("Radial"), Tr("Bitmap"), Tr("Fractal cloud") }, o.fillKind,
                    [c](int i) {
                        const auto group = [](int k) { return k >= 3 ? k : 0; };
                        const bool rebuild = group(i) != group(c->options->fillKind);
                        c->options->fillKind = i;
                        if (rebuild && c->refreshOptions) c->refreshOptions();
                    });
        if (o.fillKind == 4) {
            // The cloud: a new one, and how grainy; the selection's fractal
            // fills follow at once, their tiles where they are.
            AddSliderRow(panel, "ac-fill-grain", Tr("Graininess"), 0, 10, o.fractalGraininess, 0.5f, false,
                         [c](float v) {
                             c->options->fractalGraininess = v;
                             RemakeSelectionFractals(*c);
                         });
            AddButtonRow(panel, "ac-fill-seed", {
                {Tr("New cloud"), [c]() {
                    c->options->fractalSeed = c->options->fractalSeed * 1664525u + 1013904223u;
                    if (c->options->fractalSeed == 0) c->options->fractalSeed = 1;
                    RemakeSelectionFractals(*c);
                }},
            });
            AddCaption(panel, "ac-fill-frac-hint", Tr("Fill colour to white; drag to lay it"));
        } else if (o.fillKind == 3) {
            const ArtPicture& p = o.fillPicture;
            AddCaption(panel, "ac-fill-pic", p.Valid()
                ? TrF("Picture: {0} ({1} x {2})", p.name.empty() ? Tr("from the drawing") : p.name, std::to_string(p.width), std::to_string(p.height))
                : Tr("No picture chosen"));
            AddButtonRow(panel, "ac-fill-pick", {
                {Tr("Choose picture..."), [c]() {
                    if (!c->choosePicture) return;
                    c->choosePicture([c](const ArtPicture& picture) {
                        c->options->fillPicture = picture;
                        // The selection takes it at once.
                        if (c->selection && !c->selection->Empty()) {
                            c->history->Record(Tr("Bitmap fill"), [&]() {
                                for (auto& e : c->selection->Elements())
                                    if (e && !IsGroupType(e->Type) && e->Type != VectorElementType::Image) ArtApplyBitmapFill(*e, picture);
                            });
                        }
                        if (c->refreshOptions) c->refreshOptions();
                    });
                }},
            });
            AddButtonRow(panel, "ac-fill-fit", {
                {Tr("Fit to shape"), [c]() { RefitSelection(*c, false); }},
                {Tr("Actual size"), [c]() { RefitSelection(*c, true); }},
            });
            AddCaption(panel, "ac-fill-hint", Tr("Drag across a shape to lay it"));
        } else {
            AddCaption(panel, "ac-fill-cap", Tr("Stops: the Gradient card on the right"));
        }
        AddButtonRow(panel, "ac-fill-ops", {
            {Tr("No fill"), [&ctx]() { if (ctx.selection->Empty()) return; ctx.history->Record(Tr("No Fill"), [&]() { for (auto& e : ctx.selection->Elements()) e->Style.Fill.reset(); }); }},
            {Tr("Flat fill"), [&ctx]() { if (ctx.selection->Empty()) return; ctx.history->Record(Tr("Flat Fill"), [&]() { for (auto& e : ctx.selection->Elements()) e->Style.Fill = ctx.fillColor ? ctx.fillColor() : Colors::Black; }); }},
        });
    }

private:
    static ElementPtr SingleSelected(ArtToolContext& ctx) {
        return ctx.selection && ctx.selection->Count() == 1 ? ctx.selection->First() : nullptr;
    }

    // The selection's fractal fills made again from the tool's seed and
    // graininess, each keeping its tile and colours.
    static void RemakeSelectionFractals(ArtToolContext& ctx) {
        if (!ctx.selection || ctx.selection->Empty()) return;
        std::vector<ElementPtr> targets;
        for (const auto& e : ctx.selection->Elements())
            if (e && e->Style.Fill.has_value())
                if (const PatternData* p = PatternOf(e->Style.Fill); p && p->Fractal) targets.push_back(e);
        if (targets.empty()) return;
        ctx.history->Record(Tr("Fractal fill"), [&]() {
            for (auto& e : targets) {
                auto* p = std::get_if<PatternData>(&*e->Style.Fill);
                FractalParameters fp = *p->Fractal;
                fp.Seed = ctx.options->fractalSeed;
                fp.Graininess = ctx.options->fractalGraininess;
                RemakeFractalFill(*p, fp, e->GetBoundingBox());
            }
        });
        ctx.canvas->Refresh();
    }

    // The selection's bitmap fills laid again: over each shape's box, or at
    // a point a pixel from its corner.
    static void RefitSelection(ArtToolContext& ctx, bool actualSize) {
        if (!ctx.selection || ctx.selection->Empty()) return;
        ctx.history->Record(actualSize ? Tr("Bitmap fill actual size") : Tr("Bitmap fill fit"), [&]() {
            for (auto& e : ctx.selection->Elements()) {
                if (!e) continue;
                ArtPicture p = ArtBitmapFillPicture(*e);
                if (!p.Valid()) continue;
                auto* pattern = std::get_if<PatternData>(&*e->Style.Fill);
                const Rect2Dd b = e->GetBoundingBox();
                if (!actualSize && pattern->Fractal) {
                    // A fractal cloud keeps what it was made from: its tile,
                    // square, over the box.
                    const double side = std::max(1.0, std::max(b.width, b.height));
                    SetPatternTileCorners(*pattern, Point2Dd(b.x, b.y), Point2Dd(b.x + side, b.y), Point2Dd(b.x, b.y + side));
                    continue;
                }
                if (!actualSize) { ArtApplyBitmapFill(*e, p); continue; }
                SetPatternTileCorners(*pattern, Point2Dd(b.x, b.y), Point2Dd(b.x + p.width, b.y), Point2Dd(b.x, b.y + p.height));
            }
        });
        ctx.canvas->Refresh();
    }

    // A bitmap fill's tile corners in document space.
    static bool BitmapCorners(const VectorElement& e, Point2Dd& tl, Point2Dd& tr, Point2Dd& bl) {
        const PatternData* p = PatternOf(e.Style.Fill);
        if (!p || !BitmapFillImage(*p)) return false;
        if (!PatternTileCorners(*p, e.GetBoundingBox(), tl, tr, bl)) return false;
        tl = e.LocalToGlobal(tl); tr = e.LocalToGlobal(tr); bl = e.LocalToGlobal(bl);
        return true;
    }

    static void SetBitmapCorners(VectorElement& e, const Point2Dd& tl, const Point2Dd& tr, const Point2Dd& bl) {
        if (!e.Style.Fill.has_value()) return;
        auto* p = std::get_if<PatternData>(&*e.Style.Fill);
        if (!p) return;
        const Point2Dd ltl = e.GlobalToLocal(tl), ltr = e.GlobalToLocal(tr), lbl = e.GlobalToLocal(bl);
        const double area = (ltr.x - ltl.x) * (lbl.y - ltl.y) - (ltr.y - ltl.y) * (lbl.x - ltl.x);
        if (!(std::fabs(area) > 1e-6)) return;   // a tile with no area draws nothing and cannot be dragged back
        SetPatternTileCorners(*p, ltl, ltr, lbl);
    }

    // The gradient's start and end in document space (linear: start / end;
    // radial: centre / a point on the radius).
    static bool GradientEnds(const VectorElement& e, Point2Dd& a, Point2Dd& b) {
        if (!e.Style.Fill.has_value()) return false;
        auto* g = std::get_if<GradientData>(&*e.Style.Fill);
        if (!g) return false;
        if (auto* l = std::get_if<LinearGradientData>(g)) {
            if (l->Units != GradientUnits::UserSpaceOnUse) return false;
            a = e.LocalToGlobal(l->Start); b = e.LocalToGlobal(l->End);
            return true;
        }
        if (auto* r = std::get_if<RadialGradientData>(g)) {
            if (r->Units != GradientUnits::UserSpaceOnUse) return false;
            a = e.LocalToGlobal(r->Center);
            b = e.LocalToGlobal(Point2Dd(r->Center.x + r->Radius, r->Center.y));
            return true;
        }
        return false;
    }

    static void SetGradientEnds(VectorElement& e, const Point2Dd& a, const Point2Dd& b) {
        auto* g = std::get_if<GradientData>(&*e.Style.Fill);
        if (!g) return;
        const Point2Dd la = e.GlobalToLocal(a), lb = e.GlobalToLocal(b);
        if (auto* l = std::get_if<LinearGradientData>(g)) { l->Start = la; l->End = lb; }
        else if (auto* r = std::get_if<RadialGradientData>(g)) {
            r->Center = la; r->FocalPoint = la;
            r->Radius = static_cast<float>(std::hypot(lb.x - la.x, lb.y - la.y));
        }
    }

    static std::vector<GradientStop> StopsFor(const ArtToolContext& ctx, const VectorElement& e) {
        if (e.Style.Fill.has_value()) {
            if (auto* g = std::get_if<GradientData>(&*e.Style.Fill)) {
                if (auto* l = std::get_if<LinearGradientData>(g)) if (l->Stops.size() >= 2) return l->Stops;
                if (auto* r = std::get_if<RadialGradientData>(g)) if (r->Stops.size() >= 2) return r->Stops;
            }
        }
        const Color c = ctx.fillColor ? ctx.fillColor() : Colors::Black;
        return {{0.0, c}, {1.0, Color(255, 255, 255, 255)}};
    }

    void ApplyGradient(ArtToolContext& ctx, VectorElement& e, const Point2Dd& from, const Point2Dd& to) {
        const auto stops = StopsFor(ctx, e);
        const Point2Dd la = e.GlobalToLocal(from), lb = e.GlobalToLocal(to);
        if (ctx.options->fillKind == 2) {
            RadialGradientData r;
            r.Units = GradientUnits::UserSpaceOnUse;
            r.Center = r.FocalPoint = la;
            r.Radius = static_cast<float>(std::max(1.0, std::hypot(lb.x - la.x, lb.y - la.y)));
            r.Stops = stops;
            e.Style.Fill = GradientData{r};
        } else {
            LinearGradientData l;
            l.Units = GradientUnits::UserSpaceOnUse;
            l.Start = la; l.End = lb;
            l.Stops = stops;
            e.Style.Fill = GradientData{l};
        }
    }

    ElementPtr target;
    int draggingEnd = -1;
    int draggingCorner = -1;   // 0 the tile's top-left (moves it), 1 top-right, 2 bottom-left
    Point2Dd cornersAtPress[3];
    bool moved = false;
    Point2Dd startDoc;
};

// ===========================================================================
// TRANSPARENCY
// ===========================================================================

class TransparencyTool : public ArtTool {
public:
    TransparencyTool() : ArtTool(ArtToolId::Transparency, Tr("Transparency"), "transparency.svg", 'Y',
                                 Tr("Click a shape and drag right for flat transparency, or drag across it for a ramp, a fractal cloud or a picture; the mix is in the options")) {}

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) { target = nullptr; return; }
        target = hit->topLevel ? hit->topLevel : hit->element;
        ctx.selection->Set(target);
        startX = e.view.x;
        startDoc = e.snapped;
        startOpacity = target->Style.Opacity;
        moved = false;
        const int shape = ctx.options->transparencyShape;
        if (shape == 5 && !ctx.options->fillPicture.Valid()) {
            // A picture first: the one chosen here is the Fill tool's too.
            if (ctx.setStatus) ctx.setStatus(Tr("Choose a picture for the transparency first"));
            target = nullptr;
            if (ctx.choosePicture) {
                ArtToolContext* c = &ctx;
                ctx.choosePicture([c](const ArtPicture& picture) {
                    c->options->fillPicture = picture;
                    if (c->refreshOptions) c->refreshOptions();
                });
            }
            return;
        }
        ctx.history->BeginEdit(Tr("Transparency"));
        if (shape >= 4) {
            // A click covers the shape with one tile; a drag lays it.
            const Rect2Dd b = target->GetBoundingBox();
            const ArtPicture& pic = ctx.options->fillPicture;
            const double k = shape == 4 ? 1.0 : static_cast<double>(pic.height) / pic.width;
            const double w = std::max(b.width, k > 0 ? b.height / k : b.height);
            ApplyPicture(ctx, *target, target->LocalToGlobal(Point2Dd(b.x, b.y)), target->LocalToGlobal(Point2Dd(b.x + w, b.y)));
            moved = true;
            ctx.canvas->Refresh();
        }
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target) return;
        moved = true;
        const int shape = ctx.options->transparencyShape;
        if (shape == 0) {
            const float t = std::clamp(startOpacity - static_cast<float>(e.view.x - startX) / 200.0f, 0.0f, 1.0f);
            ApplyFlat(ctx, *target, 1.0f - t);
        } else if (shape >= 4) {
            if (std::hypot(e.snapped.x - startDoc.x, e.snapped.y - startDoc.y) > ctx.canvas->PixelsToDoc(3.0))
                ApplyPicture(ctx, *target, startDoc, e.snapped);
        } else {
            ApplyRamp(ctx, *target, startDoc, e.snapped);
        }
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        if (moved) ctx.history->EndEdit(); else ctx.history->CancelEdit();
        target = nullptr;
        ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1 && ctx.selection->First()) {
            const auto& st = ctx.selection->First()->Style;
            ArtToolOptions& o = *ctx.options;
            if (st.Transparency.has_value()) {
                const TransparencyData& t = *st.Transparency;
                o.transparencyShape = t.IsPicture() ? (t.Picture->Fractal ? 4 : 5) : static_cast<int>(t.Shape);
                o.transparencyMix = static_cast<int>(t.Mix);
                o.transparency = t.IsMasked() ? t.Stops.back().Level * 100.0f : t.Level * 100.0f;
                if (t.IsPicture() && t.Picture->Fractal) {
                    o.fractalSeed = t.Picture->Fractal->Seed;
                    o.fractalGraininess = t.Picture->Fractal->Graininess;
                }
            } else {
                o.transparency = (1.0f - st.Opacity) * 100.0f;
            }
        }
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        auto sel = target ? target : (tctx.selection && tctx.selection->Count() == 1 ? tctx.selection->First() : nullptr);
        if (!sel || !sel->Style.Transparency.has_value() || !sel->Style.Transparency->IsGradient()) return;
        const auto& t = *sel->Style.Transparency;
        const Point2Dd va = v.DocToView(sel->LocalToGlobal(t.Start)), vb = v.DocToView(sel->LocalToGlobal(t.End));
        ctx->SetStrokePaint(Color(120, 120, 130, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern());
        ctx->DrawLine(va, vb);
        DrawViewSquare(ctx, va, 8.0, Colors::White, Color(120, 120, 130, 255));
        ctx->SetFillPaint(Colors::White);
        ctx->FillCircle(vb, 4.5);
        ctx->DrawCircle(vb, 4.5);
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddIconSwitch(panel, "ac-tr-shape", Tr("Shape"), OptionIcons(ctx, {"tr-flat", "fill-linear", "fill-radial", "tr-conical", "fill-cloud", "fill-bitmap"}),
                    { Tr("Flat"), Tr("Linear"), Tr("Radial"), Tr("Conical"), Tr("Fractal cloud"), Tr("Picture") },
                    o.transparencyShape, [&o](int i) { o.transparencyShape = i; });
        AddDropdown(panel, "ac-tr-mix", Tr("Mix"), { Tr("Mix"), Tr("Stained glass"), Tr("Bleach"), Tr("Contrast"), Tr("Saturation"), Tr("Darken"), Tr("Lighten"), Tr("Brightness"), Tr("Luminosity"), Tr("Hue") },
                    o.transparencyMix, [&ctx, &o](int i) {
            o.transparencyMix = i;
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(Tr("Transparency Mix"), [&]() {
                for (auto& e : ctx.selection->Elements()) {
                    if (!e->Style.Transparency.has_value()) {
                        TransparencyData d;
                        d.Shape = TransparencyShape::Flat;
                        d.Level = 1.0f - e->Style.Opacity;
                        e->Style.Opacity = 1.0f;
                        e->Style.Transparency = d;
                    }
                    e->Style.Transparency->Mix = static_cast<TransparencyMix>(i);
                }
            }, true);
            ReselectByIds(ctx, ids);
        });
        AddSliderRow(panel, "ac-tr-amount", Tr("Level"), 0, 100, o.transparency, 1, true, [&ctx, &o](float v) {
            o.transparency = v;
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(Tr("Transparency"), [&]() {
                for (auto& e : ctx.selection->Elements()) {
                    if (e->Style.Transparency.has_value() && e->Style.Transparency->IsMasked())
                        e->Style.Transparency->Stops.back().Level = v / 100.0f;   // the ramp's far end, the picture's light
                    else ApplyFlat(ctx, *e, v / 100.0f);
                }
            }, true);
            ReselectByIds(ctx, ids);
        });
        AddButtonRow(panel, "ac-tr-ops", {
            {Tr("Opaque"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Opaque"), [&]() { for (auto& e : ctx.selection->Elements()) { e->Style.Opacity = 1.0f; e->Style.Transparency.reset(); } });
                ReselectByIds(ctx, ids);
                if (ctx.refreshOptions) ctx.refreshOptions();
            }},
        });
    }
private:
    // A flat level: the normal mix lives in Opacity, any other mix in a
    // flat TransparencyData.
    static void ApplyFlat(ArtToolContext& ctx, VectorElement& e, float level) {
        level = std::clamp(level, 0.0f, 1.0f);
        const int mix = ctx.options->transparencyMix;
        if (mix == 0 && !(e.Style.Transparency.has_value() && e.Style.Transparency->IsMasked())) {
            e.Style.Transparency.reset();
            e.Style.Opacity = 1.0f - level;
            return;
        }
        TransparencyData d;
        d.Shape = TransparencyShape::Flat;
        d.Level = level;
        d.Mix = static_cast<TransparencyMix>(mix);
        e.Style.Opacity = 1.0f;
        e.Style.Transparency = d;
    }
    // A fractal cloud (shape 4) or the chosen picture (5) as the
    // transparency: its top edge from `from` to `to` (document space), its
    // side at a right angle; dark opaque, light at the tool's level.
    static void ApplyPicture(ArtToolContext& ctx, VectorElement& e, const Point2Dd& from, const Point2Dd& to) {
        const bool fractal = ctx.options->transparencyShape == 4;
        const ArtPicture& pic = ctx.options->fillPicture;
        if (!fractal && !pic.Valid()) return;
        const Point2Dd tl = e.GlobalToLocal(from), tr = e.GlobalToLocal(to);
        const double dx = tr.x - tl.x, dy = tr.y - tl.y;
        if (std::hypot(dx, dy) < 1e-6) return;
        const double k = fractal ? 1.0 : static_cast<double>(pic.height) / pic.width;
        const Point2Dd bl(tl.x - dy * k, tl.y + dx * k);
        const float light = ctx.options->transparency > 0 ? std::clamp(ctx.options->transparency / 100.0f, 0.0f, 1.0f) : 1.0f;
        TransparencyData d;
        if (fractal) {
            FractalParameters fp;
            fp.Seed = ctx.options->fractalSeed;
            fp.Graininess = ctx.options->fractalGraininess;
            d = MakeFractalTransparency(fp, 0.0f, light, tl, tr, bl);
        } else {
            d.Shape = TransparencyShape::Picture;
            d.Picture = MakeBitmapFill(pic.source, pic.mimeType, pic.width, pic.height, tl, tr, bl);
            d.Stops = {{0.0, 0.0f}, {1.0, light}};
        }
        d.Mix = static_cast<TransparencyMix>(ctx.options->transparencyMix);
        e.Style.Opacity = 1.0f;
        e.Style.Transparency = d;
    }
    static void ApplyRamp(ArtToolContext& ctx, VectorElement& e, const Point2Dd& from, const Point2Dd& to) {
        TransparencyData d;
        d.Shape = static_cast<TransparencyShape>(std::clamp(ctx.options->transparencyShape, 1, 3));
        d.Mix = static_cast<TransparencyMix>(ctx.options->transparencyMix);
        d.Start = e.GlobalToLocal(from);
        d.End = e.GlobalToLocal(to);
        if (std::hypot(d.End.x - d.Start.x, d.End.y - d.Start.y) < 0.5) d.End = Point2Dd(d.Start.x + 1, d.Start.y);
        const float distant = std::clamp(ctx.options->transparency / 100.0f, 0.0f, 1.0f);
        d.Stops = {{0.0, 0.0f}, {1.0, distant > 0.0f ? distant : 1.0f}};
        e.Style.Opacity = 1.0f;
        e.Style.Transparency = d;
    }
    ElementPtr target;
    int startX = 0;
    Point2Dd startDoc;
    float startOpacity = 1.0f;
    bool moved = false;
};

// ===========================================================================
// SHADOW AND FEATHER
// ===========================================================================

class ShadowTool : public ArtTool {
public:
    ShadowTool() : ArtTool(ArtToolId::Shadow, Tr("Shadow"), "shadow.svg", 'W',
                           Tr("Click a shape for a shadow, then drag to place it; kind, blur and darkness are in the options")) {}

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) { target = nullptr; return; }
        target = hit->topLevel ? hit->topLevel : hit->element;
        ctx.selection->Set(target);
        startDoc = e.doc;
        ctx.history->BeginEdit(Tr("Shadow"));
        if (!target->Effects.Shadow.has_value()) target->Effects.Shadow = FromOptions(*ctx.options);
        startOffset = target->Effects.Shadow->Offset;
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target || !target->Effects.Shadow.has_value()) return;
        target->Effects.Shadow->Offset = Point2Dd(startOffset.x + (e.doc.x - startDoc.x), startOffset.y + (e.doc.y - startDoc.y));
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        ctx.history->EndEdit();
        target = nullptr;
        ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1 && ctx.selection->First() && ctx.selection->First()->Effects.Shadow.has_value()) {
            const auto& sh = *ctx.selection->First()->Effects.Shadow;
            ctx.options->shadowKind = static_cast<int>(sh.Kind);
            ctx.options->shadowBlur = sh.Blur;
            ctx.options->shadowDarkness = sh.Darkness * 100.0f;
        }
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        auto update = [&ctx](const std::string& label, const std::function<void(ShadowEffect&)>& fn) {
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(label, [&]() {
                for (auto& e : ctx.selection->Elements()) {
                    if (!e->Effects.Shadow.has_value()) e->Effects.Shadow = FromOptions(*ctx.options);
                    fn(*e->Effects.Shadow);
                }
            }, true);
            ReselectByIds(ctx, ids);
        };
        AddIconSwitch(panel, "ac-sh-kind", Tr("Kind"), OptionIcons(ctx, {"shadow-wall", "shadow-floor", "shadow-glow"}), { Tr("Wall"), Tr("Floor"), Tr("Glow") }, o.shadowKind, [&o, update](int i) {
            o.shadowKind = i;
            update(Tr("Shadow Kind"), [i](ShadowEffect& s) { s.Kind = static_cast<ShadowKind>(i); });
        });
        AddSliderRow(panel, "ac-sh-blur", Tr("Blur"), 0, 40, o.shadowBlur, 0.5f, false, [&o, update](float v) {
            o.shadowBlur = v;
            update(Tr("Shadow Blur"), [v](ShadowEffect& s) { s.Blur = v; });
        });
        AddSliderRow(panel, "ac-sh-dark", Tr("Darkness"), 0, 100, o.shadowDarkness, 1, true, [&o, update](float v) {
            o.shadowDarkness = v;
            update(Tr("Shadow Darkness"), [v](ShadowEffect& s) { s.Darkness = v / 100.0f; });
        });
        AddButtonRow(panel, "ac-sh-ops", {
            {Tr("Line colour"), [&ctx, update]() {
                const Color c = ctx.lineColor ? ctx.lineColor() : Colors::Black;
                update(Tr("Shadow Colour"), [c](ShadowEffect& s) { s.Colour = Color(c.r, c.g, c.b, 255); });
            }},
            {Tr("Remove"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Remove Shadow"), [&]() { for (auto& e : ctx.selection->Elements()) e->Effects.Shadow.reset(); });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    static ShadowEffect FromOptions(const ArtToolOptions& o) {
        ShadowEffect s;
        s.Kind = static_cast<ShadowKind>(std::clamp(o.shadowKind, 0, 2));
        s.Blur = o.shadowBlur;
        s.Darkness = std::clamp(o.shadowDarkness / 100.0f, 0.0f, 1.0f);
        s.Offset = Point2Dd(4, 4);
        return s;
    }
    ElementPtr target;
    Point2Dd startDoc, startOffset;
};

class FeatherTool : public ArtTool {
public:
    FeatherTool() : ArtTool(ArtToolId::Feather, Tr("Feather"), "feather.svg", 'K',
                            Tr("Click a shape to feather its edges, then drag right for a wider fade")) {}

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) { target = nullptr; return; }
        target = hit->topLevel ? hit->topLevel : hit->element;
        ctx.selection->Set(target);
        startX = e.view.x;
        ctx.history->BeginEdit(Tr("Feather"));
        if (!target->Effects.Feather.has_value()) target->Effects.Feather = FeatherEffect{ctx.options->featherRadius};
        startRadius = target->Effects.Feather->Radius;
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target || !target->Effects.Feather.has_value()) return;
        const float r = std::clamp(startRadius + static_cast<float>(ctx.canvas->PixelsToDoc(e.view.x - startX)), 0.0f, 200.0f);
        target->Effects.Feather->Radius = r;
        ctx.options->featherRadius = r;
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        ctx.history->EndEdit();
        target = nullptr;
        ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1 && ctx.selection->First() && ctx.selection->First()->Effects.Feather.has_value())
            ctx.options->featherRadius = ctx.selection->First()->Effects.Feather->Radius;
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddSliderRow(panel, "ac-fe-radius", Tr("Radius"), 0, 60, o.featherRadius, 0.5f, false, [&ctx, &o](float v) {
            o.featherRadius = v;
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(Tr("Feather"), [&]() { for (auto& e : ctx.selection->Elements()) e->Effects.Feather = FeatherEffect{v}; }, true);
            ReselectByIds(ctx, ids);
        });
        AddButtonRow(panel, "ac-fe-ops", {
            {Tr("Remove"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Remove Feather"), [&]() { for (auto& e : ctx.selection->Elements()) e->Effects.Feather.reset(); });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    ElementPtr target;
    int startX = 0;
    float startRadius = 0;
};

// ===========================================================================
// ZOOM AND PUSH
// ===========================================================================

// ===== CONTOUR =====
// Click a shape for a contour; drag right for an outward width, left for
// an inward one. The colour comes from the line colour when applied.
class ContourTool : public ArtTool {
public:
    ContourTool() : ArtTool(ArtToolId::Contour, Tr("Contour"), "contour.svg", 'C',
                            Tr("Click a shape for a contour; drag right for an outward width, left for inward; steps and colours in the options")) {}

    static ContourEffect FromOptions(const ArtToolContext& ctx) {
        const ArtToolOptions& o = *ctx.options;
        ContourEffect c;
        c.Steps = std::max(1, o.contourSteps);
        c.Width = o.contourWidth;
        c.Blend = static_cast<ColourBlendKind>(std::clamp(o.contourBlend, 0, 3));
        const Color line = ctx.lineColor ? ctx.lineColor() : Colors::Black;
        c.Colour = Color(line.r, line.g, line.b, 255);
        return c;
    }
    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) { target = nullptr; return; }
        target = hit->topLevel ? hit->topLevel : hit->element;
        ctx.selection->Set(target);
        startX = e.view.x;
        ctx.history->BeginEdit(Tr("Contour"));
        if (!target->Effects.Contour.has_value()) target->Effects.Contour = FromOptions(ctx);
        startWidth = target->Effects.Contour->Width;
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target || !target->Effects.Contour.has_value()) return;
        const float w = std::clamp(startWidth + static_cast<float>(ctx.canvas->PixelsToDoc(e.view.x - startX)), -200.0f, 200.0f);
        target->Effects.Contour->Width = w;
        ctx.options->contourWidth = w;
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        ctx.history->EndEdit();
        target = nullptr;
        ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1 && ctx.selection->First() && ctx.selection->First()->Effects.Contour.has_value()) {
            const auto& c = *ctx.selection->First()->Effects.Contour;
            ctx.options->contourSteps = c.Steps;
            ctx.options->contourWidth = c.Width;
            ctx.options->contourBlend = static_cast<int>(c.Blend);
        }
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        auto update = [&ctx](const std::string& label, const std::function<void(ContourEffect&)>& fn) {
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(label, [&]() {
                for (auto& e : ctx.selection->Elements()) {
                    if (!e->Effects.Contour.has_value()) e->Effects.Contour = FromOptions(ctx);
                    fn(*e->Effects.Contour);
                }
            }, true);
            ReselectByIds(ctx, ids);
        };
        AddSliderRow(panel, "ac-co-steps", Tr("Steps"), 1, 30, static_cast<float>(o.contourSteps), 1, true, [&o, update](float v) {
            o.contourSteps = static_cast<int>(std::lround(v));
            update(Tr("Contour Steps"), [v](ContourEffect& c) { c.Steps = static_cast<int>(std::lround(v)); });
        });
        AddSliderRow(panel, "ac-co-width", Tr("Width"), -60, 60, o.contourWidth, 0.5f, false, [&o, update](float v) {
            o.contourWidth = v;
            update(Tr("Contour Width"), [v](ContourEffect& c) { c.Width = v; });
        });
        AddPictureDropdown(panel, "ac-co-blend", Tr("Colours"), ColourBlendNames(), ArtOptionPreviews::ColourBlends(), o.contourBlend, [&o, update](int i) {
            o.contourBlend = i;
            update(Tr("Contour Colours"), [i](ContourEffect& c) { c.Blend = static_cast<ColourBlendKind>(i); });
        }, ArtOptionPreviews::kTileWidth, false);
        AddButtonRow(panel, "ac-co-ops", {
            {Tr("Line colour"), [&ctx, update]() {
                const Color c = ctx.lineColor ? ctx.lineColor() : Colors::Black;
                update(Tr("Contour Colour"), [c](ContourEffect& e) { e.Colour = Color(c.r, c.g, c.b, 255); });
            }},
            {Tr("Fill colour"), [&ctx, update]() {
                const Color c = ctx.fillColor ? ctx.fillColor() : Colors::White;
                update(Tr("Contour Colour"), [c](ContourEffect& e) { e.Colour = Color(c.r, c.g, c.b, 255); });
            }},
            {Tr("Remove"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Remove Contour"), [&]() { for (auto& e : ctx.selection->Elements()) e->Effects.Contour.reset(); });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    ElementPtr target;
    int startX = 0;
    float startWidth = 0;
};

// ===== BEVEL =====
// Click a shape for a bevel; drag right for a wider rim.
class BevelTool : public ArtTool {
public:
    BevelTool() : ArtTool(ArtToolId::Bevel, Tr("Bevel"), "bevel.svg", 'J',
                          Tr("Click a shape for a bevel, drag right for a wider rim; profile, light and contrast in the options")) {}

    static BevelEffect FromOptions(const ArtToolOptions& o) {
        BevelEffect b;
        b.Kind = static_cast<BevelKind>(std::clamp(o.bevelKind, 0, BevelKindCount - 1));
        b.Indent = o.bevelIndent;
        b.LightAngle = o.bevelLight;
        b.Tilt = o.bevelTilt;
        b.Contrast = o.bevelContrast / 100.0f;
        b.Outer = o.bevelOuter;
        return b;
    }
    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) { target = nullptr; return; }
        target = hit->topLevel ? hit->topLevel : hit->element;
        ctx.selection->Set(target);
        startX = e.view.x;
        ctx.history->BeginEdit(Tr("Bevel"));
        if (!target->Effects.Bevel.has_value()) target->Effects.Bevel = FromOptions(*ctx.options);
        startIndent = target->Effects.Bevel->Indent;
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!target || !target->Effects.Bevel.has_value()) return;
        const float w = std::clamp(startIndent + static_cast<float>(ctx.canvas->PixelsToDoc(e.view.x - startX)), 0.5f, 100.0f);
        target->Effects.Bevel->Indent = w;
        ctx.options->bevelIndent = w;
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!target) return;
        const std::string id = target->Id;
        ctx.history->EndEdit();
        target = nullptr;
        ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1 && ctx.selection->First() && ctx.selection->First()->Effects.Bevel.has_value()) {
            const auto& b = *ctx.selection->First()->Effects.Bevel;
            ctx.options->bevelKind = static_cast<int>(b.Kind);
            ctx.options->bevelIndent = b.Indent;
            ctx.options->bevelLight = b.LightAngle;
            ctx.options->bevelTilt = b.Tilt;
            ctx.options->bevelContrast = b.Contrast * 100.0f;
            ctx.options->bevelOuter = b.Outer;
        }
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        auto update = [&ctx](const std::string& label, const std::function<void(BevelEffect&)>& fn) {
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(label, [&]() {
                for (auto& e : ctx.selection->Elements()) {
                    if (!e->Effects.Bevel.has_value()) e->Effects.Bevel = FromOptions(*ctx.options);
                    fn(*e->Effects.Bevel);
                }
            }, true);
            ReselectByIds(ctx, ids);
        };
        AddPictureDropdown(panel, "ac-bv-kind", Tr("Profile"), BevelKindNames(), ArtOptionPreviews::Bevels(), o.bevelKind, [&o, update](int i) {
            o.bevelKind = i;
            update(Tr("Bevel Profile"), [i](BevelEffect& b) { b.Kind = static_cast<BevelKind>(i); });
        }, ArtOptionPreviews::kTileWidth, false, true);
        AddSliderRow(panel, "ac-bv-indent", Tr("Width"), 0.5f, 60, o.bevelIndent, 0.5f, false, [&o, update](float v) {
            o.bevelIndent = v;
            update(Tr("Bevel Width"), [v](BevelEffect& b) { b.Indent = v; });
        });
        AddSliderRow(panel, "ac-bv-light", Tr("Light"), 0, 360, o.bevelLight, 5, true, [&o, update](float v) {
            o.bevelLight = v;
            update(Tr("Bevel Light"), [v](BevelEffect& b) { b.LightAngle = v; });
        });
        AddSliderRow(panel, "ac-bv-tilt", Tr("Tilt"), 5, 85, o.bevelTilt, 5, true, [&o, update](float v) {
            o.bevelTilt = v;
            update(Tr("Bevel Tilt"), [v](BevelEffect& b) { b.Tilt = v; });
        });
        AddSliderRow(panel, "ac-bv-contrast", Tr("Contrast"), 0, 100, o.bevelContrast, 1, true, [&o, update](float v) {
            o.bevelContrast = v;
            update(Tr("Bevel Contrast"), [v](BevelEffect& b) { b.Contrast = v / 100.0f; });
        });
        AddIconToggles(panel, "ac-bv-outer", "", {
            { OptionIcon(ctx, "bevel-outer"), Tr("Outer bevel"), o.bevelOuter, [&o, update](bool on) {
                o.bevelOuter = on;
                update(Tr("Bevel Side"), [on](BevelEffect& b) { b.Outer = on; });
            } },
        });
        AddButtonRow(panel, "ac-bv-ops", {
            {Tr("Remove"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Remove Bevel"), [&]() { for (auto& e : ctx.selection->Elements()) e->Effects.Bevel.reset(); });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    ElementPtr target;
    int startX = 0;
    float startIndent = 0;
};

// ===== BLEND =====
// Drag from one shape to another to blend them; dragging from or onto a
// blend adds the other shape to it.
class BlendTool : public ArtTool {
public:
    BlendTool() : ArtTool(ArtToolId::Blend, Tr("Blend"), "blend.svg", 'B',
                          Tr("Drag from one shape to another to blend them; steps and colours in the options")) {}

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        from = (hit && hit->element) ? (hit->topLevel ? hit->topLevel : hit->element) : nullptr;
        if (from) ctx.selection->Set(from);
        start = current = e.doc;
        dragging = from != nullptr;
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!dragging) return;
        current = e.doc;
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!dragging) return;
        dragging = false;
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        ElementPtr to = (hit && hit->element) ? (hit->topLevel ? hit->topLevel : hit->element) : nullptr;
        if (!from || !to || from == to) { from = nullptr; ctx.canvas->Refresh(); return; }
        std::string id;
        ctx.history->Record(Tr("Blend"), [&]() {
            auto fromBlend = std::dynamic_pointer_cast<VectorBlend>(from);
            auto toBlend = std::dynamic_pointer_cast<VectorBlend>(to);
            if (fromBlend && !toBlend) {
                ReparentElement(to, fromBlend, static_cast<int>(fromBlend->Children.size()));
                id = fromBlend->Id;
            } else if (toBlend && !fromBlend) {
                ReparentElement(from, toBlend, 0);
                id = toBlend->Id;
            } else if (!fromBlend && !toBlend) {
                auto parent = ParentOf(to);
                if (!parent) return;
                const auto ordered = SortByDrawingOrder({from, to});
                const int index = IndexInParent(ordered.back());
                auto blend = std::make_shared<VectorBlend>();
                blend->Id = GenerateId("blend");
                blend->Steps = std::max(0, ctx.options->blendSteps);
                blend->ColourEffect = static_cast<ColourBlendKind>(std::clamp(ctx.options->blendColour, 0, 3));
                WrapInContainer(blend, parent, index, {from, to});
                id = blend->Id;
            }
        });
        from = nullptr;
        if (!id.empty()) ReselectByIds(ctx, {id});
        if (ctx.refreshOptions) ctx.refreshOptions();
        ctx.canvas->Refresh();
    }
    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!dragging) return;
        const Point2Dd a = v.DocToView(start), b = v.DocToView(current);
        ctx->SetStrokePaint(Color(120, 120, 130, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern());
        ctx->DrawLine(a, b);
        DrawViewSquare(ctx, a, 8.0, Colors::White, Color(120, 120, 130, 255));
        DrawViewSquare(ctx, b, 8.0, Colors::White, Color(120, 120, 130, 255));
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1)
            if (auto b = std::dynamic_pointer_cast<VectorBlend>(ctx.selection->First())) {
                ctx.options->blendSteps = b->Steps;
                ctx.options->blendColour = static_cast<int>(b->ColourEffect);
            }
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        auto update = [&ctx](const std::string& label, const std::function<void(VectorBlend&)>& fn) {
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(label, [&]() {
                for (auto& e : ctx.selection->Elements())
                    if (auto b = std::dynamic_pointer_cast<VectorBlend>(e)) fn(*b);
            }, true);
            ReselectByIds(ctx, ids);
        };
        AddSliderRow(panel, "ac-bl-steps", Tr("Steps"), 0, 50, static_cast<float>(o.blendSteps), 1, true, [&o, update](float v) {
            o.blendSteps = static_cast<int>(std::lround(v));
            update(Tr("Blend Steps"), [v](VectorBlend& b) { b.Steps = static_cast<int>(std::lround(v)); });
        });
        AddPictureDropdown(panel, "ac-bl-colour", Tr("Colours"), ColourBlendNames(), ArtOptionPreviews::ColourBlends(), o.blendColour, [&o, update](int i) {
            o.blendColour = i;
            update(Tr("Blend Colours"), [i](VectorBlend& b) { b.ColourEffect = static_cast<ColourBlendKind>(i); });
        }, ArtOptionPreviews::kTileWidth, false);
        AddButtonRow(panel, "ac-bl-ops", {
            {Tr("Remove blend"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                std::vector<std::string> ids;
                ctx.history->Record(Tr("Remove Blend"), [&]() {
                    for (auto& e : UngroupElements(ctx.selection->Elements())) ids.push_back(e->Id);
                });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    ElementPtr from;
    Point2Dd start, current;
    bool dragging = false;
};

// ===== MOULD =====
// Click a shape to put it in a mould (an envelope or a perspective, as the
// options say) and drag the mould's corner and curve handles.
class MouldTool : public ArtTool {
public:
    MouldTool() : ArtTool(ArtToolId::Mould, Tr("Mould"), "mould.svg", 'M',
                          Tr("Click a shape to mould it, then drag the corners (and an envelope's curve handles); kind in the options")) {}

    // A handle: corner k (0..3) or control point c (0..7: side c/2, its
    // first or second control).
    struct Handle { bool corner; int index; Point2Dd doc; };

    std::vector<Handle> Handles(const std::shared_ptr<VectorMould>& m) const {
        std::vector<Handle> out;
        std::vector<PathCommand> sides;
        Point2Dd corners[4];
        if (!MouldSides(m->Shape, sides, corners)) return out;
        for (int i = 0; i < 4; ++i) out.push_back({true, i, m->LocalToGlobal(corners[i])});
        if (m->Kind == MouldKind::Envelope)
            for (int sd = 0; sd < 4; ++sd)
                if (sides[sd].Type == PathCommandType::CurveTo && sides[sd].Parameters.size() >= 6) {
                    out.push_back({false, sd * 2, m->LocalToGlobal(Point2Dd(sides[sd].Parameters[0], sides[sd].Parameters[1]))});
                    out.push_back({false, sd * 2 + 1, m->LocalToGlobal(Point2Dd(sides[sd].Parameters[2], sides[sd].Parameters[3]))});
                }
        return out;
    }
    // The shape's four sides and their start corners (MoveTo + four
    // segments, a ClosePath standing in for a missing last side).
    static bool MouldSides(const PathData& shape, std::vector<PathCommand>& sides, Point2Dd corners[4]) {
        sides.clear();
        std::vector<Point2Dd> starts;
        Point2Dd cur(0, 0), start(0, 0);
        for (const auto& c : shape.commands) {
            const auto& p = c.Parameters;
            if (c.Type == PathCommandType::MoveTo && p.size() >= 2 && sides.empty()) cur = start = Point2Dd(p[0], p[1]);
            else if (c.Type == PathCommandType::LineTo && p.size() >= 2 && sides.size() < 4) { starts.push_back(cur); sides.push_back(c); cur = Point2Dd(p[0], p[1]); }
            else if (c.Type == PathCommandType::CurveTo && p.size() >= 6 && sides.size() < 4) { starts.push_back(cur); sides.push_back(c); cur = Point2Dd(p[4], p[5]); }
            else if (c.Type == PathCommandType::ClosePath && sides.size() == 3) {
                PathCommand l; l.Type = PathCommandType::LineTo; l.Parameters = {static_cast<float>(start.x), static_cast<float>(start.y)};
                starts.push_back(cur); sides.push_back(l); cur = start;
            }
        }
        if (sides.size() != 4) return false;
        for (int i = 0; i < 4; ++i) corners[i] = starts[i];
        return true;
    }
    static PathData ShapeOf(const std::vector<PathCommand>& sides, const Point2Dd corners[4]) {
        PathData out;
        PathCommand m; m.Type = PathCommandType::MoveTo;
        m.Parameters = {static_cast<float>(corners[0].x), static_cast<float>(corners[0].y)};
        out.commands.push_back(m);
        for (const auto& s : sides) out.commands.push_back(s);
        PathCommand z; z.Type = PathCommandType::ClosePath;
        out.commands.push_back(z);
        out.Closed = true;
        return out;
    }
    // Moves a handle in the mould's space: a corner drags its two
    // neighbouring controls with it.
    static void MoveHandle(VectorMould& m, const Handle& h, const Point2Dd& to) {
        std::vector<PathCommand> sides;
        Point2Dd corners[4];
        if (!MouldSides(m.Shape, sides, corners)) return;
        auto endOf = [](PathCommand& s) -> float* { return s.Type == PathCommandType::CurveTo ? &s.Parameters[4] : &s.Parameters[0]; };
        if (h.corner) {
            const int k = h.index;
            const Point2Dd d(to.x - corners[k].x, to.y - corners[k].y);
            corners[k] = to;
            float* e = endOf(sides[(k + 3) % 4]);
            e[0] = static_cast<float>(to.x); e[1] = static_cast<float>(to.y);
            if (sides[k].Type == PathCommandType::CurveTo) { sides[k].Parameters[0] += static_cast<float>(d.x); sides[k].Parameters[1] += static_cast<float>(d.y); }
            PathCommand& prev = sides[(k + 3) % 4];
            if (prev.Type == PathCommandType::CurveTo) { prev.Parameters[2] += static_cast<float>(d.x); prev.Parameters[3] += static_cast<float>(d.y); }
        } else {
            PathCommand& s = sides[h.index / 2];
            if (s.Type != PathCommandType::CurveTo) return;
            const int base = (h.index % 2) * 2;
            s.Parameters[base] = static_cast<float>(to.x);
            s.Parameters[base + 1] = static_cast<float>(to.y);
        }
        m.Shape = ShapeOf(sides, corners);
    }

    void OnPress(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        active = nullptr;
        // A handle of the selected mould?
        if (ctx.selection && ctx.selection->Count() == 1)
            if (auto m = std::dynamic_pointer_cast<VectorMould>(ctx.selection->First())) {
                const double tol = ctx.canvas->PixelsToDoc(6.0);
                for (const Handle& h : Handles(m))
                    if (std::hypot(h.doc.x - e.doc.x, h.doc.y - e.doc.y) <= tol) {
                        active = m;
                        handle = h;
                        ctx.history->BeginEdit(Tr("Mould Shape"));
                        return;
                    }
            }
        auto hit = ctx.canvas->HitTest(e.doc, 4.0);
        if (!hit || !hit->element) return;
        ElementPtr el = hit->topLevel ? hit->topLevel : hit->element;
        if (auto m = std::dynamic_pointer_cast<VectorMould>(el)) { ctx.selection->Set(m); ctx.canvas->Refresh(); return; }
        // Wrap the shape (or the whole selection it belongs to) in a mould.
        std::vector<ElementPtr> members = ctx.selection && ctx.selection->Contains(el) ? ctx.selection->Elements() : std::vector<ElementPtr>{el};
        std::string id;
        ctx.history->Record(Tr("Mould"), [&]() {
            const auto ordered = SortByDrawingOrder(members);
            auto parent = ParentOf(ordered.back());
            if (!parent) return;
            Rect2Dd bounds{0, 0, 0, 0};
            for (const auto& m : ordered) {
                const Rect2Dd b = m->GetBoundingBox();
                if (bounds.width <= 0 && bounds.height <= 0) bounds = b;
                else {
                    const double x0 = std::min(bounds.x, b.x), y0 = std::min(bounds.y, b.y);
                    const double x1 = std::max(bounds.x + bounds.width, b.x + b.width), y1 = std::max(bounds.y + bounds.height, b.y + b.height);
                    bounds = Rect2Dd(x0, y0, x1 - x0, y1 - y0);
                }
            }
            auto mould = std::make_shared<VectorMould>();
            mould->Id = GenerateId("mould");
            mould->Kind = ctx.options->mouldKind == 1 ? MouldKind::Perspective : MouldKind::Envelope;
            mould->Shape = VectorMould::IdentityShape(mould->Kind, bounds);
            mould->SourceBounds = bounds;
            WrapInContainer(mould, parent, IndexInParent(ordered.back()), ordered);
            id = mould->Id;
        });
        if (!id.empty()) ReselectByIds(ctx, {id});
        ctx.canvas->Refresh();
    }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        if (!active) return;
        MoveHandle(*active, handle, active->GlobalToLocal(e.snapped));
        handle.doc = e.snapped;
        ctx.canvas->Refresh();
    }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent&) override {
        if (!active) return;
        const std::string id = active->Id;
        ctx.history->EndEdit();
        active = nullptr;
        ReselectByIds(ctx, {id});
    }
    void DrawOverlay(ArtToolContext& tctx, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!tctx.selection || tctx.selection->Count() != 1) return;
        auto m = std::dynamic_pointer_cast<VectorMould>(tctx.selection->First());
        if (!m) return;
        std::vector<PathCommand> sides;
        Point2Dd corners[4];
        if (!MouldSides(m->Shape, sides, corners)) return;
        ctx->SetStrokePaint(Color(120, 120, 130, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern());
        // The shape's outline, flattened.
        PathData shape = m->Shape;
        for (const FlatSubpath& sub : FlattenPathData(shape)) {
            for (size_t i = 1; i < sub.Points.size(); ++i)
                ctx->DrawLine(v.DocToView(m->LocalToGlobal(sub.Points[i - 1])), v.DocToView(m->LocalToGlobal(sub.Points[i])));
            if (sub.Closed && sub.Points.size() > 1)
                ctx->DrawLine(v.DocToView(m->LocalToGlobal(sub.Points.back())), v.DocToView(m->LocalToGlobal(sub.Points.front())));
        }
        const auto handles = Handles(m);
        for (const Handle& h : handles) {
            const Point2Dd p = v.DocToView(h.doc);
            if (h.corner) DrawViewSquare(ctx, p, 8.0, Colors::White, Color(120, 120, 130, 255));
            else {
                // A control point, joined to its corner.
                const int sd = h.index / 2;
                const Point2Dd corner = m->LocalToGlobal(corners[(h.index % 2 == 0) ? sd : (sd + 1) % 4]);
                ctx->DrawLine(p, v.DocToView(corner));
                ctx->SetFillPaint(Colors::White);
                ctx->FillCircle(p, 4.0);
                ctx->DrawCircle(p, 4.0);
            }
        }
    }
    void OnSelectionChanged(ArtToolContext& ctx) override {
        if (ctx.selection && ctx.selection->Count() == 1)
            if (auto m = std::dynamic_pointer_cast<VectorMould>(ctx.selection->First()))
                ctx.options->mouldKind = m->Kind == MouldKind::Perspective ? 1 : 0;
        if (ctx.refreshOptions) ctx.refreshOptions();
    }
    void BuildOptions(ArtToolContext& ctx, UltraCanvasContainer& panel, const std::function<void()>&) override {
        ArtToolOptions& o = *ctx.options;
        AddIconSwitch(panel, "ac-mo-kind", Tr("Kind"), OptionIcons(ctx, {"mould-envelope", "mould-perspective"}), { Tr("Envelope"), Tr("Perspective") }, o.mouldKind, [&ctx, &o](int i) {
            o.mouldKind = i;
            if (ctx.selection->Empty()) return;
            auto ids = ctx.selection->Ids();
            ctx.history->Record(Tr("Mould Kind"), [&]() {
                for (auto& e : ctx.selection->Elements())
                    if (auto m = std::dynamic_pointer_cast<VectorMould>(e)) {
                        m->Kind = i == 1 ? MouldKind::Perspective : MouldKind::Envelope;
                        Point2Dd corners[4];
                        if (m->ShapeCorners(corners)) {
                            // Keep the corners, straighten or curve the sides.
                            PathData shape;
                            PathCommand mv; mv.Type = PathCommandType::MoveTo;
                            mv.Parameters = {static_cast<float>(corners[0].x), static_cast<float>(corners[0].y)};
                            shape.commands.push_back(mv);
                            for (int k = 0; k < 4; ++k) {
                                const Point2Dd& a = corners[k];
                                const Point2Dd& z = corners[(k + 1) % 4];
                                PathCommand c;
                                if (m->Kind == MouldKind::Envelope) {
                                    c.Type = PathCommandType::CurveTo;
                                    c.Parameters = {static_cast<float>(a.x + (z.x - a.x) / 3), static_cast<float>(a.y + (z.y - a.y) / 3),
                                                    static_cast<float>(a.x + 2 * (z.x - a.x) / 3), static_cast<float>(a.y + 2 * (z.y - a.y) / 3),
                                                    static_cast<float>(z.x), static_cast<float>(z.y)};
                                } else {
                                    c.Type = PathCommandType::LineTo;
                                    c.Parameters = {static_cast<float>(z.x), static_cast<float>(z.y)};
                                }
                                shape.commands.push_back(c);
                            }
                            PathCommand cl; cl.Type = PathCommandType::ClosePath;
                            shape.commands.push_back(cl);
                            shape.Closed = true;
                            m->Shape = shape;
                        }
                    }
            });
            ReselectByIds(ctx, ids);
        });
        AddButtonRow(panel, "ac-mo-ops", {
            {Tr("Reset shape"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                auto ids = ctx.selection->Ids();
                ctx.history->Record(Tr("Reset Mould"), [&]() {
                    for (auto& e : ctx.selection->Elements())
                        if (auto m = std::dynamic_pointer_cast<VectorMould>(e))
                            m->Shape = VectorMould::IdentityShape(m->Kind, m->EffectiveSourceBounds());
                });
                ReselectByIds(ctx, ids);
            }},
            {Tr("Remove mould"), [&ctx]() {
                if (ctx.selection->Empty()) return;
                std::vector<std::string> ids;
                ctx.history->Record(Tr("Remove Mould"), [&]() {
                    for (auto& e : UngroupElements(ctx.selection->Elements())) ids.push_back(e->Id);
                });
                ReselectByIds(ctx, ids);
            }},
        });
    }
private:
    std::shared_ptr<VectorMould> active;
    Handle handle{true, 0, Point2Dd(0, 0)};
};

class ZoomTool : public ArtTool {
public:
    ZoomTool() : ArtTool(ArtToolId::Zoom, Tr("Zoom"), "zoom.svg", 'Z', Tr("Click to zoom in, shift-click to zoom out, drag a rectangle to zoom to it")) {}
    UCMouseCursor Cursor() const override { return UCMouseCursor::LookingGlass; }
    void OnPress(ArtToolContext&, const VectorPointerEvent& e) override { start = e.doc; current = start; startView = e.view; dragging = true; }
    void OnDrag(ArtToolContext& ctx, const VectorPointerEvent& e) override { current = e.doc; ctx.canvas->Refresh(); }
    void OnRelease(ArtToolContext& ctx, const VectorPointerEvent& e) override {
        dragging = false;
        const Rect2Dd r = DragRect(start, e.doc, false, false);
        if (r.width > ctx.canvas->PixelsToDoc(6) && r.height > ctx.canvas->PixelsToDoc(6)) ctx.canvas->ZoomToRect(r, 12.0);
        else if (e.shift || e.button == UCMouseButton::Right) ctx.canvas->SetZoomAt(ctx.canvas->GetZoom() / 1.5, startView);
        else ctx.canvas->SetZoomAt(ctx.canvas->GetZoom() * 1.5, startView);
        ctx.canvas->Refresh();
    }
    void DrawOverlay(ArtToolContext&, IRenderContext* ctx, const VectorViewTransform& v) override {
        if (!dragging) return;
        ctx->SetStrokePaint(Color(30, 100, 220, 220));
        ctx->SetStrokeWidth(1.0);
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}, 0.0));
        ctx->DrawRectangle(v.DocToView(DragRect(start, current, false, false)));
        ctx->SetLineDash(UCDashPattern());
    }
private:
    Point2Dd start, current;
    Point2Di startView;
    bool dragging = false;
};

class PushTool : public ArtTool {
public:
    PushTool() : ArtTool(ArtToolId::Push, Tr("Push"), "push.svg", 'H', Tr("Drag to move the view (or hold space with any tool)")) {}
    UCMouseCursor Cursor() const override { return UCMouseCursor::Hand; }
    void Activate(ArtToolContext& ctx) override { ctx.canvas->SetPanMode(true); }
    void Deactivate(ArtToolContext& ctx) override { ctx.canvas->SetPanMode(false); }
};

} // namespace

// ===========================================================================
// FACTORY
// ===========================================================================

std::vector<std::unique_ptr<ArtTool>> CreateArtTools() {
    std::vector<std::unique_ptr<ArtTool>> tools;
    tools.push_back(std::make_unique<SelectorTool>());
    tools.push_back(std::make_unique<ShapeEditorTool>());
    tools.push_back(std::make_unique<PenTool>());
    tools.push_back(std::make_unique<FreehandTool>());
    tools.push_back(std::make_unique<LineTool>());
    tools.push_back(std::make_unique<RectangleTool>());
    tools.push_back(std::make_unique<EllipseTool>());
    tools.push_back(std::make_unique<QuickShapeTool>());
    tools.push_back(std::make_unique<SpiralTool>());
    tools.push_back(std::make_unique<WaveTool>());
    tools.push_back(std::make_unique<BubbleTool>());
    tools.push_back(std::make_unique<CropTool>());
    tools.push_back(std::make_unique<TextTool>());
    tools.push_back(std::make_unique<FillTool>());
    tools.push_back(std::make_unique<TransparencyTool>());
    tools.push_back(std::make_unique<ShadowTool>());
    tools.push_back(std::make_unique<FeatherTool>());
    tools.push_back(std::make_unique<ContourTool>());
    tools.push_back(std::make_unique<BevelTool>());
    tools.push_back(std::make_unique<BlendTool>());
    tools.push_back(std::make_unique<MouldTool>());
    tools.push_back(std::make_unique<ZoomTool>());
    tools.push_back(std::make_unique<PushTool>());
    return tools;
}

} // namespace UltraCanvas

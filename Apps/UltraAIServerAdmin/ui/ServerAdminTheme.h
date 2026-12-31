// Apps/UltraAIServerAdmin/ui/ServerAdminTheme.h
// UltraAI ServerAdmin's colours, sizes and the few helpers every page uses: a
// wrapping text, a heading, a caption, a styled button, a row, a column, a
// surface, a labelled field and a table. Nothing here paints; the elements
// do. (The same look as UltraStoreAdmin's AdminTheme.h, so the two admin
// tools read alike.)
// Version: 0.2.1 - the corners are the theme's
// Version: 0.2.0 - a dark look: each colour is a function (PageBackground(), TextSecondary() ...) - the
//                  design's under a light look, the theme's role under a dark one - and every element
//                  styled here is styled again when the look changes
// Version: 0.1.0
// Author: UltraAI Module
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListSelection.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAIServerAdmin::Ui::Theme {

// ---------------------------------------------------------------------------
// Colour
// ---------------------------------------------------------------------------
// The light look is this tool's own design; the dark one is the framework
// theme's roles (UltraCanvasTheme.h), so the surfaces here and the elements
// that style themselves (fields, lists, the sidebar) are one dark look. Which
// of the two is the desktop's, Appearance.conf's over it, or the look chosen
// for this program alone (Connection > Display > Theme). Each colour is a
// function read when an element is styled, and handed over uncalled where an
// element is to keep it (a Tone): UltraCanvasThemeFollow calls it again when
// the look changes, so an open window turns dark or light at once.
using Tone = UltraCanvas::UltraCanvasThemeFollow::Tone;

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline bool Dark() { return UltraCanvas::UltraCanvasTheme::Current().dark; }
// The design's colour under a light look, the theme's role under a dark one.
inline UltraCanvas::Color Look(const UltraCanvas::Color& light, UltraCanvas::Color UltraCanvas::ThemeRoles::* dark) {
    return Dark() ? Roles().*dark : light;
}
// A colour moved toward white (by > 0) or black (by < 0).
inline UltraCanvas::Color Shade(const UltraCanvas::Color& c, int by) {
    auto step = [by](uint8_t v) { return static_cast<uint8_t>(std::max(0, std::min(255, static_cast<int>(v) + by))); };
    return UltraCanvas::Color(step(c.r), step(c.g), step(c.b), c.a);
}
// The text that reads on a filled surface: white, or a near-black ink where
// white does not reach 4.5:1 (the lighter red of a dark look).
inline UltraCanvas::Color InkOn(const UltraCanvas::Color& fill) {
    const UltraCanvas::Color white(255, 255, 255, 255);
    return UltraCanvas::UltraCanvasTheme::Contrast(white, fill) >= 4.5 ? white : UltraCanvas::Color(16, 20, 28, 255);
}

inline UltraCanvas::Color PageBackground() { return Look({245, 246, 248}, &UltraCanvas::ThemeRoles::ground); }
inline UltraCanvas::Color Panel()          { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::panel); }
inline UltraCanvas::Color Border()         { return Look({226, 229, 234}, &UltraCanvas::ThemeRoles::line); }
inline UltraCanvas::Color ControlBorder()  { return Look({226, 229, 234}, &UltraCanvas::ThemeRoles::lineStrong); }
inline UltraCanvas::Color TextPrimary()    { return Look({ 24,  28,  35}, &UltraCanvas::ThemeRoles::ink); }
inline UltraCanvas::Color TextSecondary()  { return Look({104, 112, 125}, &UltraCanvas::ThemeRoles::inkMuted); }
inline UltraCanvas::Color TextMuted()      { return Look({142, 150, 163}, &UltraCanvas::ThemeRoles::inkFaint); }
inline UltraCanvas::Color Accent()         { return Look({ 37,  99, 235}, &UltraCanvas::ThemeRoles::accent); }
inline UltraCanvas::Color AccentHover()    { return Look({ 29,  78, 216}, &UltraCanvas::ThemeRoles::accentHover); }
inline UltraCanvas::Color AccentPressed()  { return Dark() ? Shade(Roles().accentHover, 20) : UltraCanvas::Color(30, 64, 175); }
inline UltraCanvas::Color OnAccent()       { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::onAccent); }
inline UltraCanvas::Color RowHover()       { return Look({243, 245, 248}, &UltraCanvas::ThemeRoles::hover); }
inline UltraCanvas::Color RowSelected()    { return Look({226, 236, 253}, &UltraCanvas::ThemeRoles::accentSoft); }
inline UltraCanvas::Color Danger()         { return Look({220,  38,  38}, &UltraCanvas::ThemeRoles::danger); }
inline UltraCanvas::Color DangerHover()    { return Dark() ? Shade(Roles().danger, 18) : UltraCanvas::Color(185, 28, 28); }
inline UltraCanvas::Color DangerPressed()  { return Dark() ? Shade(Roles().danger, -24) : UltraCanvas::Color(153, 27, 27); }
inline UltraCanvas::Color OnDanger()       { return Dark() ? InkOn(Roles().danger) : UltraCanvas::Color(255, 255, 255); }
// A filled button that cannot be pressed: the design's pale tint, or the
// fill most of the way to the dark panel.
inline UltraCanvas::Color Faded(const UltraCanvas::Color& fill, const UltraCanvas::Color& lightTint) {
    return Dark() ? fill.Blend(Roles().panel, 0.6f) : lightTint;
}

constexpr float kPagePadding   = 16.0f;
constexpr float kGap           = 10.0f;
constexpr float kInnerGap      = 6.0f;
constexpr float kControlHeight = 26.0f;
constexpr float kControlRadius = UltraCanvas::ThemeRadius::Control;
constexpr float kStatusHeight  = 24.0f;
constexpr float kLabelWidth    = 150.0f;

// In the flow of its container and never squeezed by it.
template <class T>
std::shared_ptr<T> Pin(std::shared_ptr<T> element) {
    if (!element) return element;
    if (element->layoutItem.positionType == UltraCanvas::CSSLayout::PositionType::AbsoluteUI ||
        element->layoutItem.positionType == UltraCanvas::CSSLayout::PositionType::Absolute) {
        element->layoutItem.SetPositionType(UltraCanvas::CSSLayout::PositionType::Static);
        element->layoutItem.position.reset();
    }
    element->layoutItem.SetFlexShrink(0);
    return element;
}

inline std::string Icon(const char* name) {
    return UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/icons/" + name);
}

// A label that wraps to the width it is given and sizes to its lines.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Text(const std::string& id, const std::string& text,
                                                           float size = 12.0f,
                                                           UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal,
                                                           Tone color = TextPrimary) {
    auto label = std::make_shared<UltraCanvas::UltraCanvasLabel>(id, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    UltraCanvas::UltraCanvasThemeFollow::Ink(label, color);
    label->SetWrap(UltraCanvas::TextWrap::WrapWordChar);
    label->SetAlignment(UltraCanvas::TextAlignment::Left, UltraCanvas::VerticalAlignment::Top);
    return Pin(label);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Heading(const std::string& id, const std::string& text) {
    return Text(id, text, 18.0f, UltraCanvas::FontWeight::Bold);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Caption(const std::string& id, const std::string& text) {
    return Text(id, text, 11.0f, UltraCanvas::FontWeight::Normal, TextSecondary);
}

enum class ButtonKind { Primary, Secondary, Danger };

inline UltraCanvas::ButtonStyle ButtonStyleFor(ButtonKind kind) {
    UltraCanvas::ButtonStyle s;
    s.borderWidth  = kind == ButtonKind::Secondary ? 1.0f : 0.0f;
    s.cornerRadius = kControlRadius;
    s.fontSize     = 12.0f;
    switch (kind) {
        case ButtonKind::Primary:
            s.normalColor = Accent(); s.hoverColor = AccentHover(); s.pressedColor = AccentPressed();
            s.disabledColor = Faded(Accent(), UltraCanvas::Color(191, 205, 235, 255));
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = OnAccent();
            s.disabledTextColor = Dark() ? OnAccent().Blend(s.disabledColor, 0.35f) : OnAccent();
            s.borderColor = Accent();
            break;
        case ButtonKind::Danger:
            s.normalColor = Danger(); s.hoverColor = DangerHover(); s.pressedColor = DangerPressed();
            s.disabledColor = Faded(Danger(), UltraCanvas::Color(240, 180, 180, 255));
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = OnDanger();
            s.disabledTextColor = Dark() ? OnDanger().Blend(s.disabledColor, 0.35f) : OnDanger();
            s.borderColor = Danger();
            break;
        case ButtonKind::Secondary:
            s.normalColor = Panel(); s.hoverColor = RowHover(); s.pressedColor = RowSelected();
            s.disabledColor = PageBackground();
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = TextPrimary();
            s.disabledTextColor = TextMuted();
            s.borderColor = ControlBorder();
            break;
    }
    return s;
}

inline std::shared_ptr<UltraCanvas::UltraCanvasButton> Button(const std::string& id, const std::string& text,
                                                              float width, ButtonKind kind = ButtonKind::Secondary) {
    auto b = UltraCanvas::CreateButton(id, 0, 0, width, kControlHeight, text);
    // the style again from the new theme when the look changes
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style", [kind](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
        x.SetStyle(ButtonStyleFor(kind));
    });
    return Pin(b);
}

// A container that arranges and never scrolls.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Row(const std::string& id, float gap = kInnerGap,
                                                              bool wrap = false) {
    auto row = std::make_shared<UltraCanvas::UltraCanvasContainer>(id);
    UltraCanvas::ContainerStyle style;
    style.autoShowScrollbars = false;
    row->SetContainerStyle(style);
    row->layout.SetFlexRow()
               .SetFlexWrap(wrap ? UltraCanvas::CSSLayout::FlexWrap::Wrap : UltraCanvas::CSSLayout::FlexWrap::NoWrap)
               .SetFlexGap(gap)
               .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Center);
    return Pin(row);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Column(const std::string& id, float gap = kInnerGap) {
    auto col = std::make_shared<UltraCanvas::UltraCanvasContainer>(id);
    UltraCanvas::ContainerStyle style;
    style.autoShowScrollbars = false;
    col->SetContainerStyle(style);
    col->layout.SetFlexColumn()
               .SetFlexGap(gap)
               .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
    return Pin(col);
}

// A rounded surface in the panel colour, a column.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Surface(const std::string& id, float gap = kInnerGap) {
    auto col = Column(id, gap);
    UltraCanvas::UltraCanvasThemeFollow::Fill(col, Panel);
    UltraCanvas::UltraCanvasThemeFollow::Frame(col, 1.0f, Border, UltraCanvas::ThemeRadius::Surface);
    col->SetPadding(12.0f);
    return col;
}

// A labelled control on one line.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Field(const std::string& id, const std::string& label,
                                                                const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& control,
                                                                bool grow = true) {
    auto row = Row(id, kGap);
    auto text = Text(id + ".label", label, 12.0f);
    text->SetElementSize(UltraCanvas::CSSLayout::Dimension::Px(kLabelWidth), UltraCanvas::CSSLayout::Dimension::Auto());
    row->AddChild(text);
    Pin(control);
    if (grow) control->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(control);
    return row;
}

// A table of text rows: columns (title, width), single selection.
struct Table {
    std::shared_ptr<UltraCanvas::UltraCanvasListView> view;
    std::shared_ptr<UltraCanvas::UltraCanvasMultiColumnListModel> model;

    int SelectedRow() const {
        if (!view || !view->GetSelection()) return -1;
        return view->GetSelection()->GetCurrentRow();
    }
    void Select(int row) const {
        if (view && view->GetSelection() && row >= 0) view->GetSelection()->Select(row);
    }
    void SetRows(const std::vector<std::vector<std::string>>& rows) const {
        std::vector<UltraCanvas::MultiColumnListItem> items;
        for (const auto& r : rows) items.emplace_back(r);
        model->SetItems(std::move(items));
    }
};

inline Table MakeTable(const std::string& id, const std::vector<std::pair<std::string, float>>& columns, float height) {
    Table t;
    t.model = std::make_shared<UltraCanvas::UltraCanvasMultiColumnListModel>();
    for (const auto& [title, width] : columns) {
        t.model->AddColumn(UltraCanvas::ListColumnDef(title, width, UltraCanvas::TextAlignment::Left, title));
    }
    t.view = std::make_shared<UltraCanvas::UltraCanvasListView>(id, 0, 0, 600, height);
    t.view->SetModel(t.model);
    UltraCanvas::ListViewStyle style;
    style.showHeader         = true;
    style.showGridLines      = false;
    style.alternateRowColors = true;
    style.headerFontSize     = 11.0f;
    style.headerHeight       = 26;
    style.rowHeight          = 24;
    // The light look is the list's own (these sizes over its default colours
    // and a default delegate); under a dark look the theme's colours go over
    // the same sizes, the delegate's ink with them. Set again when the look
    // changes: a style set by hand no longer follows the theme.
    UltraCanvas::UltraCanvasThemeFollow::Style(t.view, "style",
        [style](UltraCanvas::UltraCanvasListView& view, const UltraCanvas::UltraCanvasTheme& theme) {
            view.SetStyle(style);
            view.SetBordersColor(theme.roles.lineStrong);
            auto delegate = std::make_shared<UltraCanvas::UltraCanvasDefaultListDelegate>();
            delegate->SetFontSize(11.0f);
            view.SetDelegate(delegate);
            if (theme.dark) view.ApplyTheme(theme);
        });
    t.view->SetSelection(std::make_shared<UltraCanvas::UltraCanvasSingleSelection>());
    t.view->SetElementSize(UltraCanvas::CSSLayout::Dimension::Auto(), UltraCanvas::CSSLayout::Dimension::Px(height));
    Pin(t.view);
    return t;
}

} // namespace UltraAIServerAdmin::Ui::Theme

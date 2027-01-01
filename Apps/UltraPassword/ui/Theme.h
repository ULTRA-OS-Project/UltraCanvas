// Apps/UltraPassword/ui/Theme.h
// UltraPassword's colours, type sizes, metrics and the small styling helpers
// every window uses. The palette and helpers are UltraMail's (UltraMailTheme.h)
// so the two apps look like one family — the start page and the setup wizard
// in particular are built the same way.
//
// Nothing here paints anything: these are values handed to catalogue elements
// through their own SetStyle / SetTextColor / SetBorders APIs.
// Version: 0.4.1 - the corners are the theme's
// Version: 0.4.0 - MakeCaption, AddRow: form rows whose caption column fits the language
// Version: 0.3.0 - an open window follows a change of the look: SetInk, SetFill, SetFrame and the Style
//                  helpers take a colour as its function (Theme::TextSecondary, uncalled) and set it again
//                  through UltraCanvasThemeFollow; the input fields take the theme's field face, caret and
//                  selection (they stayed white under a dark look); text on the accent is the theme's
// Version: 0.2.0 - the colours and type sizes are the framework theme's roles and text roles, read as
//                  functions: a dark desktop gives a dark UltraPassword (T6 of the host theme proposal)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/PasswordVault.h"

#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>

namespace UltraPassword {
namespace Theme {

// ----- colour -----
// The colours are the framework theme's roles (UltraCanvasTheme.h): the
// desktop's light or dark look, or Appearance.conf's over it, read as
// functions when an element is styled, so a dark desktop gives a dark
// UltraPassword (T6 of the host theme proposal). An element styled through
// the helpers below is styled again when the look changes, so an open
// window follows the desktop and the Theme button at once.
inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline bool Dark() { return UltraCanvas::UltraCanvasTheme::Current().dark; }
inline UltraCanvas::Color Shade(const UltraCanvas::Color& c, int by) {
    auto step = [by](uint8_t v) { return static_cast<uint8_t>(std::max(0, std::min(255, static_cast<int>(v) + by))); };
    return UltraCanvas::Color(step(c.r), step(c.g), step(c.b), c.a);
}
// A strong colour that reads on the look's panel: lifted on a dark one.
inline UltraCanvas::Color Strong(const UltraCanvas::Color& light) { return Dark() ? Shade(light, 70) : light; }

inline UltraCanvas::Color PageBackground() { return Roles().ground; }
inline UltraCanvas::Color CardBackground() { return Roles().panel; }
inline UltraCanvas::Color CardBorder()     { return Roles().line; }
// The face of a field: the card's white on a light look, the theme's inset
// well on a dark one.
inline UltraCanvas::Color FieldBackground() { return Dark() ? Roles().well : Roles().panel; }
// The edge of a field: a hairline on a light look, the stronger line on a
// dark one, where the hairline does not show against the panel.
inline UltraCanvas::Color FieldBorder()    { return Dark() ? Roles().lineStrong : Roles().line; }
inline UltraCanvas::Color Divider()        { return Roles().line; }
inline UltraCanvas::Color Sidebar()        { return Roles().well; }

inline UltraCanvas::Color TextPrimary()    { return Roles().ink; }
inline UltraCanvas::Color TextSecondary()  { return Roles().inkMuted; }
inline UltraCanvas::Color TextMuted()      { return Roles().inkFaint; }

inline UltraCanvas::Color Accent()         { return Roles().accent; }
inline UltraCanvas::Color AccentHover()    { return Roles().accentHover; }
inline UltraCanvas::Color AccentPressed()  { return Shade(Roles().accentHover, Dark() ? 20 : -20); }
inline UltraCanvas::Color AccentSoft()     { return Roles().accentSoft; }
// `a` moved toward `b` by t (0 = a, 1 = b)
inline UltraCanvas::Color Mix(const UltraCanvas::Color& a, const UltraCanvas::Color& b, float t) {
    auto mix = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(x + (static_cast<float>(y) - x) * t + 0.5f); };
    return UltraCanvas::Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), a.a);
}
// The text that reads on a filled surface: white, or a near-black ink where
// white does not reach 4.5:1 (the light red of a dark look).
inline UltraCanvas::Color InkOn(const UltraCanvas::Color& fill) {
    const UltraCanvas::Color white(255, 255, 255, 255);
    return UltraCanvas::UltraCanvasTheme::Contrast(white, fill) >= 4.5 ? white : UltraCanvas::Color(16, 20, 28, 255);
}
inline UltraCanvas::Color OnAccent()       { return Roles().onAccent; }
inline UltraCanvas::Color RowHover()       { return Roles().hover; }
inline UltraCanvas::Color RowSelected()    { return Roles().accentSoft; }

inline UltraCanvas::Color Danger()         { return Roles().danger; }
inline UltraCanvas::Color DangerHover()    { return Shade(Roles().danger, Dark() ? 24 : -24); }
inline UltraCanvas::Color DangerPressed()  { return Shade(Roles().danger, Dark() ? 48 : -48); }
inline UltraCanvas::Color Successful()        { return Strong(UltraCanvas::Color( 22, 163,  74)); }

// One colour per security level, warm to cool: the card's rating badge.
inline UltraCanvas::Color SecurityColor(SecurityLevel level) {
    switch (level) {
        case SecurityLevel::Weak:       return Roles().danger;                                // red
        case SecurityLevel::Fair:       return Strong(UltraCanvas::Color(234,  88,  12));   // orange
        case SecurityLevel::Good:       return Strong(UltraCanvas::Color(202, 138,   4));   // amber
        case SecurityLevel::Strong:     return Strong(UltraCanvas::Color( 22, 163,  74));   // green
        case SecurityLevel::VeryStrong: return Strong(UltraCanvas::Color( 21, 128,  61));   // deep green
    }
    return TextMuted();
}

// ----- following the look -----
// A colour handed over as the function that reads it - Theme::TextSecondary,
// not Theme::TextSecondary() - or as a lambda for one that depends on
// something else: set now, and again whenever the look changes. A later
// call on the same element replaces the earlier (a status line that turns
// into an error).
using Tone = std::function<UltraCanvas::Color()>;

template <typename E>
inline void SetInk(const std::shared_ptr<E>& e, const Tone& tone) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "ink", [tone](E& x, const UltraCanvas::UltraCanvasTheme&) { x.SetTextColor(tone()); });
}
template <typename E>
inline void SetFill(const std::shared_ptr<E>& e, const Tone& tone) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "fill", [tone](E& x, const UltraCanvas::UltraCanvasTheme&) { x.SetBackgroundColor(tone()); });
}
template <typename E>
inline void SetFrame(const std::shared_ptr<E>& e, float width, const Tone& tone, float radius = 0.0f) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "frame", [width, tone, radius](E& x, const UltraCanvas::UltraCanvasTheme&) { x.SetBorders(width, tone(), radius); });
}

// ----- type -----
// The theme's text roles: the desktop's interface font size and the
// ratios of UltraCanvasTheme, as UltraMail beside it.
inline float SizeTitle()     { return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Title)); }
inline float SizeHeading()   { return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Heading)); }
inline float SizeBody()      { return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Body)); }
inline float SizeSecondary() { return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Caption)); }
inline float SizeSmall()     { return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Small)); }

// ----- metrics -----
constexpr float kPagePadding   = 10.0f;
constexpr float kGap           = 8.0f;
constexpr float kInnerGap      = 6.0f;
constexpr float kCardRadius    = UltraCanvas::ThemeRadius::Surface;
constexpr float kControlRadius = UltraCanvas::ThemeRadius::Control;
constexpr float kControlHeight = 24.0f;
constexpr float kToolbarHeight = 28.0f;

// ----- buttons -----
inline UltraCanvas::ButtonStyle PrimaryButton() {
    UltraCanvas::ButtonStyle s;
    s.normalColor       = Accent();
    s.hoverColor        = AccentHover();
    s.pressedColor      = AccentPressed();
    s.disabledColor     = Dark() ? Mix(Accent(), CardBackground(), 0.6f) : UltraCanvas::Color(191, 205, 235, 255);
    s.normalTextColor   = OnAccent();
    s.hoverTextColor    = OnAccent();
    s.pressedTextColor  = OnAccent();
    s.disabledTextColor = Dark() ? Mix(InkOn(s.disabledColor), s.disabledColor, 0.35f) : UltraCanvas::Colors::White;
    s.focusedColor      = Roles().focus;
    s.borderWidth       = 0.0f;
    s.borderColor       = Accent();
    s.cornerRadius      = kControlRadius;
    s.fontSize          = SizeBody();
    return s;
}

inline UltraCanvas::ButtonStyle SecondaryButton() {
    UltraCanvas::ButtonStyle s;
    s.normalColor       = CardBackground();
    s.hoverColor        = RowHover();
    s.pressedColor      = RowSelected();
    s.disabledColor     = PageBackground();
    s.normalTextColor   = TextPrimary();
    s.hoverTextColor    = TextPrimary();
    s.pressedTextColor  = TextPrimary();
    s.disabledTextColor = TextMuted();
    s.focusedColor      = Roles().focus;
    s.borderWidth       = 1.0f;
    s.borderColor       = CardBorder();
    s.cornerRadius      = kControlRadius;
    s.fontSize          = SizeBody();
    return s;
}

inline UltraCanvas::ButtonStyle DangerButton() {
    UltraCanvas::ButtonStyle s = PrimaryButton();
    s.normalColor       = Danger();
    s.hoverColor        = DangerHover();
    s.pressedColor      = DangerPressed();
    s.disabledColor     = Dark() ? Mix(Danger(), CardBackground(), 0.6f) : UltraCanvas::Color(240, 180, 180, 255);
    s.normalTextColor   = InkOn(s.normalColor);
    s.hoverTextColor    = InkOn(s.hoverColor);
    s.pressedTextColor  = InkOn(s.pressedColor);
    s.disabledTextColor = Dark() ? Mix(InkOn(s.disabledColor), s.disabledColor, 0.35f) : UltraCanvas::Colors::White;
    s.borderColor       = Danger();
    return s;
}

// A button in one of the looks above: the style now, and its colours alone
// when the look changes (its icon, font size and corners stay as set since).
inline void StyleButton(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b,
                        UltraCanvas::ButtonStyle (*look)()) {
    if (!b) return;
    b->SetStyle(look());
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style",
        [look](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
            const UltraCanvas::ButtonStyle from = look();
            UltraCanvas::ButtonStyle to = x.GetStyle();
            to.normalColor       = from.normalColor;
            to.hoverColor        = from.hoverColor;
            to.pressedColor      = from.pressedColor;
            to.disabledColor     = from.disabledColor;
            to.focusedColor      = from.focusedColor;
            to.normalTextColor   = from.normalTextColor;
            to.hoverTextColor    = from.hoverTextColor;
            to.pressedTextColor  = from.pressedTextColor;
            to.disabledTextColor = from.disabledTextColor;
            to.borderColor       = from.borderColor;
            x.SetStyle(to);
        });
}
inline void StylePrimary(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b) { StyleButton(b, &PrimaryButton); }
inline void StyleSecondary(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b) { StyleButton(b, &SecondaryButton); }
inline void StyleDanger(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b) { StyleButton(b, &DangerButton); }

// Buttons size to their label, with the old fixed width as a floor (the same
// rule as UltraMail's Theme::FitToLabel).
inline void FitToLabel(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b,
                       float minWidth = 0.0f) {
    if (!b) return;
    b->size.width = UltraCanvas::CSSLayout::Dimension::Auto();
    UltraCanvas::CSSLayout::BoxConstraints limits =
        b->boxConstraints.value_or(UltraCanvas::CSSLayout::BoxConstraints{});
    if (minWidth > 0.0f) limits.minWidth = UltraCanvas::CSSLayout::Dimension::Px(minWidth);
    b->boxConstraints = limits;
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

// A compact secondary button for a row of actions, sized to its label.
inline std::shared_ptr<UltraCanvas::UltraCanvasButton>
MakeButton(const std::string& id, const std::string& text, float minWidth = 60.0f,
           bool primary = false) {
    auto b = UltraCanvas::CreateButton(id, 0, 0, minWidth, kControlHeight, text);
    FitToLabel(b, minWidth);
    if (primary) StylePrimary(b); else StyleSecondary(b);
    return b;
}

// ----- surfaces -----
inline void ApplyCard(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& c,
                      float radius = kCardRadius) {
    if (!c) return;
    SetFill(c, CardBackground);
    SetFrame(c, 1.0f, CardBorder, radius);
}

// ----- inputs -----
// The theme's field - its face, text, caret, selection and disabled colours
// - with this application's border.
inline UltraCanvas::TextInputStyle InputColors(const UltraCanvas::TextInputStyle& base) {
    UltraCanvas::TextInputStyle s =
        UltraCanvas::TextInputStyle::FromTheme(UltraCanvas::UltraCanvasTheme::Current(), base);
    s.backgroundColor    = FieldBackground();
    s.borderColor        = FieldBorder();
    s.focusBorderColor   = Accent();
    s.validBorderColor   = FieldBorder();
    s.placeholderColor   = TextMuted();
    s.fontStyle.fontSize = SizeBody();
    return s;
}
inline UltraCanvas::TextInputStyle InputStyle() {
    UltraCanvas::TextInputStyle s = InputColors(UltraCanvas::TextInputStyle());
    s.borderRadius       = static_cast<int>(kControlRadius);
    s.paddingLeft        = 6;
    s.paddingRight       = 6;
    return s;
}
inline void StyleInput(const std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& in) {
    if (!in) return;
    in->SetStyle(InputStyle());
    UltraCanvas::UltraCanvasThemeFollow::Style(in, "style",
        [](UltraCanvas::UltraCanvasTextInput& x, const UltraCanvas::UltraCanvasTheme&) { x.SetStyle(InputColors(x.GetStyle())); });
}

// Multi-line text on the same face. A template, so this header need not
// pull in UltraCanvasTextArea.h.
template <typename TextAreaPtr>
inline void StyleTextArea(const TextAreaPtr& ta) {
    if (!ta) return;
    ta->GetStyle().textPadding = 6.0f;
    UltraCanvas::UltraCanvasThemeFollow::Style(ta, "style", [](auto& x, const UltraCanvas::UltraCanvasTheme&) {
        x.GetStyle().borderColor = FieldBorder();
        x.SetBorders(1.0f, FieldBorder(), kControlRadius);
        x.SetBackgroundColor(FieldBackground());
        x.RequestRedraw();
    });
}

// The framework's dropdown is the theme's already, and follows it.
template <typename DropdownPtr>
inline void StyleDropdown(const DropdownPtr& dd) {
    if (dd) dd->SetFollowTheme(true);
}

// ----- labels -----
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeText(const std::string& id, const std::string& text, float size = SizeBody(),
         const Tone& color = TextPrimary,
         UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal) {
    auto label = UltraCanvas::CreateLabel(id, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    SetInk(label, color);
    return label;
}

// A fixed-height, stretch-width line of text (for flex columns).
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeLine(const std::string& id, const std::string& text, float height,
         float size = SizeBody(), const Tone& color = TextPrimary,
         UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal) {
    auto label = UltraCanvas::CreateLabel(id, 0, 0, 0, height, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    SetInk(label, color);
    return label;
}

// A form row's caption: as wide as its text, so the caption column of a
// CreateFormGrid fits the longest one in every language.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeCaption(const std::string& id, const std::string& text) {
    auto label = UltraCanvas::CreateFormCaption(id, text);
    label->SetFontSize(SizeBody());
    SetInk(label, TextSecondary);
    return label;
}

// Adds "caption  [element]" to a form grid; the element takes the rest of the row.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
AddRow(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& form, const std::string& id,
       const std::string& caption, const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& element) {
    auto label = MakeCaption(id, caption);
    element->size.width = UltraCanvas::CSSLayout::Dimension::Auto();
    UltraCanvas::AddFormRow(form, label, element);
    return label;
}

// A status pill with a solid colour and the text that reads on it.
inline std::shared_ptr<UltraCanvas::UltraCanvasBadge>
MakePill(const std::string& id, const std::string& text, const Tone& color) {
    auto badge = UltraCanvas::CreateBadge(id, 0, 0, text);
    UltraCanvas::UltraCanvasThemeFollow::Style(badge, "pill",
        [color](UltraCanvas::UltraCanvasBadge& x, const UltraCanvas::UltraCanvasTheme&) {
            UltraCanvas::BadgeStyle s = x.GetStyle();
            s.textColor = Dark() ? InkOn(color()) : UltraCanvas::Color(255, 255, 255, 255);
            x.SetStyle(s);
            x.SetColor(color());
        });
    badge->layoutItem.SetFlexShrink(0);
    return badge;
}

} // namespace Theme
} // namespace UltraPassword

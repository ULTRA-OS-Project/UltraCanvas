// Apps/UltraSocial/ui/UltraSocialTheme.h
// One place for UltraSocial's colours, type sizes, metrics and the small
// styling helpers its windows use, so the main window, the account wizard and
// the dialogs cannot drift apart.
//
// The values are UltraMail's (Apps/UltraMail/ui/UltraMailTheme.h) on purpose:
// the two apps sit side by side on the same desktop and should read as one
// family - the same near-white page, white cards, blue primary button and
// type scale. The header is a copy rather than a shared include because an
// app never links another app's sources.
//
// Nothing here paints anything. These are values handed to catalogue elements
// through their own SetStyle / SetTextColor / SetBorders APIs, per the
// framework rule that applications never hand-roll a widget.
// Version: 0.2.1 - the corners are the theme's
// Version: 0.2.0 - a dark look: each colour is a function (CardBackground(),
//                  TextSecondary() ...) - the design's constant under a light
//                  look, the theme's role under a dark one - and every element
//                  styled here is styled again when the look changes
// Version: 0.1.0 - UltraMail's look, plus the per-network avatar colours
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraSocialTypes.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"   // GetResourcesDir

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

namespace UltraSocial {
namespace Theme {

// ---------------------------------------------------------------------------
// Colour
// ---------------------------------------------------------------------------
// A near-white page with white cards, so a card reads as raised without a
// shadow (the catalogue has no shadow primitive).
//
// That is the light look, and it is the design's constants as they are. The
// dark look is the framework theme's roles (UltraCanvasTheme.h), so the cards
// here and the elements that style themselves (the dialogs, the dropdowns, the
// date picker) are one dark look. Which of the two is the desktop's, or the
// one chosen for UltraSocial alone (Settings > Display > Theme). Each colour
// is a function, read when an element is styled and handed over uncalled
// where an element is to keep it (a Tone): UltraCanvasThemeFollow calls it
// again when the look changes, so an open window turns dark or light at once.
using Tone = UltraCanvas::UltraCanvasThemeFollow::Tone;

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline bool Dark() { return UltraCanvas::UltraCanvasTheme::Current().dark; }
// The design's constant under a light look, the theme's role under a dark one.
inline UltraCanvas::Color Look(const UltraCanvas::Color& light,
                               UltraCanvas::Color UltraCanvas::ThemeRoles::* dark) {
    return Dark() ? Roles().*dark : light;
}
// A tint or a status colour of the design: as it is under a light look, its
// hue made for a dark surface under a dark one.
inline UltraCanvas::Color Tint(const UltraCanvas::Color& light) {
    return UltraCanvas::UltraCanvasTheme::Current().ForThisLook(light);
}
// The text of a status pill on its tint: the design's pair under a light
// look; under a dark one their hues, the text lifted toward the ink until it
// reads on the tint (4.5:1).
inline UltraCanvas::Color TintInk(const UltraCanvas::Color& lightText, const UltraCanvas::Color& lightTint) {
    if (!Dark()) return lightText;
    const UltraCanvas::Color tint = Tint(lightTint);
    const UltraCanvas::Color hue = Tint(lightText);
    UltraCanvas::Color text = hue;
    for (int step = 1; step <= 10 && UltraCanvas::UltraCanvasTheme::Contrast(text, tint) < 4.5; ++step)
        text = hue.Blend(Roles().ink, 0.1f * static_cast<float>(step));
    return text;
}
// A colour moved toward white (by > 0) or black (by < 0).
inline UltraCanvas::Color Shade(const UltraCanvas::Color& c, int by) {
    auto step = [by](uint8_t v) {
        return static_cast<uint8_t>(std::max(0, std::min(255, static_cast<int>(v) + by)));
    };
    return UltraCanvas::Color(step(c.r), step(c.g), step(c.b), c.a);
}

inline UltraCanvas::Color PageBackground() { return Look({245, 246, 248}, &UltraCanvas::ThemeRoles::ground); }
inline UltraCanvas::Color CardBackground() { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::panel); }
inline UltraCanvas::Color CardBorder()     { return Look({226, 229, 234}, &UltraCanvas::ThemeRoles::line); }
inline UltraCanvas::Color Divider()        { return Look({234, 236, 240}, &UltraCanvas::ThemeRoles::line); }
// The hairline of a button, an input, the text area: the card's border under
// a light look, the theme's control border under a dark one.
inline UltraCanvas::Color ControlBorder()  { return Look({226, 229, 234}, &UltraCanvas::ThemeRoles::lineStrong); }

inline UltraCanvas::Color TextPrimary()    { return Look({ 24,  28,  35}, &UltraCanvas::ThemeRoles::ink); }
inline UltraCanvas::Color TextSecondary()  { return Look({104, 112, 125}, &UltraCanvas::ThemeRoles::inkMuted); }
inline UltraCanvas::Color TextMuted()      { return Look({142, 150, 163}, &UltraCanvas::ThemeRoles::inkFaint); }

inline UltraCanvas::Color Accent()         { return Look({ 37,  99, 235}, &UltraCanvas::ThemeRoles::accent); }   // primary actions, selection
inline UltraCanvas::Color AccentHover()    { return Look({ 29,  78, 216}, &UltraCanvas::ThemeRoles::accentHover); }
inline UltraCanvas::Color AccentPressed()  { return Dark() ? Shade(Roles().accentHover, 20) : UltraCanvas::Color(30, 64, 175); }
inline UltraCanvas::Color OnAccent()       { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::onAccent); }
inline UltraCanvas::Color AccentSoft()     { return Look({232, 240, 254}, &UltraCanvas::ThemeRoles::accentSoft); } // tinted surfaces
// ... and the tinted surface under the pointer, or its outline.
inline UltraCanvas::Color AccentSoftStrong() {
    return Dark() ? Roles().accentSoft.Blend(Roles().accent, 0.25f) : UltraCanvas::Color(226, 236, 253);
}
// Accent-coloured text on the tinted surface: the counter's, a chip's. The
// dark look's accent lifted toward its ink, to read on the dark tint.
inline UltraCanvas::Color AccentInk()       { return Dark() ? Roles().accent.Blend(Roles().ink, 0.35f) : UltraCanvas::Color(37, 99, 235); }
inline UltraCanvas::Color AccentInkStrong() { return Dark() ? Roles().accent.Blend(Roles().ink, 0.35f) : UltraCanvas::Color(30, 64, 175); }
// The quiet button at rest, under the pointer, pressed and unavailable.
inline UltraCanvas::Color ButtonFace()     { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::raised); }
inline UltraCanvas::Color RowHover()       { return Look({243, 245, 248}, &UltraCanvas::ThemeRoles::hover); }
inline UltraCanvas::Color RowSelected()    { return Look({226, 236, 253}, &UltraCanvas::ThemeRoles::pressed); }

// Adaptation warnings ("text shortened to 300 characters"): UltraMail's
// "waiting" orange, a caution rather than an error.
inline UltraCanvas::Color WarningText()    { return Tint({194,  65,  12}); }
inline UltraCanvas::Color WarningTint()    { return Tint({255, 237, 213}); }
inline UltraCanvas::Color WarningTintInk() { return TintInk({194, 65, 12}, {255, 237, 213}); }   // the text on the tint
// The reason a post failed - UltraMail's "scam" red, the theme's danger
// colour on a dark card.
inline UltraCanvas::Color ErrorText()      { return Look({185,  28,  28}, &UltraCanvas::ThemeRoles::danger); }
// The initial on a network's avatar: white on the network's colour, in
// either look.
inline UltraCanvas::Color OnAvatar()       { return UltraCanvas::Color(255, 255, 255); }

// The three an element keeps (UltraCanvasThemeFollow): set now, and again
// when the look changes.
template <class E> void Fill(const std::shared_ptr<E>& e, Tone tone) { UltraCanvas::UltraCanvasThemeFollow::Fill(e, tone); }
template <class E> void Ink(const std::shared_ptr<E>& e, Tone tone) { UltraCanvas::UltraCanvasThemeFollow::Ink(e, tone); }
template <class E> void Frame(const std::shared_ptr<E>& e, float width, Tone tone, float radius = 0.0f) {
    UltraCanvas::UltraCanvasThemeFollow::Frame(e, width, tone, radius);
}

// ---------------------------------------------------------------------------
// Type
// ---------------------------------------------------------------------------
// UltraMail's scale (UltraFiler's UI font: 9pt for controls and body text).
constexpr float kSizeAppTitle  = 22.0f;   // the start page's app name
constexpr float kSizeTitle     = 13.0f;   // the toolbar's app name
constexpr float kSizeHeading   = 11.0f;   // card headings
constexpr float kSizeBody      = 9.0f;
constexpr float kSizeSecondary = 8.5f;
constexpr float kSizeSmall     = 8.0f;

// ---------------------------------------------------------------------------
// Metrics
// ---------------------------------------------------------------------------
constexpr float kPagePadding   = 10.0f;   // gutter between the window edge and content
constexpr float kGap           = 8.0f;    // gap between cards / rows
constexpr float kInnerGap      = 6.0f;    // gap inside a row
constexpr float kCardPadV      = 12.0f;   // a card's inner padding, top/bottom
constexpr float kCardPadH      = 14.0f;   // ... and left/right
constexpr float kCardRadius    = UltraCanvas::ThemeRadius::Surface;
constexpr float kControlRadius = UltraCanvas::ThemeRadius::Control;
constexpr float kControlHeight = 24.0f;   // buttons and inputs
constexpr float kToolbarHeight = 28.0f;
constexpr float kAvatarSize    = 26.0f;   // the network initial in an account row
constexpr int   kButtonIcon    = 14;      // icon size inside a toolbar/card button

// ---------------------------------------------------------------------------
// Resources
// ---------------------------------------------------------------------------
// media/icons/<name> under the resources folder (the build tree links it).
inline std::string IconPath(const std::string& name) {
    return UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/icons/" + name);
}
// The application's own mark: the window icon, the taskbar entry, the start
// page logo and the toolbar logo all read this one file.
inline std::string AppIconPath() {
    return UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() +
                                      "media/appicon/UltraSocial.png");
}

// ---------------------------------------------------------------------------
// Element styles
// ---------------------------------------------------------------------------
// The filled accent button: one per surface, for the action the user came for.
// Its colours alone, over whatever shape and type the button has: what the
// look changes (PrimaryButton() below is these on the design's shape).
inline void PrimaryButtonColors(UltraCanvas::ButtonStyle& s) {
    s.normalColor      = Accent();
    s.hoverColor       = AccentHover();
    s.pressedColor     = AccentPressed();
    // Unavailable: the design's pale blue, or the accent most of the way
    // into the dark panel.
    s.disabledColor    = Dark() ? Accent().Blend(Roles().panel, 0.6f)
                                : UltraCanvas::Color(191, 205, 235, 255);
    s.normalTextColor  = OnAccent();
    s.hoverTextColor   = OnAccent();
    s.pressedTextColor = OnAccent();
    s.disabledTextColor= Dark() ? OnAccent().Blend(s.disabledColor, 0.35f) : OnAccent();
    s.borderColor      = Accent();
}
inline UltraCanvas::ButtonStyle PrimaryButton() {
    UltraCanvas::ButtonStyle s;
    PrimaryButtonColors(s);
    s.borderWidth      = 0.0f;
    s.cornerRadius     = kControlRadius;
    s.fontSize         = kSizeBody;
    return s;
}

// The quiet white button with a hairline border, for everything else.
inline void SecondaryButtonColors(UltraCanvas::ButtonStyle& s) {
    s.normalColor      = ButtonFace();
    s.hoverColor       = RowHover();
    s.pressedColor     = RowSelected();
    s.disabledColor    = PageBackground();
    s.normalTextColor  = TextPrimary();
    s.hoverTextColor   = TextPrimary();
    s.pressedTextColor = TextPrimary();
    s.disabledTextColor= TextMuted();
    s.borderColor      = ControlBorder();
}
inline UltraCanvas::ButtonStyle SecondaryButton() {
    UltraCanvas::ButtonStyle s;
    SecondaryButtonColors(s);
    s.borderWidth      = 1.0f;
    s.cornerRadius     = kControlRadius;
    s.fontSize         = kSizeBody;
    return s;
}

// The style now, and its colours again when the look changes - over the
// button as it then is, so a size or a radius set after this call (the start
// page's larger button) stays.
inline void StylePrimary(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b) {
    if (!b) return;
    b->SetStyle(PrimaryButton());
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style",
        [](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
            UltraCanvas::ButtonStyle s = x.GetStyle();
            PrimaryButtonColors(s);
            x.SetStyle(s);
        });
}
inline void StyleSecondary(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b) {
    if (!b) return;
    b->SetStyle(SecondaryButton());
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style",
        [](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
            UltraCanvas::ButtonStyle s = x.GetStyle();
            SecondaryButtonColors(s);
            x.SetStyle(s);
        });
}

// Every button sizes to its label: its width follows the text (and icon), so
// a longer label - a translation, "Posting…" - is never cut short. `minWidth`
// keeps a floor so short labels still look like buttons. The same rule as
// UltraMail's Theme::FitToLabel.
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

// A glyph from media/icons left of the label, tinted with the label's colour.
inline void SetButtonIcon(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b,
                          const std::string& iconName, int size = kButtonIcon) {
    if (!b) return;
    b->SetIcon(IconPath(iconName));
    b->SetIconPosition(UltraCanvas::ButtonIconPosition::Left);
    b->SetIconSize(size, size);
    b->SetIconSpacing(6);
    b->SetUseIconAsMask(true);
}

// One call for the common case: a themed button that fits its label, with an
// optional glyph.
inline std::shared_ptr<UltraCanvas::UltraCanvasButton>
MakeButton(const std::string& id, const std::string& text, bool primary,
           const std::string& iconName = "", float minWidth = 0.0f,
           float height = kControlHeight) {
    auto button = UltraCanvas::CreateButton(id, 0, 0, minWidth, height, text);
    FitToLabel(button, minWidth);
    if (primary) StylePrimary(button); else StyleSecondary(button);
    if (!iconName.empty()) SetButtonIcon(button, iconName);
    return button;
}

// A white card (the dark look's panel): the surface every content block sits
// on, as a flex column.
inline void ApplyCard(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& c,
                      float gap = kGap) {
    if (!c) return;
    Fill(c, CardBackground);
    Frame(c, 1.0f, CardBorder, kCardRadius);
    c->SetPadding(kCardPadV, kCardPadH);
    c->layout.SetFlexColumn()
             .SetFlexGap(gap)
             .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
}

// Text inputs: hairline border, accent focus ring, body-size text. Under a
// dark look the field is the theme's (its well, its ink, its focus ring) in
// the design's shape and type.
inline UltraCanvas::TextInputStyle InputStyle() {
    UltraCanvas::TextInputStyle s;
    if (Dark()) {
        const UltraCanvas::FontStyle own = s.fontStyle;
        s = UltraCanvas::TextInputStyle::FromTheme(UltraCanvas::UltraCanvasTheme::Current(), s);
        s.fontStyle = own;
    } else {
        s.borderColor      = ControlBorder();
        s.focusBorderColor = Accent();
        s.validBorderColor = ControlBorder();
        s.textColor        = TextPrimary();
        s.placeholderColor = TextMuted();
    }
    s.borderRadius     = static_cast<int>(kControlRadius);
    s.paddingLeft      = 6;
    s.paddingRight     = 6;
    s.fontStyle.fontSize = kSizeBody;
    return s;
}
inline void StyleInput(const std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& in) {
    UltraCanvas::UltraCanvasThemeFollow::Style(in, "style",
        [](UltraCanvas::UltraCanvasTextInput& x, const UltraCanvas::UltraCanvasTheme&) {
            x.SetStyle(InputStyle());
        });
}

// Multi-line text: the same hairline frame as an input, more inner padding.
// The frame is the element's own border (the style's borderColor is only the
// line-number gutter's rule). A template so this header need not pull in
// UltraCanvasTextArea.h (which drags X11 macros into every header included
// after it).
// The area follows the theme by itself (its surface and, under a dark look,
// its ink and placeholder are the theme's); what is set here stands over
// that, and is set again after every change of look.
template <typename TextAreaPtr>
inline void StyleTextArea(const TextAreaPtr& ta) {
    if (!ta) return;
    using Area = typename TextAreaPtr::element_type;
    UltraCanvas::UltraCanvasThemeFollow::Style(ta, "style",
        [](Area& area, const UltraCanvas::UltraCanvasTheme& theme) {
            area.SetBorders(1.0f, ControlBorder(), kControlRadius);
            auto& s = area.GetStyle();
            s.borderColor      = ControlBorder();
            s.backgroundColor  = Look({255, 255, 255}, &UltraCanvas::ThemeRoles::well);
            if (!theme.dark) {
                s.fontColor        = TextPrimary();
                s.placeholderColor = TextMuted();
            }
            s.textPadding      = 8.0f;
            area.SetFontSize(kSizeBody + 2.0f);
        });
}

// Dropdowns: body-size text (the element's default is larger). A size set
// this way is the dropdown's own and it goes on following the theme, where a
// whole style set by hand kept the colours of the look it was built under.
template <typename DropdownPtr>
inline void StyleDropdown(const DropdownPtr& dd) {
    if (!dd) return;
    dd->SetFontSize(kSizeBody);
}

// Checkboxes: a white rounded box with the accent tick, body-size text.
// Under a dark look the box, the tick and the text are the theme's, in the
// same shape and type.
inline void StyleCheckbox(const std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>& box) {
    if (!box) return;
    box->SetStyle(UltraCanvas::CheckboxStyle::Rounded);
    UltraCanvas::UltraCanvasThemeFollow::Style(box, "style",
        [](UltraCanvas::UltraCanvasCheckbox& x, const UltraCanvas::UltraCanvasTheme& theme) {
            x.ApplyTheme(theme);   // the look's colours first: the design's go over them
            UltraCanvas::CheckboxVisualStyle s = x.GetVisualStyle();
            if (!theme.dark) {
                s.boxColor            = CardBackground();
                s.boxBorderColor      = TextMuted();
                s.boxHoverColor       = AccentSoft();
                s.checkmarkColor      = Accent();
                s.checkmarkHoverColor = AccentHover();
                s.base.textColor      = TextPrimary();
                s.base.textHoverColor = TextPrimary();
            }
            s.cornerRadius        = kControlRadius;
            s.checkmarkThickness  = 2.0f;
            s.base.fontFamily.clear();   // the UI font, like every label (the element's default is Arial)
            s.base.fontSize       = kSizeBody + 0.5f;
            x.SetVisualStyle(s);
        });
}

// ---------------------------------------------------------------------------
// Label helpers
// ---------------------------------------------------------------------------
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeText(const std::string& id, const std::string& text, float size = kSizeBody,
         Tone color = TextPrimary,
         UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal) {
    auto label = UltraCanvas::CreateLabel(id, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    Ink(label, color);
    return label;
}

// A card heading: bold, the heading size.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeHeading(const std::string& id, const std::string& text) {
    return MakeText(id, text, kSizeHeading, TextPrimary, UltraCanvas::FontWeight::Bold);
}

// A line of text that wraps at the width its column gives it.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeWrapped(const std::string& id, const std::string& text, float size = kSizeBody,
            Tone color = TextSecondary) {
    auto label = MakeText(id, text, size, color);
    label->SetWrap(UltraCanvas::TextWrap::WrapWord);
    label->layoutItem.SetAlignSelf(UltraCanvas::CSSLayout::AlignSelf::Stretch);
    return label;
}

// A 1px horizontal rule for flex columns.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeDivider(const std::string& id) {
    auto rule = UltraCanvas::CreateContainer(id, 0, 0, 0, 1);
    Fill(rule, Divider);
    rule->layoutItem.SetFlexShrink(0).SetAlignSelf(UltraCanvas::CSSLayout::AlignSelf::Stretch);
    return rule;
}

// ---------------------------------------------------------------------------
// Networks
// ---------------------------------------------------------------------------
// What a network is called on screen.
inline std::string NetworkDisplayName(SocialNetwork network) {
    switch (network) {
        case SocialNetwork::Mastodon: return "Mastodon";
        case SocialNetwork::Bluesky:  return "Bluesky";
        case SocialNetwork::Telegram: return "Telegram";
        case SocialNetwork::Reddit:   return "Reddit";
        case SocialNetwork::X:        return "X";
        case SocialNetwork::LinkedIn: return "LinkedIn";
        case SocialNetwork::Facebook: return "Facebook Page";
        case SocialNetwork::Discord:  return "Discord";
    }
    return "Network";
}

// The network's own colour and initial, for the avatar beside an account.
// Letters, not logos: the trademarks are the networks' to draw.
inline UltraCanvas::Color NetworkColor(SocialNetwork network) {
    switch (network) {
        case SocialNetwork::Mastodon: return UltraCanvas::Color( 99, 100, 255);
        case SocialNetwork::Bluesky:  return UltraCanvas::Color( 17, 133, 254);
        case SocialNetwork::Telegram: return UltraCanvas::Color( 34, 158, 217);
        case SocialNetwork::Reddit:   return UltraCanvas::Color(255,  69,   0);
        case SocialNetwork::X:        return UltraCanvas::Color( 15,  20,  25);
        case SocialNetwork::LinkedIn: return UltraCanvas::Color( 10, 102, 194);
        case SocialNetwork::Facebook: return UltraCanvas::Color( 24, 119, 242);
        case SocialNetwork::Discord:  return UltraCanvas::Color( 88, 101, 242);
    }
    return Accent();
}

inline std::string NetworkInitial(SocialNetwork network) {
    switch (network) {
        case SocialNetwork::Mastodon: return "M";
        case SocialNetwork::Bluesky:  return "B";
        case SocialNetwork::Telegram: return "T";
        case SocialNetwork::Reddit:   return "R";
        case SocialNetwork::X:        return "X";
        case SocialNetwork::LinkedIn: return "in";
        case SocialNetwork::Facebook: return "f";
        case SocialNetwork::Discord:  return "D";
    }
    return "?";
}

// The network's initial, white in a round tile of its colour - the same in
// either look: the colour is the network's. A tile too dark to stand out
// from a dark card (X's near-black) gets a hairline ring there.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer>
MakeNetworkAvatar(const std::string& id, SocialNetwork network, float side = kAvatarSize) {
    auto box = UltraCanvas::CreateContainer(id, 0, 0, side, side);
    box->SetBackgroundColor(NetworkColor(network));
    UltraCanvas::UltraCanvasThemeFollow::Style(box, "frame",
        [network, side](UltraCanvas::UltraCanvasContainer& tile, const UltraCanvas::UltraCanvasTheme& theme) {
            const bool lost = theme.dark &&
                UltraCanvas::UltraCanvasTheme::Contrast(NetworkColor(network), theme.roles.panel) < 1.5;
            if (lost) tile.SetBorders(1.0f, theme.roles.lineStrong, side * 0.5f);
            else      tile.SetBorders(0.0f, UltraCanvas::Colors::Transparent, side * 0.5f);
        });
    box->layout.SetFlexRow()
               .SetFlexJustifyContent(UltraCanvas::CSSLayout::JustifyContent::Center)
               .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Center);
    box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    auto letter = MakeText(id + ".letter", NetworkInitial(network), side * 0.42f,
                           OnAvatar, UltraCanvas::FontWeight::Bold);
    letter->SetAlignment(UltraCanvas::TextAlignment::Center);
    box->AddChild(letter);
    box->SetTooltip(NetworkDisplayName(network));
    return box;
}

// Containers that hold one-line chrome must never raise a scrollbar (which
// would paint over the row when space is tight).
inline void NoScrollbars(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& c) {
    if (!c) return;
    auto s = c->GetContainerStyle();
    s.autoShowScrollbars = false;
    c->SetContainerStyle(s);
}

} // namespace Theme
} // namespace UltraSocial

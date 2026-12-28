// Apps/UltraStore/ui/StoreTheme.h
// The store window's look, after the UltraStore shop design (the canvas
// "UltraStore Shop Design", 2026-11-05): a white ground, ink text, the
// UltraStore blue of the app icon as the one accent, Manrope for display
// text (in media/fonts, registered with every application) over the
// theme's interface font for every other, at the theme's sizes, 20 px
// card corners, pill buttons and chips. The few
// helpers every page uses: a wrapping text, the headings, a caption, a
// styled button, a plain row or column, a card surface. Nothing here
// paints; the elements do.
// Version: 0.5.0 - one unit for type and geometry: Unit() is one pixel of the design in the window's (the theme's
//                  Body over the design's 14 px body), Px() a length of the design, and every helper here takes
//                  the design's pixels and scales them - a pill, a gap, a card's corners and padding, a chip -
//                  so the page keeps the design's proportions at any font size or text scale instead of
//                  clipping fixed-width controls; UnitPin for the web store, which is the design 1:1
// Version: 0.4.0 - the theme's type: a size here is the design's CSS pixels and Pt() makes it the theme's points
//                  (the design's 14 px body is the theme's Body, every other size in its proportion - they
//                  were handed over as points, a third larger than drawn, and followed no font size or text
//                  scale); the body text in the theme's interface font, as the fields beside it are; Face
//                  names a text's font; every text is set again when the theme's fonts change
// Version: 0.3.0 - a dark look: each colour is a function (Panel(), TextSecondary() ...) - the design's token
//                  under a light look, the theme's role under a dark one - and every element styled here is
//                  styled again when the look changes
// Version: 0.2.1 - an eyebrow upper-cases any script, not only ASCII
// Version: 0.2.0 - the shop design: tokens, fonts, pills, the section helpers
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasChip.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"

#include <glib.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

namespace UltraStore::Ui::Theme {

// ===== colours (the design's tokens) =====
// The web store as HTML + JavaScript repeats these values as its CSS tokens
// (Apps/UltraStoreAdmin/core/WebStoreHtml.cpp, kLightTokens): change both.
//
// The light look is the design's tokens, as they are. The dark look is the
// framework theme's roles (UltraCanvasTheme.h), so the surfaces here and the
// elements that style themselves (fields, dropdowns, the downloads panel)
// are one dark look, with the design's blue tints and its green lifted to
// read on a dark panel. Which of the two is the desktop's, Appearance.conf's
// over it, or the look chosen for this program alone (Settings > Display >
// Theme). Each colour is a function read when an element is styled, and
// handed over uncalled where an element is to keep it (a Tone):
// UltraCanvasThemeFollow calls it again when the look changes, so an open
// window turns dark or light at once.
using Tone = UltraCanvas::UltraCanvasThemeFollow::Tone;

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline bool Dark() { return UltraCanvas::UltraCanvasTheme::Current().dark; }
// The design's token under a light look, the theme's role under a dark one.
inline UltraCanvas::Color Look(const UltraCanvas::Color& light, UltraCanvas::Color UltraCanvas::ThemeRoles::* dark) {
    return Dark() ? Roles().*dark : light;
}
// The design's token under a light look, a colour of its hue made for a dark panel under a dark one.
inline UltraCanvas::Color Look(const UltraCanvas::Color& light, const UltraCanvas::Color& dark) {
    return Dark() ? dark : light;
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

inline UltraCanvas::Color PageBackground() { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::ground); }   // the ground
inline UltraCanvas::Color Panel()          { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::panel); }    // a surface: the header, a card
inline UltraCanvas::Color PanelSoft()      { return Look({248, 250, 252}, &UltraCanvas::ThemeRoles::well); }     // #F8FAFC: the footer, a note
inline UltraCanvas::Color PanelMuted()     { return Look({241, 245, 249}, &UltraCanvas::ThemeRoles::raised); }   // #F1F5F9: the search pill, segments
inline UltraCanvas::Color Border()         { return Look({226, 232, 240}, &UltraCanvas::ThemeRoles::line); }     // #E2E8F0
inline UltraCanvas::Color BorderStrong()   { return Look({203, 213, 225}, &UltraCanvas::ThemeRoles::lineStrong); } // #CBD5E1: outlined buttons
inline UltraCanvas::Color TextPrimary()    { return Look({ 15,  23,  42}, &UltraCanvas::ThemeRoles::ink); }      // #0F172A, the ink
inline UltraCanvas::Color TextBody()       { return Look({ 51,  65,  85}, &UltraCanvas::ThemeRoles::ink); }      // #334155
inline UltraCanvas::Color TextSecondary()  { return Look({100, 116, 139}, &UltraCanvas::ThemeRoles::inkMuted); } // #64748B
inline UltraCanvas::Color TextMuted()      { return Look({148, 163, 184}, &UltraCanvas::ThemeRoles::inkFaint); } // #94A3B8
inline UltraCanvas::Color Accent()         { return Look({ 37,  99, 235}, &UltraCanvas::ThemeRoles::accent); }   // #2563EB, from the app icon
inline UltraCanvas::Color AccentHover()    { return Look({ 29,  78, 216}, &UltraCanvas::ThemeRoles::accentHover); } // #1D4ED8
inline UltraCanvas::Color AccentPressed()  { return Dark() ? Shade(Roles().accentHover, 20) : UltraCanvas::Color(30, 64, 175); } // #1E40AF
inline UltraCanvas::Color OnAccent()       { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::onAccent); }
inline UltraCanvas::Color AccentSoft()     { return Look({219, 234, 254}, &UltraCanvas::ThemeRoles::accentSoft); } // #DBEAFE: the soft pill, the selected nav
inline UltraCanvas::Color AccentSoftHover()   { return Dark() ? Shade(Roles().accentSoft, 14) : UltraCanvas::Color(191, 219, 254); }
inline UltraCanvas::Color AccentSoftPressed() { return Dark() ? Shade(Roles().accentSoft, 28) : UltraCanvas::Color(147, 197, 253); }
inline UltraCanvas::Color AccentSoftText() { return Look({ 29,  78, 216}, UltraCanvas::Color(147, 197, 253)); }  // blue text on a surface
// #EFF6FF, the hero's ground: under a dark look the same blue as a dark tint.
inline UltraCanvas::Color AccentFaint()    { return UltraCanvas::UltraCanvasTheme::Current().ForThisLook({239, 246, 255}); }
inline UltraCanvas::Color RowHover()       { return Look({241, 245, 249}, &UltraCanvas::ThemeRoles::hover); }
inline UltraCanvas::Color RowSelected()    { return Look({219, 234, 254}, &UltraCanvas::ThemeRoles::accentSoft); }
inline UltraCanvas::Color Danger()         { return Look({220,  38,  38}, &UltraCanvas::ThemeRoles::danger); }
inline UltraCanvas::Color DangerHover()    { return Dark() ? Shade(Roles().danger, 18) : UltraCanvas::Color(185, 28, 28); }
inline UltraCanvas::Color DangerPressed()  { return Dark() ? Shade(Roles().danger, -24) : UltraCanvas::Color(153, 27, 27); }
inline UltraCanvas::Color OnDanger()       { return Dark() ? InkOn(Roles().danger) : UltraCanvas::Color(255, 255, 255); }
inline UltraCanvas::Color Positive()       { return Look({ 21, 128,  61}, UltraCanvas::Color( 74, 222, 128)); }  // #15803D: "Free", "Installed"
inline UltraCanvas::Color Track()          { return Look({226, 232, 240}, &UltraCanvas::ThemeRoles::pressed); }   // behind a progress bar
// A field the page draws itself (a text area): white with the design's
// border, or the dark look's well and control border, as its fields have.
inline UltraCanvas::Color Field()          { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::well); }
inline UltraCanvas::Color FieldBorder()    { return Look({226, 232, 240}, &UltraCanvas::ThemeRoles::lineStrong); }
// A filled button that cannot be pressed: the design's pale tint, or the
// fill most of the way to the dark panel.
inline UltraCanvas::Color Faded(const UltraCanvas::Color& fill, const UltraCanvas::Color& lightTint) {
    return Dark() ? fill.Blend(Roles().panel, 0.6f) : lightTint;
}

// The three an element keeps (UltraCanvasThemeFollow): set now, and again
// when the look changes.
template <class E> void Fill(const std::shared_ptr<E>& e, Tone tone) { UltraCanvas::UltraCanvasThemeFollow::Fill(e, tone); }
template <class E> void Ink(const std::shared_ptr<E>& e, Tone tone) { UltraCanvas::UltraCanvasThemeFollow::Ink(e, tone); }
template <class E> void Frame(const std::shared_ptr<E>& e, float width, Tone tone, float radius = 0.0f);   // after Px

// ===== type =====
// Manrope carries the display text (the wordmark, headings, card titles):
// it ships in media/fonts, and a machine without it falls back to its
// sans-serif through fontconfig. Every other text is in the theme's
// interface font - the desktop's, or Appearance.conf's over it - as the
// fields, dropdowns, badges and the downloads panel beside it are, which
// take their font from the theme themselves; a code or a key in its
// monospace font.
inline const char* kDisplayFont = "Manrope";
enum class Face { Body, Display, Mono };
// A body face of the program's own, in place of the theme's: set before the
// first page is built. The web store's Inter - a browser has no desktop
// font to take, and its runtime carries Manrope and Inter alone
// (UCR_FONTS=subset), so the theme's family there names a font that is not
// in it.
inline std::string& BodyFontPin() { static std::string family; return family; }
inline std::string Family(Face face) {
    const UltraCanvas::ThemeFonts& fonts = UltraCanvas::UltraCanvasTheme::Current().fonts;
    switch (face) {
        case Face::Display: return kDisplayFont;
        case Face::Mono:    return fonts.mono.fontFamily;
        case Face::Body:    break;
    }
    return BodyFontPin().empty() ? fonts.ui.fontFamily : BodyFontPin();
}

// ===== the unit =====
// The design is drawn in CSS pixels around a 14 px body (13 px captions,
// 12 px eyebrows - the theme's Body, Caption and Small to the pixel), in
// 40 px pills, 20 px card padding, 300 px cards. Here that body is the
// theme's Body - the desktop's font size under its text scale, the size of
// every field and menu on the machine - and everything else keeps its
// proportion to it: Unit() is one pixel of the design in the window's
// pixels, 12/14 under a 9 pt desktop font, 16/14 under a 12 pt one, half as
// much again at a text scale of 1.5. So a longer or larger text never meets
// a control made for a smaller one, and the page is the design at any
// size. A number of the design reaches the framework through Px (a length)
// or Pt (a font size), or through a helper of this file, which all take the
// design's pixels; it is never handed over as it is.
constexpr float kDesignBody = 14.0f;
constexpr double kPixelsPerPoint = 96.0 / 72.0;   // the text engine's resolution, on every platform
// A unit of the program's own, in place of the theme's: set before the first
// page is built. The web store's 1 - a browser has no desktop text size, its
// zoom is the reader's scale, so the page is the design pixel for pixel.
inline float& UnitPin() { static float unit = 0.0f; return unit; }
inline float Unit() {
    if (UnitPin() > 0.0f) return UnitPin();
    const double body = UltraCanvas::UltraCanvasTheme::Current().FontSize(UltraCanvas::ThemeTextRole::Body);
    return static_cast<float>(body * kPixelsPerPoint / kDesignBody);
}
// A length of the design in whole pixels of the window; a hairline stays one.
inline float Px(float designPx) {
    if (designPx == 0.0f) return 0.0f;
    const float px = std::round(std::fabs(designPx) * Unit());
    return std::copysign(std::max(1.0f, px), designPx);
}
// A font size of the design, in the points the text engine takes, to the
// quarter point as the theme's own roles are: the theme's Body for the
// design's 14.
inline float Pt(float designPx) {
    return static_cast<float>(std::round(designPx * Unit() / kPixelsPerPoint * 4.0) / 4.0);
}

// A border of `width` pixels (a hairline is one at any size) with corners of
// the design's `radius`.
template <class E> void Frame(const std::shared_ptr<E>& e, float width, Tone tone, float radius) {
    UltraCanvas::UltraCanvasThemeFollow::Frame(e, width, tone, Px(radius));
}

// A face, a size of the design and a weight on an element with SetFont (a
// label), and again when the theme's fonts change.
template <class E>
void Type(const std::shared_ptr<E>& e, float designPx, UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal,
          Face face = Face::Body) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "type", [designPx, weight, face](E& x, const UltraCanvas::UltraCanvasTheme&) {
        x.SetFont(Family(face), Pt(designPx), weight);
    });
}

// A size of the design on an element that keeps its own font (a text
// area), and again when the theme's fonts change.
template <class E>
void TypeSize(const std::shared_ptr<E>& e, float designPx = kDesignBody) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "type", [designPx](E& x, const UltraCanvas::UltraCanvasTheme&) {
        x.SetFontSize(Pt(designPx));
    });
}

// ===== sizes: the design's pixels (Px) =====
constexpr float kPagePadding   = 24.0f;   // the gutter of a page
constexpr float kSectionGap    = 28.0f;   // between the sections of a page
constexpr float kGap           = 16.0f;   // between the parts of a section
constexpr float kInnerGap      = 8.0f;    // between the lines of a part
constexpr float kControlHeight = 40.0f;   // a pill button, a chip, a field
constexpr float kCardRadius    = 20.0f;
constexpr float kCardPadding   = 20.0f;
constexpr float kRowRadius     = 14.0f;
constexpr float kHeaderHeight  = 72.0f;
constexpr float kStatusHeight  = 24.0f;
constexpr float kCardWidth     = 300.0f;  // a card in the grids (they wrap)
constexpr float kAsideWidth    = 240.0f;  // the filter column of Categories
constexpr float kInfoWidth     = 320.0f;  // the information column of an app page

// In the flow of its container and never squeezed by it: a column's child
// keeps its measured height when the column is a viewport onto taller content
// (the scrollbar is the answer to that, not a shorter card), and an element
// made with x, y arguments is laid out, not pinned at them.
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

inline std::string AppIcon(const char* name) {
    return UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/" + name);
}

// ===== text =====
// A label that wraps to the width it is given and sizes to its lines.
// `size` is the design's, in its pixels (Pt).
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Text(const std::string& id, const std::string& text,
                                                           float size = kDesignBody,
                                                           UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal,
                                                           Tone color = TextPrimary,
                                                           Face face = Face::Body) {
    auto label = std::make_shared<UltraCanvas::UltraCanvasLabel>(id, text);
    Type(label, size, weight, face);
    Ink(label, color);
    label->SetWrap(UltraCanvas::TextWrap::WrapWordChar);
    label->SetAlignment(UltraCanvas::TextAlignment::Left, UltraCanvas::VerticalAlignment::Top);
    return Pin(label);
}

// Display text in Manrope: the page title, a section heading, a card title.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Display(const std::string& id, const std::string& text, float size = 22.0f,
                                                              Tone color = TextPrimary) {
    return Text(id, text, size, UltraCanvas::FontWeight::Bold, color, Face::Display);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Title(const std::string& id, const std::string& text) {
    return Display(id, text, 36.0f);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Heading(const std::string& id, const std::string& text) {
    return Display(id, text, 22.0f);
}

// A line under a heading, or a note.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Caption(const std::string& id, const std::string& text) {
    return Text(id, text, 13.0f, UltraCanvas::FontWeight::Normal, TextSecondary);
}

// The small bold uppercase label over a group ("CATEGORY", "FEATURED APP").
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Eyebrow(const std::string& id, const std::string& text,
                                                              Tone color = TextSecondary) {
    // A translation's letters too ("Catégorie" -> "CATÉGORIE"); a script
    // without case stays as it is.
    gchar* raised = g_utf8_strup(text.c_str(), static_cast<gssize>(text.size()));
    const std::string upper = raised ? std::string(raised) : text;
    g_free(raised);
    return Text(id, upper, 12.0f, UltraCanvas::FontWeight::Bold, color);
}

// ===== buttons =====
// Primary: the accent, white text. Soft: the pale accent with blue text -
// the card actions (Install, Try). Secondary: white with a border - Open,
// Settings. Ghost: no surface until hovered - the navigation, the links.
// Dark: the ink - a counter. Danger: red - Remove.
enum class ButtonKind { Primary, Soft, Secondary, Ghost, Dark, Danger };

inline UltraCanvas::ButtonStyle ButtonStyleFor(ButtonKind kind, float height = kControlHeight) {
    UltraCanvas::ButtonStyle s;
    s.borderWidth  = kind == ButtonKind::Secondary ? 1.0f : 0.0f;
    s.cornerRadius = Px(height) / 2.0f;   // a pill
    s.fontFamily   = Family(Face::Body);
    s.fontSize     = Pt(kDesignBody);
    s.fontWeight   = UltraCanvas::FontWeight::Bold;
    s.focusedColor = Accent();
    // A black line icon (Refresh, Settings, a link) in the text's colour on
    // a dark look, where it would not show; as it is drawn on a light one.
    s.useIconAsMask = Dark();
    switch (kind) {
        case ButtonKind::Primary:
            s.normalColor = Accent(); s.hoverColor = AccentHover(); s.pressedColor = AccentPressed();
            s.disabledColor = Faded(Accent(), UltraCanvas::Color(191, 205, 235, 255));
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = OnAccent();
            s.disabledTextColor = Dark() ? OnAccent().Blend(s.disabledColor, 0.35f) : OnAccent();
            s.borderColor = Accent();
            break;
        case ButtonKind::Soft:
            s.normalColor = AccentSoft(); s.hoverColor = AccentSoftHover(); s.pressedColor = AccentSoftPressed();
            s.disabledColor = PanelMuted();
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = AccentSoftText();
            s.disabledTextColor = TextMuted();
            s.borderColor = AccentSoft();
            break;
        case ButtonKind::Secondary:
            s.normalColor = Panel(); s.hoverColor = RowHover(); s.pressedColor = RowSelected();
            s.disabledColor = PanelMuted();
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = TextPrimary();
            s.disabledTextColor = TextMuted();
            s.borderColor = BorderStrong();
            break;
        case ButtonKind::Ghost:
            s.normalColor = UltraCanvas::Colors::Transparent; s.hoverColor = RowHover(); s.pressedColor = RowSelected();
            s.disabledColor = UltraCanvas::Colors::Transparent;
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = TextBody();
            s.disabledTextColor = TextMuted();
            s.borderColor = UltraCanvas::Colors::Transparent;
            s.fontWeight = UltraCanvas::FontWeight::Normal;
            break;
        case ButtonKind::Dark:
            // The ink as the fill: near-black with white text, or the dark
            // look's white ink with the ground's colour for the text.
            s.normalColor = TextPrimary();
            s.hoverColor = Dark() ? Shade(Roles().ink, -24) : UltraCanvas::Color(30, 41, 59, 255);
            s.pressedColor = Dark() ? Shade(Roles().ink, -48) : UltraCanvas::Color(51, 65, 85, 255);
            s.disabledColor = TextMuted();
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = s.disabledTextColor = Look(UltraCanvas::Colors::White, &UltraCanvas::ThemeRoles::ground);
            s.borderColor = TextPrimary();
            break;
        case ButtonKind::Danger:
            s.normalColor = Danger(); s.hoverColor = DangerHover(); s.pressedColor = DangerPressed();
            s.disabledColor = Faded(Danger(), UltraCanvas::Color(240, 180, 180, 255));
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = OnDanger();
            s.disabledTextColor = Dark() ? OnDanger().Blend(s.disabledColor, 0.35f) : OnDanger();
            s.borderColor = Danger();
            break;
    }
    return s;
}

// The kind's style on a button, and again from the new theme when the look
// changes. A later call for the same button replaces the earlier one (the
// navigation's pill lit, then not).
inline void Style(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b, ButtonKind kind, float height = kControlHeight) {
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style", [kind, height](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
        UltraCanvas::ButtonStyle s = ButtonStyleFor(kind, height);
        // What a page set on the button after it was made stays (a link's text to the left).
        const UltraCanvas::ButtonStyle& was = x.GetStyle();
        s.textAlign = was.textAlign; s.ellipsize = was.ellipsize; s.wrap = was.wrap; s.iconSpacing = was.iconSpacing;
        x.SetStyle(s);
    });
}

inline std::shared_ptr<UltraCanvas::UltraCanvasButton> Button(const std::string& id, const std::string& text,
                                                              float width, ButtonKind kind = ButtonKind::Secondary,
                                                              float height = kControlHeight) {
    auto b = UltraCanvas::CreateButton(id, 0, 0, Px(width), Px(height), text);
    Style(b, kind, height);
    return Pin(b);
}

// A pill chip: white with a border, the accent when selected.
inline UltraCanvas::ChipStyle ChipStyleFor() {
    UltraCanvas::ChipStyle s;
    s.fillColor = Panel();
    s.textColor = TextPrimary();
    s.borderColor = Border();
    s.hoverFillColor = RowHover();
    s.pressedFillColor = RowSelected();
    s.selectedFillColor = Accent();
    s.selectedTextColor = OnAccent();
    if (Dark()) {   // what the design leaves to the chip: the theme's, not the light defaults
        s.borderColor = BorderStrong();
        s.disabledFillColor = Panel();
        s.disabledTextColor = TextMuted();
        s.closeColor = TextSecondary();
        s.closeHoverColor = Danger();
        s.closeHoverBg = Roles().ink.WithAlpha(30);
    }
    s.height = Px(kControlHeight);
    s.cornerRadius = s.height / 2.0f;
    s.paddingH = Px(14.0f);
    s.iconSize = Px(s.iconSize);
    s.closeSize = Px(s.closeSize);
    s.spacing = Px(s.spacing);
    s.fontStyle.fontFamily = Family(Face::Body);
    s.fontStyle.fontSize = Pt(kDesignBody);
    return s;
}

// The design's chips on a group, and again when the look changes.
template <class G>
void ChipLook(const std::shared_ptr<G>& group) {
    UltraCanvas::UltraCanvasThemeFollow::Style(group, "chips", [](G& g, const UltraCanvas::UltraCanvasTheme&) {
        g.SetChipStyle(ChipStyleFor());
    });
}

// The search field: a grey pill without a border.
inline UltraCanvas::TextInputStyle SearchStyle(const UltraCanvas::TextInputStyle& base) {
    UltraCanvas::TextInputStyle s = base;
    s.backgroundColor = PanelMuted();
    s.borderColor = PanelMuted();
    s.focusBorderColor = Accent();
    s.textColor = TextPrimary();
    s.placeholderColor = TextSecondary();
    s.caretColor = TextPrimary();
    s.borderWidth = 1;
    s.borderRadius = static_cast<int>(Px(kControlHeight) / 2.0f);
    return s;
}

// The search pill on a field, and again when the look changes: the theme's
// own colours for what the pill does not name (the selection, the disabled
// field) under it, the theme's interface font at a size of the design (the
// body's, as every field has, unless one is given).
inline void SearchLook(const std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& input, float designPx = kDesignBody) {
    UltraCanvas::UltraCanvasThemeFollow::Style(input, "style", [designPx](UltraCanvas::UltraCanvasTextInput& i, const UltraCanvas::UltraCanvasTheme& theme) {
        UltraCanvas::TextInputStyle themed = UltraCanvas::TextInputStyle::FromTheme(theme, i.GetStyle());
        themed.fontStyle.fontSize = Pt(designPx);
        i.SetStyle(SearchStyle(themed));
    });
}

// ===== containers =====
// A container that arranges and never scrolls; `gap` in the design's pixels.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Row(const std::string& id, float gap = kInnerGap,
                                                              bool wrap = false) {
    auto row = std::make_shared<UltraCanvas::UltraCanvasContainer>(id);
    UltraCanvas::ContainerStyle style;
    style.autoShowScrollbars = false;
    row->SetContainerStyle(style);
    row->layout.SetFlexRow()
               .SetFlexWrap(wrap ? UltraCanvas::CSSLayout::FlexWrap::Wrap : UltraCanvas::CSSLayout::FlexWrap::NoWrap)
               .SetFlexGap(Px(gap))
               .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Center);
    return Pin(row);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Column(const std::string& id, float gap = kInnerGap) {
    auto col = std::make_shared<UltraCanvas::UltraCanvasContainer>(id);
    UltraCanvas::ContainerStyle style;
    style.autoShowScrollbars = false;
    col->SetContainerStyle(style);
    col->layout.SetFlexColumn()
               .SetFlexGap(Px(gap))
               .SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
    return Pin(col);
}

// A white card surface with the design's corners, a column; the dark look's panel.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Surface(const std::string& id, float gap = kInnerGap,
                                                                  Tone fill = Panel) {
    auto col = Column(id, gap);
    Fill(col, fill);
    Frame(col, 1.0f, Border, kCardRadius);
    col->SetPadding(Px(kCardPadding));
    return col;
}

// A grey row surface with smaller corners: a list entry.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> RowSurface(const std::string& id, float gap = kGap) {
    auto row = Row(id, gap);
    Fill(row, Panel);
    Frame(row, 1.0f, Border, kRowRadius);
    row->SetPadding(Px(12.0f), Px(16.0f));
    return row;
}

// A section: a heading with its line under it, and whatever follows.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Section(const std::string& id, const std::string& title,
                                                                  const std::string& subtitle = {}) {
    auto section = Column(id, kGap);
    auto head = Column(id + ".head", 4.0f);
    head->AddChild(Heading(id + ".title", title));
    if (!subtitle.empty()) head->AddChild(Caption(id + ".subtitle", subtitle));
    section->AddChild(head);
    return section;
}

// A 1 px line between two parts.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Rule(const std::string& id) {
    auto line = Row(id, 0);
    line->SetElementSize(UltraCanvas::CSSLayout::Dimension::Auto(), UltraCanvas::CSSLayout::Dimension::Px(1));
    Fill(line, Border);
    return line;
}

} // namespace UltraStore::Ui::Theme

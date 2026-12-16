// Apps/UltraStoreAdmin/ui/AdminTheme.h
// The admin window's look, after the UltraStore shop design (the canvas
// "UltraStore Shop Design", 2026-11-05, its admin artboards): the same
// tokens as the store's StoreTheme.h - a white ground, ink text, the
// UltraStore blue as the one accent, Manrope for display text (in
// media/fonts) over the theme's interface font for every other, at the
// theme's sizes, rounded surfaces and pill buttons - at the denser sizes a
// form of sixty fields needs. The few helpers every
// page uses: a wrapping text, a heading, a caption, a styled button, a
// plain row or column, a surface, and Field (a labelled control). Nothing
// here paints; the elements do.
// Version: 0.5.0 - one unit for type and geometry, as the store's StoreTheme.h 0.5.0: Unit() is one pixel of the
//                  design in the window's, Px() a length of the design, and every helper here takes the design's
//                  pixels and scales them, so a form keeps the design's proportions at any font size or text
//                  scale instead of clipping its fixed-width fields
// Version: 0.4.0 - the theme's type, as the store's StoreTheme.h 0.4.0: a size here is the design's CSS pixels and
//                  Pt() makes it the theme's points (they were handed over as points, a third larger than
//                  drawn, and followed no font size or text scale); the body text in the theme's interface
//                  font, as the fields beside it are; every text is set again when the theme's fonts change
// Version: 0.3.0 - a dark look: each colour is a function (Panel(), TextSecondary() ...) - the design's token
//                  under a light look, the theme's role under a dark one - and every element styled here is
//                  styled again when the look changes
// Version: 0.2.0 - the shop design's tokens, fonts and pills
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

namespace UltraStoreAdmin::Ui::Theme {

// ===== colours =====
// The light look is the design's tokens, as they are. The dark look is the
// framework theme's roles (UltraCanvasTheme.h), so the surfaces here and the
// elements that style themselves (fields, lists, the sidebar) are one dark
// look, with the design's status colours lifted to read on a dark panel.
// Which of the two is the desktop's, Appearance.conf's over it, or the look
// chosen for this program alone (Settings > Display > Theme). Each colour is
// a function read when an element is styled, and handed over uncalled where
// an element is to keep it (a Tone): UltraCanvasThemeFollow calls it again
// when the look changes, so an open window turns dark or light at once.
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
inline UltraCanvas::Color Panel()          { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::panel); }    // a surface
inline UltraCanvas::Color PanelSoft()      { return Look({248, 250, 252}, &UltraCanvas::ThemeRoles::well); }     // #F8FAFC, every other row
inline UltraCanvas::Color PanelMuted()     { return Look({241, 245, 249}, &UltraCanvas::ThemeRoles::ground); }   // #F1F5F9
inline UltraCanvas::Color Border()         { return Look({226, 232, 240}, &UltraCanvas::ThemeRoles::line); }     // #E2E8F0
inline UltraCanvas::Color BorderStrong()   { return Look({203, 213, 225}, &UltraCanvas::ThemeRoles::lineStrong); } // #CBD5E1
inline UltraCanvas::Color TextPrimary()    { return Look({ 15,  23,  42}, &UltraCanvas::ThemeRoles::ink); }      // #0F172A, the ink
inline UltraCanvas::Color TextBody()       { return Look({ 51,  65,  85}, &UltraCanvas::ThemeRoles::ink); }      // #334155
inline UltraCanvas::Color TextSecondary()  { return Look({100, 116, 139}, &UltraCanvas::ThemeRoles::inkMuted); } // #64748B
inline UltraCanvas::Color TextMuted()      { return Look({148, 163, 184}, &UltraCanvas::ThemeRoles::inkFaint); } // #94A3B8
inline UltraCanvas::Color Accent()         { return Look({ 37,  99, 235}, &UltraCanvas::ThemeRoles::accent); }   // #2563EB
inline UltraCanvas::Color AccentHover()    { return Look({ 29,  78, 216}, &UltraCanvas::ThemeRoles::accentHover); }
inline UltraCanvas::Color AccentPressed()  { return Dark() ? Shade(Roles().accentHover, 20) : UltraCanvas::Color(30, 64, 175); }
inline UltraCanvas::Color OnAccent()       { return Look({255, 255, 255}, &UltraCanvas::ThemeRoles::onAccent); }
inline UltraCanvas::Color AccentSoft()     { return Look({219, 234, 254}, &UltraCanvas::ThemeRoles::accentSoft); } // #DBEAFE
inline UltraCanvas::Color AccentSoftText() { return Look({ 29,  78, 216}, UltraCanvas::Color(147, 197, 253)); }  // blue text on a surface
inline UltraCanvas::Color RowHover()       { return Look({241, 245, 249}, &UltraCanvas::ThemeRoles::hover); }
inline UltraCanvas::Color RowSelected()    { return Look({219, 234, 254}, &UltraCanvas::ThemeRoles::accentSoft); }
inline UltraCanvas::Color Danger()         { return Look({220,  38,  38}, &UltraCanvas::ThemeRoles::danger); }
inline UltraCanvas::Color DangerHover()    { return Dark() ? Shade(Roles().danger, 18) : UltraCanvas::Color(185, 28, 28); }
inline UltraCanvas::Color DangerPressed()  { return Dark() ? Shade(Roles().danger, -24) : UltraCanvas::Color(153, 27, 27); }
inline UltraCanvas::Color OnDanger()       { return Dark() ? InkOn(Roles().danger) : UltraCanvas::Color(255, 255, 255); }
inline UltraCanvas::Color Positive()       { return Look({ 21, 128,  61}, UltraCanvas::Color( 74, 222, 128)); }  // published
inline UltraCanvas::Color Warning()        { return Look({180,  83,   9}, UltraCanvas::Color(251, 191,  36)); }  // not published yet
inline UltraCanvas::Color Track()          { return Look({226, 232, 240}, &UltraCanvas::ThemeRoles::lineStrong); } // behind a share bar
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
// As the store's (Apps/UltraStore/ui/StoreTheme.h, where the reasons are):
// Manrope carries the display text, the theme's interface font every other
// - the desktop's, or Appearance.conf's over it, as the fields, lists and
// the sidebar beside it are, which take their font from the theme
// themselves.
inline const char* kDisplayFont = "Manrope";
enum class Face { Body, Display, Mono };
inline std::string Family(Face face) {
    const UltraCanvas::ThemeFonts& fonts = UltraCanvas::UltraCanvasTheme::Current().fonts;
    switch (face) {
        case Face::Display: return kDisplayFont;
        case Face::Mono:    return fonts.mono.fontFamily;
        case Face::Body:    break;
    }
    return fonts.ui.fontFamily;
}

// ===== the unit =====
// As the store's (StoreTheme.h, where the reasons are). The design is drawn
// in CSS pixels around a 14 px body (13 px in tables and on buttons, 12 px
// captions), in 34 px fields and 180 px labels; here that body is the
// theme's Body - the desktop's font size under its text scale, the size of
// every field and menu on the machine - and everything else keeps its
// proportion to it: Unit() is one pixel of the design in the window's
// pixels. A number of the design reaches the framework through Px (a
// length) or Pt (a font size), or through a helper of this file, which all
// take the design's pixels; it is never handed over as it is.
constexpr float kDesignBody = 14.0f;
constexpr double kPixelsPerPoint = 96.0 / 72.0;   // the text engine's resolution, on every platform
inline float Unit() {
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

// ===== sizes: the store's, a notch denser for the forms; the design's pixels (Px) =====
constexpr float kPagePadding   = 24.0f;
constexpr float kGap           = 12.0f;
constexpr float kInnerGap      = 8.0f;
constexpr float kControlHeight = 34.0f;   // a pill button, a field
constexpr float kControlRadius = 17.0f;   // half the height: a pill
constexpr float kSurfaceRadius = 16.0f;
constexpr float kHeaderHeight  = 44.0f;
constexpr float kStatusHeight  = 24.0f;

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

// A label that wraps to the width it is given and sizes to its lines.
// `size` is the design's, in its pixels (Pt).
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Text(const std::string& id, const std::string& text,
                                                           float size = 13.0f,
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

// A page's heading, in Manrope.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Heading(const std::string& id, const std::string& text) {
    return Text(id, text, 24.0f, UltraCanvas::FontWeight::Bold, TextPrimary, Face::Display);
}

inline std::shared_ptr<UltraCanvas::UltraCanvasLabel> Caption(const std::string& id, const std::string& text) {
    return Text(id, text, 12.0f, UltraCanvas::FontWeight::Normal, TextSecondary);
}

// Primary: the accent, white text. Secondary: white with a border. Danger:
// red. All pills, in the theme's interface font.
enum class ButtonKind { Primary, Secondary, Danger };

inline UltraCanvas::ButtonStyle ButtonStyleFor(ButtonKind kind) {
    UltraCanvas::ButtonStyle s;
    s.borderWidth  = kind == ButtonKind::Secondary ? 1.0f : 0.0f;
    s.cornerRadius = Px(kControlHeight) / 2.0f;   // a pill
    s.fontFamily   = Family(Face::Body);
    s.fontSize     = Pt(13.0f);
    s.fontWeight   = UltraCanvas::FontWeight::Bold;
    s.focusedColor = Accent();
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
            s.disabledColor = PanelMuted();
            s.normalTextColor = s.hoverTextColor = s.pressedTextColor = TextPrimary();
            s.disabledTextColor = TextMuted();
            s.borderColor = BorderStrong();
            break;
    }
    return s;
}

// The kind's style on a button, and again from the new theme when the look changes.
inline void Style(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& b, ButtonKind kind) {
    UltraCanvas::UltraCanvasThemeFollow::Style(b, "style", [kind](UltraCanvas::UltraCanvasButton& x, const UltraCanvas::UltraCanvasTheme&) {
        x.SetStyle(ButtonStyleFor(kind));
    });
}

inline std::shared_ptr<UltraCanvas::UltraCanvasButton> Button(const std::string& id, const std::string& text,
                                                              float width, ButtonKind kind = ButtonKind::Secondary) {
    auto b = UltraCanvas::CreateButton(id, 0, 0, Px(width), Px(kControlHeight), text);
    Style(b, kind);
    return Pin(b);
}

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

// A rounded surface with the design's corners, a column: white, or the dark look's panel.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Surface(const std::string& id, float gap = kInnerGap) {
    auto col = Column(id, gap);
    Fill(col, Panel);
    Frame(col, 1.0f, Border, kSurfaceRadius);
    col->SetPadding(Px(20.0f));
    return col;
}

// A labelled control on one line: the label 180 wide, the control after it.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> Field(const std::string& id, const std::string& label,
                                                                const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& control,
                                                                bool grow = false) {
    auto row = Row(id, kGap);
    auto text = Text(id + ".label", label, 13.0f, UltraCanvas::FontWeight::Normal, TextBody);
    text->SetElementSize(UltraCanvas::CSSLayout::Dimension::Px(Px(180)), UltraCanvas::CSSLayout::Dimension::Auto());
    row->AddChild(text);
    Pin(control);
    if (grow) control->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(control);
    return row;
}

} // namespace UltraStoreAdmin::Ui::Theme

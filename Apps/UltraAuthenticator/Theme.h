// Apps/UltraAuthenticator/Theme.h
// One place for the app's colours, type sizes, metrics and the small styling
// helpers every screen uses.
//
// This exists so the window and the dialogs cannot drift apart. The first
// build styled each screen where it was built, and the result looked like
// three different programs: the same "secondary text" was three greys, and
// every dialog picked its own margin.
//
// Nothing here paints anything. These are values handed to catalogue elements
// through their own SetStyle/SetFont/SetTextColor/SetBorders APIs, per the
// framework rule that applications never hand-roll a widget. Under a dark
// look the colours are the framework theme's, as in UltraPassword
// (Apps/UltraPassword/ui/Theme.h), so the two vault apps read as one family.
//
// Version: 0.6.1 - the corners are the theme's
// Version: 0.6.0 - FitToLabel: a button as wide as its text in the person's language, the k* width its least
// Version: 0.5.0 - the colours are functions: the app's own palette under a light look, the framework
//                  theme's roles under a dark or a high-contrast one (the dialogs turned dark while
//                  the texts on them stayed dark ink); SetInk, SetFill, SetFrame and the Style helpers
//                  set them again when the look changes (UltraCanvasThemeFollow)
// Version: 0.4.0 - StyleSwitch: on-off switches in the accent blue
// Version: 0.3.0 - a known service's monogram takes its brand colour
// Version: 0.2.0 - button, input and card helpers; icons; monogram colours
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef AUTHENTICATOR_THEME_H
#define AUTHENTICATOR_THEME_H

#include "BrandColors.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraCanvasUtils.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
namespace Authenticator {
namespace Theme {

// ---------------------------------------------------------------------------
// Colour
// ---------------------------------------------------------------------------
// Each colour is a function, read when an element is styled: the app's own
// palette under a light look, the framework theme's role
// (UltraCanvasTheme.h) under a dark or a high-contrast one - the look of the
// dialogs' own surfaces, which the framework draws. An element styled
// through the helpers below is styled again when the look changes.
inline const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }
inline bool Dark() { return UltraCanvasTheme::Current().dark; }
// Whether the theme's roles stand in for the palette
inline bool Themed() { return Dark() || UltraCanvasTheme::Current().highContrast; }
// `a` moved toward `b` by t (0 = a, 1 = b)
inline Color Mix(const Color& a, const Color& b, float t) {
    auto mix = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(x + (static_cast<float>(y) - x) * t + 0.5f); };
    return Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), a.a);
}

// A near-white page with white cards, so a card reads as raised; a hairline
// border and rounded corners do the rest of the lifting.
inline Color PageBackground()  { return Themed() ? Roles().ground      : Color(245, 246, 248); }
inline Color CardBackground()  { return Themed() ? Roles().panel       : Color(255, 255, 255); }
inline Color CardBorder()      { return Themed() ? Roles().line        : Color(226, 229, 234); }
inline Color Divider()         { return Themed() ? Roles().line        : Color(234, 236, 240); }
// A field: white with the card's hairline, or the theme's inset well with
// the line that shows on it.
inline Color FieldBackground() { return Themed() ? Roles().well        : Color(255, 255, 255); }
inline Color FieldBorder()     { return Themed() ? Roles().lineStrong  : CardBorder(); }

inline Color TextPrimary()     { return Themed() ? Roles().ink         : Color( 24,  28,  35); }
inline Color TextSecondary()   { return Themed() ? Roles().inkMuted    : Color(104, 112, 125); }
inline Color TextMuted()       { return Themed() ? Roles().inkFaint    : Color(142, 150, 163); }

inline Color Accent()          { return Themed() ? Roles().accent      : Color( 37,  99, 235); }   // links, focus, primary action
inline Color AccentHover()     { return Themed() ? Roles().accentHover : Color( 29,  78, 216); }
inline Color AccentPressed()   { return Themed() ? Mix(Roles().accentHover, Roles().ink, 0.15f) : Color(30, 64, 175); }
inline Color AccentSoft()      { return Themed() ? Roles().accentSoft  : Color(232, 240, 254); }
inline Color OnAccent()        { return Themed() ? Roles().onAccent    : Color(255, 255, 255); }
inline Color Hover()           { return Themed() ? Roles().hover       : Color(241, 243, 246); }   // a ghost button under the pointer
inline Color Pressed()         { return Themed() ? Roles().pressed     : Color(226, 232, 240); }

inline Color Danger()          { return Themed() ? Roles().danger      : Color(197,  48,  48); }   // destructive actions
inline Color DangerSoft()      { return Themed() ? Mix(Roles().panel, Roles().danger, 0.18f) : Color(254, 236, 236); }
inline Color DangerPressed()   { return Themed() ? Mix(Roles().panel, Roles().danger, 0.30f) : Color(252, 215, 215); }

// The code itself: near-black with a touch of the accent, so the one thing
// the user came for is the strongest ink on the card without shouting.
inline Color CodeText()        { return Themed() ? Roles().ink         : Color( 22,  38,  84); }

// The countdown runs through these as the step expires. Colour is the second
// signal, not the only one: the number is always shown, because a user who
// cannot distinguish these greens and reds still needs to know. Lighter on a
// dark card, where the light look's would sink into it.
inline Color CountdownCalm()   { return Dark() ? Color( 74, 201, 152) : Color( 22, 128,  93); }   // plenty of time
inline Color CountdownWarn()   { return Dark() ? Color(240, 178,  84) : Color(181, 111,  16); }   // getting short
inline Color CountdownUrgent() { return Danger(); }                                                // about to roll over
inline Color CountdownTrack()  { return Themed() ? Roles().pressed     : Color(230, 233, 238); }   // the part already spent

// Seconds at or below which the countdown escalates.
constexpr uint32_t kCountdownWarnAt   = 10;
constexpr uint32_t kCountdownUrgentAt = 5;

inline Color CountdownColor(uint32_t secondsRemaining) {
    if (secondsRemaining <= kCountdownUrgentAt) return CountdownUrgent();
    if (secondsRemaining <= kCountdownWarnAt)   return CountdownWarn();
    return CountdownCalm();
}

// ---------------------------------------------------------------------------
// Following the look
// ---------------------------------------------------------------------------
// A colour handed over as the function that reads it - Theme::TextSecondary,
// not Theme::TextSecondary(): set now, and again whenever the look changes.
// A later call on the same element replaces the earlier (a status line that
// turns into an error).
using Tone = std::function<Color()>;

template <typename E>
inline void SetInk(const std::shared_ptr<E>& e, const Tone& tone) {
    UltraCanvasThemeFollow::Style(e, "ink", [tone](E& x, const UltraCanvasTheme&) { x.SetTextColor(tone()); });
}
template <typename E>
inline void SetFill(const std::shared_ptr<E>& e, const Tone& tone) {
    UltraCanvasThemeFollow::Style(e, "fill", [tone](E& x, const UltraCanvasTheme&) { x.SetBackgroundColor(tone()); });
}
template <typename E>
inline void SetFrame(const std::shared_ptr<E>& e, float width, const Tone& tone, float radius = 0.0f) {
    UltraCanvasThemeFollow::Style(e, "frame", [width, tone, radius](E& x, const UltraCanvasTheme&) { x.SetBorders(width, tone(), radius); });
}

// The round monogram at the left of a card. A well-known service gets its
// own brand colour (BrandColors.h - the colour, never the logo, which is a
// trademark); any other service a colour picked from its name, so one
// service keeps one colour across launches and two services next to each
// other are told apart at a glance - before the name is read.
inline Color NameColor(const std::string& name) {
    static const Color kPalette[] = {
        { 37,  99, 235},   // blue
        {124,  58, 237},   // violet
        {219,  39, 119},   // pink
        {220,  38,  38},   // red
        {234,  88,  12},   // orange
        {161,  98,   7},   // amber
        { 22, 163,  74},   // green
        { 13, 148, 136},   // teal
        {  8, 145, 178},   // cyan
        { 71,  85, 105},   // slate
    };
    // FNV-1a: stable across runs and platforms, unlike std::hash.
    uint32_t hash = 2166136261u;
    for (unsigned char c : name) {
        hash ^= c;
        hash *= 16777619u;
    }
    return kPalette[hash % (sizeof(kPalette) / sizeof(kPalette[0]))];
}

// How a card's monogram is drawn: the circle, the letter on it, and the
// hairline round a white circle (which would otherwise vanish into the card).
struct MonogramLook {
    Color fill;
    Color ink;
    Color border       = Color(0, 0, 0, 0);
    float borderWidth  = 0.0f;
};

inline MonogramLook MonogramLookFor(const std::string& name) {
    MonogramLook look;
    if (const BrandColor* brand = FindBrand(name)) {
        if (brand->letterOnWhite) {
            // White under a dark look too: the brand's colour is for white.
            look.fill        = Color(255, 255, 255);
            look.ink         = BrandRgb(*brand);
            look.border      = CardBorder();
            look.borderWidth = 1.0f;
            return look;
        }
        look.fill = BrandRgb(*brand);
    } else {
        look.fill = NameColor(name);
    }
    // Several brand colours are light; their letter is dark.
    look.ink = MonogramInkFor(look.fill);
    // A black or navy circle would sink into a dark card: a hairline round it.
    if (Dark() && UltraCanvasTheme::Contrast(look.fill, CardBackground()) < 1.5) {
        look.border      = Roles().lineStrong;
        look.borderWidth = 1.0f;
    }
    return look;
}

// ---------------------------------------------------------------------------
// Type
// ---------------------------------------------------------------------------
// The code is the one thing a user is here to read, usually while typing it
// into another window, so it is by far the largest text on screen.
inline const std::string kUiFont   = "Sans";
// Digit shapes must not shift as the code changes, or the row jitters once a
// second. A monospaced face is the fix.
inline const std::string kCodeFont = "Monospace";

constexpr float kSizeTitle     = 19.0f;
constexpr float kSizeHeading   = 15.0f;
constexpr float kSizeCode      = 28.0f;
constexpr float kSizeBody      = 13.0f;
constexpr float kSizeSecondary = 12.0f;
constexpr float kSizeSmall     = 11.0f;

// ---------------------------------------------------------------------------
// Metrics
// ---------------------------------------------------------------------------
constexpr long kMargin      = 22;   // page gutter
constexpr long kCardPadding = 16;
constexpr long kCardGap     = 10;
// Tall enough for three stacked bands — identity, subtitle, code — each with
// its own padding. At 86 the code label ran flush into the bottom border and
// the HOTP button was clipped against it.
constexpr long kCardHeight  = 104;
constexpr float kCardRadius = UltraCanvas::ThemeRadius::Surface;

constexpr long  kButtonHeight  = 32;
constexpr long  kButtonGap     = 8;
constexpr float kButtonRadius  = UltraCanvas::ThemeRadius::Control;
constexpr long  kIconButton    = 30;   // square, icon-only (a card's actions)
constexpr int   kIconSize      = 16;
constexpr long  kMonogramSize  = 40;
// The countdown ring. The gauge keeps its ring at least 40 px across and pads
// it, so the element is larger than the ring it draws.
constexpr long  kRingBox       = 64;

// The least width of each button (FitToLabel): what its English text needs.
// A longer language makes it wider, so a button never has a fixed place to
// the right of another one.
constexpr long kButtonScan     = 146;
constexpr long kButtonEnterKey = 116;
constexpr long kButtonBackup   = 110;
constexpr long kButtonRestore  = 110;
constexpr long kButtonPassword = 118;
constexpr long kButtonLock     = 84;
constexpr long kButtonNext     = 122;
constexpr long kButtonDialog   = 100;   // OK / Cancel at the foot of a dialog

// ---------------------------------------------------------------------------
// Icons
// ---------------------------------------------------------------------------
// media/icons/authenticator/<name>.svg — one-colour line icons, drawn as a
// mask in the button's text colour (see that folder's README).
inline std::string IconPath(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/authenticator/" + name + ".svg");
}

// ---------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------
// Primary: the one action a screen is for (Scan, Unlock, Add, Save).
inline ButtonStyle PrimaryButton() {
    ButtonStyle s;
    s.normalColor       = Accent();
    s.hoverColor        = AccentHover();
    s.pressedColor      = AccentPressed();
    s.disabledColor     = Dark() ? Mix(Accent(), CardBackground(), 0.6f) : Color(191, 205, 235, 255);
    s.normalTextColor   = OnAccent();
    s.hoverTextColor    = OnAccent();
    s.pressedTextColor  = OnAccent();
    s.disabledTextColor = Dark() ? TextSecondary() : Colors::White;
    s.borderWidth       = 0.0f;
    s.borderColor       = Accent();
    if (Themed()) s.focusedColor = Roles().focus;
    s.cornerRadius      = kButtonRadius;
    s.fontFamily        = kUiFont;
    s.fontSize          = kSizeSecondary;
    s.fontWeight        = FontWeight::Bold;
    return s;
}

// Secondary: everything else that sits in a row of buttons.
inline ButtonStyle SecondaryButton() {
    ButtonStyle s;
    s.normalColor       = CardBackground();
    s.hoverColor        = Hover();
    s.pressedColor      = Pressed();
    s.disabledColor     = PageBackground();
    s.normalTextColor   = TextPrimary();
    s.hoverTextColor    = TextPrimary();
    s.pressedTextColor  = TextPrimary();
    s.disabledTextColor = TextMuted();
    s.borderWidth       = 1.0f;
    s.borderColor       = CardBorder();
    if (Themed()) s.focusedColor = Roles().focus;
    s.cornerRadius      = kButtonRadius;
    s.fontFamily        = kUiFont;
    s.fontSize          = kSizeSecondary;
    return s;
}

// Ghost: no fill until the pointer is over it — the icon buttons on a card,
// which would otherwise put three boxes on every row.
inline ButtonStyle GhostButton() {
    ButtonStyle s = SecondaryButton();
    s.normalColor     = Colors::Transparent;
    s.borderWidth     = 0.0f;
    s.normalTextColor = TextSecondary();
    s.hoverTextColor  = TextPrimary();
    return s;
}

// A ghost button whose action destroys something: red ink, red wash on hover.
inline ButtonStyle GhostDangerButton() {
    ButtonStyle s = GhostButton();
    s.hoverColor       = DangerSoft();
    s.pressedColor     = DangerPressed();
    s.normalTextColor  = TextSecondary();
    s.hoverTextColor   = Danger();
    s.pressedTextColor = Danger();
    return s;
}

// A button in one of the looks above: the style now, and its colours alone
// when the look changes (its icon stays as set since).
inline void StyleButton(const std::shared_ptr<UltraCanvasButton>& b,
                        ButtonStyle (*look)(),
                        const std::string& icon = std::string()) {
    if (!b) return;
    b->SetStyle(look());
    UltraCanvasThemeFollow::Style(b, "style", [look](UltraCanvasButton& x, const UltraCanvasTheme&) {
        const ButtonStyle from = look();
        ButtonStyle to = x.GetStyle();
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
    if (!icon.empty()) {
        b->SetIcon(IconPath(icon));
        b->SetIconPosition(ButtonIconPosition::Left);
        b->SetIconSize(kIconSize, kIconSize);
        b->SetIconSpacing(8);
        b->SetUseIconAsMask(true);
    }
}

inline void StylePrimary(const std::shared_ptr<UltraCanvasButton>& b,
                         const std::string& icon = std::string()) {
    StyleButton(b, &PrimaryButton, icon);
}
inline void StyleSecondary(const std::shared_ptr<UltraCanvasButton>& b,
                           const std::string& icon = std::string()) {
    StyleButton(b, &SecondaryButton, icon);
}

// As wide as its text, and at least `minWidth`. Its neighbours have to give
// way, so it belongs in a flex row and not at a fixed x: a button drawn wider
// than the room it was given covered the icon beside it.
inline void FitToLabel(const std::shared_ptr<UltraCanvasButton>& b, float minWidth = 0.0f) {
    if (!b) return;
    b->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = b->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    if (minWidth > 0.0f) limits.minWidth = CSSLayout::Dimension::Px(minWidth);
    b->boxConstraints = limits;
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

// An icon-only button. The tooltip carries the words the button has no room
// for, so the action is still named on hover and to a screen reader.
inline void StyleIconButton(const std::shared_ptr<UltraCanvasButton>& b,
                            const std::string& icon, const std::string& tooltip,
                            bool danger = false) {
    if (!b) return;
    StyleButton(b, danger ? &GhostDangerButton : &GhostButton);
    b->SetText("");
    b->SetIcon(IconPath(icon));
    b->SetIconPosition(ButtonIconPosition::Center);
    b->SetIconSize(kIconSize, kIconSize);
    b->SetUseIconAsMask(true);
    b->SetTooltip(tooltip);
}

// ---------------------------------------------------------------------------
// Inputs
// ---------------------------------------------------------------------------
// `base` with the theme's field colours (caret, selection, disabled ...) and
// this app's face, border and text over them.
inline TextInputStyle InputStyle(const TextInputStyle& base) {
    TextInputStyle s = TextInputStyle::FromTheme(UltraCanvasTheme::Current(), base);
    s.fontStyle        = base.fontStyle;
    s.backgroundColor  = FieldBackground();
    s.borderColor      = FieldBorder();
    s.focusBorderColor = Accent();
    s.validBorderColor = FieldBorder();
    s.textColor        = TextPrimary();
    s.placeholderColor = TextMuted();
    s.selectionColor   = Accent().WithAlpha(Themed() ? 100 : 70);
    s.caretColor       = TextPrimary();
    s.borderRadius     = static_cast<int>(kButtonRadius);
    s.paddingLeft      = 10;
    s.paddingRight     = 10;
    return s;
}
inline void StyleInput(const std::shared_ptr<UltraCanvasTextInput>& in) {
    UltraCanvasThemeFollow::Style(in, "style", [](UltraCanvasTextInput& x, const UltraCanvasTheme&) {
        x.SetStyle(InputStyle(x.GetStyle()));
    });
}

inline void StyleDropdown(const std::shared_ptr<UltraCanvasDropdown>& dd) {
    UltraCanvasThemeFollow::Style(dd, "style", [](UltraCanvasDropdown& x, const UltraCanvasTheme& theme) {
        DropdownStyle s = DropdownStyle::FromTheme(theme, x.GetStyle());
        if (!Themed()) {
            s.borderColor        = CardBorder();
            s.focusBorderColor   = Accent();
            s.listBorderColor    = CardBorder();
            s.hoverColor         = Hover();
            s.pressedColor       = Pressed();
            s.itemHoverColor     = Hover();
            s.itemSelectedColor  = AccentSoft();
            s.normalTextColor    = TextPrimary();
        }
        x.SetStyle(s);
    });
}

// The framework's switch is green when on; here it is the accent blue, like
// every other "this is selected" in the app, on a neutral grey when off.
inline void StyleSwitch(const std::shared_ptr<UltraCanvasSwitch>& sw) {
    UltraCanvasThemeFollow::Style(sw, "style", [](UltraCanvasSwitch& x, const UltraCanvasTheme& theme) {
        SwitchVisualStyle s = SwitchVisualStyle::FromTheme(theme, x.GetVisualStyle());
        if (!Themed()) {
            s.trackOnColor           = Accent();
            s.trackOffColor          = Color(209, 213, 219, 255);
            s.trackBorderColor       = CardBorder();
            s.thumbBorderColor       = CardBorder();
            s.thumbIconOnColor       = Accent();
            s.sideLabelActiveColor   = TextPrimary();
            s.sideLabelInactiveColor = TextSecondary();
        }
        x.SetVisualStyle(s);
    });
}

// ---------------------------------------------------------------------------
// Surfaces
// ---------------------------------------------------------------------------
inline void ApplyCard(const std::shared_ptr<UltraCanvasContainer>& c,
                      float radius = kCardRadius) {
    if (!c) return;
    SetFill(c, CardBackground);
    SetFrame(c, 1.0f, CardBorder, radius);
}

} // namespace Theme
} // namespace Authenticator
} // namespace UltraCanvas

#endif // AUTHENTICATOR_THEME_H

// include/UltraCanvasTheme.h
// The framework theme: the colour roles an element reads so that a window's
// dark or light look is one object every element sees, not a style struct
// filled by hand per element. A role is named for what it is for (the
// panel, the ink, the accent, the focus ring), never for what it looks
// like, so an application fills the roles from its own design tokens once
// and every element that reads the theme follows. An element with colours
// of its own beyond the shared roles - a timeline's clip kinds, a chart's
// series - reads them as named element roles ("video-timeline.playhead")
// with a fallback it derives from the shared ones, so a theme that does not
// name them still looks right.
//
// There is no automatic re-style: an element takes its colours when its
// style is set (ElementStyle::FromTheme), and the application re-applies
// the elements it built when it switches theme, as it re-applies anything
// else that depends on the window's look.
//
// The font half of a look lives here too (ThemeFonts): the interface font
// and the monospace font at a base size, the host's text scale over them,
// and a size per text role (Body, Caption, Small, Heading, Title). FromHost
// builds the theme a desktop asks for - Light or Dark, the high-contrast
// variant of either, the desktop's accent derived into the five accent
// roles, its fonts - from what UltraCanvasHostAppearance read; the
// application's theme policy (ThemePolicy, UltraCanvasApplication) applies
// it at start and on every host change.
// Version: 1.10.0 - ThemeShape: the corners of a control, a surface and a mark, the focus line;
//                  ThemeRadius for a style that takes them, RowHeight for the rows of an opened list
// Version: 1.9.0 - ThemeShape: the scrollbar every element draws (ThemeScrollbar) and the choice of corners;
//                  FromHost fills it, TakeHostShape for an Own provider
// Version: 1.8.0 - AdaptDocumentColorToPage (from UltraCanvasRichTextEdit.h): the spreadsheet reads it too
// Version: 1.7.0 - IsStockBlue / Accented: a style's stock blue read as the accent
// Version: 1.6.0 - DeriveAccent: under a dark look accentSoft stands out from panel
// Version: 1.5.0 - DeriveAccent: white text on any mid-tone accent, never black on Windows blue
// Version: 1.4.0 - ForDarkLook: a colour chosen for the light look, its lightness turned over
// Version: 1.3.0 - TakeHostFonts: the host's fonts and scale onto a theme, for an Own provider
// Version: 1.2.0 - ThemeFonts and ThemeTextRole; LightHighContrast / DarkHighContrast;
//                  FromHost with DeriveAccent; ThemePolicy (T3 of the host theme proposal)
// Version: 1.1.0 - change handlers (AddChangeHandler / RemoveChangeHandler), called after SetCurrent
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasHostAppearance.h"
#include "UltraCanvasRenderContext.h"

#include <functional>
#include <string>
#include <unordered_map>

namespace UltraCanvas {

// The roles every themed element reads
struct ThemeRoles {
    // surfaces, back to front: the window ground and gutters, a panel, an
    // inset well (fields, lanes), a raised surface (headers, menus, buttons
    // at rest), the hover fill, the pressed fill
    Color ground, panel, well, raised, hover, pressed;
    // hairline dividers; control borders and strong ticks
    Color line, lineStrong;
    // text and icons: primary, secondary, placeholders and disabled
    Color ink, inkMuted, inkFaint;
    // the one accent: fills, selection rings; its hover; the tint behind a
    // selected row; text on the accent
    Color accent, accentHover, accentSoft, onAccent;
    // the keyboard focus ring; destructive actions and errors
    Color focus, danger;
};

// The text roles an element's text plays; the size of each is a ratio of
// the base size (ThemeFonts::ui.fontSize): Body 1.0, Caption 0.92 (the 11 pt
// of a 12 pt base), Small 0.85, Heading 1.25, Title 1.5; Mono is the
// monospace font at the body size.
enum class ThemeTextRole { Body, Caption, Small, Heading, Title, Mono };

// The font half of a look: the interface font and the monospace font with
// their base sizes in points, and the host's text scale over them (the
// per-window DPI is applied after, by the window).
struct ThemeFonts {
    FontStyle ui;          // Segoe UI 9, SF 13, Cantarell 11, the bundled Ubuntu 12
    FontStyle mono;        // Consolas, Menlo, the GNOME monospace font, Ubuntu Mono 12
    double scale = 1.0;    // Windows "Text size", GNOME text-scaling-factor
    ThemeFonts();          // the bundled Ubuntu 12 and Ubuntu Mono 12
};

// The one scrollbar (UltraCanvasScrollbarPainter.h), in logical pixels. A
// layout keeps Gutter() free for it.
struct ThemeScrollbar {
    int thumb = 8;              // the bar itself, thumb and track
    int inset = 2;              // to the edge, to the content, and at its two ends
    int minThumb = 30;          // the thumb is never shorter
    bool round = true;          // fully round ends; square under CornerStyle::Square
    bool alwaysShown = true;    // false: while the pointer is over the view, and as it scrolls
    int Gutter() const { return thumb + 2 * inset; }
    bool operator==(const ThemeScrollbar&) const = default;
};

// What a style's corner radius says instead of a number while the theme
// decides it: which kind of thing the corners belong to. It is looked up each
// time it is drawn (ThemeShape::Corners), so a changed setting reaches what
// is on the screen; a style that states a radius of 0 or more keeps it.
namespace ThemeRadius {
    inline constexpr float Control = -1.0f;   // what one presses or types into: button, field, dropdown, tag input
    inline constexpr float Surface = -2.0f;   // what lies over the page: menu, opened list, tooltip, dialog, card
    inline constexpr float Mark = -3.0f;      // what is small: checkbox, swatch, the highlight of a row
}

// The shape half of a look: what is not a colour and not a font.
struct ThemeShape {
    ThemeScrollbar scrollbar;
    // The person's choice of corners; the scrollbar's ends follow it, and
    // the three radii are what it stands for.
    CornerStyle corners = CornerStyle::Soft;
    float controlRadius = 4.0f;    // 0, 4 or 8 px: Square, Soft, Round
    float surfaceRadius = 8.0f;    // 0, 8 or 12
    float markRadius = 3.0f;       // 0, 3 or 5
    float focusWidth = 2.0f;       // the line around what has the keyboard
    // The radius a style means: one of ThemeRadius as this shape has it, a
    // number of 0 or more as it is.
    float Corners(float stated) const {
        if (stated >= 0.0f) return stated;
        return stated == ThemeRadius::Surface ? surfaceRadius : stated == ThemeRadius::Mark ? markRadius : controlRadius;
    }
    // The three radii of a choice of corners
    void SetCorners(CornerStyle choice);
    // 6, 8 or 12 px by host.scrollbarWidth, hidden while not in use by
    // host.scrollbarShow (under AsDesktop, by host.overlayScrollbars); the
    // corners by host.corners. Pure.
    static ThemeShape FromHost(const HostAppearance& host);
    bool operator==(const ThemeShape&) const = default;
};

// What the application's theme follows (UltraCanvasApplication::SetThemePolicy).
enum class ThemePolicy {
    FollowHost,   // the default: FromHost(GetHostAppearance()), again on every host change
    Light,        // the framework's Light(), the host's fonts
    Dark,         // Dark(), the host's fonts
    Own           // the application sets its theme itself; a provider may build it from the host
};

class UltraCanvasTheme {
public:
    std::string name;                   // "Light", "Dark", "Host Dark", an app's own
    bool dark = false;                  // what an element's own presets should assume
    bool highContrast = false;          // the high-contrast variant: every ink at 7:1
    ThemeRoles roles;
    ThemeFonts fonts;
    ThemeShape shape;

    // The size a text role gets, in points: the base size by the role's
    // ratio by the host's scale; and the font itself - the interface font
    // at that size, the monospace font for Mono.
    double FontSize(ThemeTextRole role) const;
    FontStyle Font(ThemeTextRole role) const;
    // The height of a row in what a control opens - a menu, a dropdown's
    // list, an auto-complete: the body text's line with 5 px above and
    // below, so it grows with the text. 28 px at the bundled 12 pt.
    int RowHeight() const;

    // Roles an element adds beyond the shared ones, by name
    // ("video-timeline.clip-video-edge"): the app sets them from its design,
    // the element reads them with a fallback of its own
    void SetRole(const std::string& role, const Color& color) { elementRoles[role] = color; }
    bool HasRole(const std::string& role) const { return elementRoles.count(role) > 0; }
    Color Role(const std::string& role, const Color& fallback) const {
        auto found = elementRoles.find(role);
        return found == elementRoles.end() ? fallback : found->second;
    }
    const std::unordered_map<std::string, Color>& ElementRoles() const { return elementRoles; }

    // The framework's two looks: Light from the colours the elements default
    // to (Colors::WindowBackground, ButtonFace, Selection ...), Dark from the
    // greys the dark menu, tooltip and text area already use
    static UltraCanvasTheme Light();
    static UltraCanvasTheme Dark();
    // Black on white and white on black, every ink at 7:1, for a desktop
    // that asks for high contrast.
    static UltraCanvasTheme LightHighContrast();
    static UltraCanvasTheme DarkHighContrast();

    // The theme a desktop asks for: Light() or Dark() by host.dark, the
    // high-contrast variant by host.highContrast, the accent roles derived
    // from host.accent when it has one, the fonts, the text scale and the
    // shape the host's; named "Host Light", "Host Dark", "Host Light High Contrast",
    // "Host Dark High Contrast".
    static UltraCanvasTheme FromHost(const HostAppearance& host);

    // A colour an element or a page chose for the light look - a pale
    // panel, a grey caption, an unlit segment - for a dark one: its
    // lightness turned over into the dark look's range (white lands near
    // the panel, black near white ink), its hue kept and a pale tint's
    // saturation softened, so a pale green panel becomes a dark green one
    // and dark grey text light grey. Alpha is kept. Pure.
    static Color ForDarkLook(const Color& lightLookColour);
    // ForDarkLook under a dark theme, the colour unchanged under a light one
    Color ForThisLook(const Color& lightLookColour) const {
        return dark ? ForDarkLook(lightLookColour) : lightLookColour;
    }
    // The host's fonts and text scale onto this theme, as FromHost puts
    // them: the interface font and the monospace font where the host names
    // one, the scale where it is positive; the theme's own stay otherwise.
    // An Own provider calls it on the theme it built, so the application's
    // colours come with the desktop's fonts.
    void TakeHostFonts(const HostAppearance& host);
    // The person's scrollbars and corners onto this theme (ThemeShape::
    // FromHost); an Own provider calls it beside TakeHostFonts.
    void TakeHostShape(const HostAppearance& host) { shape = ThemeShape::FromHost(host); }

    // One accent into the five accent roles, over the roles' surfaces:
    // `onAccent` is white on any accent white already reaches 3:1 on (the
    // blues, reds, purples a desktop offers - never black on a mid blue,
    // which WCAG 2 scores high but reads badly), the dark ink only on a
    // light accent (yellow, pastels); `accent` is darkened (white text) or
    // lightened (dark ink) until that text reaches `onAccentContrast` on it
    // (4.5:1, 7:1 for high contrast); `accentHover` is the accent moved 8 % toward
    // the ink; `accentSoft` the accent at 14 % over panel when light, at
    // 18 % when dark - more (to 60 %, the accent lightened where that is not
    // enough) until it reaches 1.4:1 on panel, ink keeping 7:1 and inkMuted
    // 4.5:1 on it; `focus` the accent unless it fails 3:1 on ground, then
    // lineStrong. Pure.
    static ThemeRoles DeriveAccent(ThemeRoles roles, const Color& accent, bool dark, double onAccentContrast = 4.5);
    // The stock blue an element's style was given as its default before
    // that colour came from the theme - Colors::Selection (0,120,215) and
    // the 0,122,204 some diagrams chose - stands for the accent: Accented
    // gives the accent of the theme in force with the colour's own alpha
    // (a 40-alpha selection wash stays a wash), any other colour as it is.
    // An element whose style is not built from the theme reads its accent
    // colours through it when it draws, so they follow the desktop's accent
    // while a colour the application chose stays.
    static bool IsStockBlue(const Color& color);
    static Color Accented(const Color& color);
    // WCAG 2 relative luminance and contrast ratio (1 to 21). Pure.
    static double Luminance(const Color& color);
    static double Contrast(const Color& a, const Color& b);

    // The theme in force: Light until an application sets another. Read it
    // where a style is built with no theme given; set it before building the
    // window, and again to switch: every change handler is called after it,
    // and the application's walks its windows so that each element that
    // follows the theme (UltraCanvasUIElement::SetFollowTheme) re-styles
    // itself. An element styled by hand keeps its look.
    static const UltraCanvasTheme& Current();
    static void SetCurrent(const UltraCanvasTheme& theme);

    // Called after SetCurrent with the new theme. The application installs
    // one at start-up; an app with panels of its own may add another and
    // remove it by the id returned.
    using ChangeHandler = std::function<void(const UltraCanvasTheme&)>;
    static int AddChangeHandler(ChangeHandler handler);
    static void RemoveChangeHandler(int id);

private:
    std::unordered_map<std::string, Color> elementRoles;
};

// A colour a document states (for white paper) as it reads on `page` with
// the view's `ink`: unchanged on a light page; on a dark one its lightness
// is turned over and fitted between the page's and the ink's, its hue kept.
Color AdaptDocumentColorToPage(const Color& color, const Color& page, const Color& ink);

// The radius a style means in the theme in force (ThemeShape::Corners), and
// the same for a box of that size: never more than half its shorter side, so
// a small button under round corners is a pill and not a knot.
inline float ThemeCorners(float stated) { return UltraCanvasTheme::Current().shape.Corners(stated); }
float ThemeCorners(float stated, double width, double height);

} // namespace UltraCanvas

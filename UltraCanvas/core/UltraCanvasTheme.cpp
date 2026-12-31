// core/UltraCanvasTheme.cpp
// Version: 1.10.0 - ThemeShape::SetCorners, RowHeight, ThemeCorners
// Version: 1.9.0 - ThemeShape::FromHost, FromHost with the shape
// Version: 1.8.0 - AdaptDocumentColorToPage
// Version: 1.7.0 - IsStockBlue / Accented
// Version: 1.6.0 - DeriveAccent: the dark accentSoft stands out from panel (1.4:1)
// Version: 1.5.0 - DeriveAccent: white text on any mid-tone accent (never black on Windows blue)
// Version: 1.4.0 - ForDarkLook
// Version: 1.3.0 - TakeHostFonts, FromHost through it
// Version: 1.3.0 - ThemeFonts and the text roles' sizes; LightHighContrast / DarkHighContrast;
//                  FromHost with DeriveAccent and the contrast measure (T3 of the host theme proposal)
// Version: 1.2.0 - Light's lineStrong meets 3:1 on panel and raised (a mid grey, not ButtonShadow)
// Version: 1.1.0 - change handlers
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace UltraCanvas {

namespace {
UltraCanvasTheme& CurrentStorage() {
    static UltraCanvasTheme current = UltraCanvasTheme::Light();
    return current;
}
struct Handler { int id; UltraCanvasTheme::ChangeHandler fn; };
std::vector<Handler>& Handlers() {
    static std::vector<Handler> handlers;
    return handlers;
}
int& NextHandlerId() {
    static int next = 1;
    return next;
}
}

UltraCanvasTheme UltraCanvasTheme::Light() {
    UltraCanvasTheme t;
    t.name = "Light";
    t.dark = false;
    ThemeRoles& r = t.roles;
    r.ground = Colors::WindowBackground;
    r.panel = Colors::White;
    r.well = Color(248, 248, 248);
    r.raised = Color(250, 250, 250);
    r.hover = Colors::SelectionHover;
    r.pressed = Color(204, 228, 247);
    r.line = Color(222, 222, 222);
    // Not ButtonShadow (160): that is 2.6:1 on white, and a control border
    // a following element draws is to reach 3:1 on panel and raised
    r.lineStrong = Color(128, 128, 128);
    r.ink = Colors::TextDefault;
    r.inkMuted = Color(90, 90, 90);
    r.inkFaint = Colors::TextDisabled;
    r.accent = Colors::Selection;
    r.accentHover = Color(16, 110, 190);
    r.accentSoft = Colors::SelectionHover;
    r.onAccent = Colors::White;
    r.focus = Colors::Selection;
    r.danger = Color(196, 43, 28);
    return t;
}

UltraCanvasTheme UltraCanvasTheme::Dark() {
    UltraCanvasTheme t;
    t.name = "Dark";
    t.dark = true;
    ThemeRoles& r = t.roles;
    r.ground = Color(24, 24, 24);
    r.panel = Color(30, 30, 30);
    r.well = Color(36, 36, 36);
    r.raised = Color(44, 44, 44);
    r.hover = Color(58, 58, 58);
    r.pressed = Color(70, 70, 70);
    r.line = Color(52, 52, 52);
    r.lineStrong = Color(120, 120, 120);
    // White, as the Windows and GNOME dark looks write their text: 235 read
    // greyer than the native window beside it. The muted and faint inks
    // keep the steps below it.
    r.ink = Color(255, 255, 255);
    r.inkMuted = Color(190, 190, 190);
    r.inkFaint = Color(150, 150, 150);
    r.accent = Color(77, 166, 255);
    r.accentHover = Color(102, 180, 255);
    r.accentSoft = Color(36, 62, 88);
    r.onAccent = Color(10, 20, 30);
    r.focus = Color(77, 166, 255);
    r.danger = Color(255, 111, 97);
    return t;
}

UltraCanvasTheme UltraCanvasTheme::LightHighContrast() {
    UltraCanvasTheme t;
    t.name = "Light High Contrast";
    t.dark = false;
    t.highContrast = true;
    ThemeRoles& r = t.roles;
    r.ground = Colors::White;
    r.panel = Colors::White;
    r.well = Colors::White;
    r.raised = Colors::White;
    r.hover = Color(230, 230, 230);
    r.pressed = Color(200, 200, 200);
    r.line = Color(64, 64, 64);
    r.lineStrong = Colors::Black;
    r.ink = Colors::Black;
    r.inkMuted = Color(51, 51, 51);     // 12.6:1 on white
    r.inkFaint = Color(85, 85, 85);     // 7.5:1 on white
    r.accent = Color(0, 80, 160);       // white reads 7.3:1 on it
    r.accentHover = Color(0, 60, 130);
    r.accentSoft = Color(210, 225, 245);
    r.onAccent = Colors::White;
    r.focus = Colors::Black;
    r.danger = Color(180, 0, 0);
    return t;
}

UltraCanvasTheme UltraCanvasTheme::DarkHighContrast() {
    UltraCanvasTheme t;
    t.name = "Dark High Contrast";
    t.dark = true;
    t.highContrast = true;
    ThemeRoles& r = t.roles;
    r.ground = Colors::Black;
    r.panel = Colors::Black;
    r.well = Color(10, 10, 10);
    r.raised = Color(20, 20, 20);
    r.hover = Color(50, 50, 50);
    r.pressed = Color(80, 80, 80);
    r.line = Color(160, 160, 160);
    r.lineStrong = Colors::White;
    r.ink = Colors::White;
    r.inkMuted = Color(220, 220, 220);
    r.inkFaint = Color(190, 190, 190);
    r.accent = Color(90, 180, 255);     // black reads 9:1 on it
    r.accentHover = Color(130, 200, 255);
    r.accentSoft = Color(20, 50, 80);
    r.onAccent = Colors::Black;
    r.focus = Colors::White;
    r.danger = Color(255, 120, 120);
    return t;
}

// ===== FONTS =====

ThemeFonts::ThemeFonts() {
    ui.fontFamily = "Ubuntu";
    ui.fontSize = 12.0;
    mono.fontFamily = "Ubuntu Mono";
    mono.fontSize = 12.0;
}

double UltraCanvasTheme::FontSize(ThemeTextRole role) const {
    double ratio = 1.0;
    switch (role) {
        case ThemeTextRole::Body:    ratio = 1.0; break;
        case ThemeTextRole::Caption: ratio = 0.92; break;
        case ThemeTextRole::Small:   ratio = 0.85; break;
        case ThemeTextRole::Heading: ratio = 1.25; break;
        case ThemeTextRole::Title:   ratio = 1.5; break;
        case ThemeTextRole::Mono:    ratio = 1.0; break;
    }
    const double base = role == ThemeTextRole::Mono ? fonts.mono.fontSize : fonts.ui.fontSize;
    const double scale = fonts.scale > 0 ? fonts.scale : 1.0;
    // to a quarter point: the sizes a text engine renders distinctly
    return std::round(base * ratio * scale * 4.0) / 4.0;
}

FontStyle UltraCanvasTheme::Font(ThemeTextRole role) const {
    FontStyle font = role == ThemeTextRole::Mono ? fonts.mono : fonts.ui;
    font.fontSize = FontSize(role);
    return font;
}

int UltraCanvasTheme::RowHeight() const {
    const double line = FontSize(ThemeTextRole::Body) * 96.0 / 72.0 * 1.15;   // points to the line's pixels
    return static_cast<int>(std::lround(line + 10.0));
}

float ThemeCorners(float stated, double width, double height) {
    const double most = std::max(0.0, std::min(width, height) / 2.0);
    return static_cast<float>(std::min<double>(ThemeCorners(stated), most));
}

// ===== FROM THE HOST =====

double UltraCanvasTheme::Luminance(const Color& color) {
    auto channel = [](uint8_t v) {
        const double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.r) + 0.7152 * channel(color.g) + 0.0722 * channel(color.b);
}

double UltraCanvasTheme::Contrast(const Color& a, const Color& b) {
    const double la = Luminance(a), lb = Luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

namespace {

Color Mix(const Color& from, const Color& to, double amount) {
    auto channel = [amount](uint8_t a, uint8_t b) {
        return static_cast<uint8_t>(std::lround(a + (static_cast<double>(b) - a) * amount));
    };
    return Color(channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), 255);
}

}  // namespace

ThemeRoles UltraCanvasTheme::DeriveAccent(ThemeRoles roles, const Color& accent, bool dark, double onAccentContrast) {
    const Color darkInk = Light().roles.ink;
    Color base = Color(accent.r, accent.g, accent.b, 255);
    // Text on the accent. WCAG 2 contrast overrates dark text on saturated
    // mid-tone accents: Windows blue (0,120,215) measures 4.50:1 with white
    // and 4.67:1 with black, yet black on it is hard to read and white is
    // what every desktop writes there. So white is the text on any accent it
    // already reaches 3:1 on (blues, reds, purples, mid greens), and the
    // accent is darkened a step at a time until white reaches the contrast
    // asked for - a few percent, the same hue. Only on a light accent
    // (yellow, light cyan, a pastel), where white falls under 3:1, is the
    // text the dark ink, the accent lightened until that ink reaches it.
    const bool whiteText = Contrast(Colors::White, base) >= 3.0;
    const Color text = whiteText ? Colors::White : darkInk;
    for (int step = 0; step < 64 && Contrast(text, base) < onAccentContrast; ++step)
        base = Mix(base, whiteText ? Colors::Black : Colors::White, 0.06);
    roles.accent = base;
    roles.onAccent = text;
    roles.accentHover = Mix(base, roles.ink, 0.08);
    roles.accentSoft = Mix(roles.panel, base, dark ? 0.18 : 0.14);
    if (dark) {
        // A selected row's tint (tree, list, clipboard, breadcrumb) has to
        // stand out from the dark panel: 18 % of a dark accent - Windows
        // blue, a navy, a purple, black - lands within 1.2:1 of the panel
        // and the selection disappears. More of the accent until the tint
        // reaches 1.4:1 on panel, the accent lightened first where even a
        // lot of it cannot (black); the ink keeps 7:1 on it, inkMuted 4.5:1.
        auto reads = [&](const Color& tint) {
            return Contrast(tint, roles.panel) >= 1.4 && Contrast(roles.ink, tint) >= 7.0 &&
                   Contrast(roles.inkMuted, tint) >= 4.5;
        };
        Color source = base;
        bool found = reads(roles.accentSoft);
        for (int lighten = 0; !found && lighten < 12; ++lighten) {
            for (double amount = 0.18; amount <= 0.6001; amount += 0.03) {
                const Color tint = Mix(roles.panel, source, amount);
                if (reads(tint)) { roles.accentSoft = tint; found = true; break; }
            }
            source = Mix(source, Colors::White, 0.15);
        }
    }
    roles.focus = Contrast(base, roles.ground) >= 3.0 ? base : roles.lineStrong;
    return roles;
}

void UltraCanvasTheme::TakeHostFonts(const HostAppearance& host) {
    if (!host.uiFont.fontFamily.empty() && host.uiFont.fontSize > 0) fonts.ui = host.uiFont;
    if (!host.monoFont.fontFamily.empty() && host.monoFont.fontSize > 0) fonts.mono = host.monoFont;
    if (host.textScale > 0) fonts.scale = host.textScale;
}

void ThemeShape::SetCorners(CornerStyle choice) {
    corners = choice;
    scrollbar.round = choice != CornerStyle::Square;
    controlRadius = choice == CornerStyle::Square ? 0.0f : choice == CornerStyle::Round ? 8.0f : 4.0f;
    surfaceRadius = choice == CornerStyle::Square ? 0.0f : choice == CornerStyle::Round ? 12.0f : 8.0f;
    markRadius = choice == CornerStyle::Square ? 0.0f : choice == CornerStyle::Round ? 5.0f : 3.0f;
}

ThemeShape ThemeShape::FromHost(const HostAppearance& host) {
    ThemeShape shape;
    shape.SetCorners(host.corners);
    ThemeScrollbar& bar = shape.scrollbar;
    bar.thumb = host.scrollbarWidth == ScrollbarWidth::Slim ? 6 : host.scrollbarWidth == ScrollbarWidth::Wide ? 12 : 8;
    bar.alwaysShown = host.scrollbarShow == ScrollbarShow::Shown
                      || (host.scrollbarShow == ScrollbarShow::AsDesktop && !host.overlayScrollbars);
    return shape;
}

UltraCanvasTheme UltraCanvasTheme::FromHost(const HostAppearance& host) {
    UltraCanvasTheme t = host.highContrast ? (host.dark ? DarkHighContrast() : LightHighContrast())
                                           : (host.dark ? Dark() : Light());
    t.name = "Host " + t.name;
    if (host.accent) t.roles = DeriveAccent(t.roles, *host.accent, host.dark, host.highContrast ? 7.0 : 4.5);
    t.TakeHostFonts(host);
    t.TakeHostShape(host);
    return t;
}

bool UltraCanvasTheme::IsStockBlue(const Color& c) {
    return (c.r == 0 && c.g == 120 && c.b == 215) || (c.r == 0 && c.g == 122 && c.b == 204);
}

Color UltraCanvasTheme::Accented(const Color& c) {
    if (!IsStockBlue(c)) return c;
    const Color& accent = Current().roles.accent;
    return Color(accent.r, accent.g, accent.b, c.a);
}

const UltraCanvasTheme& UltraCanvasTheme::Current() { return CurrentStorage(); }

void UltraCanvasTheme::SetCurrent(const UltraCanvasTheme& theme) {
    CurrentStorage() = theme;
    // a copy: a handler may add or remove handlers
    const std::vector<Handler> handlers = Handlers();
    for (const Handler& h : handlers) if (h.fn) h.fn(CurrentStorage());
}

int UltraCanvasTheme::AddChangeHandler(ChangeHandler handler) {
    const int id = NextHandlerId()++;
    Handlers().push_back({id, std::move(handler)});
    return id;
}

void UltraCanvasTheme::RemoveChangeHandler(int id) {
    std::vector<Handler>& handlers = Handlers();
    for (auto it = handlers.begin(); it != handlers.end(); ++it) {
        if (it->id == id) { handlers.erase(it); return; }
    }
}


Color UltraCanvasTheme::ForDarkLook(const Color& light) {
    // RGB -> HSL
    const double r = light.r / 255.0, g = light.g / 255.0, b = light.b / 255.0;
    const double maxc = std::max({r, g, b}), minc = std::min({r, g, b});
    const double l = (maxc + minc) / 2.0;
    double h = 0.0, s = 0.0;
    const double d = maxc - minc;
    if (d > 1e-9) {
        s = l > 0.5 ? d / (2.0 - maxc - minc) : d / (maxc + minc);
        if (maxc == r) h = (g - b) / d + (g < b ? 6.0 : 0.0);
        else if (maxc == g) h = (b - r) / d + 2.0;
        else h = (r - g) / d + 4.0;
        h /= 6.0;
    }
    // Lightness turned over into the dark look's range: white lands on the
    // panel's darkness (~0.12), black on near-white ink (~0.92), mid tones
    // stay mid; a pale tint keeps some of its colour.
    const double l2 = 0.12 + (1.0 - l) * 0.80;
    const double s2 = std::min(1.0, s * (l > 0.8 ? 0.6 : 0.9));
    auto hueToRgb = [](double p, double q, double t) {
        if (t < 0.0) t += 1.0;
        if (t > 1.0) t -= 1.0;
        if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
        if (t < 1.0 / 2.0) return q;
        if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
        return p;
    };
    double r2 = l2, g2 = l2, b2 = l2;
    if (s2 > 1e-9) {
        const double q = l2 < 0.5 ? l2 * (1.0 + s2) : l2 + s2 - l2 * s2;
        const double p = 2.0 * l2 - q;
        r2 = hueToRgb(p, q, h + 1.0 / 3.0);
        g2 = hueToRgb(p, q, h);
        b2 = hueToRgb(p, q, h - 1.0 / 3.0);
    }
    auto byte = [](double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); };
    return Color(byte(r2), byte(g2), byte(b2), light.a);
}

// A colour a document states, as it reads on `page` with the view's `ink`.
// Documents are written for white paper: on a light page the colour is the
// document's; on a dark one its lightness is turned over and fitted between
// the page's and the ink's - black text becomes the ink, a white fill the
// page, a pale grey cell a dark grey one - and its hue is kept, as word
// processors' dark modes do.
Color AdaptDocumentColorToPage(const Color& color, const Color& page, const Color& ink) {
    auto lightness = [](const Color& c) {
        return (std::max({c.r, c.g, c.b}) + std::min({c.r, c.g, c.b})) / 510.0;
    };
    const double pageL = lightness(page), inkL = lightness(ink);
    if (pageL >= 0.5 || inkL <= pageL || color.a == 0) return color;
    const double r = color.r / 255.0, g = color.g / 255.0, b = color.b / 255.0;
    const double high = std::max({r, g, b}), low = std::min({r, g, b});
    const double l = (high + low) * 0.5, spread = high - low;
    double hue = 0.0, saturation = 0.0;
    if (spread > 1e-9) {
        saturation = spread / (1.0 - std::abs(2.0 * l - 1.0));
        if (high == r) hue = std::fmod((g - b) / spread + 6.0, 6.0);
        else if (high == g) hue = (b - r) / spread + 2.0;
        else hue = (r - g) / spread + 4.0;
    }
    const double turned = pageL + (1.0 - l) * (inkL - pageL);
    const double chroma = (1.0 - std::abs(2.0 * turned - 1.0)) * std::min(1.0, saturation);
    const double second = chroma * (1.0 - std::abs(std::fmod(hue, 2.0) - 1.0));
    const double base = turned - chroma * 0.5;
    double rr = 0.0, gg = 0.0, bb = 0.0;
    switch (static_cast<int>(hue) % 6) {
        case 0: rr = chroma; gg = second; break;
        case 1: rr = second; gg = chroma; break;
        case 2: gg = chroma; bb = second; break;
        case 3: gg = second; bb = chroma; break;
        case 4: rr = second; bb = chroma; break;
        default: rr = chroma; bb = second; break;
    }
    auto channel = [&](double v) { return static_cast<uint8_t>(std::lround(std::clamp(v + base, 0.0, 1.0) * 255.0)); };
    return Color(channel(rr), channel(gg), channel(bb), color.a);
}

} // namespace UltraCanvas

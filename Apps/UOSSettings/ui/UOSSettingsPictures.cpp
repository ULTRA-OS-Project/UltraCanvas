// Apps/UOSSettings/ui/UOSSettingsPictures.cpp
// The pictures of UOS-Settings' choices. See UOSSettingsPictures.h.
// Author: UltraCanvas Framework / ULTRA OS

#include "UOSSettingsPictures.h"

#include "UltraCanvasHostAppearance.h"   // HexOfColor
#include "UltraCanvasItemMagnification.h"
#include "UltraCanvasTextUtils.h"        // FormatFloatClassic
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>

using namespace UltraCanvas;

namespace UOSSettings::Pictures {

namespace {

// The desktop in the pictures is the one of the layouts' pictures
// (media/images/desktop/layout-*.svg): dark bars over a teal wallpaper, the
// same in either look.
constexpr const char* kTaskbar = "#17181b";
constexpr const char* kToolbar = "#4b4d52";
constexpr const char* kIcon = "#eceef1";
constexpr const char* kPaper = "#f5f6f8";
constexpr const char* kPaperLine = "#c3c8cf";
constexpr const char* kOrange = "#f08a24";
constexpr const char* kGreen = "#35b257";
constexpr const char* kAmber = "#f2a51a";
constexpr const char* kRed = "#dc3a3a";

std::string N(double value) { return FormatFloatClassic(value); }

std::string AccentHex() { return HexOfColor(UltraCanvasTheme::Current().roles.accent); }
std::string InkHex()    { return HexOfColor(UltraCanvasTheme::Current().roles.ink); }
std::string MutedHex()  { return HexOfColor(UltraCanvasTheme::Current().roles.inkMuted); }
std::string LineHex()   { return HexOfColor(UltraCanvasTheme::Current().roles.lineStrong); }
std::string PanelHex()  { return HexOfColor(UltraCanvasTheme::Current().roles.panel); }
std::string WellHex()   { return HexOfColor(UltraCanvasTheme::Current().roles.well); }

// ----- The strokes a picture is made of -----
struct Art {
    std::string svg;

    Art& Raw(const std::string& element) {
        svg += element;
        return *this;
    }
    Art& Box(double x, double y, double w, double h, const std::string& fill, double round = 0, double opacity = 1,
             const std::string& more = "") {
        return Raw("<rect x=\"" + N(x) + "\" y=\"" + N(y) + "\" width=\"" + N(w) + "\" height=\"" + N(h) + "\" rx=\"" +
                   N(round) + "\" fill=\"" + fill + "\"" + (opacity < 1 ? " opacity=\"" + N(opacity) + "\"" : "") + " " +
                   more + "/>");
    }
    Art& Frame(double x, double y, double w, double h, const std::string& stroke, double width, double round,
               const std::string& more = "") {
        return Box(x, y, w, h, "none", round, 1, "stroke=\"" + stroke + "\" stroke-width=\"" + N(width) + "\" " + more);
    }
    Art& Disc(double x, double y, double r, const std::string& fill, double opacity = 1) {
        return Raw("<circle cx=\"" + N(x) + "\" cy=\"" + N(y) + "\" r=\"" + N(r) + "\" fill=\"" + fill + "\"" +
                   (opacity < 1 ? " opacity=\"" + N(opacity) + "\"" : "") + "/>");
    }
    Art& Line(const std::string& path, const std::string& stroke, double width, const std::string& more = "") {
        return Raw("<path d=\"" + path + "\" fill=\"none\" stroke=\"" + stroke + "\" stroke-width=\"" + N(width) +
                   "\" stroke-linecap=\"round\" stroke-linejoin=\"round\" " + more + "/>");
    }
    Art& Shape(const std::string& path, const std::string& fill, const std::string& more = "") {
        return Raw("<path d=\"" + path + "\" fill=\"" + fill + "\" " + more + "/>");
    }
    // An application's window: its title bar in `title`.
    Art& Window(double x, double y, double w, double h, const std::string& title, double bar = 6) {
        Box(x, y, w, h, kPaper, 2.5);
        Shape("M" + N(x) + " " + N(y + bar) + "v-" + N(bar - 2.5) + "a2.5 2.5 0 0 1 2.500-2.500h" + N(w - 5) +
                  "a2.500 2.500 0 0 1 2.500 2.500v" + N(bar - 2.5) + "z", title);
        return *this;
    }
};

// The whole drawing, `w` x `h`: what is in `art`, cut to a screen's rounded
// corners when it is one, on the desktop's wallpaper.
std::string Drawing(const Art& art, int w = kWidth, int h = kHeight, bool screen = false, bool wallpaper = true) {
    const std::string size = "width=\"" + std::to_string(w) + "\" height=\"" + std::to_string(h) + "\"";
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" " + size + " viewBox=\"0 0 " + std::to_string(w) + " " +
                      std::to_string(h) + "\"><defs>"
                      "<linearGradient id=\"w\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\"><stop offset=\"0\" stop-color=\"#0d1b2a\"/>"
                      "<stop offset=\"0.6\" stop-color=\"#12394a\"/><stop offset=\"1\" stop-color=\"#1b6f7a\"/></linearGradient>"
                      "<clipPath id=\"s\"><rect " + size + " rx=\"6\"/></clipPath></defs>";
    if (screen) svg += "<g clip-path=\"url(#s)\">";
    if (screen && wallpaper) svg += "<rect " + size + " fill=\"url(#w)\"/>";
    return svg + art.svg + (screen ? "</g></svg>" : "</svg>");
}

// A small landscape, a picture's stand-in: sky, sun, two hills.
void Landscape(Art& art, double x, double y, double w, double h) {
    const std::string id = "l" + std::to_string(static_cast<int>(x * 10)) + "_" + std::to_string(static_cast<int>(y * 10));
    art.Raw("<clipPath id=\"" + id + "\"><rect x=\"" + N(x) + "\" y=\"" + N(y) + "\" width=\"" + N(w) + "\" height=\"" +
            N(h) + "\" rx=\"1.5\"/></clipPath><g clip-path=\"url(#" + id + ")\">");
    art.Box(x, y, w, h, "#8fd0f5");
    art.Disc(x + w * 0.76, y + h * 0.28, h * 0.13, "#ffd84d");
    art.Shape("M" + N(x) + " " + N(y + h) + "L" + N(x + w * 0.34) + " " + N(y + h * 0.36) + "L" + N(x + w * 0.72) + " " +
              N(y + h) + "z", "#3f8f5a");
    art.Shape("M" + N(x + w * 0.4) + " " + N(y + h) + "L" + N(x + w * 0.72) + " " + N(y + h * 0.54) + "L" + N(x + w * 1.05) +
              " " + N(y + h) + "z", "#2f6f47");
    art.Raw("</g>");
}

// The head of an arrow at x, y, pointing along dx, dy (one of them 0).
void ArrowHead(Art& art, double x, double y, int dx, int dy, double size, const std::string& colour) {
    // The two corners behind the tip.
    const double ax = x - dx * size - dy * size * 0.62, ay = y - dy * size - dx * size * 0.62;
    const double bx = x - dx * size + dy * size * 0.62, by = y - dy * size + dx * size * 0.62;
    art.Shape("M" + N(x) + " " + N(y) + "L" + N(ax) + " " + N(ay) + "L" + N(bx) + " " + N(by) + "z", colour,
              "stroke=\"" + colour + "\" stroke-width=\"1\" stroke-linejoin=\"round\"");
}

// A mouse pointer, its tip at x, y.
void Pointer(Art& art, double x, double y) {
    art.Shape("M" + N(x) + " " + N(y) + "l0 15.500l3.700-3.300l2.600 5.700l2.700-1.200l-2.500-5.600l4.900-.4z", "#ffffff",
              "stroke=\"#17181b\" stroke-width=\"1.1\" stroke-linejoin=\"round\"");
}

// How strongly an application's icon is drawn, by how long ago it was used:
// 0 is the last one used.
double Recency(int age) {
    constexpr double strength[] = {1.0, 0.92, 0.68, 0.48, 0.34};
    return strength[std::clamp(age, 0, 4)];
}

} // namespace

// ===== DESKTOP > TASKBAR =====

std::string TaskbarShown(const std::string& show) {
    constexpr int kBar = 18;
    constexpr double kTop = kHeight - kBar;
    Art art;
    const std::string accent = AccentHex();
    if (show == "dodge") {
        // The window over the bar's place, and the bar on its way out.
        art.Window(14, 8, 104, kHeight - 8, accent, 8);
        art.Line("M0 " + N(kTop) + "H" + N(kWidth), "#17181b", 1.5, "stroke-dasharray=\"3 2.600\"");
        art.Line("M66 32v15", "#17181b", 2.4);
        ArrowHead(art, 66, 57, 0, 1, 9, "#17181b");
    } else if (show == "hide") {
        // Out of sight, called up by the pointer at the edge.
        art.Window(30, 8, 72, 34, accent, 8);
        art.Line("M0 " + N(kTop) + "H" + N(kWidth), "#ffffff", 1.5, "stroke-dasharray=\"3 2.600\"");
        Pointer(art, 88, 65);
        art.Line("M66 76v-10", "#ffffff", 2.2);
        ArrowHead(art, 66, 58, 0, -1, 8, "#ffffff");
    } else {
        art.Window(14, 8, 104, kTop - 12, accent, 8);
        art.Box(0, kTop, kWidth, kBar, kTaskbar);
        for (int i = 0; i < 4; ++i) art.Box(8 + 15 * i, kTop + 4, 10, 10, i == 1 ? accent : kIcon, 2.5);
    }
    return Drawing(art, kWidth, kHeight, true);
}

std::string AppsShown(bool ownScreenOnly) {
    Art art;
    const std::string accent = AccentHex();
    for (int i = 0; i < 2; ++i) {
        const double x = i == 0 ? 2 : 69;
        const std::string own = i == 0 ? accent : kOrange;
        const std::string other = i == 0 ? kOrange : accent;
        art.Shape("M" + N(x + 24) + " 60h13l2 8h-17z", "#8d939b").Box(x + 17, 67, 27, 3, "#8d939b", 1.5);
        art.Box(x, 11, 61, 50, "#26282c", 4).Box(x + 2.5, 13.5, 56, 45, "url(#w)", 2);
        art.Window(x + 14, 19, 33, 23, own);
        art.Shape("M" + N(x + 2.5) + " 46.500h56v10a2 2 0 0 1-2 2h-52a2 2 0 0 1-2-2z", kTaskbar);
        const double middle = x + 30.5;
        if (ownScreenOnly) {
            art.Box(middle - 4, 48.5, 8, 8, own, 2);
        } else {
            art.Box(middle - 10, 48.5, 8, 8, own, 2).Box(middle + 2, 48.5, 8, 8, other, 2);
        }
    }
    return Drawing(art);
}

std::string AppOrder(bool manual) {
    Art art;
    const std::string accent = AccentHex();
    art.Box(0, 56, kWidth, 26, kTaskbar);
    if (!manual) {
        for (int i = 0; i < 5; ++i) art.Box(18 + 21 * i, 61.5, 15, 15, i == 4 ? accent : kIcon, 3.5, Recency(4 - i));
        // A clock in a turning arrow: by time, and by itself.
        art.Disc(66, 28, 10.5, "#ffffff").Line("M66 22v6.300l4.200 2.600", "#17181b", 1.8);
        art.Line("M51.500 34.500a16.200 16.200 0 0 1 24.300-19.200", "#ffffff", 2.4).Line("M80.500 21.500a16.200 16.200 0 0 1-24.300 19.200", "#ffffff", 2.4);
        art.Shape("M79.500 18.600l-8.200-1.400l6.300-5.700z", "#ffffff").Shape("M52.500 37.400l8.200 1.400l-6.300 5.700z", "#ffffff");
    } else {
        for (int i = 0; i < 5; ++i) {
            if (i == 2) art.Frame(18.7 + 21 * i, 62.2, 13.6, 13.6, "#9aa0a8", 1.4, 3, "stroke-dasharray=\"2.600 2.200\"");
            else art.Box(18 + 21 * i, 61.5, 15, 15, kIcon, 3.5, 0.68);
        }
        // The icon on its way to another place.
        art.Box(74, 27, 18, 18, accent, 4).Frame(74, 27, 18, 18, "#ffffff", 1.4, 4);
        Pointer(art, 85, 37);
        art.Line("M66 54c0-8 1-13 5-16", "#ffffff", 1.6, "stroke-dasharray=\"2.500 3\"");
    }
    return Drawing(art, kWidth, kHeight, true);
}

std::string PlacingHorizontal(bool left) {
    Art art;
    const std::string accent = AccentHex();
    art.Window(47, 7, 38, 22, accent, 7);
    art.Box(0, 56, kWidth, 26, kTaskbar);
    // The end the application goes to, and where it was: an empty place.
    for (int i = 0; i < 5; ++i) {
        const int age = left ? i : 4 - i;
        const double x = 18 + 21 * i;
        if (age == 0) {
            art.Box(x - 1.5, 60, 18, 18, accent, 4).Frame(x - 1.5, 60, 18, 18, "#ffffff", 1.6, 4);
        } else if (age == 4) {
            art.Frame(x + 0.7, 62.2, 13.6, 13.6, "#9aa0a8", 1.4, 3, "stroke-dasharray=\"2.600 2.200\"");
        } else {
            art.Box(x, 61.5, 15, 15, kIcon, 3.5, Recency(age));
        }
    }
    const double from = left ? 109.5 : 25.5, to = left ? 25.5 : 109.5;
    const double lean = left ? -14 : 14;
    art.Line("M" + N(from) + " 57C" + N(from + lean) + " 34 " + N(to - lean) + " 34 " + N(to) + " 49.500", "#ffffff", 2.2);
    ArrowHead(art, to, 56, 0, 1, 8, "#ffffff");
    return Drawing(art, kWidth, kHeight, true);
}

std::string PlacingVertical(bool bottom) {
    Art art;
    const std::string accent = AccentHex();
    art.Window(80, 24, 42, 32, accent, 7);
    art.Box(0, 0, 26, kHeight, kTaskbar);
    for (int i = 0; i < 4; ++i) {
        const int age = bottom ? 3 - i : i;
        const double y = 4.5 + 19.6 * i;
        if (age == 0) {
            art.Box(4.5, y - 1.5, 17, 17, accent, 4).Frame(4.5, y - 1.5, 17, 17, "#ffffff", 1.6, 4);
        } else if (age == 3) {
            art.Frame(6.7, y + 0.7, 12.6, 12.6, "#9aa0a8", 1.4, 3, "stroke-dasharray=\"2.600 2.200\"");
        } else {
            art.Box(6, y, 14, 14, kIcon, 3.5, Recency(age));
        }
    }
    const double from = bottom ? 11.5 : 70.3, to = bottom ? 70.3 : 11.5;
    const double lean = bottom ? 12 : -12;
    art.Line("M26 " + N(from) + "C54 " + N(from + lean) + " 54 " + N(to - lean) + " 33.500 " + N(to), "#ffffff", 2.2);
    ArrowHead(art, 27, to, -1, 0, 8, "#ffffff");
    return Drawing(art, kWidth, kHeight, true);
}

std::string ToolApps(bool onTaskbarToo) {
    Art art;
    const std::string accent = AccentHex();
    art.Window(40, 20, 52, 38, accent, 8);
    art.Box(0, 0, 20, kHeight, kTaskbar).Box(kWidth - 20, 0, 20, kHeight, kToolbar);
    for (int i = 0; i < 3; ++i) art.Box(4, 6 + 16 * i, 12, 12, kIcon, 3, 0.7);
    if (onTaskbarToo) art.Box(4, 54, 12, 12, accent, 3).Frame(4, 54, 12, 12, "#ffffff", 1.3, 3);
    // The tool group on the toolbar: this one's button pressed.
    art.Box(kWidth - 17, 20, 14, 46, "#2c2e32", 3);
    art.Disc(kWidth - 10, 10, 5, kIcon, 0.8);
    art.Box(kWidth - 15, 23, 10, 10, kIcon, 2.5, 0.7).Box(kWidth - 15.5, 37.5, 11, 11, accent, 2.5)
       .Frame(kWidth - 15.5, 37.5, 11, 11, "#ffffff", 1.3, 2.5).Box(kWidth - 15, 53, 10, 10, kIcon, 2.5, 0.7);
    return Drawing(art, kWidth, kHeight, true);
}

// ===== DESKTOP > DOCK =====

namespace {

constexpr int kDockIcons = 5;

// The dock in the middle of the foot, its lower edge at `foot`, with icons of
// `icon`; the one at `grown` (-1: none) under the pointer, as large as
// `magnification` has it, and its neighbours with it. The top of the grown one.
double Dock(Art& art, double foot, double icon, int grown = -1, float scale = 1.0f) {
    const double gap = icon * 0.4, pad = icon * 0.35;
    const double length = kDockIcons * icon + (kDockIcons - 1) * gap;
    const double left = (kWidth - length) / 2;
    ItemMagnification magnification;
    magnification.scale = scale;
    magnification.radius = static_cast<float>(2.2 * (icon + gap));
    magnification.amount = grown >= 0 ? 1.0f : 0.0f;
    magnification.pointer = static_cast<float>(left + std::max(grown, 0) * (icon + gap) + icon / 2);
    const auto place = [&magnification](double x) { return static_cast<double>(magnification.Place(static_cast<float>(x))); };
    art.Box(place(left - pad), foot - icon - 2 * pad, place(left + length + pad) - place(left - pad), icon + 2 * pad,
            kTaskbar, icon * 0.45);
    double top = foot - pad - icon;
    for (int i = 0; i < kDockIcons; ++i) {
        const double from = place(left + i * (icon + gap)), to = place(left + i * (icon + gap) + icon);
        art.Box(from, foot - pad - (to - from), to - from, to - from, i == grown ? AccentHex() : kIcon, (to - from) * 0.24);
        if (i == grown) top = foot - pad - (to - from);
    }
    return top;
}

// The middle of the dock's icon `i`, at rest and grown alike.
double DockIconAt(double icon, int i) {
    return kWidth / 2.0 + (i - (kDockIcons - 1) / 2.0) * icon * 1.4;
}

// Where the dock is when it is out of sight: an empty outline.
void DockAway(Art& art, double top) {
    art.Frame(36, top, 60, 13, "#ffffff", 1.5, 4.5, "stroke-dasharray=\"3 2.600\"");
}

} // namespace

std::string DockShown(const std::string& show) {
    Art art;
    const std::string accent = AccentHex();
    if (show == "dodge") {
        // The window over the dock's place, and the dock on its way out.
        art.Window(18, 10, 96, 66, accent, 8);
        art.Frame(36, 61, 60, 13, "#17181b", 1.5, 4.5, "stroke-dasharray=\"3 2.600\"");
        art.Line("M66 34v14", "#17181b", 2.4);
        ArrowHead(art, 66, 57, 0, 1, 9, "#17181b");
    } else if (show == "hide") {
        // Out of sight, called up by the pointer at the edge.
        art.Window(30, 10, 72, 34, accent, 8);
        DockAway(art, 60);
        Pointer(art, 104, 62);
        art.Line("M116 58v-12", "#ffffff", 2.2);
        ArrowHead(art, 116, 39, 0, -1, 8, "#ffffff");
    } else {
        art.Window(18, 10, 96, 46, accent, 8);
        Dock(art, 77, 9);
    }
    return Drawing(art, kWidth, kHeight, true);
}

std::string DockSize(const std::string& size) {
    Art art;
    const double icon = size == "large" ? 17 : size == "medium" ? 12 : 8;
    const double top = Dock(art, 77, icon) - icon * 0.35;
    art.Window(18, 8, 96, top - 12, AccentHex(), 8);
    return Drawing(art, kWidth, kHeight, true);
}

std::string DockMagnified(int percent) {
    Art art;
    constexpr double icon = 12;
    constexpr int grown = 3;
    Dock(art, 72, icon, grown, static_cast<float>(percent) / 100.0f);
    Pointer(art, DockIconAt(icon, grown) + 1, 61);
    return Drawing(art, kWidth, kHeight, true);
}

std::string DockNames(bool shown) {
    Art art;
    constexpr double icon = 12;
    constexpr int grown = 3;
    const double top = Dock(art, 74, icon, grown, 2.0f);
    if (shown) {
        // A name is a line: a picture has no letters.
        const double at = DockIconAt(icon, grown);
        art.Box(at - 24, top - 20, 48, 14, "#3a3c41", 4).Frame(at - 24, top - 20, 48, 14, "#8d939b", 1, 4)
           .Box(at - 17, top - 15, 34, 4, "#ffffff", 2);
    }
    Pointer(art, DockIconAt(icon, grown) + 1, 62);
    return Drawing(art, kWidth, kHeight, true);
}

// ===== DESKTOP > SCREENS AND LAYOUT =====

std::string BarAt(UltraDesktop::TaskbarEdge edge, bool shown) {
    Art art;
    if (!shown) {
        art.Window(38, 22, 56, 38, "#c9c9c9", 8);
        return Drawing(art, kWidth, kHeight, true);
    }
    const std::string accent = AccentHex();
    const bool upright = UltraDesktop::IsVerticalEdge(edge);
    constexpr double thick = 20;
    const double x = edge == UltraDesktop::TaskbarEdge::Right ? kWidth - thick : 0;
    const double y = edge == UltraDesktop::TaskbarEdge::Bottom ? kHeight - thick : 0;
    art.Window(upright ? (x > 0 ? 24 : 52) : 38, upright ? 22 : (y > 0 ? 12 : 32), 56, 38, "#c9c9c9", 8);
    art.Box(x, y, upright ? thick : kWidth, upright ? kHeight : thick, accent);
    for (int i = 0; i < 4; ++i) {
        const double along = (upright ? 10.0 : 35.0) + 17 * i;
        art.Box(upright ? x + 5 : along, upright ? along : y + 5, 10, 10, "#ffffff", 2.5, 0.92);
    }
    return Drawing(art, kWidth, kHeight, true);
}

// ===== DESKTOP > TOOLBAR =====

std::string ToolOrder(bool fixed) {
    Art art;
    const std::string accent = AccentHex();
    // Four tools, and how often each is used: by use the longest bar is on
    // top, fixed they stay whatever the bars say.
    constexpr double byUse[] = {66, 47, 30, 15};
    constexpr double asTheyAre[] = {30, 66, 15, 47};
    art.Box(16, 2, 24, 78, kToolbar, 5);
    for (int i = 0; i < 4; ++i) {
        const double y = 7 + 18.4 * i;
        const double length = fixed ? asTheyAre[i] : byUse[i];
        art.Box(21.5, y, 13, 13, fixed ? std::string(kIcon) : accent, 3, fixed ? 0.9 : 1.0 - 0.19 * i);
        art.Box(48, y + 3, length, 7, fixed ? LineHex() : accent, 3.5, fixed ? 0.6 : 1.0 - 0.19 * i);
    }
    if (fixed) {
        // A lock on the bar.
        art.Disc(40, 71, 10, accent).Box(35.5, 69.5, 9, 6.6, "#ffffff", 1.4)
           .Line("M37.300 69.500v-1.600a2.700 2.700 0 0 1 5.400 0v1.600", "#ffffff", 1.5);
    }
    return Drawing(art);
}

std::string BatteryIcon(bool withPercentage) {
    Art art;
    art.Box(35, 6, 62, 70, kToolbar, 8);
    const double y = withPercentage ? 19 : 28;
    art.Frame(46, y, 36, 21, kIcon, 2.6, 5).Box(84, y + 6.5, 3.6, 8, kIcon, 1.6).Box(49.6, y + 3.6, 22, 13.8, kGreen, 2.5);
    if (withPercentage) {
        // "80 %", drawn: a picture has no letters of its own.
        art.Box(46, 48, 40, 17, "#17181b", 8.5);
        const auto zero = [&art](double x, double at, double w, double h, double pen) {
            art.Frame(x, at, w, h, "#ffffff", pen, w / 2);
        };
        zero(53, 52.6, 4.6, 3.6, 1.4);
        zero(52.8, 56.2, 5, 4.6, 1.4);
        zero(61, 52.6, 5.2, 8.2, 1.4);
        art.Line("M77.500 52.600l-6 8.200", "#ffffff", 1.3).Disc(71.6, 54, 1.5, "#ffffff").Disc(77.4, 59.4, 1.5, "#ffffff");
    }
    return Drawing(art);
}

// ===== DESKTOP > STICKER BOARD =====

std::string StickerCard(Card card) {
    Art art;
    constexpr const char* note = "#ffe48a";
    constexpr const char* words = "#8a6d1d";
    const bool row = card == Card::Row;
    const double x = row ? 14 : 30, w = row ? 104 : 72, y = row ? 20 : 6, h = row ? 42 : 70;
    // A sheet with its corner turned up.
    art.Shape("M" + N(x) + " " + N(y + 3) + "a3 3 0 0 1 3-3h" + N(w - 6) + "a3 3 0 0 1 3 3v" + N(h - 15) + "l-12 12h-" +
                  N(w - 15) + "a3 3 0 0 1-3-3z", note);
    art.Shape("M" + N(x + w) + " " + N(y + h - 12) + "l-12 12v-9a3 3 0 0 1 3-3z", "#e3bf4d");
    const auto lines = [&](double left, double top, double width, int count) {
        for (int i = 0; i < count; ++i) {
            const bool last = i == count - 1;
            art.Box(left, top + 9.5 * i, last ? width * 0.6 : width, i == 0 ? 4.4 : 3.4, words, 1.7, i == 0 ? 0.95 : 0.6);
        }
    };
    if (card == Card::Text) lines(39, 19, 54, 5);
    if (card == Card::Thumbnail) {
        Landscape(art, 38, 13, 56, 34);
        lines(38, 53, 50, 2);
    }
    if (row) {
        Landscape(art, 20, 26, 38, 30);
        lines(65, 28.5, 44, 3);
    }
    return Drawing(art);
}

std::string HoverPreview(int size) {
    Art art;
    // A card on the board with the pointer on it, and the picture beside it.
    art.Box(6, 26, 34, 30, "#ffe48a", 3);
    Landscape(art, 10, 30, 26, 14);
    art.Box(10, 48, 18, 3, "#8a6d1d", 1.5, 0.7);
    const double w = size == 0 ? 34 : size == 1 ? 54 : 78;
    const double h = w * 0.86;
    const double x = 48, y = (kHeight - h) / 2;
    art.Box(x, y, w, h, PanelHex(), 4).Frame(x, y, w, h, AccentHex(), 1.8, 4);
    Landscape(art, x + 4, y + 4, w - 8, h - 8);
    Pointer(art, 27, 41);
    return Drawing(art);
}

std::string DroppedFiles(bool onDesktop) {
    Art art;
    const std::string accent = AccentHex();
    const auto sheet = [&art](double x, double y, double s, const std::string& line) {
        art.Shape("M" + N(x) + " " + N(y + 1.5) + "a1.500 1.500 0 0 1 1.500-1.500h" + N(s * 0.5) + "l" + N(s * 0.3) + " " +
                      N(s * 0.3) + "v" + N(s * 0.78) + "a1.500 1.500 0 0 1-1.500 1.500h-" + N(s * 0.8 - 1.5) +
                      "a1.500 1.500 0 0 1-1.500-1.500z", "#ffffff");
        art.Line("M" + N(x + s * 0.2) + " " + N(y + s * 0.55) + "h" + N(s * 0.42) + "M" + N(x + s * 0.2) + " " +
                     N(y + s * 0.8) + "h" + N(s * 0.42), line, 1.3);
    };
    if (onDesktop) {
        for (int i = 0; i < 3; ++i) {
            sheet(12, 9 + 24 * i, 14, "#9aa0a8");
            if (i < 2) sheet(36, 9 + 24 * i, 14, "#9aa0a8");
        }
        art.Frame(34, 55, 18, 21, "#ffffff", 1.3, 3, "stroke-dasharray=\"2.600 2.200\"");
    } else {
        const char* heads[] = {"#7cc4f5", "#b39ddb", "#f48fb1"};
        for (int i = 0; i < 3; ++i) {
            art.Box(8 + 40 * i, 10, 36, 64, "#ffffff", 3, 0.16).Box(8 + 40 * i, 10, 36, 6, heads[i], 2);
            art.Box(11 + 40 * i, 20, 30, 14, "#ffe48a", 2);
            if (i > 0) art.Box(11 + 40 * i, 37, 30, 14, "#ffe48a", 2);
        }
        art.Frame(11, 37.5, 30, 14, "#ffffff", 1.3, 2, "stroke-dasharray=\"2.600 2.200\"");
    }
    // The file on its way.
    const double x = onDesktop ? 84 : 58, y = onDesktop ? 24 : 50;
    art.Box(x - 5, y - 5, 28, 31, accent, 4, 0.55);
    sheet(x, y, 20, accent);
    Pointer(art, x + 12, y + 12);
    if (onDesktop) {
        art.Line("M78 50c-6 9-10 13-17 15.500", "#ffffff", 2);
        ArrowHead(art, 55, 66, -1, 0, 7, "#ffffff");
    }
    return Drawing(art, kWidth, kHeight, true);
}

// ===== APPS > APPS WINDOW =====

namespace {
    // Applications' icons, each a colour of its own.
    const char* AppColour(int i) {
        static const char* colours[] = {"#3f9bf5", "#f08a24", "#35b257", "#b05cf0", "#e5484d", "#26b8c9", "#f2b51a", "#6d7ff2"};
        return colours[i % 8];
    }
    void Apps(Art& art, double x, double y, int count, int columns, double size, double step, int first) {
        for (int i = 0; i < count; ++i) {
            art.Box(x + step * (i % columns), y + step * (i / columns), size, size, AppColour(first + i), size * 0.28);
        }
    }
    // The Apps window's own frame, in the look's colours.
    void AppsFrame(Art& art) {
        art.Box(1, 1, kWidth - 2, kHeight - 2, PanelHex(), 5).Frame(1, 1, kWidth - 2, kHeight - 2, LineHex(), 1.2, 5);
    }
}

std::string AppsWindowAs(AppsWindow display) {
    Art art;
    AppsFrame(art);
    const std::string muted = MutedHex();
    const std::string well = WellHex();
    if (display == AppsWindow::Cards) {
        for (int i = 0; i < 6; ++i) {
            const double x = 7 + 40.5 * (i % 3), y = 7 + 35 * (i / 3);
            art.Box(x, y, 37, 32, well, 3).Box(x + 4, y + 4, 18, 3.4, muted, 1.7);
            Apps(art, x + 4, y + 11, 6, 3, 7.5, 10, i * 3);
        }
    } else if (display == AppsWindow::Groups) {
        for (int i = 0; i < 3; ++i) {
            // A frame with its name set into its upper edge.
            const double y = 9 + 24 * i;
            art.Frame(8, y, 116, 19, LineHex(), 1.2, 3).Box(13, y - 3, 26, 6, PanelHex()).Box(15, y - 1.6, 22, 3.4, muted, 1.7);
            Apps(art, 15, y + 6, 8, 8, 8.5, 13.4, i * 3);
        }
    } else {
        art.Box(1.6, 1.6, 44, kHeight - 3.2, well, 4.5);
        for (int i = 0; i < 6; ++i) {
            const double y = 9 + 11.6 * i;
            const bool inner = i == 2 || i == 3;
            if (i == 1) art.Box(4, y - 3.2, 39, 10, AccentHex(), 2.5, 0.28);
            art.Box(inner ? 15 : 8, y, 5, 5, muted, 1.2, 0.8).Box(inner ? 23 : 16, y + 0.8, inner ? 16 : 22, 3.4, muted, 1.7);
        }
        for (int i = 0; i < 5; ++i) {
            const double y = 8 + 14 * i;
            art.Box(53, y, 9.5, 9.5, AppColour(i), 2.6).Box(68, y + 3, i % 2 ? 42 : 52, 3.6, muted, 1.8, 0.8);
        }
    }
    return Drawing(art);
}

std::string CardStyle(bool boxed) {
    Art art;
    const std::string muted = MutedHex();
    art.Box(8, 2, 116, 78, WellHex(), 5).Box(15, 8, 42, 5.4, InkHex(), 2.7, 0.85);
    for (int i = 0; i < 2; ++i) {
        const double x = 15 + 54 * i;
        if (boxed) {
            art.Box(x - 2, 19, 50, 55, PanelHex(), 3.5).Frame(x - 2, 19, 50, 55, LineHex(), 1.1, 3.5);
            art.Box(x + 3, 24, 24, 3, muted, 1.5);
        } else {
            art.Box(x, 22, 30, 4.2, muted, 2.1);
        }
        Apps(art, x + (boxed ? 3 : 0), boxed ? 32 : 32, 9, 3, 10, 13.6, i * 4);
    }
    return Drawing(art);
}

std::string AppIcons(bool onPlate) {
    Art art;
    const auto plate = [&](double x) {
        if (!onPlate) return;
        // Light in either look, a little shade under it.
        art.Box(x - 7, 25.5, 34, 34, "#000000", 8, 0.16).Box(x - 7, 24, 34, 34, "#f7f8fa", 8).Frame(x - 7, 24, 34, 34, "#cfd4da", 1, 8);
    };
    plate(13);
    art.Disc(23, 41, 10.5, "#3f9bf5").Shape("M23 34.500l2.300 4.400l4.700.8l-3.400 3.400l.7 4.800l-4.300-2.200l-4.300 2.200l.7-4.800l-3.400-3.400l4.700-.8z", "#ffffff");
    plate(56);
    art.Shape("M66 30.500l11 19.500h-22z", "#f08a24", "stroke=\"#f08a24\" stroke-width=\"2.500\" stroke-linejoin=\"round\"");
    plate(99);
    art.Shape("M99 34a3 3 0 0 1 3-3h14a3 3 0 0 1 3 3v9a3 3 0 0 1-3 3h-6l-5.500 5v-5h-2.500a3 3 0 0 1-3-3z", "#35b257");
    return Drawing(art);
}

// ===== APPEARANCE =====

std::string Look(LookOf look) {
    Art art;
    const std::string accent = AccentHex();
    const auto window = [&](bool dark) {
        const char* ground = dark ? "#26282c" : "#ffffff";
        const char* side = dark ? "#1b1c1f" : "#eceef1";
        const char* line = dark ? "#8d939b" : "#a9b0b8";
        art.Box(0, 0, kWidth, kHeight, dark ? "url(#w)" : "#bfe0ec");
        art.Box(18, 12, 96, 60, ground, 5);
        art.Shape("M18 17a5 5 0 0 1 5-5h22v60h-22a5 5 0 0 1-5-5z", side);
        for (int i = 0; i < 4; ++i) art.Box(24, 20 + 10 * i, 15, 3.6, line, 1.8, i == 1 ? 1 : 0.6);
        art.Box(52, 20, 38, 5, dark ? "#f2f3f5" : "#26282c", 2.5).Box(52, 31, 52, 3.6, line, 1.8, 0.7).Box(52, 39, 44, 3.6, line, 1.8, 0.7);
        art.Box(80, 55, 26, 10, accent, 3);
    };
    if (look == LookOf::System) {
        // Whichever the computer says: half and half.
        window(false);
        art.Raw("<clipPath id=\"d\"><path d=\"M88 0H132V82H44z\"/></clipPath><g clip-path=\"url(#d)\">");
        window(true);
        art.Raw("</g>");
    } else {
        window(look == LookOf::Dark);
    }
    // The rounded corners a screen has, without the dark wallpaper, which
    // would show as a fringe around a light one.
    return Drawing(art, kWidth, kHeight, true, false);
}

std::string WallpaperFit(Fit fit) {
    Art art;
    // The same square-ish picture on a wide screen: over its edges, whole
    // with black beside it, or pulled wide.
    art.Box(16, 10, 100, 62, "#26282c", 5).Box(19, 13, 94, 56, "#000000", 2);
    if (fit == Fit::Whole) {
        Landscape(art, 34.5, 13, 63, 56);
    } else if (fit == Fit::Stretch) {
        Art inside;
        Landscape(inside, 0, 0, 63, 56);
        art.Raw("<g transform=\"translate(19 13) scale(1.492 1)\">" + inside.svg + "</g>");
        for (const bool right : {false, true}) {
            art.Line(right ? "M80 62h22" : "M52 62h-22", "#ffffff", 2.2);
            ArrowHead(art, right ? 108 : 24, 62, right ? 1 : -1, 0, 7, "#ffffff");
        }
    } else {
        Art inside;
        Landscape(inside, 19, -1, 94, 83);
        art.Raw("<g opacity=\"0.35\">" + inside.svg + "</g><clipPath id=\"f\"><rect x=\"19\" y=\"13\" width=\"94\" height=\"56\" rx=\"2\"/></clipPath>");
        Art again;
        Landscape(again, 19.1, -1.1, 94, 83);
        art.Raw("<g clip-path=\"url(#f)\">" + again.svg + "</g>");
        art.Frame(17.5, 11.5, 97, 59, "#26282c", 3, 4).Frame(19, 0.7, 94, 80.6, AccentHex(), 1.3, 2, "stroke-dasharray=\"3.500 2.800\"");
    }
    return Drawing(art);
}

std::string Emoji(EmojiAs style) {
    Art art;
    const std::string ink = InkHex();
    const auto face = [&](double x, double y, double r, bool colour) {
        const std::string pen = colour ? "#6b4a00" : ink;
        if (colour) art.Disc(x, y, r, "#ffcf3f");
        else art.Raw("<circle cx=\"" + N(x) + "\" cy=\"" + N(y) + "\" r=\"" + N(r) + "\" fill=\"none\" stroke=\"" + ink + "\" stroke-width=\"2.200\"/>");
        art.Disc(x - r * 0.36, y - r * 0.22, r * 0.13, pen).Disc(x + r * 0.36, y - r * 0.22, r * 0.13, pen);
        art.Line("M" + N(x - r * 0.5) + " " + N(y + r * 0.24) + "a" + N(r * 0.56) + " " + N(r * 0.56) + " 0 0 0 " + N(r) + " 0", pen, r * 0.13);
    };
    const auto heart = [&](double x, double y, bool colour) {
        const std::string path = "M" + N(x) + " " + N(y + 12) + "c-9-6.500-12-10.500-12-15a6.500 6.500 0 0 1 12-3.500a6.500 6.500 0 0 1 12 3.500c0 4.500-3 8.500-12 15z";
        if (colour) art.Shape(path, "#e5383b");
        else art.Line(path, ink, 2.2);
    };
    if (style == EmojiAs::System) {
        // The computer's own.
        art.Shape("M57 62h18l2.500 9h-23z", "#8d939b").Box(46, 70, 40, 4, "#8d939b", 2);
        art.Box(26, 7, 80, 56, "#26282c", 5).Box(29.5, 10.5, 73, 49, "url(#w)", 2.5);
        face(66, 35, 17, true);
    } else {
        face(42, 41, 23, style == EmojiAs::Colour);
        heart(95, 40, style == EmojiAs::Colour);
    }
    return Drawing(art);
}

std::string NoPicture() {
    Art art;
    art.Box(0, 0, 320, 180, "#3a3d43");
    art.Frame(112, 52, 96, 72, "#a9adb5", 5, 8).Disc(138, 77, 7, "#a9adb5");
    art.Line("M118 116l26-24 16 14 20-22 22 24", "#a9adb5", 5).Line("M104 136L216 40", "#3a3d43", 13).Line("M104 136L216 40", "#a9adb5", 5);
    return Drawing(art, 320, 180);
}

std::string Earth() {
    Art art;
    art.Box(0, 0, 320, 180, "#000000");
    // Stars, strewn: the same ones every time.
    unsigned star = 7;
    const auto next = [&star](unsigned below) {
        star = (star * 1103515245u + 12345u) & 0x7fffffffu;
        return static_cast<double>((star >> 12) % below);
    };
    for (int i = 0; i < 34; ++i) {
        const double x = next(320), y = next(180);
        art.Disc(x, y, i % 4 == 0 ? 1.1 : 0.7, "#ffffff", 0.35 + 0.1 * (i % 5));
    }
    art.Raw("<radialGradient id=\"e\" cx=\"0.36\" cy=\"0.32\" r=\"0.8\"><stop offset=\"0\" stop-color=\"#4fb3f0\"/>"
            "<stop offset=\"0.55\" stop-color=\"#1c69b8\"/><stop offset=\"1\" stop-color=\"#061a3c\"/></radialGradient>"
            "<clipPath id=\"g\"><circle cx=\"160\" cy=\"90\" r=\"68\"/></clipPath>");
    art.Disc(160, 90, 71.5, "#6fc3ff", 0.28).Disc(160, 90, 68, "url(#e)");
    art.Raw("<g clip-path=\"url(#g)\">");
    art.Shape("M150 44c10-6 24-4 32 2c6 6 16 4 18 12c0 8-10 8-14 14c-4 4-12 2-14 8c-6 4-14-2-20 0c-8 0-10-10-8-16c-2-8 0-16 6-20z", "#4f9a58");
    art.Shape("M146 84c10-6 26-6 36 0c8 4 14 10 12 18c-4 8-10 14-12 22c-4 10-10 18-18 18c-8-2-8-14-10-22c-4-10-14-10-18-18c-2-8 4-14 10-18z", "#5fa35a");
    art.Shape("M94 60c8-4 16 0 18 8c2 10-6 16-6 26c0 8-6 12-12 8z", "#4f9a58");
    art.Line("M104 70c18-10 40 4 62-6M120 118c22 8 40-6 66 2M176 60c14 6 26 0 40 6", "#ffffff", 7, "opacity=\"0.5\"");
    art.Raw("</g>");
    return Drawing(art, 320, 180);
}

// ===== FILES > FILE DIALOGS =====

std::string LastFolder(bool ownFolders) {
    Art art;
    const std::string line = MutedHex();
    const auto folder = [&art](double x, double y, double w) {
        const double h = w * 0.72;
        art.Shape("M" + N(x) + " " + N(y + 2) + "a2 2 0 0 1 2-2h" + N(w * 0.3) + "l" + N(w * 0.12) + " " + N(h * 0.16) + "h" +
                      N(w * 0.58 - 4) + "a2 2 0 0 1 2 2v" + N(h * 0.84 - 4) + "a2 2 0 0 1-2 2h-" + N(w - 4) + "a2 2 0 0 1-2-2z", "#e3a11a");
        art.Box(x, y + h * 0.3, w, h * 0.7, "#f7c03a", 2);
    };
    for (int i = 0; i < 3; ++i) {
        const double x = 14 + 41 * i;
        art.Box(x, 6, 22, 22, AppColour(i), 5.5).Box(x + 5, 12.5, 12, 2.6, "#ffffff", 1.3, 0.9).Box(x + 5, 18, 8, 2.6, "#ffffff", 1.3, 0.9);
        if (ownFolders) {
            art.Line("M" + N(x + 11) + " 33v7", line, 1.8);
            ArrowHead(art, x + 11, 47, 0, 1, 6, line);
            folder(x - 2, 52, 26);
        }
    }
    if (!ownFolders) {
        art.Line("M25 32c0 9 14 8 28 14M66 32v9M107 32c0 9-14 8-28 14", line, 1.8);
        ArrowHead(art, 66, 47, 0, 1, 6, line);
        folder(48, 50, 36);
    }
    return Drawing(art);
}

// ===== POWER =====

std::string BatteryLevels(int low, int critical) {
    Art art;
    constexpr int width = 260, height = 64;
    constexpr double x = 8, y = 14, w = 232, h = 34;   // the cell inside the case
    low = std::clamp(low, 0, 100);
    critical = std::clamp(critical, 0, 100);
    const std::string line = MutedHex();
    art.Frame(x - 4, y - 4, w + 8, h + 8, line, 2.4, 9).Box(x + w + 6, y + 9, 5, 16, line, 2.4);
    art.Raw("<clipPath id=\"b\"><rect x=\"" + N(x) + "\" y=\"" + N(y) + "\" width=\"" + N(w) + "\" height=\"" + N(h) +
            "\" rx=\"5\"/></clipPath><g clip-path=\"url(#b)\">");
    art.Box(x, y, w, h, kGreen);
    if (low > 0) art.Box(x, y, w * low / 100.0, h, kAmber);
    if (critical > 0) art.Box(x, y, w * critical / 100.0, h, kRed);
    art.Box(x, y, w, h * 0.4, "#ffffff", 0, 0.18).Raw("</g>");
    // A mark at each level.
    for (const int level : {low, critical}) {
        if (level <= 0) continue;
        const double at = x + w * level / 100.0;
        art.Line("M" + N(at) + " " + N(y - 9) + "v" + N(h + 18), InkHex(), 1.8);
        art.Disc(at, y - 9, 3.2, level == critical ? kRed : kAmber);
    }
    return Drawing(art, width, height);
}

} // namespace UOSSettings::Pictures

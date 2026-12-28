// core/UltraCanvasScreenPicture.cpp
// A screen drawn as a monitor, a laptop or a tablet, and its name. See the
// header.
// Version: 0.1.0 - moved from UOS-Settings, for every choice of a screen
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasScreenPicture.h"

#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasTextWrapping.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraCanvas::ScreenPicture {

namespace {

// The case and what carries it. The line around the case sets it off from a
// dark page.
constexpr const char* kCase = "#26282c";
constexpr const char* kStand = "#8d939b";
constexpr const char* kStandShade = "#6c727a";

// Read once: neither its model nor its build changes.
const SystemInfo& ThisComputer() {
    static const SystemInfo system = UltraCanvasHardwareInfo::GetSystem();
    return system;
}

std::string Escaped(const std::string& text) {
    std::string escaped;
    for (const char c : text) {
        switch (c) {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            default:  escaped += c; break;
        }
    }
    return escaped;
}

std::string Box(int x, int y, int width, int height, const char* fill, int round) {
    return "<rect x=\"" + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(width) +
           "\" height=\"" + std::to_string(height) + "\" rx=\"" + std::to_string(round) + "\" fill=\"" + fill + "\"/>";
}

} // namespace

// ===== WHAT A SCREEN IS =====

ScreenShape ShapeOf(const DesktopScreenInfo& screen, ComputerForm computer) {
    if (!screen.builtIn) return ScreenShape::Monitor;
    switch (computer) {
        case ComputerForm::AllInOne: return ScreenShape::Monitor;
        case ComputerForm::Tablet:   return ScreenShape::Tablet;
        // Also where the firmware does not say, or says "Desktop": a panel
        // inside the computer is a laptop's nearly always.
        default:                     return ScreenShape::Laptop;
    }
}

ScreenShape ShapeOf(const DesktopScreenInfo& screen) {
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
    // A phone or a tablet, which names no form; its first screen is its own.
    return screen.primary ? ScreenShape::Tablet : ScreenShape::Monitor;
#else
    // A monitor on a cable needs no look at the computer.
    if (!screen.builtIn) return ScreenShape::Monitor;
    return ShapeOf(screen, UltraCanvasHardwareInfo::GetComputerForm(ThisComputer()));
#endif
}

// ===== WHAT IT IS CALLED =====

ScreenTitle TitleOf(const DesktopScreenInfo& screen) {
    if (screen.builtIn) {
        static const std::string computer = UltraCanvasHardwareInfo::GetComputerModelName(ThisComputer());
        if (!computer.empty()) return {computer, TrF("Built-in screen of {0}", computer)};
        // macOS has a name for the panel: "Built-in Retina Display".
        const std::string panel = screen.model.empty() ? Tr("Built-in screen") : screen.model;
        return {panel, panel};
    }
    const std::string& name = screen.model.empty() ? screen.name : screen.model;
    return {name, name};
}

ScreenTitle TitleOf(const std::vector<DesktopScreenInfo>& screens, size_t index) {
    if (index >= screens.size()) return {};
    const DesktopScreenInfo& screen = screens[index];
    ScreenTitle title = TitleOf(screen);
    // Two monitors of one model: which connection each hangs on.
    const auto alike = std::count_if(screens.begin(), screens.end(), [&title](const DesktopScreenInfo& other) {
        return TitleOf(other).full == title.full;
    });
    if (alike > 1 && !screen.name.empty() && screen.name != title.full) {
        title.shown += " (" + screen.name + ")";
        title.full += " (" + screen.name + ")";
    }
    return title;
}

std::string MeasuresOf(const DesktopScreenInfo& screen, bool dpi) {
    std::string text;
    const double inches = screen.DiagonalInches();
    if (inches > 0) {
        // As monitors are sold: with a decimal (15.6, 23.8), but a 27-inch
        // one whose rounded measures come to 27.15 is no 27.2.
        constexpr double kNearWhole = 0.18;
        const double whole = std::round(inches);
        const bool isWhole = std::abs(inches - whole) < kNearWhole;
        text = UltraLocalisation::FormatNumber(isWhole ? whole : inches, isWhole ? 0 : 1) + "″, ";
    }
    text += std::to_string(screen.pixelWidth) + " × " + std::to_string(screen.pixelHeight);
    if (dpi && inches > 0) text += ", " + TrF("{0} DPI", std::to_string(std::lround(screen.Dpi())));
    return text;
}

std::string LineOf(const std::vector<DesktopScreenInfo>& screens, size_t index, int number, bool brief) {
    if (index >= screens.size()) return "";
    const DesktopScreenInfo& screen = screens[index];
    std::string line = screen.primary ? TrF("Screen {0} (main screen)", std::to_string(number))
                                      : TrF("Screen {0}", std::to_string(number));
    line += " - ";
    const ScreenTitle title = TitleOf(screens, index);
    const std::string& name = brief ? title.shown : title.full;
    if (!name.empty()) line += name + ", ";
    return line + MeasuresOf(screen, !brief);
}

// ===== THE PICTURE =====

int StandHeight(ScreenShape shape, int screenHeight) {
    switch (shape) {
        case ScreenShape::Monitor: return std::clamp(screenHeight / 7, 5, kTallestStand);
        case ScreenShape::Laptop:  return std::clamp(screenHeight / 12, 4, 9);
        default:                   return 0;
    }
}

std::string Svg(ScreenShape shape, int width, int screenHeight, const Content& content) {
    width = std::max(width, 16);
    screenHeight = std::max(screenHeight, 12);
    const int stand = StandHeight(shape, screenHeight);
    const std::string across = std::to_string(width), down = std::to_string(screenHeight + stand);
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"" +
                      across + "\" height=\"" + down + "\" viewBox=\"0 0 " + across + " " + down + "\">"
                      "<defs><linearGradient id=\"w\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\">"
                      "<stop offset=\"0\" stop-color=\"#16324a\"/><stop offset=\"1\" stop-color=\"#2f8aa3\"/>"
                      "</linearGradient></defs>";
    // A laptop's keyboard is seen a little from above, so it is wider than
    // the lid; the lid keeps the screen's proportions.
    const int inset = shape == ScreenShape::Laptop ? std::clamp(width / 24, 2, 8) : 0;
    const int caseWidth = width - 2 * inset;
    const int caseHeight = screenHeight * caseWidth / width;
    const int caseTop = screenHeight - caseHeight;
    // An icon's case is thinner than a picture's, or nothing is left of the screen.
    const bool smallSize = screenHeight < 40;
    const int rim = smallSize                     ? 2
                    : shape == ScreenShape::Tablet ? std::clamp(screenHeight / 20, 4, 6)
                                                   : std::clamp(screenHeight / 40, 3, 4);
    if (shape == ScreenShape::Monitor) {
        const int neck = std::clamp(width / 9, 4, 26);
        const int foot = std::min(width, std::max(3 * neck, 14));
        const int footHeight = smallSize ? 2 : 4;
        svg += Box((width - neck) / 2, screenHeight - 1, neck, stand - 1, kStandShade, 0);
        svg += Box((width - foot) / 2, screenHeight + stand - footHeight, foot, footHeight, kStand, footHeight / 2);
    } else if (shape == ScreenShape::Laptop) {
        const int round = stand / 2;
        svg += "<path d=\"M0 " + std::to_string(screenHeight) + "H" + across + "V" +
               std::to_string(screenHeight + stand - round) + "q0 " + std::to_string(round) + " -" +
               std::to_string(2 * round) + " " + std::to_string(round) + "H" + std::to_string(2 * round) + "q-" +
               std::to_string(2 * round) + " 0 -" + std::to_string(2 * round) + " -" + std::to_string(round) +
               "z\" fill=\"" + kStand + "\"/>";
        // The hollow a finger opens the lid in.
        const int hollow = std::max(smallSize ? 6 : 10, width / 7);
        svg += Box((width - hollow) / 2, screenHeight, hollow, std::max(smallSize ? 1 : 2, stand / 3), kStandShade, 1);
    }
    const int corner = smallSize ? 3 : shape == ScreenShape::Tablet ? 7 : 4;
    svg += Box(inset, caseTop, caseWidth, caseHeight, kStandShade, corner);
    svg += Box(inset + 1, caseTop + 1, caseWidth - 2, caseHeight - 2, kCase, corner - 1);
    const Size2Di screen(caseWidth - 2 * rim, caseHeight - 2 * rim);
    svg += "<g transform=\"translate(" + std::to_string(inset + rim) + " " + std::to_string(caseTop + rim) + ")\">";
    svg += content ? content(screen) : Wallpaper(screen);
    return svg + "</g></svg>";
}

std::shared_ptr<UCImage> Make(ScreenShape shape, int width, int screenHeight, const Content& content) {
    const std::string svg = Svg(shape, width, screenHeight, content);
    return UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size());
}

// ===== WHAT A SCREEN SHOWS =====

std::string Wallpaper(const Size2Di& screen) {
    return Box(0, 0, screen.width, screen.height, "url(#w)", screen.height < 40 ? 1 : 2);
}

std::string Caption(const Rect2Di& room, const std::string& number, const std::string& name) {
    const auto write = [middle = room.x + room.width / 2](const std::string& text, int baseline, int size, bool bold) {
        return "<text x=\"" + std::to_string(middle) + "\" y=\"" + std::to_string(baseline) +
               "\" font-family=\"sans-serif\" font-weight=\"" + (bold ? "bold" : "normal") + "\" font-size=\"" +
               std::to_string(size) + "\" fill=\"#ffffff\" text-anchor=\"middle\">" + Escaped(text) + "</text>";
    };
    constexpr int kNameSize = 12;
    std::string caption;
    if (!name.empty() && room.height >= 4 * kNameSize) {
        if (auto ctx = CreateRenderContext(Size2Di(4, 4), nullptr)) {
            FontStyle font;
            font.fontFamily = "sans-serif";
            font.fontSize = static_cast<double>(kNameSize);
            ctx->SetFontStyle(font);
            caption = TextWrapping::Ellipsize([&ctx](const std::string& text) {
                return static_cast<int>(std::ceil(ctx->GetTextDimensions(text, Size2Di(0, 0)).width));
            }, name, room.width - 12);
        }
    }
    // A number alone may take more of a small screen.
    const int size = room.height < 40 ? std::max(8, room.height * 2 / 3) : std::max(10, room.height / 3);
    const int middle = room.y + room.height / 2 - (caption.empty() ? 0 : kNameSize * 3 / 4);
    std::string svg = write(number, middle + size * 36 / 100, size, true);
    if (!caption.empty()) svg += write(caption, middle + size / 2 + kNameSize + 2, kNameSize, false);
    return svg;
}

std::string Capture(const Size2Di& screen, const ClipboardDib::RgbaImage& image) {
    std::vector<uint8_t> png;
    if (!image.IsValid() || !ClipboardDib::EncodePng(image, png)) return "";
    return "<image x=\"0\" y=\"0\" width=\"" + std::to_string(screen.width) + "\" height=\"" +
           std::to_string(screen.height) + "\" preserveAspectRatio=\"none\" xlink:href=\"data:image/png;base64," +
           Base64Encode(png, false) + "\"/>";
}

} // namespace UltraCanvas::ScreenPicture

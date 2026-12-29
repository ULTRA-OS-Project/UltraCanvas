// include/UltraCanvasScreenPicture.h
// A screen drawn as what it is - a monitor on its stand, a laptop with its
// keyboard, a tablet - and called what a person calls it, for every place
// where a screen is chosen:
//
//   const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
//   for (size_t i = 0; i < screens.size(); ++i) {
//       const ScreenShape shape = ScreenPicture::ShapeOf(screens[i]);
//       button->SetIcon(ScreenPicture::Make(shape, 160, 90, [&](const Size2Di& size) {
//           return ScreenPicture::Wallpaper(size) +
//                  ScreenPicture::Caption(Rect2Di(0, 0, size.width, size.height), "1", "DELL U2720Q");
//       }));
//       button->SetTooltip(ScreenPicture::LineOf(screens, i, i + 1));   // "Screen 1 (main screen) - DELL U2720Q, ..."
//   }
//
// What the screen shows is the caller's: SVG in the screen's own measures,
// for which Wallpaper, Caption and Capture are the usual pieces.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASSCREENPICTURE_H
#define ULTRACANVASSCREENPICTURE_H

#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasImage.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// What a screen is drawn as.
enum class ScreenShape { Monitor, Laptop, Tablet };

// What a person calls a screen: `shown` where there is little room (in its
// picture), `full` in words beside its number.
struct ScreenTitle {
    std::string shown;
    std::string full;
};

namespace ScreenPicture {

    // A monitor unless the screen is built in; then what the computer is,
    // read from its firmware once (UltraCanvasHardwareInfo::GetComputerForm):
    // an all-in-one's screen stands as a monitor does, a phone's or a
    // tablet's is a tablet, any other's a laptop's.
    ScreenShape ShapeOf(const DesktopScreenInfo& screen);
    ScreenShape ShapeOf(const DesktopScreenInfo& screen, ComputerForm computer);

    // The monitor's own name, the one on its case: "DELL U2720Q". A laptop's
    // panel has none, so it goes by the laptop's: "XPS 13 9310", "Built-in
    // screen of XPS 13 9310". Where the monitor does not say, the name of
    // its connection ("HDMI-1", "DISPLAY2"), which may be empty.
    ScreenTitle TitleOf(const DesktopScreenInfo& screen);
    // The same for screens[index], with its connection behind the name where
    // another of `screens` has the same one: "DELL U2720Q (HDMI-1)".
    ScreenTitle TitleOf(const std::vector<DesktopScreenInfo>& screens, size_t index);

    // "27″, 3840 × 2160, 163 DPI"; without the DPI on request, and the
    // resolution alone where the monitor does not say how large it is.
    std::string MeasuresOf(const DesktopScreenInfo& screen, bool dpi = true);

    // "Screen 2 - DELL U2720Q, 27″, 3840 × 2160, 163 DPI"; the primary one
    // is "Screen 1 (main screen) - ...". `number`: what the caller shows
    // the screen with. `brief`, for a menu's line beside the picture: the
    // name as `shown` ("XPS 13 9310", not "Built-in screen of XPS 13 9310")
    // and no DPI.
    std::string LineOf(const std::vector<DesktopScreenInfo>& screens, size_t index, int number, bool brief = false);

    // What stands under a screen drawn `screenHeight` high: a monitor's
    // stand, a laptop's keyboard seen from its edge; 0 for a tablet.
    int StandHeight(ScreenShape shape, int screenHeight);
    inline constexpr int kTallestStand = 18;

    // The picture: `width` across, `screenHeight` high for the screen in its
    // case and StandHeight below that. `content` gives what the screen shows
    // as SVG, in the measures it is called with (the screen without the
    // case), from 0,0; left empty, the wallpaper.
    using Content = std::function<std::string(const Size2Di& screen)>;
    std::string Svg(ScreenShape shape, int width, int screenHeight, const Content& content = nullptr);
    std::shared_ptr<UCImage> Make(ScreenShape shape, int width, int screenHeight, const Content& content = nullptr);

    // ----- What a screen shows -----
    std::string Wallpaper(const Size2Di& screen);
    // A number, large, and a name under it, cut to the room; the name is
    // left out where the screen is drawn too small to read it on. `room`:
    // the part of the screen the two are centred in.
    std::string Caption(const Rect2Di& room, const std::string& number, const std::string& name);
    // A picture of what the screen really shows (UltraCanvasDesktopShell::
    // CaptureScreenImage, cut to it), filling it. "" when it cannot be
    // written as a PNG.
    std::string Capture(const Size2Di& screen, const ClipboardDib::RgbaImage& image);

} // namespace ScreenPicture

} // namespace UltraCanvas

#endif // ULTRACANVASSCREENPICTURE_H

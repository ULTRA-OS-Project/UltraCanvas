// Apps/UltraSnip/ui/UltraSnipCapture.h
// The arithmetic of a snip, with no window in sight so a test can run it:
// where the recording bar goes so it stays out of the recording, the file a
// snip goes to, and a file written whole under its UTF-8 name.
// Version: 0.4.0 - SnipScreen::monitor
// Version: 0.3.0 - ScreensInShot, ShrinkToFit: the monitors a whole-screen capture shows, for
//                  the choice of one of them, and their pictures made small for it
// Version: 0.2.1 - ToWindowUnits
// Version: 0.2.0 - RectBetween, ClipRect, CropToRgba, TopmostWindowAt and SnipWindowBounds moved to
//                  the framework (UltraCanvasScreenAreaPicker.h), named here as before
// Version: 0.1.1 - SnipFilePath
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasScreenAreaPicker.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraSnip {

// The rectangle arithmetic, the crop and the window under a point are the
// framework's (UltraCanvasScreenAreaPicker.h, ScreenArea), where they moved
// with the overlay
using SnipWindowBounds = UltraCanvas::ScreenAreaWindow;
using UltraCanvas::ScreenArea::RectBetween;
using UltraCanvas::ScreenArea::ClipRect;
using UltraCanvas::ScreenArea::CropToRgba;
using UltraCanvas::ScreenArea::TopmostWindowAt;

// A rectangle of the capture's pixels in the units a window is placed in:
// over `pixelsPerUnit`, the capture's scale (DesktopScreenImage::scale) - 1
// on X11 and Windows, where a window is placed in pixels, a display's
// backing scale on macOS, where it is placed in points. Anything not above
// 0 counts as 1.
UltraCanvas::Rect2Di ToWindowUnits(const UltraCanvas::Rect2Di& pixels, float pixelsPerUnit);

// One monitor of a whole-screen capture: its rectangle in the capture's
// pixels and the number it is shown with
struct SnipScreen {
    int number = 0;
    UltraCanvas::Rect2Di pixels;
    UltraCanvas::DesktopScreenInfo monitor;   // as the system lists it: its name, its size
};

// The monitors of `screens` (UltraCanvasDesktopShell::ListScreens) that the
// capture `shot` (its rectangle, in its own pixels) shows: each in the
// capture's pixels - a monitor's rectangle times its scale - cut to the
// capture, the ones it does not reach and repeats of one rectangle (a
// mirrored monitor) left out, and so is a monitor of another scale than the
// capture's (`shotScale`, DesktopScreenImage::scale): on a Mac each display
// counts its own pixels, so only the captured one's are the capture's; left
// to right, then top to bottom. Numbered
// with the system's own numbers where it gives every monitor a different
// one (Windows' display settings show them), else 1, 2, 3 in that order.
std::vector<SnipScreen> ScreensInShot(const std::vector<UltraCanvas::DesktopScreenInfo>& screens,
                                      const UltraCanvas::Rect2Di& shot, float shotScale = 1.0f);

// `image` made smaller, each pixel the average of those it covers, so that
// it fits in maxWidth x maxHeight with its proportions kept; as it is when
// it fits already. Never smaller than 1 x 1.
UltraCanvas::ClipboardDib::RgbaImage ShrinkToFit(const UltraCanvas::ClipboardDib::RgbaImage& image, int maxWidth, int maxHeight);

// Where a bar of barWidth x barHeight goes so it does not lie over
// `region`: centred above it with `gap` between, else below it, else at the
// top of `screen` (the bar is then in the recording, which cannot be
// helped); always within `screen`.
UltraCanvas::Rect2Di PlaceBarOutside(const UltraCanvas::Rect2Di& region, const UltraCanvas::Rect2Di& screen,
                                     int barWidth, int barHeight, int gap);

// The file a new snip goes to: `defaultPath` (the shell's default name and
// folder, "<Pictures>/Screenshots/Screenshot <date> <time>.png") with its
// extension replaced by `extension` (with or without the dot) and, when
// `folder` is not empty, its folder replaced by that one
std::string SnipFilePath(const std::string& defaultPath, const std::string& folder, const std::string& extension);

// `seconds` as "m:ss" / "h:mm:ss"
std::string FormatElapsed(double seconds);

// Writes `bytes` to the UTF-8 path, making the directory first; false with
// the reason
bool WriteFileBytes(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error);

// Copies the file at `from` to `to` (UTF-8 paths), replacing one there;
// false with the reason
bool CopyFileTo(const std::string& from, const std::string& to, std::string& error);

} // namespace UltraSnip

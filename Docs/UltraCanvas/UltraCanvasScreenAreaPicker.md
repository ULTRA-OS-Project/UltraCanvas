# UltraCanvas Screen Area Picker Documentation

## Overview

**UltraCanvasScreenAreaPicker** lets a person choose an area of the screen:
the screen, captured a moment before, is shown frozen in a borderless window
that covers it, dimmed, and the person drags a rectangle over it or clicks a
window. The answer is a rectangle in screen pixels; the pixels of it come
from the same capture (`ScreenArea::CropToRgba`). UltraSnip takes its
screenshots and recordings with it, and ChatCube's screenshot button puts the
chosen area into the message being written.

**File Location**: `include/UltraCanvasScreenAreaPicker.h`, `core/UltraCanvasScreenAreaPicker.cpp`
**Version**: 1.6.0 - the hint line on the pointer's monitor, or centred under the caller's bar (`SetHintCentre`); the magnification glass in a corner of the pointer's monitor; 1.5.0 - with several monitors a drag stays on the one it began on, and the size label keeps to that monitor: over the rectangle near the monitor's bottom (`ScreenArea::ScreenIndexAt`, `KeepInRect`, `PlaceSizeLabel`); 1.4.0 - `SetScreenMarks`: a monitor's number (or any short label) drawn large in the middle of its part of the dimmed screen, for a choice of monitor made beside the picker; 1.3.1 - `SetCoveredArea`: the glass lies in the very corner of the screen and gives way only to a window the caller keeps over the picker; the mouse pointer magnification glass (`SetMagnifier`): the pixels around the pointer enlarged in a corner, as in UltraPaint; at a display scale above 1 (125 %, 150 %, 200 % on X11 and Windows) the picker is the size of the capture and shows it one pixel to one; `GetPlacement`: where the open picker lies, for a window kept above it; on macOS the picker opens on the display the capture shows
**Author**: UltraCanvas Framework

## Features

- ✅ The frozen screen, dimmed, with the dragged rectangle in full colour and
  its size in pixels beside it; a crosshair under the pointer
- ✅ **One monitor at a time**: with several monitors a drag stays on the one
  it began on, and the size label keeps to that monitor - see *One monitor at
  a time*
- ✅ The **mouse pointer magnification glass**: a square in a corner showing
  the capture's pixels around the pointer enlarged (four times unless set,
  two to six), with a crosshair on the pointer's own pixel and the rectangle
  being dragged drawn over them - see *The magnification glass*
- ✅ **Window** mode: the window under the pointer is lit (the rest darker
  still) with its title and size; a click takes it, a drag still takes a
  rectangle
- ✅ Keys: **Enter** or **Space** takes the window under the pointer (Window
  mode) or the whole screen; **Escape** or a right click gives up
- ✅ Over everything, whatever had the keyboard: the picker's window is kept
  above every other, and Escape and Enter are held for the whole desktop
  while it is open (Windows, X11) - see *Above every window*
- ✅ The pure arithmetic in `ScreenArea` - the rectangle between two drag
  corners, a clip, the crop into straight RGBA, the topmost window under a
  point - usable and testable without a window
- ✅ macOS: placed in points (the capture is in pixels), on the display the
  capture shows - the one the mouse pointer is on - above the menu bar and
  the Dock, with the keyboard (`WindowType::Overlay`)

## Quick Start

Hide your own window first if it is not to be in the picture, and give the
window system a moment to take it off the screen (UltraSnip and ChatCube
wait 350 ms). Then capture, open the picker on the capture, and crop:

```cpp
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasScreenAreaPicker.h"

#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

class ScreenshotTaker {
public:
    // Call when the program's own window has left the screen
    bool Start(std::string& error) {
        if (!UltraCanvasDesktopShell::CanCaptureScreen()) {
            error = "This system cannot capture the screen.";
            return false;
        }
        if (!UltraCanvasDesktopShell::CaptureScreenImage(shot_, &error)) return false;
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        std::vector<ScreenAreaWindow> windows = ScreenArea::ListPickableWindows();
        picker_ = std::make_unique<UltraCanvasScreenAreaPicker>();
        picker_->SetTitle("My program");
        // Called once the picker has closed; the picker is let go of from
        // the UI thread's queue, never from inside its own callback
        picker_->onSelected = [this, app](const Rect2Di& area) {
            app->PostToUIThread([this, area]() {
                picker_.reset();
                ClipboardDib::RgbaImage image;
                std::vector<uint8_t> png;
                if (ScreenArea::CropToRgba(shot_, area, image) && ClipboardDib::EncodePng(image, png)) {
                    // ... write png to a file, put it on the clipboard, ...
                }
                shot_ = DesktopScreenImage();
            });
        };
        picker_->onCancelled = [this, app]() {
            app->PostToUIThread([this]() {
                picker_.reset();
                shot_ = DesktopScreenImage();
            });
        };
        const ScreenAreaMode mode = windows.empty() ? ScreenAreaMode::Rectangle : ScreenAreaMode::Window;
        return picker_->Open(shot_, mode, windows, &error);
    }

private:
    DesktopScreenImage shot_;
    std::unique_ptr<UltraCanvasScreenAreaPicker> picker_;
};
```

## Key API

### `UltraCanvasScreenAreaPicker`

| Call | Meaning |
|---|---|
| `SetTitle(title)` | The picker window's title where the window system shows one (a task switcher): the program's name. Before `Open`. |
| `Open(shot, mode, windows, &error)` | Show `shot` (a `DesktopScreenImage` from `UltraCanvasDesktopShell::CaptureScreenImage`) over the screen and let the person choose. `windows` (screen pixels, bottom first) is what Window mode offers; empty, a click takes nothing and only rectangles are chosen. False with the reason when the picture could not be shown. |
| `Close()` | Take the picker down without calling either callback. |
| `SetMode(mode)` | The shape while it is open: `ScreenAreaMode::Rectangle` or `ScreenAreaMode::Window` (`FullScreen` is for the caller, which then takes the whole capture without the picker). |
| `SetHintTop(top)` | Where the hint line starts from the top, in logical pixels - lower while something of the caller's sits over the top of the screen (UltraSnip's bar). |
| `SetHintCentre(x)` | Where the hint line is centred from side to side, in the units of `GetPlacement`: under a window the caller keeps over the picker (UltraSnip's bar, which is on one monitor). Without it, or with an `x` left of the picker, the hint is centred on the monitor the pointer is on - never across the seam of two. Kept on its monitor from side to side. While open, again whenever that window moves. |
| `SetCoveredArea(area)` | The rectangle a window of the caller's covers over the open picker (UltraSnip's bar), in the units of `GetPlacement`, with the window's frame; an empty rectangle for none. A corner of the magnification glass that would lie under it lies below it (above it, for a bottom corner); every other corner is the screen's own. While open, and again whenever that window moves. |
| `SetMagnifier(enabled, factor, size)` | The mouse pointer magnification glass: whether it shows, how many times the screen's size it enlarges (`ScreenArea::kMinMagnifierFactor` 2 to `kMaxMagnifierFactor` 6; `kDefaultMagnifierFactor` 4) and the square's side in logical pixels (`kMinMagnifierSize` 100 to `kMaxMagnifierSize` 400; `kDefaultMagnifierSize` 180). Values out of range are brought into it. Before `Open` or while open; without a call the glass shows at 4 times, 180 pixels across. |
| `SetScreenMarks(marks)` | Labels drawn large in the middle of rectangles of the screen - `ScreenAreaMark{bounds, text}`, the bounds in screen pixels as the capture counts them - white on a dark rounded square sized from the rectangle, under the dragged rectangle and the hint. For a choice of monitor made in a window of the caller's beside the picker: each monitor's number on the monitor itself, as display settings show them (UltraSnip's *Full screen* with several monitors). Before `Open` or while open; empty for none. |
| `IsOpen()` | Whether it is on the screen. |
| `GetPlacement(area)` | The rectangle of the screen the open picker covers, in the units a window is placed in and `UltraCanvasDesktopShell::ListScreens` counts: the capture's pixels on X11 and Windows, points on macOS, where the capture is one display. A window kept above the picker belongs on a monitor this touches (UltraSnip's bar). False while the picker is closed. |
| `onSelected(area)` | The chosen rectangle in screen pixels, as the capture counts them (on X11 and Windows the pixels of `ListScreens` too; on macOS the captured display's own pixels, while `ListScreens` counts points). Called after the picker window has closed. |
| `onCancelled()` | Escape, a right click, or the window closed. |
| `onReleased()` | A button went up over the picker while it is still open: a window kept above it (UltraSnip's bar) raises itself again. |

### `ScreenArea`

| Call | Meaning |
|---|---|
| `RectBetween(a, b)` | The rectangle between two drag corners, either way round, both corners inside it (a click is 1 x 1). |
| `ClipRect(rect, bounds)` | `rect` cut down to `bounds`; width or height 0 when they do not meet. |
| `CropToRgba(shot, area, out, &taken)` | `area` (screen pixels) out of `shot` as straight, opaque RGBA - what `ClipboardDib::EncodePng`, the clipboard and the image element take. Clipped to the shot; `taken` says what was taken. False when nothing of it is in the shot. |
| `ScreenIndexAt(screens, point)` | The index of the monitor `point` is on; in a gap between monitors of different sizes (which the picker covers too), the nearest one; -1 for an empty list. |
| `KeepInRect(point, rect)` | `point` moved the least way into `rect` - onto its last column or row where it lies past it; as it is for an empty `rect`. What keeps a drag on its monitor. |
| `PlaceSizeLabel(hole, width, height, screen, gap)` | Where the size label of the rectangle `hole` goes on `screen`: centred under it with `gap` between, over it where there is no room under it before the screen's bottom, just inside its foot where there is room neither under nor over it; kept on the screen from side to side. |
| `TopmostWindowAt(windows, point)` | The index of the topmost window under `point` (the list bottom first); -1 for none. |
| `ListPickableWindows()` | The windows Window mode offers: `UltraCanvasDesktopShell::ListWindows` without the minimized ones and those kept out of the taskbar, with their bounds, bottom first. Empty where the platform lists no windows (Wayland, macOS). |

### `UltraCanvasScreenAreaSelection`

The marquee element the picker lays over the frozen screen: the dimming, the
dragged rectangle and its size, the crosshair, the lit window and the hint.
The picker builds it; it is public for a caller that shows a capture in a
window of its own. `SetScreens(rects)` gives it the monitors in its own
(logical) coordinates; without them the whole element is one monitor.

## One monitor at a time

With several monitors the picker covers all of them, but an area is chosen
on one: a drag stays on the monitor it began on. The rectangle stops at that
monitor's edges however far the pointer goes on - onto the next monitor, or
into the gap beside a shorter one - so a snip never takes half a window from
one screen and a strip of the next. The monitors are
`UltraCanvasDesktopShell::ListScreens`', read when the picker opens and cut to
the capture; on macOS the capture is one display, which the whole picker is.

The hint line and the magnification glass keep to one monitor too: the hint
across the top of the monitor the pointer is on (or under the caller's bar,
`SetHintCentre`), the glass in a corner of the monitor the pointer - or the
drag - is on. Both went by the whole desktop: the hint lay across the seam
of two monitors, and the glass sat in a corner of the desktop's bounding
rectangle, which can be on another monitor or on none.

The size label goes with it. It lies under the rectangle; where the rectangle
comes so near that monitor's bottom that the label would not fit under it,
over the rectangle; where the rectangle fills the monitor's height, just
inside its bottom edge. From side to side it is kept on the monitor too. The
label of a lit window (Window mode) keeps to the monitor the window's middle
is on. The label used to be placed by the whole desktop's height, so on a
monitor shorter than the one beside it the label went below the monitor's
foot, out of sight.

## Above every window

A picker is often asked for by a key no window was given - Print Screen
through `UltraCanvasGlobalShortcut::StartExclusive` - or by another start of
the program handing its request on. The program has then not had the last
input, and Windows, like an X11 window manager that guards the focus, does
not give its new window the foreground: the window is put under the one in
use, without the keyboard. A picker opened so showed *around* the window in
use, which stayed bright and kept the mouse, and Escape went to that window.

So the picker does not depend on being given the foreground:

- its window is kept above every other (`WindowConfig::alwaysOnTop`:
  `WS_EX_TOPMOST`, `_NET_WM_STATE_ABOVE`), the one in use included;
- while it is open, **Escape** and **Enter** are held for the whole desktop
  (`UltraCanvasGlobalShortcut::StartExclusive`, on Windows and X11) and
  given back when it closes, so they reach the picker wherever the keyboard
  is. Space stays the window's own key. On Wayland a held key would put a
  question to the person, and on macOS the overlay has the keyboard: there
  the window's own keys answer;
- it still asks for the foreground (`RaiseAndFocus`), and on Windows that
  request now succeeds after a hooked key as well.

A window of your own that belongs over the picker - UltraSnip's bar - is
kept above it the same way, for as long as the picker is open. Ask once the
picker is open: on macOS the picker is at the screen saver's level, and the
window is put one level above it only if the picker is there when it asks
(otherwise at the floating level, behind the picker):

<!-- doc-check: std::shared_ptr<UltraCanvasWindow> bar; -->

```cpp
bar->SetAlwaysOnTop(true);    // after picker->Open, before the bar is shown
bar->Show();
bar->RaiseAndFocus();
// ... and when the picker has closed:
bar->SetAlwaysOnTop(false);
```

A click on the picker raises it over that window again; `onReleased` is
where the window raises itself back.

Put that window on a monitor the picker covers. On X11 and Windows the
picker covers every monitor; on macOS it covers one display, the one the
mouse pointer was on when the screen was captured. `GetPlacement` gives the picker's
rectangle in the units of `UltraCanvasDesktopShell::ListScreens`, which
`SetWindowPosition` takes:

<!-- doc-check: std::shared_ptr<UltraCanvasWindow> bar; UltraCanvasScreenAreaPicker picker; -->

```cpp
Rect2Di covered;
if (picker.GetPlacement(covered)) {
    for (const DesktopScreenInfo& screen : UltraCanvasDesktopShell::ListScreens()) {
        const bool touches = screen.x < covered.x + covered.width && covered.x < screen.x + screen.width &&
                             screen.y < covered.y + covered.height && covered.y < screen.y + screen.height;
        if (touches) {
            bar->SetWindowPosition(screen.x + 40, screen.y + 16);
            break;
        }
    }
}
```

## The magnification glass

Where a corner of the area has to sit on a pixel - the edge of a window, the
last row of a table - the pointer alone is too coarse. The picker shows the
glass UltraPaint has for its rectangle selection:

- a square in a corner of the screen (the top right one first) with the
  capture's pixels around the pointer enlarged, nearest-neighbour, so a
  pixel reads as a pixel - the capture itself, undimmed;
- the pointer's own pixel at its centre, marked by a crosshair along the
  diagonals that leaves the pixel and its neighbours free;
- the rectangle being dragged drawn over the pixels, its edges between the
  ones it takes and the ones it leaves;
- out of the pointer's way: when the pointer comes within 48 pixels of it,
  the glass moves to the corner farthest from the pointer. It takes no
  click; a drag passes beneath it;
- in the very corner, 12 pixels from the screen's edges - unless a window
  of the caller's lies there over the picker: tell the picker with
  `SetCoveredArea`, and the glass lies below that window instead of
  under it.

It shows while an area is placed to the pixel: in `Rectangle` mode, and
during a drag in `Window` mode (a window is taken with a click anywhere on
it). The factor is on top of the screen's own size: at four, a pixel of the
capture is four physical pixels across, whatever the display's scale.

```cpp
UltraCanvasScreenAreaPicker picker;
picker.SetMagnifier(true, 6);             // six times, the usual size
picker.SetMagnifier(true, 3, 240);        // three times, a larger square
picker.SetMagnifier(false);               // no glass
```

A caller that keeps a window over the picker says where it is, in the
units `GetPlacement` answers in, once the picker is open and whenever the
window moves:

```cpp
UltraCanvasScreenAreaPicker picker;
// A bar 820 x 90 at (230, 8) on the screen; it does not reach the corners,
// so the glass stays in them
picker.SetCoveredArea(Rect2Di(230, 8, 820, 90));
picker.SetCoveredArea(Rect2Di());         // the bar is gone
```

An application that keeps settings offers the three values to the person
(UltraSnip and ChatCube: *Settings > Display > Mouse pointer magnification
glass*).

## Screen marks

A caller that asks which monitor to take - in a window of its own kept
above the picker - can number the monitors on the dimmed screen too, so
the choice and the screens match:

```cpp
UltraCanvasScreenAreaPicker picker;
std::vector<ScreenAreaMark> marks;
marks.push_back({Rect2Di(0, 0, 1920, 1080), "1"});
marks.push_back({Rect2Di(1920, 0, 2560, 1440), "2"});
picker.SetScreenMarks(marks);   // before Open, or while it is open
```

Each label is a fifth of its rectangle's shorter side high (32 to 160
logical pixels), in the middle of it.

## Platforms

| Platform | Placement |
|---|---|
| Linux (X11), BSD, Windows | A `WindowType::Borderless` window, kept above every other, at the capture's position and size, in physical pixels - at a display scale above 1 too: the window is given the capture's size over the device scale (`SetWindowSize` takes logical pixels) and the frozen picture is shown one capture pixel to one screen pixel. Escape and Enter are held for the whole desktop while it is open. |
| Linux (Wayland) | The same; the capture comes from the desktop portal and there is no window list, so rectangles only. |
| macOS | A `WindowType::Overlay` window - borderless, above the menu bar and the Dock, on every Space, given the keyboard - placed and sized in points: the capture's pixels over the capture's scale (`DesktopScreenImage::scale`). The capture is one display, the one the mouse pointer is on ([UltraCanvasDesktopShell](UltraCanvasDesktopShell.md)), and the picker opens on it - a second display too. A window put on top with `SetAlwaysOnTop(true)` while the picker is open lies one level above it. |
| Android, WebAssembly | No capture (`CanCaptureScreen()` false). |

## Notes

- Hide your windows before the capture and show them again in both
  callbacks: the picker shows only what was captured.
- The capture can be large (a 4K screen is 33 MB): let go of it
  (`shot = DesktopScreenImage()`) once the area is cropped.
- The hint texts go through `Tr` and are in the standard catalogue
  (`media/locale/en/Standard.json`).

# UltraCanvas Screen Picture Documentation

## Overview

**UltraCanvasScreenPicture** shows a person which screen is meant, wherever
one is chosen. It draws a screen as what it is - a monitor on its stand, a
laptop with its keyboard under it, a tablet - and calls it what it is called:
*DELL U2720Q*, or *Built-in screen of XPS 13 9310* for a laptop's own panel,
with its size, its resolution and its real pixels per inch. UOS-Settings
draws its picture of the screens with it, UltraSnip asks *Which screen?* with
it, and ChatCube's *Share screen* menu lists the screens with it.

**File Location**: `include/UltraCanvasScreenPicture.h`, `core/UltraCanvasScreenPicture.cpp`
**Version**: 0.1.0
**Author**: UltraCanvas Framework

## Features

- ✅ The shape from the hardware: `DesktopScreenInfo::builtIn` and the
  computer's form (`UltraCanvasHardwareInfo::GetComputerForm`) - a laptop's
  panel is a laptop, an all-in-one's stands as a monitor does
- ✅ The name on the monitor's case, the laptop's model for its own panel, the
  connection (`HDMI-1`, `DISPLAY2`) where a monitor does not say; two monitors
  of one model carry their connection as well
- ✅ Measures in the user's number format: *13.4″, 1920 × 1200, 169 DPI*
- ✅ What the screen shows is yours: a wallpaper, a number and a name, or the
  real capture of it - any SVG
- ✅ From menu icons (about 22 pixels high) to large pictures; vector, so sharp
  at every display scale

## Quick Start

```cpp
#include "UltraCanvasButton.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasScreenPicture.h"

#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

std::vector<std::shared_ptr<UltraCanvasButton>> MakeScreenButtons() {
    std::vector<std::shared_ptr<UltraCanvasButton>> buttons;
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    for (size_t i = 0; i < screens.size(); ++i) {
        const int number = static_cast<int>(i) + 1;
        const int width = 160;
        const int height = width * screens[i].height / screens[i].width;
        const ScreenShape shape = ScreenPicture::ShapeOf(screens[i]);
        const std::string name = ScreenPicture::TitleOf(screens, i).shown;

        auto button = CreateButton("screen" + std::to_string(number), 0, 0, 180, 130, name);
        button->SetIcon(ScreenPicture::Make(shape, width, height, [&](const Size2Di& glass) {
            return ScreenPicture::Wallpaper(glass) +
                   ScreenPicture::Caption(Rect2Di(0, 0, glass.width, glass.height), std::to_string(number), name);
        }));
        button->SetTooltip(ScreenPicture::LineOf(screens, i, number));
        buttons.push_back(button);
    }
    return buttons;
}
```

## API

Everything is in the namespace `UltraCanvas::ScreenPicture`.

| Function | What it gives |
|---|---|
| `ShapeOf(screen)` | `ScreenShape::Monitor`, `Laptop` or `Tablet`. A screen that is not built in is a monitor; for one that is, the computer is asked once and remembered |
| `ShapeOf(screen, computer)` | The same with the `ComputerForm` given |
| `TitleOf(screen)` | `ScreenTitle`: `shown` for a place with little room (*XPS 13 9310*), `full` in words (*Built-in screen of XPS 13 9310*). Both may be empty where the platform names nothing |
| `TitleOf(screens, index)` | The same, with the connection behind the name where another of `screens` has the same one: *DELL U2720Q (HDMI-1)* |
| `MeasuresOf(screen, dpi = true)` | *27″, 3840 × 2160, 163 DPI*; the resolution alone where the monitor does not say how large it is |
| `LineOf(screens, index, number, brief = false)` | *Screen 1 (main screen) - DELL U2720Q, 27″, 3840 × 2160, 163 DPI*. `brief`, for a menu beside the picture: the short name and no DPI |
| `Make(shape, width, screenHeight, content)` | The picture as a `UCImage`: `width` across, `screenHeight` for the screen in its case and `StandHeight` below it |
| `Svg(...)` | The same as SVG text, to be put into a larger picture |
| `StandHeight(shape, screenHeight)` | How much the stand or the keyboard adds below; 0 for a tablet, never more than `kTallestStand` (18) |
| `Wallpaper(size)` | A plain ground for the screen; what `Make` shows without `content` |
| `Caption(room, number, name)` | A large number and the name under it, cut to the room; without the name where it could not be read |
| `Capture(size, image)` | What the screen really shows, filling it |

`content` is called with the size of the screen inside its case and returns
SVG in those measures, from 0,0. Text put into it has to be escaped;
`Caption` does so.

## A picture of what is on the screen

`UltraCanvasDesktopShell::CaptureScreenImage` gives the whole screen;
`ScreenArea::CropToRgba` ([UltraCanvasScreenAreaPicker](UltraCanvasScreenAreaPicker.md))
cuts one monitor out of it. Make the cut small first: a picture 180 pixels
wide does not need the 8 million pixels of a 4K monitor, which `Capture`
would write into it as a PNG.

```cpp
std::shared_ptr<UCImage> PictureOf(const DesktopScreenInfo& screen, const ClipboardDib::RgbaImage& small) {
    return ScreenPicture::Make(ScreenPicture::ShapeOf(screen), 180, 101,
                               [&](const Size2Di& glass) { return ScreenPicture::Capture(glass, small); });
}
```

## Notes

- The names, sizes and `builtIn` come from
  [UltraCanvasDesktopShell](UltraCanvasDesktopShell.md)'s `ListScreens`, the
  computer from [UltraCanvasHardwareInfo](UltraCanvasHardwareInfo.md); what a
  platform does not tell is described there.
- A computer whose firmware gives no form - a virtual machine, some hand-built
  ones - but has a built-in screen is drawn as a laptop.
- The texts go through `Tr` and are in the standard catalogue
  (`media/locale/en/Standard.json`).

## See Also

- [UltraCanvasScreenAreaPicker](UltraCanvasScreenAreaPicker.md) - an area of
  the screen chosen over a frozen capture
- [UltraCanvasDesktopShell](UltraCanvasDesktopShell.md) - the screens

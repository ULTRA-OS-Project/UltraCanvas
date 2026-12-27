# UltraCanvas Tab Design Documentation

## Overview

**UltraCanvasTabDesign** holds the looks a tab strip
([`UltraCanvasTabbedContainer`](UltraCanvasTabExamples.md)) can have, and the
control a person picks one with. A design is a whole look: the shape of the
tabs, the strip behind them, what sets the open tab apart, the X, the unsaved
dot and the **+**. Its colours are the theme's roles, so it is right in a
light, a dark and a high contrast look.

An application keeps the design as a setting, puts it on every strip it shows,
and offers the picker in its settings window. UltraPaint and UltraFiler do
(*Settings > Display > Tab style*).

**File Location**: `include/UltraCanvasTabDesign.h`
**Version**: 1.0.0
**Author**: UltraCanvas Framework

## Features

- ✅ **The open tab stands out**: every design with an accent has it at 3:1 or
  more on the strip in all four looks, and every title at 4.5:1 on its tab
- ✅ **Shown, not described**: the picker draws each design as a small strip of
  three tabs, the middle one open
- ✅ **Nothing stays behind**: a design sets every field it depends on, so one
  put over another looks as it does on a new strip
- ✅ **The application's own choices stay**: tab height and widths, close
  buttons, the **+** and its place, the overflow list, reordering
- ✅ **Translated**: the designs' names are in the standard set of every
  language

## The designs

| `TabDesign` | Word in a settings file | The open tab |
|---|---|---|
| `FilledCapsule` | `filled-capsule` | a capsule filled with the accent |
| `OutlinedCapsule` | `outlined-capsule` | a light capsule outlined in the accent; the others are text only |
| `Boxes` | `boxes` | a box tinted and outlined in the accent; every tab has an outline |
| `LineBelow` | `line-below` | in the page's colour, with a line in the accent under it |
| `LineAbove` | `line-above` | in the page's colour, with a line in the accent over it |
| `Rounded` | `rounded` | rounded as in a browser, joined to the page |

`AllTabDesigns()` lists them in the picker's order, `TabDesignLabel` gives the
translated name. `TabDesignId` gives the word for a settings file and
`TabDesignFromId(word, fallback)` reads it back: a word it does not know - from
a later release - gives the fallback.

## A design on a strip

```cpp
auto tabStrip = std::make_shared<UltraCanvas::UltraCanvasTabbedContainer>("documents");
UltraCanvas::ApplyTabDesign(*tabStrip, UltraCanvas::TabDesign::FilledCapsule);
```

The colours are read from the theme in force when the design is put on. Put it
on again when the theme changes: `UltraCanvasThemeFollow::Style` does it at
once and after every change of look.

```cpp
static UltraCanvas::TabDesign design = UltraCanvas::TabDesign::LineBelow;   // the application's setting
auto tabStrip = std::make_shared<UltraCanvas::UltraCanvasTabbedContainer>("documents");
UltraCanvas::UltraCanvasThemeFollow::Style(tabStrip, "design",
    [](UltraCanvas::UltraCanvasTabbedContainer& tabs, const UltraCanvas::UltraCanvasTheme&) {
        UltraCanvas::ApplyTabDesign(tabs, design);
    });
```

A strip whose height the application sets gets it before the design: the
capsules are 24 px tall whatever the strip's height.

## The picker

`CreateTabDesignPicker(id, current, onPicked, options)` is an
`UltraCanvasGalleryPicker` with one tile per design. A click on a tile, the
arrow keys, Home and End pick one, and `onPicked` runs with it; an example is
drawn, never clicked into.

```cpp
auto page = UltraCanvas::CreateContainer("page", 0, 0, 480, 540);
UltraCanvas::TabDesignPickerOptions options;
options.width = 440;                                         // two columns from about 670 on
options.titles = { "cat.png", "logo.png", "map.png" };       // empty: Documents, Pictures, Music, translated
options.showUnsavedDot = true;                               // the third tab with an unsaved document's dot
auto picker = UltraCanvas::CreateTabDesignPicker("tab-designs", UltraCanvas::TabDesign::FilledCapsule,
    [](UltraCanvas::TabDesign picked) {
        std::string word = UltraCanvas::TabDesignId(picked);   // save it, put it on the strips
    }, options);
page->AddChild(picker);

UltraCanvas::SetPickedTabDesign(*picker, UltraCanvas::TabDesign::Boxes);   // "Restore defaults": onPicked does not run
UltraCanvas::TabDesign shown = UltraCanvas::GetPickedTabDesign(*picker);
```

Its height is what the designs need (about 500 px in one column). In a page
that can be shorter, put it in a container that scrolls; a design picked with
the keys is scrolled into view.

## See also

- [`UltraCanvasTabExamples.md`](UltraCanvasTabExamples.md) - the tab strip itself, and styling one by hand
- [`UltraCanvasTheme.md`](UltraCanvasTheme.md) - the roles the designs are made of
- [`UltraCanvasSettingsPageKit.md`](UltraCanvasSettingsPageKit.md) - the settings window the picker goes in

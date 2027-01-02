# UltraCanvas Colour Picker Documentation

<!-- doc-check: Color SampleScreenPixelUnderCursor(); -->

## Contents

- [Overview](#overview)
- [Features](#features)
- [Class Definition](#class-definition)
- [Following the theme](#following-the-theme)
- [Basic Usage](#basic-usage)
  - [Presentation variants](#presentation-variants)
  - [Light and dark styles](#light-and-dark-styles)
  - [Compact (sliders-only) variant](#compact-sliders-only-variant)
- [Colour Space Helpers](#colour-space-helpers)
- [Save-space layout (colour circle)](#save-space-layout-colour-circle)
- [Foreground-only picker](#foreground-only-picker)
- [Previewing a colour from elsewhere](#previewing-a-colour-from-elsewhere)
- [Interaction Summary](#interaction-summary)
- [Screen colour picker (eyedropper)](#screen-colour-picker-eyedropper)

## Overview

The **UltraCanvasColorPicker** is a comprehensive, self-contained colour selection
widget for the UltraCanvas Framework. It combines an HSV colour wheel (ring or
bar layout), a saturation/value area, preview swatches, a hex input field, a
model selector (HSV / HSL / RGB — tab bar **or** dropdown) and editable channel
sliders (thin or thick style) with a dedicated alpha channel — all rendered
natively with the framework's `IRenderContext` primitives.

**File Location**: `include/UltraCanvasColorPicker.h`
**Implementation**: `core/UltraCanvasColorPicker.cpp`
**Version**: 1.9.0 - `ColorPickerStyle::FromTheme`, `ApplyTheme`: the picker follows the theme
**Last Modified**: 2026-11-10
**Author**: UltraCanvas Framework

## Features

- ✅ **Hue ring** — drag around the wheel to pick the hue (Ring wheel style).
- ✅ **Hue bar** — alternative `Bar` wheel style: the SV rectangle grows to the
  maximum available area (with margin) and the full hue range is shown as a
  thick bar underneath it, without the ring.
- ✅ **Square / pixel-exact SV area** — `SetSVAreaShape` keeps the Bar style's
  SV area 1:1 instead of stretching it: `Square` takes the largest square that
  fits, `PixelExact` a square of `PixelExactSVSide` = **256 × 256 pixels**.
  8-bit channels have 256 steps (0..255), so at 256 pixels each column is one
  step of saturation and each row one step of value — every pixel is a
  different colour and none is skipped (a smaller area skips values, a larger
  one repeats them). The square is centred, the hue bar takes its width, and
  any height it does not need stays free under the controls.
- ✅ **Hue × lightness field** — `HueLightnessField` wheel style: one
  rectangle with the hue running top (red) to bottom through the spectrum and
  the lightness left (black) through the pure colour to right (white). A
  single click or drag picks colour and intensity together.
- ✅ **Colour + intensity sliders** — `HueLightnessSliders` wheel style: a
  colour (hue) bar and an intensity bar running from white through the pure
  colour to black, and - while the alpha channel is shown (`SetShowAlpha`,
  on by default) - a third, **transparency** bar running from fully
  transparent (left) to the opaque colour (right) over a checkerboard.
  `SetShowAlpha(false)` removes it with the alpha channel row. Compact: the
  bars take only their own height, so size the widget with
  `PreferredHeightForWidth`.
  Both hue × lightness styles pick at **full saturation** (HSL S = 1); the
  hue is kept at black and white so the markers stay on the chosen colour,
  and the channel sliders below still edit any colour.
- ✅ **Design selector** (optional) — `SetShowWheelStyleSelector(true)` puts
  a small dropdown in the top-right corner that lets the user switch between
  the four designs, each shown by its icon: **colour circle** (`Ring`),
  **colour slider + square** (`Bar`), **colour rectangle**
  (`HueLightnessField`) and **colour + brightness sliders**
  (`HueLightnessSliders`). The button shows the current design's icon alone;
  the list names each one. On the two rectangular designs it sits over the
  corner of the colour area, so it **hides while a drag on the colour area or
  the colour bar runs** and comes back on release; beside the circle the
  corner is free and it stays, and the sliders (colour, intensity and
  transparency) end short of it, so all of the colour range stays left of it. `onWheelStyleChanged` reports the user's
  choice (not `SetWheelStyle`), for a host that remembers it;
  `ColorPickerWheelStyleName` and `ColorPickerWheelStyleFromName` give each
  design the name a settings file keeps it under - `circle`, `square`,
  `rectangle`, `sliders` - and back. The icons are
  `media/icons/colorpicker/{ring,bar,field,sliders}.svg`.
- ✅ **Saturation / Value area** — drag inside the square (Ring) or the
  maximised rectangle (Bar). The first pixel column/row is 0 and the last is
  100 %, and each pixel is drawn in exactly the colour a click on it picks.
  The marker is grabbed wherever it is hit, including the part that hangs
  over the area's edge: a press on it keeps the colour and the drag moves it
  from there, while a press elsewhere (or just beside the area, which picks
  the nearest edge) jumps the colour to the pointer. The hue × lightness
  field's marker works the same way.
- ✅ **Preview swatches** — foreground (current) vs. background (previous) colour,
  with a swap symbol tucked into the corner between the two swatches. Click the
  background swatch to revert.
- ✅ **Transparent tile** — a small checkerboard tile in the
  free bottom-left corner between the two swatches. A left (Select) click makes
  the foreground transparent, a right (Adjust) click the background; only the
  alpha goes to 0, so the colour comes back when the alpha is raised again.
  `SetShowAlpha(false)` removes the tile with the alpha channel: a picker of
  opaque colours does not offer a transparent one.
- ✅ **Select / Adjust editing** — using the colour controls (hue wheel/bar, SV
  area and channel sliders) with the **Select (left)** button edits the
  **foreground** colour; using them with the **Adjust (right)** button edits the
  **background** colour (mirroring the eyedropper's left = foreground /
  right = background rule). While an Adjust edit is in progress the background
  swatch is outlined and tracks the change live; the `onBackgroundChanging` /
  `onBackgroundChanged` callbacks report background edits.
- ✅ **Full-surface hover preview** — hovering either swatch floods the whole
  widget background with that colour (opaque) so it can be judged on a large
  area; moving the pointer away restores the normal UI background.
- ✅ **Screen colour picker ("eyedropper")** — the button right of the background
  swatch arms a picking mode. The mouse button used on the icon selects the
  target swatch — **left (Select) mouse** targets the foreground colour, **right
  (Adjust) mouse** the background colour. The pointer becomes an eyedropper
  cursor and the **target swatch live-previews the pixel under the pointer** as
  the mouse moves, so you can see the colour before committing; the next click
  commits that pixel into the target swatch, and **Esc** cancels (discarding the
  preview). Hosts can override the behaviour (e.g. for real whole-screen
  sampling) via `onScreenColorPick`.
- ✅ **Hex input** — click to edit, accepts `#RGB`, `#RRGGBB` and `#RRGGBBAA`.
  With `SetShowAlpha(false)` it shows `#RRGGBB`, and an eight-digit code typed or
  pasted gives its colour alone.
- ✅ **Full inline text editing** — the hex and numeric value fields are real
  single-line editors: click places the caret, drag selects, double-click
  selects all, with the usual keyboard shortcuts (arrows / Home / End with
  Shift-selection, Ctrl+A/C/X/V, Ctrl/Shift+Insert, Ctrl+Delete = cut,
  Backspace/Delete, Tab / Shift+Tab to hop between fields, Enter commits,
  Esc cancels). Input is filtered per field (hex digits + `#`, digits, or
  digits + `.`/`-`).
- ✅ **Model selector** — either a **tab bar** (default) or a **dropdown**
  switches the channel editors between **HSV**, **HSL** and **RGB**. The two
  presentations are mutually exclusive (`SetModeSelector`). The dropdown is a
  real `UltraCanvasDropdown` child, so its list opens as a popup above the
  rest of the window.
- ✅ **Hover tooltips** — resting the pointer over a model choice (HSV / HSL /
  RGB: a tab, the dropdown, or an entry of its open list) or a channel / hex
  label (H, S, V, A, L, R, G, B, Hex) shows a short tooltip explaining what it
  is and its value range.
- ✅ **Channel sliders** — three colour channels plus alpha, each with a live
  gradient track and an editable numeric value box. Two presentations
  (`SetSliderStyle`): **Thin** (thin track, overhanging handle) or **Thick**
  (a thick bar that fully encloses the control point, Slider-demo style).
- ✅ **Value steppers** — optional `<` and `>` arrows inside each value field
  step the value by one unit (`SetShowValueSpinners`).
- ✅ **Collapsible colour definitions** — optionally hide the colour
  definitions - the **HSV / HSL / RGB tab bar and the four sliders** under it -
  behind a disclosure (dropdown-icon) row; **starts collapsed by default**
  (`SetSlidersCollapsible`). The disclosure row comes first and the section
  opens under it. By default the widget keeps a **fixed size**: the colour
  wheel / shading area fills the space the collapsed section leaves free, so
  expanding shrinks the shading area by exactly the space the section takes
  (and collapsing gives it straight back) instead of resizing the widget. The
  shading area absorbs the change best in **Bar** wheel style, where the SV
  rectangle fills the full available height. A `PixelExact` area does not grow
  past 256 pixels, so it is the other way round there:
  `PreferredHeightForWidth` sizes a collapsible PixelExact picker for its
  **expanded** sliders, which then open into the free space under the
  controls and leave the area exact in both states.
  `onSlidersExpandedChanged` reports the user opening or folding the section
  (not `SetSlidersExpanded`), for a host that remembers it.
- ✅ **Auto height** — `SetAutoHeight(true)` makes the widget take the height
  its content needs and keep it as the content changes: the colour
  definitions opened or closed, another design chosen (also from the design
  selector), the alpha row, the UI scale. It sets the height in the layout
  too, so in a flex column - a **toolbox panel** - what is below the picker
  moves up when the section folds and down when it opens: a folded picker
  takes only the room it uses. The height is `PreferredHeightForWidth`'s,
  except that a folded PixelExact area keeps no room for the sliders: the
  widget grows for them. Off by default.
- ✅ **Alpha channel** — checkerboard-backed alpha slider with rounded ends (the
  checkerboard is clipped to the rounded track so it matches the slider shape).
- ✅ **UI scaling** — `SetUIScale(0.6f)` renders the whole picker at 60% (all
  metrics and fonts), for embedding a smaller variant.
- ✅ **Compact mode** — hide the wheel/swatches for an inline sliders-only editor.
- ✅ **Callbacks** — `onColorChanging` (continuous) and `onColorChanged` (final).

## Class Definition

```cpp
namespace UltraCanvas {
    enum class ColorPickerModel        { HSV, HSL, RGB };
    enum class ColorPickerModeSelector { TabBar, Dropdown };  // mutually exclusive
    enum class ColorPickerSliderStyle  { Thin, Thick };
    enum class ColorPickerWheelStyle   { Ring, Bar, HueLightnessField, HueLightnessSliders };
    enum class ColorPickerSVAreaShape  { Fill, Square, PixelExact };  // Bar style's SV area

    // A container, not a bare element: the hex and value fields are typed
    // into through a real UltraCanvasTextInput child that moves to whichever
    // field is being edited.
    class UltraCanvasColorPicker : public UltraCanvasContainer {
    public:
        UltraCanvasColorPicker(const std::string& id, float x, float y, float w, float h);

        Color   GetColor() const;
        void    SetColor(const Color& color, bool notify = true);
        uint8_t GetAlpha() const;
        void    SetAlpha(uint8_t a, bool notify = true);
        void    SetHSV(float h, float s, float v, bool notify = true);

        ColorPickerModel GetModel() const;
        void             SetModel(ColorPickerModel m);   // HSV / HSL / RGB

        // Presentation choices
        void SetModeSelector(ColorPickerModeSelector s); // tab bar OR dropdown
        void SetSliderStyle(ColorPickerSliderStyle s);   // thin / thick bars
        void SetWheelStyle(ColorPickerWheelStyle s);     // ring / bar / hue x lightness
        void SetShowWheelStyleSelector(bool show);       // design dropdown, top right
        void SetSVAreaShape(ColorPickerSVAreaShape s);   // Bar: fill / 1:1 / 1:1 at 256 px
        static constexpr int PixelExactSVSide = 256;     // one pixel per 8-bit step
        void SetShowValueSpinners(bool show);            // < > arrows in value box
        void SetSlidersCollapsible(bool collapsible, bool expanded = false);
        void SetSlidersExpanded(bool expanded);
        void SetAutoHeight(bool on);                     // height follows the content
        void SetUIScale(float scale);                    // 0.6 = 60% sized picker
        void SetStyle(const ColorPickerStyle& s);        // ColorPickerStyle::Light() / Dark()

        void SetShowColorWheel(bool show);               // compact mode when false
        void SetShowAlpha(bool show);
        // false: foreground only - one swatch, no swap arrow, the right
        // button edits the same colour (a palette entry's editor)
        void SetShowBackgroundColor(bool show);
        // Ring design: swatches in the circle's corner, hex row under them
        void SetSaveSpace(bool on);

        // Foreground = current swatch, Background = previous swatch.
        Color GetForegroundColor() const;
        void  SetForegroundColor(const Color& c, bool notify = true);
        Color GetBackgroundColor() const;
        // notify = true fires onBackgroundChanging / onBackgroundChanged
        // (e.g. a palette's right click); false (default) just syncs the swatch.
        void  SetBackgroundColor(const Color& c, bool notify = false);

        // Built-in eyedropper control. `foreground` selects the target swatch
        // (true = foreground, false = background) for the preview and sample.
        bool IsScreenPickActive() const;
        void StartScreenPick(bool foreground = true);
        void CancelScreenPick();

        std::function<void(const Color&)> onColorChanged;
        std::function<void(const Color&)> onColorChanging;
        std::function<void(ColorPickerWheelStyle)> onWheelStyleChanged; // user's design choice
        std::function<void(bool expanded)> onSlidersExpandedChanged; // user opened / folded the section
        std::function<void(bool foreground)> onScreenColorPick; // host override
    };
}
```

## Following the theme

`ColorPickerStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's metrics and scale: the panel
for the surface, the raised surface for its panels with a hairline, the
well with the control border for the fields, ink and muted ink, the
accent; the markers keep their white and black unless the theme names
`color-picker.marker` and `color-picker.marker-outline`; the interface
font at the body size. Without a base it starts from `Dark()` or `Light()`
by the theme's flag, as the menu does. Under the theme policy a new picker
follows the theme by itself (`ApplyTheme`); a `SetStyle` by hand stops
that, `SetFollowTheme(true)` after it keeps both.

```cpp
auto picker = std::make_shared<UltraCanvasColorPicker>("picker", 260, 320);
ColorPickerStyle small = picker->GetStyle();
small.uiScale = 0.8f;
picker->SetStyle(ColorPickerStyle::FromTheme(UltraCanvasTheme::Current(), small));
picker->SetFollowTheme(true);
```

## Basic Usage

```cpp
#include "UltraCanvasColorPicker.h"

// Factory with an initial colour
auto picker = UltraCanvas::CreateColorPicker("picker", UltraCanvas::Colors::Red,
                                             20, 20, 290, 470);

picker->onColorChanged = [](const UltraCanvas::Color& c) {
    printf("Selected: %s\n", c.ToHexStringWithAlpha().c_str());
};

container->AddChild(picker);
```

### Presentation variants

```cpp
// Dropdown model selector instead of the tab bar (never both):
picker->SetModeSelector(UltraCanvas::ColorPickerModeSelector::Dropdown);

// Thick channel bars that enclose the control point (Slider-demo style):
picker->SetSliderStyle(UltraCanvas::ColorPickerSliderStyle::Thick);

// Replace the hue ring with a maximised SV rectangle + hue bar underneath:
picker->SetWheelStyle(UltraCanvas::ColorPickerWheelStyle::Bar);

// Keep the Bar style's SV area square at 256 x 256 - one pixel per 8-bit
// step of saturation and value - and size the widget for it (with
// collapsible sliders, for the sliders expanded):
picker->SetSVAreaShape(UltraCanvas::ColorPickerSVAreaShape::PixelExact);
picker->SetElementSize(UltraCanvas::Size2Df(290, picker->PreferredHeightForWidth(290)));

// Hue x lightness field (hue top -> bottom, black -> colour -> white):
picker->SetWheelStyle(UltraCanvas::ColorPickerWheelStyle::HueLightnessField);

// Colour slider + intensity slider (white -> colour -> black), and a
// transparency slider under them while the alpha channel is shown; the bars
// are short, so size the widget to fit what is left:
picker->SetWheelStyle(UltraCanvas::ColorPickerWheelStyle::HueLightnessSliders);
picker->SetElementSize(UltraCanvas::Size2Df(290, picker->PreferredHeightForWidth(290)));

// Let the user choose the design (circle, slider + square, rectangle,
// sliders) from a dropdown in the top-right corner, and remember the choice
// under its name ("circle", "square", "rectangle", "sliders"):
picker->SetShowWheelStyleSelector(true);
picker->onWheelStyleChanged = [](UltraCanvas::ColorPickerWheelStyle design) {
    printf("picker.design = %s\n", UltraCanvas::ColorPickerWheelStyleName(design));   // e.g. into the settings
};
// ... and on the next start, the name read back from the settings:
UltraCanvas::ColorPickerWheelStyle saved = UltraCanvas::ColorPickerWheelStyle::Ring;
if (UltraCanvas::ColorPickerWheelStyleFromName("sliders", saved)) picker->SetWheelStyle(saved);

// < and > stepper arrows inside the numeric value fields:
picker->SetShowValueSpinners(true);

// Hide the colour definitions (the HSV / HSL / RGB tabs and the four
// sliders) behind a disclosure icon, collapsed by default, and remember
// whether the user leaves them open:
picker->SetSlidersCollapsible(true, false);
picker->onSlidersExpandedChanged = [](bool expanded) {
    printf("Channels %s\n", expanded ? "open" : "folded");   // e.g. save it in the settings
};

// In a toolbox column: let the picker's height follow what it shows, so the
// tools below move up when the colour definitions fold away:
picker->SetAutoHeight(true);
picker->layoutItem.SetFlexGrow(0).SetFlexShrink(0);

// A 60% sized picker (pair the scale with a smaller widget size):
auto small = UltraCanvas::CreateColorPicker("small", color, 20, 20, 174, 282);
small->SetUIScale(0.6f);
```

### Light and dark styles

A picker draws its own surface, and left as constructed it is the dark one: a
charcoal panel with a red accent. In a light window take
`ColorPickerStyle::Light()` - a white surface, grey hairline fields and
outlines, near-black text and a blue accent - rather than filling in the
colours by hand. `ColorPickerStyle::Dark()` names the default. On a surface
that is not white (a dialog's grey), set `backgroundColor` to that surface so
the picker does not stand out as a block. The presets leave `uiScale` at 1, so
scale after setting the style.

```cpp
picker->SetStyle(UltraCanvas::ColorPickerStyle::Light());
picker->SetUIScale(0.78f);

// On a dialog's own grey:
UltraCanvas::ColorPickerStyle onGrey = UltraCanvas::ColorPickerStyle::Light();
onGrey.backgroundColor = UltraCanvas::Colors::WindowBackground;
picker->SetStyle(onGrey);
```

### Compact (sliders-only) variant

```cpp
auto compact = UltraCanvas::CreateColorPicker("compact", color, 20, 20, 260, 150);
compact->SetShowColorWheel(false);   // hide the wheel + swatches
```

## Colour Space Helpers

The header also exposes free helper functions so callers can round-trip colours
without losing hue information on greys:

```cpp
void  RGBToHSV(const Color& c, float& h, float& s, float& v);
void  RGBToHSL(const Color& c, float& h, float& s, float& l);
Color HSLToRGB(float h, float s, float l, uint8_t a = 255);
// HSV -> RGB is provided by the existing global Color HSV(h, s, v, a) helper.
```

## Save-space layout (colour circle)

`SetSaveSpace(true)` tightens the colour circle (`ColorPickerWheelStyle::Ring`)
design. The block under the circle - the swatches and the eyedropper at the
left; at the right the hex field on the block's bottom line and, in Dropdown
mode, the HSV/HSL/RGB dropdown above it - rises into the circle's free bottom
corners until the ring is a row gap (6 px) from the nearest part of it. With
the tab bar the hex field shares the swatches' lower row instead of their
upper one. The other designs ignore the flag.

At the default sizes (a 290 px wide picker, 36 px swatches) it saves 30 px
with the tab bar (494 -> 464) and 25 px in Dropdown mode (464 -> 439).

```cpp
auto picker = CreateColorPicker("fill", Color(32, 128, 192, 255), 0, 0, 290, 480);
picker->SetWheelStyle(ColorPickerWheelStyle::Ring);
picker->SetSaveSpace(true);
picker->SetAutoHeight(true);   // the height follows the new arrangement
```

## Foreground-only picker

A picker that edits one colour - a palette entry, a single fill - has no
background colour to offer. `SetShowBackgroundColor(false)` takes it away:
only the foreground swatch is drawn, the swap arrow is gone, and the right
button (on the colour controls and on the eyedropper) edits the foreground as
the left one does, so `onBackgroundChanged` never fires.

```cpp
auto entryPicker = CreateColorPicker("entry", Color(229, 57, 53, 255), 0, 0, 212, 300);
entryPicker->SetStyle(ColorPickerStyle::Light());
entryPicker->SetShowBackgroundColor(false);
entryPicker->SetAutoHeight(true);
```

`UltraCanvasColorPaletteManager` ([doc](UltraCanvasColorPaletteManager.md))
opens one in a popup when a palette swatch is right-clicked.

## Previewing a colour from elsewhere

Hovering the foreground or background swatch floods the whole picker with
that colour, so it can be judged on a large area. A colour hovered outside
the picker - a palette swatch under it - gets the same flood with
`SetSurfacePreview`, until `ClearSurfacePreview`; a swatch of the picker's own
under the pointer still shows that one.

```cpp
picker->SetSurfacePreview(Color(0, 119, 182, 255));   // the swatch under the pointer
bool previewing = picker->HasSurfacePreview();
picker->ClearSurfacePreview();                        // the pointer left it
```

`UltraCanvasColorPaletteManager` reports its hovered swatch through
`onColorHovered` / `onColorHoverEnded` for exactly this.

## Interaction Summary

| Action | Result |
|--------|--------|
| Drag on the hue ring / hue bar | Sets hue |
| Drag inside the SV area | Sets saturation & value |
| Press the SV marker and drag | Moves the marker from where it was grabbed, without first jumping |
| Drag inside the hue × lightness field | Sets hue (vertical) and lightness (horizontal) at full saturation |
| Drag the intensity bar | Sets lightness: white (left) → pure colour → black (right) |
| Drag the transparency bar (slider design, alpha shown) | Sets alpha: transparent (left) → opaque (right) |
| Click the design selector (top right, when shown) | Lists colour circle / colour slider + square / colour rectangle; picking one switches the design |
| Drag on a rectangular design's colour area or bar | Hides the design selector until the button is released |
| Hover a swatch | Floods the whole widget surface with that colour for a big-area preview |
| Click background (previous) swatch | Reverts to the background colour |
| Click the corner swap symbol | Swaps foreground and background colours |
| Left (Select) click the bottom-left transparent tile (alpha shown) | Makes the foreground transparent (alpha 0, colour kept) |
| Right (Adjust) click the bottom-left transparent tile (alpha shown) | Makes the background transparent (alpha 0, colour kept) |
| Click the eyedropper button | Arms picking: pointer becomes an eyedropper cursor |
| …then left (Select) click | Samples the pixel under the pointer into the foreground colour |
| …then right (Adjust) click | Samples the pixel under the pointer into the background colour |
| …Esc | Cancels picking |
| Click hex / value box | Begins inline editing with the caret at the click position |
| Drag in an edited field | Selects text; double-click selects all |
| Arrows / Home / End (+Shift) | Move the caret / extend the selection |
| Ctrl+A / Ctrl+C / Ctrl+X / Ctrl+V | Select all / copy / cut / paste (Ctrl+Insert copy, Shift+Insert paste, Ctrl+Delete cut) |
| Tab / Shift+Tab while editing | Commits and moves to the next / previous field |
| Enter / Esc while editing | Commits / cancels the edit |
| Click `<` / `>` in a value box | Steps the value by one unit (when spinners are enabled) |
| Click a tab or the dropdown | Switches HSV / HSL / RGB channel editors |
| Click the disclosure arrow | Shows/hides the HSV / HSL / RGB tabs and the channel sliders (when collapsible); with `SetAutoHeight` the widget grows or shrinks with them |
| Drag a channel/alpha slider | Adjusts that component |

Every drag captures the mouse: it keeps following the pointer outside the
picker (clamped to the end of the scale) and ends where the button is
released, wherever that is.

## Screen colour picker (eyedropper)

Without a host callback the picker runs its **built-in mode**: clicking the
eyedropper button changes the mouse pointer to the eyedropper
(`UCMouseCursor::Eyedropper`; the crosshair where its picture,
`media/lib/cursor/color-picker.png`, is missing), held over the whole window
with `UltraCanvasWindowBase::HoldMouseCursor()`, and installs a
window-level event filter. The next click anywhere in the window samples the
rendered pixel under the pointer via `UltraCanvasWindowBase::GetPixelColor()`:
the **left (Select)** button writes it into the foreground colour, the
**right (Adjust)** button into the background colour. Escape cancels, and so
does taking the picker out of the window; the filter is there only while a pick
runs. A host may close the picker from the callback that hands it the picked
colour.

Hosts that can sample the whole screen (outside the application window) can
take over by setting `onScreenColorPick`; the button then only raises the
callback and the host writes the pixel back:

```cpp
picker->onScreenColorPick = [picker](bool foreground) {
    Color pixel = SampleScreenPixelUnderCursor();   // host-provided
    if (foreground) picker->SetForegroundColor(pixel);
    else            picker->SetBackgroundColor(pixel, true);
};
```

The built-in eyedropper, the swap arrow and the transparent tile report a changed background
through `onBackgroundChanged` as well, so a host that mirrors the background
into its own state (a line colour, a secondary paint colour) stays in step.
A host may set the foreground or background from inside a background
callback during a right-button drag (re-syncing from its selection, say):
the value lands in the right swatch and the drag keeps editing the
background.

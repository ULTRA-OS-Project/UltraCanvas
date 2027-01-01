# UltraCanvasTooltipManager Documentation

**Version:** 2.6.1 - the pointer leaving the window a tooltip belongs to, or that window losing the focus, takes the tooltip away (`PointerLeftWindow`)  
**Last Modified:** 2026-11-18  
**Author:** UltraCanvas Framework

## Contents

- [Overview](#overview)
- [Basic Usage](#basic-usage)
  - [Including the Header](#including-the-header)
  - [Automatic tooltips](#automatic-tooltips)
  - [Showing a tooltip manually](#showing-a-tooltip-manually)
- [TooltipContent Reference](#tooltipcontent-reference)
- [TooltipStyle Reference](#tooltipstyle-reference)
  - [Presets](#presets)
  - [Soft shadow](#soft-shadow)
- [Its own window](#its-own-window)
- [Manager API Reference](#manager-api-reference)
- [Rendering Integration Notes](#rendering-integration-notes)
- [Dependencies](#dependencies)

## Overview

`UltraCanvasTooltipManager` is the framework-wide tooltip system. It shows a
single shared tooltip for the element under the pointer, handles show/hide
delays, positions the tooltip on the screen, and shows it in a window of its
own above every other window (see [Its own window](#its-own-window)). Any element with a tooltip — plain text via
`UltraCanvasUIElement::SetTooltip` or structured content via
`SetTooltipContent` — gets a tooltip automatically; application code normally
never calls the manager directly.

**Placement.** The tooltip sits above and to the right of the pointer: its
body ends `offsetY` (20 px) above the pointer's tip and starts `offsetX`
(12 px) to its right, so the line under the pointer — the text being read —
and the pointer's arrow stay in view, and it follows the pointer as it moves.
With no room above (near the top of the monitor) it goes below the pointer's
arrow instead, and with no room on the right, to the left of the pointer. The
room is the monitor's, not the window's: the tooltip of an element near the
top of a window, or of a bar along the bottom of the screen, rises above it.
Where the tooltip is drawn inside its window (see below) the room is the
window's.
The position passed to `UpdateAndShowTooltip` is the pointer's; an element
showing a tooltip for a fixed spot passes that spot's top edge.

The default look is a modern dark tooltip: dark neutral background, light
text, 6 px rounded corners and a soft drop shadow. A light preset is available
via `TooltipStyle::Light()`.

Tooltip content comes in two forms:

- a **plain string**, optionally containing Pango markup for inline styling
  (`"<b>bold</b>"`, `"<i>italic</i>"`, colored `<span>`s), and
- a **`TooltipContent`** value: an ordered list of structured blocks — bold
  title, two- or three-column table rows with optional color swatch and
  definable per-column alignment, bullet list items, free markup text and
  separators — laid out natively by the manager (defined in
  `UltraCanvasTooltipTypes.h`, included by the manager header).

## Basic Usage

### Including the Header

```cpp
#include "UltraCanvasTooltipManager.h"
```

### Automatic tooltips

```cpp
auto button = CreateButton("Save", 10, 10, 120, 40, "Save");
button->SetTooltip("Save the current document");           // plain text
button->SetTooltip("Press <b>Ctrl+S</b> to save");          // inline markup

// Structured tooltip — takes precedence over the plain-text tooltip
TooltipContent content;
content.AddTitle("Batch S10")
       .AddRow("temperature", "209.79 °C")
       .AddRow("pressure", "2.27 bar")
       .AddSeparator()
       .AddText("<i>Updated 2 s ago</i>");
button->SetTooltipContent(content);
// button->ClearTooltipContent() reverts to the plain-text tooltip.
```

### Showing a tooltip manually

```cpp
// e.g. from a chart hover handler; both forms are accepted
UltraCanvasTooltipManager::UpdateAndShowTooltip(window, text, cursorPosition);
UltraCanvasTooltipManager::UpdateAndShowTooltip(window, content, cursorPosition);

// with a custom style
TooltipStyle style = TooltipStyle::Light();
style.fontSize = 12.0f;
UltraCanvasTooltipManager::UpdateAndShowTooltip(window, text, cursorPosition, style);

UltraCanvasTooltipManager::HideTooltip();             // honors hideDelay
UltraCanvasTooltipManager::HideTooltipImmediately();  // no delay
```

## TooltipContent Reference

```cpp
TooltipContent content;
content.AddTitle("Sales 2026-08")                       // bold, titleFontSize
       .AddRow("Europe", "1 204 t")                     // two-column table row
       .AddRow(Color(66,133,244,255), "Asia", "1 890 t") // ... with color swatch
       .AddRow("Africa", "312", "t")                    // three-column table row
       .AddRow(Color(15,157,88,255), "Americas", "986", "t")
       .AddBullet("wraps with a hanging indent")        // list item
       .AddSeparator()                                  // thin hairline
       .AddText("free text, <b>markup allowed</b>");    // Pango markup line
content.SetStyle(TooltipStyle::Light());                // optional per-tooltip style
```

Layout rules:

- **Rows** form a table of two or three columns. `AddRow(label, value)` makes
  a two-column row, `AddRow(label, value, value2)` a three-column row; both
  have an overload taking a leading `Color` swatch. Column 1 is drawn in the
  muted `secondaryTextColor`, the value columns in `textColor`.
- **Column widths** are the columns' natural widths when the row fits. When it
  does not, the first column is capped at 55 % of the available width and the
  remaining columns share what is left in proportion to their natural widths;
  over-wide cells wrap inside their column. Surplus width — a wide `AddText`
  block, say — is spread evenly over the gaps, so the last column always ends
  flush with the tooltip's right edge. If any row carries a swatch, all rows
  shift by the swatch gutter so the columns stay aligned.
- **Two- and three-column rows are separate tables.** Each arity is measured
  into its own grid and aligned by its own setting, so a two-column "Total"
  row appended to a three-column table never disturbs that table's columns.
- **Column alignment** is definable per column, separately for the two- and
  three-column table (`TooltipColumnAlign::Left | Center | Right | Decimal`):

  ```cpp
  content.SetColumnAlignment(TooltipColumnAlign::Left,     // two-column rows
                             TooltipColumnAlign::Right);
  content.SetColumnAlignment(TooltipColumnAlign::Right,    // three-column rows
                             TooltipColumnAlign::Decimal,
                             TooltipColumnAlign::Left);
  ```

  Alignment places the cell inside its column box; a cell wide enough to wrap
  also lays its own lines out that way. These per-tooltip settings win over
  the style's `columnAlign2` / `columnAlign3`; because they are stored outside
  `styleOverride`, switching theme with `SetStyle()` leaves the alignment
  untouched. The defaults — label left, values right — reproduce the classic
  tooltip look.
- **`Decimal` aligns numbers on their separator** rather than on an edge, so a
  column of mixed precision reads as one number stack:

  ```
       1,204.50 €          <- Decimal            1,204.50 €   <- Right
         -17.05 €                                  -17.05 €
           0.9  €                                      0.9 €
          12    €                                       12 €
       1,200.35 €                                 1,200.35 €
  ```

  The anchor of a cell is the **last `.` or `,` followed by a digit**, so a
  thousands separator never wins over the real decimal mark (both `1,204.50`
  and `1.204,50` resolve correctly) and a trailing unit with a period cannot
  steal it. A cell with no separator anchors at its end, which puts an integer
  right where the separator column sits. The column's anchor is the widest
  integer part in it, and the column reserves the widest integer part *plus*
  the widest fractional part — so it can be wider than any single cell, and no
  cell is clipped to stay aligned. Keep the unit in its own column (the
  three-column form) rather than in the number, so the digits own the column.
  A `Decimal` cell too wide for its column falls back to `Right`.
- **Escaping:** text passed to `AddTitle`, `AddRow` and `AddBullet` is treated
  as plain data — Pango markup characters (`&`, `<`, `>`) are escaped
  automatically, so arbitrary labels/values can never corrupt the rendering.
  Only `AddText` (and plain-string tooltips) interpret markup.
- **Style override:** `SetStyle()` attaches a `TooltipStyle` used when this
  tooltip is shown (per-element/per-chart theming). An explicit style passed
  to `UpdateAndShowTooltip` wins over the content's override.

Element integration (`UltraCanvasUIElement`):

```cpp
void SetTooltipContent(const TooltipContent& content);
const std::shared_ptr<TooltipContent>& GetTooltipContent() const;
void ClearTooltipContent();
bool HasTooltip() const;   // structured content or non-empty plain text
```

## TooltipStyle Reference

Defined in `UltraCanvasTooltipTypes.h` (re-exported by the manager header):

```cpp
// Row cell placement; Decimal lines numbers up on their '.' or ','
enum class TooltipColumnAlign { Left, Center, Right, Decimal };

struct TooltipStyle {
    // Appearance (defaults = dark theme, see presets below)
    Color backgroundColor = Color(45, 45, 48, 245);  // dark neutral, slightly translucent
    Color borderColor = Color(255, 255, 255, 36);    // subtle light hairline
    Color textColor = Color(242, 242, 242, 255);
    Color secondaryTextColor = Color(168, 168, 174, 255); // row labels, muted
    Color separatorColor = Color(255, 255, 255, 46); // AddSeparator() hairline
    Color shadowColor = Color(0, 0, 0, 90);          // peak (core) shadow alpha

    // Typography
    std::string fontFamily = "Sans";
    float fontSize = 11.0f;
    float titleFontSize = 12.0f;   // AddTitle() blocks (rendered bold)

    // Layout
    int paddingLeft = 10, paddingRight = 10;
    int paddingTop = 7, paddingBottom = 7;
    int maxWidth = 450;        // text wraps beyond this width
    int borderWidth = 1;
    float cornerRadius = ThemeRadius::Surface;   // the theme's, or a number of pixels
    int columnGap = 14;        // gap between adjacent table columns
    int rowSpacing = 2;        // vertical gap between content blocks

    // Column alignment, index 0 = left-most column. Two- and three-column
    // rows are separate tables, so each has its own alignment vector.
    // Values: Left | Center | Right | Decimal
    std::array<TooltipColumnAlign, 2> columnAlign2 = {Left, Right};
    std::array<TooltipColumnAlign, 3> columnAlign3 = {Left, Right, Right};
    // convenience setters, chainable:
    TooltipStyle& SetColumnAlignment(TooltipColumnAlign c1, TooltipColumnAlign c2);
    TooltipStyle& SetColumnAlignment(TooltipColumnAlign c1, TooltipColumnAlign c2,
                                     TooltipColumnAlign c3);

    // Shadow: soft drop shadow below the tooltip.
    bool hasShadow = true;
    Point2Di shadowOffset = Point2Di(0, 3);
    int shadowBlur = 10;       // spread in px; 0 = legacy hard-edged shadow

    // Behavior
    unsigned int showDelay = 300;  // ms before showing
    unsigned int hideDelay = 200;  // ms before hiding
    int offsetX = 12, offsetY = 20;  // gap right of / above the pointer
    bool followCursor = false;
};
```

### Presets

```cpp
static TooltipStyle TooltipStyle::Dark();   // the default dark theme
static TooltipStyle TooltipStyle::Light();  // white background, dark text
static TooltipStyle TooltipStyle::FromTheme(const UltraCanvasTheme& theme);   // Dark() or Light() by the theme, its roles over it
```

A tooltip shown without a style takes the manager's
(`UltraCanvasTooltipManager::SetStyle`, static; `GetStyle` reads it) - the
framework's dark tooltip until one is set. The application sets it from
the theme whenever the theme changes (`UltraCanvasTheme::SetCurrent`), so
tooltips agree with the window's look without the application's help; see
`Docs/UltraCanvas/UltraCanvasTheme.md`.

### Soft shadow

The renderer has no Gaussian-blur primitive, so the soft shadow is
approximated by stacking `shadowBlur` translucent rounded rectangles; the
per-layer alpha is derived so the fully overlapped core reaches
`shadowColor.a`. Set `shadowBlur = 0` to get the old single hard-edged
shadow rectangle, or `hasShadow = false` to disable the shadow entirely.

## Its own window

The tooltip is shown in a window of its own, `WindowType::Tooltip`: above
every other window, never focused, and the pointer passes through it to the
element it describes. Drawn into the window it belongs to, as it was until
2026-11, it was covered by any window above that one - every tooltip of
UltraDesktop's bars, which live in a window kept below all others, went under
the applications' windows - and it stopped at that window's edges.

| Platform | The tooltip's window |
|---|---|
| X11 (Linux, the BSDs) | override-redirect, `_NET_WM_WINDOW_TYPE_TOOLTIP`, an empty input shape, mapped raised |
| Windows | `WS_EX_TOPMOST \| WS_EX_TOOLWINDOW \| WS_EX_NOACTIVATE`, layered and `WS_EX_TRANSPARENT`, shown without activation |
| Wayland | a popup of the window the tooltip belongs to with no input region; beside a desktop on the layer shell, a surface on the overlay layer that never takes the keys |
| macOS | a borderless window that never becomes key, at the pop-up menu level, ignoring the pointer, with the system's shadow |
| the browser, Android | none: the tooltip is drawn inside its window |

The window is made the first time a tooltip of a window is shown, hidden with
the tooltip and shown again for the next one; a tooltip of another window gets
a new one. A closing window takes its tooltip and the tooltip's window with it
(`ForgetWindow`, which `UltraCanvasApplication` calls as a window closes), and
the tooltip's window is no application window: it never keeps `Run()` going,
is not counted by `ClosingEndsApplication`, is no jump target and is not
reported to assistive technology.

Because that window floats above every other, the tooltip goes as soon as
the pointer leaves the window it belongs to or that window loses the focus
(`PointerLeftWindow`, which `UltraCanvasApplication` calls on the window's
`MouseLeave` and `WindowBlur`); a tooltip still waiting for its delay is not
shown. The element the pointer was over gets its `MouseLeave` too, so the
pointer back on it asks for its tooltip again - unless an element holds the
pointer (a drag out of the window). Without this a tooltip stayed over another
program's window that had come over its own, where, drawn inside its window,
it had been covered with it.

The window is opaque, so in it the tooltip has square corners and no soft
shadow of its own; a compositing window manager gives a tooltip window a
shadow. Drawn inside its window the tooltip keeps the style's
`cornerRadius` and shadow.

```cpp
// Draw tooltips inside their windows, as before (on by default where the
// platform has the window)
UltraCanvasTooltipManager::SetUseOwnWindow(false);

// Where the tooltip on screen is: its own window, or nullptr while it is
// drawn inside the window it belongs to (or none is shown)
UltraCanvasWindowBase* shownIn = UltraCanvasTooltipManager::GetTooltipWindow();
```

The tooltip is drawn inside its window also whenever its own cannot be made.

## Manager API Reference

```cpp
// Show/update (honors showDelay unless the tooltip is already visible).
// Every overload also exists with TooltipContent instead of std::string;
// the no-style TooltipContent overloads honor content.styleOverride.
static void UpdateAndShowTooltip(UltraCanvasWindowBase* win, const std::string& text,
                                 const Point2Di& position);
static void UpdateAndShowTooltip(UltraCanvasWindowBase* win, const std::string& text,
                                 const Point2Di& position, const TooltipStyle& style);
static void UpdateAndShowTooltip(UltraCanvasWindowBase* win, const TooltipContent& content,
                                 const Point2Di& position);
static void UpdateAndShowTooltip(UltraCanvasWindowBase* win, const TooltipContent& content,
                                 const Point2Di& position, const TooltipStyle& style);

// Show with no delay (same std::string / TooltipContent overload pairs)
static void UpdateAndShowTooltipImmediately(UltraCanvasWindowBase* win, const std::string& text,
                                            const Point2Di& position);
static void UpdateAndShowTooltipImmediately(UltraCanvasWindowBase* win, const std::string& text,
                                            const Point2Di& position, const TooltipStyle& style);

static void HideTooltip();              // honors hideDelay
static void HideTooltipImmediately();

static void SetEnabled(bool enable);    // globally enable/disable tooltips
static bool IsEnabled();
static bool IsVisible();
static bool IsPending();                // show requested, delay running

static const std::string& GetCurrentText();
static Point2Di GetTooltipPosition();   // top-left of the tooltip body
static Size2Di GetTooltipSize();        // size of the tooltip body
static void UpdateTooltipPosition(const Point2Di& cursorPosition);

// Its own window (see "Its own window")
static void SetUseOwnWindow(bool use);  // default true; false draws it in its window
static bool GetUseOwnWindow();
static UltraCanvasWindowBase* GetTooltipWindow();   // nullptr: drawn in its window, or none
static void ForgetWindow(UltraCanvasWindowBase* win);        // a window is closing
static void WindowScaleChanged(UltraCanvasWindowBase* win);  // a window changed monitor scale
static void PointerLeftWindow(UltraCanvasWindowBase* win);   // the pointer left it, or it lost the focus

// Rendering (called by the window compositor of the window the tooltip is
// shown in: its own, or the one it belongs to)
static IRenderContext* Render(UltraCanvasWindowBase* win);
static Point2Di GetCompositePosition(); // GetTooltipPosition() minus shadow margins; 0,0 in its own window
```

## Rendering Integration Notes

- `Render()` draws into an off-screen surface sized to the tooltip body plus
  the soft-shadow margins (none in its own window); the surface is cached
  until the text, style, or target window changes. It answers only the window
  the tooltip is shown in, so the window it belongs to composites nothing
  while the tooltip has its own.
- The window compositor must blend the surface with
  `CompositeToSurface(nativeSurface, GetCompositePosition())` — an OVER
  blend, not a raw flush — because the shadow margins are translucent.
- Tooltip text is laid out with Pango markup; the text passed in is wrapped
  in a `<span>` carrying `fontSize`/`fontFamily`, so tooltip strings may
  themselves contain markup (e.g. `<b>`, `<span foreground="...">`).
- Text wider than `maxWidth` (less the padding) wraps at word boundaries and,
  where a word alone is too long - a URL, a file path, a hash - between any
  two of its characters. The box is sized to the wrapped text, so nothing a
  tooltip draws runs past its border. Over-wide table cells wrap the same way
  inside their column.

## Dependencies

- `UltraCanvasWindow`: target window, composition, and the tooltip's own
  window (`WindowType::Tooltip`)
- `UltraCanvasApplication`: hover tracking and show/hide timers
- `IRenderContext`: rendering context interface

# UltraCanvasSegmentedControl Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructor](#constructor)
  - [Factory Functions](#factory-functions)
  - [Segment Management](#segment-management)
  - [Segment Properties](#segment-properties)
  - [Selection — Single Mode](#selection--single-mode)
  - [Selection — Multiple / Toggle Modes](#selection--multiple--toggle-modes)
  - [Selection Mode](#selection-mode)
  - [Styling](#styling)
- [Enumerations](#enumerations)
  - [SegmentWidthMode](#segmentwidthmode)
  - [SegmentSelectionMode](#segmentselectionmode)
- [SegmentedControlStyle Structure](#segmentedcontrolstyle-structure)
- [Events and Callbacks](#events-and-callbacks)
- [Builder Pattern](#builder-pattern)
- [Usage Examples](#usage-examples)
  - [Basic Bordered Style (Single Selection)](#basic-bordered-style-single-selection)
  - [iOS-Style (Modern Preset)](#ios-style-modern-preset)
  - [Flat Style (Spaced Segments)](#flat-style-spaced-segments)
  - [Bar Style with Custom Colors](#bar-style-with-custom-colors)
  - [Toggle Mode (Text Formatting Toolbar)](#toggle-mode-text-formatting-toolbar)
  - [FitContent Width Mode (Alignment Toolbar)](#fitcontent-width-mode-alignment-toolbar)
  - [Disabled Segments](#disabled-segments)
  - [A Segment in Its Own Colour](#a-segment-in-its-own-colour)
  - [A Tooltip for Each Segment](#a-tooltip-for-each-segment)
  - [A Count in Each Segment](#a-count-in-each-segment)
  - [One Character per Segment (a Pager)](#one-character-per-segment-a-pager)
  - [Captions That Have to Fit](#captions-that-have-to-fit)
  - [An Icon Above Each Caption](#an-icon-above-each-caption)
  - [Variable-Length Segments with a Custom Theme](#variable-length-segments-with-a-custom-theme)
- [Keyboard Navigation](#keyboard-navigation)
- [See Also](#see-also)

## Overview

**UltraCanvasSegmentedControl** is a multi-segment selection control for choosing between mutually exclusive options (single mode) or toggling several options independently (multiple/toggle mode). It is well-suited for view-switchers, filter bars, formatting toolbars, and size pickers.

**Version:** 1.6.0 - `SegmentedControlStyle::FromTheme`, `ApplyTheme`: the control follows the theme
**Header:** `include/UltraCanvasSegmentedControl.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasUIElement`

## Features

- **Three Selection Modes**: Single, Multiple, Toggle
- **Three Width Modes**: Equal, FitContent, Custom (per-segment width)
- **Four Style Presets**: Default, Modern (iOS-like), Flat, Bar
- **Per-Segment Properties**: Text, icon, enabled flag, alignment
- **Keyboard Navigation**: Arrow keys, Home, End
- **Optional No-Selection**: Allow toggling the active segment off
- **Builder Pattern**: Fluent `SegmentedControlBuilder` API
- **Animation Hook**: Optional cross-fade between selections

## Header Include

```cpp
#include "UltraCanvasSegmentedControl.h"
```

## Class Reference

### Constructor

```cpp
UltraCanvasSegmentedControl(const std::string& identifier, float x, float y, float w, float h);
UltraCanvasSegmentedControl(const std::string& identifier, float w, float h);
explicit UltraCanvasSegmentedControl(const std::string& identifier);
```

### Factory Functions

```cpp
std::shared_ptr<UltraCanvasSegmentedControl> CreateSegmentedControl(
    const std::string& identifier, float x, float y, float w, float h);

std::shared_ptr<UltraCanvasSegmentedControl> CreateSegmentedControl(
    const std::string& identifier, const Rect2Di& bounds);
```

### Segment Management

```cpp
int  AddSegment(const std::string& text, TextAlignment alignment = TextAlignment::Center);
int  AddSegment(const std::string& text, const std::string& iconPath,
                TextAlignment alignment = TextAlignment::Center);
int  InsertSegment(int index, const std::string& text,
                   TextAlignment alignment = TextAlignment::Center);
void RemoveSegment(int index);
void ClearSegments();
int  GetSegmentCount() const;
```

### Segment Properties

```cpp
void        SetSegmentText(int index, const std::string& text);
std::string GetSegmentText(int index) const;

void SetSegmentIcon(int index, const std::string& iconPath);
void SetSegmentEnabled(int index, bool enabled);
bool IsSegmentEnabled(int index) const;
void SetSegmentWidth(int index, float width);    // Used with SegmentWidthMode::Custom
// One segment's text colour while it is not selected; selected, it takes
// selectedTextColor. Colors::Transparent restores the style's colours.
void SetSegmentTextColor(int index, const Color& color);
// One segment's own tooltip - an icon-only segment naming itself. It shows
// while the pointer is over that segment and switches as the pointer moves
// to the next; a segment without one shows the control's (SetTooltip).
void        SetSegmentTooltip(int index, const std::string& text);
std::string GetSegmentTooltip(int index) const;
// A chip after one segment's caption - a count. A faint pill in the
// segment's text colour, so it reads on the selected segment as on the
// others; the segment widens by it. "" removes it.
void        SetSegmentBadge(int index, const std::string& text);
std::string GetSegmentBadge(int index) const;
```

In `SegmentWidthMode::Equal` (the default) the control measures as wide as
its widest segment times the number of segments, so a control made without
a width (`-1`) leaves room for its longest caption.

### Selection — Single Mode

```cpp
void        SetSelectedIndex(int index);
int         GetSelectedIndex() const;
std::string GetSelectedText() const;
```

### Selection — Multiple / Toggle Modes

```cpp
void SetSelectedIndices(const std::vector<int>& indices);
std::vector<int> GetSelectedIndices() const;

void SelectSegment(int index, bool select = true);
void ToggleSegmentSelection(int index);
bool IsSegmentSelected(int index) const;

void SelectAll();
void DeselectAll();

std::vector<std::string> GetSelectedTexts() const;

void SetAllowNoSelection(bool allow);   // Allow deselecting the last active segment
```

### Selection Mode

```cpp
void                  SetSelectionMode(SegmentSelectionMode mode);
SegmentSelectionMode  GetSelectionMode() const;
```

### Styling

```cpp
void                   SetStyle(SegmentedControlStyle newStyle);
SegmentedControlStyle  GetStyle() const;

void              SetWidthMode(SegmentWidthMode mode);
SegmentWidthMode  GetWidthMode() const;
```

## Enumerations

### SegmentWidthMode

```cpp
enum class SegmentWidthMode {
    Equal,        // All segments equal width
    FitContent,   // Each segment sized to fit its content
    Custom        // Use SetSegmentWidth per segment
};
```

A caption stays on one line, its capitals centred on the segment's middle.
In a segment too narrow for it (Equal or Custom widths) it is shortened
with an ellipsis rather than wrapped: give the control the width its
longest caption needs, or use FitContent.

### SegmentSelectionMode

```cpp
enum class SegmentSelectionMode {
    Single,       // One segment selected at a time (default)
    Multiple,     // Multiple segments selectable
    Toggle        // Each segment is an independent toggle
};
```

## SegmentedControlStyle Structure

```cpp
struct SegmentedControlStyle {
    // State colors
    Color normalColor    = Colors::ButtonFace;
    Color selectedColor  = Colors::Selection;
    Color hoverColor     = Colors::SelectionHover;
    Color disabledColor  = Colors::LightGray;

    // Text colors per state
    Color normalTextColor    = Colors::TextDefault;
    Color selectedTextColor  = Colors::White;
    Color hoverTextColor     = Colors::TextDefault;
    Color disabledTextColor  = Colors::TextDisabled;

    // Borders & separators
    Color  borderColor      = Colors::ButtonShadow;
    double borderWidth      = 1.0f;
    Color  separatorColor   = Color(200, 200, 200, 255);
    double separatorWidth   = 1.0f;

    // Layout
    double cornerRadius       = ThemeRadius::Control;   // the theme's, or a number of pixels
    int    paddingHorizontal  = 10;
    int    paddingVertical    = 6;
    int    iconSpacing        = 6;
    int    segmentSpacing     = 0;  // Inter-segment gap

    // Typography
    std::string fontFamily;
    float       fontSize    = 12.0f;
    FontWeight  fontWeight  = FontWeight::Normal;

    // Animation
    bool   enableAnimation    = false;
    double animationDuration  = 0.15f;

    // Icons
    int iconSize = 16;
    float minFontSize = 0.0f;  // captions too wide for the control are drawn smaller, down to this; 0: never
    bool iconAsMask = false;   // tint one-colour icons with the segment's text colour
    bool iconAbove = false;    // the icon above the caption, not beside it

    // Presets
    static SegmentedControlStyle Default();
    static SegmentedControlStyle Modern();   // iOS-like blue
    static SegmentedControlStyle Flat();     // Spaced individual segments
    static SegmentedControlStyle Bar();      // No separators, solid bar

    // The framework theme's roles over a base's shape (UltraCanvasTheme.md)
    static SegmentedControlStyle FromTheme(const UltraCanvasTheme& theme, const SegmentedControlStyle& base);
    static SegmentedControlStyle FromTheme(const UltraCanvasTheme& theme);
    static SegmentedControlStyle FromTheme();
};
```

`FromTheme` puts the theme's roles over a base style's shape: the raised
surface for a segment at rest, the accent with text on it for the selected
one, the hover fill, the panel disabled, the control border and hairline
separators, the interface font at the body size. Under the theme policy a
new control follows the theme by itself (`ApplyTheme`); a `SetStyle` by
hand stops that, `SetFollowTheme(true)` after it keeps both.

```cpp
auto view = std::make_shared<UltraCanvasSegmentedControl>("view", 240, 28);
SegmentedControlStyle flat = SegmentedControlStyle::Flat();
view->SetStyle(SegmentedControlStyle::FromTheme(UltraCanvasTheme::Current(), flat));   // the roles over the Flat shape
view->SetFollowTheme(true);
```

## Events and Callbacks

```cpp
// Called when the selected index changes (single mode)
std::function<void(int)> onSegmentSelected;

// Called when the selection set changes (multiple/toggle modes)
std::function<void(const std::vector<int>&)> onSelectionChanged;

// Called for every click on a segment (regardless of state change)
std::function<void(int)> onSegmentClick;

// Called when a segment becomes hovered
std::function<void(int)> onSegmentHover;
```

## Builder Pattern

```cpp
auto control = SegmentedControlBuilder("filter", 50, 100, 420, 35)
    .AddSegment("All")
    .AddSegment("Active")
    .AddSegment("Completed")
    .AddSegment("Archived")
    .SetSelectedIndex(0)
    .OnSegmentSelected([](int index) {
        std::cerr << "Selected index " << index << std::endl;
    })
    .Build();
```

## Usage Examples

### Basic Bordered Style (Single Selection)

```cpp
auto basicControl = SegmentedControlBuilder("basic", 50, 100, 420, 35)
    .AddSegment("All")
    .AddSegment("Active")
    .AddSegment("Completed")
    .AddSegment("Archived")
    .SetSelectedIndex(0)
    .OnSegmentSelected([](int index) {
        const char* labels[] = {"All", "Active", "Completed", "Archived"};
        std::cerr << "Selected '" << labels[index] << "' (index "
                  << index << ")" << std::endl;
    })
    .Build();
container->AddChild(basicControl);
```

### iOS-Style (Modern Preset)

```cpp
auto iOSControl = CreateSegmentedControl("ios", 50, 200, 350, 32);
iOSControl->AddSegment("Map");
iOSControl->AddSegment("Transit");
iOSControl->AddSegment("Satellite");
iOSControl->SetStyle(SegmentedControlStyle::Modern());
iOSControl->SetSelectedIndex(0);
iOSControl->onSegmentSelected = [](int index) {
    std::cerr << "View mode index: " << index << std::endl;
};
```

### Flat Style (Spaced Segments)

```cpp
auto flatControl = CreateSegmentedControl("flat", 50, 290, 420, 35);
flatControl->AddSegment("Day");
flatControl->AddSegment("Week");
flatControl->AddSegment("Month");
flatControl->AddSegment("Year");
flatControl->SetStyle(SegmentedControlStyle::Flat());
flatControl->SetSelectedIndex(2);  // Pre-select "Month"
```

### Bar Style with Custom Colors

```cpp
auto barControl = CreateSegmentedControl("bar", 50, 380, 360, 36);
barControl->AddSegment("Small");
barControl->AddSegment("Medium");
barControl->AddSegment("Large");
barControl->AddSegment("X-Large");

SegmentedControlStyle barStyle = SegmentedControlStyle::Bar();
barStyle.normalColor       = Color(230, 230, 230, 255);
barStyle.selectedColor     = Color(0, 120, 215, 255);
barStyle.normalTextColor   = Color(80, 80, 80, 255);
barStyle.selectedTextColor = Colors::White;
barStyle.cornerRadius      = 8.0f;
barStyle.separatorWidth    = 0;

barControl->SetStyle(barStyle);
barControl->SetSelectedIndex(1);
```

### Toggle Mode (Text Formatting Toolbar)

In `Toggle` mode, each segment can be turned on or off independently. With
`SetAllowNoSelection(true)`, clicking the active segment again deselects it.

```cpp
auto textStyleControl = CreateSegmentedControl("textStyle", 50, 470, 200, 32);
textStyleControl->AddSegment("<b>B</b>");
textStyleControl->AddSegment("<i>I</i>");
textStyleControl->AddSegment("<u>U</u>");
textStyleControl->AddSegment("<span strikethrough=\"true\">S</span>");
textStyleControl->SetAllowNoSelection(true);
textStyleControl->SetWidthMode(SegmentWidthMode::Equal);
textStyleControl->SetSelectionMode(SegmentSelectionMode::Toggle);

textStyleControl->onSegmentClick = [textStyleControl](int index) {
    const char* labels[] = {"Bold", "Italic", "Underline", "Strikethrough"};
    if (textStyleControl->IsSegmentSelected(index)) {
        std::cerr << labels[index] << " ENABLED" << std::endl;
    } else {
        std::cerr << labels[index] << " DISABLED" << std::endl;
    }
};
```

### FitContent Width Mode (Alignment Toolbar)

```cpp
auto alignmentControl = CreateSegmentedControl("alignment", 50, 560, 400, 34);
alignmentControl->AddSegment("Left",   TextAlignment::Left);
alignmentControl->AddSegment("Center", TextAlignment::Center);
alignmentControl->AddSegment("Right",  TextAlignment::Right);
alignmentControl->SetWidthMode(SegmentWidthMode::FitContent);

SegmentedControlStyle alignAppearance;
alignAppearance.selectedColor = Color(52, 152, 219, 255);
alignAppearance.hoverColor    = Color(52, 152, 219, 64);
alignAppearance.cornerRadius  = 6.0f;
alignmentControl->SetStyle(alignAppearance);

alignmentControl->SetSelectedIndex(0);
```

### Disabled Segments

```cpp
auto disabledControl = CreateSegmentedControl("disabled", 50, 650, 600, 35);
disabledControl->AddSegment("Enabled 1");
disabledControl->AddSegment("Disabled");
disabledControl->AddSegment("Enabled 2");
disabledControl->AddSegment("Also Disabled");
disabledControl->AddSegment("Enabled 3");
disabledControl->SetSegmentEnabled(1, false);
disabledControl->SetSegmentEnabled(3, false);
disabledControl->SetSelectedIndex(0);
// Keyboard navigation automatically skips disabled segments.
```

### A Segment in Its Own Colour

One option set apart from the rest - a choice that leaves something out, in
red. The colour applies while the segment is not selected; selected, it reads
`selectedTextColor` like every other segment.

```cpp
auto assistant = CreateSegmentedControl("assistant", 50, 700, 600, 32);
assistant->AddSegment("None");
assistant->AddSegment("Claude Code");
assistant->AddSegment("Codex");
assistant->SetSegmentTextColor(0, Color(200, 30, 30));
assistant->SetSelectedIndex(1);
```

### A Tooltip for Each Segment

Icon-only segments say what they are in their own tooltips. A tooltip set
with `SetTooltip` on the control is read once, when the pointer comes in, so
changing it from `onSegmentHover` leaves the first segment's text up while
the pointer moves on; `SetSegmentTooltip` swaps the shown tooltip as the
pointer crosses from one segment to the next.

```cpp
auto shape = CreateSegmentedControl("shape", 50, 780, 102, 28);
shape->AddSegment("", "media/icons/snip-rectangle.svg");
shape->AddSegment("", "media/icons/snip-window.svg");
shape->AddSegment("", "media/icons/snip-screen.svg");
shape->SetSegmentTooltip(0, "Rectangle: an area you drag out");
shape->SetSegmentTooltip(1, "Window: the window you click");
shape->SetSegmentTooltip(2, "Full screen: the whole screen");
```

### A Count in Each Segment

A mail folder's tabs show how many messages each holds. The chip follows
the caption and takes the segment's text colour (white on the selected
accent segment, ink on the others), faint behind and full in its digits.
A width of `-1` lets the control measure itself, chips included:

```cpp
auto folders = CreateSegmentedControl("folders", 50, 860, -1, 28);
folders->AddSegment("All");
folders->AddSegment("Chats");
folders->AddSegment("Mail");
folders->SetSegmentBadge(0, "40");
folders->SetSegmentBadge(1, "12");
folders->SetSegmentBadge(2, "");     // an empty folder: no chip
folders->SetSelectedIndex(0);
```

### One Character per Segment (a Pager)

A segment whose caption is one character - a pager's "‹" and "›", a "+" -
has that character's drawn shape put in the middle of the segment. A word
is centred on its capitals so the captions of a row line up, but a lone
symbol has no capitals and sat 1.5 to 2 px low that way. No icon is needed
to get it centred:

```cpp
auto pager = CreateSegmentedControl("pager", 50, 820, 80, 28);
pager->AddSegment("\u2039");   // ‹
pager->AddSegment("\u203A");   // ›
```

### Captions That Have to Fit

In a narrow place - a tool panel - four words side by side may fit in one
language and not in the next, where they end in an ellipsis. With
`minFontSize` the control draws all its captions smaller first, just as small
as they need to fit, and shortens them only below that size. Its preferred
size stays the one at full size:

```cpp
auto scope = CreateSegmentedControl("scope", 0, 0, 240, 26);
SegmentedControlStyle narrow = scope->GetStyle();
narrow.paddingHorizontal = 4;
narrow.minFontSize = 8.0f;
scope->SetStyle(narrow);
scope->SetFollowTheme(true);
scope->SetWidthMode(SegmentWidthMode::FitContent);
```

### An Icon Above Each Caption

A choice that reads best as a small picture with its name under it - a page
upright or on its side - sets `iconAbove`. The icon and the caption are each
centred across the segment and sit as one group in the middle of its height;
`iconSpacing` is then the gap between them, so give the control the height
for both (the icon, the gap, a line of text and the vertical padding). A
segment with only an icon or only a caption is drawn as ever.

```cpp
auto orientation = CreateSegmentedControl("orientation", 50, 860, 230, 44);
SegmentedControlStyle stacked = orientation->GetStyle();
stacked.iconAbove = true;
stacked.iconAsMask = true;     // line drawings, in the segment's text colour
stacked.iconSpacing = 1;
orientation->SetStyle(stacked);
orientation->SetFollowTheme(true);   // the shape above, the colours the theme's
orientation->SetWidthMode(SegmentWidthMode::Equal);
orientation->AddSegment("Portrait", "media/icons/artcreator/16/opt-page-portrait.svg");
orientation->AddSegment("Landscape", "media/icons/artcreator/16/opt-page-landscape.svg");
```

### Variable-Length Segments with a Custom Theme

```cpp
auto customWidthControl = CreateSegmentedControl("customWidth", 50, 740, 500, 36);
customWidthControl->AddSegment("Short");
customWidthControl->AddSegment("Medium Length");
customWidthControl->AddSegment("Very Long Segment Name");
customWidthControl->SetWidthMode(SegmentWidthMode::FitContent);

SegmentedControlStyle greenAppearance = SegmentedControlStyle::Flat();
greenAppearance.selectedColor = Color(46, 204, 113, 255);
greenAppearance.hoverColor    = Color(46, 204, 113, 64);
customWidthControl->SetStyle(greenAppearance);

customWidthControl->SetSelectedIndex(1);
```

## Keyboard Navigation

When the control has focus:

- **Left / Right Arrow** — Navigate between segments
- **Up / Down Arrow** — Alternative navigation
- **Home** — Jump to the first enabled segment
- **End** — Jump to the last enabled segment
- Disabled segments are skipped automatically

## See Also

- [UltraCanvasButton](UltraCanvasButtonExamples.md) - Single-purpose clickable button
- [UltraCanvasMenu](UltraCanvasMenuExamples.md) - Menus with checkable/radio items
- [UltraCanvasToolbar](UltraCanvasToolbarExamples.md) - Toolbar of actions
- [UltraCanvasLabel](UltraCanvasLabelExamples.md) - Companion text element

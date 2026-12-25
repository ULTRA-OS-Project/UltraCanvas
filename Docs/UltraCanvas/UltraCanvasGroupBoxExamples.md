# UltraCanvasGroupBox Documentation

<!-- doc-check: UltraCanvasRadioGroup foodGroup; -->

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructors](#constructors)
  - [Factory Functions](#factory-functions)
  - [Key Methods](#key-methods)
  - [Callbacks](#callbacks)
- [Following the theme](#following-the-theme)
- [Usage Examples](#usage-examples)
  - [Basic framed group](#basic-framed-group)
  - [Checkable group (enables/disables its contents)](#checkable-group-enablesdisables-its-contents)
  - [Switch-activated section with an info icon](#switch-activated-section-with-an-info-icon)
  - [A panel the user closes](#a-panel-the-user-closes)
  - [A tool panel's header](#a-tool-panels-header)
  - [Collapsible card](#collapsible-card)
  - [Sections of a window as cards](#sections-of-a-window-as-cards)
- [Demo](#demo)

## Overview

**UltraCanvasGroupBox** is a titled container (a "group box" or "fieldset") that
visually frames a set of related child elements under a caption. It extends
`UltraCanvasContainer`, so it inherits the framework's full child-management,
layout, and scrolling machinery while adding a titled frame and optional
interactive behaviour.

**Version:** 1.8.0 - a title too long for the box ends in "…", with the whole of it as the tooltip
**Version:** 1.7.0 - a tool panel's header: the "…" button, a chip, the header as a focus stop, dragging by the header
**Header:** `include/UltraCanvasGroupBox.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasContainer`

## Features

- **Three Frame Styles**: `Framed` (classic fieldset, caption embedded in a gap
  in the top border), `Header` (caption strip + separator above the content) and
  `Flat` (no border, just a caption strip over an optional fill).
- **Title Alignment**: `Left`, `Center`, `Right`.
- **A title longer than the box** ends in "…" before the frame or the first
  button at its right, and the whole of it is the tooltip under the pointer
  (a tooltip set on the box with `SetTooltip` goes first). `GetTitle()` is
  always the whole title, `GetShownTitle()` what was last drawn of it.
- **Full Visual Styling**: border colour/width, corner radius, background fill,
  caption font/colour, header background and separator, content padding — all via
  `GroupBoxVisualStyle`.
- **Style Presets**: `GroupBoxVisualStyle::Default()`,
  `GroupBoxVisualStyle::Card()` (iOS-like grouped card) and
  `GroupBoxVisualStyle::SectionCard()` (a window section as a card on the
  page of `SectionPageColor()` - white on `Colors::SectionPage` under a light
  theme, the theme's panel on its ground under a dark one; the look
  UltraMail's panes and UltraPaint's side panel share).
- **Activator (checkbox or switch)**: an optional checkbox- or switch-style
  toggle in the title bar that enables/disables (greys out) the contained
  children. It can be placed on the **left or right** side of the title bar.
- **Info icon + help text**: an optional "ⓘ" icon (left or right) that reveals
  help text as a tooltip on hover.
- **Close button**: an optional "x" at the right end of the title bar
  (`SetCloseButton`, `onCloseClicked`) for a box that is a panel the user
  dismisses.
- **Collapsible**: a disclosure arrow collapses the box down to its title bar.
- **A tool panel's header** (what `UltraCanvasToolPanelStack` builds its
  panels with): a "…" button that opens the topic's dialog
  (`SetMoreButton`, `onMoreClicked`), a chip at the right of the title - a
  count or "in a table" (`SetHeaderChip`) -, the header as a focus stop
  (`SetHeaderFocusable`: Enter / Space fold the box, Shift+F10 or the Menu
  key and a right-click run `onHeaderContextMenu`, a focus ring), and the
  header as a drag handle (`SetHeaderDraggable`: `onHeaderDragStarted` /
  `Moved` / `Ended`, a click still folds the box). See
  [UltraCanvasToolPanelStack.md](UltraCanvasToolPanelStack.md).
- **Standard Container**: children are added with `AddChild()` and laid out by the
  CSS layout engine inside the frame, below the caption.

## Header Include

```cpp
#include "UltraCanvasGroupBox.h"
```

## Class Reference

### Constructors

```cpp
UltraCanvasGroupBox(const std::string& identifier, float x, float y, float w, float h,
                    const std::string& title = "");
UltraCanvasGroupBox(const std::string& identifier, float w, float h,
                    const std::string& title = "");
UltraCanvasGroupBox(const std::string& identifier, const std::string& title = "");
```

### Factory Functions

```cpp
auto gb = CreateGroupBox("settings", 20, 20, 300, 160, "Settings");
```

### Key Methods

```cpp
void SetTitle(const std::string& title);
const std::string& GetShownTitle() const;                  // as last drawn: "…" at the end of a cut one
void SetTitleAlignment(GroupBoxTitleAlignment alignment);   // Left / Center / Right
void SetFrameStyle(GroupBoxFrameStyle style);               // Framed / Header / Flat

void SetVisualStyle(const GroupBoxVisualStyle& style);
void SetTitleFont(const std::string& family, float size, FontWeight weight = FontWeight::Bold);
void SetTitleColor(const Color& color);
void SetBorderColor(const Color& color);
void SetBorderWidth(float width);
void SetCornerRadius(float radius);
void SetGroupBackgroundColor(const Color& color);
void SetContentPadding(float padding);

void SetCheckable(bool checkable);
void SetChecked(bool checked);
bool IsChecked() const;
void SetActivatorStyle(GroupBoxActivatorStyle style);   // Checkbox / Switch
void SetActivatorSide(GroupBoxIndicatorSide side);      // Left / Right
void EnableActivatorSwitch(GroupBoxIndicatorSide side = GroupBoxIndicatorSide::Right);

void SetInfoIcon(bool show);
void SetInfoIconSide(GroupBoxIndicatorSide side);       // Left / Right
void SetHelpText(const std::string& text);              // shows the info icon

void SetCloseButton(bool show);                         // an "x" at the right end of the caption
bool HasCloseButton() const;
void SetCloseButtonTooltip(const std::string& text);    // "Close" (in the user's language) by default

void SetCollapsible(bool collapsible);
void SetCollapsed(bool collapsed);
bool IsCollapsed() const;

void SetMoreButton(bool show);                          // a "…" left of the close button
void SetMoreButtonTooltip(const std::string& text);     // "Options" (in the user's language) by default
void SetHeaderChip(const std::string& text);            // a count or a context at the title's right; "" hides it
void SetHeaderFocusable(bool focusable);                // the title bar takes the focus (Tab, a host's F6)
void SetHeaderDraggable(bool draggable);                // a press that moves is a drag of the box
bool IsHeaderDragging() const;
void CancelHeaderDrag();
Rect2Df GetTitleBarRect() const;                        // the title bar, in the box's coordinates
```

### Callbacks

```cpp
std::function<void(bool)> onCheckedChanged;     // new checked state
std::function<void(bool)> onCollapsedChanged;   // new collapsed state
std::function<void()>     onCloseClicked;       // the close button was clicked
std::function<void()>     onMoreClicked;        // the "…" button was clicked
std::function<void(const Point2Di& windowPos)> onHeaderContextMenu;   // right-click, Shift+F10, Menu
std::function<void(const Point2Di& windowPos)> onHeaderDragStarted;
std::function<void(const Point2Di& windowPos)> onHeaderDragMoved;
std::function<void(const Point2Di& windowPos, bool cancelled)> onHeaderDragEnded;
```

## Following the theme

`GroupBoxVisualStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's shape (widths, radius,
indents, padding, the caption's weight) and its fills: a filled frame or
header takes the raised surface and the panel, a transparent one stays
transparent; the frame in a hairline, the caption in ink at the body size,
faint ink disabled; the activator's track in the accent and the control
border with the raised surface for its knob; the info and close icons in
muted ink, the accent and ink when hovered. Under the theme policy a new
group box follows the theme by itself (`ApplyTheme`, its scrollbars with
it); a `SetVisualStyle` by hand stops that, `SetFollowTheme(true)` after it
keeps both.

```cpp
auto section = std::make_shared<UltraCanvasGroupBox>("section", 300, 200, "Messages");
section->SetVisualStyle(GroupBoxVisualStyle::FromTheme(UltraCanvasTheme::Current(), GroupBoxVisualStyle::SectionCard()));   // the roles over the card
section->SetFollowTheme(true);
```

## Usage Examples

### Basic framed group

```cpp
auto gb = CreateGroupBox("food", 20, 20, 280, 150, "Best Food");
auto pizza   = std::make_shared<UltraCanvasRadio>("r1", "Pizza");
auto taco    = std::make_shared<UltraCanvasRadio>("r2", "Taco");
auto burrito = std::make_shared<UltraCanvasRadio>("r3", "Burrito");
gb->AddChild(pizza);
gb->AddChild(taco);
gb->AddChild(burrito);
window->AddChild(gb);

// The box only frames the radios. One-of-many selection comes from an
// UltraCanvasRadioGroup that lives as long as they do (e.g. a member of
// your window class).
foodGroup.AddRadioButton(pizza);
foodGroup.AddRadioButton(taco);
foodGroup.AddRadioButton(burrito);
```

### Checkable group (enables/disables its contents)

```cpp
auto gb = CreateGroupBox("notify", 20, 20, 300, 120, "Notifications");
gb->SetCheckable(true);
gb->SetChecked(true);
gb->AddChild(std::make_shared<UltraCanvasCheckbox>("snd", 240, 24, "Play sound"));
gb->onCheckedChanged = [](bool on) { /* ... */ };
```

### Switch-activated section with an info icon

```cpp
auto gb = CreateGroupBox("settings", 20, 20, 300, 130, "Settings");
gb->SetFrameStyle(GroupBoxFrameStyle::Header);
gb->EnableActivatorSwitch(GroupBoxIndicatorSide::Right);  // switch on the right
gb->SetInfoIconSide(GroupBoxIndicatorSide::Left);         // ⓘ on the left
gb->SetHelpText("Toggle the switch to enable or disable this section.");
gb->AddChild(std::make_shared<UltraCanvasCheckbox>("autosave", "Save automatically"));
gb->onCheckedChanged = [](bool on) { /* ... */ };
```

### A panel the user closes

`SetCloseButton(true)` puts an **x** at the right end of the caption, hover-
highlighted and with a tooltip. A click runs `onCloseClicked`; the box does
not hide itself, so the host decides what closing means (hide it, remove
it, ask first). Its colours are `closeIconColor`, `closeIconHoverColor` and
`closeHoverBackgroundColor` in `GroupBoxVisualStyle`. The media viewer's
Details panel is one.

```cpp
auto panel = CreateGroupBox("details", 20, 20, 360, 240, "Image information");
panel->SetFrameStyle(GroupBoxFrameStyle::Header);
panel->SetCloseButton(true);
panel->SetCloseButtonTooltip("Close (Esc)");
panel->onCloseClicked = [box = panel.get()] { box->SetVisible(false); };
```

### A tool panel's header

A box in the `Header` style with `SetCollapsible(true)` is one tool panel of a
column (`UltraCanvasToolPanelStack` does all of this for its panels). The
header carries a "…" button for the topic's dialog, a chip for a count or
the context the panel is shown for, and takes the keyboard: with
`SetHeaderFocusable(true)` Tab reaches the title bar before the contents (a
click does not take the focus, so a document keeps its caret), Enter or Space
fold the box, and a ring is drawn around the title bar. With
`SetHeaderDraggable(true)` a press on the title bar that moves four pixels
before its release is a drag: the box reports it and its host moves it, and a
press released in place still folds the box - on the release. The chip's
colours are `chipBackgroundColor` / `chipTextColor` (`chipFontSize`), the
ring's `focusRingColor`; the "…" button shares the close button's colours.
The header strip of the `Header` style is clipped to the frame's rounded
corners.

```cpp
auto paragraph = CreateGroupBox("paragraph", 0, 0, 270, 0, "Paragraph");
paragraph->SetFrameStyle(GroupBoxFrameStyle::Header);
paragraph->SetCollapsible(true);
paragraph->SetMoreButton(true);
paragraph->SetMoreButtonTooltip("Paragraph (Ctrl+Shift+P)");
paragraph->onMoreClicked = [] { /* open the Paragraph dialog */ };
paragraph->SetHeaderChip("1.15");
paragraph->SetHeaderFocusable(true);
paragraph->SetHeaderDraggable(true);
paragraph->onHeaderDragMoved = [](const Point2Di& at) { (void)at; /* show where it goes */ };
paragraph->onHeaderDragEnded = [](const Point2Di& at, bool cancelled) { (void)at; (void)cancelled; };
```

### Collapsible card

```cpp
auto gb = CreateGroupBox("info", 20, 20, 300, 160, "GROUPBOX");
gb->SetFrameStyle(GroupBoxFrameStyle::Header);
gb->SetVisualStyle(GroupBoxVisualStyle::Card());
gb->SetCollapsible(true);
```

### Sections of a window as cards

`SectionCard()` is one section of a window as a card: a hairline border,
8 px corners, the caption in bold grey over a hairline separator, 8 px of
padding inside. It is drawn for the `Header` frame style and for a page of
`SectionPageColor()` around the cards - on a page of its own colour a card
shows nothing but its hairline. It comes from the theme
(`SectionCard(theme)`; `SectionCard()` and `SectionPageColor()` read the
current one): under a light theme its colours are compile-time constants
beside the other UI colours (`Colors::SectionCardBackground`,
`SectionCardBorder`, `SectionCardCaption`, on `Colors::SectionPage`), so a
container drawn as a matching card can use them too; under a dark theme the
card is the theme's panel in a hairline (`line`) with the caption in muted
ink, on the theme's ground. A list inside a light card takes `Colors::ListRowHover`
and `Colors::ListRowSelected` for its rows (see
`UltraCanvasListViewExamples.md`). Applications that share them look alike,
and stay alike when they change; UltraMail and UltraPaint both build their
cards from them. Change what the content needs, not the look: the caption's
size to the application's body size, the padding.

```cpp
auto panel = CreateContainer("sidePanel", 0, 0, 300, 0);
panel->layout.SetFlexColumn().SetFlexGap(8);
panel->SetPadding(8);
panel->SetBackgroundColor(GroupBoxVisualStyle::SectionPageColor());   // the page under the cards, for the look

auto layers = CreateGroupBox("layers", 0, 0, 268, 0, "Layers");
layers->SetFrameStyle(GroupBoxFrameStyle::Header);
GroupBoxVisualStyle card = GroupBoxVisualStyle::SectionCard();   // the current theme's; SectionCard(theme) for another
card.titleFont.fontSize = 9.0f;     // the application's body size
card.contentPadding = 6.0f;
layers->SetVisualStyle(card);
layers->layout.SetFlexColumn().SetFlexGap(4);
panel->AddChild(layers);
```

## Demo

See `Apps/DemoApp/UltraCanvasGroupBoxExamples.cpp` for a showcase of all frame
styles, title alignments, and the checkable / collapsible behaviours.

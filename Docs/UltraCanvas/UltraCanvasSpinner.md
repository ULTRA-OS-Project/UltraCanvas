# UltraCanvas Spinner / SpinBox Control Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
  - [Value Modes (`SpinnerValueType`)](#value-modes-spinnervaluetype)
  - [Layouts (`SpinnerLayout`)](#layouts-spinnerlayout)
  - [Button Glyphs (`SpinnerButtonGlyph`)](#button-glyphs-spinnerbuttonglyph)
  - [Behaviour](#behaviour)
- [Class Definition](#class-definition)
- [Quick Start](#quick-start)
- [Factory Functions](#factory-functions)
- [Key API](#key-api)
- [Keyboard Reference](#keyboard-reference)
- [An editable combo box](#an-editable-combo-box)
- [Following the theme](#following-the-theme)
- [Notes](#notes)

## Overview

The **UltraCanvasSpinner** is the UltraCanvas control for selecting a value with
**up/down (or left/right) arrow buttons**. It is the framework's equivalent of a
*SpinBox* (Qt), *NumericUpDown* (WinForms), *NSStepper* (Cocoa),
*GtkSpinButton* (GTK) or an ARIA `spinbutton`.

A value can be changed four ways:

- Clicking the **increment / decrement arrow buttons**
- The keyboard **arrow keys** (`Up`/`Down`, `Left`/`Right`), plus `PageUp`/`PageDown` and `Home`/`End`
- The **mouse wheel** while hovering the control (`SetWheelNeedsFocus(true)`: only once it has the focus, for a field on a page that scrolls)
- **Typing** a value directly into the editable field (numeric modes)

**File Location**: `include/UltraCanvasSpinner.h`
**Version**: 1.11.0 - `SetWheelNeedsFocus`
**Author**: UltraCanvas Framework

## Features

### Value Modes (`SpinnerValueType`)
- ✅ **Integer** – whole-number stepping
- ✅ **Decimal** – fixed-precision floating stepping (configurable decimal places),
  shown with the person's language's decimal separator ("2,50" in German,
  `UltraLocalisation::FormatNumber`); the "." and "," keys both type it, and
  the typed text is read back with `UltraLocalisation::ParseNumber`
- ✅ **List** – cycle through an ordered list of arbitrary string values

### Layouts (`SpinnerLayout`)
- ✅ **UpDownRight** – editable field with stacked ▲/▼ buttons on the right (classic spin box)
- ✅ **SidesHorizontal** – `[dec] value [inc]` stepper with buttons flanking the field
- ✅ **FieldOnly** – the field alone, no step buttons; typing, the arrow keys and the
  mouse wheel still change the value (`HasButtons()` is false)
- ✅ **DropdownRight** – an editable combo box: a field to type in and one ▼ button that
  opens the list of values (`HasDropButton()` is true, `HasButtons()` false)

### Button Glyphs (`SpinnerButtonGlyph`)
- ✅ **Triangle** – filled triangle pointing up/down or left/right
- ✅ **Chevron** – two-stroke chevron
- ✅ **PlusMinus** – `+` / `−` (ideal for the horizontal stepper)

The glyph is drawn in proportion to the number beside it:
`SpinnerVisualStyle::glyphSize` (8) is its extent in pixels at a 12-size
text, and it follows the field's text size from there - 6 px at 9, Windows'
body text - in whole pixels and never past its button.

### Behaviour
- ✅ Min / max range, step, and page-step
- ✅ Optional **wrap-around** at the ends
- ✅ **Prefix / suffix** strings (e.g. `$`, ` s`, `°`)
- ✅ **Custom formatter** callback for arbitrary display text (month names, etc.)
- ✅ Inline **text editing** with commit (`Enter`) / cancel (`Esc`); focusing /
  clicking the field selects the current value so typing replaces it
- ✅ Optional **value dropdown** (`SetDropdownEnabled(true)`) — a combobox-style
  popup of every available value, opened by clicking the field
- ✅ **Values of your own in the list** (`SetDropdownValues`), in place of the
  min / max / step grid; the field still takes any other
- ✅ A typed value **applied as it is typed** (`SetUpdateWhileTyping(true)`)
- ✅ A held arrow button **repeats** its step (after 400 ms, then every 60 ms,
  while the pointer stays on it; `SetButtonRepeat`)
- ✅ Buttons render disabled at the range limits (unless wrapping)
- ✅ Full state feedback: hover, pressed, focused, disabled
- ✅ Event callbacks: value changed / changing, selection changed, editing finished

## Class Definition

```cpp
namespace UltraCanvas {
    class UltraCanvasSpinner : public UltraCanvasUIElement {
        // Spinner / spin-button component implementation
    };
}
```

## Quick Start

```cpp
#include "UltraCanvasSpinner.h"
using namespace UltraCanvas;

// Integer spinner: range 0–100, start 20, step 5
auto qty = CreateIntSpinner("qty", 20, 20, 120, 28, 0, 100, 20, 5);
qty->onValueChanged = [](double v) { /* use (int)v */ };

// Decimal spinner with a unit suffix
auto dur = CreateDecimalSpinner("dur", 20, 60, 140, 28,
                                0.0, 5.0, 1.5, 0.25, /*decimals*/ 2);
dur->SetSuffix(" s");

// List spinner: cycle arbitrary values (wraps around)
auto size = CreateListSpinner("size", 20, 100, 160, 28,
                              {"Small", "Medium", "Large", "X-Large"});
size->SetWrap(true);
size->onSelectionChanged = [](int idx, const std::string& text) { /* ... */ };

// Horizontal stepper:  [−] value [+]
auto stepper = CreateStepper("count", 20, 140, 140, 28, 1, 99, 1, 1);
```

## Factory Functions

| Function | Result |
|----------|--------|
| `CreateSpinner(id, x, y, w, h)` | Bare spinner (Integer mode, 0–100) |
| `CreateIntSpinner(id, x, y, w, h, min, max, initial, step)` | Integer spinner |
| `CreateDecimalSpinner(id, x, y, w, h, min, max, initial, step, decimals)` | Fixed-precision decimal spinner |
| `CreateListSpinner(id, x, y, w, h, items)` | Value-cycling list spinner |
| `CreateStepper(id, x, y, w, h, min, max, initial, step)` | Horizontal `[−] value [+]` stepper |

## Key API

```cpp
// Value
void   SetRange(double min, double max);
void   SetValue(double value);          // clamps/wraps + snaps to step grid
double GetValue() const;
int    GetIntValue() const;
void   SetStep(double s);
void   SetPageStep(double s);           // PageUp / PageDown amount
void   SetDecimals(int d);              // >0 switches to Decimal mode
void   SetValueType(SpinnerValueType);
void   SetWrap(bool);
void   SetSnapToStep(bool);             // false: a Decimal value keeps its own places
void   StepUp(double steps = 1.0);
void   StepDown(double steps = 1.0);
void   SetButtonRepeat(unsigned int delayMs, unsigned int intervalMs);   // 0: no repeat

// List mode
void        SetListItems(const std::vector<std::string>& items);
void        AddListItem(const std::string& item);
void        SetSelectedIndex(int index);
int         GetSelectedIndex() const;
std::string GetSelectedText() const;

// Display
void SetPrefix(const std::string&);
void SetSuffix(const std::string&);
void SetPlaceholder(const std::string&);
void SetTextAlignment(TextAlignment);
void SetFormatter(std::function<std::string(double)>);
void SetEditable(bool);

// Value dropdown (optional combobox-style picker)
void SetDropdownEnabled(bool);          // click the field to pick from a popup list
bool IsDropdownEnabled() const;
void SetDropdownValues(const std::vector<double>&);   // what the list offers; empty: the step grid
void OpenValueDropdown();
void CloseValueDropdown();

// Typing
void SetUpdateWhileTyping(bool);        // onValueChanged with every key, not only on Return
bool IsEditing() const;                 // a value is being typed

// Wheel
void SetWheelNeedsFocus(bool);          // no step while only hovered: the wheel scrolls the page instead

// Layout / style
void SetLayout(SpinnerLayout);          // UpDownRight, SidesHorizontal, FieldOnly, DropdownRight
bool HasButtons() const;                // step buttons: false for FieldOnly and DropdownRight
void SetButtonGlyph(SpinnerButtonGlyph);
void SetButtonThickness(float);
SpinnerVisualStyle& GetStyle();

// Callbacks
std::function<void(double)> onValueChanged;
std::function<void(double)> onValueChanging;
std::function<void(int, const std::string&)> onSelectionChanged; // List mode
std::function<void()> onEditingFinished;
std::function<void(double)> onStepsFinished;   // once per run of steps
bool IsStepping() const;                         // a run of steps is open
```

## Keyboard Reference

| Key | Action |
|-----|--------|
| `Up` / `Right` | Increment by one step |
| `Down` / `Left` | Decrement by one step |
| `PageUp` / `PageDown` | Step by the page amount |
| `Home` / `End` | Jump to minimum / maximum |
| digits / `.` / `,` / `-` | Begin typing a value (editable numeric modes); `.` and `,` both type the language's decimal separator |
| `Enter` | Commit the typed value |
| `Esc` | Cancel the edit and revert |
| `Alt`+`Down` | Open or close the value list, where there is one; in the open list `Up` / `Down` move and `Enter` chooses |

## An editable combo box

A field to type any value in, with an arrow that opens the usual ones -
ArtCreator's line width:

```cpp
auto width = CreateSpinner("lineWidth", 0, 0, 90, 24);
width->SetDecimals(2);
width->SetSnapToStep(false);            // 0.57 stays 0.57
width->SetRange(0, 400);
width->SetValue(2);
width->SetSuffix(" pt");
width->SetLayout(SpinnerLayout::DropdownRight);
width->SetDropdownValues({ 0, 0.25, 0.5, 0.75, 1, 2, 4, 8, 16, 24, 36 });
width->SetUpdateWhileTyping(true);      // the drawing follows every key
width->onValueChanged = [](double v) { /* draw it */ };
```

The layout needs no `SetDropdownEnabled`: its button opens the list, and a
click on the field types (with `SetEditable(false)` it opens the list too).
The arrow keys and the wheel step the value as in every layout.

With `SetUpdateWhileTyping(true)` each key that makes a number inside the
range calls `onValueChanged`, so typing 12.5 reports 1, 12 and 12.5; a number
past the range waits for `Enter` or the focus leaving, which take the nearest
value. `Esc` goes back to the value before the typing. `IsEditing()` is true
in those calls and `onEditingFinished` ends them (after `Esc` too), so a
caller that keeps undo makes the whole typing one step.

## Following the theme

`SpinnerVisualStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's metrics: the well with the
control border and the focus ring for the field, ink for the value and the
caret, the raised surface with the hover and pressed fills for the step
buttons and muted ink for their glyphs, the panel disabled, the interface
font at the body size. Under the theme policy a new spinner follows the
theme by itself (`ApplyTheme`); a `SetStyle` by hand stops that,
`SetFollowTheme(true)` after it keeps both.

```cpp
auto count = std::make_shared<UltraCanvasSpinner>("count", 90, 26);
SpinnerVisualStyle wide = count->GetStyle();
wide.buttonThickness = 24;
count->SetStyle(SpinnerVisualStyle::FromTheme(UltraCanvasTheme::Current(), wide));
count->SetFollowTheme(true);
```

For only a different text size, `SetFontSize` keeps the following: a theme
change brings the new colours and keeps the size. (A size written into
`GetStyle()` lasts only until the next theme change.)

```cpp
auto radius = std::make_shared<UltraCanvasSpinner>("radius", 90, 24);
radius->SetFontSize(11.0f);
```

## Notes

- In **List** mode `GetValue()` returns the selected index as a `double`; use
  `GetSelectedIndex()` / `GetSelectedText()` for convenience.
- `SetValue` and a typed value are rounded onto the step grid
  (`min + n * step`) unless `SetSnapToStep(false)`: then a Decimal spinner keeps
  any value to its `decimals` places and the buttons step by `step` from it -
  a measurement field that shows `8.61` and steps by `0.1`.
- Holding an arrow button down steps once at once, again after the repeat
  delay and then at the repeat interval, as a held arrow key does; sliding off
  the button pauses it, and the release ends it. `SetButtonRepeat(0, 0)` makes
  each click one step.
- `onValueChanging` and `onValueChanged` fire on every step. `onStepsFinished`
  fires once when a *run* of steps ends - the arrow button released, the
  arrow / Page / Home / End key released, the wheel at rest for half a second,
  or the focus or pointer gone - with the value the run ended on. A caller
  that records undo (ArtCreator's transform bar) applies each step at once and
  merges the steps of one run into one undo step, closing it here. A held
  key's repeats arrive as presses only on every platform, so its release ends
  the run at once.
- When `SetWrap(true)`, stepping past an end wraps to the opposite end; otherwise
  the value clamps and the corresponding button renders disabled.
- Text editing is available for Integer and Decimal modes when `IsEditable()` is
  true (the default). Set `SetEditable(false)` for arrow-only controls such as a
  month picker driven by a custom formatter. When a field is focused (or clicked)
  its current value is "selected", so the first keystroke replaces it rather than
  appending.
- `SetDropdownEnabled(true)` turns the spinner into a combobox: a single click on
  the field opens a popup listing every available value (the list items in List
  mode, or the `min..max` grid stepped by `step` in numeric modes). Editable
  numeric fields can still be typed into via a **double-click**. Numeric grids
  larger than 512 entries are not listed (the arrows / typing remain available);
  `SetDropdownValues` lists a chosen few instead.
  The list opens under the field, or above it when there is no room below -
  never over the field (`UltraCanvasMenu::OpenMenuAnchored`).

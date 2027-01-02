# UltraCanvas Table Size Picker

## Contents

- [Overview](#overview)
- [Use](#use)
- [Example](#example)
- [Key API](#key-api)
- [Following the theme](#following-the-theme)
- [Notes](#notes)

## Overview

**UltraCanvasTableSizePicker** is the grid a new table's size is picked on -
the *Insert table* grid of a word processor. Moving the pointer over its small
squares lights the rows and columns from the top-left corner to the square
under the pointer, a label under the grid says the size ("3 × 4 table", rows
× columns), and a click picks it.

The grid starts at 6 rows of 8 columns and grows by a row or a column
whenever the pointer - or the keyboard - reaches its last one, up to 15 × 20
and to what the window has room for. It is usually shown as a popup under a
button, which is what `AttachTo` sets up in one call.

**File Location**: `include/UltraCanvasTableSizePicker.h`
**Version**: 1.0.0
**Author**: UltraCanvas Framework

## Use

- The pointer over the grid lights a size; the gap after a square and the
  padding round the grid count as that square, the label line as none.
- A press and its release on the grid pick the size lit (`onPick`). A quick
  second press counts as a press too.
- The arrow keys move the lit corner - the first one lights 1 × 1 - and grow
  the grid at its edge; Home lights 1 × 1; Enter or the keypad's Enter picks;
  Escape cancels.
- As a popup (`OpenBelow`, `Toggle`, `AttachTo`) it opens under its button,
  at the button's left edge, and above it where the window has no room below;
  it is reset each time (start size, nothing lit). It takes the keyboard while
  it is up and gives it back to what had it when it goes. A pick closes it and
  then fires `onPick`; Escape, a click outside it, the button clicked again
  and `Close` close it and fire `onCancel`.
- In a layout like any element: given no size it is as large as its grid
  (`GetPreferredSize`) and follows it as the grid grows; given one, it keeps
  it.

## Example

```cpp
#include "UltraCanvasTableSizePicker.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasToolbar.h"
using namespace UltraCanvas;

// An "Insert table" tool: a click opens the grid under the button, and the
// size picked there goes to the document.
void AddInsertTable(UltraCanvasToolbar& bar, std::function<void(int rows, int columns)> insertTable) {
    auto button = bar.AddButton("insert-table", "Table", "", nullptr);
    button->SetAcceptsFocus(false);   // the document keeps the keyboard
    auto picker = CreateTableSizePicker("insert-table-grid");
    picker->onPick = [insertTable](int rows, int columns) { insertTable(rows, columns); };
    picker->AttachTo(*button);        // the button keeps the picker
}
```

Opened by hand, under any element, with a larger grid:

```cpp
#include "UltraCanvasTableSizePicker.h"
using namespace UltraCanvas;

std::shared_ptr<UltraCanvasTableSizePicker> MakeBigGrid() {
    auto picker = CreateTableSizePicker("grid");
    picker->SetMaximumSize(30, 30);
    picker->SetStartSize(10, 10);
    picker->onCancel = []() { /* nothing inserted */ };
    return picker;
}

void ShowGrid(UltraCanvasTableSizePicker& picker, UltraCanvasUIElement& anchor) {
    picker.OpenBelow(anchor);
}
```

## Key API

```cpp
struct TableSizePickerStyle {
    Color background, border, cellFill, cellBorder, litFill, litBorder, text;
    FontStyle font;           // the label's
    float cellSize = 18, cellGap = 2, padding = 6, labelHeight = 22;
    float borderWidth = 1, cornerRadius = ThemeRadius::Surface;
    static TableSizePickerStyle FromTheme(const UltraCanvasTheme& theme, const TableSizePickerStyle& base);
};

class UltraCanvasTableSizePicker : public UltraCanvasUIElement {
    // the grid
    void SetStartSize(int rows, int columns);     // 6 x 8
    void SetMaximumSize(int rows, int columns);   // 15 x 20
    int GetGridRows() const;
    int GetGridColumns() const;
    void Reset();                                  // start size, nothing lit
    // the size
    void SetHighlight(int rows, int columns);     // 0, 0: none; grows the grid to hold it
    int GetHighlightRows() const;
    int GetHighlightColumns() const;
    bool HasHighlight() const;
    std::string GetSizeText() const;               // "3 × 4 table" / "Insert table"
    bool Pick();                                   // as a click: closes, fires onPick
    // as a popup
    void OpenBelow(UltraCanvasUIElement& anchor);
    void Close();
    bool IsOpen() const;
    void Toggle(UltraCanvasUIElement& anchor);
    void AttachTo(UltraCanvasButton& button);      // the button's onClick toggles it
    Size2Df GetPreferredSize() const;
    // callbacks
    std::function<void(int rows, int columns)> onPick;
    std::function<void()> onCancel;
    std::function<void(int rows, int columns)> onHighlightChanged;
};

std::shared_ptr<UltraCanvasTableSizePicker> CreateTableSizePicker(const std::string& identifier);
```

## Following the theme

`TableSizePickerStyle::FromTheme` puts the theme's roles
(`UltraCanvasTheme.md`) over a base style's metrics: a raised surface with
the control border, the squares in the well with the control border, the lit
ones in the accent's tint ringed by the accent, the label in ink in the
theme's body font. Under the theme policy a new picker follows the theme by
itself (`ApplyTheme`); a `SetStyle` by hand stops that, and
`SetFollowTheme(true)` after it keeps both.

```cpp
auto picker = CreateTableSizePicker("grid");
TableSizePickerStyle large = picker->GetStyle();
large.cellSize = 24;
picker->SetStyle(TableSizePickerStyle::FromTheme(UltraCanvasTheme::Current(), large));
picker->SetFollowTheme(true);
```

## Notes

- To assistive technology it is a group named "Insert table" (or its
  `SetAccessibleName`), whose value is the size lit ("3 rows, 4 columns"); its
  action picks that size.
- `AttachTo` stores the picker in the button's `onClick`; the picker holds
  the button by a weak reference only (the popup's owner), so there is no
  ownership cycle. The picker must be owned by a `std::shared_ptr`
  (`CreateTableSizePicker`).
- The grid never shrinks while it is shown; the popup keeps the side of its
  button it opened on as it grows.
- UltraOffice's *Insert table* (a document's Insert, a deck's Table bar, and
  the Insert panel of both) is the reference user
  (`Apps/UltraOffice/UltraOfficeTools.h`, `ToolKind::TableSize`).

# UltraCanvas Table Format Box

## Contents

- [Overview](#overview)
- [What is in it](#what-is-in-it)
- [Example](#example)
- [Key API](#key-api)
- [Designs of your own](#designs-of-your-own)
- [Notes](#notes)

## Overview

**UltraCanvasTableFormatBox** holds the table tools of a word processor in one
box: ready-made designs, the header row, the cells' borders and their
background - for the table the caret of an
[UltraCanvasRichTextEdit](UltraCanvasRichTextEdit.md) is in. It goes into a
tool panel as a column of rows, or opens as a popup under a button.

**File Location**: `include/UltraCanvasTableFormatBox.h`
**Version**: 1.0.0
**Author**: UltraCanvas Framework

## What is in it

- **Designs**, each a small picture of itself: a grid, invisible lines, a
  frame only, lines between the rows, a grid with a header row, three lines,
  shaded rows, a blue grid. A click gives the whole table that look: its
  lines, its header row and the fill of its rows.
- **Header row**: the first row is one - bold on grey, and repeated at the top
  of every page the table runs on to.
- **Borders and background**: what the rest applies to - the selected *cells*
  (or the caret's), their *rows*, their *columns*, or the whole *table*.
- **The lines**, a button each: all, outside, inside, none (invisible),
  between the rows, between the columns; top, bottom, left, right. A button
  is pressed while its lines are drawn; pressing it draws them, pressing it
  again takes them away. One that the cells cannot have (one cell has nothing
  inside it) is off.
- **How a line is drawn**: style (solid, dashed, dotted, double), width in
  points and colour (the first swatch is automatic, the text's colour).
  Changing one changes the lines the cells have at once, and is what the next
  line is drawn with.
- **The cell background**: a swatch, or none (the first).

The box shows what the cells have; a value they do not agree on is blank.
Every change is one undo step of the editor. Outside a table, and in a
read-only editor, the box is off.

## Example

Under a button of a toolbar:

```cpp
#include "UltraCanvasTableFormatBox.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasToolbar.h"
using namespace UltraCanvas;

std::shared_ptr<UltraCanvasTableFormatBox> AddBordersButton(UltraCanvasToolbar& bar,
                                                            const std::shared_ptr<UltraCanvasRichTextEdit>& editor) {
    auto button = bar.AddButton("borders", "Borders", "", nullptr);
    button->SetAcceptsFocus(false);   // the document keeps the keyboard
    auto box = CreateTableFormatBox("table-box", editor);
    button->onClick = [box, anchor = button.get()]() { box->Toggle(*anchor); };
    // The box follows the caret.
    editor->onSelectionChanged = [box]() { box->Sync(); };
    return box;
}
```

In a panel it is a child like any other; given no width it takes its place's:

```cpp
#include "UltraCanvasTableFormatBox.h"
#include "UltraCanvasRichTextEdit.h"
using namespace UltraCanvas;

void AddToPanel(UltraCanvasContainer& panel, const std::shared_ptr<UltraCanvasRichTextEdit>& editor) {
    auto box = std::make_shared<UltraCanvasTableFormatBox>("table-box");
    box->SetEditor(editor);
    box->onChanged = []() { /* mark the document changed, say */ };
    panel.AddChild(box);
}
```

## Key API

```cpp
class UltraCanvasTableFormatBox : public UltraCanvasContainer {
    // the table
    void SetEditor(const std::shared_ptr<UltraCanvasRichTextEdit>& edit);   // held weakly
    void Sync();                                   // after the caret, the selection or the document changed
    // what the lines and the background apply to
    void SetScope(RichTableScope to);              // Cells (at first), Row, Column, Table
    RichTableScope GetScope() const;
    const RichBorder& GetLine() const;             // what the next line is drawn with
    // what it offers
    void SetDesigns(const std::vector<RichTableDesign>& designs);
    static std::string GetDesignName(const std::string& designId);   // translated
    void SetPalette(const std::vector<Color>& colors);
    // what its buttons do, for keys and menus of your own; false: nothing changed
    bool SetLines(const RichTableLines& lines, bool drawn);
    bool SetLineWidth(float widthPt);
    bool SetLineStyle(RichBorderStyle lineStyle);
    bool SetLineColor(const std::string& hex);     // empty: automatic
    bool SetBackground(const std::string& hex);    // empty: none
    bool SetHeaderRow(bool on);
    bool ApplyDesign(const RichTableDesign& design);
    // as a popup
    void OpenBelow(UltraCanvasUIElement& anchor);
    void Close();
    bool IsOpen() const;
    void Toggle(UltraCanvasUIElement& anchor);
    void SetPopupWidth(float width);               // 270
    // callbacks
    std::function<void()> onChanged;
    std::function<void()> onClosed;
};

std::shared_ptr<UltraCanvasTableFormatBox> CreateTableFormatBox(const std::string& identifier,
                                                                const std::shared_ptr<UltraCanvasRichTextEdit>& editor);
```

The document work is the editor's own and can be called without the box -
`GetCellBorders`, `SetCellBorders`, `RestyleCellBorders`, `SetCellShading`,
`ApplyTableDesign`: see
[A table's lines and designs](UltraCanvasRichTextEdit.md#a-tables-lines-and-designs).

## Designs of your own

A `RichTableDesign` states the lines round the table, between the rows and
between the columns, the header row and the fills; a border of width 0 is no
line. `RichTableDesigns()` are the framework's eight - "grid", "none",
"frame", "rows", "header", "threelines", "bands", "blue":

```cpp
#include "UltraCanvasTableFormatBox.h"
using namespace UltraCanvas;

void OfferHouseStyle(UltraCanvasTableFormatBox& box) {
    RichTableDesign house;
    house.id = "house";
    house.outerTop = house.outerBottom = RichBorder{1.5f, "#00539C", RichBorderStyle::Solid};
    house.rows = RichBorder{0.5f, "#B0C4DE", RichBorderStyle::Solid};
    house.headerRow = true;
    house.headerFill = "#DCE6F1";
    std::vector<RichTableDesign> designs = RichTableDesigns();
    designs.insert(designs.begin(), house);
    box.SetDesigns(designs);
}
```

## Notes

- The children have names of their own under the box's, for a test or a tour:
  `<id>.design-<design>`, `<id>.header`, `<id>.scope`, `<id>.line-<name>`
  (all, outside, inside, none, horizontal, vertical, top, bottom, left,
  right), `<id>.style`, `<id>.width`, `<id>.colour`, `<id>.background`.
- The box holds the editor by a weak reference, so an editor whose callback
  holds the box is no ownership cycle.
- A click in it puts the keyboard back into the text; typing a width leaves
  it in the field.
- As a popup it stays open for more than one change; a click outside, Escape
  and its button close it.
- UltraOffice's *Table* panel and the *Borders* button of its Layout tab are
  the reference user (`Apps/UltraOffice/UltraOfficeDocumentHost.cpp`).
- Test: `Tests/TableFormatBoxTest.cpp`.

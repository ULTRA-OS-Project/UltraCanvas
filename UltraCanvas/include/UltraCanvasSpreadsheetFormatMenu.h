// include/UltraCanvasSpreadsheetFormatMenu.h
// Cell-formatting menu for UltraCanvasSpreadsheet: alignment, number-format
// presets, font style, colours and column/row sizing, applied to the current
// selection. The grid opens it on a right-click; applications can also drop it
// behind a toolbar button.
// Version: 1.1.0 - BuildSpreadsheetCellMenuItems (the right-click on a cell: clipboard, clear, insert and
//                  delete rows and columns, the format entries, spelling), BuildSpreadsheetHeaderMenuItems
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasMenu.h"
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// NUMBER FORMAT PRESETS
// ============================================================================

// One entry of the "Number" submenu: a ready-made NumberFormat with a label and
// a live sample rendered through the same formatter the grid uses, so what the
// menu shows is what the cell will show.
struct SpreadsheetNumberFormatPreset {
    std::string label;
    NumberFormat format;
    // Sample of `format` applied to a representative value, for the menu's
    // right-hand column. Filled in by SpreadsheetNumberFormatPresets().
    std::string sample;
};

// The presets offered by the Number submenu, in menu order. An empty label
// marks a separator.
std::vector<SpreadsheetNumberFormatPreset> SpreadsheetNumberFormatPresets();

// Render `value` through `format` exactly as a cell would display it.
std::string SpreadsheetFormatSample(const NumberFormat& format, double value = 1234.5678);

// True when two formats would display identically - used to tick the preset
// matching the active cell.
bool SpreadsheetNumberFormatsEqual(const NumberFormat& a, const NumberFormat& b);

// ============================================================================
// MENU CONSTRUCTION
// ============================================================================

// The formatting menu's items for `sheet`'s current selection, with the
// checkmarks and radio state read from the active cell. Rebuild these each time
// the menu opens so the state stays current.
std::vector<MenuItemData> BuildSpreadsheetFormatMenuItems(UltraCanvasSpreadsheet* sheet);

// The menu of a right-click on a cell: cut, copy, paste (values or formats
// only), clear contents, inserting and deleting rows and columns, the format
// entries above, and Spelling (BuildSpellingMenuItems).
std::vector<MenuItemData> BuildSpreadsheetCellMenuItems(UltraCanvasSpreadsheet* sheet);

// The menu of a right-click on a column header (`columns`) or a row header,
// for the columns or rows selected: Format, width or height, insert, delete,
// clear contents, hide, show, the clipboard.
std::vector<MenuItemData> BuildSpreadsheetHeaderMenuItems(UltraCanvasSpreadsheet* sheet, bool columns);

// The formula bar's function menu: a submenu per function category and one
// with every function A to Z. Each entry shows the function's name and
// description and calls sheet->InsertFunction(name).
std::vector<MenuItemData> BuildSpreadsheetFunctionMenuItems(UltraCanvasSpreadsheet* sheet);

// The sheet tab strip's menu for sheet `sheetIndex`: Insert sheet before /
// after, Duplicate sheet, Rename sheet..., Move left / right / to start / to
// end (each disabled where the sheet already is) and Delete sheet (disabled
// for the only sheet). With -1 - a right-click beside the tabs - only
// "Insert sheet", which appends one.
std::vector<MenuItemData> BuildSpreadsheetSheetTabMenuItems(UltraCanvasSpreadsheet* sheet, int sheetIndex);

// Replace `menu`'s contents with the items above.
void PopulateSpreadsheetFormatMenu(UltraCanvasMenu& menu, UltraCanvasSpreadsheet* sheet);

// A ready-to-open popup menu wired to `sheet`. The caller keeps the returned
// shared_ptr alive for as long as the menu may be shown.
std::shared_ptr<UltraCanvasMenu> CreateSpreadsheetFormatMenu(const std::string& identifier,
                                                             UltraCanvasSpreadsheet* sheet);

} // namespace UltraCanvas

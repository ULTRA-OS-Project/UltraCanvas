# UltraCanvasSpreadsheet Documentation

<!-- doc-check: int MyTextMetrics(const std::string& text, const CellFont& font); -->

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructors and Factory](#constructors-and-factory)
  - [Cell Access (workbook-level convenience)](#cell-access-workbook-level-convenience)
  - [Sheet Management](#sheet-management)
  - [Selection and Navigation](#selection-and-navigation)
  - [Formatting (applies to current selection)](#formatting-applies-to-current-selection)
  - [Rows, Columns, Merge, and Freeze](#rows-columns-merge-and-freeze)
  - [Clipboard, Undo/Redo, Formula Engine](#clipboard-undoredo-formula-engine)
  - [Sorting](#sorting)
  - [Auto-Fill](#auto-fill)
  - [File Operations](#file-operations)
  - [View Settings](#view-settings)
  - [Callbacks](#callbacks)
  - [SpreadsheetCell](#spreadsheetcell)
  - [NumberFormat factories (`UltraCanvasSpreadsheetTypes.h`)](#numberformat-factories-ultracanvasspreadsheettypesh)
  - [Addresses and Ranges](#addresses-and-ranges)
- [Examples](#examples)
  - [1. Create a Spreadsheet Element](#1-create-a-spreadsheet-element)
  - [2. Seed Sample Data with Formatting](#2-seed-sample-data-with-formatting)
  - [3. Formulas and Recalculation](#3-formulas-and-recalculation)
  - [4. Open a Spreadsheet File (.ods / .csv)](#4-open-a-spreadsheet-file-ods--csv)
  - [5. Import CSV with Explicit Options](#5-import-csv-with-explicit-options)
  - [6. Save: ODS Directly, CSV via Export Dialog](#6-save-ods-directly-csv-via-export-dialog)
  - [7. Working with Multiple Sheets](#7-working-with-multiple-sheets)
  - [8. Reading Cell Values Back](#8-reading-cell-values-back)
- [Named ranges](#named-ranges)
- [Formula language and functions](#formula-language-and-functions)
  - [What counts as what](#what-counts-as-what)
  - [Cells found by calculation](#cells-found-by-calculation)
- [Arrays and spills](#arrays-and-spills)
- [Functions not yet supported](#functions-not-yet-supported)
- [Column widths](#column-widths)
- [Text over the edge of its cell](#text-over-the-edge-of-its-cell)
- [Number formats](#number-formats)
- [Following the theme](#following-the-theme)
- [Row and column headers](#row-and-column-headers)
- [Spell checking](#spell-checking)
- [Cell formatting menu](#cell-formatting-menu)
- [Function menu](#function-menu)
- [Sorting from the context menu](#sorting-from-the-context-menu)
- [Fill handle](#fill-handle)
- [Typing a formula](#typing-a-formula)
- [Pointing at cells in a formula](#pointing-at-cells-in-a-formula)
- [Sheet tab menu](#sheet-tab-menu)
- [Sorting a selection from the header](#sorting-a-selection-from-the-header)
- [Data validation](#data-validation)
- [Conditional formats](#conditional-formats)
- [Comments and links](#comments-and-links)
- [Best Practices](#best-practices)
- [Printing and PDF](#printing-and-pdf)
- [Charts](#charts)
  - [Every chart type](#every-chart-type)
- [Pictures](#pictures)
- [Pivot tables](#pivot-tables)
- [Copy and paste with documents and slides](#copy-and-paste-with-documents-and-slides)
- [Accessibility](#accessibility)
- [See Also](#see-also)

## Overview

**UltraCanvasSpreadsheet** is a full-featured, editable spreadsheet grid component. It supports multiple worksheets, sparse cell storage, an OpenFormula-compatible formula engine, rich per-cell formatting (fonts, fills, borders, number formats), merged cells, freeze panes, sorting/filtering, find/replace, undo/redo, and file import/export for OpenDocument (`.ods`), Excel (`.xlsx`) and CSV/TSV, plus import of legacy Excel 97-2003 and 5.0/95 workbooks (`.xls`, see [`UltraCanvasSpreadsheetXls`](UltraCanvasSpreadsheetXls.md)). Each cell is strongly typed (text, number, boolean, date/time, currency, percentage, error, or formula) and rendered with a built-in formula bar, sheet tabs, scrollbars, and row/column headers.

**Version:** 1.23.0
**Last Modified:** 2026-12-23
**Header:** `include/UltraCanvasSpreadsheet.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasContainer`

## Features

- **Editable Grid**: Click-to-edit cells with an in-cell editor and a formula bar
- **Multiple Worksheets**: Add, insert, remove, rename, move, and copy sheets with tabs; the tab strip's "+" button adds a sheet, its ◀ ▶ buttons scroll through tabs that do not fit, and a right-click on a tab opens a menu to insert, duplicate, rename, move and delete sheets (see [Sheet tab menu](#sheet-tab-menu))
- **Pointing in Formulas**: While a formula is typed, clicking a cell types its address at the caret and dragging types a range — `=SUM(` then a drag over `C2:C8` (see [Pointing at cells in a formula](#pointing-at-cells-in-a-formula))
- **Typed Cells**: Text, Number, Boolean, Date/Time, Currency, Percentage, Error, and Formula values
- **Formula Engine**: OpenFormula-compatible parser/evaluator (`=SUM(C2:C8)`, `=SUM(D2:D8)/SUM(C2:C8)`, etc.) with automatic recalculation and circular-reference detection, and some 150 Excel-compatible functions — `VLOOKUP`, `INDEX` and `MATCH`, `SUMIF` and `SUMIFS`, `COUNTIF` and `COUNTIFS`, `SUMPRODUCT`, text, date, statistical and financial functions (see [Formula language and functions](#formula-language-and-functions))
- **Cell Formatting**: Fonts (bold/italic/underline), fills, borders, alignment, and number formats (currency, percentage, scientific, date/time)
- **Layout Control**: Per-column widths, per-row heights, hidden rows/columns, merged cells, and freeze panes
- **Column Widths From the Document**: Widths and row heights stored in an imported `.ods` / `.xlsx` are applied to the grid; any column the file does not size is auto-fitted to its content, measured with the font actually in use (see [Column widths](#column-widths))
- **Function Menu**: an **fx** button at the end of the formula bar lists every formula function by category and A to Z, and inserts the one picked (see [Function menu](#function-menu))
- **Cell Formatting Menu**: Alignment, number-format presets with live samples, font style and size, text/background colour, sorting, and column/row sizing — on a right-click in the grid, or from your own toolbar button (see [Cell formatting menu](#cell-formatting-menu))
- **Help With a Formula**: function names are suggested while one is typed, the arguments still missing stand greyed behind the caret, a box explains the one being typed, brackets are closed, and `=SUM(` proposes the numbers above or left of the cell (see [Typing a formula](#typing-a-formula))
- **Rows and Columns**: Insert, delete, hide, show and size them from a header's own menu, for as many as are selected (see [Row and column headers](#row-and-column-headers))
- **Number Formats by Code**: `0.0 "kg"`, `[Red]`, up to four parts, typed in a dialog with a live sample; *Highlight negative numbers* (see [Number formats](#number-formats))
- **Text Over the Edge**: a text wider than its cell runs over the empty cells beside it, on screen and on paper (see [Text over the edge of its cell](#text-over-the-edge-of-its-cell))
- **Spell Checking**: misspelled words underlined, corrections on a right-click or F7 and as you type, the dictionaries and the detection of the language UltraTexter uses (see [Spell checking](#spell-checking))
- **Data Tools**: Sorting, auto-filter, find/replace, named ranges, and data validation
- **Fill Handle**: Drag the small square at the selection's bottom-right corner down, up, right or left to fill: number series continue, "Item 1" counts on, formulas shift their references; Ctrl-drag copies instead, a double-click fills down beside the neighbouring data, Ctrl+D / Ctrl+R fill down / right (see [Fill handle](#fill-handle))
- **Header Sort Buttons**: Select a block of rows and each of its column headers shows an up/down button; clicking one sorts only that block by that column, with the block's other columns moving along (see [Sorting a selection from the header](#sorting-a-selection-from-the-header))
- **Clipboard & Undo**: Cut/Copy/Paste (including Paste Special) and multi-level Undo/Redo
- **Charts**: every chart of the framework a block of cells can feed - columns, bars, lines, areas, pies, scatter, bubbles, waterfall, Sankey, Gantt, heatmap, ternary and forty more - picked in a chart gallery and made from the selection, anchored to cells, their series read from the cells whenever they change; moved and resized with handles, kept in `.xlsx` and `.ods`, printed (see [Charts](#charts))
- **Pictures**: PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, EMF and WMF pictures anchored to cells, above them and under the charts; inserted at the active cell at their own size, moved and resized with handles (a corner keeps the proportions), deleted, copied and pasted, with their alt text; kept in `.xlsx` and `.ods`, printed (see [Pictures](#pictures))
- **Pivot tables**: a block of cells summarised by its fields - rows, columns, filters and values with sums, counts, averages, min, max, products, standard deviations and variances, shares of the totals, subtotals and grand totals, the items' order and filters, dates grouped by year, quarter or month and numbers by a step; read-only cells refreshed when the source changes, drilled into with a double-click, built in a field list, kept in `.xlsx` and `.ods` (see [Pivot tables](#pivot-tables))
- **File I/O**: Load/Save OpenDocument (`.ods`), Excel (`.xlsx`) and CSV/TSV, with auto-detection or explicit import/export options; load legacy Excel (`.xls`) — read only, save it as `.xlsx` or `.ods`
- **Bundled Demo File + Open Flow**: On entry the demo opens the bundled `media/docs/spreadsheet.ods` document (a monthly sales / chargeback report with live `SUM` totals), falling back to a formatted sample sheet if the file is missing, and provides "Open Spreadsheet File…", "Import CSV…", and "Save…" buttons driven by `UltraCanvasFileLoader`

## Header Include

```cpp
#include "UltraCanvasSpreadsheet.h"
```

## Class Reference

### Constructors and Factory

```cpp
class UltraCanvasSpreadsheet : public UltraCanvasContainer {
public:
    UltraCanvasSpreadsheet();
    UltraCanvasSpreadsheet(const std::string& id, float x, float y, float width, float height);
};
```

```cpp
// Preferred: UI elements are created as shared_ptr.
inline std::shared_ptr<UltraCanvasSpreadsheet> CreateSpreadsheetElement(
    const std::string& id, float x, float y, float width, float height);

inline std::shared_ptr<UltraCanvasSpreadsheet> CreateSpreadsheetElement(
    const std::string& id, float width, float height);   // auto-position (x = y = -1)
```

### Cell Access (workbook-level convenience)

These operate on the active sheet.

```cpp
SpreadsheetCell* GetCell(int row, int col);
SpreadsheetCell* GetCell(const CellAddress& addr);
const SpreadsheetCell* GetCellIfExists(int row, int col) const;

void SetCellValue(int row, int col, const std::string& text);
void SetCellValue(int row, int col, double number);
void SetCellValue(int row, int col, bool boolean);
void SetCellFormula(int row, int col, const std::string& formula);

std::string GetCellText(int row, int col) const;
double      GetCellNumber(int row, int col) const;
std::string GetCellDisplayValue(int row, int col) const;
std::string GetCellFormula(int row, int col) const;

void ClearCell(int row, int col);
void ClearRange(const CellRange& range);
```

### Sheet Management

```cpp
int   GetSheetCount() const;
SpreadsheetSheet* GetActiveSheet();
int   GetActiveSheetIndex() const;
void  SetActiveSheet(int index);
void  SetActiveSheetByName(const std::string& name);
SpreadsheetSheet* GetSheet(int index);
SpreadsheetSheet* GetSheetByName(const std::string& name);
SpreadsheetSheet* AddSheet(const std::string& name = "");
SpreadsheetSheet* InsertSheet(int index, const std::string& name = "");
void  RemoveSheet(int index);
// Renames, and rewrites the formulas on every sheet that name the old one.
// False (nothing changes) for a name ValidateSheetName rejects.
bool  RenameSheet(int index, const std::string& newName);
std::string ValidateSheetName(int index, const std::string& name) const;   // "" = fine
void  MoveSheet(int fromIndex, int toIndex);
SpreadsheetSheet* CopySheet(int index, const std::string& newName = "");
std::vector<std::string> GetSheetNames() const;

// The sheet tab menu (see "Sheet tab menu")
void  ShowSheetTabMenuAt(int sheetIndex, int windowX, int windowY);
bool  IsSheetTabMenuEnabled() const;
void  SetSheetTabMenuEnabled(bool enabled);
void  PromptRenameSheet(int index);    // name dialog, re-asks on a bad name
void  RequestRemoveSheet(int index);   // asks first when the sheet has cells

// Sheet level (UltraCanvasSpreadsheetSheet.h)
std::string CheckSheetName(const std::string& name);   // why not, or ""
std::string RenameSheetInFormula(const std::string& formula,
                                 const std::string& oldName, const std::string& newName);
std::string RemoveSheetFromFormula(const std::string& formula,
                                   const std::string& sheetName);   // its references -> #REF!
```

### Selection and Navigation

```cpp
CellAddress GetActiveCell() const;
void  SetActiveCell(int row, int col);
CellRange GetSelection() const;
void  Select(const CellRange& range);
void  SelectCell(int row, int col);
void  SelectRow(int row);
void  SelectColumn(int col);
void  SelectAll();
bool  IsCellSelected(int row, int col) const;

void  MoveActiveCell(int rowDelta, int colDelta);     // selects the cell it lands on (the arrows, Enter, Tab)
void  ExtendSelectionBy(int rowDelta, int colDelta);  // Shift+arrow: the far corner moves, the active cell stays
void  ScrollToCell(int row, int col);
void  EnsureCellVisible(int row, int col);
```

### Formatting (applies to current selection)

```cpp
void SetSelectionBold(bool bold);
void SetSelectionItalic(bool italic);
void SetSelectionUnderline(UnderlineStyle style = UnderlineStyle::Single);
void SetSelectionFontFamily(const std::string& family);
void SetSelectionFontSize(float size);
void SetSelectionFontColor(const Color& color);
void SetSelectionBackgroundColor(const Color& color);
void SetSelectionBorders(const CellBorders& borders);
void SetSelectionAlignment(HorizontalAlignment h, VerticalAlignment v);
void SetSelectionNumberFormat(const NumberFormat& format);
void SetSelectionWrapText(bool wrap);
void AdjustSelectionDecimalPlaces(int delta);   // +1 / -1: the "increase/decrease decimals" commands
void SetSelectionNegativeRed(bool red);         // negative numbers in red, whatever the format
void ShowNumberFormatDialog();                  // a format typed as its code
int  ConvertSelectionTextToNumbers();           // "-1481.11 €" kept as text becomes the amount

// Read the active cell's formatting back (used to tick the formatting menu)
CellFont             GetActiveCellFont() const;
Color                GetActiveCellBackgroundColor() const;
HorizontalAlignment  GetActiveCellHAlign() const;
VerticalAlignment    GetActiveCellVAlign() const;
NumberFormat         GetActiveCellNumberFormat() const;
bool                 GetActiveCellWrapText() const;
bool                 GetActiveCellNegativeRed() const;
```

A cell's text is drawn centred in its row, on the middle of its capitals,
whatever the font. `VerticalAlignment::Top` draws it at the top of the row
instead. `Bottom` is every cell's default (as in .xlsx and .ods, which store
no alignment for it), so a cell set to it cannot be told from an untouched
one and is drawn centred like `Middle`.

### Rows, Columns, Merge, and Freeze

```cpp
int  GetColumnWidth(int col) const;
void SetColumnWidth(int col, int width);
void AutoFitColumnWidth(int col);          // fit one column to its content
void AutoFitSelectedColumns();
void AutoFitUnsizedColumns();              // fit every column no document/user sized
void RequestAutoFitForUnsizedColumns();    // ...on the next render, when text can be measured
void SetColumnHidden(int col, bool hidden);
int  GetRowHeight(int row) const;
void SetRowHeight(int row, int height);
void SetRowHidden(int row, bool hidden);
void InsertRowsAt(int row, int count = 1);
void DeleteRowsAt(int row, int count = 1);
void InsertColumnsAt(int col, int count = 1);
void DeleteColumnsAt(int col, int count = 1);

// The same for the rows and columns of the selection (the header menu)
void InsertSelectedRows(bool after = false);     // as many as are selected, above or below them
void InsertSelectedColumns(bool after = false);  // ... left or right of them
void DeleteSelectedRows();
void DeleteSelectedColumns();
void SetSelectedRowsHidden(bool hidden);         // false: the hidden ones beside them too
void SetSelectedColumnsHidden(bool hidden);
void PromptRowHeight();                          // asks for the size in pixels
void PromptColumnWidth();

bool MergeSelection();
void UnmergeSelection();
void MergeCells(const CellRange& range);
bool IsCellMerged(int row, int col) const;

void FreezeRows(int count);
void FreezeColumns(int count);
void FreezePanes(int rows, int cols);
void UnfreezePanes();
```

Inserting or deleting rows or columns moves the references in formulas with
the cells, on every sheet, as a spreadsheet does. Say two rows are inserted
above row 2:

- `=A2+$B$5` becomes `=A4+$B$7`. `$`-anchored references move too: the `$`
  stops a reference moving when it is copied, not when the sheet changes.
- `=SUM(A1:A5)` becomes `=SUM(A1:A7)`: a range across the insertion grows.
- `=Data.A3` on another sheet moves when the rows were inserted on Data.

Deleting rows moves the references below them up and shrinks the ranges
across them. A reference wholly inside the deleted rows becomes `#REF!`, so
`=A2*2` becomes `=#REF!*2`. Text in quotes, and everything else in the
formula, is kept as it was written. Workbook names covering the sheet move
with it (see [Named ranges](#named-ranges)). Each insert or delete is one undo step: undo puts back the
cells, row and column sizes, merges and the formulas on every sheet as they
were, deleted cells included, and redo does it again. For a formula
string of your own, the same rewrite is
`MoveFormulaReferencesForRowsColumns(formula, sheetName, onThatSheet, columns, at, count)`
(`UltraCanvasSpreadsheetSheet.h`).

### Clipboard, Undo/Redo, Formula Engine

Copy and Cut keep the cells whole for a paste in the same program and put
them on the system clipboard as other programs read them: the shown values
as tab-separated text, beside an HTML table. Paste takes the grid's own copy
while the system clipboard still holds it - a copied formula's references
move with it (`=B2*2` copied from B3 to B8 is `=B7*2`), a cut one's stay -
and otherwise another program's HTML table (spanned cells kept apart) or
tab-, comma- or semicolon-separated text, each value read as if typed.
Every paste is one undo step.

A cut cell stays in its place until it is pasted, its text pale - most of the
way to the cell's own background, so on a dark fill it is dim, not bright - and
the dashed outline around the block. Escape ends the cut and the text is as
before.

**Delete**, the number pad's Del and **Backspace** empty the selected cells in
one undo step (`ClearSelectionContents`); their formats stay.

```cpp
void Cut();
void Copy();
void Paste();
void PasteSpecial(const PasteOptions& options);
void ClearSelectionContents();                           // the Delete key
std::string RangeAsText(const CellRange& range) const;   // what Copy puts on the clipboard
std::string RangeAsHtml(const CellRange& range) const;
bool PasteHtml(const std::string& html);                 // another program's cells, at the active cell
bool PasteText(const std::string& text);

void Undo();
void Redo();
bool CanUndo() const;
bool CanRedo() const;

SpreadsheetFormulaEngine* GetFormulaEngine();
void Recalculate();
void RecalculateAll();
bool IsAutoCalculateEnabled() const;
void SetAutoCalculate(bool enabled);
```

### Sorting

```cpp
void SortSelection(const std::vector<SortCriteria>& criteria);
void SortSelectionAscending();                 // by the selection's first column
void SortSelectionDescending();
void SortSelectionByColumn(int column, SortOrder order);   // by any column of the selection

// Header sort buttons (on by default)
bool IsHeaderSortEnabled() const;
void SetHeaderSortEnabled(bool enabled);
int  GetHeaderSortColumn() const;      // -1 unless the current selection was header-sorted
bool GetHeaderSortAscending() const;
bool IsSortFormulaWarningEnabled() const;   // OK/Cancel warning before sorting formulas that read other rows
void SetSortFormulaWarningEnabled(bool enabled);
```

### Auto-Fill

```cpp
// Fill the selection's extension, as the fill handle does. False when the
// destination does not grow the selection along one axis, or hits merged cells.
// AutoFillMode::Copy repeats the selection as it is, as a Ctrl-drag does.
bool AutoFillSelection(const CellRange& destination,
                       AutoFillMode mode = AutoFillMode::Series);
bool AutoFillSelectionToDataEnd();   // double-click on the fill handle
bool FillSelectionDown();            // Ctrl+D
bool FillSelectionRight();           // Ctrl+R

// Sheet level (UltraCanvasSpreadsheetSheet.h)
void SpreadsheetSheet::AutoFill(const CellRange& source, const CellRange& destination,
                                AutoFillMode mode = AutoFillMode::Series);
int  SpreadsheetSheet::GetAutoFillDownEnd(const CellRange& source) const;   // -1 = none
std::string ShiftFormulaReferences(const std::string& formula, int rowDelta, int colDelta);
```

### File Operations

```cpp
// Format chosen automatically from the file extension. `password` opens a
// password-protected .xlsx (see UltraCanvasOfficeEncryption.md) or .ods
// (UltraCanvasOdfEncryption.md); other formats ignore it. The templates read
// as their workbooks: .ots as an .ods, .xltx and .xltm as an .xlsx.
bool LoadFromFile(const std::string& filePath, const std::string& password = std::string());
// With a password: a password-protected .xlsx or .xltx; any other format with
// one is refused. An .ots or .xltx is written as a template - the same
// package under the template's media type; an .xltm is refused.
bool SaveToFile(const std::string& filePath, const std::string& password = std::string());
// True for "ots", "xltx", "xltm" (an extension or a path), a free function.
bool IsSpreadsheetTemplateExtension(const std::string& extensionOrPath);

// `password` opens a password-protected .ods (LibreOffice's "Save with
// password", ODF 1.2 and 1.4 - see UltraCanvasOdfEncryption.md).
bool LoadODS(const std::string& filePath, const std::string& password = std::string());
bool SaveODS(const std::string& filePath);
bool LoadXLSX(const std::string& filePath, const std::string& password = std::string());
bool SaveXLSX(const std::string& filePath, const std::string& password = std::string());
// Legacy Excel (.xls): BIFF8 / BIFF5, and an .xlsx (password-protected or
// not), HTML table, Excel 2003 XML file or delimited text saved under the
// name. Read only.
bool LoadXLS(const std::string& filePath, const std::string& password = std::string());

// CSV/TSV: single-argument form auto-detects encoding/separators.
bool LoadCSV(const std::string& filePath, int sheetIndex = 0);
bool LoadCSVWithOptions(const std::string& filePath, const CSVImportOptions& options,
                        int sheetIndex = 0);
bool SaveCSV(const std::string& filePath, int sheetIndex = -1);   // sheetIndex < 0 = active sheet
bool SaveCSVWithOptions(const std::string& filePath, const CSVExportOptions& options,
                        int sheetIndex = -1);
std::string ExportCSVToString(const CSVExportOptions& options, int sheetIndex = -1) const;

// After any Load*/Save* that returns false, this holds a human-readable reason.
const std::string& GetLastError() const;
```

The CSV writer's quoting is public in `UltraCanvasCSVImport.h`, for a writer
that streams rows it never holds at once (UltraDBAdmin's table export), so it
quotes exactly as the spreadsheet does:

```cpp
// One record: fields quoted as the options say (all, or those holding the
// separator, the quote or a line break; a quote inside doubled), then the
// options' line ending. UTF-8; CSVEncodeFromUtf8 turns it into the charset.
std::string CSVFormatRecord(const std::vector<std::string>& fields, const CSVExportOptions& opt);
```

#### What a workbook file keeps

Besides the cells, their styles, column widths, row heights and merges,
`.xlsx` and `.ods` both read and write what a sheet holds around them, so a
workbook opened and saved again comes back as it was:

| | `.xlsx` | `.ods` |
|---|---|---|
| Frozen rows and columns | the frozen `pane` of `sheetViews` | the split (mode 2) in `settings.xml` |
| Hidden rows and columns | `hidden="1"` | `table:visibility="collapse"`, `"filter"` for the rows a filter hides |
| Named ranges, the workbook's and a sheet's | `definedNames` (a sheet's with `localSheetId`) | `table:named-expressions` of the document and of the table |
| Auto-filter, and columns filtered to values | `autoFilter`, `_xlnm._FilterDatabase` | `table:database-range` with filter buttons |
| Print area | `_xlnm.Print_Area` | `table:print-ranges` |
| Rows / columns repeated on every page | `_xlnm.Print_Titles` | header rows / columns |
| Page setup, header and footer, page breaks | `printOptions`, `pageMargins`, `pageSetup`, `headerFooter`, `rowBreaks` / `colBreaks` | the page layout and master page in `styles.xml`, `fo:break-before` |
| Conditional formats | `conditionalFormatting`, their styles as `dxfs` in `styles.xml` | `calcext:conditional-formats`, their styles as common styles in `styles.xml` |
| Validation rules | `dataValidations` | `table:content-validations`, named by the cells |
| Comments | the comments part, and the legacy VML drawing Excel shows them with | `office:annotation` in the cell |
| Links | `hyperlinks` (an address through the sheet's relationships, a place as `location`) | a `text:a` in the cell's text |
| Pictures, and their alt text | an `xdr:pic` in the sheet's drawing (the one its charts are in), the picture in `xl/media` | a `draw:frame` holding a `draw:image` of `Pictures/` |

Values are read as the file means them: an `.xlsx` that shares one formula
between cells (`t="shared"`) gives each cell its own, dates of a workbook that
counts from 1904 are moved to this calendar, an error (`#N/A`) is an error, not
a text, and dates and times over 24 hours keep their full value in both
formats. An `.ods` is written with the comparison settings the results here
are based on (texts without regard to case, wildcards in criteria), so
LibreOffice calculates the same ones.

Header and footer texts are kept in Excel's codes (`&P` page, `&N` pages,
`&A` sheet, `&F` file, `&D` date, `&T` time, `&&` an ampersand), which an
`.ods` holds as text fields. A workbook name whose range names no sheet
(it covers the sheet of the formula using it) has no such form in Excel: an
`.xlsx` gives it the first sheet.

```cpp
auto grid = std::make_shared<UltraCanvasSpreadsheet>("Report", 0, 0, 900, 600);
SpreadsheetSheet* report = grid->GetActiveSheet();
report->FreezeRows(1);
report->SetColumnHidden(4, true);                        // column E
report->SetAutoFilter(CellRange(0, 0, 99, 5));           // A1:F100
grid->AddNamedRange("Amounts", CellRange(1, 2, 99, 2), report->GetName());   // scoped to the sheet

PrintSettings& print = report->GetPrintSettings();
print.orientation = PageOrientation::Landscape;
print.paperSize = PaperSize::A4;
print.repeatRowsFirst = 0;                               // row 1 on every page
print.repeatRowsLast = 0;
print.footerCenter = "Page &P of &N";
report->SetPrintArea(CellRange(0, 0, 99, 5));
grid->SaveToFile("report.xlsx");                         // or "report.ods": the same survives
```

### View Settings

```cpp
void SetShowGridlines(bool show);
void SetShowRowHeaders(bool show);
void SetShowColumnHeaders(bool show);
void SetShowFormulaBar(bool show);
void SetShowSheetTabs(bool show);
int  GetZoomLevel() const;
void SetZoomLevel(int percent);
```

### Callbacks

```cpp
std::function<void(int, int)> onCellClick;        // (row, col)
std::function<void(int, int)> onCellDoubleClick;  // (row, col)
std::function<void(int, int)> onCellChange;       // (row, col)
std::function<void()>         onSelectionChange;
std::function<void(int)>      onSheetChange;       // active sheet index
std::function<void(const std::string&)> onFormulaError;
std::function<void()>         onStructureChange;
std::function<void(const std::string&)> onStatusChange;
std::function<void(const CellRange&, int, SortOrder)> onSelectionSorted;  // header sort: (range, column, order)
std::function<void(int, int, int)> onSheetTabContextMenu;  // (sheet index or -1, windowX, windowY)
```

### SpreadsheetCell

`GetCell(row, col)` returns a `SpreadsheetCell*` exposing typed setters, formatting, and getters.

```cpp
class SpreadsheetCell {
public:
    // Typed value setters
    void SetText(const std::string& text);
    void SetNumber(double value);
    void SetBoolean(bool value);
    void SetFormula(const std::string& formula);
    void SetDate(int year, int month, int day);
    void SetTime(int hour, int minute, int second);
    void SetCurrency(double amount, const std::string& currencyCode = "USD");
    void SetPercentage(double value);                 // 0.5 = 50%
    // Auto-detects the type; decimalComma: "1.234,50" is what a person types
    void SetValueFromString(const std::string& input, bool decimalComma = LocaleUsesDecimalComma());

    // Formatting
    void SetBold(bool bold = true);
    void SetItalic(bool italic = true);
    void SetUnderline(UnderlineStyle style = UnderlineStyle::Single);
    void SetFontFamily(const std::string& family);
    void SetFontSize(float size);
    void SetFontColor(const Color& color);
    void SetBackgroundColor(const Color& color);
    void SetNumberFormat(const NumberFormat& format);
    void SetAlignment(HorizontalAlignment h, VerticalAlignment v);
    void SetTextWrap(bool wrap = true);

    // Getters
    CellValueType GetValueType() const;
    std::string GetText() const;
    double      GetNumber() const;
    std::string GetDisplayValue() const;
    const std::string& GetFormulaText() const;
    bool IsEmpty() const;
    bool HasFormula() const;
};
```

### NumberFormat factories (`UltraCanvasSpreadsheetTypes.h`)

```cpp
struct NumberFormat {
    static NumberFormat General();
    static NumberFormat Number(int decimals = 2, bool thousands = false);
    static NumberFormat Currency(const std::string& symbol = "$", int decimals = 2,
                                 bool symbolAfter = false);   // symbolAfter => "1,234.00 €"
    static NumberFormat Percentage(int decimals = 0);
    static NumberFormat Date(const std::string& format = "YYYY-MM-DD");
    static NumberFormat Time(const std::string& format = "HH:MM:SS");
    static NumberFormat Scientific(int decimals = 2);
    static NumberFormat Text();

    bool negativeRed = false;       // negative values in red, in every category
    std::string formatCode;         // the format as its code ...
    bool useFormatCode = false;     // ... which then writes the value
};
```

A code is described under [Number formats](#number-formats).

### Addresses and Ranges

```cpp
struct CellAddress {
    int row = 0;   // 0-based
    int col = 0;   // 0-based
    CellAddress(int r, int c);
    std::string ToString() const;                    // e.g. "B2"
    static std::string ColumnToLetter(int col);      // 0 -> "A"
    static int LetterToColumn(const std::string& s); // "A" -> 0
    static CellAddress FromString(const std::string& str);
};

struct CellRange {
    CellAddress start, end;
    CellRange(int startRow, int startCol, int endRow, int endCol);
    std::string ToString() const;                    // e.g. "A1:B2"
    static CellRange FromString(const std::string& str);
};
```

## Examples

### 1. Create a Spreadsheet Element

Create the grid with the factory and add it to a container. Cell coordinates are 0-based `(row, col)`.

```cpp
const int kWidth = 1020, kHeight = 720;

auto root = std::make_shared<UltraCanvasContainer>("SpreadsheetExamples", 0, 0, kWidth, kHeight);

auto sheet = CreateSpreadsheetElement("ssDemoGrid", 20, 92, kWidth - 40, kHeight - 104);
root->AddChild(sheet);
```

### 2. Seed Sample Data with Formatting

Set column widths, a taller header row, bold headers, then fill numeric rows with currency and percentage number formats. `GetCell(row, col)` returns the cell for per-cell styling.

```cpp
void SeedSampleData(UltraCanvasSpreadsheet* sheet) {
    if (!sheet) return;

    // Currency formatted as "28,869.80 €"; percentage with 2 decimals.
    const NumberFormat euro = NumberFormat::Currency("€", 2, /*symbolAfter*/true);
    const NumberFormat pct  = NumberFormat::Percentage(2);

    // Column widths and a taller header row.
    const int widths[] = { 120, 90, 130, 110, 90 };
    for (int c = 0; c < 5; ++c) sheet->SetColumnWidth(c, widths[c]);
    sheet->SetRowHeight(0, 28);

    // Bold header row.
    const char* headers[] = { "Month", "Refunds", "Sales", "Chargebacks", "CBK %" };
    for (int c = 0; c < 5; ++c) {
        sheet->SetCellValue(0, c, std::string(headers[c]));
        sheet->GetCell(0, c)->SetBold(true);
    }

    struct Row { const char* month; int refunds; double sales; double chargebacks; double cbkPct; };
    const Row rows[] = {
        { "06.2016", 22, 28869.80, 278.80, 0.0097 },
        { "07.2016", 21, 32788.00, 327.00, 0.0100 },
        { "08.2016", 42, 30913.90, 444.80, 0.0144 },
    };

    int r = 1;
    for (const auto& row : rows) {
        sheet->SetCellValue(r, 0, std::string(row.month));
        sheet->GetCell(r, 1)->SetNumber(row.refunds);
        sheet->GetCell(r, 2)->SetNumber(row.sales);
        sheet->GetCell(r, 2)->SetNumberFormat(euro);
        sheet->GetCell(r, 3)->SetNumber(row.chargebacks);
        sheet->GetCell(r, 3)->SetNumberFormat(euro);
        sheet->GetCell(r, 4)->SetNumber(row.cbkPct);
        sheet->GetCell(r, 4)->SetNumberFormat(pct);
        ++r;
    }
}

SeedSampleData(sheet.get());
```

### 3. Formulas and Recalculation

Set formula cells with `SetCellFormula`, then call `Recalculate()` so the engine evaluates dependencies. Formulas use A1 notation and are 1-based in text (`B2:B8` is rows 1..7).

`Recalculate()` calculates every formula whose result may have changed since
the last call: formulas set or changed, formulas reading a cell that changed,
directly or through other formulas, on any sheet, the formulas that name a
range, and the volatile ones (`NOW`, `TODAY`, `RAND`, `RANDBETWEEN`). It
finds the changes itself, however a cell was changed: through the grid
(typing, paste, fill, clear, sort, undo) or by writing into a sheet directly
(`GetActiveSheet()->SetCellValue(...)`). A change that has not been
recalculated yet is calculated before the grid draws. Inserting or deleting
rows or columns recalculates everything; so does `RecalculateAll()`.

```cpp
const int totalRow = 9;
sheet->SetCellValue(totalRow, 0, std::string("07 to 12/2016"));
sheet->GetCell(totalRow, 0)->SetBold(true);

sheet->SetCellFormula(totalRow, 1, "=SUM(B2:B8)");
sheet->SetCellFormula(totalRow, 2, "=SUM(C2:C8)");
sheet->GetCell(totalRow, 2)->SetNumberFormat(NumberFormat::Currency("€", 2, true));
sheet->SetCellFormula(totalRow, 3, "=SUM(D2:D8)");

// Overall CBK %: chargebacks total over sales total.
sheet->SetCellFormula(totalRow, 4, "=SUM(D2:D8)/SUM(C2:C8)");
sheet->GetCell(totalRow, 4)->SetNumberFormat(NumberFormat::Percentage(2));

sheet->Recalculate();
```

### 4. Open a Spreadsheet File (.ods / .csv)

Wire an "Open" button to a file dialog and load via `LoadFromFile` (format auto-detected from the extension). On failure, report `GetLastError()`. Capture `shared_ptr`s so the grid and label stay valid for the async callback. A password-protected `.xlsx` needs its password: `UltraCanvasFileLoader::RequestDocumentPassword` asks for it (and calls straight back for any other file), then pass it as `LoadFromFile(path, password)` - the demo's Open button does this, see [UltraCanvasOfficeEncryption.md](UltraCanvasOfficeEncryption.md).

```cpp
auto openBtn = std::make_shared<UltraCanvasButton>("ssOpenBtn", 20, 50, 190, 30,
                                                   "Open Spreadsheet File…");
auto status  = std::make_shared<UltraCanvasLabel>("ssStatus", 496, 56, 510, 22);
root->AddChild(openBtn);
root->AddChild(status);

openBtn->onClick = [sheet, status]() {
    FileDialogOptions opts;
    opts.SetTitle("Open Spreadsheet File")
        .AddFilter("Spreadsheet files", std::vector<std::string>{ "ods", "csv", "tsv" })
        .AddFilter("OpenDocument Spreadsheet", "ods")
        .AddFilter("CSV / TSV", std::vector<std::string>{ "csv", "tsv" })
        .AddFilter("All files", "*");

    UltraCanvasFileLoader::OpenFileDialog(opts,
        [sheet, status](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK || path.empty()) {
                status->SetText("Open cancelled.");
                status->RequestRedraw();
                return;
            }
            if (sheet->LoadFromFile(path)) {
                status->SetText("Loaded: " + path);
            } else {
                status->SetText("Could not open file: " + sheet->GetLastError());
            }
            sheet->RequestRedraw();
            status->RequestRedraw();
        });
};
```

### 5. Import CSV with Explicit Options

For full control over charset, separators, start row, and number recognition, pick a file, surface any open error, then run the import options dialog and call `LoadCSVWithOptions`.

```cpp
importBtn->onClick = [sheet, status]() {
    FileDialogOptions opts;
    opts.SetTitle("Select CSV / TSV File")
        .AddFilter("CSV / TSV", std::vector<std::string>{ "csv", "tsv", "txt" })
        .AddFilter("All files", "*");

    UltraCanvasFileLoader::OpenFileDialog(opts,
        [sheet, status](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK || path.empty()) {
                status->SetText("Import cancelled.");
                status->RequestRedraw();
                return;
            }
            std::string openError = CSVDescribeOpenError(path);
            if (!openError.empty()) {
                status->SetText("Could not open file: " + openError);
                status->RequestRedraw();
                return;
            }
            ShowCSVImportDialog(path,
                [sheet, status, path](const CSVImportOptions& options) {
                    if (sheet->LoadCSVWithOptions(path, options)) {
                        status->SetText("Imported: " + path);
                    } else {
                        status->SetText("Could not import file: " + sheet->GetLastError());
                    }
                    sheet->RequestRedraw();
                    status->RequestRedraw();
                });
        });
};
```

### 6. Save: ODS Directly, CSV via Export Dialog

Choose the format from the chosen file name. `.ods` saves directly with `SaveToFile`; for `.csv` / `.tsv` open the export options dialog and call `SaveCSVWithOptions`.

```cpp
saveBtn->onClick = [sheet, status]() {
    FileDialogOptions opts;
    opts.SetTitle("Save Spreadsheet As")
        .SetDefaultFileName("spreadsheet.ods")
        .AddFilter("OpenDocument Spreadsheet", "ods")
        .AddFilter("CSV (comma separated)", "csv")
        .AddFilter("TSV (tab separated)", "tsv")
        .AddFilter("All files", "*");

    UltraCanvasFileLoader::SaveFileDialog(opts,
        [sheet, status](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK || path.empty()) {
                status->SetText("Save cancelled.");
                status->RequestRedraw();
                return;
            }

            std::string ext;
            size_t dot = path.find_last_of('.');
            size_t sep = path.find_last_of("/\\");
            if (dot != std::string::npos && (sep == std::string::npos || dot > sep)) {
                ext = path.substr(dot);
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            }

            if (ext == ".csv" || ext == ".tsv") {
                CSVExportOptions initial;
                if (ext == ".tsv") initial.fieldSeparator = '\t';
                ShowCSVExportDialog(sheet.get(), initial,
                    [sheet, status, path](const CSVExportOptions& options) {
                        if (sheet->SaveCSVWithOptions(path, options)) {
                            status->SetText("Saved: " + path);
                        } else {
                            status->SetText("Could not save file: " + sheet->GetLastError());
                        }
                        status->RequestRedraw();
                    });
                return;
            }

            std::string savePath = ext.empty() ? path + ".ods" : path;
            if (sheet->SaveToFile(savePath)) {
                status->SetText("Saved: " + savePath);
            } else {
                status->SetText("Could not save file: " + sheet->GetLastError());
            }
            status->RequestRedraw();
        });
};
```

### 7. Working with Multiple Sheets

```cpp
SpreadsheetSheet* summary = sheet->AddSheet("Summary");
SpreadsheetSheet* detail  = sheet->AddSheet("Detail");

// Operate directly on a SpreadsheetSheet.
summary->SetCellValue(0, 0, std::string("Quarterly Summary"));
summary->GetCell(0, 0)->SetBold(true);
summary->SetColumnWidth(0, 200);

sheet->SetActiveSheetByName("Summary");
for (const auto& name : sheet->GetSheetNames()) {
    // ... list tabs ...
}
```

### 8. Reading Cell Values Back

```cpp
double sales      = sheet->GetCellNumber(2, 2);       // raw numeric value
std::string shown = sheet->GetCellDisplayValue(2, 2); // formatted, e.g. "30,913.90 €"
std::string text  = sheet->GetCellText(0, 0);         // "Month"
std::string fx    = sheet->GetCellFormula(9, 2);      // "=SUM(C2:C8)"
```

## Named ranges

A workbook name stands for a range in formulas (`=SUM(Amounts)`). It is
visible from every sheet, or, given a `sheetScope`, only from that sheet:

```cpp
CellRange rates(0, 0, 0, 0);                         // A1
rates.start.sheetName = rates.end.sheetName = "Settings";
grid->AddNamedRange("Rate", rates);                  // every sheet: Settings.A1

grid->AddNamedRange("Total", CellRange(9, 1, 9, 1), "Jan");   // on Jan: Jan.B10
grid->AddNamedRange("Total", CellRange(9, 1, 9, 1), "Feb");   // on Feb: Feb.B10

CellRange r = grid->ResolveNamedRange("Total", "Feb");        // what =Total means on Feb
bool both = grid->HasNamedRange("Total", "Jan") && grid->HasNamedRange("Total", "Feb");
grid->RemoveNamedRange("Total", "Jan");                       // that one only
```

- **One name per scope.** The same name can exist once for the workbook and
  once for each sheet, as Excel files often have ("Total" on each month's
  sheet).
- **Lookup from a formula.** A formula looks for the name scoped to its own
  sheet first, then for the workbook's. It never sees a name scoped to
  another sheet; that gives `#NAME?`, as a name that does not exist does.
- **Case.** Names are matched without regard to case.
- **Which sheet a name covers.** It covers the sheet its range names
  (`range.start.sheetName`). A scoped name whose range names none covers its
  own sheet. A workbook name whose range names none covers the sheet of the
  formula using it.
- **Following the sheet.** Renaming a sheet renames the scope and the covered
  sheet of its names. Inserting or deleting rows or columns moves the names
  covering that sheet.
- **Deleting a sheet.** The names scoped to it go with it. Workbook names
  covering it stay, and a formula using one shows `#REF!` (`#NAME?` is for a
  name that does not exist). Undoing the delete brings both back.

## Formula language and functions

Formulas are written as in Excel and LibreOffice. A reference to another
sheet is `'Sheet Name'.A1` (the OpenDocument form, which the point-and-click
entry writes) or `'Sheet Name'!A1` (Excel's); the quotes can be left out where
the name holds only letters, digits and `_` and is not itself a cell (`Q1`).
A sheet name may hold spaces, dots and quotes (`'It''s'.A1`). `A:A`, `$B:$D`
and `1:3` are whole columns and rows. A reference to a sheet that does not
exist is `#REF!`.

Loading an `.xlsx` drops the `_xlfn.` prefix Excel stores before its newer
functions, and saving one writes it back, so a workbook round-trips through
Excel; loading an `.ods` translates OpenDocument's bracketed form the same way.

A formula that cannot be read as a whole is an error, never a result of the
part that could be: `=A1A2`, `=SUM(A1:A)`, `=1.2.3` and `=2×3` are `#NAME?`.

Error values can be written as literals — `=IF(ISNA(A1),#N/A,A1*2)`,
`=IFERROR(#DIV/0!,0)`.

### What counts as what

The engine follows Excel where programs differ:

- **Numbers in texts.** An operator or a function that expects a number reads
  a text that is one: `="5"+1` is 6, also `"1,234.5"`, `"50%"`, `"$5"`,
  `"2024-01-15"` and `"12:30"`, in the reader's own way of writing them. Any
  other text is `#VALUE!`. An empty cell is 0, `TRUE` is 1.
- **Numbers in ranges.** `SUM`, `AVERAGE`, `MAX`, `STDEV` and their kin add
  only the numbers of a range: texts, even `'5`, and TRUE and FALSE in cells
  are passed over. Given directly they count: `=SUM(1,"2",TRUE)` is 4.
- **Comparing.** Numbers come before texts, texts before FALSE, FALSE before
  TRUE; so `=TRUE=1` is FALSE. Texts are compared without regard to case
  (`EXACT` regards it).
- **Errors** go through every calculation: the first one met is the result.
  `COUNT`, `COUNTA`, `IFERROR` and the `IS...` functions take them as values.
- **Order of operators.** `%`, then a sign, `^`, `*` `/`, `+` `-`, `&`, and the
  comparisons; the same level from left to right. So `=-2^2` is 4 and
  `=2^3^2` is 64, as in Excel and LibreOffice.
- **Rounding.** Sums are exact to the last digit a double holds
  (`FormulaSum`), a difference that is only binary noise is 0
  (`=0.1+0.2-0.3`), numbers equal to 15 digits are equal, and `ROUND` rounds
  the number as it is written: `=ROUND(2.675,2)` is 2.68.
- **A number turned into text** has up to 15 digits and the reader's decimal
  point: `=A1&" pie"` with 12.5 in A1 is `12.5 pie`, on a German desktop
  `12,5 pie`.
- **Dates** are days counted from 30 December 1899, up to 31 December 9999; a
  date before the first is `#NUM!`. Excel's calendar has a 29 February 1900
  that never was, so dates before 1 March 1900 differ from it by a day (as
  LibreOffice's do).

`Tests/Spreadsheet/FormulaReference.tsv` lists 5,800 formulas over every
function with the results they must have. `scripts/make_formula_reference.py`
has LibreOffice calculate them; where Excel's rules differ, the line holds the
result they give, worked out from its documentation, and says why. `SpreadsheetFormulaReferenceTest` compares them
all. A new function comes with its lines there.

**Calculation order.** A formula reading another formula cell gets that cell's
current result with its type — a number stays a number. A cell not yet
calculated in a pass (a total above the rows it adds up, a sheet reading a later
sheet) is calculated first; a circular reference reads the value it has.

**Functions**, by category (`GetFormulaEngine()->GetFunctionLibrary()
.GetFunctionNames()` lists them):

| Category | Functions |
|---|---|
| Lookup | `VLOOKUP`, `HLOOKUP`, `LOOKUP`, `XLOOKUP`, `INDEX`, `MATCH`, `CHOOSE`, `ROWS`, `COLUMNS`, `ROW`, `COLUMN`, `OFFSET`, `INDIRECT` |
| Conditional | `SUMIF`, `SUMIFS`, `COUNTIF`, `COUNTIFS`, `AVERAGEIF`, `AVERAGEIFS`, `MAXIFS`, `MINIFS`, `COUNTBLANK`, `SUMPRODUCT`, `SUBTOTAL` |
| Math | `SUM`, `PRODUCT`, `SUMSQ`, `ABS`, `SQRT`, `POWER`, `EXP`, `LN`, `LOG`, `LOG10`, `MOD`, `QUOTIENT`, `INT`, `ROUND`, `ROUNDUP`, `ROUNDDOWN`, `TRUNC`, `CEILING`, `FLOOR`, `CEILING.MATH`, `FLOOR.MATH`, `MROUND`, `EVEN`, `ODD`, `SIGN`, `FACT`, `COMBIN`, `GCD`, `LCM`, `PI`, `RAND`, `RANDBETWEEN`, `SIN`, `COS`, `TAN`, `ASIN`, `ACOS`, `ATAN`, `ATAN2`, `SINH`, `COSH`, `TANH`, `DEGREES`, `RADIANS` |
| Statistical | `AVERAGE`, `MEDIAN`, `MODE`, `MIN`, `MAX`, `COUNT`, `COUNTA`, `LARGE`, `SMALL`, `RANK`, `PERCENTILE`, `QUARTILE`, `STDEV`, `STDEVP`, `VAR`, `VARP` (and the `STDEV.S`, `STDEV.P`, `VAR.S`, `VAR.P`, `MODE.SNGL`, `RANK.EQ` names) |
| Text | `LEN`, `LEFT`, `RIGHT`, `MID`, `FIND`, `SEARCH`, `REPLACE`, `SUBSTITUTE`, `CONCATENATE`, `CONCAT`, `TEXTJOIN`, `UPPER`, `LOWER`, `PROPER`, `TRIM`, `CLEAN`, `REPT`, `EXACT`, `CHAR`, `CODE`, `VALUE`, `TEXT`, `T` |
| Date and time | `DATE`, `TIME`, `TODAY`, `NOW`, `YEAR`, `MONTH`, `DAY`, `HOUR`, `MINUTE`, `SECOND`, `WEEKDAY`, `EDATE`, `EOMONTH`, `DAYS`, `DATEDIF`, `DATEVALUE` |
| Logical | `IF`, `IFS`, `IFERROR`, `IFNA`, `SWITCH`, `AND`, `OR`, `NOT`, `XOR`, `TRUE`, `FALSE` |
| Information | `ISBLANK`, `ISNUMBER`, `ISTEXT`, `ISNONTEXT`, `ISLOGICAL`, `ISERROR`, `ISERR`, `ISNA`, `ISEVEN`, `ISODD`, `NA`, `N` |
| Dynamic arrays | `FILTER`, `SORT`, `SORTBY`, `UNIQUE`, `SEQUENCE`, `RANDARRAY`, `TRANSPOSE`, `XLOOKUP`, `XMATCH` |
| LAMBDA | `LET`, `LAMBDA`, `MAP`, `REDUCE`, `SCAN`, `BYROW`, `BYCOL`, `MAKEARRAY` |
| Financial | `PMT`, `IPMT`, `PPMT`, `CUMIPMT`, `CUMPRINC`, `FV`, `PV`, `NPV`, `XNPV`, `NPER`, `RATE`, `IRR`, `XIRR`, `MIRR`, `EFFECT`, `NOMINAL`, `SLN`, `SYD`, `DB`, `DDB`, `VDB` |

The financial functions follow Excel and LibreOffice: money paid out is
negative, `type` 1 pays at the start of a period. `RATE` and `IRR` solve by
Newton's method from their guess (10% when left out) to within 1E-7 in at
most 20 steps, `XIRR` to within 1E-8 in at most 100 (Excel's documented
limits), and give `#NUM!` when they do not converge, as when the cash flows
never change sign. `XNPV` and `XIRR` count years of 365 days from the first
date. `DB` rounds its rate to three decimals, `VDB` switches to straight-line
depreciation when that is larger unless `no_switch` is TRUE.

An argument can be left out where the function has a default:
`=SEQUENCE(3,,10)`, `=XLOOKUP(A1,B1:B99,C1:C99,,-1)`.

Text functions count characters, not bytes: `=LEN("ขาย")` is 3. The
criteria of `SUMIF`, `COUNTIF` and their kin are Excel's: a value (`30`,
`"apple"`), a comparison (`">25"`, `"<>x"`, `">=2024-01-01"`), and the
wildcards `*`, `?` and `~` (`"a*"`), which match texts only; `""` matches empty
cells. A number matches a cell holding it as a number or as a text, never TRUE
or an empty cell; `<>` counts every other cell, the empty ones too.

`SUBTOTAL` leaves out other `SUBTOTAL` cells and the rows a filter hides; with
101 to 111 the rows hidden by hand too. It is calculated again when rows are
hidden, shown or filtered.

A function an application registers itself can read its arguments in the
order they were written, with each range's rows and columns, through the
evaluator:

```cpp
SpreadsheetFormulaEngine* engine = sheet->GetFormulaEngine();
FunctionDefinition rowCount;
rowCount.name = "ROWSOF";
rowCount.minArgs = 1;
rowCount.maxArgs = 1;
rowCount.implementation = [](const std::vector<FormulaValue>&,
                             const std::vector<std::vector<FormulaValue>>&,
                             FormulaEvaluator* evaluator) -> FormulaValue {
    const auto& args = evaluator->GetCallArguments();
    if (args.empty() || !args[0].isRange) return FormulaValue::Error(CellErrorType::ValueError);
    return FormulaValue::Number(args[0].range.end.row - args[0].range.start.row + 1);
};
engine->GetFunctionLibrary().RegisterFunction(rowCount);
```

An argument's `range` is clipped to the cells the sheet uses, so `A:A` is not a
million values; `args[0].named` is the range as it was written.

A function of single values that should take arrays element by element, as
the built-in `ABS` or `IF` do, sets `FunctionDefinition::elementWise`.

### Cells found by calculation

`ROW(A5)` and `COLUMN(A5)` say where a cell is, `ROW()` and `COLUMN()` where the
formula itself is - after a copy, a sort or an inserted row its new place. A
range gives one number for each row or column: `=ROW(A5:A7)` is 5, 6, 7. In a
conditional format, `=MOD(ROW(),2)=0` colours every second row.

`OFFSET` and `INDIRECT` give cells, not values, so every function that reads a
range takes them:

| Formula | Reads |
|---|---|
| `=OFFSET(A1,2,1)` | B3: two rows down, one column to the right |
| `=SUM(OFFSET(A1,0,0,B1,1))` | as many cells from A1 down as B1 says |
| `=SUM(OFFSET(E10,0,0,-3,1))` | E8:E10: a negative height goes upwards, a negative width to the left |
| `=INDIRECT("A"&B1)` | the cell of column A in the row B1 says |
| `=SUM(INDIRECT("'"&B1&"'!C2:C9"))` | C2:C9 of the sheet whose name is in B1 |
| `=INDIRECT("R[-1]C",FALSE)` | the cell above the formula, in R1C1 notation |
| `=SUM(INDIRECT("Amounts"))` | a named range |
| `=SUM(B2:OFFSET(B10,-1,0))` | from B2 to the row above B10, also when rows are inserted there |

- Off the sheet, a height or width of 0, and a text that names no cells are
  `#REF!`.
- Such a formula is calculated again on every change, because which cells it
  reads shows only when it is calculated. `INDIRECT`'s text stays as it is when
  rows are inserted or a sheet is renamed.
- Between two references `:` gives all cells from the one to the other, also
  when an end is calculated: `=SUM(A1:INDEX(A:A,9))`. `IF`, `IFS`, `SWITCH`,
  `CHOOSE` and `INDEX` count as the cells they pick where cells are asked for
  (`=ROW(INDEX(A1:A9,4))`), and so does a name of `LET`.
- With an array for the rows, columns or texts, `OFFSET` and `INDIRECT` give one
  range for each element, which a function reads one by one. That counts what a
  filter leaves visible,
  `=SUMPRODUCT(SUBTOTAL(103,OFFSET(B2,ROW(B2:B99)-ROW(B2),0))*(B2:B99="open"))`,
  and adds up several sheets,
  `=SUMPRODUCT(SUMIF(INDIRECT("'"&H1:H3&"'!A1:A9"),"North",INDIRECT("'"&H1:H3&"'!B1:B9")))`.
- Of a whole column `ROW(A:A)` gives the rows down to the last one in use, as
  many values as `A:A` itself has in a calculation.

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
SpreadsheetSheet* sheet = grid->GetActiveSheet();
sheet->SetCellFormula(0, 3, "=SUM(OFFSET(A1,0,0,C1,1))");       // D1: the first C1 rows of column A
sheet->SetCellFormula(1, 3, "=INDIRECT(\"A\"&C2)");             // D2: the row C2 says
sheet->SetCellFormula(9, 1, "=SUM(B1:OFFSET(B10,-1,0))");       // B10: everything above it
grid->Recalculate();
```

## Arrays and spills

A range is a value of its own: `=A1:A3*10` is three values, `=SUM(A1:A5*B1:B5)`
multiplies element by element before it adds, and `=IF(A1:A5>2,"big","small")`
decides five times. An array constant is written `{1,2;3,4}` - commas between
columns, semicolons between rows - and holds numbers, text, TRUE / FALSE and
errors. Arrays of different sizes meet as in Excel: a single row or column
stretches over the other's rows or columns, and positions only one of them
reaches are `#N/A`. `FormulaValue::IsArray()`, `ArrayRows()`, `ArrayCols()`
and `ArrayAt(r, c)` read an array result; a function implementation returns
one with `FormulaValue::Array(rows, cols, values)`.

**Spills.** A formula whose result is an array fills the cells to its right
and below - it *spills*, as in Excel 365. The formula stays in its own cell
(the anchor); every other cell holds a *spilled value*: a plain value with no
formula, which shows and is read like any other (`IsSpilledValue()`,
`GetSpillAnchor()`). When a cell in the way is not empty, or is merged, the
anchor shows `#SPILL!` and spills nothing; clearing the cell lets it spill
again. `=A:A` is `#SPILL!` anywhere but in row 1: a whole column fits from
there only. Typing into a spilled cell makes it an ordinary cell, and so blocks
the spill. A spill follows its source: when the result grows, shrinks or changes,
the cells it covers change with it, the ones it leaves are emptied, and every
formula reading them is calculated again.

`A1#` is the whole array spilled from A1 (`=SUM(B2#)`, `=ROWS(B2#)`,
`='Data'.A1#`); it is `#REF!` when A1 spills nothing. `@` takes one value
where an array would come: `=@A1:A10` is the cell of A1:A10 on the formula's
own row (`#VALUE!` when there is none).

**Fixed array formulas** - what Ctrl+Shift+Enter enters in Excel - fill a range
chosen beforehand, whatever is in it: `SpreadsheetSheet::SetArrayFormula(range,
formula)`. A result smaller than the range repeats a single row or column, and
is `#N/A` beyond that; a single value fills the range. In the grid,
Ctrl+Shift+Enter on a formula being typed enters it this way over the
selection (an undo step).

**LET and LAMBDA.** `=LET(rate,B1/12,n,B2*12,PMT(rate,n,B3))` names values
for the calculation. `=LAMBDA(x,x*x)(4)` is 16; a LAMBDA named with LET is
called by its name (`=LET(sq,LAMBDA(n,n*n),sq(3)+sq(4))`), and `MAP`,
`REDUCE`, `SCAN`, `BYROW`, `BYCOL` and `MAKEARRAY` call one for each element,
row or column.

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
SpreadsheetSheet* sheet = grid->GetActiveSheet();
sheet->SetCellFormula(0, 3, "=SORT(FILTER(A2:B50,B2:B50>100),2,-1)");   // D1 spills
sheet->SetCellFormula(0, 6, "=ROWS(D1#)");                             // how many rows it spilled
sheet->SetArrayFormula(CellRange(1, 8, 49, 8), "=B2:B50*1.2");         // I2:I50, fixed
grid->Recalculate();

const SpreadsheetCell* anchor = sheet->GetCellIfExists(0, 3);
if (anchor && anchor->IsSpillBlocked()) {
    // #SPILL!: a cell of D1 .. (anchor->GetArrayRows() x GetArrayCols()) is taken
}
```

**What the formats keep.** In `.xlsx` an array formula is
`<f t="array" ref="D1:E7">`; a dynamic one also carries the cell metadata
`cm="1"` that `xl/metadata.xml` marks as a dynamic array (`XLDAPR`,
`fDynamic="1"`), so Excel keeps it a spill, and one without it is a fixed
array. The spilled cells are written as plain values, as Excel writes them.
`A1#` is stored as `_xlfn.ANCHORARRAY(A1)`, `@` as `_xlfn.SINGLE(...)`, the
newer functions with their prefixes (`_xlfn._xlws.FILTER`, `_xlfn.SEQUENCE`)
and LET's names with `_xlpm.`. In `.ods` an array formula spans its block with
`table:number-matrix-columns-spanned` / `-rows-spanned`. OpenDocument has no
dynamic spill, so a spill is saved as an array over the block it covers now
(and reopens as a fixed array), and `A1#` as that block's range; Excel's
functions that OpenFormula does not define are written in their namespace,
`COM.MICROSOFT.SEQUENCE`, as LibreOffice writes them. A formula read from a
file that is not marked as an array - in `.xlsx`, `.ods` or `.xls` - is worth
one value, as Excel and LibreOffice read it: a range where one value is
expected gives the cell on the formula's row or column
(`FormulaArrayMode::SingleValue`), and it never spills.

## Functions not yet supported

The common Excel functions the engine does not have yet - a formula using one
shows `#NAME?` - for planning the next round:

| Category | Missing |
|---|---|
| Lookup and reference | `ADDRESS`, `AREAS`, `HYPERLINK`, `FORMULATEXT`, `GETPIVOTDATA`, `HSTACK`, `VSTACK`, `TAKE`, `DROP`, `CHOOSECOLS`, `CHOOSEROWS`, `TOCOL`, `TOROW`, `WRAPROWS`, `WRAPCOLS`, `EXPAND` |
| Math | `AGGREGATE`, `CEILING.PRECISE`, `FLOOR.PRECISE`, `ISO.CEILING`, `MMULT`, `MDETERM`, `MINVERSE`, `MUNIT`, `SUMX2MY2`, `SUMX2PY2`, `SUMXMY2`, `SERIESSUM`, `PERMUT`, `PERMUTATIONA`, `COMBINA`, `MULTINOMIAL`, `FACTDOUBLE`, `SQRTPI`, `ROMAN`, `ARABIC`, `BASE`, `DECIMAL`, `ACOSH`, `ASINH`, `ATANH`, `ACOT`, `ACOTH`, `COT`, `COTH`, `CSC`, `CSCH`, `SEC`, `SECH` |
| Statistical | `AVERAGEA`, `MAXA`, `MINA`, `STDEVA`, `STDEVPA`, `VARA`, `VARPA`, `AVEDEV`, `DEVSQ`, `GEOMEAN`, `HARMEAN`, `TRIMMEAN`, `CORREL`, `PEARSON`, `RSQ`, `COVAR`, `COVARIANCE.P`, `COVARIANCE.S`, `SLOPE`, `INTERCEPT`, `STEYX`, `FORECAST`, `FORECAST.LINEAR`, `TREND`, `GROWTH`, `LINEST`, `LOGEST`, `FREQUENCY`, `KURT`, `SKEW`, `SKEW.P`, `PERCENTILE.INC`, `PERCENTILE.EXC`, `QUARTILE.INC`, `QUARTILE.EXC`, `PERCENTRANK` (and `.INC`, `.EXC`), `RANK.AVG`, `MODE.MULT`, `STANDARDIZE`, `PROB`, `FISHER`, `FISHERINV`, `GAMMA`, `GAMMALN`; the distributions and tests: `NORM.DIST`, `NORM.INV`, `NORM.S.DIST`, `NORM.S.INV` (and `NORMDIST`, `NORMINV`, `NORMSDIST`, `NORMSINV`), `T.DIST` (`.2T`, `.RT`), `T.INV` (`.2T`), `T.TEST`, `CHISQ.DIST`, `CHISQ.INV`, `CHISQ.TEST`, `F.DIST`, `F.INV`, `F.TEST`, `BINOM.DIST`, `BINOM.INV`, `POISSON.DIST`, `EXPON.DIST`, `GAMMA.DIST`, `GAMMA.INV`, `BETA.DIST`, `BETA.INV`, `LOGNORM.DIST`, `LOGNORM.INV`, `WEIBULL.DIST`, `CONFIDENCE.NORM`, `CONFIDENCE.T`, `Z.TEST` |
| Text | `TEXTBEFORE`, `TEXTAFTER`, `TEXTSPLIT`, `FIXED`, `DOLLAR`, `NUMBERVALUE`, `UNICHAR`, `UNICODE`, `ARRAYTOTEXT`, `VALUETOTEXT`, `LENB`, `LEFTB` |
| Date and time | `NETWORKDAYS`, `NETWORKDAYS.INTL`, `WORKDAY`, `WORKDAY.INTL`, `WEEKNUM`, `ISOWEEKNUM`, `YEARFRAC`, `DAYS360`, `TIMEVALUE` |
| Information | `ISREF`, `ISFORMULA`, `ISOMITTED`, `TYPE`, `ERROR.TYPE`, `CELL`, `INFO`, `SHEET`, `SHEETS` |
| Financial (securities) | `ACCRINT`, `ACCRINTM`, `AMORDEGRC`, `AMORLINC`, `COUPDAYBS`, `COUPDAYS`, `COUPDAYSNC`, `COUPNCD`, `COUPNUM`, `COUPPCD`, `DISC`, `DOLLARDE`, `DOLLARFR`, `DURATION`, `MDURATION`, `FVSCHEDULE`, `INTRATE`, `ISPMT`, `ODDFPRICE`, `ODDFYIELD`, `ODDLPRICE`, `ODDLYIELD`, `PDURATION`, `PRICE`, `PRICEDISC`, `PRICEMAT`, `RECEIVED`, `RRI`, `TBILLEQ`, `TBILLPRICE`, `TBILLYIELD`, `YIELD`, `YIELDDISC`, `YIELDMAT` |
| Engineering | `BIN2DEC`, `BIN2HEX`, `BIN2OCT`, `DEC2BIN`, `DEC2HEX`, `DEC2OCT`, `HEX2BIN`, `HEX2DEC`, `HEX2OCT`, `OCT2BIN`, `OCT2DEC`, `OCT2HEX`, `CONVERT`, `DELTA`, `GESTEP`, `ERF`, `ERFC`, `BITAND`, `BITOR`, `BITXOR`, `BITLSHIFT`, `BITRSHIFT`, `BESSELJ`, the complex-number functions (`COMPLEX`, `IMABS`, `IMREAL`, `IMAGINARY`, `IMSUM`, `IMPRODUCT` ...) |
| Database | `DSUM`, `DAVERAGE`, `DCOUNT`, `DCOUNTA`, `DGET`, `DMAX`, `DMIN`, `DPRODUCT`, `DSTDEV`, `DVAR` |
| Newest (Microsoft 365) | `GROUPBY`, `PIVOTBY`, `PERCENTOF`, `TRIMRANGE`, `REGEXTEST`, `REGEXEXTRACT`, `REGEXREPLACE`, `IMAGE`; web: `ENCODEURL`, `FILTERXML`, `WEBSERVICE` |

`ROW`, `COLUMN`, `OFFSET` and `INDIRECT` are the ones most worth doing next:
they are common in existing workbooks and need the formula's own position or
a reference as a value, which the evaluator does not hand to functions yet.

Two operators are missing as well: the intersection of ranges (a space,
`=A1:C3 B2:D4`) and their union (`=SUM((A1,B2))`); both are `#NAME?`. And an
`.ods` LibreOffice saved with *Case sensitive* on (its default for its own
files) has `="a"="A"` FALSE there; here texts are always compared without
regard to case, as in Excel.

## Column widths

A new sheet's columns are 85 pixels wide (`SpreadsheetLimits::DefaultColumnWidth`),
the 0.89 inch of a new LibreOffice Calc sheet; an Excel file that names no width
keeps Excel's 64 (`ExcelColumnWidth`), so its pages and charts stay as they were
laid out.

A spreadsheet document may or may not say how wide its columns are, and the grid
handles both cases without the application doing anything.

**Widths stored in the document are applied.** OpenDocument keeps the width in a
`style:style` of family `table-column`, referenced from `<table:table-column>`
through `table:style-name` (and the row height likewise in a `table-row` style);
`.xlsx` keeps it in `<cols><col width="…"/></cols>` plus the sheet-wide
`sheetFormatPr/@defaultColWidth`. Both are read on import and converted to grid
pixels at 96 dpi, so `5.08cm`, `2in` and `144pt` all arrive as 192 px. Saving
writes the same conformant structures back, so a document round-trips through
UltraCanvas and reopens in LibreOffice or Excel with its layout intact.

**Anything the document did not size is auto-fitted to its content.** Every CSV,
and any `.ods`/`.xlsx` that leaves a column at the default (or asks for
`style:use-optimal-column-width` / `bestFit`), gets that column measured against
its widest displayed value. The measurement uses the render context's real glyph
advances in the font each cell actually uses, so a bold heading or a `1.234,00 €`
value is sized correctly rather than by character count. Because that needs a
render context, a file loaded before the grid is on a window is fitted on the
first render — `LoadFromFile` and friends arrange this for you.

A width becomes "explicit" — and is left alone by the auto-fit pass — when the
document supplied it, when the user drags a column divider or double-clicks it,
or when the application calls `SetColumnWidth`. To re-fit deliberately:

```cpp
grid->AutoFitColumnWidth(2);      // one column (also: double-click its divider)
grid->AutoFitSelectedColumns();   // the selection
grid->AutoFitUnsizedColumns();    // everything nothing has sized yet
```

At sheet level the same operations take an optional text measurer, which is what
lets them be used off-screen or in tests:

```cpp
SpreadsheetSheet* sheet = grid->GetActiveSheet();
sheet->AutoFitUnsizedColumns([](const std::string& text, const CellFont& font) {
    return MyTextMetrics(text, font);   // omit the argument to use the built-in estimate
});
bool authored = sheet->HasExplicitColumnWidth(0);
sheet->SetColumnWidth(0, 120, /*explicitWidth*/ true);
```

## Text over the edge of its cell

A text wider than its cell runs on over the cells beside it while those are
empty, and is cut at the first one that is not - to the right for a
left-aligned text, to the left for a right-aligned one, both ways for a centred
one. The gridlines under it are left out. A text whose cell is scrolled out of
view is still drawn where it reaches into it, and paper shows the same
(`SpreadsheetPrintPages`), from one page on to the next.

Numbers, dates and results never run over: a number cut off would read as
another number. Nor does a text that wraps, shrinks to fit or is turned, one in
a merged cell, or one spread across it (`Justify`, `Fill`). `UltraCanvasSpreadsheet::GetCellTextOverflow`
tells how far a cell's text reaches, for a painter of your own around
`PaintCell`.

## Number formats

**What is typed is what it says.** `1,234.50`, `45%`, `$5`, `-1481.11 €`,
`CHF 1'250.-` and `1.5e3` are numbers, the money ones with that currency as
the cell's format, so they count in a sum. With a decimal comma in the
computer's settings `1.234,50 €` is read the same way. Files are read by the
file's own rules instead (`SetValueFromString(text, false)`).

An amount another program stored as text - it stands at the left and `SUM`
leaves it out - becomes the amount with *Convert text to numbers* in the
[formatting menu](#cell-formatting-menu), or `ConvertSelectionTextToNumbers()`.

**Highlight negative numbers** (`SetSelectionNegativeRed`) shows them in red and
keeps the format as it is. A cell's own text colour stays for the others.

**A format of your own** is typed as its code, in the dialog behind *Custom
format...* (`ShowNumberFormatDialog()`), with the active cell's value shown in it
as you type and a list of examples:

| In a code | Stands for |
|---|---|
| `0` | a digit, always written: `000` writes 7 as `007` |
| `#` | a digit, only when there is one |
| `.` `,` | the decimal point; the thousands (`#,##0.00`) - behind the digits it divides by 1000 |
| `%` | times 100, with the sign |
| `E+00` | scientific |
| `# ?/?` | a fraction |
| `"kg"`, `\x` | text as it is; `$`, `€`, `-`, `(`, `)` and spaces need no quotes |
| `[Red]`, `[Blue]`, `[Green]`, ... | the colour |
| `[>=100]` | the part is for these values |
| `yyyy` `mm` `dd` `hh` `ss` | a date and time; `[h]` counts hours past 24 |
| `;` | up to four parts: positive`;`negative`;`zero`;`text |
| `@` | the text, in the fourth part |

A code is always written with `.` and `,`, whatever the computer's settings, as
it is in `.xlsx` and `.ods`; both formats keep it. The functions behind it are in
`UltraCanvasSpreadsheetNumberFormat.h`:

```cpp
#include "UltraCanvasSpreadsheetNumberFormat.h"

SpreadsheetFormattedValue shown = FormatValueWithCode(-12.5, "0.00 \"kg\";[Red]-0.00 \"kg\"");
// shown.text is "-12.50 kg", shown.color is red

std::string error;
bool good = CheckNumberFormatCode("0.00 \"kg", error);   // false: the quotation mark is not closed

NumberFormat weight = NumberFormatFromCode("0.0 \"kg\"");
```

## Following the theme

The grid's own colours - the sheet behind the cells, the headers, the lines,
the selection, the formula bar, the sheet tabs - are a `SpreadsheetStyle`.
`SpreadsheetStyle::FromTheme` takes them from the theme's roles, and a new grid
follows the theme by itself: under a dark theme the sheet is dark. A style set
by hand (`SetStyle`) stops that; `SetFollowTheme(true)` after it starts it
again. A theme can name the sheet's page with the element role
`spreadsheet.page`; otherwise it is the lighter of the well and the panel.

What a cell states itself is the document's and is not in the style. On a dark
sheet it is fitted to it as the rich text edit fits a document
(`AdaptDocumentColorToPage`): black text reads in the ink, a white fill is the
sheet, dark blue text a light blue, pale fills dark ones with their text still
readable. The file is not touched, and printing and PDF export stay on white
paper in the document's own colours.

A chart on the sheet stands on the sheet's colour, and on a dark one its words,
axes and lines are drawn in the sheet's text colour (`SpreadsheetChartInk`);
the series, slices and parties keep the colours they state or take from the
palette. The chart gallery shows its pictures the same way. On paper, in a PDF
and in the file a chart is the one on white it always was.

```cpp
auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 800, 600);
SpreadsheetStyle style = SpreadsheetStyle::FromTheme();
style.gridlineColor = UltraCanvasTheme::Current().roles.lineStrong;   // stronger lines, the rest the theme's
grid->SetStyle(style);
```

## Row and column headers

A press on a header selects its row or column, a drag over several selects them
all, and **Shift**+click selects up to the one clicked. A right-click opens the
headers' own menu, for every row or column selected:

- *Format*, the [formatting menu](#cell-formatting-menu) below the headers' own entries
- *Column width...* or *Row height...*, and *Optimal width* or *Optimal height*
- *Insert columns left* and *right*, *Insert rows above* and *below*: as many as
  are selected
- *Delete columns*, *Delete rows*, *Clear contents*
- *Hide* and *Show*: *Show* brings back the hidden ones in the selection and
  right beside it
- cut, copy, paste, *Paste values only* and *Paste formats only*

The menu of a cell has *Insert* and *Delete* with the same commands.
`BuildSpreadsheetHeaderMenuItems(grid, columns)` returns the items for a menu of
your own, `ShowHeaderMenuAt(columns, x, y)` opens it.

## Spell checking

`SetSpellCheckEnabled(true)` underlines the misspelled words of the text cells in
view and of the text being typed, in the cell and in the formula bar. It is the
checker of the text editor ([`UltraCanvasSpellChecker`](UltraCanvasSpellChecker.md)):
its dictionaries, the words added to them, and the detection of the language a
text is written in. Formulas, numbers and dates are not checked. It returns
false, and stays off, when no dictionary is installed.

A right-click on an underlined word has the corrections first, the closest at the
top, then *Add to Dictionary*, *Ignore* and *Add to Replacement List...*;
`BuildSpellingMenuItems()` returns the switch, the dictionaries, the detection,
*Correct Spelling as You Type*, *Replacement List...* and *Recheck Document* for a
menu of the application's.

**F7** opens that menu without the mouse, its first correction highlighted: arrow
keys, Enter, Escape. While a text is typed the word is the one the caret is in
or behind; otherwise the active cell's, else the one entered last, else the last
one before the active cell, else the first one after it, of the cells in view.
F7 again goes to the one before. `OpenSpellSuggestions()` does the same, and the
key is `UltraCanvasSpellChecker::SetSuggestionShortcut`. The context-menu key and
Shift+F10 open the active cell's menu (`OpenContextMenuAtActiveCell()`).

With `UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(true)` a
misspelled word is **corrected once it has been entered** - at the space or
punctuation after it, the last one when the entry ends - when there is no doubt
what was meant
([which ones](UltraCanvasSpellChecker.md#correcting-words-as-they-are-typed)), and
one of the user's own [replacement list](UltraCanvasSpellChecker.md#the-replacement-list)
is replaced (`mfg`: *Mit freundlichen Grüßen*).
Formulas, and cells with a validation rule, are left as entered. Undo brings the
word back as typed, and it is then left alone; `SetAutoCorrectEnabled(false)` on
the grid switches it off for that grid.

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; UltraCanvasMenu* spellingMenu; -->
```cpp
grid->onSpellCheckChange = [](bool on) {
    // `on` for the settings, and what else the menu may have switched:
    const UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    const bool detects = service.GetLanguageDetectionOptions().enabled;
    const bool corrects = service.GetAutoCorrectOptions().enabled;
};
grid->SetSpellCheckEnabled(true);

for (const SpellError& error : grid->GetCellSpellErrors(4, 0)) {
    // error.startByte, error.byteLength in the cell's text
}
for (const MenuItemData& item : grid->BuildSpellingMenuItems()) spellingMenu->AddItem(item);
```

`RequestSpellCheck(true)` is the same for a button a person presses: it says so
when no dictionary is installed.

## Cell formatting menu

`UltraCanvasSpreadsheetFormatMenu.h` builds the standard formatting menu for the
current selection: alignment (horizontal, vertical, wrap), number-format presets,
font style and size, text and background colour, sorting the selected rows
(see [Sorting from the context menu](#sorting-from-the-context-menu)),
column/row sizing, and merge/unmerge. Each number preset shows a live sample rendered through the same
formatter the cells use, so the menu shows exactly what the cell will show.

The grid opens it on a right-click, with no application code at all — the click
selects the cell under the cursor (or keeps a multi-cell selection) and pops the
menu up there, below cut, copy, paste, *Clear contents*, *Insert* and *Delete*
(`BuildSpreadsheetCellMenuItems`). A header has
[a menu of its own](#row-and-column-headers). Turn both off with `SetFormatMenuEnabled(false)`, or replace it by setting
`onCellContextMenu`.

To put the same menu behind a toolbar button:

```cpp
#include "UltraCanvasSpreadsheetFormatMenu.h"

formatButton->onClick = [grid, formatButton]() {
    grid->ShowFormatMenuAt(static_cast<int>(formatButton->GetXInWindow()),
                           static_cast<int>(formatButton->GetYInWindow() +
                                            formatButton->GetHeight()));
};
```

Or build the items into a menu of your own:

```cpp
auto menu = CreateSpreadsheetFormatMenu("MyFormatMenu", grid.get());
// ...or merge them into an existing menu:
for (const auto& item : BuildSpreadsheetFormatMenuItems(grid.get())) {
    myMenu->AddItem(item);
}
```

Rebuild the items each time the menu opens (`PopulateSpreadsheetFormatMenu`)
so the ticks and radio marks reflect the cell that was just clicked.
`SpreadsheetNumberFormatPresets()` returns the preset list on its own — label,
`NumberFormat` and sample — if you want to drive a dropdown or a dialog with it.

## Function menu

The **fx** button at the right end of the formula bar opens a menu of every
function the formula engine knows - a submenu per category (Date and time,
Financial, Information, Logical, Lookup, Math, Statistical, Text) and one with
all of them A to Z. Each entry shows the call with its argument names -
`ROUND(number, num_digits)`, `IF(logical_test, value_if_true, [value_if_false])`,
`SUM(number1, [number2], ...)` (square brackets: optional; `...`: more of the
same) - and the function's description.
Picking one inserts the call:

| When | The formula bar gets |
|---|---|
| editing a formula | `NAME()` at the caret |
| on a formula cell, not editing | the formula wrapped: `=A1/B1` becomes `=ROUND(A1/B1)` |
| on any other cell | `=NAME()` |

SUM and the other functions that take a range of numbers take the proposed one
with them, or the cells selected (see [Typing a formula](#typing-a-formula)).

The caret is left inside the call - between the parentheses, or before the
closing one of a wrapped formula - ready for the arguments.

While a formula is typed - in the formula bar or in the cell - a hint under
the editor shows the signature of the function call the caret is in, with
the argument being typed in **bold**, and the description below it. It
follows the caret: into a nested call, and on to the next argument after each
`,` (or `;`); text in quotes and array constants `{...}` are skipped.

The argument names are the ones Excel uses. From code:
`GetFunctionLibrary().GetSignature("ROUND")` gives the signature,
`GetSignatureArguments()` the arguments one by one, and
`FindFormulaCallAtCaret(formula, caret, name, argument)` the call and argument
at a position in a formula. Functions an
application registers on the engine appear too; the menu is rebuilt each time
it opens. From code: `InsertFunction("ROUND")` does what a pick does,
`BuildSpreadsheetFunctionMenuItems()` returns the items for a menu of your
own, and `SetFunctionMenuEnabled(false)` removes the button.

## Sorting from the context menu

The right-click menu has a **Sort** submenu that sorts the selected block the
way the header sort buttons do (see
[Sorting a selection from the header](#sorting-a-selection-from-the-header)):
only the selected rows move, each keeping its cells together.

- **Ascending by column X** / **Descending by column X** - by the column of
  the active cell (the cell that was right-clicked).
- **Ascending by** / **Descending by** - a submenu listing every column of the
  selection, to sort by another one.

It is offered for the same selections as the header buttons - one block of
two or more rows, not whole columns or rows, not over merged cells - and
otherwise shows one disabled hint. A block that holds formulas asks first, as
the buttons do. From code: `RequestSortSelectionByColumn(column, order)` sorts
with that warning, `SortSelectionByColumn` without it, and
`IsSelectionSortable()` says whether the selection can be sorted.

## Fill handle

The small square at the bottom-right corner of the selection is the fill
handle (the pointer turns into a crosshair over it). Drag it down, up, right
or left: a dashed outline shows the range the release will fill, following
whichever direction the pointer has moved furthest from the selection. On
release the new cells are filled from the selection, repeating its pattern:

| Selection holds | The new cells get |
|---|---|
| two or more numbers in a column (or row) | the series continued: `1, 2` → `3, 4, 5`; `10, 20` → `30, 40`; `0.1, 0.2` → `0.3` without rounding noise; uneven steps along their trend (the straight line closest to them, as `TREND`); also backwards when dragged up or left |
| two or more dates on the same day of the month | the same day of the months after: 15 January, 15 February → 15 March; other dates go on by days |
| one text ending in a number | the number counted on: `Item 1` → `Item 2`, `Item 3`; `Item 007` → `Item 008` |
| a formula | the formula with its relative references shifted by the distance moved: `=C2*$D$1` one row down is `=C3*$D$1` |
| anything else (one number, plain text) | a copy |

Formatting comes along with each value. The filled range is selected
afterwards, the fill is one undo step (Ctrl+Z), and every formula is
recalculated, so totals that read the filled cells update. A drag that would
cover merged cells does nothing. Dragged past the edge of the grid, the grid
scrolls a row or column with each pointer move, so the fill can reach cells
that were off screen.

More ways to fill:

| Gesture | What it does |
|---|---|
| **Ctrl** held when the handle is released | copies the selection as it is: `1, 2` repeats as `1, 2, 1, 2`, `Item 1` stays `Item 1`; formulas still shift their references |
| **double-click** on the handle | fills the selection down as far as the data in the column beside it goes (the left one, or the right one when the left is empty) — select the `=B2*C2` in D2 and double-click to give every row of the table its own |
| **Ctrl+D** | fill down: copies the selection's top row over the rest of it; with a one-row selection, copies the row above into it |
| **Ctrl+R** | fill right: the same with the left column; with a one-column selection, copies the column to the left |

Each is one undo step. From code: `AutoFillSelection(destination,
AutoFillMode::Copy)`, `AutoFillSelectionToDataEnd()`, `FillSelectionDown()`
and `FillSelectionRight()`; `SpreadsheetSheet::GetAutoFillDownEnd` gives the
row a double-click fills down to.

From code, select the source and call `AutoFillSelection(destination)`; the
sheet-level `SpreadsheetSheet::AutoFill` does the same without selection or
undo, and `ShiftFormulaReferences` shifts a formula's text on its own.

## Typing a formula

While a formula is typed, in the cell or in the formula bar:

- **Function names are suggested** as soon as a letter of one is typed - `=su`
  lists SUM first, then SUBSTITUTE, SUMIF and the others, each with its call and
  what it does. Tab takes the first one with its bracket; Up and Down choose
  another, for Tab or Enter.
- **What is missing stands greyed** behind the caret: after `=IF(A1>5,` that is
  `{value_if_true}, {value_if_false})`. It is no part of the text.
- **A box under the editor** has the call, the argument being typed in bold,
  what the function does, and what belongs into that argument: "The condition the
  cells must meet: a value, or a comparison in quotes such as \">10\"".
- **The brackets are closed** when the formula is entered: `=ROUND(SUM(A1:A5),2`
  is `=ROUND(SUM(A1:A5),2)`. A text's closing quotation mark is added too.
- **A range is proposed** for the functions that add up numbers (SUM, AVERAGE,
  COUNT, MIN, MAX, PRODUCT, STDEV and the like): the numbers above the cell, or
  those left of it when there are none above. Empty cells between them are
  included, a heading is not; right below a total it is the total alone. It stands greyed behind `=SUM(`; Tab or Enter takes
  it, typing or pointing at other cells replaces it.

What is typed in the formula bar shows in the cell at once, over the cells beside
it when it is longer, and the other way round.

`InsertFunction("SUM")` starts the formula with that range; with several cells
selected it takes those and writes the result below or beside them.
`ProposeFunctionRange("SUM", row, col)` gives the range on its own, and
`SetFormulaHelpEnabled(false)` turns the suggestions, the greyed arguments and
the closing of brackets off.

## Pointing at cells in a formula

While a cell (or the formula bar) is being edited and its text is a formula,
the grid is a way to type references — as in Excel and LibreOffice Calc:

1. Type `=SUM(` in C10.
2. Drag over C2:C8. `C2:C8` appears at the caret as the drag goes, and the
   range is tinted and outlined in colour on the grid.
3. Type `)` and press Enter: `=SUM(C2:C8)`.

A click types a single cell's address. The pointer is a crosshair over the
cells whenever a click would do this, which is when the caret (or the
selected text) follows the `=`, an opening parenthesis, a separator (`,`
`;`), an operator (`+ - * / ^ & < > =`) or the `:` of a range — and is not
inside "quotes". Anywhere else — `=A1|` — a click on a cell ends the edit
and selects that cell, as before.

The reference typed last stays live until the formula is changed another way
(a key typed, the caret moved):

| While it is live | Does |
|---|---|
| click another cell | replaces it — try a few cells before settling |
| drag | makes it the range from where the press was |
| **Shift**+click | grows it into the range to the clicked cell |
| **Ctrl**+click | adds another reference after a `,`: `=SUM(C2,C5,C7` |

Selected text in a formula is replaced by the pointed reference, so select
`B2` in `=A1+B2` and click D4 to get `=A1+D4`. Every reference of the formula
being typed is outlined in the grid, in the cell and in the formula bar alike.
The second click of a double-click while pointing does not start editing the
clicked cell. `CanPointReference()` says whether a click would point, for an
application that wants to show it.

## Sheet tab menu

Right-click a sheet tab: the sheet opens, and its menu offers

- **Insert sheet before** / **Insert sheet after** — a new, empty sheet
  next to it, which opens;
- **Duplicate sheet** — a copy of it, values, formulas and formatting,
  named "Sales (2)", right after it;
- **Rename sheet...** — a dialog with the name to edit (a double-click on
  the tab does the same);
- **Move left**, **Move right**, **Move to start**, **Move to end** — each
  greyed out where the sheet already is;
- **Delete sheet** — asks first when the sheet holds any cells, and is
  greyed out for the only sheet; Ctrl+Z brings it back.

A right-click on the empty part of the strip offers **Insert sheet**, which
adds one at the end.

A sheet name is at most 31 characters, has none of `[ ] : * ? / \`, does not
start or end with an apostrophe, and is not another sheet's name (ignoring
case) — the rules `.xlsx` and `.ods` files share. A rejected name is
explained and the dialog asked again. Renaming rewrites every formula, on any
sheet, that names the sheet: `=Sales.C2` becomes `='Sales 2016'.C2`.
Deleting a sheet turns every reference to it into `#REF!` in the formula
itself, as Excel does: `=Gone.E5*2` becomes `=#REF!*2` and
`=SUM(Gone.A1:B3)` becomes `=SUM(#REF!)`, so the cell shows `#REF!` and the
formula says why.

Every change to the sheets is one undo step: inserting, duplicating,
renaming, moving and deleting. **Ctrl+Z** takes an inserted or duplicated
sheet away again (and **Ctrl+Y** brings it back, cells and all), gives a
renamed sheet its old name with the formulas that name it following, and
moves a moved sheet back. Loading a file starts a fresh undo history.

Undoing a delete puts the sheet back where it was,
with its cells, its own undo history, and the references the delete turned to
`#REF!` naming it again; **Ctrl+Y** deletes it again. If another sheet has
taken its name in the meantime, it comes back as "Gone (2)".

Each step finds its sheet
by a fixed id (`SpreadsheetSheet::GetId()`), not by name, so it never writes
into whichever sheet is open, or into another sheet that has since taken the
name.

From code: `RenameSheet` (returns false for a name `ValidateSheetName`
rejects), `PromptRenameSheet`, `RequestRemoveSheet`, and
`ShowSheetTabMenuAt(sheetIndex, windowX, windowY)`.
`BuildSpreadsheetSheetTabMenuItems(sheet, index)` in
`UltraCanvasSpreadsheetFormatMenu.h` gives the items for a menu of your own;
set `onSheetTabContextMenu` to open your own instead, or
`SetSheetTabMenuEnabled(false)` for none.

```cpp
// doc-check: example
auto sheet = CreateSpreadsheetElement("Book", 0, 0, 800, 600);
sheet->AddSheet("Sales");
sheet->SetCellFormula(0, 0, "=Sales.A1*2");
if (!sheet->RenameSheet(1, "Sales 2016")) {
    std::string why = sheet->ValidateSheetName(1, "Sales 2016");
}
sheet->onSheetTabContextMenu = [](int sheetIndex, int windowX, int windowY) {
    // open your own menu for sheetIndex (-1: beside the tabs)
};
```

## Sorting a selection from the header

Select a block of two or more rows — say `A2:E8`, the months of the demo's
sales report without its title and totals rows — and every column header over
the block shows a small button with an up and a down triangle. Clicking one:

- sorts **only the selected rows**, by the column whose button was clicked,
  ascending (numbers by value, text case-insensitively, empty cells last);
- moves the **other selected columns with it**, so each row of the block stays
  together — sort by Sales and the month, the refunds and the percentage of
  each row travel with its sales figure;
- leaves **everything outside the block alone**: the title row above, the
  totals row below and the columns beside it do not move.

The clicked button then shows a single filled triangle (apex up ascending,
apex down descending), and clicking it again reverses the order. The block
stays selected, so you can sort it by another column straight away. The
direction is shown for as long as that block remains the selection. A sort is
one undo step (Ctrl+Z).

The buttons appear only for a single rectangular selection of two rows or
more. Whole-column and whole-row selections get none (sorting a full column
would take its title along and run over the entire sheet), a block that
overlaps merged cells gets none (moving rows would tear the merge apart), and
a column narrower than about 44 px has no room for one.

```cpp
grid->onSelectionSorted = [statusLabel](const CellRange& range, int column, SortOrder order) {
    statusLabel->SetText("Sorted " + range.ToString() + " by column " +
                         CellAddress::ColumnToLetter(column));
};

// The same sort without the button:
grid->Select(CellRange(1, 0, 7, 4));                  // A2:E8
grid->SortSelectionByColumn(2, SortOrder::Descending); // by column C

grid->SetHeaderSortEnabled(false);                     // no header buttons
```

Ascending, a column has its numbers first (dates and amounts of money by
their value), then texts, FALSE and TRUE, then errors; empty cells are last in
either direction.

A formula inside a sorted block moves with its row, and its relative
references with it, as when it is copied: `=D3/C3` in row 3 is `=D8/C8` in
row 8 and still gives its own row's result. Fixed parts (`$D$1`) stay, and
formulas outside the block (a `SUM(C2:C8)` in the totals row) are unaffected.

A formula that reads other rows is another matter: a running total
`=E2+D3` reads the row above its new place, which holds other data after
sorting. When the block holds such formulas, the header button asks first: an
OK/Cancel warning names the block and how many of them it contains. OK sorts,
Cancel leaves the block as it is. In the demo, select `A2:E10` (the months
*and* the totals row) to see it. Turn the warning off with
`SetSortFormulaWarningEnabled(false)`. `SortSelectionByColumn` itself never
asks — code that calls it has decided — and
`SpreadsheetSheet::CountFormulasReadingOtherRows(range)` gives the count if
you want to warn in your own way.

## Data validation

A rule says what a cell may hold. It is set on a range of the sheet, or on one
cell, and is checked when someone **types** into the cell and commits the
entry (Enter, Tab, a click elsewhere). Values set from code, pasted or filled
are not checked; `SpreadsheetSheet::ValidateCell` checks any cell on demand.

```cpp
DataValidation quantity;
quantity.type = ValidationType::WholeNumber;     // also Decimal, Date, Time, TextLength, List
quantity.op = ValidationOperator::Between;
quantity.formula1 = "1";                         // dot-decimal; a Date bound may be "2026-01-31",
quantity.formula2 = "99";                        // a Time bound "17:30"
quantity.alertStyle = ValidationAlertStyle::Stop;
quantity.errorTitle = "Quantity";
quantity.errorMessage = "Order between 1 and 99 pieces.";
grid->GetActiveSheet()->SetValidation(CellRange(1, 2, 50, 2), quantity);   // C2:C51

DataValidation status;
status.type = ValidationType::List;
status.formula1 = "Open, In progress, Done";     // or ODF's "\"Open\";\"Done\""
grid->GetActiveSheet()->SetValidation(CellRange(1, 3, 50, 3), status);     // D2:D51
```

An entry that breaks its rule is answered as the rule's `alertStyle` says,
in a dialog titled with `errorTitle` that shows `errorMessage` (or a default):

| Alert style | Buttons | What they do |
|---|---|---|
| `Stop` | Retry, Cancel | Retry opens the entry again on its cell, all of it selected; Cancel puts the old value back. A Stop rule never keeps the entry. |
| `Warning` | Yes, No, Cancel | Yes keeps it; No edits it again; Cancel puts the old value back. |
| `Information` | OK, Cancel | OK keeps it; Cancel puts the old value back. |

A refused entry leaves no undo step. A rule with `showErrorAlert = false`
keeps whatever is typed, and blanks pass while `allowBlank` is true (the
default).

A `Custom` rule is a formula that must come out true. It is written for the
rule's top-left cell and moved to each other cell as a copied formula is
(`=K1>A1` on K1:K5 checks `=K3>A3` in K3). A bound of the other rules may be
a formula too (`=$F$1`), worked out when the cell is checked:

```cpp
DataValidation later;
later.type = ValidationType::Custom;
later.formula1 = "=B2>A2";                       // the end after the start, row by row
grid->GetActiveSheet()->SetValidation(CellRange(1, 1, 50, 1), later);      // B2:B51

DataValidation upTo;
upTo.type = ValidationType::Decimal;
upTo.op = ValidationOperator::LessOrEqual;
upTo.formula1 = "=$F$1";                         // no more than F1 holds
grid->GetActiveSheet()->SetValidation(CellRange(1, 4, 50, 4), upTo);       // E2:E51
```

To ask in your own way, set `onValidationFailed`. It replaces the dialog, and
`answer` may be called at once or later, exactly once:

```cpp
grid->onValidationFailed = [statusLabel](const UltraCanvasSpreadsheet::ValidationFailure& failure,
                                         std::function<void(UltraCanvasSpreadsheet::ValidationAnswer)> answer) {
    statusLabel->SetText(failure.message);       // also failure.row, col, enteredText, rule
    answer(UltraCanvasSpreadsheet::ValidationAnswer::Retry);   // or Accept, Cancel
};
```

A `List` rule with `showDropdown` (the default) puts a small arrow just right
of the active cell. A click on it, or Alt+Down, opens the rule's items with
the cell's current value ticked; the one picked is entered as if typed, as one
undo step. From code:

```cpp
std::vector<std::string> items = grid->GetValidationListItems(1, 3);   // {"Open", "In progress", "Done"}
grid->ChooseValidationListItem(1, 3, "Done");                          // false for an item not offered
```

A list rule whose `formula1` starts with `=` names cells instead
(`IsRangeListSource`): `"=$G$1:$G$9"`, `"='Lists'.A1:A20"` or a named range.
Its items are the cells' values, read when the arrow opens or an entry is
checked, so the list follows the cells:

```cpp
DataValidation region;
region.type = ValidationType::List;
region.formula1 = "=$G$1:$G$3";                  // North, South, East in G1:G3
grid->GetActiveSheet()->SetValidation(CellRange(1, 0, 50, 0), region);
std::vector<std::string> regions = grid->GetActiveSheet()->GetValidationListItems(1, 0);
```

`.xlsx` and `.ods` read and write the rules (see *What a workbook file
keeps*), and `ShowDataValidationDialog()` edits the selection's rule:
what is allowed, the condition and its values, blanks, the list arrow, and
how a wrong entry is answered (`SetSelectionValidation` from code; a rule of
type `Any` removes it).

## Conditional formats

A conditional format changes how the cells of a range look by what they
hold. The sheet keeps them (`SpreadsheetSheet::AddConditionalFormat`,
`SetConditionalFormats`), and `UltraCanvasSpreadsheet::PaintCell` draws them,
so the grid, the printed page and the PDF all show them. A format is a range
and its rules:

| Rule (`ConditionalFormatType`) | Holds when | Settings |
|---|---|---|
| `CellValue` | the value compares with `formula1` (and `formula2`) by `op` | a number, `"quoted text"` or a formula (`=$B$1`) |
| `Expression` | the formula in `formula1` is true, moved to each cell from the range's top-left one | `=E1>$F$1` |
| `ContainsText`, `NotContainsText`, `BeginsWithText`, `EndsWithText` | the shown text, ignoring case | the text in `formula1` |
| `ContainsBlanks`, `NotContainsBlanks`, `ContainsErrors`, `NotContainsErrors` | the cell is empty / shows an error | |
| `Top10` | among the highest (`bottom`: lowest) `formula1` values, or percent of them (`percent`) | |
| `AboveAverage` | above the range's average (`aboveAverage` false: below; `equalAverage`: or equal) | |
| `DuplicateValues`, `UniqueValues` | the text occurs more than once / once in the range | |
| `ColorScale` | a number: the cell filled with `colorScale`'s two or three colours, mixed by where the value lies | `thresholds` (default lowest, 50th percentile, highest) |
| `DataBar` | a number: a bar of `dataBarColor` from the left edge, as long as the value is far between the lowest and the highest | `thresholds`, `showValue` |

A rule's `style` lays only what it sets over the cell's own
(`ApplyConditionalStyle`): a fill, a font colour other than black, bold,
italic, underline, strikethrough. Rules are tried by `priority` (lower first;
one without a priority after those with one), then in order; the first
style that holds wins, a colour scale and a data bar draw beside it, and
`stopIfTrue` ends the search.

```cpp
SpreadsheetSheet* sheet = grid->GetActiveSheet();

ConditionalFormatRule over;
over.type = ConditionalFormatType::CellValue;
over.op = ValidationOperator::GreaterThan;
over.formula1 = "1000";
over.style.fill = CellFill::Solid(Color(255, 199, 206));
over.style.font.color = Color(156, 0, 6);

ConditionalFormat amounts;
amounts.range = CellRange(1, 2, 99, 2);                          // C2:C100
amounts.rules.push_back(over);
sheet->AddConditionalFormat(amounts);

ConditionalFormatRule scale;
scale.type = ConditionalFormatType::ColorScale;
scale.colorScale = {Color(248, 105, 107), Color(255, 235, 132), Color(99, 190, 123)};
ConditionalFormat heat;
heat.range = CellRange(1, 3, 99, 3);                             // D2:D100
heat.rules.push_back(scale);
sheet->AddConditionalFormat(heat);

ConditionalCellFormat look = sheet->GetConditionalFormatting(4, 2);   // what C5 is drawn with
if (look.style) { /* the rule's style */ }
if (look.fill) { /* a colour scale's colour */ }
```

The figures a colour scale, a data bar, top values and duplicates need (the
lowest, the highest, the sorted values) are worked out once per change of the
sheet's cells, not per cell drawn. `ShowConditionalFormatDialog()` lists the
rules over the selection, adds one (a value comparison, a formula, text,
blanks, errors, top or bottom values, above or below the average,
duplicates, unique values, a two- or three-colour scale, a data bar) and
changes or deletes the one picked; `AddSelectionConditionalFormat` and
`ClearSelectionConditionalFormats` do the same from code. `.xlsx` and `.ods`
read and write them; an icon set or a date rule is not drawn and not kept.

A change made through the grid - its calls or its dialogs - is one undo step,
as a typed value is; the sheet's own calls above are not. On the grid, a
format is added with `AddConditionalFormat`, and a rule of the active sheet's
format (in `GetConditionalFormats()` order) changed or deleted by its
position, the format going with its last rule:

```cpp
ConditionalFormatRule over;
over.type = ConditionalFormatType::CellValue;
over.op = ValidationOperator::GreaterThan;
over.formula1 = "1000";
over.style.font.bold = true;

ConditionalFormat flagged;
flagged.range = CellRange(1, 4, 99, 4);                          // E2:E100
flagged.rules.push_back(over);
grid->AddConditionalFormat(flagged);                             // one undo step
over.formula1 = "5000";
grid->SetConditionalFormatRule(0, 0, over);                      // false when there is no such rule
grid->RemoveConditionalFormatRule(0, 0);
grid->Undo();                                                    // the rule is back
```

`SetSelectionValidation` is an undo step in the same way, and its undo gives
back the cells' own rules the range's replaced.

## Comments and links

A cell's comment (`CellComment`: text, author) is marked by a red corner
at the cell's top right, and resting the pointer on the cell shows it. A
link (`CellHyperlink`) draws its cell's text blue and underlined (unless the
cell has a colour of its own); the pointer resting on it shows where it goes,
and Ctrl+click opens it - a web or mail address through the system
(`OpenURL`), a place in the workbook (`HyperlinkType::InternalCell`,
`"Sheet2.B4"`) by selecting it. Setting `onOpenHyperlink` takes the opening
over (to ask first, or in a test).

```cpp
grid->SetCellComment(0, 0, "Checked against the March statement", "Ann");   // an undo step
grid->SetCellHyperlink(1, 0, CellHyperlink("https://example.com/report"));
grid->SetCellHyperlink(2, 0, CellHyperlink("Summary.A1", HyperlinkType::InternalCell));
grid->OpenHyperlink(2, 0);                       // goes to Summary!A1; false for a cell without a link
grid->RemoveCellComment(0, 0);
```

A link set on an empty cell gives it the address as its text.
`ShowCommentDialog()` and `ShowHyperlinkDialog()` edit the active cell's
(each with a button that removes it); both are kept by `.xlsx` (with the VML
drawing Excel needs to show a comment) and `.ods`.

## Best Practices

- **Create with the factory.** Use `CreateSpreadsheetElement(...)` so the element is a `shared_ptr` (matching the rest of the framework). Capture that `shared_ptr` in async callbacks (file dialogs) so the grid stays alive, and call `RequestRedraw()` after mutating it from a callback.
- **Set values, then format.** `SetCellValue` / `SetCellFormula` define the value; use `GetCell(row, col)->SetNumberFormat(...)` / `SetBold(...)` to style. Number formats are factories (`NumberFormat::Currency`, `NumberFormat::Percentage`).
- **Call `Recalculate()` after writing into a sheet directly** when you need the results at once (e.g. right after seeding data). The grid's own setters (`SetCellValue`, `SetCellFormula`, ...) recalculate as they go while auto-calculate is enabled.
- **Mind coordinate systems.** The API is 0-based `(row, col)`; formula text and `CellAddress::ToString()` are 1-based A1 notation (`SetCellFormula(9, 1, "=SUM(B2:B8)")`).
- **Prefer the auto-detecting loaders for a quick "Open"** (`LoadFromFile`, single-arg `LoadCSV`); use the `*WithOptions` variants plus the import/export dialogs when the user needs to choose charset, separators, or quoting.
- **Always check the return value and `GetLastError()`** after any `Load*`/`Save*` call to surface a clear reason to the user.
- **Let the grid size the columns after an import.** The loaders already call `RequestAutoFitForUnsizedColumns()`; call `AutoFitUnsizedColumns()` yourself only after filling a sheet from code.
- **Rules live on the sheet, the dialogs on the grid.** Conditional formats and validation rules are `SpreadsheetSheet`'s (`AddConditionalFormat`, `SetValidation`); comments and links are a cell's. The grid's `Show...Dialog` calls edit them for the selection.
- **Use sheet-level objects for bulk work.** `GetActiveSheet()` / `GetSheet(index)` expose `SpreadsheetSheet`, which has range, column/row, merge, freeze, sort, filter, and find/replace operations directly.

## Printing and PDF

`SpreadsheetPrintPages` (`UltraCanvasSpreadsheetPrint.h`) cuts a sheet into
pages and draws them, for a PDF file and for printers. It prints the print
area, or every cell in use, and follows the sheet's `PrintSettings`:

| Setting | What it does on paper |
|---|---|
| `paperSize`, `orientation` | the page; Custom prints on Letter for now |
| `marginTop` / `Bottom` / `Left` / `Right` (inches) | the room for cells |
| `scale` (%), or `fitToWidth` / `fitToHeight` (pages) | the size; fitting never enlarges |
| `rowBreaks`, `colBreaks` | a page starts at each of these rows (columns) |
| `printGridlines`, `printRowColHeaders` | lines between the cells; column letters and row numbers |
| `centerHorizontally`, `centerVertically` | the block of cells centred in the room |
| `headerLeft` ... `footerRight`, `headerMargin`, `footerMargin` | lines in the margins; `&P` the page, `&N` the pages, `&A` the sheet, `&D` the date, `&&` an ampersand |

Pages run down, then across. Hidden rows and columns are left out, a merged
block is drawn once per page it reaches, and every cell is drawn by
`UltraCanvasSpreadsheet::PaintCell`, the grid's own painter, so paper shows
what the screen does, a [text over the edge of its cell](#text-over-the-edge-of-its-cell)
included: 100 % on paper is the size on screen at 100 %.
`SetTitleRows` / `SetTitleColumns` repeat lines on every page after the ones
they are on.

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; UltraCanvasWindow* window; -->
```cpp
#include "UltraCanvasSpreadsheetPrint.h"
#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"

grid->GetPrintSettings().orientation = PageOrientation::Landscape;
grid->GetPrintSettings().fitToWidth = 1;          // every column across one page
grid->SetPrintArea(CellRange(0, 0, 49, 7));      // A1:H50

auto pages = CreateSpreadsheetPrintPages(*grid);  // the sheet on show, copied
pages->SetTitleRows(0, 0);                        // row 1 on every page
std::string error;
pages->ExportPdf("Budget.pdf", error);

// Printing: the PDF for printers that take one, the pages for those that draw.
std::vector<uint8_t> pdf;
if (pages->ExportPdf(pdf, error))
    PrintDocumentWithDialog("Budget", pdf, "application/pdf", window, pages);
```

## Charts

A sheet holds charts (`UltraCanvasSpreadsheetChart.h`). A `SpreadsheetChart`
is anchored to cells - its top-left corner some pixels into one cell, its
bottom-right into another, as .xlsx's two-cell anchor keeps it - and holds a
`RichChart`, the chart model documents and decks use, whose series are
ranges of cells: each series' name, its categories (a scatter series' x
values), its values and - a bubble series - its sizes
(`SpreadsheetChartSeries`, ranges as `SpreadsheetChartRange`: a sheet's name
and a `CellRange`). It is drawn by its kind's chart element (`DrawRichChart`:
the chart engine's, or a funnel, a Sankey diagram, a Gantt chart ...) over
the cells, moves with them
when the grid scrolls or rows and columns are inserted above or left of it,
and prints where it stands.

The kinds, and the columns each reads, are in [Every chart type](#every-chart-type)
below. A file's bubble and stock charts written by another program are read
and drawn too, from the values the file keeps with them.

`InsertChartFromSelection(kind, stacked, seriesIn)` makes one from the
selection as a spreadsheet does (`MakeSpreadsheetChart`): a first row of
words names the series, a first column of words (or an empty corner) holds
the categories, and the series run down the columns when the block is at
least as tall as it is wide (`SpreadsheetChartSeriesIn::Automatic`), else
along the rows. It returns -1, and inserts nothing, when the selection holds
no number. A single selected cell stands for the block of cells in use
around it.

On the grid a click selects a chart, a drag moves it, its eight handles
resize it, Delete (or Backspace) removes it and the arrow keys nudge it (ten
pixels with Shift); a double-click opens `ShowChartPropertiesDialog` - the
kind, the title, the legend and, for a chart made from a block, whether the
series run along the rows - unless `onChartDoubleClick` is set. Inserting,
changing, moving, resizing and deleting are each one undo step
(`UndoActionType::ChartChange`).

The data is read from the cells again whenever they change: the grid marks
its charts stale when a sheet reports a change and reads them before it
draws and before it saves (`RefreshCharts`, which also recalculates the
formulas waiting). A chart whose ranges name a sheet reads it from any sheet;
renaming that sheet renames the ranges.

| Format | How a chart is kept |
|---|---|
| .xlsx | `xl/drawings/drawingN.xml` (an `xdr:twoCellAnchor` holding a `graphicFrame`), its relationships, and `xl/charts/chartN.xml` written by `WriteDrawingMLChart` with the series as `c:f` references (`'Sales Data'!$B$2:$B$7`) and their cached values; a one-cell anchor is read too |
| .ods | a `draw:frame` in the sheet's `table:shapes` naming an object `Object N/` whose `content.xml` is a `chart:chart` (`WriteOdfChartObject`) with `chart:values-cell-range-address` and the categories' and names' ranges into the sheets; a frame LibreOffice anchors in a cell is read too |

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetChart.h"

// Months in A2:A7, two regions' sales in B2:C7, their names in B1:C1.
grid->Select(CellRange(0, 0, 6, 2));
int index = grid->InsertChartFromSelection(RichChart::Kind::Column);   // one undo step
if (index >= 0) {
    SpreadsheetChart chart = *grid->GetChart(index);
    chart.chart.title = "Sales";
    chart.chart.legend = true;
    // Six columns wide from G2, ten pixels into it.
    chart.anchor.from = CellAddress(1, 6);
    chart.anchor.fromOffsetX = 10;
    chart.anchor.to = CellAddress(16, 12);
    grid->SetChart(index, chart);                                   // one undo step
}

grid->SetCellValue(3, 1, 120.0);   // the chart shows it the next time it is drawn
grid->RefreshCharts();             // ...or now
const RichChart& data = grid->GetChart(0)->chart;   // series[0].values[2] == 120

grid->onChartSelectionChange = [](int selected) { /* -1: none */ };
```

A chart of any block, placed and kept by hand:

<!-- doc-check: SpreadsheetSheet& sheet; std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
SpreadsheetChart pie = MakeSpreadsheetChart(sheet, CellRange(0, 0, 6, 1), RichChart::Kind::Pie);
pie.anchor = SpreadsheetChartAnchorForBox(sheet, Rect2Di(400, 40, 360, 260));   // sheet pixels
grid->InsertChart(pie);

// The ranges' two spellings.
SpreadsheetChartRange range;
SpreadsheetChartRange::FromExcel("'Sales Data'!$B$2:$B$7", range);
std::string odf = range.ToOdf();   // 'Sales Data'.$B$2:.$B$7
```

### Every chart type

Every chart of the framework that a block of cells can feed is a type of
the chart gallery (`SpreadsheetChartTypes()`, 52 of them in nine
categories), each a `RichChart::Kind` with a look (stacked, 100 %, filled,
joined). The grid's *Insert* opens the gallery (`ShowInsertChartDialog`),
and a chart's type changes through it (`ShowChartTypeDialog`, and the *Type*
button of the properties dialog). Each tile is a picture of the selection
drawn by the chart itself - or, where the selection does not fit the type,
of a small sample, faded, with the reason (`SpreadsheetChartFitMessage`:
"A bubble chart needs three columns of numbers: x, y and size."). A click
or the arrow keys pick a tile, Enter or a double click takes it; the
category chips scroll to their section. Every kind is drawn by one factory,
`CreateRichChartElement` (`UltraCanvasRichDocumentChart.h`), so a document
or a slide holding the same `RichChart` draws it too.

The columns each type reads, left to right, after an optional first row of
series names (the names column is the categories; a first column of dates
counts as names for the kinds that do not plot dates):

| Category | Type (`id`) | Kind | Reads |
|---|---|---|---|
| Column and bar | Columns, stacked, 100 % (`column`, `column-stacked`, `column-percent`) | `Column` | names, one or more columns of numbers |
| | Bars, stacked, 100 % (`bar`, `bar-stacked`, `bar-percent`) | `Bar` | as columns |
| | Diverging bars (`diverging-bar`) | `DivergingBar` | names, the answers' counts from the most negative to the most positive (an odd middle column is neutral) |
| | Population pyramid (`population-pyramid`) | `PopulationPyramid` | age groups, left, right |
| | Dumbbell (`dumbbell`) | `Dumbbell` | names, two (or more) columns joined per row |
| | Mekko (`mekko`) | `Mekko` | names (the columns), a column per segment |
| Line and area | Line (`line`) | `Line` | names, one or more columns |
| | Area, stacked, 100 % (`area`, `area-stacked`, `area-percent`) | `Area` | names, one or more columns |
| | Cumulative flow (`cumulative-flow`) | `CumulativeFlow` | periods, a column per stage |
| | Nested areas (`nested-area`) | `NestedArea` | names, values |
| Pie and circular | Pie, Doughnut (`pie`, `doughnut`) | `Pie`, `Doughnut` | names, values |
| | Radar, filled (`radar`, `radar-filled`) | `Radar` | at least three names (the spokes), one or more columns |
| | Polar (`polar`) | `Polar` | at least three names, one or more columns |
| | Radial bars (`radial-bar`) | `RadialBar` | names, one or more columns |
| | Progress rings (`circular-progress`) | `CircularProgress` | names, values (out of 100, or out of a second column) |
| | Gauge (`gauge`) | `Gauge` | the first value (a second column's first value is the maximum) |
| Scatter and bubble | Scatter, with lines (`scatter`, `scatter-lines`) | `Scatter` | x, then one or more columns of y |
| | Bubble (`bubble`) | `Bubble` | x, y, size (more series: y and size pairs) |
| | Quadrant (`quadrant`) | `Quadrant` | names, x, y |
| | Importance-performance (`importance-performance`) | `ImportancePerformance` | names, importance, performance (Slack's nine-point scales, 1 best) |
| | Ternary (`ternary`) | `Ternary` | names, three parts (a, b, c) |
| | Hexbin (`hexbin`) | `Hexbin` | x, y |
| | 3D scatter (`scatter-3d`) | `Scatter3D` | names, x, y, z |
| Statistical | Histogram (`histogram`) | `Histogram` | raw values, a column per group (`RichChart::bins`, 0 = Sturges' rule) |
| | Box and whisker (`box-whisker`) | `BoxWhisker` | raw values, a column per group - or names and one column, grouped by name |
| | Jitter (`jitter`) | `Jitter` | as box and whisker |
| | Ridgeline (`ridgeline`) | `Ridgeline` | as box and whisker |
| Financial | Stock (`stock`) | `Stock` | dates or names, (open,) high, low, close |
| | Waterfall (`waterfall`) | `Waterfall` | names, changes (a name starting with *Total* or *Subtotal* stands on zero) |
| Flow and hierarchy | Funnel (`funnel`) | `Funnel` | stages, values |
| | Pyramid (`pyramid`) | `Pyramid` | levels, values |
| | Sankey (`sankey`) | `Sankey` | sources (names), targets (a column of words), amounts |
| | Chord (`chord`) | `Chord` | a square table: the same names down the side and across the top |
| | Treemap, Sunburst (`treemap`, `sunburst`) | `Treemap`, `Sunburst` | names, columns of words for deeper levels, values |
| | Gantt (`gantt`) | `Gantt` | tasks, start dates, end dates (an end before its start is a number of days) |
| | Timeline (`timeline`) | `Timeline` | names, dates (and end dates for spans) |
| Matrix and maps | Heatmap (`heatmap`) | `Heatmap` | names down, a column of numbers per column |
| | Calendar heatmap (`calendar-heatmap`) | `CalendarHeatmap` | dates, values |
| | Contour, Surface (`contour`, `surface`) | `Contour`, `Surface` | a table of numbers, at least two rows and two columns |
| Other | Word cloud (`word-cloud`) | `WordCloud` | words, weights |
| | Parliament (`parliament`) | `Parliament` | parties, seats |

Left out, because no table of cells feeds them: the Kanban board (a board
of cards worked on, not a chart of numbers), the circular infographic (rings
of hand-placed cells and icons), the spectrogram (audio), the image
histogram `UltraCanvasHistogramChart` (a picture's pixel counts - the
histogram type bins cells instead), the GL contour surface (it needs a GL
context; the surface type draws the cairo one), the parallel-coordinates
chart (a runtime-loaded module, not in the core the spreadsheet links), the
legacy chart elements the engine replaces (line, bar, scatter, area, pie,
radar, financial, waterfall, dumbbell, diverging, Mekko, polar, radial bar,
population) and the diagrams that hold structure rather than numbers (flow
charts, UML, mind maps, Git graphs, fishbone, SWOT, PERT, Venn, timeline
diagram, ticker board).

<!-- doc-check: SpreadsheetSheet& sheet; std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
// Sources in A2:A9, targets in B2:B9, amounts in C2:C9, names in row 1.
const int sankey = SpreadsheetChartTypeById("sankey");
std::string problem;
if (grid->InsertChartOfTypeFromSelection(static_cast<size_t>(sankey), &problem) < 0) {
    // problem: "A Sankey diagram needs a column of sources, ..."
}

// Made by hand, checked, inserted; its type changed later.
SpreadsheetChart gantt = MakeSpreadsheetChartOfType(sheet, CellRange(0, 4, 8, 6),
                                                    static_cast<size_t>(SpreadsheetChartTypeById("gantt")));
if (SpreadsheetChartFitMessage(gantt).empty()) grid->InsertChart(gantt);
SetSpreadsheetChartType(gantt, sheet, static_cast<size_t>(SpreadsheetChartTypeById("timeline")));

grid->ShowInsertChartDialog();   // the gallery over the selection
```

A type a format has no form for is kept as an UltraCanvas extension beside a
column chart of its numbers - what Excel and LibreOffice show - and reading
puts the real kind back:

| Kinds | .xlsx | .ods |
|---|---|---|
| Column, Bar, Line, Area, Pie, Doughnut, Scatter, Radar, Stock | `c:barChart` ... `c:stockChart` | `chart:class` `bar` ... `stock` |
| Bubble | `c:bubbleChart`, sizes as `c:bubbleSize` references | a `chart:bar` and the extension (ODF's bubble series cannot name our x, y and size ranges) |
| Surface, Contour | `c:surface3DChart`, `c:surfaceChart` | a `chart:bar` and the extension |
| every other kind | a `c:barChart` of its numbers, and in the chart part's `c:extLst` a `c:ext uri="{8E1F6B2A-4C3D-4A57-9B0E-2D6C71A5F3B8}"` holding `ucc:chart kind="sankey" stacked percent filled bins data-range series-in-rows` with a `ucc:series name categories values sizes` per series (Excel's range spelling) | a `chart:bar` of its numbers, and as the last child of `chart:chart` an `ucchart:chart` in the namespace `http://schemas.ultracanvas.org/spreadsheet/chart/2026`, the same attributes and series in ODF's range spelling |

Excel's own 2016 kinds (`cx:` waterfall, histogram, funnel, box and
whisker, treemap, sunburst) are not written as `cx:` parts: those take the
extension route too, so Excel shows their columns.

## Pictures

A sheet holds pictures (`UltraCanvasSpreadsheetPicture.h`). A
`SpreadsheetPicture` is the picture's bytes as its file holds them (PNG,
JPEG, GIF, BMP, TIFF, WebP, SVG, EMF or WMF, `mimeType` saying which), a
`name`, a `description` - its alt text - and a `SpreadsheetChartAnchor`, the
two-cell anchor charts use. Pictures lie above the cells and under the
charts, the later over the earlier; they move with the cells when the grid
scrolls or rows and columns are inserted above or left of them, keep their
size when columns are fitted to their text under them (as after a file is
loaded), and print where they stand. A picture is decoded once, the
first time it is drawn, through `UCImage` (an EMF or WMF through the vector
formats), and drawn stretched to its box (`DrawSpreadsheetPicture`); bytes
that no longer decode draw a grey frame with a cross.

`InsertPictureFromData(bytes, mimeType, description)` puts one at the active
cell at its own size, made smaller where it would not fit 640 x 480 pixels,
and returns -1 for bytes that are no picture. `MakeSpreadsheetPicture` and
`PlaceSpreadsheetPicture` build one to insert yourself; a picture without a
name is called "Picture N". The grid handles a picture as it does a chart:
a click selects it (and lets go of a selected chart), a drag moves it, a
corner handle resizes it keeping its proportions and a side handle stretches
it - the selected picture's handles stay its own where a chart lies over
them - Delete (or Backspace) removes it, the arrow keys nudge it (ten pixels
with Shift). Copy puts the selected picture on the clipboard as an image,
Cut removes it too, and Paste of an image (or of picture files copied in a
file manager) puts it at the active cell. Inserting, changing, moving,
resizing and deleting are each one undo step
(`UndoActionType::PictureChange`).

| Format | How a picture is kept |
|---|---|
| .xlsx | an `xdr:twoCellAnchor editAs="oneCell"` holding an `xdr:pic` - `cNvPr` with its `name` and `descr`, `a:blip r:embed` naming the drawing's image relationship - in `xl/drawings/drawingN.xml`, the drawing the sheet's charts share; the bytes as `xl/media/imageN.png` (`.jpeg`, `.svg` ...), each extension a `Default` of `[Content_Types].xml`; an SVG as Excel keeps one - the blip names a PNG copy drawn as large as the picture is shown at 192 pixels an inch (`OfficeSvgPngCopy`), which programs without SVG draw, and its `a:extLst` names the SVG (`asvg:svgBlip`, `DrawingMLSvgBlipExtension`), which Excel 2016 and later draw; read back as the SVG (the PNG where the SVG's part is missing); a one-cell anchor is read too |
| .ods | a `draw:frame` (`draw:name`, an `svg:desc` for the alt text) holding a `draw:image xlink:href="Pictures/imageN.png" draw:mime-type`, in the sheet's `table:shapes` with its end cell; each picture listed in `META-INF/manifest.xml`; a frame LibreOffice anchors in a cell is read too |

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; std::vector<uint8_t> png; -->
```cpp
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetPicture.h"

grid->SetActiveCell(1, 4);                                    // E2
int index = grid->InsertPictureFromData(png, "image/png", "The company's logo");   // one undo step
if (index >= 0) {
    SpreadsheetPicture logo = *grid->GetPicture(index);
    // Twice as wide, as tall as before, from the same corner.
    Rect2Di box = SpreadsheetChartBox(*grid->GetActiveSheet(), logo.anchor);
    box.width *= 2;
    logo.anchor = SpreadsheetChartAnchorForBox(*grid->GetActiveSheet(), box);
    grid->SetPicture(index, logo);                            // one undo step
}

grid->onPictureSelectionChange = [](int selected) { /* -1: none */ };
grid->onPicturesChange = []() { /* inserted, changed, moved or removed */ };
```

## Pivot tables

A pivot table summarises a block of cells whose first row names its
columns - the fields (`UltraCanvasSpreadsheetPivot.h`). A
`SpreadsheetPivotTable` names its source (`sourceSheet`, `sourceRange`, or a
named range in `sourceName`), the cell its table starts at (`target`) and its
fields, each a column of the source:

- `rowFields` and `columnFields` (`PivotField`) put the distinct items of
  their columns down the side and across the top, nested in the order given;
  `filterFields` stand above the table and leave records out;
- `valueFields` (`PivotValueField`) summarise a column for every combination:
  `PivotSummary::Sum`, `Count` (cells with anything in them), `Average`,
  `Max`, `Min`, `Product`, `CountNumbers`, `StdDev` / `StdDevP`, `Var` /
  `VarP`, shown as they are or as a share (`PivotShowAs::PercentOfTotal`,
  `PercentOfRow`, `PercentOfColumn`). Several value fields stand side by side
  under a *Values* level, or one under the other with `valuesInRows`.
- Each axis field has its order (`descending`; numbers and dates by value,
  before texts), its `subtotals` after each item's group (the innermost
  field has none), the items it leaves out (`hiddenItems`, by
  `PivotItem::key`) and a grouping: dates by `PivotGroupBy::Years`,
  `Quarters` or `Months` (a month gathers every year's), numbers by
  `NumberRange` of a `step`, from an automatic or a set `start` to an
  `end`. `grandTotalRow` and `grandTotalColumn` turn the totals at the
  bottom and at the right on or off.

Items that differ only in case are one item, as in Excel. An error in a value
column is the result of the sums it belongs to (`PivotOutputCell::error`);
the counts count it as an entry.

`ComputeSpreadsheetPivot` lays the summary out as cells (`PivotOutput`):
the filters, a blank row, the caption and the column fields' names, the
column items (each label once over its group, `"<item> Total"` columns,
*Grand Total*), the row fields' names, then a row per item with its
subtotal and grand total rows. `RefreshSpreadsheetPivot` writes it onto a
sheet at `target`: the cells it filled before are cleared, names, items and
totals take a header style (bold, a light band, a rule over the totals) and
values the source column's number format (a share as a percentage, a count
as a plain number). `SpreadsheetPivotDrillDownRows` gives the source rows
behind a value or a total.

On the grid a sheet keeps the pivots that stand on it
(`SpreadsheetSheet::GetPivotTables`). `InsertPivotTable(pivot, sheetIndex)`
writes one (onto a new sheet *Pivot* with -1), `SetPivotTable` changes its
fields and writes it again, `RemovePivotTable` clears it, `RefreshPivotTable`
and `RefreshPivotTables` compute it from its source again. Its cells are
read-only: typing, pasting, cutting or clearing them is refused with a
message on `onStatusChange`. When a cell of a pivot's source changes, the
grid refreshes the pivot before it draws next and before it saves
(`RefreshChangedPivotTables`). A double-click on a value or a total opens a
new sheet of the source rows behind it (`DrillDownPivotCell`, or
`onPivotDrillDown`); on any other cell of a pivot, its field list.
`ShowInsertPivotTableDialog` builds a pivot from the selection in the field
list (`ShowSpreadsheetPivotDialog`: the source, a new sheet or a cell, and
the fields), `ShowPivotTableDialog` edits one, `ShowPivotSourceDialog` asks
for its source. The field list is an element of its own,
`UltraCanvasSpreadsheetPivotPanel` (`UltraCanvasSpreadsheetPivotPanel.h`),
which an application can dock beside the grid: the fields, the four areas,
add / remove / move buttons, the picked field's summary, show-as, order,
grouping, subtotals and items, the totals.

<!-- doc-check: std::shared_ptr<UltraCanvasSpreadsheet> grid; -->
```cpp
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetPivot.h"

// Region in A, product in B, date in C, sales in D, their names in row 1.
SpreadsheetSheet* data = grid->GetSheet(0);
SpreadsheetPivotTable pivot = MakeSpreadsheetPivot(*data, CellRange(0, 0, 40, 3));
pivot.rowFields.push_back(PivotField{0});                    // Region down the side
PivotField year{2};
year.grouping.by = PivotGroupBy::Years;                     // the dates by year
pivot.columnFields.push_back(year);                          // across the top
pivot.valueFields.push_back(MakePivotValueField(*data, pivot.sourceRange, 3));   // Sum of Sales
PivotValueField share{3};
share.showAs = PivotShowAs::PercentOfTotal;
pivot.valueFields.push_back(share);
std::string problem;
int index = grid->InsertPivotTable(pivot, -1, &problem);    // onto a new sheet "Pivot"

data->SetCellValue(5, 3, 120.0);       // the pivot follows the next time the grid draws
grid->RefreshChangedPivotTables();     // ...or now

SpreadsheetPivotTable changed = grid->GetActiveSheet()->GetPivotTables()[0];
changed.rowFields[0].hiddenItems.push_back("North");         // leave North out
changed.grandTotalColumn = false;
grid->SetPivotTable(grid->GetActiveSheetIndex(), index, changed);
```

A pivot computed without a grid - into any sheet:

<!-- doc-check: SpreadsheetSheet& data; SpreadsheetSheet& report; -->
```cpp
SpreadsheetPivotTable pivot = MakeSpreadsheetPivot(data, CellRange(0, 0, 40, 3));
pivot.rowFields.push_back(PivotField{1});
pivot.valueFields.push_back(PivotValueField{3, PivotSummary::Average});
PivotOutput out;
if (ComputeSpreadsheetPivot(pivot, data, out)) {
    for (const PivotOutputCell& cell : out.cells) {
        // cell.row, cell.col from the target; cell.kind, cell.text or cell.number
    }
}
pivot.target = CellAddress(0, 0);
RefreshSpreadsheetPivot(pivot, report, [&data](const std::string&) { return &data; });
```

| Format | How a pivot is kept |
|---|---|
| .xlsx | `xl/pivotCache/pivotCacheDefinitionN.xml` (the source as a `worksheetSource`, a `cacheField` per column with its distinct values and, for a grouped field, its `fieldGroup` / `rangePr`), `pivotCacheRecordsN.xml` (each source row as indexes into them) and `xl/pivotTables/pivotTableN.xml` (the `location`, a `pivotField` per column with its axis, items, hidden items, order and subtotal, `rowFields`, `colFields`, `pageFields`, `dataFields` with `subtotal` and `showDataAs`); the workbook lists the caches in `<pivotCaches>`, the worksheet relates to its tables. The cache says `refreshOnLoad`, so Excel computes the table again when it opens it; the pivot's cells are in the sheet for any program that does not |
| .ods | a `table:data-pilot-table` in the workbook's `table:data-pilot-tables`: `table:target-range-address`, `table:grand-total`, a `table:source-cell-range` and a `table:data-pilot-field` per field (`table:orientation` row, column, page or data, `table:function`, `table:data-pilot-level` with its subtotals, hidden `table:data-pilot-member`s and sort order, `table:data-pilot-groups` for a grouping, `table:data-pilot-field-reference` for a share, `table:selected-page` for a filter of one item) |

Reading takes either back into the model; a pivot made elsewhere with
something the model cannot represent - a calculated field, a grouping that
adds fields (Excel's *Years* beside *Months*), a source outside the workbook,
a value shown as a difference or a running total - keeps the cells the file
has, is not refreshed, and says why in `unsupportedReason`.

## Copy and paste with documents and slides

`Copy()` puts the selected cells on the system clipboard as an HTML table and
tab-separated text: a document (`UltraCanvasRichTextEdit`) pastes them as a
table, a slide (`UltraCanvasSlideEdit`) as a table shape. With a chart
selected (`SelectChart`), `Copy()` and `Cut()` take the chart instead: it is
kept on the office clipboard (`CopyChartToClipboard`,
`UltraCanvasOfficeClipboard.h`) and pastes into a document or onto a slide as
a chart holding a static copy of its data, while other programs get a picture
of it (HTML) and its data as text.

```cpp
grid->SelectChart(0);
grid->Copy();                                   // the chart, not the cells
RichChart chart;
int width = 0, height = 0;
bool held = GetClipboardChart(chart, width, height);   // true until something else is copied
```

## Accessibility

The grid is a table to a screen reader, named by its sheet. Its rows and
cells are parts, and it answers as a table (`GetAccessibleTableInterface()`):
a cell is named by its address and the value it shows ("B3 42"), the active
cell is the focused cell and the grid's value text, and a move of it or of the
selection is announced (`SelectionChanged`, with the cell as the event's
`part`). See
[UltraCanvasAccessibility](UltraCanvasAccessibility.md#parts-an-element-draws-itself).

```cpp
IAccessibleTable* table = grid->GetAccessibleTableInterface();
std::string cell = table->GetCell(2, 1).name;   // "B3 42"
```

## See Also

- [`Apps/DemoApp/UltraCanvasSpreadsheetExamples.cpp`](../../Apps/DemoApp/UltraCanvasSpreadsheetExamples.cpp) - Full working demo (sample data, Open/Import/Save flows)
- [`include/UltraCanvasSpreadsheet.h`](../../UltraCanvas/include/UltraCanvasSpreadsheet.h) - Main widget element
- [`include/UltraCanvasSpreadsheetSheet.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetSheet.h) - `SpreadsheetSheet` worksheet API
- [`include/UltraCanvasSpreadsheetCell.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetCell.h) - `SpreadsheetCell` value and formatting API
- [`include/UltraCanvasSpreadsheetTypes.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetTypes.h) - Addresses, ranges, styles, number formats, enums
- [`include/UltraCanvasSpreadsheetFormatMenu.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetFormatMenu.h) - Cell formatting menu and number-format presets
- [`include/UltraCanvasSpreadsheetMetrics.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetMetrics.h) - Document length conversion and content-width estimation
- [`include/UltraCanvasSpreadsheetFormula.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetFormula.h) - Formula parser/evaluator engine
- [`include/UltraCanvasSpreadsheetPrint.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetPrint.h) - A sheet's pages for PDF and printers
- [`include/UltraCanvasSpreadsheetChart.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetChart.h) - Charts on a sheet, anchored to cells, their series ranges of cells
- [`include/UltraCanvasSpreadsheetPicture.h`](../../UltraCanvas/include/UltraCanvasSpreadsheetPicture.h) - Pictures on a sheet, anchored to cells, drawn, kept in .xlsx and .ods

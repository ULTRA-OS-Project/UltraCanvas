// core/UltraCanvasSpreadsheet.cpp
// Main spreadsheet UI component implementation
// Version: 1.20.0 - the grid's colours from the theme (SpreadsheetStyle::FromTheme): the page, headers, bars,
//                   tabs, scrollbars and editor; a cell's own colours fitted to a dark page and kept readable
// Version: 1.19.0 - pictures: drawn above the cells and under the charts, handled after them; Copy, Cut
//                   and Paste of a selected picture (an image on the clipboard)
// Version: 1.18.0 - an entry's words go to the spell checker for correction; F7, the context-menu key and
//                  Shift+F10 open the cell's menu
// Version: 1.17.0 - the sort warning is only for formulas that read other rows: the others stay right
// Version: 1.16.0 - the values of a row over its fills and gridlines, text over the empty cells beside it;
//                  the edit shown in the cell; cut cells pale; Delete keeps the formats; a letter of any
//                  alphabet starts an entry; Escape ends a cut or copy; the headers' own menus, a drag
//                  or Shift+click over the headers selects several; the help for formulas moved to
//                  UltraCanvasSpreadsheetFormulaEntry.cpp
// Version: 1.15.2 - the sort warning in whole translated sentences (TrN, Tr)
// Version: 1.15.1 - a screen reader asking a long sheet's far rows for their boxes no longer walks every row
// Version: 1.15.0 - the stock selection blue drawn as the theme's accent
// Version: 1.14.0 - pivot tables: their cells read-only (typing, pasting, cutting, a double-click drills
//                   in or opens the field list), refreshed when their source changes, before drawing
// Version: 1.13.0 - Ctrl+Shift+Enter enters a formula as a legacy array formula over the selection
// Version: 1.12.0 - a table to assistive technology (AccessibleGrid); Copy / Cut a selected chart onto the
//                   office clipboard; another program's HTML table read by ClipboardTableFromHtml
// Version: 1.11.0 - conditional formats, comments (a red corner) and links (blue, underlined) drawn by PaintCell;
//                   a comment or link shown while the pointer rests on its cell; Ctrl+click opens a link
// Version: 1.10.0 - charts drawn over the cells and taking the pointer first (UltraCanvasSpreadsheetChart.cpp)
// Version: 1.9.0 - the system clipboard: text and an HTML table out, another program's table or text in; a paste is an undo step
// Version: 1.8.0 - a keyboard move selects the cell it lands on, not only the active cell; Shift+arrow extends the range
// Version: 1.7.0 - every change a sheet reports reaches the formula engine; Paste recalculates
// Version: 1.6.0 - data validation on a typed entry (dialog or onValidationFailed), the list rule's arrow
//                  and Alt+Down; a typed plain value is an undo step and fires onCellChange
// Version: 1.5.0 - a cell set to the Top vertical alignment draws at the top of its row
// Version: 1.4.0 - every line of text (cells, headers, formula bar, tabs) is centred
//                 on its capitals rather than its line box
// Version: 1.3.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include <stdexcept>
#include "UltraCanvasApplication.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasCSVImport.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasOfficeClipboard.h"
#include "UltraCanvasSpreadsheetChart.h"
#include "UltraCanvasSpreadsheetPicture.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <charconv>
#include <functional>
#include <cmath>
#include <set>

namespace UltraCanvas {

namespace {
// The font of the grid's own text: the formula bar, the headers and the tabs.
FontStyle ChromeFont() {
    FontStyle font;
    font.fontFamily = "Arial";
    font.fontSize = 11;
    return font;
}
} // namespace

// ============================================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================================

UltraCanvasSpreadsheet::UltraCanvasSpreadsheet()
    : UltraCanvasContainer("spreadsheet")
{
    formulaEngine_ = std::make_unique<SpreadsheetFormulaEngine>();
    formulaEngine_->SetSpreadsheet(this);
    InitializeDefaultSheet();
    ApplyThemeIfFollowing();
}

UltraCanvasSpreadsheet::UltraCanvasSpreadsheet(
    const std::string& id,
    float x, float y, float width, float height)
    : UltraCanvasContainer(id, x, y, width, height)
{
    formulaEngine_ = std::make_unique<SpreadsheetFormulaEngine>();
    formulaEngine_->SetSpreadsheet(this);
    InitializeDefaultSheet();
    UpdateLayout();
    ApplyThemeIfFollowing();
}

// ============================================================================
// THE THEME
// ============================================================================

SpreadsheetStyle SpreadsheetStyle::FromTheme(const UltraCanvasTheme& theme) {
    SpreadsheetStyle s;
    const ThemeRoles& r = theme.roles;
    // The sheet is the lighter of the well and the panel, as the rich text
    // edit's paper is: white in the light theme. The headers and the tab strip
    // are the ground, a step darker than it in either theme.
    const bool wellLighter = UltraCanvasTheme::Luminance(r.well) > UltraCanvasTheme::Luminance(r.panel);
    s.pageColor = theme.Role("spreadsheet.page", wellLighter ? r.well : r.panel);
    s.textColor = r.ink;
    // Between the hairline, which is lost among many cells, and the border.
    s.gridlineColor = r.line.Blend(r.lineStrong, 0.25f);
    s.headerBackgroundColor = r.ground;
    s.headerTextColor = r.ink;
    s.activeHeaderColor = r.accent;
    s.activeHeaderTextColor = r.onAccent;
    s.selectionColor = r.accent.WithAlpha(40);
    s.selectionBorderColor = r.accent;
    s.frozenPaneLineColor = r.lineStrong;
    s.sheetTabActiveColor = s.pageColor;
    s.sheetTabInactiveColor = r.ground.Blend(Colors::Black, 0.04f);
    s.formulaBarBackgroundColor = s.pageColor;
    s.controlBorderColor = r.lineStrong;
    s.disabledColor = r.ground.Blend(r.ink, 0.21f);
    const ScrollbarStyle bar = ScrollbarStyle::FromTheme(theme, ScrollbarStyle::Default());
    s.scrollbarTrackColor = bar.trackColor;
    s.scrollbarThumbColor = bar.thumbColor;
    s.hintBackgroundColor = theme.highContrast ? r.raised : theme.ForThisLook(s.hintBackgroundColor);
    s.hintMutedColor = r.inkMuted;
    s.hintArgumentColor = theme.ForThisLook(s.hintArgumentColor);
    for (int step = 0; step < 8 && UltraCanvasTheme::Contrast(s.hintArgumentColor, s.hintBackgroundColor) < 4.5; ++step)
        s.hintArgumentColor = s.hintArgumentColor.Blend(r.ink, 0.15f);
    return s;
}

void UltraCanvasSpreadsheet::SetStyle(const SpreadsheetStyle& style) {
    StyleSetByHand();
    style_ = style;
    if (cellEditor) StyleCellEditor();
    Invalidate();
}

void UltraCanvasSpreadsheet::ApplyTheme(const UltraCanvasTheme& theme) {
    UltraCanvasContainer::ApplyTheme(theme);
    SetStyle(SpreadsheetStyle::FromTheme(theme));
}


// ============================================================================
// UIELEMENT INTERFACE - RENDER
// ============================================================================

// Declared in UltraCanvasSpreadsheet.h. Restores the context's font state
// after measuring so callers can use it mid-render.
CellTextMeasureFn MakeSpreadsheetTextMeasurer(IRenderContext* ctx) {
    if (!ctx) return nullptr;
    return [ctx](const std::string& text, const CellFont& font) {
        ctx->PushState();
        ctx->SetFontFace(font.family.empty() ? "Arial" : font.family,
                         font.bold ? FontWeight::Bold : FontWeight::Normal,
                         font.italic ? FontSlant::Italic : FontSlant::Normal);
        ctx->SetFontSize(font.size > 0.0f ? font.size : 11.0f);
        int width = ctx->GetTextLineWidth(text);
        ctx->PopState();
        return width;
    };
}

void UltraCanvasSpreadsheet::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    if (!ctx) return;
    // The pivots whose sources changed write their cells before they are drawn.
    if (!pivotSourcesChanged_.empty()) RefreshChangedPivotTables();

    // A file loaded before the grid was on a window left its unsized columns
    // waiting for real font metrics; this is the first moment we have them.
    if (autoFitPending_) {
        autoFitPending_ = false;
        CellTextMeasureFn measure = MakeSpreadsheetTextMeasurer(ctx);
        for (auto& sheet : sheets_) {
            if (sheet) sheet->AutoFitUnsizedColumns(measure);
        }
    }

    // Changes the engine was told about and nobody recalculated yet (an
    // application writing into a sheet directly): before they are drawn.
    if (formulaEngine_ && formulaEngine_->HasPendingChanges()) formulaEngine_->Recalculate();

    if (IsEditing()) {
        UpdateFormulaHelp();   // the missing arguments behind the text as it is now
        MeasureEditText(ctx);
    }
    QueueVisibleSpellChecks();

    ctx->PushState();

    // Clear background
    ctx->SetFillPaint(style_.pageColor);
    ctx->FillRectangle(Rect2Df(0, 0, GetWidth(), GetHeight()));

    // Render components in order
    if (showFormulaBar_) {
        RenderFormulaBar(ctx);
    }

    RenderCornerHeader(ctx);

    if (showColumnHeaders_) {
        RenderColumnHeaders(ctx);
    }

    if (showRowHeaders_) {
        RenderRowHeaders(ctx);
    }

    RenderCells(ctx);
    RenderSelection(ctx);
    RenderFormulaRangeHighlights(ctx);
    RenderPictures(ctx);   // over the cells (UltraCanvasSpreadsheetPicture.cpp)
    RenderCharts(ctx);     // and over them (UltraCanvasSpreadsheetChart.cpp)
    RenderPictureSelection(ctx);   // the selected picture's handles over both

    if (HasFrozenPanes()) {
        RenderFreezeLines(ctx);
    }

    if (HasClipboardData()) {
        RenderClipboardIndicator(ctx);
    }

    if (IsEditing()) {
        RenderCellEditor(ctx);
    }

    RenderAutoFillHandle(ctx);
    RenderValidationListButton(ctx);

    if (showSheetTabs_) {
        RenderSheetTabs(ctx);
    }

    if (showScrollbars_) {
        RenderScrollbars(ctx);
    }

    // Over everything else: it may reach across the headers and the grid.
    if (IsEditing()) {
        RenderFunctionHint(ctx);
    }

    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderFormulaBar(IRenderContext* ctx) {
    // Formula bar background
    ctx->SetFillPaint(style_.formulaBarBackgroundColor);
    ctx->FillRectangle(Rect2Df(formulaBarBounds_.x, formulaBarBounds_.y,
                  formulaBarBounds_.width, formulaBarBounds_.height));

    // Border
    ctx->SetStrokePaint(style_.gridlineColor);
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRectangle(Rect2Df(formulaBarBounds_.x, formulaBarBounds_.y,
                  formulaBarBounds_.width, formulaBarBounds_.height));

    // Cell address box (Name Box)
    int nameBoxWidth = 80;
    ctx->SetFillPaint(style_.pageColor);
    ctx->FillRectangle(Rect2Df(formulaBarBounds_.x + 2, formulaBarBounds_.y + 2,
                  nameBoxWidth, formulaBarBounds_.height - 4));
    ctx->DrawRectangle(Rect2Df(formulaBarBounds_.x + 2, formulaBarBounds_.y + 2,
                  nameBoxWidth, formulaBarBounds_.height - 4));

    // Active cell address
    CellAddress active = GetActiveCell();
    ctx->SetTextPaint(style_.textColor);
    // Every line of text in the grid is centred on its capitals
    // (TextTopCentredOnCaps), as a button's caption is: centring the line box
    // instead puts the text wherever the font's ascent and descent put it,
    // which on Windows was low enough to cut the descenders off.
    const FontStyle chromeFont = ChromeFont();
    ctx->SetFontStyle(chromeFont);
    const Rect2Dd barRow(formulaBarBounds_.x, formulaBarBounds_.y, formulaBarBounds_.width, formulaBarBounds_.height);
    const int barTextY = ctx->TextTopCentredOnCaps(barRow, chromeFont);
    std::string addrText = active.ToString();
    ctx->DrawText(addrText, Point2Df(formulaBarBounds_.x + 6, barTextY));

    // The "fx" button that opens the function menu
    const Rect2Di fx = FunctionMenuButtonRect();
    if (fx.width > 0) {
        ctx->SetFillPaint(style_.headerBackgroundColor);
        ctx->FillRectangle(Rect2Df(fx.x, fx.y, fx.width, fx.height));
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->DrawRectangle(Rect2Df(fx.x, fx.y, fx.width, fx.height));
        FontStyle fxFont;
        fxFont.fontFamily = "Times New Roman";
        fxFont.fontSize = 13;
        fxFont.fontWeight = FontWeight::Bold;
        fxFont.fontSlant = FontSlant::Italic;
        ctx->SetFontStyle(fxFont);
        const std::string fxLabel = "fx";
        const int arrowW = 7;
        const int labelW = ctx->GetTextLineWidth(fxLabel);
        const int startX = fx.x + (fx.width - labelW - arrowW - 3) / 2;
        ctx->SetTextPaint(style_.headerTextColor);
        ctx->DrawText(fxLabel, Point2Df(startX, ctx->TextTopCentredOnCaps(Rect2Dd(fx.x, fx.y, fx.width, fx.height), fxFont)));
        const double ax = startX + labelW + 3, ay = fx.y + fx.height * 0.5 - 1.5;
        ctx->SetFillPaint(style_.headerTextColor);
        ctx->FillLinePath(std::vector<Point2Dd>{ Point2Dd(ax, ay), Point2Dd(ax + arrowW, ay),
                                                 Point2Dd(ax + arrowW / 2.0, ay + 4) });
        ctx->SetFontStyle(chromeFont);
    }

    // Formula/value text
    int textX = formulaBarBounds_.x + nameBoxWidth + 10;
    std::string displayText = editBuffer_;
    if (!IsEditing()) {
        if (auto* cell = GetCellIfExists(active.row, active.col)) {
            displayText = cell->GetEditText();   // what editing it opens with
        } else {
            displayText = "";
        }
    }

    const int textRight = fx.width > 0 ? fx.x - 4 : formulaBarBounds_.x + formulaBarBounds_.width - 4;
    ctx->PushState();
    ctx->ClipRect(Rect2Df(textX, formulaBarBounds_.y, static_cast<float>(std::max(0, textRight - textX)), formulaBarBounds_.height));
    // Being edited here, the editor draws the text itself; drawn as well, the
    // two copies sat a few pixels apart and read as "==SUM(...)".
    if (!(editMode_ == SpreadsheetEditMode::Editing && cellEditor)) {
        ctx->SetTextPaint(style_.textColor);
        ctx->DrawText(displayText, Point2Df(textX, barTextY));
    }
    ctx->PopState();
}

Rect2Di UltraCanvasSpreadsheet::FunctionMenuButtonRect() const {
    if (!showFormulaBar_ || !functionMenuEnabled_) return Rect2Di(0, 0, 0, 0);
    const int width = 36;
    return Rect2Di(formulaBarBounds_.x + formulaBarBounds_.width - width - 2,
                   formulaBarBounds_.y + 2, width, std::max(0, static_cast<int>(formulaBarBounds_.height) - 4));
}

void UltraCanvasSpreadsheet::RenderCornerHeader(IRenderContext* ctx) {
    if (!showRowHeaders_ || !showColumnHeaders_) return;
    
    int x = gridBounds_.x;
    int y = gridBounds_.y;
    int w = SpreadsheetLimits::RowHeaderWidth;
    int h = SpreadsheetLimits::HeaderRowHeight;
    
    ctx->SetFillPaint(style_.headerBackgroundColor);
    ctx->FillRectangle(Rect2Df(x, y, w, h));

    ctx->SetStrokePaint(style_.gridlineColor);
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRectangle(Rect2Df(x, y, w, h));
}

void UltraCanvasSpreadsheet::RenderColumnHeaders(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    int headerY = gridBounds_.y;
    int headerHeight = SpreadsheetLimits::HeaderRowHeight;
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    
    CellRange visible = GetVisibleRange();
    const auto& selection = sheet->GetSelection();

    // A selected block of rows gets a sort button in each of its column headers.
    CellRange sortRange;
    const bool sortable = GetHeaderSortableRange(sortRange);
    const int sortedColumn = GetHeaderSortColumn();
    
    // The last column is usually only partly in view: clip its header at the
    // grid's right edge, as the cells below it are, instead of letting it run
    // under the vertical scrollbar.
    ctx->PushState();
    ctx->ClipRect(Rect2Df(startX, headerY, gridBounds_.x + gridBounds_.width - startX, headerHeight));

    int x = startX;
    for (int col = visible.start.col; col <= visible.end.col && x < gridBounds_.x + gridBounds_.width; ++col) {
        if (sheet->IsColumnHidden(col)) continue;
        
        int colWidth = sheet->GetColumnWidth(col);
        
        // Highlight if column is in selection
        bool isSelected = false;
        for (const auto& sel : selection.selections) {
            if (col >= sel.start.col && col <= sel.end.col) {
                isSelected = true;
                break;
            }
        }
        
        // Background
        ctx->SetFillPaint(isSelected ? UltraCanvasTheme::Accented(style_.activeHeaderColor) : style_.headerBackgroundColor);
        ctx->FillRectangle(Rect2Df(x, headerY, colWidth, headerHeight));

        // Border
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Df(x, headerY, colWidth, headerHeight));

        // Column letter
        ctx->SetTextPaint(isSelected ? style_.activeHeaderTextColor : style_.headerTextColor);
        const FontStyle headerFont = ChromeFont();
        ctx->SetFontStyle(headerFont);
        std::string colName = CellAddress::ColumnToLetter(col);
        int textWidth = ctx->GetTextLineWidth(colName);
        ctx->DrawText(colName, Point2Df(x + (colWidth - textWidth) / 2,
                      ctx->TextTopCentredOnCaps(Rect2Dd(x, headerY, colWidth, headerHeight), headerFont)));

        if (sortable && col >= sortRange.start.col && col <= sortRange.end.col) {
            Rect2Di button = GetHeaderSortButtonRect(x, colWidth);
            if (button.width > 0) {
                RenderHeaderSortButton(ctx, button, col == sortedColumn, headerSortAscending_,
                                       isSelected ? style_.activeHeaderTextColor : style_.headerTextColor);
            }
        }

        x += colWidth;
    }
    ctx->PopState();
}

void UltraCanvasSpreadsheet::RequestSortSelectionByColumn(int column, SortOrder order) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const CellRange range = GetSelection();
    const int formulas = sortFormulaWarningEnabled_ ? sheet->CountFormulasReadingOtherRows(range) : 0;
    if (formulas == 0) {
        SortSelectionByColumn(column, order);
        return;
    }

    // Whole sentences, the count in the language's plural form, the block as {0}
    const std::string message =
        LocalisationDetail::Substitute(TrN("The selected block {0} contains {n} formula that reads cells of other rows.",
                                           "The selected block {0} contains {n} formulas that read cells of other rows.",
                                           static_cast<long long>(formulas)),
                                       {range.ToString()}) +
        "\n\n" +
        Tr("Sorting moves a formula with its row and adjusts its references: =D3/C3 stays "
           "right. A formula such as =E2+D3 reads the row above its new place, "
           "which holds other data after sorting, so its result may change.") +
        "\n\n" + Tr("Click OK to sort anyway, or Cancel to leave the block as it is.");

    // The dialog may outlive this element, so the callback holds it weakly,
    // and it sorts only if the same block is still selected on OK.
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    UltraCanvasDialogManager::ShowMessage(message, Tr("Sort selection"), DialogType::Warning,
        DialogButtons::OKCancel,
        [weakSelf, range, column, order](DialogResult result) {
            if (result != DialogResult::OK) return;
            auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (!self || !(self->GetSelection() == range)) return;
            self->SortSelectionByColumn(column, order);
        },
        GetWindow());
}

Rect2Di UltraCanvasSpreadsheet::GetHeaderSortButtonRect(int colX, int colWidth) const {
    const int size = 14;
    // Leave the column letter room in the middle and keep clear of the
    // resize grip on the right-hand border.
    if (colWidth < 2 * size + 16) return Rect2Di(0, 0, 0, 0);
    const int headerHeight = SpreadsheetLimits::HeaderRowHeight;
    return Rect2Di(colX + colWidth - size - 6,
                   static_cast<int>(gridBounds_.y) + (headerHeight - size) / 2, size, size);
}

// The button is geometry, like the ListView's sort indicator: an outline with
// both directions offered while the block is unsorted, and a single filled
// triangle (apex up ascending, apex down descending) once it has been sorted
// by this column.
void UltraCanvasSpreadsheet::RenderHeaderSortButton(IRenderContext* ctx, const Rect2Di& button,
                                                    bool sorted, bool ascending, const Color& color) {
    ctx->SetStrokePaint(Color(color.r, color.g, color.b, 140));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRoundedRectangle(Rect2Dd(button.x + 0.5, button.y + 0.5, button.width - 1, button.height - 1), 2.0);

    const double cx = button.x + button.width * 0.5;
    const double cy = button.y + button.height * 0.5;
    auto up = [&](double top, double w, double h) {
        return std::vector<Point2Dd>{ Point2Dd(cx, top), Point2Dd(cx + w / 2, top + h), Point2Dd(cx - w / 2, top + h) };
    };
    auto down = [&](double top, double w, double h) {
        return std::vector<Point2Dd>{ Point2Dd(cx - w / 2, top), Point2Dd(cx + w / 2, top), Point2Dd(cx, top + h) };
    };

    if (sorted) {
        ctx->SetFillPaint(color);
        ctx->FillLinePath(ascending ? up(cy - 2.5, 8, 5) : down(cy - 2.5, 8, 5));
    } else {
        ctx->SetFillPaint(Color(color.r, color.g, color.b, 190));
        ctx->FillLinePath(up(cy - 5, 6, 3.5));
        ctx->FillLinePath(down(cy + 1.5, 6, 3.5));
    }
}

void UltraCanvasSpreadsheet::RenderRowHeaders(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    int headerX = gridBounds_.x;
    int headerWidth = SpreadsheetLimits::RowHeaderWidth;
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    CellRange visible = GetVisibleRange();
    const auto& selection = sheet->GetSelection();
    
    // The last row is usually only partly in view: clip its header at the
    // grid's bottom edge so it is cut off in step with its cells, instead of
    // being drawn whole across the horizontal scrollbar's row.
    ctx->PushState();
    ctx->ClipRect(Rect2Df(headerX, startY, headerWidth, gridBounds_.y + gridBounds_.height - startY));

    int y = startY;
    for (int row = visible.start.row; row <= visible.end.row && y < gridBounds_.y + gridBounds_.height; ++row) {
        if (sheet->IsRowHidden(row)) continue;
        
        int rowHeight = sheet->GetRowHeight(row);
        
        // Highlight if row is in selection
        bool isSelected = false;
        for (const auto& sel : selection.selections) {
            if (row >= sel.start.row && row <= sel.end.row) {
                isSelected = true;
                break;
            }
        }
        
        // Background
        ctx->SetFillPaint(isSelected ? UltraCanvasTheme::Accented(style_.activeHeaderColor) : style_.headerBackgroundColor);
        ctx->FillRectangle(Rect2Df(headerX, y, headerWidth, rowHeight));

        // Border
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Df(headerX, y, headerWidth, rowHeight));

        // Row number
        ctx->SetTextPaint(isSelected ? style_.activeHeaderTextColor : style_.headerTextColor);
        const FontStyle headerFont = ChromeFont();
        ctx->SetFontStyle(headerFont);
        std::string rowNum = std::to_string(row + 1);
        int textWidth = ctx->GetTextLineWidth(rowNum);
        ctx->DrawText(rowNum, Point2Df(headerX + (headerWidth - textWidth) / 2,
                      ctx->TextTopCentredOnCaps(Rect2Dd(headerX, y, headerWidth, rowHeight), headerFont)));

        y += rowHeight;
    }
    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderCells(IRenderContext* ctx) {
    overflowingTexts_.clear();
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange visible = GetVisibleRange();
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    // Clip to cell area
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());

    // The visible rows and columns and where they start; hidden ones left out.
    struct Line { int index; int at; int size; };
    std::vector<Line> rows, cols;
    for (int row = visible.start.row, y = startY; row <= visible.end.row; ++row) {
        if (sheet->IsRowHidden(row)) continue;
        rows.push_back({ row, y, sheet->GetRowHeight(row) });
        y += rows.back().size;
    }
    for (int col = visible.start.col, x = startX; col <= visible.end.col; ++col) {
        if (sheet->IsColumnHidden(col)) continue;
        cols.push_back({ col, x, sheet->GetColumnWidth(col) });
        x += cols.back().size;
    }

    // The cells, a merged block as one; the ones it covers are left out.
    struct Cell { int row; int col; Rect2Di bounds; };
    std::vector<Cell> cells;
    cells.reserve(rows.size() * cols.size());
    // Gridlines with nothing drawn on them: inside a merged block, and where
    // a text runs over the line. (row, col): the line right of / under the cell.
    std::set<std::pair<int, int>> openRight, openBelow;
    for (const Line& row : rows) {
        for (const Line& col : cols) {
            Cell cell{ row.index, col.index, Rect2Di(col.at, row.at, col.size, row.size) };
            if (const MergedCell* merge = sheet->GetMergedCell(row.index, col.index)) {
                if (col.index < merge->range.end.col) openRight.insert({ row.index, col.index });
                if (row.index < merge->range.end.row) openBelow.insert({ row.index, col.index });
                if (!merge->IsTopLeft(row.index, col.index)) continue;
                const Rect2Di whole = sheet->GetCellBounds(row.index, col.index);
                cell.bounds.width = whole.width;
                cell.bounds.height = whole.height;
            }
            cells.push_back(cell);
        }
    }

    // First every fill, then the gridlines, then the values: a text that runs
    // over its neighbours lies over both.
    CellPaintOptions fills = SheetPaintOptions();
    fills.content = false;
    const bool inCell = editMode_ == SpreadsheetEditMode::InCellEditing;
    for (const Cell& cell : cells) {
        if (inCell && cell.row == editingCell_.row && cell.col == editingCell_.col) continue;
        PaintCell(ctx, *sheet, cell.row, cell.col, cell.bounds, fills);
    }

    auto note = [&](int row, int col, const Rect2Di& bounds) {
        if (IsEditing() && row == editingCell_.row && col == editingCell_.col) return;
        const CellTextOverflow over = GetCellTextOverflow(ctx, *sheet, row, col, bounds.width);
        if (!over.Any()) return;
        overflowingTexts_.push_back({ row, col, over.firstCol, over.lastCol, bounds });
        for (int c = over.firstCol; c < over.lastCol; ++c) openRight.insert({ row, c });
    };
    for (const Cell& cell : cells) note(cell.row, cell.col, cell.bounds);
    // A text whose cell is scrolled out of view may still reach into it. The
    // search goes as far as any text does, a few screens.
    constexpr int kReach = 4000;
    if (!cols.empty()) {
        for (const Line& row : rows) {
            for (int col = visible.start.col - 1, x = startX; col >= 0 && x > startX - kReach; --col) {
                if (sheet->IsColumnHidden(col)) continue;
                const int width = sheet->GetColumnWidth(col);
                x -= width;
                const SpreadsheetCell* cell = sheet->GetCellIfExists(row.index, col);
                if (!cell || cell->IsEmpty()) continue;
                note(row.index, col, Rect2Di(x, row.at, width, row.size));
                break;
            }
            for (int col = visible.end.col + 1, x = cols.back().at + cols.back().size;
                 col < SpreadsheetLimits::MaxColumns && x < startX + gridBounds_.width + kReach; ++col) {
                if (sheet->IsColumnHidden(col)) continue;
                const int width = sheet->GetColumnWidth(col);
                const SpreadsheetCell* cell = sheet->GetCellIfExists(row.index, col);
                if (cell && !cell->IsEmpty()) {
                    note(row.index, col, Rect2Di(x, row.at, width, row.size));
                    break;
                }
                x += width;
            }
        }
    }
    
    // Draw gridlines
    if (showGridlines_) {
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);

        // A line in one piece, or in as many as it is open in between. `open`
        // tells whether cell i along the line has it open.
        auto line = [&](const std::vector<Line>& along, bool vertical, int at, int end, auto&& open) {
            const int begin = vertical ? startY : startX;
            int from = begin;
            auto draw = [&](int to) {
                if (to <= from) return;
                if (vertical) ctx->DrawLine(Point2Df(at, from), Point2Df(at, to));
                else          ctx->DrawLine(Point2Df(from, at), Point2Df(to, at));
            };
            for (const Line& cell : along) {
                if (!open(cell.index)) continue;
                draw(cell.at);
                from = cell.at + cell.size;
            }
            draw(end);
        };
        const int bottom = startY + static_cast<int>(gridBounds_.height);
        const int right = startX + static_cast<int>(gridBounds_.width);
        auto never = [](int) { return false; };
        line(rows, true, startX, bottom, never);
        for (const Line& col : cols) {
            line(rows, true, col.at + col.size, bottom,
                 [&](int row) { return !openRight.empty() && openRight.count({ row, col.index }) > 0; });
        }
        line(cols, false, startY, right, never);
        for (const Line& row : rows) {
            line(cols, false, row.at + row.size, right,
                 [&](int col) { return !openBelow.empty() && openBelow.count({ row.index, col }) > 0; });
        }
    }

    // The values, and the texts that come in from outside the view.
    for (const Cell& cell : cells) RenderCell(ctx, cell.row, cell.col, cell.bounds);
    for (const OverflowingText& text : overflowingTexts_) {
        if (text.col < visible.start.col || text.col > visible.end.col) RenderCell(ctx, text.row, text.col, text.bounds);
    }

    ctx->PopState();
}

UltraCanvasSpreadsheet::CellPaintOptions UltraCanvasSpreadsheet::SheetPaintOptions() const {
    CellPaintOptions options;
    options.page = style_.pageColor;
    options.ink = style_.textColor;
    return options;
}

void UltraCanvasSpreadsheet::RenderCell(IRenderContext* ctx, int row, int col, const Rect2Di& bounds) {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellPaintOptions options = SheetPaintOptions();
    options.background = false;
    if (IsEditing() && row == editingCell_.row && col == editingCell_.col) {
        // In-cell editing: the live text and caret belong to the editor child,
        // drawn by RenderCellEditor once the grid is done (so it sits on top).
        if (editMode_ == SpreadsheetEditMode::InCellEditing) return;
        // Typed into the formula bar, the cell shows the text as it is typed.
        options.text = editBuffer_;
        PaintCell(ctx, *sheet, row, col, bounds, options);
        return;
    }
    const CellTextOverflow over = GetCellTextOverflow(ctx, *sheet, row, col, bounds.width);
    options.overflowLeft = over.left;
    options.overflowRight = over.right;
    options.faded = IsCutCell(row, col);
    options.misspelled = MisspelledWords(row, col);
    std::vector<Rect2Df> marks;
    options.misspelledAt = &marks;
    PaintCell(ctx, *sheet, row, col, bounds, options);
    if (!marks.empty()) NoteSpellMarks(row, col, std::move(marks));
}

bool UltraCanvasSpreadsheet::IsCutCell(int row, int col) const {
    if (clipboardOp_ != ClipboardOperation::Cut || !clipboardRange_.Contains(row, col)) return false;
    const SpreadsheetSheet* sheet = GetActiveSheet();
    return sheet && sheet->GetName() == clipboardSheetName_;
}

namespace {

// The font a cell's value is drawn in.
FontStyle FontOfCell(const CellStyle& style) {
    FontStyle font;
    font.fontFamily = style.font.family.empty() ? "Arial" : style.font.family;
    font.fontSize = style.font.size;
    font.fontWeight = style.font.bold ? FontWeight::Bold : FontWeight::Normal;
    font.fontSlant = style.font.italic ? FontSlant::Italic : FontSlant::Normal;
    return font;
}

constexpr int kCellPadding = 3;   // between a cell's edge and its text

// A text colour a document states over `statedBehind` (its cell's fill, or the
// white of paper), as it is drawn over `behind`, that fill on this page. On a
// light page both are the document's and so is the text. On a dark one the
// text is fitted to the page as the fill was, but a colour of middle lightness
// - pure yellow, pure blue - hardly changes while black text on it turns
// white: the text then keeps at least the contrast it was given, up to the
// 4.5 : 1 of readable text - by its stated colour where that does it (black on
// yellow stays), or by going toward the ink or the page.
Color DocumentTextColor(const Color& stated, const Color& statedBehind, const Color& behind, const Color& page,
                        const Color& ink) {
    const Color fitted = AdaptDocumentColorToPage(stated, page, ink);
    if (fitted == stated && behind == statedBehind) return stated;
    const double wanted = std::min(4.5, UltraCanvasTheme::Contrast(stated, statedBehind));
    if (UltraCanvasTheme::Contrast(fitted, behind) >= wanted) return fitted;
    if (UltraCanvasTheme::Contrast(stated, behind) >= wanted) return stated;
    const Color end = UltraCanvasTheme::Contrast(ink, behind) >= UltraCanvasTheme::Contrast(page, behind) ? ink : page;
    for (float part = 0.1f; part < 1.0f; part += 0.1f) {
        const Color moved = fitted.Blend(end, part);
        if (UltraCanvasTheme::Contrast(moved, behind) >= wanted) return moved;
    }
    return end;
}

} // namespace

UltraCanvasSpreadsheet::CellTextOverflow UltraCanvasSpreadsheet::GetCellTextOverflow(
    IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col, int width) {
    CellTextOverflow over;
    over.firstCol = over.lastCol = col;
    const SpreadsheetCell* cell = sheet.GetCellIfExists(row, col);
    if (!ctx || !cell || cell->IsEmpty() || cell->GetValueType() != CellValueType::Text) return over;
    const std::string& text = cell->GetDisplayValue();
    if (text.empty() || text.find('\n') != std::string::npos) return over;
    if (sheet.IsCellMerged(row, col)) return over;
    CellStyle style = cell->GetStyle();
    // No text is wider than this: most cells need no measuring.
    if (text.size() * static_cast<size_t>(std::max(1.0f, style.font.size) * 1.8f) + 2 * kCellPadding <
        static_cast<size_t>(std::max(0, width))) {
        return over;
    }
    const ConditionalCellFormat conditional = sheet.GetConditionalFormatting(row, col);
    if (!conditional.showValue) return over;
    if (conditional.style) ApplyConditionalStyle(style, *conditional.style);
    if (style.wrapText || style.shrinkToFit || style.textRotation != 0) return over;
    if (style.hAlign != HorizontalAlignment::General && style.hAlign != HorizontalAlignment::Left &&
        style.hAlign != HorizontalAlignment::Center && style.hAlign != HorizontalAlignment::Right) {
        return over;
    }
    ctx->PushState();
    ctx->SetFontStyle(FontOfCell(style));
    const int needed = static_cast<int>(ctx->GetTextLineWidth(text)) + 2 * kCellPadding - width;
    ctx->PopState();
    if (needed <= 0) return over;

    // Over the empty cells one after the other, until the text fits or a cell
    // holds something.
    auto walk = [&](int step, int wanted, int& edge) {
        int room = 0;
        for (int c = col + step; c >= 0 && c < SpreadsheetLimits::MaxColumns && room < wanted; c += step) {
            if (sheet.IsColumnHidden(c)) continue;
            const SpreadsheetCell* neighbour = sheet.GetCellIfExists(row, c);
            if ((neighbour && !neighbour->IsEmpty()) || sheet.IsCellMerged(row, c)) break;
            room += sheet.GetColumnWidth(c);
            edge = c;
        }
        return std::min(room, wanted);
    };
    if (style.hAlign == HorizontalAlignment::Right) {
        over.left = walk(-1, needed, over.firstCol);
    } else if (style.hAlign == HorizontalAlignment::Center) {
        over.left = walk(-1, (needed + 1) / 2, over.firstCol);
        over.right = walk(1, (needed + 1) / 2, over.lastCol);
    } else {
        over.right = walk(1, needed, over.lastCol);
    }
    return over;
}

void UltraCanvasSpreadsheet::PaintCell(IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col,
                                       const Rect2Di& bounds) {
    PaintCell(ctx, sheet, row, col, bounds, CellPaintOptions());
}

void UltraCanvasSpreadsheet::PaintCell(IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col,
                                       const Rect2Di& bounds, const CellPaintOptions& options) {
    const SpreadsheetCell* cell = sheet.GetCellIfExists(row, col);

    // The conditional formats over the cell: a rule's style laid over the
    // cell's own, a colour scale's fill, a data bar.
    const ConditionalCellFormat conditional = sheet.GetConditionalFormatting(row, col);
    const bool styled = (cell && cell->HasCustomStyle()) || conditional.style.has_value();
    CellStyle style = (cell && cell->HasCustomStyle()) ? cell->GetStyle() : CellStyle();
    if (conditional.style) ApplyConditionalStyle(style, *conditional.style);

    // The cell's colours are stated for white paper; on a dark page they are
    // fitted to it.
    auto fitted = [&options](const Color& color) { return AdaptDocumentColorToPage(color, options.page, options.ink); };
    std::optional<Color> statedFill;
    if (conditional.fill) statedFill = *conditional.fill;
    else if (styled && style.fill.pattern != FillPattern::NoFill) statedFill = style.fill.foregroundColor;
    const Color behind = statedFill ? fitted(*statedFill) : options.page;

    // Cell background
    if (options.background && statedFill) {   // left out: drawn before, under the values of the whole row
        ctx->SetFillPaint(behind);
        ctx->FillRectangle(Rect2Df(bounds.x, bounds.y, bounds.width, bounds.height));
    }

    // A data bar from the left edge, as long as the value is far along the
    // rule's range, under the value.
    if (options.background && conditional.hasDataBar && bounds.width > 4 && bounds.height > 4) {
        const double room = bounds.width - 4.0;
        const double length = std::max(2.0, room * conditional.dataBarLength);
        const Color bar = fitted(conditional.dataBarColor);
        ctx->SetFillPaint(Color(bar.r, bar.g, bar.b, 170));
        ctx->FillRectangle(Rect2Dd(bounds.x + 2.0, bounds.y + 2.0, length, bounds.height - 4.0));
        ctx->SetStrokePaint(bar);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Dd(bounds.x + 2.5, bounds.y + 2.5, length - 1.0, bounds.height - 5.0));
    }
    if (!options.content) return;

    // Cell content
    const bool hasValue = cell && !cell->IsEmpty() && conditional.showValue;
    if (options.text ? !options.text->empty() : hasValue) {
        // Set font
        const FontStyle cellFont = FontOfCell(style);
        ctx->SetFontStyle(cellFont);
        // Negative values in a "red negatives" number format paint red, as in
        // the authoring application; otherwise the style's own font colour wins.
        // A link reads as one - blue and underlined - unless its cell has a
        // colour of its own.
        Color textColor = style.font.color;
        const bool link = !options.text && cell->HasHyperlink();
        if (link && textColor == Colors::Black) textColor = Color(5, 99, 193);
        if (!options.text) {
            if (const std::optional<Color> formatColor = cell->GetFormatColor()) textColor = *formatColor;
        }
        textColor = DocumentTextColor(textColor, statedFill.value_or(Colors::White), behind, options.page, options.ink);
        if (options.faded) {
            // Most of the way to what is behind it, so it is pale on a dark
            // fill as on a white one.
            auto towards = [](int from, int to) { return static_cast<uint8_t>(from + (to - from) * 62 / 100); };
            textColor = Color(towards(textColor.r, behind.r), towards(textColor.g, behind.g),
                              towards(textColor.b, behind.b), textColor.a);
        }
        ctx->SetTextPaint(textColor);

        // Get display text
        const std::string text = options.text ? *options.text : cell->GetDisplayValue();

        // Calculate text position based on alignment
        const int padding = kCellPadding;
        int textX = bounds.x + padding;
        // Vertical alignment: a cell set to Top starts at the top of its row.
        // Bottom - every cell's default, as in the spreadsheet formats, so
        // indistinguishable from one set to it - and Middle are centred, the
        // look of the rest of the interface. A value of several lines is
        // centred as a block.
        int textY;
        if (style.vAlign == VerticalAlignment::Top) {
            textY = bounds.y + 2;
        } else if (text.find('\n') == std::string::npos) {
            textY = ctx->TextTopCentredOnCaps(Rect2Dd(bounds.x, bounds.y, bounds.width, bounds.height), cellFont);
        } else {
            textY = bounds.y + (bounds.height - ctx->GetTextLineHeight(text)) / 2;
        }

        // Horizontal alignment
        const int textWidth = ctx->GetTextLineWidth(text);
        if (options.text) {
            // What is being typed starts at the left edge, whatever it will be.
        } else if (style.hAlign == HorizontalAlignment::Center) {
            textX = bounds.x + (bounds.width - textWidth) / 2;
        } else if (style.hAlign == HorizontalAlignment::Right) {
            textX = bounds.x + bounds.width - textWidth - padding;
        } else if (style.hAlign == HorizontalAlignment::General) {
            // Numbers and dates align right - a formula's too - text aligns left
            if (cell->IsNumeric() || cell->TryGetNumber()) {
                textX = bounds.x + bounds.width - textWidth - padding;
            }
        }

        // Clip text to the cell, and to the empty cells it may run over
        ctx->PushState();
        ctx->ClipRect(Rect2Df(bounds.x + 1 - options.overflowLeft, bounds.y + 1,
                              bounds.width - 2 + options.overflowLeft + options.overflowRight, bounds.height - 2));
        ctx->DrawText(text, Point2Df(textX, textY));
        if (!options.misspelled.empty() && text.find('\n') == std::string::npos) {
            const double lineHeight = ctx->GetTextLineHeight(text);
            const SpellCheckStyle mark = UltraCanvasSpellChecker::Instance().GetStyle();
            for (const auto& [at, length] : options.misspelled) {
                if (at + length > text.size()) continue;
                const Rect2Df word(textX + ctx->GetTextLineWidth(text.substr(0, at)), textY,
                                   ctx->GetTextLineWidth(text.substr(at, length)),
                                   std::min<double>(lineHeight, bounds.y + bounds.height - 4.0 - textY));
                SpellCheckRendering::DrawSpellErrorMark(ctx, word, mark);
                if (options.misspelledAt) options.misspelledAt->push_back(word);
            }
        }
        // Underline (a link's too) and strikethrough, along the first line.
        const bool underline = link || style.font.underline != UnderlineStyle::NoUnderline;
        if ((underline || style.font.strikethrough) && text.find('\n') == std::string::npos) {
            const double lineHeight = ctx->GetTextLineHeight(text);
            ctx->SetStrokePaint(textColor);
            ctx->SetStrokeWidth(1.0f);
            if (underline) {
                const double y = std::floor(textY + lineHeight * 0.92) + 0.5;
                ctx->DrawLine(Point2Dd(textX, y), Point2Dd(textX + textWidth, y));
            }
            if (style.font.strikethrough) {
                const double y = std::floor(textY + lineHeight * 0.55) + 0.5;
                ctx->DrawLine(Point2Dd(textX, y), Point2Dd(textX + textWidth, y));
            }
        }
        ctx->PopState();
    }

    // Cell borders (if custom)
    if (styled) {
        const auto& borders = style.borders;

        if (borders.left.style != BorderStyle::NoBorder) {
            ctx->SetStrokePaint(fitted(borders.left.color));
            ctx->SetStrokeWidth(borders.left.width);
            ctx->DrawLine(Point2Df(bounds.x, bounds.y), Point2Df(bounds.x, bounds.y + bounds.height));
        }
        if (borders.right.style != BorderStyle::NoBorder) {
            ctx->SetStrokePaint(fitted(borders.right.color));
            ctx->SetStrokeWidth(borders.right.width);
            ctx->DrawLine(Point2Df(bounds.x + bounds.width, bounds.y),
                          Point2Df(bounds.x + bounds.width, bounds.y + bounds.height));
        }
        if (borders.top.style != BorderStyle::NoBorder) {
            ctx->SetStrokePaint(fitted(borders.top.color));
            ctx->SetStrokeWidth(borders.top.width);
            ctx->DrawLine(Point2Df(bounds.x, bounds.y), Point2Df(bounds.x + bounds.width, bounds.y));
        }
        if (borders.bottom.style != BorderStyle::NoBorder) {
            ctx->SetStrokePaint(fitted(borders.bottom.color));
            ctx->SetStrokeWidth(borders.bottom.width);
            ctx->DrawLine(Point2Df(bounds.x, bounds.y + bounds.height),
                          Point2Df(bounds.x + bounds.width, bounds.y + bounds.height));
        }
    }

    // A comment: the red corner the spreadsheet programs mark it with.
    if (cell && cell->HasComment()) {
        const double size = std::min(7.0, std::min(bounds.width, bounds.height) / 2.0);
        const double right = bounds.x + bounds.width;
        ctx->SetFillPaint(Color(220, 30, 30));
        ctx->FillLinePath({Point2Dd(right - size, bounds.y), Point2Dd(right, bounds.y),
                           Point2Dd(right, bounds.y + size)});
    }
}

Rect2Df UltraCanvasSpreadsheet::RangeOnScreen(const CellRange& range) const {
    const Point2Di topLeft = CellToScreen(range.start.row, range.start.col);
    const Point2Di bottomRight = CellToScreen(range.end.row + 1, range.end.col + 1);
    const Rect2Df area = CellAreaRect();
    const float beyond = 16.0f;
    const float left = std::max(static_cast<float>(topLeft.x), area.x - beyond);
    const float top = std::max(static_cast<float>(topLeft.y), area.y - beyond);
    const float right = std::min(static_cast<float>(bottomRight.x), area.x + area.width + beyond);
    const float bottom = std::min(static_cast<float>(bottomRight.y), area.y + area.height + beyond);
    return Rect2Df(left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top));
}

void UltraCanvasSpreadsheet::RenderSelection(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    const auto& selection = sheet->GetSelection();
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    // Clip to cell area
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());

    // Draw selection ranges (fill)
    ctx->SetFillPaint(UltraCanvasTheme::Accented(style_.selectionColor));
    for (const auto& range : selection.selections) ctx->FillRectangle(RangeOnScreen(range));

    // Draw selection border
    ctx->SetStrokePaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
    ctx->SetStrokeWidth(2.0f);
    for (const auto& range : selection.selections) ctx->DrawRectangle(RangeOnScreen(range));

    // Draw active cell (the page, with a border)
    Point2Di activeTopLeft = CellToScreen(selection.activeCell.row, selection.activeCell.col);
    // While it is edited it grows to the right with its text.
    const bool editingActive = IsEditing() && editingCell_.row == selection.activeCell.row &&
                               editingCell_.col == selection.activeCell.col;
    Rect2Di activeBounds = editingActive ? EditingCellBounds()
                                         : GetCellBounds(selection.activeCell.row, selection.activeCell.col);
    if (const MergedCell* merge = sheet->GetMergedCell(selection.activeCell.row, selection.activeCell.col)) {
        if (!editingActive && merge->IsTopLeft(selection.activeCell.row, selection.activeCell.col)) {
            const Rect2Di whole = sheet->GetCellBounds(selection.activeCell.row, selection.activeCell.col);
            activeBounds.width = whole.width;
            activeBounds.height = whole.height;
        }
    }

    ctx->SetFillPaint(style_.pageColor);
    ctx->FillRectangle(Rect2Df(activeTopLeft.x + 1, activeTopLeft.y + 1,
                  activeBounds.width - 2, activeBounds.height - 2));

    // Re-render active cell content - what reaches out of it is drawn already,
    // so only inside - and what a neighbour's text shows in it.
    ctx->PushState();
    ctx->ClipRect(Rect2Df(activeTopLeft.x, activeTopLeft.y, activeBounds.width, activeBounds.height));
    const Rect2Di activeCellBounds(activeTopLeft.x, activeTopLeft.y, activeBounds.width, activeBounds.height);
    if (!(editingActive && editMode_ == SpreadsheetEditMode::InCellEditing)) {
        CellPaintOptions fill = SheetPaintOptions();
        fill.content = false;
        PaintCell(ctx, *sheet, selection.activeCell.row, selection.activeCell.col, activeCellBounds, fill);
    }
    if (!editingActive) {
        for (const OverflowingText& text : overflowingTexts_) {
            if (text.row != selection.activeCell.row || text.col == selection.activeCell.col ||
                selection.activeCell.col < text.firstCol || selection.activeCell.col > text.lastCol) {
                continue;
            }
            RenderCell(ctx, text.row, text.col, text.bounds);
        }
    }
    RenderCell(ctx, selection.activeCell.row, selection.activeCell.col, activeCellBounds);
    ctx->PopState();

    // Active cell border
    ctx->SetStrokePaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
    ctx->SetStrokeWidth(2.0f);
    ctx->DrawRectangle(Rect2Df(activeTopLeft.x, activeTopLeft.y, activeBounds.width, activeBounds.height));

    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderFreezeLines(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet || !sheet->HasFrozenPanes()) return;
    
    const auto& freeze = sheet->GetFreezePanes();
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    ctx->SetStrokePaint(style_.frozenPaneLineColor);
    ctx->SetStrokeWidth(2.0f);

    // Horizontal freeze line
    if (freeze.frozenRows > 0) {
        int y = startY;
        for (int r = 0; r < freeze.frozenRows; ++r) {
            y += sheet->GetRowHeight(r);
        }
        ctx->DrawLine(Point2Df(startX, y), Point2Df(gridBounds_.x + gridBounds_.width, y));
    }

    // Vertical freeze line
    if (freeze.frozenColumns > 0) {
        int x = startX;
        for (int c = 0; c < freeze.frozenColumns; ++c) {
            x += sheet->GetColumnWidth(c);
        }
        ctx->DrawLine(Point2Df(x, startY), Point2Df(x, gridBounds_.y + gridBounds_.height));
    }
}

int UltraCanvasSpreadsheet::SheetTabWidth(const std::string& name) const {
    const int padding = 20;
    // Measured in the font the tab is drawn in, so long and non-Latin names
    // fit; the per-byte estimate is only for before the grid has a window.
    if (CellTextMeasureFn measure = MakeSpreadsheetTextMeasurer(GetRenderContext())) {
        return std::max(40, measure(name, CellFont()) + padding);
    }
    return std::max(40, static_cast<int>(name.length()) * 8 + padding);
}

UltraCanvasSpreadsheet::SheetTabLayout UltraCanvasSpreadsheet::LayoutSheetTabs(int firstTab) const {
    const int navButtonWidth = 30;
    const int addWidth = 24;
    const int tabY = sheetTabsBounds_.y;
    const int tabHeight = sheetTabsBounds_.height;
    const int right = sheetTabsBounds_.x + sheetTabsBounds_.width;

    SheetTabLayout layout;
    layout.prevButton = Rect2Di(sheetTabsBounds_.x, tabY, navButtonWidth, tabHeight);
    layout.nextButton = Rect2Di(sheetTabsBounds_.x + navButtonWidth, tabY, navButtonWidth, tabHeight);

    const int count = static_cast<int>(sheets_.size());
    firstTab = std::max(0, std::min(firstTab, count - 1));
    int tabX = sheetTabsBounds_.x + 2 * navButtonWidth + 4;
    int i = firstTab;
    for (; i < count; ++i) {
        int tabWidth = SheetTabWidth(sheets_[i]->GetName());
        // Always keep room for the "+" button after the last tab drawn; a
        // single tab wider than the strip is still shown (clipped).
        if (!layout.tabs.empty() && tabX + tabWidth + addWidth > right) break;
        tabWidth = std::min(tabWidth, std::max(40, right - addWidth - tabX));
        layout.tabs.emplace_back(i, Rect2Di(tabX, tabY, tabWidth, tabHeight));
        tabX += tabWidth;
    }
    layout.addButton = Rect2Di(tabX, tabY, addWidth, tabHeight);
    layout.canScrollPrev = firstTab > 0;
    layout.canScrollNext = i < count;
    return layout;
}

void UltraCanvasSpreadsheet::EnsureSheetTabVisible(int index) {
    const int count = static_cast<int>(sheets_.size());
    if (index < 0 || index >= count) return;
    firstVisibleTab_ = std::max(0, std::min(firstVisibleTab_, count - 1));
    if (index < firstVisibleTab_) {
        firstVisibleTab_ = index;
        return;
    }
    // Before the strip has been laid out there is nothing to fit into yet.
    if (sheetTabsBounds_.width <= 0) return;
    while (firstVisibleTab_ < index) {
        const SheetTabLayout layout = LayoutSheetTabs(firstVisibleTab_);
        if (!layout.tabs.empty() && layout.tabs.back().first >= index) break;
        ++firstVisibleTab_;
    }
}

void UltraCanvasSpreadsheet::RenderSheetTabs(IRenderContext* ctx) {
    // Background
    ctx->SetFillPaint(style_.headerBackgroundColor);
    ctx->FillRectangle(Rect2Df(sheetTabsBounds_.x, sheetTabsBounds_.y,
                  sheetTabsBounds_.width, sheetTabsBounds_.height));

    const SheetTabLayout layout = LayoutSheetTabs(firstVisibleTab_);
    firstVisibleTab_ = layout.tabs.empty() ? 0 : layout.tabs.front().first;

    // Scroll buttons: a triangle pointing the way the strip moves, greyed
    // when there is nothing more that way.
    auto drawNavButton = [&](const Rect2Di& r, bool enabled, bool pointLeft) {
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Df(r.x, r.y, r.width, r.height));
        const double cx = r.x + r.width * 0.5;
        const double cy = r.y + r.height * 0.5;
        const double w = 5.0, hh = 5.0;
        std::vector<Point2Dd> tri = pointLeft
            ? std::vector<Point2Dd>{ Point2Dd(cx - w / 2, cy), Point2Dd(cx + w / 2, cy - hh), Point2Dd(cx + w / 2, cy + hh) }
            : std::vector<Point2Dd>{ Point2Dd(cx + w / 2, cy), Point2Dd(cx - w / 2, cy - hh), Point2Dd(cx - w / 2, cy + hh) };
        ctx->SetFillPaint(enabled ? style_.headerTextColor : style_.disabledColor);
        ctx->FillLinePath(tri);
    };
    drawNavButton(layout.prevButton, layout.canScrollPrev, true);
    drawNavButton(layout.nextButton, layout.canScrollNext, false);

    // Sheet tabs
    const FontStyle tabFont = ChromeFont();
    ctx->SetFontStyle(tabFont);
    for (const auto& [index, tab] : layout.tabs) {
        const auto& sheet = sheets_[index];
        std::string name = sheet->GetName();

        // Tab background
        ctx->SetFillPaint(index == activeSheetIndex_ ? style_.sheetTabActiveColor : style_.sheetTabInactiveColor);
        ctx->FillRectangle(Rect2Df(tab.x, tab.y, tab.width, tab.height));

        // Tab border
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(Rect2Df(tab.x, tab.y, tab.width, tab.height));

        // Tab color indicator
        if (sheet->GetTabColor() != Colors::Transparent) {
            ctx->SetFillPaint(sheet->GetTabColor());
            ctx->FillRectangle(Rect2Df(tab.x, tab.y + tab.height - 3, tab.width, 3));
        }

        // Tab name, kept inside the tab when the strip is too narrow for it
        ctx->PushState();
        ctx->ClipRect(Rect2Df(tab.x + 2, tab.y, std::max(0, tab.width - 4), tab.height));
        ctx->SetTextPaint(style_.headerTextColor);
        ctx->DrawText(name, Point2Df(tab.x + 10,
                      ctx->TextTopCentredOnCaps(Rect2Dd(tab.x, tab.y, tab.width, tab.height), tabFont)));
        ctx->PopState();
    }

    // Add sheet button
    const Rect2Di& addButton = layout.addButton;
    ctx->SetFillPaint(style_.headerBackgroundColor);
    ctx->FillRectangle(Rect2Df(addButton.x, addButton.y, addButton.width, addButton.height));
    ctx->SetStrokePaint(style_.gridlineColor);
    ctx->DrawRectangle(Rect2Df(addButton.x, addButton.y, addButton.width, addButton.height));
    ctx->SetTextPaint(style_.headerTextColor);
    ctx->DrawText("+", Point2Df(addButton.x + (addButton.width - ctx->GetTextLineWidth("+")) / 2,
                                ctx->TextTopCentredOnCaps(Rect2Dd(addButton.x, addButton.y, addButton.width,
                                                                  addButton.height), tabFont)));
}

void UltraCanvasSpreadsheet::RenderScrollbars(IRenderContext* ctx) {
    // The box under the row headers, left of the horizontal scrollbar, closes
    // off the header column instead of leaving a gap below the last row.
    if (horizontalScrollBounds_.x > gridBounds_.x) {
        Rect2Df corner(gridBounds_.x, horizontalScrollBounds_.y,
                       horizontalScrollBounds_.x - gridBounds_.x, horizontalScrollBounds_.height);
        ctx->SetFillPaint(style_.headerBackgroundColor);
        ctx->FillRectangle(corner);
        ctx->SetStrokePaint(style_.gridlineColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(corner);
    }

    // Horizontal scrollbar
    ctx->SetFillPaint(style_.scrollbarTrackColor);
    ctx->FillRectangle(Rect2Df(horizontalScrollBounds_.x, horizontalScrollBounds_.y,
                  horizontalScrollBounds_.width, horizontalScrollBounds_.height));
    ctx->SetStrokePaint(style_.gridlineColor);
    ctx->DrawRectangle(Rect2Df(horizontalScrollBounds_.x, horizontalScrollBounds_.y,
                  horizontalScrollBounds_.width, horizontalScrollBounds_.height));

    // Vertical scrollbar
    ctx->SetFillPaint(style_.scrollbarTrackColor);
    ctx->FillRectangle(Rect2Df(verticalScrollBounds_.x, verticalScrollBounds_.y,
                  verticalScrollBounds_.width, verticalScrollBounds_.height));
    ctx->SetStrokePaint(style_.gridlineColor);
    ctx->DrawRectangle(Rect2Df(verticalScrollBounds_.x, verticalScrollBounds_.y,
                  verticalScrollBounds_.width, verticalScrollBounds_.height));

    // Thumb geometry: size proportional to the visible fraction of the used
    // range, position proportional to the scroll offset (consistent with the
    // ScrollRowFromTrackY/ScrollColumnFromTrackX drag mapping).
    auto* sheet = GetActiveSheet();
    if (sheet) {
        CellRange visible = GetVisibleRange();
        ctx->SetFillPaint(style_.scrollbarThumbColor);

        // Horizontal thumb
        int maxCol = GetMaxScrollColumn();
        int visibleCols = std::max(1, visible.end.col - visible.start.col + 1);
        float hTrack = horizontalScrollBounds_.width;
        float hThumbW = (maxCol > 0)
            ? std::max(24.0f, hTrack * visibleCols / static_cast<float>(maxCol + visibleCols))
            : hTrack;
        float hFrac = (maxCol > 0) ? static_cast<float>(sheet->GetScrollColumn()) / maxCol : 0.0f;
        float hThumbX = horizontalScrollBounds_.x + hFrac * (hTrack - hThumbW);
        ctx->FillRectangle(Rect2Df(hThumbX, horizontalScrollBounds_.y + 2,
                                   hThumbW, horizontalScrollBounds_.height - 4));

        // Vertical thumb
        int maxRow = GetMaxScrollRow();
        int visibleRows = std::max(1, visible.end.row - visible.start.row + 1);
        float vTrack = verticalScrollBounds_.height;
        float vThumbH = (maxRow > 0)
            ? std::max(24.0f, vTrack * visibleRows / static_cast<float>(maxRow + visibleRows))
            : vTrack;
        float vFrac = (maxRow > 0) ? static_cast<float>(sheet->GetScrollRow()) / maxRow : 0.0f;
        float vThumbY = verticalScrollBounds_.y + vFrac * (vTrack - vThumbH);
        ctx->FillRectangle(Rect2Df(verticalScrollBounds_.x + 2, vThumbY,
                                   verticalScrollBounds_.width - 4, vThumbH));
    }
}

void UltraCanvasSpreadsheet::RenderCellEditor(IRenderContext* ctx) {
    if (!IsEditing() || !cellEditor) return;
    PositionCellEditor();
    UpdateEditorSpellMarks();
    Rect2Df eb = cellEditor->GetBounds();
    ctx->PushState();
    // An in-cell editor scrolled partly out of view is cut at the cell area's
    // edges like the cell it covers.
    if (editMode_ == SpreadsheetEditMode::InCellEditing) ctx->ClipRect(CellAreaRect());
    ctx->ClipRect(Rect2Dd(eb.x, eb.y, eb.width, eb.height));
    ctx->Translate(Point2Df(eb.x, eb.y));
    cellEditor->Render(ctx, Rect2Df(0, 0, eb.width, eb.height));
    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderClipboardIndicator(IRenderContext* ctx) {
    if (!HasClipboardData()) return;
    
    // Draw marching ants around clipboard range
    auto* sheet = GetSheetByName(clipboardSheetName_);
    if (!sheet || sheet != GetActiveSheet()) return;
    
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());
    ctx->SetStrokePaint(style_.textColor);
    ctx->SetStrokeWidth(1.0f);
    ctx->SetLineDash(UCDashPattern({4.0, 4.0}));
    ctx->DrawRectangle(RangeOnScreen(clipboardRange_));
    ctx->SetLineDash(UCDashPattern{});
    ctx->PopState();
}

void UltraCanvasSpreadsheet::RenderAutoFillHandle(IRenderContext* ctx) {
    auto* sheet = GetActiveSheet();
    if (!sheet || IsEditing()) return;
    
    const auto& selection = sheet->GetSelection();
    if (selection.selections.empty()) return;
    
    // Get bottom-right of selection
    const auto& range = selection.selections[0];
    Point2Di corner = CellToScreen(range.end.row + 1, range.end.col + 1);
    
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());

    // Draw small square handle - of whole columns or rows there is none in view
    int handleSize = 6;
    const Rect2Df area = CellAreaRect();
    const bool inView = corner.x <= area.x + area.width + handleSize && corner.y <= area.y + area.height + handleSize;
    ctx->SetFillPaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
    if (inView) ctx->FillRectangle(Rect2Df(corner.x - handleSize, corner.y - handleSize, handleSize, handleSize));

    // While the handle is dragged, a dashed outline shows the range the
    // release will fill.
    if (editMode_ == SpreadsheetEditMode::AutoFilling && !(autoFillTarget_ == autoFillSource_)) {
        Point2Di topLeft = CellToScreen(autoFillTarget_.start.row, autoFillTarget_.start.col);
        Point2Di bottomRight = CellToScreen(autoFillTarget_.end.row + 1, autoFillTarget_.end.col + 1);
        ctx->SetStrokePaint(UltraCanvasTheme::Accented(style_.selectionBorderColor));
        ctx->SetStrokeWidth(1.5f);
        ctx->SetLineDash(UCDashPattern({ 4.0, 3.0 }));
        ctx->DrawRectangle(Rect2Df(topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y));
        ctx->SetLineDash(UCDashPattern());
    }
    ctx->PopState();
}

CellRange UltraCanvasSpreadsheet::AutoFillTargetFor(int row, int col) const {
    const CellRange& src = autoFillSource_;
    const int down  = row - src.end.row;
    const int up    = src.start.row - row;
    const int right = col - src.end.col;
    const int left  = src.start.col - col;
    const int vertical = std::max(down, up);
    const int horizontal = std::max(right, left);
    if (vertical <= 0 && horizontal <= 0) return src;   // still over the source

    CellRange target = src;
    if (vertical >= horizontal) {
        if (down > 0) target.end.row = std::min(row, SpreadsheetLimits::MaxRows - 1);
        else          target.start.row = std::max(row, 0);
    } else {
        if (right > 0) target.end.col = std::min(col, SpreadsheetLimits::MaxColumns - 1);
        else           target.start.col = std::max(col, 0);
    }
    return target;
}

// ============================================================================
// UIELEMENT INTERFACE - EVENTS
// ============================================================================

bool UltraCanvasSpreadsheet::OnEvent(const UCEvent& event) {
    // A chart under the pointer, or the selected one, takes the event first;
    // then a picture (the charts lie over the pictures) - but a picture being
    // dragged, or the selected picture's handles, come before the charts.
    if (PictureTakesEventFirst(event) && HandlePictureEvent(event)) return true;
    if (HandleChartEvent(event)) return true;
    if (HandlePictureEvent(event)) return true;
    switch (event.type) {
        case UCEventType::MouseDown:
            HandleMouseDown(event);
            return true;
        case UCEventType::MouseUp:
            HandleMouseUp(event);
            return true;
        case UCEventType::MouseMove:
            HandleMouseMove(event);
            return true;
        case UCEventType::MouseDoubleClick:
            HandleMouseDoubleClick(event);
            return true;
        case UCEventType::MouseWheel:
            HandleMouseWheel(event);
            return true;
        case UCEventType::KeyDown:
            HandleKeyDown(event);
            return true;
//        case UCEventType::KeyChar:
//            HandleKeyPress(event);
//            return true;
        default:
            return false;
    }
}

void UltraCanvasSpreadsheet::HandleMouseDown(const UCEvent& event) {
    // Become the focused element so keyboard navigation/editing events are
    // routed here (the window only delivers KeyDown to the focused element).
    SetFocus(true);

    HitTestResult hit = HitTest(event.pointer.x, event.pointer.y);

    // Right-click puts up the cell-formatting menu. It selects the cell under
    // the cursor first (unless it is already inside the selection, so a
    // right-click on a multi-cell range formats the whole range), and never
    // starts a drag-selection.
    if (event.button == UCMouseButton::Right) {
        if (hit.area == HitArea::SheetTab && !hit.addSheetButton && hit.tabScroll == 0) {
            // A tab opens (and its menu acts on it); beside the tabs, -1.
            if (IsEditing()) StopEditing(true);
            const bool onTab = hit.tabIndex >= 0 && hit.tabIndex < static_cast<int>(sheets_.size());
            if (onTab && hit.tabIndex != activeSheetIndex_) SetActiveSheet(hit.tabIndex);
            const int index = onTab ? hit.tabIndex : -1;
            if (onSheetTabContextMenu) {
                onSheetTabContextMenu(index, event.pointerWindow.x, event.pointerWindow.y);
            } else if (sheetTabMenuEnabled_) {
                ShowSheetTabMenuAt(index, event.pointerWindow.x, event.pointerWindow.y);
            }
            return;
        }
        if (hit.area == HitArea::ColumnSortButton) hit.area = HitArea::ColumnHeader;
        if (hit.area == HitArea::ValidationListButton) hit.area = HitArea::Cell;
        if (hit.area == HitArea::Cell || hit.area == HitArea::ColumnHeader ||
            hit.area == HitArea::RowHeader) {
            if (IsEditing()) StopEditing(true);
            // A header inside a selection of whole columns (rows) keeps it.
            const CellRange held = GetSelection();
            if (hit.area == HitArea::ColumnHeader) {
                if (held.end.row < SpreadsheetLimits::MaxRows - 1 || hit.col < held.start.col || hit.col > held.end.col) {
                    SelectColumn(hit.col);
                }
            } else if (hit.area == HitArea::RowHeader) {
                if (held.end.col < SpreadsheetLimits::MaxColumns - 1 || hit.row < held.start.row || hit.row > held.end.row) {
                    SelectRow(hit.row);
                }
            } else if (!IsCellSelected(hit.row, hit.col)) SelectCell(hit.row, hit.col);
            Invalidate();

            if (onCellContextMenu) {
                onCellContextMenu(hit.row, hit.col, event.pointerWindow.x, event.pointerWindow.y);
            } else if (formatMenuEnabled_ && hit.area != HitArea::Cell) {
                ShowHeaderMenuAt(hit.area == HitArea::ColumnHeader, event.pointerWindow.x, event.pointerWindow.y);
            } else if (formatMenuEnabled_) {
                ShowFormatMenuAt(event.pointerWindow.x, event.pointerWindow.y);
            }
        }
        return;
    }

    mouseDown_ = true;
    mouseDownPos_ = Point2Di(event.pointer.x, event.pointer.y);

    switch (hit.area) {
        case HitArea::Cell: {
            CellAddress clickedCell(hit.row, hit.col);
            if (IsEditing()) {
                // Point mode: a formula waiting for a reference gets the
                // clicked cell's address typed in at its caret, and the edit
                // goes on. Shift+click grows the reference the last click
                // typed into a range; Ctrl+click adds another one after it.
                size_t start = 0, end = 0;
                if (GetPointReferenceSpan(start, end)) {
                    const bool live = IsPointedReferenceLive();
                    if (event.shift && live) {
                        PointReference(pointAnchor_, clickedCell, start, end);
                    } else if (event.ctrl && live) {
                        PointReference(clickedCell, clickedCell, pointRefEnd_, pointRefEnd_, ",");
                    } else {
                        PointReference(clickedCell, clickedCell, start, end);
                    }
                    pointingReference_ = true;   // a drag now makes it a range
                    if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                    break;
                }
                StopEditing(true);
            }
            
            // Ctrl+click on a link opens it; a plain click selects the cell.
            if (event.ctrl && !event.shift && OpenHyperlink(hit.row, hit.col)) {
                mouseDown_ = false;
                break;
            }

            mouseDownCell_ = clickedCell;
            
            if (event.shift) {
                // Extend selection
                ExtendSelection(clickedCell);
            } else if (event.ctrl) {
                // Add to selection
                AddToSelection(CellRange(clickedCell));
            } else {
                // New selection
                SelectCell(hit.row, hit.col);
            }
            
            editMode_ = SpreadsheetEditMode::Selecting;
            if (onCellClick) onCellClick(hit.row, hit.col);
            Invalidate();
            break;
        }
        
        case HitArea::ColumnHeader: {
            if (IsEditing()) StopEditing(true);
            // Shift+click takes the columns up to this one; a drag along the
            // headers, the ones it passes.
            if (event.shift) {
                SelectHeaders(true, GetActiveCell().col, hit.col);
            } else {
                SelectColumn(hit.col);
                headerDragFrom_ = hit.col;
                headerDrag_ = 1;
            }
            Invalidate();
            break;
        }
        
        case HitArea::RowHeader: {
            if (IsEditing()) StopEditing(true);
            if (event.shift) {
                SelectHeaders(false, GetActiveCell().row, hit.row);
            } else {
                SelectRow(hit.row);
                headerDragFrom_ = hit.row;
                headerDrag_ = 2;
            }
            Invalidate();
            break;
        }

        case HitArea::ValidationListButton: {
            // Opens the cell's list below the cell, lined up with its left edge.
            mouseDown_ = false;   // the popup takes the release
            const Rect2Di cell = GetCellBounds(hit.row, hit.col);
            const int offsetX = event.pointerWindow.x - event.pointer.x;
            const int offsetY = event.pointerWindow.y - event.pointer.y;
            ShowValidationListAt(hit.row, hit.col, cell.x + offsetX, cell.y + cell.height + offsetY);
            break;
        }

        case HitArea::ColumnSortButton: {
            // Sorts the selection, which stays selected; the same button
            // again turns the order round.
            if (IsEditing()) StopEditing(true);
            const bool ascending = !(GetHeaderSortColumn() == hit.col && headerSortAscending_);
            mouseDown_ = false;   // the warning dialog may take the button release
            RequestSortSelectionByColumn(hit.col, ascending ? SortOrder::Ascending : SortOrder::Descending);
            break;
        }
        
        case HitArea::CornerHeader: {
            if (IsEditing()) StopEditing(true);
            SelectAll();
            Invalidate();
            break;
        }
        
        case HitArea::ColumnResizer: {
            resizingColumn_ = hit.col;
            resizeStartPos_ = event.pointer.x;
            resizeStartSize_ = GetColumnWidth(hit.col);
            editMode_ = SpreadsheetEditMode::Resizing;
            break;
        }

        case HitArea::RowResizer: {
            resizingRow_ = hit.row;
            resizeStartPos_ = event.pointer.y;
            resizeStartSize_ = GetRowHeight(hit.row);
            editMode_ = SpreadsheetEditMode::Resizing;
            break;
        }
        
        case HitArea::SheetTab: {
            if (hit.addSheetButton) {
                // "+" appends a sheet with the next free name and opens it.
                if (AddSheet("")) SetActiveSheet(static_cast<int>(sheets_.size()) - 1);
            } else if (hit.tabScroll != 0) {
                // The arrows scroll the strip one tab; the active sheet stays.
                firstVisibleTab_ += hit.tabScroll;
                RequestRedraw();
            } else if (hit.tabIndex >= 0 && hit.tabIndex < static_cast<int>(sheets_.size())) {
                SetActiveSheet(hit.tabIndex);
            }
            break;
        }
        
        case HitArea::FormulaBar: {
            if (hit.functionMenuButton) {
                // Opens under the button; an edit in progress stays open so
                // the chosen function lands at its caret.
                OpenFunctionMenu();
            } else if (!IsEditing()) {
                StartEditing();
            }
            break;
        }
        
        case HitArea::AutoFillHandle: {
            if (IsEditing()) StopEditing(true);
            autoFillSource_ = GetSelection();
            autoFillTarget_ = autoFillSource_;
            editMode_ = SpreadsheetEditMode::AutoFilling;
            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            break;
        }

        case HitArea::HorizontalScrollbar: {
            if (auto* sheet = GetActiveSheet()) {
                draggingHScrollbar_ = true;
                UltraCanvasApplication::GetInstance()->CaptureMouse(this);
                sheet->SetScrollPosition(sheet->GetScrollRow(),
                                         ScrollColumnFromTrackX(event.pointer.x));
                Invalidate();
            }
            break;
        }

        case HitArea::VerticalScrollbar: {
            if (auto* sheet = GetActiveSheet()) {
                draggingVScrollbar_ = true;
                UltraCanvasApplication::GetInstance()->CaptureMouse(this);
                sheet->SetScrollPosition(ScrollRowFromTrackY(event.pointer.y),
                                         sheet->GetScrollColumn());
                Invalidate();
            }
            break;
        }

        default:
            break;
    }
}

void UltraCanvasSpreadsheet::HandleMouseUp(const UCEvent& event) {
    if (editMode_ == SpreadsheetEditMode::Resizing) {
        resizingColumn_ = -1;
        resizingRow_ = -1;
    }

    pointingReference_ = false;
    headerDrag_ = 0;

    if (editMode_ == SpreadsheetEditMode::AutoFilling) {
        editMode_ = SpreadsheetEditMode::Normal;
        // Ctrl held on release copies the selection as it is, no series.
        if (!(autoFillTarget_ == autoFillSource_)) {
            AutoFillSelection(autoFillTarget_, event.ctrl ? AutoFillMode::Copy : AutoFillMode::Series);
        }
        autoFillTarget_ = autoFillSource_;
        Invalidate();
    }

    draggingHScrollbar_ = false;
    draggingVScrollbar_ = false;
    mouseDown_ = false;

    // Preserve an active editing session (e.g. started by double-click or by
    // typing); only reset transient modes like Selecting/Resizing.
    if (!IsEditing()) {
        editMode_ = SpreadsheetEditMode::Normal;
    }
}

void UltraCanvasSpreadsheet::HandleMouseMove(const UCEvent& event) {
    // Scrollbar dragging (button held down).
    if (draggingHScrollbar_) {
        if (auto* sheet = GetActiveSheet()) {
            sheet->SetScrollPosition(sheet->GetScrollRow(),
                                     ScrollColumnFromTrackX(event.pointer.x));
            Invalidate();
        }
        return;
    }
    if (draggingVScrollbar_) {
        if (auto* sheet = GetActiveSheet()) {
            sheet->SetScrollPosition(ScrollRowFromTrackY(event.pointer.y),
                                     sheet->GetScrollColumn());
            Invalidate();
        }
        return;
    }

    if (mouseDown_) {
        if (pointingReference_) {
            // A point-mode drag: the reference typed at the press becomes the
            // range from there to the cell under the pointer.
            if (!IsEditing() || !IsPointedReferenceLive()) {
                pointingReference_ = false;
                return;
            }
            AutoScrollForDrag(event.pointer.x, event.pointer.y);
            CellAddress over = ScreenToCell(event.pointer.x, event.pointer.y);
            const CellRange current = CellRange(pointAnchor_, over);
            const std::string wanted = current.IsSingleCell() ? current.start.ToString() : current.ToString();
            if (pointRefText_.compare(pointRefStart_, pointRefEnd_ - pointRefStart_, wanted) != 0) {
                PointReference(pointAnchor_, over, pointRefStart_, pointRefEnd_);
            }
        }
        else if (headerDrag_ != 0) {
            const CellAddress over = ScreenToCell(event.pointer.x, event.pointer.y);
            SelectHeaders(headerDrag_ == 1, headerDragFrom_, headerDrag_ == 1 ? over.col : over.row);
            Invalidate();
        }
        else if (editMode_ == SpreadsheetEditMode::Selecting) {
            AutoScrollForDrag(event.pointer.x, event.pointer.y);
            HitTestResult hit = HitTest(event.pointer.x, event.pointer.y);
            if (hit.area == HitArea::Cell) {
                CellAddress current(hit.row, hit.col);
                if (auto* sheet = GetActiveSheet()) {
                    sheet->SelectRange(CellRange(mouseDownCell_, current));
                    Invalidate();
                }
            }
        }
        else if (editMode_ == SpreadsheetEditMode::AutoFilling) {
            AutoScrollForDrag(event.pointer.x, event.pointer.y);
            // ScreenToCell also answers for a pointer beyond the last visible
            // cell, so the drag keeps tracking outside the grid.
            CellAddress over = ScreenToCell(event.pointer.x, event.pointer.y);
            CellRange target = AutoFillTargetFor(over.row, over.col);
            if (!(target == autoFillTarget_)) {
                autoFillTarget_ = target;
                Invalidate();
            }
        }
        else if (editMode_ == SpreadsheetEditMode::Resizing) {
            if (resizingColumn_ >= 0) {
                int delta = event.pointer.x - resizeStartPos_;
                int newWidth = std::max(10, resizeStartSize_ + delta);
                SetColumnWidth(resizingColumn_, newWidth);
                Invalidate();
            }
            else if (resizingRow_ >= 0) {
                int delta = event.pointer.y - resizeStartPos_;
                int newHeight = std::max(5, resizeStartSize_ + delta);
                SetRowHeight(resizingRow_, newHeight);
                Invalidate();
            }
        }
        return;
    }

    // No button held: update the mouse cursor so the user can discover that
    // column/row boundaries are draggable (the application applies the hovered
    // element's cursor automatically).
    HitTestResult hit = HitTest(event.pointer.x, event.pointer.y);
    // A cell's comment or link shows while the pointer rests on it.
    const bool overCell = hit.area == HitArea::Cell && !IsEditing();
    UpdateCellTip(event, overCell ? hit.row : -1, overCell ? hit.col : -1);
    switch (hit.area) {
        case HitArea::ColumnResizer: SetMouseCursor(UCMouseCursor::SizeWE); break;
        case HitArea::RowResizer:    SetMouseCursor(UCMouseCursor::SizeNS); break;
        case HitArea::FormulaBar:
            SetMouseCursor(hit.functionMenuButton ? UCMouseCursor::Hand : UCMouseCursor::Text);
            break;
        case HitArea::ColumnSortButton: SetMouseCursor(UCMouseCursor::Hand); break;
        case HitArea::ValidationListButton: SetMouseCursor(UCMouseCursor::Hand); break;
        case HitArea::AutoFillHandle: SetMouseCursor(UCMouseCursor::Cross);  break;
        case HitArea::Cell:
            // A click would type this cell into the formula being edited.
            SetMouseCursor(IsEditing() && CanPointReference() ? UCMouseCursor::Cross
                                                              : UCMouseCursor::Default);
            break;
        default:                     SetMouseCursor(UCMouseCursor::Default); break;
    }
}

void UltraCanvasSpreadsheet::UpdateCellTip(const UCEvent& event, int row, int col) {
    const SpreadsheetSheet* sheet = GetActiveSheet();
    const SpreadsheetCell* cell = (sheet && row >= 0 && col >= 0) ? sheet->GetCellIfExists(row, col) : nullptr;
    const bool tip = cell && (cell->HasComment() || cell->HasHyperlink());
    if (!tip) row = col = -1;
    if (row == tipRow_ && col == tipCol_) return;
    tipRow_ = row;
    tipCol_ = col;
    // The application raises an element's tooltip as the pointer enters it,
    // so a tip per cell is shown from here as the pointer crosses cells.
    if (!tip) {
        ClearTooltipContent();
        UltraCanvasTooltipManager::HideTooltip();
        return;
    }
    TooltipContent content;
    if (const CellComment* note = cell->GetComment()) {
        if (!note->author.empty()) content.AddTitle(note->author);
        content.AddPlainText(note->text);
    }
    if (const CellHyperlink* link = cell->GetHyperlink()) {
        content.AddPlainText(link->tooltip.empty() ? link->target : link->tooltip);
        content.AddPlainText(Tr("Ctrl+click to open the link"));
    }
    SetTooltipContent(content);
    if (auto* win = GetWindow()) UltraCanvasTooltipManager::UpdateAndShowTooltip(win, content, event.pointerWindow);
}

void UltraCanvasSpreadsheet::HandleMouseDoubleClick(const UCEvent& event) {
    HitTestResult hit = HitTest(event.pointer.x, event.pointer.y);

    // Still editing after the first click means it pointed a reference into
    // the formula: the second one must not start editing the clicked cell.
    if (hit.area == HitArea::Cell && IsEditing()) return;
    
    if (hit.area == HitArea::AutoFillHandle) {
        // Fills down as far as the data next to the selection goes.
        AutoFillSelectionToDataEnd();
    }
    else if (hit.area == HitArea::SheetTab && !hit.addSheetButton && hit.tabScroll == 0 &&
             hit.tabIndex >= 0 && hit.tabIndex < static_cast<int>(sheets_.size())) {
        PromptRenameSheet(hit.tabIndex);
    }
    else if (hit.area == HitArea::Cell) {
        // A pivot's cell: its source rows, or its field list.
        if (HandlePivotDoubleClick(hit.row, hit.col)) return;
        StartInCellEditing();
        if (onCellDoubleClick) onCellDoubleClick(hit.row, hit.col);
    }
    else if (hit.area == HitArea::ColumnResizer) {
        AutoFitColumnWidth(hit.col);
        Invalidate();
    }
    else if (hit.area == HitArea::RowResizer) {
        AutoFitRowHeight(hit.row);
        Invalidate();
    }
}

void UltraCanvasSpreadsheet::HandleMouseWheel(const UCEvent& event) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    int scrollAmount = event.wheelDelta > 0 ? -3 : 3;

    if (event.shift) {
        // Horizontal scroll
        int newCol = sheet->GetScrollColumn() + scrollAmount;
        sheet->SetScrollPosition(sheet->GetScrollRow(), 
                                  std::max(0, std::min(newCol, SpreadsheetLimits::MaxColumns - 1)));
    } else {
        // Vertical scroll
        int newRow = sheet->GetScrollRow() + scrollAmount;
        sheet->SetScrollPosition(std::max(0, std::min(newRow, SpreadsheetLimits::MaxRows - 1)),
                                  sheet->GetScrollColumn());
    }
    
    Invalidate();
}

void UltraCanvasSpreadsheet::SelectHeaders(bool columns, int from, int to) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    from = std::max(0, from);
    to = std::clamp(to, 0, (columns ? SpreadsheetLimits::MaxColumns : SpreadsheetLimits::MaxRows) - 1);
    const CellRange range = columns ? CellRange(0, from, SpreadsheetLimits::MaxRows - 1, to)
                                    : CellRange(from, 0, to, SpreadsheetLimits::MaxColumns - 1);
    if (GetSelection() == range) return;
    sheet->SelectRange(range);
}

namespace {

// The text a key press types, or nothing for a key that types none: control
// characters, and the private-use characters macOS reports for the arrow and
// function keys (U+F700 on).
std::string TypedText(const UCEvent& event) {
    std::string text = event.text;
    if (text.empty() && event.character > 0) text = std::string(1, event.character);
    if (text.empty()) return text;
    const unsigned char first = static_cast<unsigned char>(text[0]);
    if (first < 32 || first == 127) return std::string();
    if (text.size() >= 3 && (first == 0xEE || (first == 0xEF && static_cast<unsigned char>(text[1]) < 0xA4))) {
        return std::string();
    }
    return text;
}

} // namespace

void UltraCanvasSpreadsheet::HandleKeyDown(const UCEvent& event) {
    if (HandleContextMenuKey(event)) return;
    if (IsEditing()) {
        // Caret movement, selection, clipboard and undo belong to the editor
        // child and reach it directly while it holds the focus; Enter and
        // Escape arrive through its callbacks. Tab is the one editing key the
        // sheet still owns, because it commits and steps to the next cell.
        if (event.virtualKey == UCKeys::Tab) {
            // "=SUM(" with a range proposed behind it: Tab takes the range.
            if (!event.shift && AcceptProposedArgument()) return;
            StopEditing(true);
            // Not when a refused entry is being edited again (Retry).
            if (!IsEditing()) MoveActiveCell(0, event.shift ? -1 : 1);
        }
        return;
    }

    // Navigation keys
    bool shift = event.shift;
    bool ctrl = event.ctrl;

    // A printable character starts editing the active cell directly (Excel-style),
    // replacing its previous content with the typed character.
    if (!ctrl && !event.alt && !event.meta) {
        if (const std::string typed = TypedText(event); !typed.empty()) {
            StartInCellEditing();
            if (IsEditing()) SetEditBuffer(typed);
            return;
        }
    }

    // Alt+Down opens the active cell's list, as a click on its arrow does.
    if (event.alt && event.virtualKey == UCKeys::Down) {
        const Rect2Di button = ValidationListButtonRect();
        if (button.width > 0) {
            const CellAddress active = GetActiveCell();
            const Rect2Di cell = GetCellBounds(active.row, active.col);
            const Point2Df origin = GetPositionInWindow();
            ShowValidationListAt(active.row, active.col, static_cast<int>(origin.x) + cell.x,
                                 static_cast<int>(origin.y) + cell.y + cell.height);
            return;
        }
    }

    switch (event.virtualKey) {
        case UCKeys::Up:
            if (ctrl) MoveToDataRegionEdge(-1, 0);
            else if (shift) ExtendSelectionBy(-1, 0);
            else MoveActiveCell(-1, 0);
            break;
        case UCKeys::Down:
            if (ctrl) MoveToDataRegionEdge(1, 0);
            else if (shift) ExtendSelectionBy(1, 0);
            else MoveActiveCell(1, 0);
            break;
        case UCKeys::Left:
            if (ctrl) MoveToDataRegionEdge(0, -1);
            else if (shift) ExtendSelectionBy(0, -1);
            else MoveActiveCell(0, -1);
            break;
        case UCKeys::Right:
            if (ctrl) MoveToDataRegionEdge(0, 1);
            else if (shift) ExtendSelectionBy(0, 1);
            else MoveActiveCell(0, 1);
            break;
        case UCKeys::Home:
            if (ctrl) MoveToCellBegin();
            else MoveToRowBegin();
            break;
        case UCKeys::End:
            if (ctrl) MoveToCellEnd();
            else MoveToRowEnd();
            break;
        case UCKeys::PageUp:
            PageUp();
            break;
        case UCKeys::PageDown:
            PageDown();
            break;
        case UCKeys::Enter:
            MoveActiveCell(shift ? -1 : 1, 0);
            break;
        case UCKeys::Tab:
            MoveActiveCell(0, shift ? -1 : 1);
            break;
        // The keypad's Delete, and Backspace: the key a Mac keyboard labels
        // "delete".
        case UCKeys::Delete:
        case UCKeys::NumPadDelete:
        case UCKeys::Backspace:
            ClearSelectionContents();
            break;
        case UCKeys::Escape:
            // Ends a cut or copy: the outline goes, cut cells get their colour back.
            if (HasClipboardData()) ClearClipboard();
            break;
        case UCKeys::NumPadEnter:
            MoveActiveCell(shift ? -1 : 1, 0);
            break;
        case UCKeys::F2:
            StartEditing();
            break;
        default:
            break;
    }

    // Shortcuts
    if (ctrl) {
        switch (event.virtualKey) {
            case UCKeys::C:
                Copy();
                break;
            case UCKeys::X:
                Cut();
                break;
            case UCKeys::V:
                Paste();
                break;
            case UCKeys::Z:
                if (shift) Redo();
                else Undo();
                break;
            case UCKeys::Y:
                Redo();
                break;
            case UCKeys::A:
                SelectAll();
                break;
            case UCKeys::D:
                FillSelectionDown();
                break;
            case UCKeys::R:
                FillSelectionRight();
                break;
            case UCKeys::B:
                SetSelectionBold(!GetActiveCellFont().bold);
                break;
            case UCKeys::I:
                SetSelectionItalic(!GetActiveCellFont().italic);
                break;
            case UCKeys::U:
                SetSelectionUnderline(GetActiveCellFont().underline == UnderlineStyle::NoUnderline
                                       ? UnderlineStyle::Single : UnderlineStyle::NoUnderline);
                break;
            default:
                break;
        }
    }

    Invalidate();
}

void UltraCanvasSpreadsheet::HandleKeyPress(const UCEvent& event) {
    if (IsEditing()) {
        // Add character to edit buffer
        if (event.character >= 32) {
            InsertTextAtCursor(std::string(1, static_cast<char>(event.character)));
            Invalidate();
        }
    } else {
        // Start editing with the typed character
        if (event.character >= 32) {
            StartEditing();
            if (IsEditing()) SetEditBuffer(std::string(1, static_cast<char>(event.character)));
        }
    }
}

// ============================================================================
// HIT TESTING
// ============================================================================

UltraCanvasSpreadsheet::HitTestResult UltraCanvasSpreadsheet::HitTest(int x, int y) const {
    HitTestResult result;
    
    // Formula bar
    if (showFormulaBar_ && formulaBarBounds_.Contains(x, y)) {
        result.area = HitArea::FormulaBar;
        result.functionMenuButton = FunctionMenuButtonRect().Contains(x, y);
        return result;
    }
    
    // Sheet tabs
    if (showSheetTabs_ && sheetTabsBounds_.Contains(x, y)) {
        result.area = HitArea::SheetTab;
        const SheetTabLayout layout = LayoutSheetTabs(firstVisibleTab_);
        if (layout.addButton.Contains(x, y)) {
            result.addSheetButton = true;
        } else if (layout.prevButton.Contains(x, y)) {
            result.tabScroll = layout.canScrollPrev ? -1 : 0;
        } else if (layout.nextButton.Contains(x, y)) {
            result.tabScroll = layout.canScrollNext ? 1 : 0;
        } else {
            for (const auto& [index, tab] : layout.tabs) {
                if (tab.Contains(x, y)) {
                    result.tabIndex = index;
                    break;
                }
            }
        }
        return result;
    }
    
    // Scrollbars
    if (showScrollbars_) {
        if (horizontalScrollBounds_.Contains(x, y)) {
            result.area = HitArea::HorizontalScrollbar;
            return result;
        }
        if (verticalScrollBounds_.Contains(x, y)) {
            result.area = HitArea::VerticalScrollbar;
            return result;
        }
    }
    
    int headerHeight = showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0;
    int headerWidth = showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0;
    
    // Corner header
    if (x < gridBounds_.x + headerWidth && y < gridBounds_.y + headerHeight) {
        result.area = HitArea::CornerHeader;
        return result;
    }
    
    // Column headers
    if (showColumnHeaders_ && y < gridBounds_.y + headerHeight) {
        result.area = HitArea::ColumnHeader;
        result.col = ScreenToCell(x, gridBounds_.y + headerHeight + 1).col;
        
        // Check for resizer
        if (auto* sheet = GetActiveSheet()) {
            int colX = gridBounds_.x + headerWidth;
            for (int c = sheet->GetScrollColumn(); c < SpreadsheetLimits::MaxColumns; ++c) {
                colX += sheet->GetColumnWidth(c);
                if (std::abs(x - colX) < 4) {
                    result.area = HitArea::ColumnResizer;
                    result.col = c;
                    break;
                }
                if (colX > x) break;
            }

            // Sort button of a column inside the selected block.
            CellRange sortRange;
            if (result.area == HitArea::ColumnHeader && GetHeaderSortableRange(sortRange) &&
                result.col >= sortRange.start.col && result.col <= sortRange.end.col) {
                int left = static_cast<int>(gridBounds_.x) + headerWidth;
                for (int c = sheet->GetScrollColumn(); c < result.col; ++c) {
                    if (!sheet->IsColumnHidden(c)) left += sheet->GetColumnWidth(c);
                }
                Rect2Di button = GetHeaderSortButtonRect(left, sheet->GetColumnWidth(result.col));
                if (button.width > 0 && button.Contains(x, y)) {
                    result.area = HitArea::ColumnSortButton;
                }
            }
        }
        return result;
    }
    
    // Row headers
    if (showRowHeaders_ && x < gridBounds_.x + headerWidth) {
        result.area = HitArea::RowHeader;
        result.row = ScreenToCell(gridBounds_.x + headerWidth + 1, y).row;
        
        // Check for resizer
        if (auto* sheet = GetActiveSheet()) {
            int rowY = gridBounds_.y + headerHeight;
            for (int r = sheet->GetScrollRow(); r < SpreadsheetLimits::MaxRows; ++r) {
                rowY += sheet->GetRowHeight(r);
                if (std::abs(y - rowY) < 4) {
                    result.area = HitArea::RowResizer;
                    result.row = r;
                    break;
                }
                if (rowY > y) break;
            }
        }
        return result;
    }
    
    // Cell area
    if (gridBounds_.Contains(x, y)) {
        CellAddress cell = ScreenToCell(x, y);
        result.area = HitArea::Cell;
        result.row = cell.row;
        result.col = cell.col;
        
        // Check for auto-fill handle
        if (auto* sheet = GetActiveSheet()) {
            const auto& selection = sheet->GetSelection();
            if (!selection.selections.empty()) {
                const auto& range = selection.selections[0];
                Point2Di corner = CellToScreen(range.end.row + 1, range.end.col + 1);
                if (std::abs(x - corner.x) < 6 && std::abs(y - corner.y) < 6) {
                    result.area = HitArea::AutoFillHandle;
                }
            }
        }
        // The list arrow of a validated active cell.
        if (result.area == HitArea::Cell) {
            const Rect2Di button = ValidationListButtonRect();
            if (button.width > 0 && button.Contains(x, y)) {
                const CellAddress active = GetActiveCell();
                result.area = HitArea::ValidationListButton;
                result.row = active.row;
                result.col = active.col;
            }
        }
    }
    
    return result;
}

// ============================================================================
// COORDINATE CONVERSION
// ============================================================================

Point2Di UltraCanvasSpreadsheet::CellToScreen(int row, int col) const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return Point2Di(0, 0);
    
    int x = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int y = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    // Account for scroll position
    int scrollRow = sheet->GetScrollRow();
    int scrollCol = sheet->GetScrollColumn();
    
    for (int c = scrollCol; c < col; ++c) {
        if (!sheet->IsColumnHidden(c)) {
            x += sheet->GetColumnWidth(c);
        }
    }
    // A cell scrolled out to the left/top sits before the cell area, so the
    // clip hides it (or the part of a range that is out of view) rather
    // than it being drawn over the first visible column/row.
    for (int c = col; c < scrollCol; ++c) {
        if (!sheet->IsColumnHidden(c)) {
            x -= sheet->GetColumnWidth(c);
        }
    }
    
    for (int r = scrollRow; r < row; ++r) {
        if (!sheet->IsRowHidden(r)) {
            y += sheet->GetRowHeight(r);
        }
    }
    for (int r = row; r < scrollRow; ++r) {
        if (!sheet->IsRowHidden(r)) {
            y -= sheet->GetRowHeight(r);
        }
    }
    
    return Point2Di(x, y);
}

Rect2Df UltraCanvasSpreadsheet::CellAreaRect() const {
    const int left = showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0;
    const int top = showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0;
    return Rect2Df(gridBounds_.x + left, gridBounds_.y + top,
                   std::max(0.0f, static_cast<float>(gridBounds_.width - left)),
                   std::max(0.0f, static_cast<float>(gridBounds_.height - top)));
}

CellAddress UltraCanvasSpreadsheet::ScreenToCell(int x, int y) const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return CellAddress(0, 0);
    
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    int scrollRow = sheet->GetScrollRow();
    int scrollCol = sheet->GetScrollColumn();
    
    // Find column
    int col = scrollCol;
    int accX = startX;
    while (col < SpreadsheetLimits::MaxColumns && accX < x) {
        if (!sheet->IsColumnHidden(col)) {
            int w = sheet->GetColumnWidth(col);
            if (accX + w > x) break;
            accX += w;
        }
        ++col;
    }
    
    // Find row
    int row = scrollRow;
    int accY = startY;
    while (row < SpreadsheetLimits::MaxRows && accY < y) {
        if (!sheet->IsRowHidden(row)) {
            int h = sheet->GetRowHeight(row);
            if (accY + h > y) break;
            accY += h;
        }
        ++row;
    }
    
    return CellAddress(row, col);
}

CellRange UltraCanvasSpreadsheet::GetVisibleRange() const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return CellRange(0, 0, 0, 0);
    
    int startX = gridBounds_.x + (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int startY = gridBounds_.y + (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    int viewWidth = gridBounds_.width - (showRowHeaders_ ? SpreadsheetLimits::RowHeaderWidth : 0);
    int viewHeight = gridBounds_.height - (showColumnHeaders_ ? SpreadsheetLimits::HeaderRowHeight : 0);
    
    return sheet->GetVisibleRange(viewWidth, viewHeight);
}

bool UltraCanvasSpreadsheet::IsCellVisible(int row, int col) const {
    const auto* sheet = GetActiveSheet();
    if (!sheet || sheet->IsRowHidden(row) || sheet->IsColumnHidden(col)) return false;
    const CellRange visible = GetVisibleRange();
    // Frozen rows and columns stay on screen whatever the scroll.
    const bool rowShown = row < sheet->GetFrozenRowCount() ||
                          (row >= visible.start.row && row <= visible.end.row);
    const bool colShown = col < sheet->GetFrozenColumnCount() ||
                          (col >= visible.start.col && col <= visible.end.col);
    return rowShown && colShown;
}

Rect2Di UltraCanvasSpreadsheet::GetCellBounds(int row, int col) const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return Rect2Di(0, 0, 0, 0);
    
    Point2Di topLeft = CellToScreen(row, col);
    int width = sheet->GetColumnWidth(col);
    int height = sheet->GetRowHeight(row);

    return Rect2Di(topLeft.x, topLeft.y, width, height);
}

// ============================================================================
// SCROLLBAR GEOMETRY / MAPPING
// ============================================================================

// Scrolling is bounded to the used data range so the thumb stays usable
// (mapping the full grid of MaxRows/MaxColumns would make it effectively
// immovable). At max scroll the last used row/column reaches the top/left.
int UltraCanvasSpreadsheet::GetMaxScrollRow() const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return 0;
    return std::max(0, sheet->GetUsedRange().end.row);
}

int UltraCanvasSpreadsheet::GetMaxScrollColumn() const {
    auto* sheet = GetActiveSheet();
    if (!sheet) return 0;
    return std::max(0, sheet->GetUsedRange().end.col);
}

int UltraCanvasSpreadsheet::ScrollRowFromTrackY(int y) const {
    int maxRow = GetMaxScrollRow();
    if (maxRow <= 0 || verticalScrollBounds_.height <= 0) return 0;
    float frac = (y - verticalScrollBounds_.y) / verticalScrollBounds_.height;
    frac = std::max(0.0f, std::min(1.0f, frac));
    return static_cast<int>(frac * maxRow + 0.5f);
}

int UltraCanvasSpreadsheet::ScrollColumnFromTrackX(int x) const {
    int maxCol = GetMaxScrollColumn();
    if (maxCol <= 0 || horizontalScrollBounds_.width <= 0) return 0;
    float frac = (x - horizontalScrollBounds_.x) / horizontalScrollBounds_.width;
    frac = std::max(0.0f, std::min(1.0f, frac));
    return static_cast<int>(frac * maxCol + 0.5f);
}

// ============================================================================
// RESIZE
// ============================================================================

void UltraCanvasSpreadsheet::Arrange(const UltraCanvas::Rect2Df &newFinalRect, const CSSLayout::LayoutContext &ctx) {
    UltraCanvasUIElement::Arrange(newFinalRect, ctx);
    UpdateLayout();
}

void UltraCanvasSpreadsheet::UpdateLayout() {
    CalculateBounds();
}

void UltraCanvasSpreadsheet::CalculateBounds() {
    float x = 0, y = 0;
    float w = GetWidth(), h = GetHeight();
    
    if (showFormulaBar_) {
        formulaBarBounds_ = Rect2Di(x, y, w, formulaBarHeight_);
        y += formulaBarHeight_;
        h -= formulaBarHeight_;
    }
    
    if (showSheetTabs_) {
        sheetTabsBounds_ = Rect2Di(x, y + h - sheetTabHeight_, 
                                    w - (showScrollbars_ ? scrollbarSize_ : 0), sheetTabHeight_);
        h -= sheetTabHeight_;
    }
    
    if (showScrollbars_) {
        horizontalScrollBounds_ = Rect2Di(
            x + SpreadsheetLimits::RowHeaderWidth, 
            y + h - scrollbarSize_,
            w - SpreadsheetLimits::RowHeaderWidth - scrollbarSize_,
            scrollbarSize_);
        verticalScrollBounds_ = Rect2Di(
            x + w - scrollbarSize_, 
            y, 
            scrollbarSize_, 
            h - scrollbarSize_);
        w -= scrollbarSize_;
        h -= scrollbarSize_;
    }
    
    gridBounds_ = Rect2Di(x, y, w, h);
}

// ============================================================================
// FOCUS
// ============================================================================

bool UltraCanvasSpreadsheet::SetFocus(bool focus) {
    bool r = UltraCanvasUIElement::SetFocus(focus);
    if (!focus && IsEditing()) StopEditing(true);
    RequestRedraw();
    return r;
}

// ============================================================================
// EDITING
// ============================================================================

void UltraCanvasSpreadsheet::StartEditing() {
    CellAddress active = GetActiveCell();
    StartEditingAt(active.row, active.col);
}

Rect2Df UltraCanvasSpreadsheet::EditorRect() const {
    if (editMode_ == SpreadsheetEditMode::InCellEditing) {
        Rect2Di b = EditingCellBounds();
        const int padding = kCellPadding;
        return Rect2Df(static_cast<float>(b.x + padding),
                       static_cast<float>(b.y + 2),
                       static_cast<float>(std::max(8, b.width - 2 * padding)),
                       static_cast<float>(std::max(8, b.height - 4)));
    }
    // Formula-bar editing: the text area to the right of the name box, where
    // RenderFormulaBar draws the text when not editing (so it does not move).
    const int nameBoxWidth = 80;
    float x = formulaBarBounds_.x + nameBoxWidth + 10;
    const Rect2Di fx = FunctionMenuButtonRect();
    const float right = fx.width > 0 ? fx.x - 4.0f : formulaBarBounds_.x + formulaBarBounds_.width - 8.0f;
    return Rect2Df(x, formulaBarBounds_.y + 2,
                   std::max(8.0f, right - x),
                   std::max(8.0f, formulaBarBounds_.height - 4.0f));
}

void UltraCanvasSpreadsheet::MeasureEditText(IRenderContext* ctx) {
    // In the font it is drawn in: the editor's, or the cell's own while the
    // text is typed into the formula bar.
    FontStyle font;
    font.fontFamily = "Arial";
    font.fontSize = 11;
    if (editMode_ == SpreadsheetEditMode::Editing) {
        if (const SpreadsheetCell* cell = GetCellIfExists(editingCell_.row, editingCell_.col)) font = FontOfCell(cell->GetStyle());
    }
    ctx->PushState();
    ctx->SetFontStyle(font);
    editTextWidth_ = static_cast<int>(ctx->GetTextLineWidth(editBuffer_));
    // The arguments a formula lacks are shown behind it.
    if (cellEditor && !cellEditor->GetCompletionHint().empty())
        editTextWidth_ += static_cast<int>(ctx->GetTextLineWidth(cellEditor->GetCompletionHint()));
    ctx->PopState();
}

Rect2Di UltraCanvasSpreadsheet::EditingCellBounds() const {
    Rect2Di bounds = GetCellBounds(editingCell_.row, editingCell_.col);
    const auto* sheet = GetActiveSheet();
    if (!sheet) return bounds;
    if (const MergedCell* merge = sheet->GetMergedCell(editingCell_.row, editingCell_.col)) {
        if (merge->IsTopLeft(editingCell_.row, editingCell_.col)) {
            const Rect2Di whole = sheet->GetCellBounds(editingCell_.row, editingCell_.col);
            bounds.width = whole.width;
            bounds.height = whole.height;
        }
    }
    // Whole columns more, as many as the text needs, up to the grid's edge.
    const int needed = editTextWidth_ + 2 * kCellPadding + 4;
    const int edge = static_cast<int>(gridBounds_.x + gridBounds_.width);
    for (int col = editingCell_.col + 1; bounds.width < needed && col < SpreadsheetLimits::MaxColumns; ++col) {
        if (bounds.x + bounds.width >= edge) break;
        if (!sheet->IsColumnHidden(col)) bounds.width += sheet->GetColumnWidth(col);
    }
    if (bounds.x + bounds.width > edge) bounds.width = std::max(8, edge - bounds.x);
    return bounds;
}

void UltraCanvasSpreadsheet::PositionCellEditor() {
    if (!cellEditor) return;
    PlaceChildAt(cellEditor, EditorRect());
}

// The editor's look, when it is made and when the theme changes under it.
void UltraCanvasSpreadsheet::StyleCellEditor() {
    // The list of function names, in the theme's colours over the sheet.
    AutoCompleteStyle names = AutoCompleteStyle::FromTheme();
    names.minPopupWidth = 340;
    names.maxPopupWidth = 520;
    names.itemHeight = 22.0f;
    cellEditor->SetAutocompleteStyle(names);
    TextInputStyle ts;
    // The sheet paints the cell (or the formula bar) behind it; the editor
    // contributes the text, caret and selection.
    ts.backgroundColor = style_.pageColor;
    ts.borderWidth = 0;
    ts.borderRadius = 0;
    ts.textColor = style_.textColor;
    ts.caretColor = style_.textColor;
    ts.selectionColor = UltraCanvasTheme::Accented(style_.selectionBorderColor).WithAlpha(100);
    ts.fontStyle.fontFamily = "Arial";
    ts.fontStyle.fontSize = 11;
    ts.paddingLeft = 0;
    ts.paddingRight = 0;
    ts.paddingTop = 0;
    ts.paddingBottom = 0;
    cellEditor->SetStyle(ts);
}

void UltraCanvasSpreadsheet::BuildCellEditor(const std::string& initialText,
                                             bool selectAll) {
    DestroyCellEditor();
    cellEditor = CreateAutoComplete(GetIdentifier() + "-cell-editor", 0, 0, 10, 10);
    editTextWidth_ = 0;
    cellEditor->SetTabCompletes(true);
    StyleCellEditor();
    cellEditor->SetShowValidationState(false);
    // Attach and size before filling: SetText() scrolls the field to keep the
    // caret visible, measured against whatever width it has at the time.
    AddChild(cellEditor);
    PositionCellEditor();
    cellEditor->SetText(initialText);
    cellEditor->onRequestSuggestions = [this](const std::string&) { return FormulaNameSuggestions(); };
    cellEditor->onApplyItem = [this](int, const AutoCompleteItem& item) { return ApplyFormulaName(item.value); };
    cellEditor->onRightClick = [this](const UCEvent& event) { return ShowEditorSpellMenu(event); };
    cellEditor->onTextChanged = [this](const std::string& s) {
        const std::string before = std::exchange(editBuffer_, s);   // the formula preview reads this
        CheckEditorSpelling();
        CorrectEditorTyping(before);
        if (onFormulaBarChange) onFormulaBarChange();
        Invalidate();
    };
    // A caret moved by the keys or the mouse moves the function hint along.
    cellEditor->onSelectionChanged = [this](size_t start, size_t end) {
        editorSelStart_ = start;
        editorSelEnd_ = end;
        Invalidate();
    };
    cellEditor->onEnterPressed = [this](const std::string&) {
        // Ctrl+Shift+Enter on a formula: a legacy array formula over the
        // selection (or the cell alone), as in Excel.
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (app && app->IsCtrlHeld() && app->IsShiftHeld() && !editBuffer_.empty() && editBuffer_[0] == '=') {
            const std::string formula = CompleteEnteredFormula(editBuffer_);
            const CellAddress at = editingCell_;
            CellRange range = GetSelection();
            if (!range.Contains(at.row, at.col)) range = CellRange(at.row, at.col, at.row, at.col);
            StopEditing(false);
            if (auto* sheet = GetActiveSheet()) {
                if (recordingUndo_) RecordRangeChange(range);
                sheet->SetArrayFormula(range, formula);
                Recalculate();
            }
            return true;
        }
        StopEditing(true);
        if (!IsEditing()) MoveActiveCell(1, 0);   // Retry edits a refused entry again
        return true;
    };
    cellEditor->onEscapePressed = [this]() {
        CancelEditing();
        return true;
    };
    cellEditor->SetFocus(true);
    if (selectAll) cellEditor->SelectAll();
    else           cellEditor->SetSelection(initialText.size(), initialText.size());
    editBuffer_ = initialText;
    CheckEditorSpelling();
}

void UltraCanvasSpreadsheet::DestroyCellEditor() {
    if (!cellEditor) return;
    auto editor = cellEditor;
    cellEditor.reset();
    // Enter / Escape reach us from inside the editor's own key handler, so
    // detaching must not drop the last reference while that frame runs.
    editor->CloseAutocompletePopup();
    editor->onRequestSuggestions = nullptr;
    editor->onApplyItem = nullptr;
    editor->onRightClick = nullptr;
    editor->onTextChanged = nullptr;
    editor->onSelectionChanged = nullptr;
    editor->onEnterPressed = nullptr;
    editor->onEscapePressed = nullptr;
    pointingReference_ = false;
    pointRefText_.clear();
    proposedArgument_.clear();
    RemoveChild(editor);
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([editor]() {});
    }
}

void UltraCanvasSpreadsheet::StartEditingAt(int row, int col) {
    if (IsEditing()) {
        StopEditing(true);
    }
    if (RefusePivotEdit(CellRange(row, col, row, col))) return;
    
    editingCell_ = CellAddress(row, col);
    editMode_ = SpreadsheetEditMode::Editing;
    
    std::string initial;
    if (auto* cell = GetCellIfExists(row, col)) {
        initial = cell->GetEditText();
    }
    BuildCellEditor(initial, false);

    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
}

bool UltraCanvasSpreadsheet::IsPointedReferenceLive() const {
    // Live while nothing but pointing has touched the text or the caret.
    return cellEditor && !pointRefText_.empty() && !cellEditor->HasSelection() &&
           cellEditor->GetCaretPosition() == pointRefEnd_ &&
           cellEditor->GetText() == pointRefText_;
}

bool UltraCanvasSpreadsheet::GetPointReferenceSpan(size_t& start, size_t& end) const {
    if (!cellEditor || !IsEditing()) return false;
    if (IsPointedReferenceLive()) {
        start = pointRefStart_;
        end = pointRefEnd_;
        return true;
    }
    const std::string text = cellEditor->GetText();
    start = end = std::min(cellEditor->GetCaretPosition(), text.size());
    // A selection is replaced, as typing would replace it - when the span the
    // editor last reported is still what it has selected.
    if (cellEditor->HasSelection() && editorSelStart_ < editorSelEnd_ && editorSelEnd_ <= text.size() &&
        text.compare(editorSelStart_, editorSelEnd_ - editorSelStart_, cellEditor->GetSelectedText()) == 0) {
        start = editorSelStart_;
        end = editorSelEnd_;
    }
    return FormulaAcceptsReferenceAt(text, start, end);
}

void UltraCanvasSpreadsheet::PointReference(const CellAddress& anchor, const CellAddress& to,
                                            size_t start, size_t end, const std::string& prefix) {
    if (!cellEditor) return;
    // Addresses on the edited sheet, so without a sheet name.
    const CellRange range(CellAddress(anchor.row, anchor.col), CellAddress(to.row, to.col));
    const std::string reference = range.IsSingleCell() ? range.start.ToString() : range.ToString();

    std::string text = cellEditor->GetText();
    start = std::min(start, text.size());
    end = std::min(std::max(end, start), text.size());
    text.replace(start, end - start, prefix + reference);
    pointAnchor_ = CellAddress(anchor.row, anchor.col);
    pointRefStart_ = start + prefix.size();
    pointRefEnd_ = pointRefStart_ + reference.size();
    pointRefText_ = text;

    cellEditor->SetText(text);
    cellEditor->SetSelection(pointRefEnd_, pointRefEnd_);
    cellEditor->SetFocus(true);   // the press focused the grid; typing goes on in the formula
    editBuffer_ = text;
    if (onFormulaBarChange) onFormulaBarChange();
    if (onStatusChange) onStatusChange("Point: " + reference);
    Invalidate();
}

void UltraCanvasSpreadsheet::AutoScrollForDrag(int x, int y) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const Rect2Df area = CellAreaRect();
    int row = sheet->GetScrollRow();
    int col = sheet->GetScrollColumn();
    if (y >= area.y + area.height)  row = std::min(row + 1, SpreadsheetLimits::MaxRows - 1);
    else if (y < area.y && row > 0) --row;
    if (x >= area.x + area.width)   col = std::min(col + 1, SpreadsheetLimits::MaxColumns - 1);
    else if (x < area.x && col > 0) --col;
    if (row != sheet->GetScrollRow() || col != sheet->GetScrollColumn()) {
        sheet->SetScrollPosition(row, col);
        Invalidate();
    }
}

void UltraCanvasSpreadsheet::StartInCellEditing() {
    CellAddress active = GetActiveCell();
    if (RefusePivotEdit(CellRange(active.row, active.col, active.row, active.col))) return;
    editingCell_ = active;
    editMode_ = SpreadsheetEditMode::InCellEditing;
    
    std::string initial;
    if (auto* cell = GetCellIfExists(active.row, active.col)) {
        initial = cell->GetEditText();
    }
    BuildCellEditor(initial, false);

    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
}

void UltraCanvasSpreadsheet::StopEditing(bool confirm) {
    if (!IsEditing()) return;

    ++stopEditingDepth_;
    if (confirm) {
        CommitEdit();
    }
    
    editMode_ = SpreadsheetEditMode::Normal;
    DestroyCellEditor();
    editBuffer_.clear();
    SetFocus(true);   // the grid takes the keyboard back for navigation

    UpdateFormulaBar();
    Invalidate();
    --stopEditingDepth_;

    // An answer to a refused entry that came while the edit was ending.
    if (stopEditingDepth_ == 0 && !afterEditEnds_.empty()) {
        auto actions = std::move(afterEditEnds_);
        afterEditEnds_.clear();
        for (auto& action : actions) action();
    }
}

void UltraCanvasSpreadsheet::CancelEditing() {
    StopEditing(false);
}

void UltraCanvasSpreadsheet::CommitEdit() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const int row = editingCell_.row;
    const int col = editingCell_.col;
    // An entry left as it was opened - F2, then Enter - changes nothing.
    if (const SpreadsheetCell* cell = sheet->GetCellIfExists(row, col)) {
        if (!editBuffer_.empty() && cell->GetValueType() != CellValueType::Error && editBuffer_ == cell->GetEditText()) return;
    }
    // The brackets a formula lacks.
    const std::string entered = CompleteEnteredFormula(editBuffer_);

    // What the cell held, to put back if its rule refuses the entry.
    SpreadsheetUndoAction before;
    before.type = UndoActionType::CellValueChange;
    before.sheetName = sheet->GetName();
    before.sheetId = sheet->GetId();
    before.range = CellRange(row, col, row, col);
    before.cellData = sheet->CopyCells(before.range);
    const uint64_t serialBefore = undoPushSerial_;

    if (entered.empty()) {
        // The value goes, the format stays.
        if (SpreadsheetCell* cell = sheet->GetCellIfExists(row, col); cell && !cell->IsEmpty()) {
            if (recordingUndo_) RecordRangeChange(before.range);
            sheet->ClearRangeContents(before.range);
            if (formulaEngine_) formulaEngine_->MarkDirty(CellAddress(row, col), sheet->GetName());
            Recalculate();
            if (onCellChange) onCellChange(row, col);
        }
    } else if (entered[0] == '=') {
        SetCellFormula(row, col, entered);
    } else {
        SetCellFromEntry(row, col, entered);
    }
    CheckEnteredValue(row, col, entered, editMode_, before, serialBefore);
    CorrectCellEntry(row, col, entered);
}

bool UltraCanvasSpreadsheet::PersonWritesDecimalComma() {
    // The interface language's rule, or that of the locale the numbers are
    // shown in: "1,5" is one and a half to either.
    return LocaleUsesDecimalComma() || UltraLocalisation::DecimalSeparator() == ",";
}

void UltraCanvasSpreadsheet::SetCellFromEntry(int row, int col, const std::string& text) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    if (recordingUndo_) RecordRangeChange(CellRange(row, col, row, col));
    sheet->SetCellValueFromString(row, col, text, PersonWritesDecimalComma());   // fires onCellChange
    if (formulaEngine_) {
        formulaEngine_->MarkDirty(CellAddress(row, col), sheet->GetName());
    }
    Recalculate();
}

// ============================================================================
// DATA VALIDATION
// ============================================================================

void UltraCanvasSpreadsheet::RunAfterEditEnds(std::function<void()> action) {
    if (stopEditingDepth_ == 0) {
        action();
        return;
    }
    // Inside StopEditing: the caller of StopEditing (Enter, Tab, a click)
    // still has its own step to take - move the active cell - and the answer
    // must come after it, or Retry's editor would sit on a cell the selection
    // has left. With an application, after the event; without one, when
    // StopEditing returns.
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
        if (!weakSelf.expired()) {
            app->PostToUIThread([weakSelf, action = std::move(action)]() {
                if (weakSelf.lock()) action();
            });
            return;
        }
    }
    afterEditEnds_.push_back(std::move(action));
}

void UltraCanvasSpreadsheet::CheckEnteredValue(int row, int col, const std::string& entered,
                                               SpreadsheetEditMode mode,
                                               const SpreadsheetUndoAction& before,
                                               uint64_t serialBefore) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const DataValidation* rule = sheet->GetEffectiveValidation(row, col);
    if (!rule || !rule->IsValid() || !rule->showErrorAlert) return;

    ValidationFailure failure;
    if (sheet->ValidateCell(row, col, &failure.message)) return;
    failure.row = row;
    failure.col = col;
    failure.enteredText = entered;
    failure.rule = *rule;

    // The commit's own undo step, taken back with the entry when it is refused.
    const bool tookUndoStep = undoPushSerial_ == serialBefore + 1;
    const uint64_t serialAfter = undoPushSerial_;

    // The answer may come long after this returns (a dialog), so it holds the
    // grid weakly. Elements are owned by a shared_ptr (AGENTS.md); one that is
    // not cannot be answered later, and its entry stands.
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    if (weakSelf.expired()) return;
    auto answered = std::make_shared<bool>(false);
    auto answer = [weakSelf, answered, failure, mode, before, tookUndoStep,
                   serialAfter](ValidationAnswer reply) {
        if (*answered) return;   // once
        *answered = true;
        auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
        if (!self) return;
        self->RunAfterEditEnds([weakSelf, reply, failure, mode, before, tookUndoStep, serialAfter]() {
            auto grid = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (grid) grid->ResolveValidationFailure(reply, failure, mode, before, tookUndoStep, serialAfter);
        });
    };
    if (onValidationFailed) onValidationFailed(failure, answer);
    else AskValidationFailure(failure, answer);
}

void UltraCanvasSpreadsheet::ResolveValidationFailure(ValidationAnswer answer, const ValidationFailure& failure,
                                                      SpreadsheetEditMode mode,
                                                      const SpreadsheetUndoAction& before,
                                                      bool tookUndoStep, uint64_t serialAfter) {
    if (answer == ValidationAnswer::Accept && failure.rule.alertStyle == ValidationAlertStyle::Stop) {
        answer = ValidationAnswer::Cancel;   // a Stop rule never keeps the entry
    }
    if (answer == ValidationAnswer::Accept) return;

    // The entry is refused: the old value goes back, and the entry's undo
    // step with it - unless something else has been done since, when the
    // step stays and the restore is simply applied.
    SpreadsheetSheet* sheet = FindUndoSheet(before);
    if (!sheet) return;
    if (tookUndoStep && undoPushSerial_ == serialAfter && !undoStack_.empty()) {
        undoStack_.pop();
    }
    {
        UndoRecordingPause pause(*this);
        ApplyUndo(before);
    }
    if (sheet->onCellChange) sheet->onCellChange(failure.row, failure.col);
    if (onUndoStackChange) onUndoStackChange();
    UpdateFormulaBar();
    Invalidate();

    if (answer != ValidationAnswer::Retry) return;
    // Retry: the entry back in an editor on its cell, all of it selected, so
    // typing replaces it.
    if (GetActiveSheet() != sheet || IsEditing()) return;
    SelectCell(failure.row, failure.col);
    EnsureCellVisible(failure.row, failure.col);
    if (mode == SpreadsheetEditMode::InCellEditing) StartInCellEditing();
    else StartEditingAt(failure.row, failure.col);
    SetEditBuffer(failure.enteredText);
    if (cellEditor) cellEditor->SelectAll();
}

std::vector<std::string> UltraCanvasSpreadsheet::GetValidationListItems(int row, int col) const {
    const auto* sheet = GetActiveSheet();
    const DataValidation* rule = sheet ? sheet->GetEffectiveValidation(row, col) : nullptr;
    if (!rule || rule->type != ValidationType::List || !rule->showDropdown) return {};
    return sheet->GetValidationListItems(row, col);   // its own list, or the cells it names
}

bool UltraCanvasSpreadsheet::ChooseValidationListItem(int row, int col, const std::string& item) {
    const auto items = GetValidationListItems(row, col);
    if (std::find(items.begin(), items.end(), item) == items.end()) return false;
    if (IsEditing()) StopEditing(true);
    SetCellFromEntry(row, col, item);
    UpdateFormulaBar();
    Invalidate();
    return true;
}

Rect2Di UltraCanvasSpreadsheet::ValidationListButtonRect() const {
    const auto* sheet = GetActiveSheet();
    if (!sheet || IsEditing()) return Rect2Di(0, 0, 0, 0);
    const CellAddress active = GetActiveCell();
    if (!IsCellVisible(active.row, active.col)) return Rect2Di(0, 0, 0, 0);
    if (GetValidationListItems(active.row, active.col).empty()) return Rect2Di(0, 0, 0, 0);
    // Just right of the cell, as tall as it (the fill handle's corner wins
    // where the two meet).
    const Rect2Di cell = GetCellBounds(active.row, active.col);
    const int width = 16;
    return Rect2Di(cell.x + cell.width + 1, cell.y, width, std::max(8, cell.height));
}

void UltraCanvasSpreadsheet::RenderValidationListButton(IRenderContext* ctx) {
    const Rect2Di button = ValidationListButtonRect();
    if (button.width <= 0) return;
    ctx->PushState();
    ctx->ClipRect(CellAreaRect());
    ctx->SetFillPaint(style_.headerBackgroundColor);
    ctx->FillRectangle(Rect2Df(button.x, button.y, button.width, button.height));
    ctx->SetStrokePaint(style_.controlBorderColor);
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRectangle(Rect2Df(button.x + 0.5f, button.y + 0.5f, button.width - 1.0f, button.height - 1.0f));
    const double cx = button.x + button.width * 0.5;
    const double cy = button.y + button.height * 0.5;
    ctx->SetFillPaint(style_.headerTextColor);
    ctx->FillLinePath({ Point2Dd(cx - 4, cy - 2), Point2Dd(cx + 4, cy - 2), Point2Dd(cx, cy + 3) });
    ctx->PopState();
}

void UltraCanvasSpreadsheet::SetEditBuffer(const std::string& text) {
    editBuffer_ = text;
    if (cellEditor) {
        cellEditor->SetText(text);
        cellEditor->SetSelection(text.size(), text.size());
    }
    if (onFormulaBarChange) onFormulaBarChange();
    Invalidate();
}

void UltraCanvasSpreadsheet::InsertTextAtCursor(const std::string& text) {
    // The editor owns the caret, so an insert is placed through it.
    if (cellEditor) {
        std::string cur = cellEditor->GetText();
        size_t at = std::min(cellEditor->GetCaretPosition(), cur.size());
        cur.insert(at, text);
        cellEditor->SetText(cur);
        cellEditor->SetSelection(at + text.size(), at + text.size());
        editBuffer_ = cur;
    }
    if (onFormulaBarChange) onFormulaBarChange();
}

// ============================================================================
// NAVIGATION
// ============================================================================
// A move by the keyboard (arrows, Enter, Tab, Home, End, Page Up / Down,
// Ctrl+arrow) selects the cell it lands on: moving only the active cell left
// the old range selected, so the next Bold or number format went to the cell
// the caret had left.

void UltraCanvasSpreadsheet::MoveActiveCell(int rowDelta, int colDelta) {
    CellAddress active = GetActiveCell();
    int newRow = std::max(0, std::min(active.row + rowDelta, SpreadsheetLimits::MaxRows - 1));
    int newCol = std::max(0, std::min(active.col + colDelta, SpreadsheetLimits::MaxColumns - 1));
    
    SelectCell(newRow, newCol);
    EnsureCellVisible(newRow, newCol);
}

void UltraCanvasSpreadsheet::ExtendSelectionBy(int rowDelta, int colDelta) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    const CellAddress active = GetActiveCell();
    const CellRange range = GetSelection();
    // The corner that moves is the one across the range from the active cell.
    CellAddress corner(active.row == range.start.row ? range.end.row : range.start.row,
                       active.col == range.start.col ? range.end.col : range.start.col);
    corner.row = std::max(0, std::min(corner.row + rowDelta, SpreadsheetLimits::MaxRows - 1));
    corner.col = std::max(0, std::min(corner.col + colDelta, SpreadsheetLimits::MaxColumns - 1));
    sheet->SelectRange(CellRange(std::min(active.row, corner.row), std::min(active.col, corner.col),
                                 std::max(active.row, corner.row), std::max(active.col, corner.col)));
    sheet->SetActiveCell(active);
    EnsureCellVisible(corner.row, corner.col);
}

void UltraCanvasSpreadsheet::MoveToCellBegin() {
    SelectCell(0, 0);
    ScrollToCell(0, 0);
}

void UltraCanvasSpreadsheet::MoveToCellEnd() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange used = sheet->GetUsedRange();
    SelectCell(used.end.row, used.end.col);
    EnsureCellVisible(used.end.row, used.end.col);
}

void UltraCanvasSpreadsheet::MoveToRowBegin() {
    CellAddress active = GetActiveCell();
    SelectCell(active.row, 0);
    EnsureCellVisible(active.row, 0);
}

void UltraCanvasSpreadsheet::MoveToRowEnd() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellAddress active = GetActiveCell();
    CellRange used = sheet->GetUsedRange();
    int endCol = std::max(0, used.end.col);
    
    SelectCell(active.row, endCol);
    EnsureCellVisible(active.row, endCol);
}

void UltraCanvasSpreadsheet::MoveToDataRegionEdge(int rowDir, int colDir) {
    // Ctrl+Arrow behavior - move to edge of data region
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellAddress active = GetActiveCell();
    int row = active.row;
    int col = active.col;
    
    bool startedOnData = sheet->HasCell(row, col) && !sheet->GetCellIfExists(row, col)->IsEmpty();
    
    while (true) {
        int nextRow = row + rowDir;
        int nextCol = col + colDir;
        
        if (nextRow < 0 || nextRow >= SpreadsheetLimits::MaxRows ||
            nextCol < 0 || nextCol >= SpreadsheetLimits::MaxColumns) {
            break;
        }
        
        bool hasData = sheet->HasCell(nextRow, nextCol) && 
                       !sheet->GetCellIfExists(nextRow, nextCol)->IsEmpty();
        
        if (startedOnData && !hasData) {
            break;
        }
        if (!startedOnData && hasData) {
            row = nextRow;
            col = nextCol;
            break;
        }
        
        row = nextRow;
        col = nextCol;
    }
    
    SelectCell(row, col);
    EnsureCellVisible(row, col);
}

void UltraCanvasSpreadsheet::PageUp() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange visible = GetVisibleRange();
    int pageRows = visible.end.row - visible.start.row;
    MoveActiveCell(-pageRows, 0);
}

void UltraCanvasSpreadsheet::PageDown() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange visible = GetVisibleRange();
    int pageRows = visible.end.row - visible.start.row;
    MoveActiveCell(pageRows, 0);
}

void UltraCanvasSpreadsheet::ScrollToCell(int row, int col) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    sheet->SetScrollPosition(row, col);
    Invalidate();
}

void UltraCanvasSpreadsheet::EnsureCellVisible(int row, int col) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange visible = GetVisibleRange();
    int scrollRow = sheet->GetScrollRow();
    int scrollCol = sheet->GetScrollColumn();
    
    if (row < visible.start.row) {
        scrollRow = row;
    } else if (row > visible.end.row - 1) {
        scrollRow = row - (visible.end.row - visible.start.row) + 1;
    }
    
    if (col < visible.start.col) {
        scrollCol = col;
    } else if (col > visible.end.col - 1) {
        scrollCol = col - (visible.end.col - visible.start.col) + 1;
    }
    
    sheet->SetScrollPosition(std::max(0, scrollRow), std::max(0, scrollCol));
    Invalidate();
}

// ============================================================================
// COLUMN/ROW OPERATIONS
// ============================================================================

int UltraCanvasSpreadsheet::GetColumnWidth(int col) const {
    auto* sheet = GetActiveSheet();
    return sheet ? sheet->GetColumnWidth(col) : SpreadsheetLimits::DefaultColumnWidth;
}

void UltraCanvasSpreadsheet::SetColumnWidth(int col, int width) {
    if (auto* sheet = GetActiveSheet()) {
        sheet->SetColumnWidth(col, width);
        Invalidate();
    }
}

void UltraCanvasSpreadsheet::AutoFitColumnWidth(int col) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;

    sheet->AutoFitColumnWidth(col, MakeSpreadsheetTextMeasurer(GetRenderContext()));
    // Double-clicking a header divider is the user sizing the column, so the
    // result must survive the next auto-width pass.
    sheet->GetOrCreateColumnDefinition(col).explicitWidth = true;
    Invalidate();
}

void UltraCanvasSpreadsheet::AutoFitUnsizedColumns() {
    CellTextMeasureFn measure = MakeSpreadsheetTextMeasurer(GetRenderContext());
    if (!measure) {
        // No window yet: defer to the first render rather than fitting columns
        // against guessed metrics.
        autoFitPending_ = true;
        return;
    }
    for (auto& sheet : sheets_) {
        if (sheet) sheet->AutoFitUnsizedColumns(measure);
    }
    Invalidate();
}

int UltraCanvasSpreadsheet::GetRowHeight(int row) const {
    auto* sheet = GetActiveSheet();
    return sheet ? sheet->GetRowHeight(row) : SpreadsheetLimits::DefaultRowHeight;
}

void UltraCanvasSpreadsheet::SetRowHeight(int row, int height) {
    if (auto* sheet = GetActiveSheet()) {
        sheet->SetRowHeight(row, height);
        Invalidate();
    }
}

void UltraCanvasSpreadsheet::AutoFitRowHeight(int row) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    // For now, use default height - proper implementation would calculate based on content
    sheet->SetRowHeight(row, SpreadsheetLimits::DefaultRowHeight);
    Invalidate();
}

// ============================================================================
// CLIPBOARD
// ============================================================================

void UltraCanvasSpreadsheet::Copy() {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    // A selected chart is what is copied: a static chart for a document or
    // a slide, a picture and its data for other programs.
    if (const int chart = GetSelectedChart(); chart >= 0) {
        const SpreadsheetChart* copied = GetChart(chart);
        const Rect2Di box = GetChartBounds(chart);
        if (copied) CopyChartToClipboard(copied->chart, box.width, box.height);
        return;
    }
    ClearClipboardChart();
    // A selected picture: its bytes as an image, for this grid's Paste and
    // for other programs.
    if (const int index = GetSelectedPicture(); index >= 0) {
        const SpreadsheetPicture* picture = GetPicture(index);
        if (picture && picture->HasData()) {
            if (HasClipboardData()) ClearClipboard();
            if (UltraCanvasClipboard* clipboard = GetClipboard()) clipboard->SetImage(*picture->data, picture->mimeType);
        }
        return;
    }

    clipboardRange_ = GetSelection();
    clipboardSheetName_ = sheet->GetName();
    clipboardOp_ = ClipboardOperation::Copy;
    clipboardData_ = sheet->CopyCells(clipboardRange_);
    // Other programs get the cells as text and as a table; a paste here
    // knows its own copy by that text.
    clipboardText_ = RangeAsText(clipboardRange_);
    SetClipboardHtml(RangeAsHtml(clipboardRange_), clipboardText_);

    Invalidate();
}

void UltraCanvasSpreadsheet::Cut() {
    if (const int chart = GetSelectedChart(); chart >= 0) {
        Copy();
        RemoveChart(chart);
        return;
    }
    if (const int picture = GetSelectedPicture(); picture >= 0) {
        Copy();
        RemovePicture(picture);
        return;
    }
    Copy();
    if (RefusePivotEdit(GetSelection())) return;   // copied, but not taken away
    clipboardOp_ = ClipboardOperation::Cut;
    Invalidate();   // the cells go pale until they are pasted (IsCutCell)
}

namespace {

std::string WithoutCarriageReturns(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

std::string EscapeHtmlText(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\n': out += "<br>"; break;
            default: out += c;
        }
    }
    return out;
}

} // namespace

void UltraCanvasSpreadsheet::Paste() {
    // The grid's own copy while the system clipboard still holds it (or
    // there is no system clipboard); else what another program put there.
    std::string text;
    const bool haveText = GetClipboardText(text);
    if (HasClipboardData() && (!haveText || WithoutCarriageReturns(text) == WithoutCarriageReturns(clipboardText_))) {
        PasteSpecial(PasteOptions());
        return;
    }
    // Another program copied since: the grid's own copy is stale, and its
    // outline goes.
    if (HasClipboardData()) ClearClipboard();
    // A picture (a screenshot, a picture copied here or in another program,
    // picture files copied in a file manager) is pasted as a picture.
    if (PastePictures()) return;
    std::string html;
    if (GetClipboardHtml(html) && PasteHtml(html)) return;
    if (haveText) PasteText(text);
}

void UltraCanvasSpreadsheet::PasteSpecial(const PasteOptions& options) {
    if (!HasClipboardData()) return;
    
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellAddress dest = GetActiveCell();
    size_t width = 0;
    for (const auto& row : clipboardData_) width = std::max(width, row.size());
    if (!clipboardData_.empty() && width > 0) {
        const CellRange target(dest.row, dest.col,
                               std::min(dest.row + static_cast<int>(clipboardData_.size()) - 1, SpreadsheetLimits::MaxRows - 1),
                               std::min(dest.col + static_cast<int>(width) - 1, SpreadsheetLimits::MaxColumns - 1));
        if (RefusePivotEdit(target)) return;
        if (recordingUndo_) RecordRangeChange(target);   // a paste is undone
    }
    // A copied formula's references move with it; a cut one's stay on the
    // cells they named, as the cells themselves moved.
    const bool cut = clipboardOp_ == ClipboardOperation::Cut;
    sheet->PasteCells(dest, clipboardData_, options,
                      cut ? std::nullopt : std::optional<CellAddress>(clipboardRange_.start));
    if (formulaEngine_) {
        for (size_t r = 0; r < clipboardData_.size(); ++r) {
            for (size_t c = 0; c < clipboardData_[r].size(); ++c) {
                const int row = dest.row + static_cast<int>(r), col = dest.col + static_cast<int>(c);
                SpreadsheetCell* cell = sheet->GetCellIfExists(row, col) ? sheet->GetCell(row, col) : nullptr;
                if (!cell || !cell->HasFormula()) continue;
                cell->SetParsedFormula(formulaEngine_->ParseFormula(cell->GetFormulaText(), CellAddress(row, col)));
                formulaEngine_->UpdateDependencies(cell, sheet->GetName());
                formulaEngine_->MarkDirty(CellAddress(row, col), sheet->GetName());
            }
        }
    }
    
    if (clipboardOp_ == ClipboardOperation::Cut) {
        // Clear original cells
        if (auto* srcSheet = GetSheetByName(clipboardSheetName_)) {
            if (srcSheet == sheet && recordingUndo_) RecordRangeChange(clipboardRange_);
            srcSheet->ClearRange(clipboardRange_);
        }
        ClearClipboard();
    }

    Recalculate();   // pasted formulas, and the formulas that read the pasted cells
    Invalidate();
}

std::string UltraCanvasSpreadsheet::RangeAsText(const CellRange& range) const {
    // As spreadsheets copy it: the shown values, a tab between cells, a line
    // per row; a value holding a tab, a line break or a quote is quoted.
    std::string out;
    for (int row = range.start.row; row <= range.end.row; ++row) {
        if (row > range.start.row) out += '\n';
        for (int col = range.start.col; col <= range.end.col; ++col) {
            if (col > range.start.col) out += '\t';
            const std::string value = GetCellDisplayValue(row, col);
            if (value.find_first_of("\t\n\"") == std::string::npos) { out += value; continue; }
            out += '"';
            for (char c : value) { if (c == '"') out += '"'; out += c; }
            out += '"';
        }
    }
    return out;
}

std::string UltraCanvasSpreadsheet::RangeAsHtml(const CellRange& range) const {
    std::string out = "<table>";
    for (int row = range.start.row; row <= range.end.row; ++row) {
        out += "<tr>";
        for (int col = range.start.col; col <= range.end.col; ++col) {
            std::string style;
            if (const SpreadsheetCell* cell = GetCellIfExists(row, col)) {
                const CellFont& font = cell->GetStyle().font;
                if (font.bold) style += "font-weight:bold;";
                if (font.italic) style += "font-style:italic;";
                if (cell->IsNumeric()) style += "text-align:right;";
            }
            out += style.empty() ? "<td>" : "<td style=\"" + style + "\">";
            out += EscapeHtmlText(GetCellDisplayValue(row, col));
            out += "</td>";
        }
        out += "</tr>";
    }
    out += "</table>";
    return out;
}

bool UltraCanvasSpreadsheet::PasteHtml(const std::string& html) {
    // The table's rows, a cell spanning columns or rows keeping the cells it
    // covers free (UltraCanvasOfficeClipboard.h).
    ClipboardCellRows grid;
    if (!ClipboardTableFromHtml(html, grid)) return false;
    return PasteValues(grid);
}

bool UltraCanvasSpreadsheet::PasteText(const std::string& given) {
    std::string text = WithoutCarriageReturns(given);
    while (!text.empty() && text.back() == '\n') text.pop_back();   // the line end after the last row
    if (text.empty()) return false;
    // Tabs between cells as spreadsheets copy them; else a comma or a
    // semicolon list; else one value per line.
    CSVImportOptions options;
    const bool tabs = text.find('\t') != std::string::npos;
    if (tabs) options.SetSingleSeparator('\t');
    else if (text.find(';') != std::string::npos && text.find(',') == std::string::npos) options.SetSingleSeparator(';');
    else if (text.find(',') != std::string::npos && text.find('\n') != std::string::npos) options.SetSingleSeparator(',');
    else options.SetSingleSeparator('\t');   // a single value, or values a line each: not split
    std::vector<std::vector<std::string>> rows;
    for (const CSVRow& row : CSVParse(text, options)) {
        std::vector<std::string> values;
        for (const CSVField& field : row) values.push_back(field.text);
        rows.push_back(std::move(values));
    }
    return PasteValues(rows);
}

bool UltraCanvasSpreadsheet::PasteValues(const std::vector<std::vector<std::string>>& rows) {
    auto* sheet = GetActiveSheet();
    if (!sheet || rows.empty()) return false;
    size_t width = 0;
    for (const auto& row : rows) width = std::max(width, row.size());
    if (width == 0) return false;
    const CellAddress dest = GetActiveCell();
    const CellRange target(dest.row, dest.col,
                           std::min(dest.row + static_cast<int>(rows.size()) - 1, SpreadsheetLimits::MaxRows - 1),
                           std::min(dest.col + static_cast<int>(width) - 1, SpreadsheetLimits::MaxColumns - 1));
    if (RefusePivotEdit(target)) return false;
    if (recordingUndo_) RecordRangeChange(target);
    {
        UndoRecordingPause pause(*this);   // the one step above covers every cell
        for (int r = target.start.row; r <= target.end.row; ++r) {
            const auto& values = rows[static_cast<size_t>(r - target.start.row)];
            for (int c = target.start.col; c <= target.end.col; ++c) {
                const size_t index = static_cast<size_t>(c - target.start.col);
                const std::string value = index < values.size() ? values[index] : std::string();
                if (value.empty()) {
                    if (sheet->GetCellIfExists(r, c)) sheet->ClearRangeContents(CellRange(r, c, r, c));   // keeps its format
                } else if (value.size() > 1 && value[0] == '=') {
                    SetCellFormula(r, c, value);
                } else {
                    sheet->SetCellValueFromString(r, c, value, PersonWritesDecimalComma());
                }
            }
        }
    }
    if (formulaEngine_) formulaEngine_->MarkRangeDirty(target, sheet->GetName());
    Select(target);
    Recalculate();
    Invalidate();
    return true;
}

void UltraCanvasSpreadsheet::ClearClipboard() {
    clipboardOp_ = ClipboardOperation::NoOperation;
    clipboardData_.clear();
    Invalidate();
}

// ============================================================================
// FORMATTING
// ============================================================================

void UltraCanvasSpreadsheet::SetSelectionBold(bool bold) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange sel = GetFormattingRange();
    for (int row = sel.start.row; row <= sel.end.row; ++row) {
        for (int col = sel.start.col; col <= sel.end.col; ++col) {
            sheet->GetCell(row, col)->SetBold(bold);
        }
    }
    Invalidate();
}

void UltraCanvasSpreadsheet::SetSelectionItalic(bool italic) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange sel = GetFormattingRange();
    for (int row = sel.start.row; row <= sel.end.row; ++row) {
        for (int col = sel.start.col; col <= sel.end.col; ++col) {
            sheet->GetCell(row, col)->SetItalic(italic);
        }
    }
    Invalidate();
}

void UltraCanvasSpreadsheet::SetSelectionUnderline(UnderlineStyle style) {
    auto* sheet = GetActiveSheet();
    if (!sheet) return;
    
    CellRange sel = GetFormattingRange();
    for (int row = sel.start.row; row <= sel.end.row; ++row) {
        for (int col = sel.start.col; col <= sel.end.col; ++col) {
            sheet->GetCell(row, col)->SetUnderline(style);
        }
    }
    Invalidate();
}

CellFont UltraCanvasSpreadsheet::GetActiveCellFont() const {
    CellAddress active = GetActiveCell();
    if (auto* cell = GetCellIfExists(active.row, active.col)) {
        return cell->GetStyle().font;
    }
    return CellFont();
}

// ============================================================================
// INITIALIZATION
// ============================================================================

void UltraCanvasSpreadsheet::InitializeDefaultSheet() {
    auto sheet = std::make_unique<SpreadsheetSheet>("Sheet1", 0);
    sheet->SetParent(this);
    sheet->SetSelected(true);
    SetupSheetCallbacks(sheet.get());
    sheets_.push_back(std::move(sheet));
    activeSheetIndex_ = 0;
}

void UltraCanvasSpreadsheet::SetupSheetCallbacks(SpreadsheetSheet* sheet) {
    // Whatever changes a sheet's cells tells the formula engine, so the next
    // Recalculate reaches the formulas that read them - however the change
    // was made (typing, paste, fill, undo, an application's own writes).
    // The sheet is held raw: it owns these callbacks.
    sheet->onCellChange = [this, sheet](int row, int col) {
        if (formulaEngine_) formulaEngine_->MarkDirty(CellAddress(row, col), sheet->GetName());
        chartsDirty_ = true;
        if (!writingPivots_) NotePivotSourceChange(sheet->GetName(), CellRange(row, col, row, col));
        Invalidate();
        if (onCellChange) onCellChange(row, col);
    };

    sheet->onRangeChange = [this, sheet](const CellRange& range) {
        if (formulaEngine_) formulaEngine_->MarkRangeDirty(range, sheet->GetName());
        chartsDirty_ = true;
        if (!writingPivots_) NotePivotSourceChange(sheet->GetName(), range);
        Invalidate();
    };
    
    sheet->onSelectionChange = [this]() {
        UpdateFormulaBar();
        Invalidate();
        AnnounceAccessibleSelection();
        if (onSelectionChange) onSelectionChange();
    };
    
    sheet->onStructureChange = [this]() {
        if (formulaEngine_) formulaEngine_->MarkAllDirty();   // rows or columns moved
        chartsDirty_ = true;
        Invalidate();
        if (onStructureChange) onStructureChange();
    };
}

std::string UltraCanvasSpreadsheet::GenerateUniqueSheetName() const {
    int num = static_cast<int>(sheets_.size()) + 1;
    std::string name;
    do {
        name = "Sheet" + std::to_string(num++);
    } while (GetSheetByName(name) != nullptr);
    return name;
}

void UltraCanvasSpreadsheet::UpdateFormulaBar() {
    if (!showFormulaBar_) return;
    
    CellAddress active = GetActiveCell();
    if (auto* cell = GetCellIfExists(active.row, active.col)) {
        if (cell->HasFormula()) {
            editBuffer_ = cell->GetFormulaText();
        } else {
            editBuffer_ = cell->GetDisplayValue();
        }
    } else {
        editBuffer_.clear();
    }
    
    if (onFormulaBarChange) onFormulaBarChange();
}

void UltraCanvasSpreadsheet::Invalidate() {
    // Request redraw - connects to UltraCanvasUIElement's invalidation
    RequestRedraw();
}

size_t UltraCanvasSpreadsheet::GetMemorySize() const {
    size_t size = sizeof(UltraCanvasSpreadsheet);
    
    for (const auto& sheet : sheets_) {
        size += sheet->GetMemorySize();
    }
    
    for (const auto& [key, named] : namedRanges_) {
        size += key.capacity() + named.name.capacity() + sizeof(NamedRange);
    }
    
    return size;
}

// ============================================================================
// ACCESSIBILITY
// ============================================================================

// The grid as a screen reader walks it: rows of cells, the active cell
// focused, the selection selected. It holds the grid raw: the grid owns it.
class UltraCanvasSpreadsheet::AccessibleGrid : public IAccessibleTable, public IAccessibleParts {
public:
    explicit AccessibleGrid(UltraCanvasSpreadsheet& owner) : grid(owner) {}

    // ----- the table -----
    int GetRowCount() const override { return grid.GetActiveSheet() ? Extent().end.row + 1 : 0; }
    int GetColumnCount() const override { return grid.GetActiveSheet() ? Extent().end.col + 1 : 0; }
    std::string GetRowHeader(int row) const override { return std::to_string(row + 1); }
    std::string GetColumnHeader(int column) const override { return CellAddress::ColumnToLetter(column); }

    AccessiblePart GetCell(int row, int column) const override {
        AccessiblePart part;
        if (row < 0 || column < 0 || row >= GetRowCount() || column >= GetColumnCount()) return part;
        part.role = AccessibleRole::TableCell;
        part.row = row;
        part.column = column;
        part.name = AddressOf(row, column);
        const std::string value = grid.GetCellDisplayValue(row, column);
        if (!value.empty()) part.name += " " + value;
        part.description = grid.GetCellFormula(row, column);   // what makes the value, when a formula does
        const CellAddress active = grid.GetActiveCell();
        part.focused = active.row == row && active.col == column;
        const CellRange selection = grid.GetSelection();
        part.selected = row >= selection.start.row && row <= selection.end.row &&
                        column >= selection.start.col && column <= selection.end.col;
        if (InView(row, column)) part.bounds = ToWindow(grid.GetCellBounds(row, column), row, column);
        return part;
    }

    bool GetFocusedCell(int& row, int& column) const override {
        if (!grid.GetActiveSheet()) return false;
        const CellAddress active = grid.GetActiveCell();
        row = active.row;
        column = active.col;
        return true;
    }

    bool GetSelectedCells(int& firstRow, int& firstColumn, int& lastRow, int& lastColumn) const override {
        if (!grid.GetActiveSheet()) return false;
        const CellRange selection = grid.GetSelection();
        firstRow = selection.start.row;
        firstColumn = selection.start.col;
        lastRow = selection.end.row;
        lastColumn = selection.end.col;
        return true;
    }

    // ----- the parts: the rows, and each row's cells -----
    int GetPartCount(const std::vector<int>& parent) const override {
        if (parent.empty()) return GetRowCount();
        if (parent.size() == 1 && parent[0] >= 0 && parent[0] < GetRowCount()) return GetColumnCount();
        return 0;
    }

    AccessiblePart GetPart(const std::vector<int>& path) const override {
        if (path.size() == 2) return GetCell(path[0], path[1]);
        AccessiblePart part;
        if (path.size() != 1 || path[0] < 0 || path[0] >= GetRowCount()) return part;
        const int row = path[0];
        part.role = AccessibleRole::TableRow;
        part.row = row;
        part.name = std::to_string(row + 1);   // as its header says it
        const CellRange selection = grid.GetSelection();
        part.selected = row >= selection.start.row && row <= selection.end.row;
        if (InView(row, grid.GetActiveSheet()->GetScrollColumn())) {
            const Rect2Di first = grid.GetCellBounds(row, 0);
            const int right = grid.gridBounds_.x + grid.gridBounds_.width;
            part.bounds = ToWindow(Rect2Di(first.x, first.y, std::max(0, right - first.x), first.height), row, 0);
        }
        return part;
    }

    std::vector<int> GetFocusedPart() const override {
        int row = 0, column = 0;
        if (!GetFocusedCell(row, column)) return {};
        return {row, column};
    }

    std::vector<std::vector<int>> GetSelectedParts() const override {
        std::vector<std::vector<int>> out;
        int r0 = 0, c0 = 0, r1 = 0, c1 = 0;
        if (!GetSelectedCells(r0, c0, r1, c1)) return out;
        // A whole column or row selected is a million cells: the first ones
        // say what it is.
        constexpr size_t kMost = 4096;
        for (int r = r0; r <= r1 && out.size() < kMost; ++r)
            for (int c = c0; c <= c1 && out.size() < kMost; ++c) out.push_back({r, c});
        return out;
    }

    static std::string AddressOf(int row, int column) {
        return CellAddress::ColumnToLetter(column) + std::to_string(row + 1);
    }

private:
    UltraCanvasSpreadsheet& grid;

    // The used cells, and as far as the active cell and the selection reach
    // (a whole column selected reaches a thousand rows past the active cell).
    CellRange Extent() const {
        const SpreadsheetSheet* sheet = grid.GetActiveSheet();
        const CellRange used = sheet->GetUsedRange();
        const CellAddress active = grid.GetActiveCell();
        const CellRange selection = grid.GetSelection();
        const int lastRow = std::max({used.end.row, active.row, std::min(selection.end.row, active.row + 1000)});
        const int lastCol = std::max({used.end.col, active.col, std::min(selection.end.col, active.col + 1000)});
        return CellRange(0, 0, std::clamp(lastRow, 0, SpreadsheetLimits::MaxRows - 1),
                         std::clamp(lastCol, 0, SpreadsheetLimits::MaxColumns - 1));
    }

    // Whether a cell can be in view: at or past the scroll position, and less
    // than the grid's size past it. Measuring a cell's box walks the rows and
    // columns from the scroll position to it, so a cell far down a long sheet
    // is ruled out here after a view's worth of rows - a screen reader that
    // looks for the cell under a point asks every row for its box.
    bool InView(int row, int column) const {
        const SpreadsheetSheet* sheet = grid.GetActiveSheet();
        if (!sheet || row < sheet->GetScrollRow() || column < sheet->GetScrollColumn()) return false;
        const Rect2Di& view = grid.gridBounds_;
        int y = 0;
        for (int r = sheet->GetScrollRow(); r < row; ++r) {
            if (!sheet->IsRowHidden(r)) y += sheet->GetRowHeight(r);
            if (y >= view.height) return false;
        }
        int x = 0;
        for (int c = sheet->GetScrollColumn(); c < column; ++c) {
            if (!sheet->IsColumnHidden(c)) x += sheet->GetColumnWidth(c);
            if (x >= view.width) return false;
        }
        return true;
    }

    // A cell's box in window coordinates; empty when it is scrolled out of view.
    Rect2Df ToWindow(const Rect2Di& box, int row, int column) const {
        const SpreadsheetSheet* sheet = grid.GetActiveSheet();
        if (!sheet || box.width <= 0 || box.height <= 0 || row < sheet->GetScrollRow() || column < sheet->GetScrollColumn())
            return Rect2Df(0, 0, 0, 0);
        const Rect2Di& view = grid.gridBounds_;
        if (box.x >= view.x + view.width || box.y >= view.y + view.height) return Rect2Df(0, 0, 0, 0);
        const Point2Df origin = grid.GetPositionInWindow();
        return Rect2Df(origin.x + static_cast<float>(box.x), origin.y + static_cast<float>(box.y),
                       static_cast<float>(box.width), static_cast<float>(box.height));
    }
};

std::string UltraCanvasSpreadsheet::GetAccessibleName() const {
    if (!GetAccessibleNameOverride().empty()) return GetAccessibleNameOverride();
    const SpreadsheetSheet* sheet = GetActiveSheet();
    return sheet ? sheet->GetName() : std::string();
}

std::string UltraCanvasSpreadsheet::GetAccessibleValueText() const {
    if (!GetActiveSheet()) return std::string();
    const CellAddress active = GetActiveCell();
    std::string text = AccessibleGrid::AddressOf(active.row, active.col);
    const std::string value = GetCellDisplayValue(active.row, active.col);
    if (!value.empty()) text += " " + value;
    return text;
}

IAccessibleParts* UltraCanvasSpreadsheet::GetAccessiblePartsInterface() {
    if (!accessibleGrid_) accessibleGrid_ = std::make_shared<AccessibleGrid>(*this);
    return accessibleGrid_.get();
}

IAccessibleTable* UltraCanvasSpreadsheet::GetAccessibleTableInterface() {
    if (!accessibleGrid_) accessibleGrid_ = std::make_shared<AccessibleGrid>(*this);
    return accessibleGrid_.get();
}

void UltraCanvasSpreadsheet::AnnounceAccessibleSelection() {
    if (!UltraCanvasAccessibility::HasListeners() || !GetActiveSheet()) return;
    const CellAddress active = GetActiveCell();
    AccessibilityEvent event;
    event.type = AccessibilityEventType::SelectionChanged;
    event.element = this;
    event.part = {active.row, active.col};
    UltraCanvasAccessibility::Notify(event);
    NotifyAccessibility(AccessibilityEventType::ValueChanged);   // the value text is the active cell
}

} // namespace UltraCanvas

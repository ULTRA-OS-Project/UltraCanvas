// include/UltraCanvasSpreadsheet.h
// Main spreadsheet UI component with multi-sheet support
// Version: 1.25.0 - SpreadsheetStyle with FromTheme, SetStyle, ApplyTheme: the sheet, its headers, bars and
//                  hints follow the theme; CellPaintOptions::page and ::ink, the document's own colours
//                  fitted to a dark sheet; the scrollbars are the theme's (SpreadsheetStyle::scrollbarStyle)
// Version: 1.24.0 - pictures: InsertPicture / InsertPictureFromData, SetPicture, RemovePicture, SelectPicture,
//                  GetPictureBounds; drawn over the cells and under the charts, moved and resized with
//                  handles, each change an undo step; Copy / Cut a selected picture, Paste a picture
// Version: 1.23.0 - a misspelled word is corrected once it has been entered (SetAutoCorrectEnabled, with
//                  UltraCanvasSpellChecker's SpellAutoCorrectOptions); F7 opens the corrections of a
//                  misspelled word (OpenSpellSuggestions), the context-menu key and Shift+F10 the cell
//                  menu (OpenContextMenuAtActiveCell)
// Version: 1.22.0 - SetRowsHidden; SUBTOTAL is calculated again when rows are hidden, shown or filtered
// Version: 1.21.0 - text runs over the empty cells beside it (GetCellTextOverflow, CellPaintOptions);
//                  what is typed in the formula bar shows in the cell; cut cells are pale until pasted;
//                  Delete, the keypad's Delete and Backspace clear the values and keep the formats
//                  (ClearSelectionContents); custom number formats (ShowNumberFormatDialog), red negatives
//                  (SetSelectionNegativeRed), text made numbers (ConvertSelectionTextToNumbers); help
//                  while a formula is typed (SetFormulaHelpEnabled) and the range a new SUM is given
//                  (ProposeFunctionRange); menus of the column and row headers
//                  (ShowHeaderMenuAt), rows and columns inserted and deleted from them; the
//                  spelling of text cells (SetSpellCheckEnabled)
// Version: 1.20.0 - pivot tables: InsertPivotTable, SetPivotTable, RemovePivotTable, RefreshPivotTables,
//                  SetPivotTableSource, DrillDownPivotCell, the field list (ShowInsertPivotTableDialog,
//                  ShowPivotTableDialog); a pivot's cells are read-only and follow its source's changes
// Version: 1.19.0 - every chart of the framework: ShowInsertChartDialog / ShowChartTypeDialog (the chart
//                  gallery), InsertChartOfTypeFromSelection; the charts drawn by any chart element
// Version: 1.18.0 - templates: LoadFromFile reads .ots, .xltx and .xltm, SaveToFile writes .ots and .xltx
//                  with their template media types; IsSpreadsheetTemplateExtension
// Version: 1.17.0 - a table to assistive technology (rows and cells as parts, the active cell focused and
//                  announced); Copy / Cut a selected chart onto the office clipboard (CopyChartToClipboard)
// Version: 1.16.0 - conditional formats and validation rules as undo steps (RulesChange): AddConditionalFormat,
//                  SetConditionalFormatRule, RemoveConditionalFormatRule, the selection calls and the dialogs
// Version: 1.15.0 - conditional formats drawn (PaintCell, so print and PDF too); comments (a red corner,
//                  shown on hover) and links (Ctrl+click opens them: OpenHyperlink, onOpenHyperlink),
//                  SetCellComment / SetCellHyperlink as undo steps; the rules dialogs
//                  (ShowConditionalFormatDialog, ShowDataValidationDialog, ShowCommentDialog,
//                  ShowHyperlinkDialog); validation lists taken from cells
// Version: 1.14.0 - charts: InsertChart / InsertChartFromSelection, SetChart, RemoveChart, SelectChart,
//                  RefreshCharts, ShowChartPropertiesDialog; drawn over the cells, moved and resized
//                  with handles, each change an undo step
// Version: 1.13.0 - GetNamedRangeList: every name with its scope, for the .xlsx / .ods writers
// Version: 1.12.0 - PaintCell: one cell drawn as the grid draws it, for printing
// Version: 1.11.0 - the system clipboard: Copy/Cut publish text and an HTML table; Paste reads other programs' (PasteHtml, PasteText); a paste is an undo step
// Version: 1.10.0 - MoveActiveCell selects the cell it lands on; ExtendSelectionBy (Shift+arrow)
// Version: 1.9.0 - deleting a sheet removes the names scoped to it and makes those covering it #REF!
//                  (IsNamedRangeVisible); undo brings them back
// Version: 1.8.0 - named ranges: one per scope and name, a scoped one visible only from its sheet and
//                  covering it, following renames (ResolveNamedRange)
// Version: 1.7.0 - inserting / deleting rows and columns is undone and redone (it was a placeholder step
//                  whose undo cleared the sheet)
// Version: 1.6.0 - inserting / deleting rows and columns moves the references in every sheet's formulas
// Version: 1.5.0 - data validation enforced on a typed entry (onValidationFailed, Retry / Cancel / Accept),
//                  a list rule's dropdown (ShowValidationListAt, Alt+Down); a typed value is an undo step
// Version: 1.4.0 - LoadFromFile / LoadODS open a password-protected .ods with its password
// Version: 1.3.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasSpreadsheetTypes.h"
#include "UltraCanvasSpreadsheetCell.h"
#include "UltraCanvasSpreadsheetSheet.h"
#include "UltraCanvasSpreadsheetFormula.h"
#include "UltraCanvasCSVImport.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasTheme.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <stack>
#include <map>
#include <cstdint>
#include <optional>
#include <utility>

namespace UltraCanvas {
class UltraCanvasTextInput;
class UltraCanvasAutoComplete;
struct AutoCompleteItem;
struct SpellError;
struct SpellAutoCorrection;
struct MenuItemData;
class UltraCanvasMenu;
class UltraCanvasChartEngineElement;
class UltraCanvasUIElement;

// Forward declarations
class IRenderContext;
struct UCEvent;

// ============================================================================
// UNDO ACTION
// ============================================================================

struct SpreadsheetUndoAction {
    UndoActionType type;
    std::string description;
    std::string sheetName;
    CellRange range;
    std::vector<std::vector<SpreadsheetCell>> cellData;
    std::vector<ColumnDefinition> columnData;
    std::vector<RowDefinition> rowData;
    std::vector<MergedCell> mergeData;
    FreezePanes freezeData;
    int rowIndex = 0;
    int colIndex = 0;
    int count = 0;
    std::string oldName;
    std::string newName;
    // The sheet the step belongs to (SpreadsheetSheet::GetId); 0 for a step
    // that only knows sheetName.
    uint64_t sheetId = 0;
    // SheetDelete: a copy of the deleted sheet (same id), where it stood, and
    // the formulas on other sheets that deleting it turned to #REF!, so undo
    // can put all of it back.
    struct FormulaText { uint64_t sheetId; int row; int col; std::string formula; };
    // SheetInsert undone: the same, so redo can put it back.
    // SheetReorder: the sheet moved from sheetIndex to toIndex.
    // SheetRename: from oldName to newName.
    std::shared_ptr<SpreadsheetSheet> removedSheet;
    int sheetIndex = -1;
    int toIndex = -1;
    std::vector<FormulaText> rewrittenFormulas;
    // SheetDelete (and SheetInsert undone): workbookNames holds the names
    // removing the sheet took away or turned to #REF!, as they were.
    // RowInsert / RowDelete / ColumnInsert / ColumnDelete: the sheet as it
    // was on the other side of the step (removedSheet, same id), the other
    // sheets' formulas it rewrote (rewrittenFormulas) and the workbook's
    // names. Undo and redo each swap them with what is there now, so the
    // step always holds the state it leads back to.
    std::map<std::string, NamedRange> workbookNames;
    // ChartChange: the sheet's charts on the other side of the step; undo
    // and redo each swap them with what is there now.
    std::vector<SpreadsheetChart> chartData;
    // PictureChange: the sheet's pictures on the other side of the step; undo
    // and redo each swap them with what is there now.
    std::vector<SpreadsheetPicture> pictureData;
    // RulesChange: the sheet's conditional formats and range validation
    // rules on the other side of the step, and the cells' own validation
    // rules it changed (no rule: none); undo and redo each swap them with
    // what is there now.
    struct CellRule { int row = 0; int col = 0; std::optional<DataValidation> rule; };
    std::vector<ConditionalFormat> conditionalFormatData;
    std::vector<std::pair<CellRange, DataValidation>> validationData;
    std::vector<CellRule> cellRuleData;
    // CellValueChange by the spell checker: the word it corrected, which undo
    // tells it to leave alone.
    std::string correctedWord;
};

// A text measurer backed by a live render context: it selects each cell's own
// font before measuring, so a bold 14pt heading is not sized with 11pt body
// metrics. Returns nullptr for a null context, which the sheet's auto-fit takes
// as "estimate from the font size instead".
CellTextMeasureFn MakeSpreadsheetTextMeasurer(IRenderContext* ctx);

// ============================================================================
// SPREADSHEET EDIT MODE
// ============================================================================

enum class SpreadsheetEditMode {
    Normal,
    Editing,
    InCellEditing,
    Selecting,
    Resizing,
    AutoFilling
};

// True for the extensions of a spreadsheet template - "ots" (OpenDocument),
// "xltx" and "xltm" (Excel) - given as an extension (with or without its dot)
// or a whole path, any case. A template is its workbook's package under the
// template's media type: LoadFromFile reads all three, SaveToFile writes
// .ots and .xltx as templates; a .xltm is read, not written.
bool IsSpreadsheetTemplateExtension(const std::string& extensionOrPath);

// ============================================================================
// SPREADSHEET COMPONENT
// ============================================================================

// The colours of the grid itself. What a cell states of its own - its text
// colour, fill, borders, a conditional format - is the document's and is not
// in here; on a dark page it is fitted to it (AdaptDocumentColorToPage), so
// black text reads as the ink and a white fill as the page. Print and PDF
// draw on white paper whatever the grid looks like.
struct SpreadsheetStyle {
    Color pageColor = Colors::White;                   // behind the cells, and in the formula bar's fields
    Color textColor = Colors::Black;                   // a cell's text with no colour of its own; the bars' text
    Color gridlineColor = Color(200, 200, 200);        // between the cells, and around the headers and bars
    Color headerBackgroundColor = Color(240, 240, 240);
    Color headerTextColor = Colors::Black;
    Color activeHeaderColor = Color(0, 120, 215);      // the header of a selected column or row
    Color activeHeaderTextColor = Colors::White;
    Color selectionColor = Color(0, 120, 215, 40);
    Color selectionBorderColor = Color(0, 120, 215);
    Color frozenPaneLineColor = Color(100, 100, 100);
    Color sheetTabActiveColor = Colors::White;
    Color sheetTabInactiveColor = Color(230, 230, 230);
    Color formulaBarBackgroundColor = Colors::White;
    Color controlBorderColor = Color(160, 160, 160);   // a list rule's button, the function hint's box
    Color disabledColor = Color(190, 190, 190);        // a tab arrow with nothing more that way
    ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());
    Color hintBackgroundColor = Color(255, 255, 225);  // the function hint while a formula is typed
    Color hintMutedColor = Color(90, 90, 90);
    Color hintArgumentColor = Color(30, 60, 120);      // the argument at the caret

    // From the theme's roles. A theme can name the sheet's page itself with
    // the element role "spreadsheet.page".
    static SpreadsheetStyle FromTheme(const UltraCanvasTheme& theme);
    static SpreadsheetStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// A container, not a bare element: the cell / formula-bar editor is a real
// UltraCanvasTextInput child (caret, selection, clipboard, undo, IME) rather
// than a private buffer painted by hand.
class UltraCanvasSpreadsheet : public UltraCanvasContainer {
public:
    // ===== CALLBACKS (Base verb form per guidelines) =====
    std::function<void(int, int)> onCellClick;
    std::function<void(int, int)> onCellDoubleClick;
    std::function<void(int, int)> onCellChange;
    std::function<void(int, int)> onCellFormatChange;
    std::function<void()> onSelectionChange;
    std::function<void(int)> onSheetChange;
    std::function<void(int)> onSheetAdd;
    std::function<void(int)> onSheetRemove;
    std::function<void(int, const std::string&)> onSheetRename;
    std::function<void()> onFormulaBarChange;
    std::function<void(const std::string&)> onFormulaError;
    std::function<void()> onStructureChange;
    std::function<void()> onUndoStackChange;
    std::function<void(const std::string&)> onStatusChange;
    // Right-click on the grid: (row, col, windowX, windowY). Set this to put up
    // your own menu; when it is unset the built-in cell-formatting menu opens
    // (see SetFormatMenuEnabled).
    std::function<void(int, int, int, int)> onCellContextMenu;
    // Right-click on the sheet tab strip: (sheet index, or -1 off the tabs;
    // windowX, windowY). Set this to put up your own menu; when it is unset
    // the built-in sheet menu opens (see SetSheetTabMenuEnabled).
    std::function<void(int, int, int)> onSheetTabContextMenu;
    // A header sort button reordered the selection: (range, column, order).
    std::function<void(const CellRange&, int, SortOrder)> onSelectionSorted;
    // The selected chart changed: its index on the active sheet, -1 for none.
    std::function<void(int)> onChartSelectionChange;
    // A chart was inserted, changed, moved, resized or removed (an undo or
    // redo of one too).
    std::function<void()> onChartsChange;
    // A chart was double-clicked: (index). Unset, the chart's properties
    // dialog opens (ShowChartPropertiesDialog).
    std::function<void(int)> onChartDoubleClick;
    // The selected picture changed: its index on the active sheet, -1 for none.
    std::function<void(int)> onPictureSelectionChange;
    // A picture was inserted, changed, moved, resized or removed (an undo or
    // redo of one too).
    std::function<void()> onPicturesChange;
    // A pivot table was inserted, changed, refreshed or removed.
    std::function<void()> onPivotTablesChange;
    // A value or total of a pivot was double-clicked: (row, col). Unset, a
    // new sheet shows the source rows behind it (DrillDownPivotCell); any
    // other cell of a pivot opens its field list (ShowPivotTableDialog).
    std::function<void(int, int)> onPivotDrillDown;
    
private:
    std::vector<std::unique_ptr<SpreadsheetSheet>> sheets_;
    int activeSheetIndex_ = 0;
    int firstVisibleTab_ = 0;   // first sheet tab shown in the tab strip
    std::unique_ptr<SpreadsheetFormulaEngine> formulaEngine_;
    std::map<std::string, NamedRange> namedRanges_;   // by NamedRangeKey(scope, name)
    
    SpreadsheetEditMode editMode_ = SpreadsheetEditMode::Normal;
    // The live text, mirrored from the editor child so the formula preview and
    // the formula bar can read it without reaching into the editor.
    std::string editBuffer_;
    CellAddress editingCell_;
    // The editor itself: created when an edit starts, moved onto the cell or
    // the formula bar depending on the mode, destroyed when the edit ends.
    std::shared_ptr<UltraCanvasAutoComplete> cellEditor;   // it suggests function names
    void BuildCellEditor(const std::string& initialText, bool selectAll);
    // The editor's selection, as its onSelectionChanged last reported it
    // (typing does not report, so it is checked against the text before use).
    size_t editorSelStart_ = 0;
    size_t editorSelEnd_ = 0;

    // A drag along the headers: 1 columns, 2 rows, from the one pressed.
    int headerDrag_ = 0;
    int headerDragFrom_ = 0;
    void SelectHeaders(bool columns, int from, int to);

    // Point mode: while a formula is edited and its caret sits where a
    // reference may go ("=SUM(|"), a click on a cell types the cell's address
    // there instead of ending the edit, and a drag makes it a range. The
    // reference typed last stays live - the next click replaces it, a drag or
    // Shift+click grows it, Ctrl+click adds another after a separator - until
    // the text or the caret is changed any other way.
    bool pointingReference_ = false;   // a point-mode drag is in progress
    CellAddress pointAnchor_;          // the cell the live reference starts at
    size_t pointRefStart_ = 0;
    size_t pointRefEnd_ = 0;
    std::string pointRefText_;         // the editor's text right after pointing
    bool IsPointedReferenceLive() const;
    // The span of the editor's text a pointed reference would replace (the
    // caret, the selection, or the live reference); false when none fits.
    bool GetPointReferenceSpan(size_t& start, size_t& end) const;
    void PointReference(const CellAddress& anchor, const CellAddress& to,
                        size_t start, size_t end, const std::string& prefix = "");
    void DestroyCellEditor();
    void PositionCellEditor();
    // The cell being edited, wider to the right as its text grows, and the
    // width of that text at the last paint.
    Rect2Di EditingCellBounds() const;
    int editTextWidth_ = 0;
    void MeasureEditText(IRenderContext* ctx);

    // Help while a formula is typed (UltraCanvasSpreadsheetFormulaEntry.cpp).
    bool formulaHelpEnabled_ = true;
    std::string proposedArgument_;     // the range shown greyed behind "=SUM("
    void UpdateFormulaHelp();
    bool AcceptProposedArgument();     // Tab
    std::vector<AutoCompleteItem> FormulaNameSuggestions() const;
    bool ApplyFormulaName(const std::string& name);
    std::string CompleteEnteredFormula(const std::string& entered) const;
    bool InsertFunctionForSelection(const std::string& name);

    // The texts of the visible rows that reach over other cells, as RenderCells
    // laid them out: RenderSelection paints the active cell again, and with it
    // what a neighbour's text shows there.
    struct OverflowingText { int row = 0; int col = 0; int firstCol = 0; int lastCol = 0; Rect2Di bounds; };
    std::vector<OverflowingText> overflowingTexts_;
    bool IsCutCell(int row, int col) const;

    // Spelling (UltraCanvasSpreadsheetSpellCheck.cpp): the errors by a cell's
    // text, the texts sent to the checker, and where the marks were drawn.
    struct SpellState;
    std::shared_ptr<SpellState> spell_;
    std::shared_ptr<UltraCanvasMenu> spellMenu_;
    void QueueVisibleSpellChecks();
    std::vector<std::pair<size_t, size_t>> MisspelledWords(int row, int col) const;
    void NoteSpellMarks(int row, int col, std::vector<Rect2Df> marks);
    void CheckEditorSpelling();
    void UpdateEditorSpellMarks();
    bool ShowEditorSpellMenu(const UCEvent& event);
    bool OpenEditorSpellMenu(const SpellError& error, const Point2Di& windowPosition);
    bool ReplaceEditorWord(const SpellError& error, const std::string& replacement);
    // Words corrected as they are entered: at the character that ends one in
    // the editor, whose text was `before`, and at the end of the entry.
    bool autoCorrectEnabled_ = true;
    void CorrectEditorTyping(const std::string& before);
    void CorrectCellEntry(int row, int col, const std::string& entered);
    void RequestAutoCorrection(int row, int col, const std::string& text, size_t caretByte);
    void ApplyAutoCorrection(uint64_t sheetId, int row, int col, const SpellAutoCorrection& correction);
    void NoteCorrectionUndone(const std::string& word, bool undone);
    // The keyboard's right-click: true when the key was one and opened a menu.
    bool HandleContextMenuKey(const UCEvent& event);
    bool OpenEditorSuggestions();
    // The cell's menu at a point of the grid (element-local) at its lower
    // edge, its first entry highlighted. The menu does not cover the cell.
    bool OpenCellMenuAt(int row, int col, const Point2Di& at);
    Rect2Df EditorRect() const;   // cell rect or formula-bar text rect
    
    ClipboardOperation clipboardOp_ = ClipboardOperation::NoOperation;
    CellRange clipboardRange_;
    std::string clipboardSheetName_;
    std::vector<std::vector<SpreadsheetCell>> clipboardData_;
    std::string clipboardText_;   // what Copy put on the system clipboard as text
    // Assistive technology's view of the grid (made on first request).
    class AccessibleGrid;
    std::shared_ptr<AccessibleGrid> accessibleGrid_;
    void AnnounceAccessibleSelection();
    bool PasteValues(const std::vector<std::vector<std::string>>& rows);
    
    std::stack<SpreadsheetUndoAction> undoStack_;
    std::stack<SpreadsheetUndoAction> redoStack_;
    bool recordingUndo_ = true;

    // Reason for the most recent failed Load*/Save* (see GetLastError()).
    std::string lastError_;

    bool mouseDown_ = false;
    Point2Di mouseDownPos_;
    CellAddress mouseDownCell_;
    int resizingColumn_ = -1;
    int resizingRow_ = -1;
    int resizeStartSize_ = 0;
    int resizeStartPos_ = 0;
    
    bool showGridlines_ = true;
    bool showRowHeaders_ = true;
    bool showColumnHeaders_ = true;
    bool showFormulaBar_ = true;
    bool showSheetTabs_ = true;
    bool showScrollbars_ = true;
    
    SpreadsheetStyle style_;
    void StyleCellEditor();

    // The built-in formatting context menu, created lazily on first use.
    std::shared_ptr<UltraCanvasMenu> formatMenu_;
    bool formatMenuEnabled_ = true;
    // The sheet tab strip's menu (see ShowSheetTabMenuAt).
    std::shared_ptr<UltraCanvasMenu> headerMenu_;
    std::shared_ptr<UltraCanvasMenu> sheetTabMenu_;
    bool sheetTabMenuEnabled_ = true;
    // The formula bar's function menu and its "fx" button.
    std::shared_ptr<UltraCanvasMenu> functionMenu_;
    bool functionMenuEnabled_ = true;
    // The items of the active cell's list rule (ShowValidationListAt).
    std::shared_ptr<UltraCanvasMenu> validationListMenu_;
    // The cell whose comment or link the hover tooltip shows (-1: none).
    int tipRow_ = -1;
    int tipCol_ = -1;
    void UpdateCellTip(const UCEvent& event, int row, int col);
    // StopEditing runs the commit and then takes the editor down: an answer to
    // a refused entry that arrives while it runs is held until it is done, so
    // Retry's new editor is not the one taken down (see RunAfterEditEnds).
    int stopEditingDepth_ = 0;
    std::vector<std::function<void()>> afterEditEnds_;
    // Counts PushUndo calls, so a refused entry takes back its own undo step
    // and no other.
    uint64_t undoPushSerial_ = 0;
    // The caret the function hint was last drawn for: the editor moves its
    // caret (arrow keys) without telling us, and repaints only itself.
    size_t functionHintCaret_ = static_cast<size_t>(-1);

    // Header sort buttons (see SetHeaderSortEnabled). The last header sort is
    // remembered by sheet, range and column so its header can show the
    // direction for as long as that same range stays selected.
    bool headerSortEnabled_ = true;
    std::string headerSortSheet_;
    CellRange headerSortRange_;
    int headerSortColumn_ = -1;
    bool headerSortAscending_ = true;
    bool sortFormulaWarningEnabled_ = true;

    // Fill-handle drag: the selection it started from and the range the
    // pointer currently extends it to (drawn as a dashed outline).
    CellRange autoFillSource_;
    CellRange autoFillTarget_;
    // Scrolls the grid a step when a drag (fill handle, selection, point
    // mode) is past the edge of the cell area, so it can reach cells that are
    // not on screen.
    void AutoScrollForDrag(int x, int y);
    // Set by a file load: columns the document did not size are fitted to their
    // content on the next render, when a render context exists to measure text
    // with. Doing it at load time would have to guess the font metrics.
    bool autoFitPending_ = false;

    float formulaBarHeight_ = 28;
    float sheetTabHeight_ = 24;
    int scrollbarRoom_ = 0;            // what CalculateBounds kept free for each bar
    // One step of a bar is a row, a column. Their range is the used cells',
    // or where the view has been scrolled past them.
    PaintedScrollbar verticalBar_, horizontalBar_;
    void LayoutScrollbars();
    
    // Charts (UltraCanvasSpreadsheetChart.h): the selected one on the active
    // sheet, a move or resize in progress, the engine's drawings by revision.
    int selectedChart_ = -1;
    uint64_t selectedChartSheet_ = 0;
    int chartDrag_ = 0;                  // 0 none, 1 moving, 2 resizing
    int chartHandle_ = 0;                // SlideHandle while resizing
    Point2Di chartDragFrom_;
    Rect2Di chartDragBox_;               // the chart's box in sheet pixels when the drag began
    std::vector<SpreadsheetChart> chartsBeforeDrag_;
    bool chartsDirty_ = true;
    // Pivot tables (UltraCanvasSpreadsheetPivot.h): the sheets whose cells
    // changed since the pivots last read them, and whether the pivots are
    // writing their own cells (which is no change to a source).
    std::vector<std::string> pivotSourcesChanged_;
    bool writingPivots_ = false;
    void NotePivotSourceChange(const std::string& sheetName, const CellRange& range);
    bool WritePivotTable(SpreadsheetSheet& sheet, SpreadsheetPivotTable& pivot, std::string* problem);
    // True, and a message on the status line, when `range` of the active
    // sheet reaches into a pivot's cells, which only the pivot writes.
    bool RefusePivotEdit(const CellRange& range);
    // The active sheet's columns under `pivot` fitted to what they hold.
    void FitPivotColumns(const SpreadsheetPivotTable& pivot);
    // A double-click on a pivot's cell: true when it was one.
    bool HandlePivotDoubleClick(int row, int col);
    std::map<uint64_t, std::shared_ptr<UltraCanvasUIElement>> chartCache_;
    bool HandleChartEvent(const UCEvent& event);
    void RenderCharts(IRenderContext* ctx);
    Rect2Di ChartScreenRect(const SpreadsheetChart& chart) const;
    int ChartAt(int x, int y) const;
    void RecordChartStep(SpreadsheetSheet& sheet, std::vector<SpreadsheetChart> before, const std::string& description);
    void ApplyChartStep(SpreadsheetUndoAction& action);
    // Pictures (UltraCanvasSpreadsheetPicture.h): the selected one on the
    // active sheet and a move or resize in progress.
    int selectedPicture_ = -1;
    uint64_t selectedPictureSheet_ = 0;
    int pictureDrag_ = 0;                // 0 none, 1 moving, 2 resizing
    int pictureHandle_ = 0;              // SlideHandle while resizing
    Point2Di pictureDragFrom_;
    Rect2Di pictureDragBox_;             // the picture's box in sheet pixels when the drag began
    std::vector<SpreadsheetPicture> picturesBeforeDrag_;
    bool HandlePictureEvent(const UCEvent& event);
    // True while a picture is dragged, or when a press lands on the selected
    // picture's handles: the picture takes the event before the charts.
    bool PictureTakesEventFirst(const UCEvent& event) const;
    void RenderPictures(IRenderContext* ctx);
    // The selected picture's frame and handles, drawn over the charts.
    void RenderPictureSelection(IRenderContext* ctx);
    Rect2Di PictureScreenRect(const SpreadsheetPicture& picture) const;
    int PictureAt(int x, int y) const;
    void RecordPictureStep(SpreadsheetSheet& sheet, std::vector<SpreadsheetPicture> before, const std::string& description);
    void ApplyPictureStep(SpreadsheetUndoAction& action);
    // A picture on the system clipboard (and not the grid's own cells) pasted
    // at the active cell: true when there was one.
    bool PastePictures();
    // A conditional-format or validation change about to be made to `sheet`,
    // as one undo step (RulesChange): its rules as they are now, and the
    // cells' own rules in `cellRules`.
    void RecordRulesStep(SpreadsheetSheet& sheet, const std::string& description,
                         std::vector<SpreadsheetUndoAction::CellRule> cellRules = {});
    void ApplyRulesStep(SpreadsheetUndoAction& action);

    Rect2Df formulaBarBounds_;
    Rect2Df gridBounds_;
    Rect2Df sheetTabsBounds_;
    Rect2Df horizontalScrollBounds_;
    Rect2Df verticalScrollBounds_;
    
public:
    // ===== CONSTRUCTORS =====
    UltraCanvasSpreadsheet();
    UltraCanvasSpreadsheet(const std::string& id, float x, float y, float width, float height);

    UltraCanvasSpreadsheet(const UltraCanvasSpreadsheet&) = delete;
    UltraCanvasSpreadsheet& operator=(const UltraCanvasSpreadsheet&) = delete;

    // ===== UIELEMENT INTERFACE =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;
    void Arrange(const UltraCanvas::Rect2Df &newFinalRect, const CSSLayout::LayoutContext &ctx) override;
    bool AcceptsFocus() const override { return true; }
    bool SetFocus(bool focus = true) override;   // commit edit on focus loss

    // ===== ACCESSIBILITY =====
    // A table to assistive technology, named by its sheet: its rows and
    // their cells are its parts (GetAccessibleTableInterface,
    // GetAccessiblePartsInterface) - the used cells, and as far as the active
    // cell and the selection reach - each cell named by its address and the
    // value it shows ("B3 42"). The active cell is the focused part and the
    // value text; a move of it or of the selection is announced
    // (SelectionChanged, its `part` the active cell), a change of sheet too
    // (NameChanged).
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Table; }
    std::string GetAccessibleName() const override;
    std::string GetAccessibleValueText() const override;
    IAccessibleParts* GetAccessiblePartsInterface() override;
    IAccessibleTable* GetAccessibleTableInterface() override;
    
    // ===== SHEET MANAGEMENT =====
    int GetSheetCount() const { return static_cast<int>(sheets_.size()); }
    SpreadsheetSheet* GetActiveSheet();
    const SpreadsheetSheet* GetActiveSheet() const;
    int GetActiveSheetIndex() const { return activeSheetIndex_; }
    void SetActiveSheet(int index);
    void SetActiveSheetByName(const std::string& name);
    SpreadsheetSheet* GetSheet(int index);
    const SpreadsheetSheet* GetSheet(int index) const;
    SpreadsheetSheet* GetSheetByName(const std::string& name);
    const SpreadsheetSheet* GetSheetByName(const std::string& name) const;
    SpreadsheetSheet* AddSheet(const std::string& name = "");
    SpreadsheetSheet* InsertSheet(int index, const std::string& name = "");
    // Inserting, duplicating, deleting, renaming and moving a sheet are each
    // one undo step. Undo of a delete puts the sheet back where it was, with
    // its cells, its own undo history and the references to it that the
    // delete turned to #REF!. Loading a file starts a fresh undo history.
    void RemoveSheet(int index);
    void RemoveSheetByName(const std::string& name);
    // Renames the sheet and rewrites every formula, on every sheet, that
    // refers to it by its old name (=Sales.A1 becomes ='Sales 2016'.A1).
    // False, and nothing changes, when ValidateSheetName rejects the name.
    bool RenameSheet(int index, const std::string& newName);
    // Why `name` cannot be sheet `index`'s name - the CheckSheetName rules,
    // or another sheet already called that, ignoring case - or "" when it can.
    std::string ValidateSheetName(int index, const std::string& name) const;
    void MoveSheet(int fromIndex, int toIndex);
    SpreadsheetSheet* CopySheet(int index, const std::string& newName = "");
    std::vector<std::string> GetSheetNames() const;
    
    // ===== CELL ACCESS =====
    SpreadsheetCell* GetCell(int row, int col);
    SpreadsheetCell* GetCell(const CellAddress& addr);
    const SpreadsheetCell* GetCellIfExists(int row, int col) const;
    void SetCellValue(int row, int col, const std::string& text);
    void SetCellValue(int row, int col, double number);
    void SetCellValue(int row, int col, bool boolean);
    void SetCellFormula(int row, int col, const std::string& formula);
    std::string GetCellText(int row, int col) const;
    double GetCellNumber(int row, int col) const;
    std::string GetCellDisplayValue(int row, int col) const;
    std::string GetCellFormula(int row, int col) const;
    void ClearCell(int row, int col);
    void ClearSelection();
    void ClearRange(const CellRange& range);
    // What the Delete key does: every selected cell loses its value, formula
    // and link and keeps its format. One undo step.
    void ClearSelectionContents();
    
    // ===== SELECTION =====
    CellAddress GetActiveCell() const;
    void SetActiveCell(int row, int col);
    void SetActiveCell(const CellAddress& addr);
    CellRange GetSelection() const;
    void Select(const CellRange& range);
    void SelectCell(int row, int col);
    void SelectRow(int row);
    void SelectColumn(int col);
    void SelectAll();
    void ExtendSelection(const CellAddress& toCell);
    void AddToSelection(const CellRange& range);
    bool IsCellSelected(int row, int col) const;
    
    // ===== NAVIGATION =====
    void MoveActiveCell(int rowDelta, int colDelta);   // selects the cell it lands on
    // Shift+arrow: the range grows or shrinks at the corner away from the
    // active cell, which stays where it is.
    void ExtendSelectionBy(int rowDelta, int colDelta);
    void MoveToCellBegin();
    void MoveToCellEnd();
    void MoveToRowBegin();
    void MoveToRowEnd();
    void MoveToDataRegionEdge(int rowDir, int colDir);
    void PageUp();
    void PageDown();
    void ScrollToCell(int row, int col);
    void EnsureCellVisible(int row, int col);
    
    // ===== EDITING =====
    void StartEditing();
    void StartEditingAt(int row, int col);
    void StartInCellEditing();
    void StopEditing(bool confirm = true);
    void CancelEditing();
    bool IsEditing() const { return editMode_ == SpreadsheetEditMode::Editing || 
                                   editMode_ == SpreadsheetEditMode::InCellEditing; }
    // Whether a click on a cell now would type its address into the formula
    // being edited (point mode) rather than end the edit: a formula is edited
    // and its caret (or selection) is where a reference may go - after the
    // '=', an opening parenthesis, a separator or an operator - or on the
    // reference the last click typed.
    bool CanPointReference() const { size_t s, e; return GetPointReferenceSpan(s, e); }
    SpreadsheetEditMode GetEditMode() const { return editMode_; }
    std::string GetEditBuffer() const { return editBuffer_; }
    void SetEditBuffer(const std::string& text);
    void InsertTextAtCursor(const std::string& text);
    
    // ===== DATA VALIDATION =====
    // A rule is set on the sheet (GetActiveSheet()->SetValidation(range,
    // rule)) or on one cell (GetCell(row, col)->SetValidation(rule)). A value
    // typed into a cell is checked when the edit is committed: an entry that
    // breaks the rule is answered as the rule's alertStyle says -
    //   Stop         Retry (edit the entry again) or Cancel (the old value back)
    //   Warning      Yes (keep it), No (edit it again) or Cancel
    //   Information  OK (keep it) or Cancel
    // A rule with showErrorAlert false keeps whatever is typed. Values set
    // from code, pasted or filled are not checked; SpreadsheetSheet::ValidateCell
    // checks any cell.
    enum class ValidationAnswer { Accept, Retry, Cancel };
    struct ValidationFailure {
        int row = 0;
        int col = 0;
        std::string enteredText;   // what was typed
        DataValidation rule;
        std::string message;       // the rule's errorMessage, or a default one
    };
    // Asked instead of the grid's own dialog when it is set; call `answer`
    // once, now or later. Accept on a Stop rule counts as Cancel.
    std::function<void(const ValidationFailure&, std::function<void(ValidationAnswer)> answer)> onValidationFailed;

    // A List rule with showDropdown puts an arrow beside the active cell; a
    // click on it or Alt+Down opens the rule's items, and the one picked is
    // entered as if typed (one undo step). Window coordinates.
    void ShowValidationListAt(int row, int col, int windowX, int windowY);
    // The items the arrow offers for a cell; empty when it has no List rule
    // with a dropdown.
    std::vector<std::string> GetValidationListItems(int row, int col) const;
    // Enters `item` into the cell as typed, as picking it from the list does.
    // False (nothing changes) when it is not one of the cell's items.
    bool ChooseValidationListItem(int row, int col, const std::string& item);

    // ===== CONDITIONAL FORMATS, VALIDATION, COMMENTS, LINKS =====
    // The formats over a range are the sheet's (SpreadsheetSheet::
    // AddConditionalFormat, GetConditionalFormatting); the grid draws them,
    // as the printed page does. These act on the selection, as the dialogs do.
    // Each call is one undo step, as the dialogs' changes are.
    // A rule over the selection (GetFormattingRange), added after the others.
    void AddSelectionConditionalFormat(const ConditionalFormatRule& rule);
    // A format over its own range on the active sheet, added after the others.
    void AddConditionalFormat(const ConditionalFormat& format);
    // Replaces rule `rule` of the active sheet's format `format`
    // (GetConditionalFormats() order); false when there is no such rule.
    bool SetConditionalFormatRule(int format, int rule, const ConditionalFormatRule& value);
    // Deletes that rule, and the format with it when it was the last.
    bool RemoveConditionalFormatRule(int format, int rule);
    // Removes every format that covers a cell of the selection.
    void ClearSelectionConditionalFormats();
    // The selection's validation rule; a rule of type Any removes it.
    void SetSelectionValidation(const DataValidation& rule);

    // A cell's note: a red corner marks it, and resting the pointer on the
    // cell shows it. Each change is an undo step; empty text removes it.
    void SetCellComment(int row, int col, const std::string& text, const std::string& author = "");
    void RemoveCellComment(int row, int col);
    // A cell's link: a web or mail address, a file, or a place in the
    // workbook (HyperlinkType::InternalCell, "Sheet2.B4"). Its text shows
    // blue and underlined, the pointer resting on it shows where it goes, and
    // Ctrl+click opens it. Each change is an undo step.
    void SetCellHyperlink(int row, int col, const CellHyperlink& link);
    void RemoveCellHyperlink(int row, int col);
    // Opens the cell's link: an address through the system (OpenURL), or
    // `onOpenHyperlink` when set; a place in the workbook by selecting it.
    // False when the cell has no link.
    bool OpenHyperlink(int row, int col);
    std::function<void(const CellHyperlink& link)> onOpenHyperlink;

    // The dialogs that edit them for the selection, built from the
    // framework's elements (UltraCanvasSpreadsheetRulesDialogs.cpp): the
    // conditional formats over it (add, change, delete), its validation
    // rule, the active cell's comment and its link.
    void ShowConditionalFormatDialog();
    void ShowDataValidationDialog();
    void ShowCommentDialog();
    void ShowHyperlinkDialog();

    // ===== FORMATTING =====
    // The range the SetSelection* / AdjustSelection* calls actually write to.
    // Identical to GetSelection() for an ordinary range; a whole-column or
    // whole-row selection (from a header click, or SelectAll) is clipped to the
    // cells that exist, because walking its full 1,048,576 rows would allocate
    // a cell for every empty one.
    CellRange GetFormattingRange() const;
    void SetSelectionFont(const CellFont& font);
    void SetSelectionFontFamily(const std::string& family);
    void SetSelectionFontSize(float size);
    void SetSelectionBold(bool bold);
    void SetSelectionItalic(bool italic);
    void SetSelectionUnderline(UnderlineStyle style = UnderlineStyle::Single);
    void SetSelectionFontColor(const Color& color);
    void SetSelectionBackgroundColor(const Color& color);
    void SetSelectionBorders(const CellBorders& borders);
    void SetSelectionAlignment(HorizontalAlignment h, VerticalAlignment v);
    void SetSelectionNumberFormat(const NumberFormat& format);
    void SetSelectionWrapText(bool wrap);
    
    // Add `delta` to the decimal places of every selected cell's number format
    // (the "increase/decrease decimals" commands). A General cell becomes a
    // plain Number format first, as in Excel and LibreOffice.
    void AdjustSelectionDecimalPlaces(int delta);

    // Negative numbers of the selection in red, whatever its number format;
    // and whether the active cell's are.
    void SetSelectionNegativeRed(bool red);
    bool GetActiveCellNegativeRed() const;
    // The selection's number format as a code ("0.0 \"kg\"", "#,##0;[Red]-#,##0",
    // see UltraCanvasSpreadsheetNumberFormat.h): the dialog, over the window,
    // with a preview of the active cell's value.
    void ShowNumberFormatDialog();
    // Numbers kept as text in the selection - "1,234.50 €" from an older
    // version or another program - become numbers. Returns how many did.
    int ConvertSelectionTextToNumbers();

    CellFont GetActiveCellFont() const;
    Color GetActiveCellBackgroundColor() const;
    HorizontalAlignment GetActiveCellHAlign() const;
    VerticalAlignment GetActiveCellVAlign() const;
    NumberFormat GetActiveCellNumberFormat() const;
    bool GetActiveCellWrapText() const;

    // ===== FORMATTING MENU =====
    // The cell-formatting menu (alignment, number format presets, font style,
    // column width) that the grid opens on a right-click. Defined in
    // UltraCanvasSpreadsheetFormatMenu.h/.cpp.
    void ShowFormatMenuAt(int windowX, int windowY);
    bool IsFormatMenuEnabled() const { return formatMenuEnabled_; }
    void SetFormatMenuEnabled(bool enabled) { formatMenuEnabled_ = enabled; }

    // ===== SHEET TAB MENU =====
    // Right-click on a sheet tab opens a menu to insert a sheet before or
    // after it, duplicate, rename, move it left, right, to the start or the
    // end, and delete it (not the last one); a right-click beside the tabs
    // offers inserting one. Double-clicking a tab renames it. Defined in
    // UltraCanvasSpreadsheetFormatMenu.h/.cpp. On by default.
    void ShowSheetTabMenuAt(int sheetIndex, int windowX, int windowY);
    bool IsSheetTabMenuEnabled() const { return sheetTabMenuEnabled_; }
    void SetSheetTabMenuEnabled(bool enabled) { sheetTabMenuEnabled_ = enabled; }
    // Asks for the sheet's new name in a dialog (filled with the current
    // one) and renames it; a name ValidateSheetName rejects is explained and
    // asked for again.
    void PromptRenameSheet(int index);

    // The menu of the column headers (`columns`) or the row headers, for the
    // columns or rows selected: format, width or height, insert, delete, clear,
    // hide and show, cut, copy and paste. A right-click on a header opens it
    // unless onCellContextMenu is set.
    void ShowHeaderMenuAt(bool columns, int windowX, int windowY);
    // Asks for the selected columns' width, or the rows' height, in pixels.
    void PromptColumnWidth();
    void PromptRowHeight();
    // As many rows (columns) as are selected, before them or `after` them; and
    // the selected ones away. A selection of whole columns inserts and deletes
    // no rows, and the other way round. Each is one undo step.
    void InsertSelectedRows(bool after = false);
    void InsertSelectedColumns(bool after = false);
    void DeleteSelectedRows();
    void DeleteSelectedColumns();
    // Hides the selected columns (rows), or shows the hidden ones among and
    // directly beside them.
    void SetSelectedColumnsHidden(bool hidden);
    void SetSelectedRowsHidden(bool hidden);

    // ===== SPELLING =====
    // Misspelled words of the text cells in view - not of formulas or numbers
    // - are underlined, and those of the text being typed, by the shared
    // checker (UltraCanvasSpellChecker.h) in the language chosen there; a
    // right-click on one offers corrections, adding it to the dictionary and
    // ignoring it. Off by default. False when it cannot be turned on: no
    // dictionary is installed. Defined in UltraCanvasSpreadsheetSpellCheck.cpp.
    bool SetSpellCheckEnabled(bool enabled);
    bool IsSpellCheckEnabled() const;
    void RunSpellCheck();   // checks everything in view again
    // SetSpellCheckEnabled as a menu or a toolbar button runs it: a message
    // says why when it cannot be turned on.
    void RequestSpellCheck(bool enabled);
    // The misspelled words of a cell, as far as they have been checked.
    std::vector<SpellError> GetCellSpellErrors(int row, int col) const;
    // Puts `replacement` where `error` is in the cell's text: one undo step.
    bool ApplySpellSuggestion(int row, int col, const SpellError& error, const std::string& replacement);
    // Check spelling, the dictionaries, automatic detection and a recheck:
    // the Spelling entry of the cell menu, for an application's own menu too.
    std::vector<MenuItemData> BuildSpellingMenuItems();
    // The corrections for the misspelled word at a point of the grid
    // (element-local) in cell (row, col), or for the cell's first one.
    std::vector<MenuItemData> BuildSpellSuggestionItems(int row, int col, const Point2Di& at);
    // Opens the menu with the corrections of a misspelled word, the first one
    // highlighted, so the arrow keys and Enter choose it: what the key set
    // with UltraCanvasSpellChecker::SetSuggestionShortcut (F7) does. While a
    // text is typed, the word is the one the caret is in or behind; otherwise
    // the active cell's, else that of the last entry, else the last one before
    // the active cell, else the first one after it, of the cells in view - the
    // cell is selected. Asked again, the one before that. False when no word
    // is marked.
    bool OpenSpellSuggestions();
    // The menu of the active cell - the editor's while a text is typed - with
    // its first entry highlighted, as the context-menu key and Shift+F10 open it.
    bool OpenContextMenuAtActiveCell();
    // Whether a misspelled word entered here is corrected, once
    // UltraCanvasSpellChecker::SetAutoCorrectOptions has switched that on (on
    // by default): when the character after it is typed, the last one when the
    // entry ends. A formula, and a cell with a validation rule, are left as
    // entered. Each correction is an undo step, and a word whose correction
    // was undone is not corrected again.
    void SetAutoCorrectEnabled(bool enabled) { autoCorrectEnabled_ = enabled; }
    bool IsAutoCorrectEnabled() const { return autoCorrectEnabled_; }
    // Turned on or off from the grid's own menu, or automatic detection or
    // correcting as you type switched there: for an application that
    // remembers them.
    std::function<void(bool)> onSpellCheckChange;
    // The checker found the text to be in another language (automatic
    // detection, off until the menu or SetLanguageDetectionOptions turns it
    // on). Unset, the grid changes the dictionary to it.
    std::function<void(const std::string&)> onSpellLanguageSuggested;

    // Deletes the sheet - after an OK/Cancel question when it holds any
    // cells. Never the last sheet.
    void RequestRemoveSheet(int index);

    // ===== FUNCTION MENU =====
    // The "fx" button at the right end of the formula bar opens a menu of
    // every function the formula engine knows, by category and A to Z; the
    // name and description of each is shown. Picking one inserts it (see
    // InsertFunction). Defined in UltraCanvasSpreadsheetFormatMenu.h/.cpp.
    void ShowFunctionMenuAt(int windowX, int windowY);
    bool IsFunctionMenuEnabled() const { return functionMenuEnabled_; }
    void SetFunctionMenuEnabled(bool enabled) { functionMenuEnabled_ = enabled; Invalidate(); }
    // Inserts NAME() at the caret of the formula being edited, with the caret
    // between the parentheses. Not editing, it starts editing the active cell
    // in the formula bar: a formula is wrapped (=A1+B1 becomes =NAME(A1+B1),
    // the caret before the closing parenthesis), any other cell becomes
    // =NAME().
    void InsertFunction(const std::string& name);
    // The function menu below the "fx" button (or the active cell, without a
    // formula bar): for a toolbar button of the application.
    void OpenFunctionMenu();
    // The values beside (row, col) a new `functionName` would take - what
    // InsertFunction("SUM") puts between the brackets: the run of numbers above
    // the cell, or the one at its left when that is nearer. One blank cell is
    // bridged; a heading or an earlier total ends the run. start is invalid
    // when there is none, or the function takes no range.
    CellRange ProposeFunctionRange(const std::string& functionName, int row, int col) const;
    // Help while a formula is typed: the functions that start with what was
    // typed (Tab picks), the arguments still missing greyed behind the text,
    // the argument at the caret explained. On by default. A bracket left open
    // is closed when the entry ends, with or without it.
    bool IsFormulaHelpEnabled() const { return formulaHelpEnabled_; }
    void SetFormulaHelpEnabled(bool enabled);
    
    // ===== MERGE CELLS =====
    bool MergeSelection();
    void UnmergeSelection();
    void MergeCells(const CellRange& range);
    void UnmergeCells(const CellRange& range);
    bool IsCellMerged(int row, int col) const;
    
    // ===== FREEZE PANES =====
    void FreezeRows(int count);
    void FreezeColumns(int count);
    void FreezePanes(int rows, int cols);
    void FreezePanesAtSelection();
    void UnfreezePanes();
    bool HasFrozenPanes() const;
    int GetFrozenRowCount() const;
    int GetFrozenColumnCount() const;
    
    // ===== ROWS AND COLUMNS =====
    int GetColumnWidth(int col) const;
    void SetColumnWidth(int col, int width);
    void AutoFitColumnWidth(int col);
    void AutoFitSelectedColumns();
    // Fit every used column the loaded document did not size. Called
    // automatically after a file load; also useful after filling a sheet from
    // code. Measures with the live render context when there is one.
    void AutoFitUnsizedColumns();
    // Queue that pass for the next render, when text can be measured properly.
    void RequestAutoFitForUnsizedColumns() { autoFitPending_ = true; }
    void SetColumnHidden(int col, bool hidden);
    bool IsColumnHidden(int col) const;
    void InsertColumns(int count = 1);
    void InsertColumnsAt(int col, int count = 1);
    void DeleteColumns(int count = 1);
    void DeleteColumnsAt(int col, int count = 1);
    
    int GetRowHeight(int row) const;
    void SetRowHeight(int row, int height);
    void AutoFitRowHeight(int row);
    void AutoFitSelectedRows();
    void SetRowHidden(int row, bool hidden);
    void SetRowsHidden(int first, int last, bool hidden);
    bool IsRowHidden(int row) const;
    void InsertRows(int count = 1);
    void InsertRowsAt(int row, int count = 1);
    void DeleteRows(int count = 1);
    void DeleteRowsAt(int row, int count = 1);
    
    // ===== CLIPBOARD =====
    // Copy and Cut keep the cells whole for a paste in this program, and put
    // them on the system clipboard as other programs read them: the shown
    // text, a tab between cells and a line per row, beside an HTML table.
    // Paste takes the grid's own copy while the system clipboard still holds
    // it; else what another program copied - its HTML table, or tab- or
    // comma-separated text - each value read as if typed. Every paste is one
    // undo step. With a chart selected, Copy and Cut take the chart instead:
    // a static copy for a document or a slide (CopyChartToClipboard,
    // UltraCanvasOfficeClipboard.h), a picture and its data for other programs.
    // With a picture selected they take the picture (its bytes as an image);
    // a picture on the clipboard - a screenshot, picture files copied in a
    // file manager (GetClipboardPictures) - is pasted as a picture at the
    // active cell.
    void Cut();
    void Copy();
    void Paste();
    void PasteSpecial(const PasteOptions& options);
    std::string RangeAsText(const CellRange& range) const;
    std::string RangeAsHtml(const CellRange& range) const;
    // Another program's cells, pasted at the active cell; false when there
    // is nothing to paste (no table, no text).
    bool PasteHtml(const std::string& html);
    bool PasteText(const std::string& text);

    // ===== DRAWING A CELL =====
    // One cell of `sheet` in `bounds` - its fill, its value as its format
    // shows it, its borders - as the grid draws it; printing draws its pages
    // with it (UltraCanvasSpreadsheetPrint.h).
    static void PaintCell(IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col, const Rect2Di& bounds);

    // What PaintCell draws of a cell, and how. The grid and the print pages
    // draw the fills of a row first and its values over them, so that a text
    // can run over the empty cells beside its own.
    struct CellPaintOptions {
        bool background = true;           // the fill and a data bar
        bool content = true;              // the value, the borders, the comment corner
        int overflowLeft = 0;             // pixels the text may reach beyond the cell
        int overflowRight = 0;
        bool faded = false;               // cut, not pasted yet: the value in a pale tone
        Color page = Colors::White;       // what is behind the cells, and the ink on it: on a dark page
        Color ink = Colors::Black;        // the cell's own colours are fitted to the two
        std::optional<std::string> text;  // in place of the value: what is being typed
        std::vector<std::pair<size_t, size_t>> misspelled;   // byte offset and length of words to underline
        std::vector<Rect2Df>* misspelledAt = nullptr;        // takes where each of them was drawn
    };
    static void PaintCell(IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col, const Rect2Di& bounds,
                          const CellPaintOptions& options);

    // How far a text too long for its cell reaches over the empty cells beside
    // it: to the right, to the left when it is aligned right, both ways when
    // centred. Nothing for a number, a wrapped or merged cell, a text of
    // several lines, or a neighbour that holds something. `width` is the cell's.
    struct CellTextOverflow {
        int left = 0, right = 0;          // pixels beyond the cell
        int firstCol = 0, lastCol = 0;    // the columns the text covers
        bool Any() const { return left > 0 || right > 0; }
    };
    static CellTextOverflow GetCellTextOverflow(IRenderContext* ctx, const SpreadsheetSheet& sheet, int row, int col,
                                                int width);
    bool HasClipboardData() const { return clipboardOp_ != ClipboardOperation::NoOperation; }
    void ClearClipboard();
    
    // ===== CHARTS (UltraCanvasSpreadsheetChart.h) =====
    // On the active sheet. `chart` placed as its anchor says, its data read
    // from the cells, selected; its index. One undo step.
    int InsertChart(const SpreadsheetChart& chart);
    // A chart of `kind` over the selection (MakeSpreadsheetChart): -1 when
    // the selection holds no number to plot.
    int InsertChartFromSelection(RichChart::Kind kind, bool stacked = false,
                                 SpreadsheetChartSeriesIn seriesIn = SpreadsheetChartSeriesIn::Automatic);
    int GetChartCount() const;
    const SpreadsheetChart* GetChart(int index) const;
    // Chart `index` becomes `chart` (its kind, title, legend, anchor ...),
    // its data read again. One undo step; false for no such chart.
    bool SetChart(int index, const SpreadsheetChart& chart);
    bool RemoveChart(int index);                 // one undo step
    int GetSelectedChart() const;                // -1: none
    void SelectChart(int index);                 // -1 selects none
    // Reads every sheet's charts from their cells again; true when any
    // changed. The grid does it before drawing and saving, after its cells
    // changed.
    bool RefreshCharts();
    // Chart `index`'s box in the element's coordinates (it may lie outside
    // the cells shown).
    Rect2Di GetChartBounds(int index) const;
    // A dialog for chart `index`: its kind, title, legend and - for a chart
    // made from a block of cells - whether its series run along the rows.
    // OK is one undo step.
    void ShowChartPropertiesDialog(int index);
    // A chart of type `type` (SpreadsheetChartTypes) over the selection: -1,
    // and why in `problem` (in the reader's language), when the selection
    // does not fit the type - "A bubble chart needs three columns of
    // numbers ...".
    int InsertChartOfTypeFromSelection(size_t type, std::string* problem = nullptr);
    // The chart gallery (ShowSpreadsheetChartGallery) over the selection;
    // the type picked is inserted, or a message says why it cannot be.
    void ShowInsertChartDialog();
    // The chart gallery for chart `index`, its own type chosen; the type
    // picked becomes its type (one undo step).
    void ShowChartTypeDialog(int index);

    // ===== PICTURES (UltraCanvasSpreadsheetPicture.h) =====
    // On the active sheet, above the cells and under the charts. `picture`
    // placed as its anchor says (PlaceSpreadsheetPicture), named "Picture N"
    // when it has no name, selected; its index. One undo step; -1 without
    // bytes.
    int InsertPicture(const SpreadsheetPicture& picture);
    // A picture of `bytes` (MakeSpreadsheetPicture) at the active cell, at
    // its own size but no larger than 640 x 480: its index, -1 when the
    // bytes are no picture. `description` is its alt text.
    int InsertPictureFromData(std::vector<uint8_t> bytes, const std::string& mimeType = std::string(),
                              const std::string& description = std::string());
    int GetPictureCount() const;
    const SpreadsheetPicture* GetPicture(int index) const;
    // Picture `index` becomes `picture` (its anchor, name, description ...).
    // One undo step; false for no such picture.
    bool SetPicture(int index, const SpreadsheetPicture& picture);
    bool RemovePicture(int index);               // one undo step
    int GetSelectedPicture() const;              // -1: none
    // -1 selects none; selecting a picture lets go of a selected chart, and
    // selecting a chart of a selected picture.
    void SelectPicture(int index);
    // Picture `index`'s box in the element's coordinates (it may lie outside
    // the cells shown).
    Rect2Di GetPictureBounds(int index) const;

    // ===== PIVOT TABLES (UltraCanvasSpreadsheetPivot.h) =====
    // `pivot` written onto sheet `sheetIndex` - or, with -1, onto a new
    // sheet after the active one, at A1 - computed from its source; its
    // index on that sheet, or -1 and why in `problem`. Its cells are the
    // pivot's: typing, pasting or clearing them is refused.
    int InsertPivotTable(const SpreadsheetPivotTable& pivot, int sheetIndex, std::string* problem = nullptr);
    // Pivot `index` of sheet `sheetIndex` becomes `pivot`, its cells
    // written again (cleared where it stood before).
    bool SetPivotTable(int sheetIndex, int index, const SpreadsheetPivotTable& pivot, std::string* problem = nullptr);
    // Removes the pivot and clears its cells.
    bool RemovePivotTable(int sheetIndex, int index);
    // Computes the pivot from its source again ("Refresh").
    bool RefreshPivotTable(int sheetIndex, int index, std::string* problem = nullptr);
    // Every pivot of the workbook; how many were written. A pivot read from
    // a file that the model cannot represent keeps its cells.
    int RefreshPivotTables();
    // Refreshes the pivots whose source cells changed since they were last
    // written; true when any was. The grid does it before drawing, the
    // writers before saving.
    bool RefreshChangedPivotTables();
    // The pivot whose cells hold the active cell of the active sheet: its
    // index there, -1 for none.
    int GetActivePivotTable() const;
    // Pivot `index` of the active sheet takes its data from `range` of
    // `sheetName`; its fields are kept where the new source has their
    // columns (matched by name).
    bool SetPivotTableSource(int index, const std::string& sheetName, const CellRange& range,
                             std::string* problem = nullptr);
    // A new sheet after the active one holding the source rows behind
    // cell (row, col) of the active sheet - a pivot's value or total -
    // under the source's field names; its index, -1 for any other cell.
    int DrillDownPivotCell(int row, int col);
    // The field list (ShowSpreadsheetPivotDialog) for a new pivot over the
    // selection (Insert > Pivot table), or for pivot `index` of the active
    // sheet; OK writes it.
    void ShowInsertPivotTableDialog();
    void ShowPivotTableDialog(int index);
    // Asks for pivot `index`'s source range ("Sheet1.A1:D40").
    void ShowPivotSourceDialog(int index);

    // ===== UNDO/REDO =====
    void Undo();
    void Redo();
    bool CanUndo() const { return !undoStack_.empty(); }
    bool CanRedo() const { return !redoStack_.empty(); }
    void ClearUndoHistory();
    std::string GetUndoDescription() const;
    std::string GetRedoDescription() const;
    
    // ===== FIND/REPLACE =====
    CellAddress FindNext(const std::string& searchText, bool matchCase = false, 
                         bool matchEntireCell = false, bool searchFormulas = false);
    std::vector<CellAddress> FindAll(const std::string& searchText, bool matchCase = false,
                                     bool matchEntireCell = false, bool searchFormulas = false);
    int ReplaceAll(const std::string& searchText, const std::string& replaceText,
                   bool matchCase = false, bool matchEntireCell = false);
    
    // ===== SORTING & FILTERING =====
    void SortSelection(const std::vector<SortCriteria>& criteria);
    void SortSelectionAscending();
    void SortSelectionDescending();
    // Sort the selected block by one of its columns. Only the selected rows
    // move, and every selected column moves with them, so each row of the
    // block stays together; cells outside the selection are not touched.
    void SortSelectionByColumn(int column, SortOrder order);
    // SortSelectionByColumn as the header sort buttons and the context
    // menu's Sort entries run it: when the block holds formulas (and the
    // formula warning is on) it first asks, OK/Cancel, whether to go ahead.
    void RequestSortSelectionByColumn(int column, SortOrder order);
    // Whether the selection can be sorted that way: one rectangular block of
    // two or more rows, not whole columns or rows, not over merged cells -
    // the selections that show header sort buttons.
    bool IsSelectionSortable() const { CellRange range; return GetHeaderSortableRange(range); }

    // ===== AUTO-FILL =====
    // Fill `destination` - the selection extended down, up, right or left -
    // from the selection, as dragging the fill handle does: number series
    // continue, "Item 1" counts on, formulas shift their relative references,
    // anything else repeats (see SpreadsheetSheet::AutoFill). One undo step;
    // the destination is selected afterwards. False when the destination is
    // not such an extension or overlaps merged cells. AutoFillMode::Copy
    // repeats the selection as it is (no series), as a drag with Ctrl does.
    bool AutoFillSelection(const CellRange& destination,
                           AutoFillMode mode = AutoFillMode::Series);
    // Double-click on the fill handle: fills the selection down as far as the
    // data in the column next to it goes (see
    // SpreadsheetSheet::GetAutoFillDownEnd). False when there is none.
    bool AutoFillSelectionToDataEnd();
    // Ctrl+D / Ctrl+R: copies the selection's top row down over the rest of
    // it (its left column right across it); a selection one row high (one
    // column wide) copies the row above (the column to the left) into it.
    // Formulas shift their relative references. One undo step; the
    // selection stays. False when there is nothing to copy from.
    bool FillSelectionDown();
    bool FillSelectionRight();

    // Header sort buttons: while a block of two or more rows is selected, the
    // header of every column in it shows a small up/down button. Clicking it
    // sorts the block by that column (see SortSelectionByColumn); clicking the
    // same button again reverses the order. On by default.
    bool IsHeaderSortEnabled() const { return headerSortEnabled_; }
    void SetHeaderSortEnabled(bool enabled);
    // The column the current selection was last sorted by through its header
    // button, or -1 when the selection has not been sorted that way.
    int  GetHeaderSortColumn() const;
    bool GetHeaderSortAscending() const { return headerSortAscending_; }
    // A header sort of a block with formulas that read other rows (=E2+D3)
    // first asks, in an OK/Cancel warning, whether to go ahead: formulas move
    // with their rows, so those read other data after it. On by default.
    bool IsSortFormulaWarningEnabled() const { return sortFormulaWarningEnabled_; }
    void SetSortFormulaWarningEnabled(bool enabled) { sortFormulaWarningEnabled_ = enabled; }
    // Over the selected block (its first row the headers), or all the sheet
    // holds when a single row or cell is selected.
    void SetAutoFilter();
    void RemoveAutoFilter();
    void ApplyFilter(int column, const ColumnFilter& filter);
    void ClearAllFilters();
    
    // ===== NAMED RANGES =====
    // A workbook name is visible from every sheet (sheetScope "") or only
    // from the sheet it is scoped to; the same name may stand once for the
    // workbook and once per sheet ("Total" on each month's sheet). Names are
    // matched without regard to case. The range says which sheet it covers
    // (range.start.sheetName); a scoped name that says none covers its own
    // sheet, an unscoped one the sheet of the formula using it.
    void AddNamedRange(const std::string& name, const CellRange& range,
                       const std::string& sheetScope = "");
    // Without a scope: the name under any scope. With one: only there
    // ("" is the workbook's).
    void RemoveNamedRange(const std::string& name);
    void RemoveNamedRange(const std::string& name, const std::string& sheetScope);
    bool HasNamedRange(const std::string& name) const;
    bool HasNamedRange(const std::string& name, const std::string& sheetScope) const;
    // The range of the name under exactly that scope, its sheet filled in as
    // above; an invalid range when there is none.
    CellRange GetNamedRange(const std::string& name, const std::string& sheetScope = "") const;
    // What `name` means in a formula on sheet `fromSheet`: the name scoped to
    // that sheet, else the workbook's - never another sheet's. An invalid
    // range when neither exists (the formula shows #NAME?).
    CellRange ResolveNamedRange(const std::string& name, const std::string& fromSheet) const;
    // Whether a formula on `fromSheet` sees a name `name` at all. A name it
    // sees whose range is invalid covered a sheet since deleted: #REF!, not
    // #NAME?. Deleting a sheet removes the names scoped to it and breaks
    // those covering it; undoing the delete brings both back.
    bool IsNamedRangeVisible(const std::string& name, const std::string& fromSheet) const;
    std::vector<std::string> GetNamedRangeNames() const;
    // Every name with its scope (NamedRange::sheetScope, "" for the
    // workbook's) and its range as it was given.
    std::vector<NamedRange> GetNamedRangeList() const {
        std::vector<NamedRange> list;
        list.reserve(namedRanges_.size());
        for (const auto& entry : namedRanges_) list.push_back(entry.second);
        return list;
    }
    
    // ===== FORMULA ENGINE =====
    SpreadsheetFormulaEngine* GetFormulaEngine() { return formulaEngine_.get(); }
    void Recalculate();
    void RecalculateAll();
    bool IsAutoCalculateEnabled() const;
    void SetAutoCalculate(bool enabled);
    
    // ===== FILE OPERATIONS =====
    // `password` opens a password-protected .xlsx (also one named .xls): the
    // ECMA-376 agile encryption Excel 2010 and later write, see
    // UltraCanvasOfficeEncryption.h. Without it such a file fails with a
    // message saying a password is needed; a wrong one, with "The password is
    // not correct". UltraCanvasFileLoader::RequestDocumentPassword asks the
    // user for it. It opens a password-protected .ods too - LibreOffice's
    // "Save with password", decrypted by UltraCanvasOdfEncryption.h. Other
    // formats ignore it.
    bool LoadFromFile(const std::string& filePath, const std::string& password = std::string());
    // The type is the extension's: .ods, .xlsx (and the templates .ots,
    // .xltx), .csv, .tsv.
    // `password` saves a password-protected .xlsx or .xltx (agile encryption,
    // AES-256 / SHA-512, what Excel 2013 and later write). Any other format
    // with a password is refused rather than saved unprotected.
    bool SaveToFile(const std::string& filePath, const std::string& password = std::string());
    // .ods and .xlsx; an .ots or .xltx path is written as that template.
    bool LoadODS(const std::string& filePath, const std::string& password = std::string());
    bool SaveODS(const std::string& filePath);
    bool LoadXLSX(const std::string& filePath, const std::string& password = std::string());
    bool SaveXLSX(const std::string& filePath, const std::string& password = std::string());
    // Legacy Excel workbooks (.xls): Excel 97-2003 and 5.0/95 binary files, and
    // what else Excel opens under the name - an .xlsx renamed, an HTML table, an
    // Excel 2003 XML workbook, delimited text. Read only: save as .xlsx or .ods.
    // See UltraCanvasSpreadsheetXls.h.
    bool LoadXLS(const std::string& filePath, const std::string& password = std::string());
    // Load a CSV/TSV file. The single-argument form auto-detects the encoding,
    // field separator and decimal separator (see CSVDetectOptions); use the
    // WithOptions form to apply settings chosen in the import dialog.
    bool LoadCSV(const std::string& filePath, int sheetIndex = 0);
    bool LoadCSVWithOptions(const std::string& filePath, const CSVImportOptions& options,
                            int sheetIndex = 0);
    bool SaveCSV(const std::string& filePath, int sheetIndex = -1);
    // Save a sheet as CSV/TSV using explicit export settings (separator, quote
    // character, quoting policy, encoding and line ending). sheetIndex < 0 saves
    // the active sheet.
    bool SaveCSVWithOptions(const std::string& filePath, const CSVExportOptions& options,
                            int sheetIndex = -1);
    // Build the CSV/TSV text for a sheet (UTF-8, before charset encoding) using
    // the given options. Used by the export dialog for a live preview.
    std::string ExportCSVToString(const CSVExportOptions& options, int sheetIndex = -1) const;

    // After any Load*/Save* call that returns false, this holds a human-readable
    // reason (e.g. "file locked by another application", "unsupported format").
    // Empty after a successful operation.
    const std::string& GetLastError() const { return lastError_; }

    // ===== PRINT =====
    PrintSettings& GetPrintSettings();
    const PrintSettings& GetPrintSettings() const;
    void SetPrintArea(const CellRange& range);
    void ClearPrintArea();
    
    // ===== VIEW SETTINGS =====
    bool GetShowGridlines() const { return showGridlines_; }
    void SetShowGridlines(bool show) { showGridlines_ = show; Invalidate(); }
    bool GetShowRowHeaders() const { return showRowHeaders_; }
    void SetShowRowHeaders(bool show);
    bool GetShowColumnHeaders() const { return showColumnHeaders_; }
    void SetShowColumnHeaders(bool show);
    bool GetShowFormulaBar() const { return showFormulaBar_; }
    void SetShowFormulaBar(bool show);
    bool GetShowSheetTabs() const { return showSheetTabs_; }
    void SetShowSheetTabs(bool show);
    int GetZoomLevel() const;
    void SetZoomLevel(int percent);
    
    // ===== COLORS =====
    // The grid follows the theme (ApplyTheme) until a style is set by hand;
    // one colour set by hand lasts until the theme changes.
    const SpreadsheetStyle& GetStyle() const { return style_; }
    void SetStyle(const SpreadsheetStyle& style);
    void ApplyTheme(const UltraCanvasTheme& theme) override;
    void SetGridlineColor(const Color& color) { style_.gridlineColor = color; Invalidate(); }
    void SetHeaderBackgroundColor(const Color& color) { style_.headerBackgroundColor = color; Invalidate(); }
    void SetSelectionColor(const Color& color) { style_.selectionColor = color; Invalidate(); }
    void SetSelectionBorderColor(const Color& color) { style_.selectionBorderColor = color; Invalidate(); }
    
    // ===== UTILITY =====
    CellAddress GetCellAtPosition(int x, int y) const;
    Rect2Di GetCellBounds(int row, int col) const;
    void Invalidate();
    size_t GetMemorySize() const;
    
private:
    void RenderFormulaBar(IRenderContext* ctx);
    void RenderColumnHeaders(IRenderContext* ctx);
    void RenderRowHeaders(IRenderContext* ctx);
    void RenderCornerHeader(IRenderContext* ctx);
    void RenderCells(IRenderContext* ctx);
    void RenderCell(IRenderContext* ctx, int row, int col, const Rect2Di& bounds);
    CellPaintOptions SheetPaintOptions() const;   // with the grid's page and ink
    void RenderSelection(IRenderContext* ctx);
    void RenderFormulaRangeHighlights(IRenderContext* ctx);
    void RenderFreezeLines(IRenderContext* ctx);
    void RenderSheetTabs(IRenderContext* ctx);
    // The tab strip: the scroll buttons, the tabs that fit from the first
    // scrolled-to tab on, and the "+" button. Shared by drawing and
    // hit-testing so a click lands on what is drawn.
    struct SheetTabLayout {
        Rect2Di prevButton, nextButton, addButton;
        std::vector<std::pair<int, Rect2Di>> tabs;   // sheet index, rect
        bool canScrollPrev = false, canScrollNext = false;
    };
    SheetTabLayout LayoutSheetTabs(int firstTab) const;
    int SheetTabWidth(const std::string& name) const;
    void EnsureSheetTabVisible(int index);
    void RenderScrollbars(IRenderContext* ctx);
    void RenderCellEditor(IRenderContext* ctx);
    // While a formula is typed, the signature of the function call the caret
    // is in, under the editor, with the argument being typed in bold.
    void RenderFunctionHint(IRenderContext* ctx);   // draws the editor child
    void RenderClipboardIndicator(IRenderContext* ctx);
    void RenderAutoFillHandle(IRenderContext* ctx);
    
    void UpdateLayout();
    void CalculateBounds();
    
    void HandleMouseDown(const UCEvent& event);
    void HandleMouseUp(const UCEvent& event);
    void HandleMouseMove(const UCEvent& event);
    void HandleMouseDoubleClick(const UCEvent& event);
    void HandleMouseWheel(const UCEvent& event);
    void HandleKeyDown(const UCEvent& event);
    void HandleKeyPress(const UCEvent& event);
    
    enum class HitArea { Nowhere, FormulaBar, ColumnHeader, RowHeader, CornerHeader, 
                         Cell, ColumnResizer, RowResizer, SheetTab, 
                         HorizontalScrollbar, VerticalScrollbar, AutoFillHandle,
                         ColumnSortButton, ValidationListButton };
    struct HitTestResult { HitArea area = HitArea::Nowhere; int row = -1; int col = -1; int tabIndex = -1;
                           bool addSheetButton = false; int tabScroll = 0;
                           bool functionMenuButton = false; };
    // The "fx" button at the right end of the formula bar (empty when off).
    Rect2Di FunctionMenuButtonRect() const;
    HitTestResult HitTest(int x, int y) const;

    // Header sort buttons: the block they sort (false when the selection is
    // not one), and where a column's button sits in its header cell (an empty
    // rect when the column is too narrow to carry one).
    bool GetHeaderSortableRange(CellRange& range) const;
    Rect2Di GetHeaderSortButtonRect(int colX, int colWidth) const;
    void RenderHeaderSortButton(IRenderContext* ctx, const Rect2Di& button, bool sorted,
                                bool ascending, const Color& color);
    // The fill-handle drag's destination for a pointer over (row, col): the
    // source extended along the axis the pointer has moved furthest out on.
    CellRange AutoFillTargetFor(int row, int col) const;
    bool FillSelectionAlong(bool down);   // FillSelectionDown / FillSelectionRight
    
    void BeginUndoGroup(UndoActionType type, const std::string& description);
    void RecordCellChange(int row, int col);
    void RecordRangeChange(const CellRange& range);
    void CommitUndoGroup();
    void CancelUndoGroup();
    void PushUndo(const SpreadsheetUndoAction& action);
    void ApplyUndo(const SpreadsheetUndoAction& action);
    // Keeps the undo and redo history in step with a renamed or deleted
    // sheet: `keep` may edit each step and returns false to drop it.
    void RewriteUndoHistory(const std::function<bool(SpreadsheetUndoAction&)>& keep);
    // The sheet a step belongs to: by id, or by name for a step without one.
    SpreadsheetSheet* FindUndoSheet(const SpreadsheetUndoAction& action);
    // Deletes sheet `index`; with `record`, fills it in as the SheetDelete
    // step that puts it back (RestoreDeletedSheet).
    void RemoveSheetAt(int index, SpreadsheetUndoAction* record);
    void RestoreDeletedSheet(const SpreadsheetUndoAction& action);
    // Undoes (or redoes) a sheet insert, delete, rename or move step,
    // recording into `action` what the other direction needs.
    static bool IsSheetStep(UndoActionType type);
    void ApplySheetStep(SpreadsheetUndoAction& action, bool undo);
    void RecordSheetStep(UndoActionType type, const SpreadsheetSheet& sheet, const std::string& description);
    // Turns undo recording off for its lifetime: a file load builds a new
    // document, not a series of edits to undo.
    struct UndoRecordingPause {
        explicit UndoRecordingPause(UltraCanvasSpreadsheet& s) : sheet(s), was(s.recordingUndo_) { s.recordingUndo_ = false; }
        ~UndoRecordingPause() { sheet.recordingUndo_ = was; }
        UltraCanvasSpreadsheet& sheet;
        bool was;
    };
    static void RewriteSnapshotFormulas(SpreadsheetUndoAction& action,
                                        const std::function<std::string(const std::string&)>& rewrite);
    
    void InitializeDefaultSheet();
    // Clear/select the target sheet for a CSV import (creating Sheet1 when the
    // index is out of range). Shared by LoadCSV and LoadCSVWithOptions.
    SpreadsheetSheet* PrepareCSVSheet(int sheetIndex);
    void SetupSheetCallbacks(SpreadsheetSheet* sheet);
    std::string GenerateUniqueSheetName() const;
    void UpdateFormulaBar();
    void CommitEdit();
    // After rows or columns were inserted (count > 0) or deleted (count < 0)
    // on `changed`: the other sheets' formulas that name it, and the
    // workbook's names on it, move with its cells.
    // `step` (optional) records the other sheets' formulas it rewrote.
    void MoveReferencesToSheet(const SpreadsheetSheet& changed, bool columns, int at, int count,
                               SpreadsheetUndoAction* step = nullptr);
    // Inserts (count > 0) or deletes (count < 0) rows or columns of the
    // active sheet at `at`, as one undo step (InsertRowsAt and the others).
    void ChangeRowsOrColumns(bool columns, int at, int count);
    static bool IsStructureStep(UndoActionType type);
    void ApplyStructureStep(SpreadsheetUndoAction& action);
    // A typed plain value into a cell of the active sheet: an undo step,
    // onCellChange, and the formulas that read it recalculated.
    void SetCellFromEntry(int row, int col, const std::string& text);
    static bool PersonWritesDecimalComma();
    // After a commit: checks the entry against the cell's rule and, when it
    // breaks it, asks (onValidationFailed or the dialog) and acts on the answer.
    void CheckEnteredValue(int row, int col, const std::string& entered, SpreadsheetEditMode mode,
                           const SpreadsheetUndoAction& before, uint64_t serialBefore);
    void AskValidationFailure(const ValidationFailure& failure, std::function<void(ValidationAnswer)> answer);
    void ResolveValidationFailure(ValidationAnswer answer, const ValidationFailure& failure,
                                  SpreadsheetEditMode mode, const SpreadsheetUndoAction& before,
                                  bool tookUndoStep, uint64_t serialAfter);
    void RunAfterEditEnds(std::function<void()> action);
    // The list arrow beside the active cell; an empty rect when there is none.
    Rect2Di ValidationListButtonRect() const;
    void RenderValidationListButton(IRenderContext* ctx);
    Point2Di CellToScreen(int row, int col) const;
    Rect2Df CellAreaRect() const;   // the scrolling cell area, below/right of the headers
    // Where a range is drawn, ending just outside the cell area where it goes
    // on beyond it: the last row's own place is further than a line can be drawn.
    Rect2Df RangeOnScreen(const CellRange& range) const;
    CellAddress ScreenToCell(int x, int y) const;
    CellRange GetVisibleRange() const;
    bool IsCellVisible(int row, int col) const;

    // How far the scrollbars reach
    int GetMaxScrollRow() const;
    int GetMaxScrollColumn() const;
    void ScrollBarPressed(PaintedScrollbar& bar, const UCEvent& event);
    void ScrollBarTo(const PaintedScrollbar& bar, double offset);
};

// ============================================================================
// FACTORY FUNCTION
// ============================================================================

// UI elements derive from std::enable_shared_from_this, so create them as
// shared_ptr (matches CreateButton/CreateLabel and other framework factories).
inline std::shared_ptr<UltraCanvasSpreadsheet> CreateSpreadsheetElement(
    const std::string& id, float x, float y, float width, float height) {
    return std::make_shared<UltraCanvasSpreadsheet>(id, x, y, width, height);
}
inline std::shared_ptr<UltraCanvasSpreadsheet> CreateSpreadsheetElement(
        const std::string& id, float width, float height) {
    return std::make_shared<UltraCanvasSpreadsheet>(id, -1, -1, width, height);
}

} // namespace UltraCanvas

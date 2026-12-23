// core/UltraCanvasSpreadsheetFormatMenu.cpp
// Cell-formatting menu for UltraCanvasSpreadsheet.
// Version: 1.3.1 - hiding rows recalculates SUBTOTAL
// Version: 1.3.0 - the cell menu's clipboard, clear, insert, delete and spelling entries
//                  (BuildSpreadsheetCellMenuItems); the header menus (BuildSpreadsheetHeaderMenuItems) and
//                  what they do; Highlight negative numbers, Custom format, Convert text to numbers
// Version: 1.2.0 - the rename and delete sheet dialogs through Tr / TrF
// Version: 1.1.0 - the refused-entry dialog (AskValidationFailure) and a list rule's popup (ShowValidationListAt)
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheetFormatMenu.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <map>
#include <cmath>
#include <sstream>


namespace UltraCanvas {

namespace {

// Radio groups within the menu. Alignment and number format are independent
// single-choice sets, so they need distinct group ids.
constexpr int kGroupHAlign = 6101;
constexpr int kGroupVAlign = 6102;
constexpr int kGroupNumber = 6103;
constexpr int kGroupFontSize = 6104;

// The palette offered for text and background colour. Deliberately short: a
// menu is for the common choices, and a full picker belongs in a dialog.
struct NamedColor { const char* name; Color color; };

const std::vector<NamedColor>& PaletteColors() {
    static const std::vector<NamedColor> palette = {
        { "Black",       Color(0, 0, 0) },
        { "Dark grey",   Color(89, 89, 89) },
        { "Grey",        Color(166, 166, 166) },
        { "White",       Color(255, 255, 255) },
        { "Red",         Color(192, 0, 0) },
        { "Orange",      Color(237, 125, 49) },
        { "Yellow",      Color(255, 217, 102) },
        { "Green",       Color(112, 173, 71) },
        { "Blue",        Color(47, 117, 181) },
        { "Light blue",  Color(189, 215, 238) },
        { "Purple",      Color(112, 48, 160) },
    };
    return palette;
}

std::vector<MenuItemData> BuildColorItems(UltraCanvasSpreadsheet* sheet, bool background) {
    std::vector<MenuItemData> items;
    for (const auto& entry : PaletteColors()) {
        Color color = entry.color;
        items.push_back(MenuItemData::Action(entry.name, [sheet, color, background]() {
            if (background) sheet->SetSelectionBackgroundColor(color);
            else            sheet->SetSelectionFontColor(color);
        }));
    }
    return items;
}

std::vector<MenuItemData> BuildAlignmentItems(UltraCanvasSpreadsheet* sheet) {
    const HorizontalAlignment h = sheet->GetActiveCellHAlign();
    const VerticalAlignment   v = sheet->GetActiveCellVAlign();

    auto setH = [sheet](HorizontalAlignment target) {
        return [sheet, target]() { sheet->SetSelectionAlignment(target, sheet->GetActiveCellVAlign()); };
    };
    auto setV = [sheet](VerticalAlignment target) {
        return [sheet, target]() { sheet->SetSelectionAlignment(sheet->GetActiveCellHAlign(), target); };
    };

    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Radio(TrC("Spreadsheet", "General"), kGroupHAlign, h == HorizontalAlignment::General,
                                        setH(HorizontalAlignment::General)));
    items.push_back(MenuItemData::Radio(Tr("Left"), kGroupHAlign, h == HorizontalAlignment::Left,
                                        setH(HorizontalAlignment::Left)));
    items.push_back(MenuItemData::Radio(Tr("Center"), kGroupHAlign, h == HorizontalAlignment::Center,
                                        setH(HorizontalAlignment::Center)));
    items.push_back(MenuItemData::Radio(Tr("Right"), kGroupHAlign, h == HorizontalAlignment::Right,
                                        setH(HorizontalAlignment::Right)));
    items.push_back(MenuItemData::Radio(Tr("Justify"), kGroupHAlign, h == HorizontalAlignment::Justify,
                                        setH(HorizontalAlignment::Justify)));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Radio(Tr("Top"), kGroupVAlign, v == VerticalAlignment::Top,
                                        setV(VerticalAlignment::Top)));
    items.push_back(MenuItemData::Radio(Tr("Middle"), kGroupVAlign, v == VerticalAlignment::Middle,
                                        setV(VerticalAlignment::Middle)));
    items.push_back(MenuItemData::Radio(Tr("Bottom"), kGroupVAlign, v == VerticalAlignment::Bottom,
                                        setV(VerticalAlignment::Bottom)));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Checkbox(Tr("Wrap text"), sheet->GetActiveCellWrapText(),
                                           [sheet](bool on) { sheet->SetSelectionWrapText(on); }));
    return items;
}

std::vector<MenuItemData> BuildNumberItems(UltraCanvasSpreadsheet* sheet) {
    const NumberFormat active = sheet->GetActiveCellNumberFormat();

    std::vector<MenuItemData> items;
    for (const auto& preset : SpreadsheetNumberFormatPresets()) {
        if (preset.label.empty()) {
            items.push_back(MenuItemData::Separator());
            continue;
        }
        NumberFormat format = preset.format;
        MenuItemData item = MenuItemData::Radio(
            preset.label, kGroupNumber, SpreadsheetNumberFormatsEqual(active, format),
            [sheet, format]() { sheet->SetSelectionNumberFormat(format); });
        // The sample sits in the shortcut column, so each row reads
        // "Currency (€)        1.234,57 €".
        item.shortcut = preset.sample;
        items.push_back(item);
    }

    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Action(Tr("Increase decimals"),
                                         [sheet]() { sheet->AdjustSelectionDecimalPlaces(+1); }));
    items.push_back(MenuItemData::Action(Tr("Decrease decimals"),
                                         [sheet]() { sheet->AdjustSelectionDecimalPlaces(-1); }));
    items.push_back(MenuItemData::Checkbox(Tr("Highlight negative numbers"), sheet->GetActiveCellNegativeRed(),
                                           [sheet](bool on) { sheet->SetSelectionNegativeRed(on); }));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Action(Tr("Convert text to numbers"),
                                         [sheet]() { sheet->ConvertSelectionTextToNumbers(); }));
    MenuItemData custom = MenuItemData::Action(Tr("Custom format..."), [sheet]() { sheet->ShowNumberFormatDialog(); });
    if (active.UsesFormatCode()) custom.shortcut = active.formatCode;   // the one in effect
    items.push_back(custom);
    return items;
}

std::vector<MenuItemData> BuildFontItems(UltraCanvasSpreadsheet* sheet) {
    const CellFont font = sheet->GetActiveCellFont();

    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Checkbox(Tr("Bold"), font.bold,
                                           [sheet](bool on) { sheet->SetSelectionBold(on); }));
    items.push_back(MenuItemData::Checkbox(Tr("Italic"), font.italic,
                                           [sheet](bool on) { sheet->SetSelectionItalic(on); }));
    items.push_back(MenuItemData::Checkbox(Tr("Underline"), font.underline != UnderlineStyle::NoUnderline,
                                           [sheet](bool on) {
                                               sheet->SetSelectionUnderline(on ? UnderlineStyle::Single
                                                                               : UnderlineStyle::NoUnderline);
                                           }));
    items.push_back(MenuItemData::Separator());
    for (float size : { 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 14.0f, 18.0f, 24.0f }) {
        std::string label = std::to_string(static_cast<int>(size)) + " pt";
        items.push_back(MenuItemData::Radio(label, kGroupFontSize,
                                            std::fabs(font.size - size) < 0.01f,
                                            [sheet, size]() { sheet->SetSelectionFontSize(size); }));
    }
    return items;
}

// What the format entries will change: "B2:D5", "A:C" for whole columns, "3:7"
// for whole rows - the "A1:C1048576" of a header click says nothing useful -
// and nothing for the whole sheet.
std::string DescribeSelection(UltraCanvasSpreadsheet* sheet) {
    const CellRange sel = sheet->GetSelection();
    const bool wholeColumns = sel.end.row >= SpreadsheetLimits::MaxRows - 1;
    const bool wholeRows    = sel.end.col >= SpreadsheetLimits::MaxColumns - 1;

    if (wholeColumns && wholeRows) return std::string();
    if (wholeColumns) {
        const std::string first = CellAddress::ColumnToLetter(sel.start.col);
        return sel.start.col == sel.end.col ? first : first + ":" + CellAddress::ColumnToLetter(sel.end.col);
    }
    if (wholeRows) {
        const std::string first = std::to_string(sel.start.row + 1);
        return sel.start.row == sel.end.row ? first : first + ":" + std::to_string(sel.end.row + 1);
    }
    return sel.ToString();
}

std::vector<MenuItemData> BuildColumnItems(UltraCanvasSpreadsheet* sheet) {
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Action(Tr("Optimal width"),
                                         [sheet]() { sheet->AutoFitSelectedColumns(); }));
    items.push_back(MenuItemData::Separator());
    for (int width : { 60, 90, 120, 180, 240 }) {
        items.push_back(MenuItemData::Action(Tr("Column width") + " " + std::to_string(width) + " px",
                                             [sheet, width]() {
                                                 // GetFormattingRange, not
                                                 // GetSelection: a header click
                                                 // selects the sheet's whole
                                                 // extent.
                                                 CellRange sel = sheet->GetFormattingRange();
                                                 for (int c = sel.start.col; c <= sel.end.col; ++c) {
                                                     sheet->SetColumnWidth(c, width);
                                                 }
                                             }));
    }
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Action(Tr("Optimal height"), [sheet]() { sheet->AutoFitSelectedRows(); }));
    for (int height : { 20, 28, 40 }) {
        items.push_back(MenuItemData::Action(Tr("Row height") + " " + std::to_string(height) + " px",
                                             [sheet, height]() {
                                                 CellRange sel = sheet->GetFormattingRange();
                                                 for (int r = sel.start.row; r <= sel.end.row; ++r) {
                                                     sheet->SetRowHeight(r, height);
                                                 }
                                             }));
    }
    return items;
}

// The Sort submenu: sort the selected rows by the active cell's column, or by
// any column of the selection, ascending or descending. Only the selected rows
// move, each keeping its cells together (SortSelectionByColumn); it is offered
// for the selections that show header sort buttons, and a block holding
// formulas asks first, as those buttons do.
std::vector<MenuItemData> BuildSortItems(UltraCanvasSpreadsheet* sheet) {
    std::vector<MenuItemData> items;
    const CellRange sel = sheet->GetSelection();
    if (!sheet->IsSelectionSortable()) {
        MenuItemData hint = MenuItemData::Action("Select a block of two or more rows to sort", []() {});
        hint.enabled = false;
        items.push_back(hint);
        return items;
    }
    const int firstCol = sel.start.col;
    const int lastCol = sel.end.col;

    const int activeCol = std::clamp(sheet->GetActiveCell().col, firstCol, lastCol);
    const std::string activeName = CellAddress::ColumnToLetter(activeCol);
    auto sortBy = [sheet](int column, SortOrder order) {
        return [sheet, column, order]() { sheet->RequestSortSelectionByColumn(column, order); };
    };

    items.push_back(MenuItemData::Action("Ascending by column " + activeName + " (A to Z, 0 to 9)",
                                         sortBy(activeCol, SortOrder::Ascending)));
    items.push_back(MenuItemData::Action("Descending by column " + activeName + " (Z to A, 9 to 0)",
                                         sortBy(activeCol, SortOrder::Descending)));

    if (lastCol > firstCol) {
        std::vector<MenuItemData> ascending, descending;
        for (int col = firstCol; col <= lastCol; ++col) {
            const std::string label = "Column " + CellAddress::ColumnToLetter(col);
            ascending.push_back(MenuItemData::Action(label, sortBy(col, SortOrder::Ascending)));
            descending.push_back(MenuItemData::Action(label, sortBy(col, SortOrder::Descending)));
        }
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Submenu("Ascending by", ascending));
        items.push_back(MenuItemData::Submenu("Descending by", descending));
    }
    return items;
}

} // namespace

// ============================================================================
// NUMBER FORMAT PRESETS
// ============================================================================

std::string SpreadsheetFormatSample(const NumberFormat& format, double value) {
    // Format through a real cell so the sample cannot drift from what the grid
    // renders - it is literally the same code path.
    SpreadsheetCell cell;
    cell.SetNumberFormat(format);
    switch (format.category) {
        case NumberFormatCategory::Date:
        case NumberFormatCategory::Time:
        case NumberFormatCategory::DateTime:
            // A date format only takes effect on a date-typed cell; storing the
            // serial as a plain number would show the serial ("46269.65").
            cell.SetDateTime(DateTimeValue(value));
            break;
        case NumberFormatCategory::Text: {
            // "Text" means the entry is kept verbatim, so the sample has to be
            // a text cell - a numeric one would be run through the number
            // formatter and lose digits.
            std::ostringstream typed;
            typed << value;
            cell.SetText(typed.str());
            break;
        }
        default:
            cell.SetNumber(value);
            break;
    }
    return cell.GetDisplayValue();
}

bool SpreadsheetNumberFormatsEqual(const NumberFormat& a, const NumberFormat& b) {
    if (a.category != b.category || a.UsesFormatCode() != b.UsesFormatCode()) return false;
    if (a.UsesFormatCode()) return a.formatCode == b.formatCode;
    switch (a.category) {
        case NumberFormatCategory::General:
        case NumberFormatCategory::Text:
            return true;
        case NumberFormatCategory::Date:
        case NumberFormatCategory::Time:
        case NumberFormatCategory::DateTime:
            return a.formatCode == b.formatCode;
        case NumberFormatCategory::Currency:
        case NumberFormatCategory::Accounting:
            return a.decimalPlaces == b.decimalPlaces &&
                   a.currencySymbol == b.currencySymbol &&
                   a.currencySymbolAfter == b.currencySymbolAfter;
        default:
            return a.decimalPlaces == b.decimalPlaces &&
                   a.useThousandsSeparator == b.useThousandsSeparator;
    }
}

std::vector<SpreadsheetNumberFormatPreset> SpreadsheetNumberFormatPresets() {
    std::vector<SpreadsheetNumberFormatPreset> presets;
    auto add = [&presets](const std::string& label, const NumberFormat& format) {
        presets.push_back({ label, format, std::string() });
    };
    auto separator = [&presets]() { presets.push_back({ std::string(), NumberFormat::General(), std::string() }); };

    add("General", NumberFormat::General());
    separator();
    add("Number", NumberFormat::Number(2, false));
    add("Number, thousands separator", NumberFormat::Number(2, true));
    add("Integer", NumberFormat::Number(0, true));
    add("Percentage", NumberFormat::Percentage(2));
    add("Scientific", NumberFormat::Scientific(2));
    separator();
    add("Currency, dollar", NumberFormat::Currency("$", 2, /*symbolAfter*/false));
    add("Currency, euro", NumberFormat::Currency("€", 2, /*symbolAfter*/true));
    add("Currency, pound", NumberFormat::Currency("£", 2, false));
    add("Currency, yen", NumberFormat::Currency("¥", 0, false));
    add("Currency, franc", NumberFormat::Currency("CHF", 2, true));
    separator();
    add("Date, ISO", NumberFormat::Date("YYYY-MM-DD"));
    add("Date, day first", NumberFormat::Date("DD.MM.YYYY"));
    add("Date, month first", NumberFormat::Date("MM/DD/YYYY"));
    add("Time", NumberFormat::Time("HH:MM:SS"));
    separator();
    add("Text", NumberFormat::Text());

    for (auto& preset : presets) {
        if (preset.label.empty()) continue;
        switch (preset.format.category) {
            case NumberFormatCategory::General:
                preset.sample = SpreadsheetFormatSample(preset.format);
                break;
            case NumberFormatCategory::Date:
            case NumberFormatCategory::Time:
            case NumberFormatCategory::DateTime:
                // 2026-09-04, 15:30:00 - a value that shows every component.
                preset.sample = SpreadsheetFormatSample(
                    preset.format, DateTimeValue::FromDateTime(2026, 9, 4, 15, 30, 0).serialNumber);
                break;
            case NumberFormatCategory::Percentage:
                preset.sample = SpreadsheetFormatSample(preset.format, 0.1235);
                break;
            default:
                preset.sample = SpreadsheetFormatSample(preset.format);
                break;
        }
    }
    return presets;
}

// ============================================================================
// MENU CONSTRUCTION
// ============================================================================

std::vector<MenuItemData> BuildSpreadsheetFormatMenuItems(UltraCanvasSpreadsheet* sheet) {
    std::vector<MenuItemData> items;
    if (!sheet) return items;

    // Header naming what the choices below will apply to, so a menu opened over
    // a multi-cell selection cannot be mistaken for a single-cell one. Whole
    // columns and rows are named as such - "C1:C1048576" says nothing useful.
    items.push_back(MenuItemData::Header(Tr("Format") + " " + DescribeSelection(sheet)));
    items.push_back(MenuItemData::Submenu(Tr("Alignment"), BuildAlignmentItems(sheet)));
    items.push_back(MenuItemData::Submenu(Tr("Number"), BuildNumberItems(sheet)));
    items.push_back(MenuItemData::Submenu(Tr("Font"), BuildFontItems(sheet)));
    items.push_back(MenuItemData::Submenu(Tr("Text colour"), BuildColorItems(sheet, /*background*/false)));
    items.push_back(MenuItemData::Submenu(Tr("Background"), BuildColorItems(sheet, /*background*/true)));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Submenu(Tr("Sort"), BuildSortItems(sheet)));
    items.push_back(MenuItemData::Submenu(Tr("Column and row size"), BuildColumnItems(sheet)));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Action(Tr("Merge cells"), [sheet]() { sheet->MergeSelection(); }));
    items.push_back(MenuItemData::Action(Tr("Unmerge cells"), [sheet]() { sheet->UnmergeSelection(); }));
    return items;
}

namespace {

// Cut, copy, paste, clear: the top of the cell menu, the end of the headers'.
void AddClipboardItems(std::vector<MenuItemData>& items, UltraCanvasSpreadsheet* sheet) {
    items.push_back(MenuItemData::ActionWithShortcut(Tr("Cut"), "Ctrl+X", [sheet]() { sheet->Cut(); }));
    items.push_back(MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C", [sheet]() { sheet->Copy(); }));
    items.push_back(MenuItemData::ActionWithShortcut(Tr("Paste"), "Ctrl+V", [sheet]() { sheet->Paste(); }));
    auto pasteOnly = [sheet](const std::string& label, PasteType what) {
        MenuItemData item = MenuItemData::Action(label, [sheet, what]() {
            PasteOptions options;
            options.pasteType = what;
            sheet->PasteSpecial(options);
        });
        item.enabled = sheet->HasClipboardData();   // the grid's own copy has them apart
        return item;
    };
    items.push_back(pasteOnly(Tr("Paste values only"), PasteType::Values));
    items.push_back(pasteOnly(Tr("Paste formats only"), PasteType::Formats));
}

MenuItemData ClearContentsItem(UltraCanvasSpreadsheet* sheet) {
    return MenuItemData::ActionWithShortcut(Tr("Clear contents"), "Del", [sheet]() { sheet->ClearSelectionContents(); });
}

MenuItemData EnabledIf(MenuItemData item, bool enabled) {
    item.enabled = enabled;
    return item;
}

} // namespace

std::vector<MenuItemData> BuildSpreadsheetCellMenuItems(UltraCanvasSpreadsheet* sheet) {
    std::vector<MenuItemData> items;
    if (!sheet) return items;
    const CellRange selected = sheet->GetSelection();
    const bool rows = selected.end.row < SpreadsheetLimits::MaxRows - 1;      // not whole columns
    const bool columns = selected.end.col < SpreadsheetLimits::MaxColumns - 1;

    AddClipboardItems(items, sheet);
    items.push_back(ClearContentsItem(sheet));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Submenu(Tr("Insert"), {
        EnabledIf(MenuItemData::Action(Tr("Insert rows above"), [sheet]() { sheet->InsertSelectedRows(false); }), rows),
        EnabledIf(MenuItemData::Action(Tr("Insert rows below"), [sheet]() { sheet->InsertSelectedRows(true); }), rows),
        EnabledIf(MenuItemData::Action(Tr("Insert columns left"), [sheet]() { sheet->InsertSelectedColumns(false); }), columns),
        EnabledIf(MenuItemData::Action(Tr("Insert columns right"), [sheet]() { sheet->InsertSelectedColumns(true); }), columns),
    }));
    items.push_back(MenuItemData::Submenu(Tr("Delete"), {
        EnabledIf(MenuItemData::Action(Tr("Delete rows"), [sheet]() { sheet->DeleteSelectedRows(); }), rows),
        EnabledIf(MenuItemData::Action(Tr("Delete columns"), [sheet]() { sheet->DeleteSelectedColumns(); }), columns),
    }));
    items.push_back(MenuItemData::Separator());
    for (MenuItemData& item : BuildSpreadsheetFormatMenuItems(sheet)) items.push_back(std::move(item));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Submenu(Tr("Spelling"), sheet->BuildSpellingMenuItems()));
    return items;
}

std::vector<MenuItemData> BuildSpreadsheetHeaderMenuItems(UltraCanvasSpreadsheet* sheet, bool columns) {
    std::vector<MenuItemData> items;
    if (!sheet) return items;
    // The format entries say in their first line what they are for.
    std::vector<MenuItemData> format = BuildSpreadsheetFormatMenuItems(sheet);
    items.push_back(MenuItemData::Submenu(Tr("Format"), format));
    items.push_back(MenuItemData::Separator());
    if (columns) {
        items.push_back(MenuItemData::Action(Tr("Column width") + "...", [sheet]() { sheet->PromptColumnWidth(); }));
        items.push_back(MenuItemData::Action(Tr("Optimal width"), [sheet]() { sheet->AutoFitSelectedColumns(); }));
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Action(Tr("Insert columns left"), [sheet]() { sheet->InsertSelectedColumns(false); }));
        items.push_back(MenuItemData::Action(Tr("Insert columns right"), [sheet]() { sheet->InsertSelectedColumns(true); }));
        items.push_back(MenuItemData::Action(Tr("Delete columns"), [sheet]() { sheet->DeleteSelectedColumns(); }));
    } else {
        items.push_back(MenuItemData::Action(Tr("Row height") + "...", [sheet]() { sheet->PromptRowHeight(); }));
        items.push_back(MenuItemData::Action(Tr("Optimal height"), [sheet]() { sheet->AutoFitSelectedRows(); }));
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Action(Tr("Insert rows above"), [sheet]() { sheet->InsertSelectedRows(false); }));
        items.push_back(MenuItemData::Action(Tr("Insert rows below"), [sheet]() { sheet->InsertSelectedRows(true); }));
        items.push_back(MenuItemData::Action(Tr("Delete rows"), [sheet]() { sheet->DeleteSelectedRows(); }));
    }
    items.push_back(ClearContentsItem(sheet));
    items.push_back(MenuItemData::Separator());
    auto hide = [sheet, columns](bool hidden) {
        return [sheet, columns, hidden]() {
            if (columns) sheet->SetSelectedColumnsHidden(hidden);
            else         sheet->SetSelectedRowsHidden(hidden);
        };
    };
    items.push_back(MenuItemData::Action(Tr("Hide"), hide(true)));
    items.push_back(MenuItemData::Action(Tr("Show"), hide(false)));
    items.push_back(MenuItemData::Separator());
    AddClipboardItems(items, sheet);
    return items;
}

std::vector<MenuItemData> BuildSpreadsheetFunctionMenuItems(UltraCanvasSpreadsheet* sheet) {
    std::vector<MenuItemData> items;
    SpreadsheetFormulaEngine* engine = sheet ? sheet->GetFormulaEngine() : nullptr;
    if (!engine) return items;
    const FormulaFunctionLibrary& library = engine->GetFunctionLibrary();

    // name -> definition, sorted; and the categories they fall in, sorted.
    std::map<std::string, const FunctionDefinition*> byName;
    std::map<std::string, std::vector<const FunctionDefinition*>> byCategory;
    for (const auto& name : library.GetFunctionNames()) {
        const FunctionDefinition* def = library.GetFunction(name);
        if (!def) continue;
        byName[def->name] = def;
    }
    for (const auto& [name, def] : byName) {
        std::string category = def->category.empty() ? std::string("Other") : def->category;
        if (category == "DateTime") category = "Date and time";
        byCategory[category].push_back(def);
    }

    auto entry = [sheet, &library](const FunctionDefinition* def) {
        const std::string name = def->name;
        // The label is the call with its argument names: ROUND(number, num_digits).
        MenuItemData item = MenuItemData::Action(library.GetSignature(name),
                                                 [sheet, name]() { sheet->InsertFunction(name); });
        // The description sits in the right-hand column, where a menu shows
        // shortcuts, and in full in the tooltip.
        item.shortcut = def->description;
        item.tooltip = def->description;
        item.ellipsize = EllipsizeMode::EllipsizeEnd;
        return item;
    };

    items.push_back(MenuItemData::Header("Insert function (" + std::to_string(byName.size()) + ")"));
    for (const auto& [category, defs] : byCategory) {
        std::vector<MenuItemData> sub;
        for (const auto* def : defs) sub.push_back(entry(def));
        items.push_back(MenuItemData::Submenu(category + " (" + std::to_string(defs.size()) + ")", sub));
    }
    items.push_back(MenuItemData::Separator());
    std::vector<MenuItemData> all;
    for (const auto& [name, def] : byName) all.push_back(entry(def));
    items.push_back(MenuItemData::Submenu("All functions A to Z", all));
    return items;
}

void UltraCanvasSpreadsheet::ShowFunctionMenuAt(int windowX, int windowY) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    if (!functionMenu_) {
        functionMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_FunctionMenu", 0, 0, 260, 0);
        functionMenu_->SetMenuType(MenuType::PopupMenu);
    }
    // Rebuilt each time: an application may register functions later.
    functionMenu_->Clear();
    for (const auto& item : BuildSpreadsheetFunctionMenuItems(this)) functionMenu_->AddItem(item);

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    functionMenu_->OpenMenu(Point2Di(windowX, windowY), *window, settings);
}

std::vector<MenuItemData> BuildSpreadsheetSheetTabMenuItems(UltraCanvasSpreadsheet* sheet, int sheetIndex) {
    std::vector<MenuItemData> items;
    const int count = sheet->GetSheetCount();

    // Inserts a sheet at `at` and opens it.
    auto insertAt = [sheet](int at) {
        return [sheet, at]() {
            if (sheet->InsertSheet(at)) sheet->SetActiveSheet(at);
        };
    };
    if (sheetIndex < 0 || sheetIndex >= count) {
        items.push_back(MenuItemData::Action("Insert sheet", insertAt(count)));
        return items;
    }

    items.push_back(MenuItemData::Action("Insert sheet before", insertAt(sheetIndex)));
    items.push_back(MenuItemData::Action("Insert sheet after", insertAt(sheetIndex + 1)));
    items.push_back(MenuItemData::Action("Duplicate sheet", [sheet, sheetIndex]() {
        const std::string base = sheet->GetSheet(sheetIndex)->GetName();
        // "Sales (2)", "Sales (3)" ... the first one free and valid.
        std::string name;
        for (int n = 2; n < 1000; ++n) {
            name = base + " (" + std::to_string(n) + ")";
            if (sheet->ValidateSheetName(-1, name).empty()) break;
            name.clear();
        }
        if (sheet->CopySheet(sheetIndex, name)) sheet->SetActiveSheet(sheetIndex + 1);
    }));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Action("Rename sheet...", [sheet, sheetIndex]() {
        sheet->PromptRenameSheet(sheetIndex);
    }));
    items.push_back(MenuItemData::Separator());

    // Moving keeps the moved sheet open.
    auto moveTo = [sheet, sheetIndex](int to) {
        return [sheet, sheetIndex, to]() {
            sheet->MoveSheet(sheetIndex, to);
            sheet->SetActiveSheet(to);
        };
    };
    MenuItemData left = MenuItemData::Action("Move left", moveTo(sheetIndex - 1));
    MenuItemData right = MenuItemData::Action("Move right", moveTo(sheetIndex + 1));
    MenuItemData start = MenuItemData::Action("Move to start", moveTo(0));
    MenuItemData end = MenuItemData::Action("Move to end", moveTo(count - 1));
    left.enabled = start.enabled = sheetIndex > 0;
    right.enabled = end.enabled = sheetIndex < count - 1;
    items.push_back(left);
    items.push_back(right);
    items.push_back(start);
    items.push_back(end);
    items.push_back(MenuItemData::Separator());

    MenuItemData remove = MenuItemData::Action("Delete sheet", [sheet, sheetIndex]() {
        sheet->RequestRemoveSheet(sheetIndex);
    });
    remove.enabled = count > 1;
    items.push_back(remove);
    return items;
}

void PopulateSpreadsheetFormatMenu(UltraCanvasMenu& menu, UltraCanvasSpreadsheet* sheet) {
    menu.Clear();
    for (const auto& item : BuildSpreadsheetFormatMenuItems(sheet)) {
        menu.AddItem(item);
    }
}

std::shared_ptr<UltraCanvasMenu> CreateSpreadsheetFormatMenu(const std::string& identifier,
                                                             UltraCanvasSpreadsheet* sheet) {
    auto menu = std::make_shared<UltraCanvasMenu>(identifier, 0, 0, 260, 0);
    menu->SetMenuType(MenuType::PopupMenu);
    PopulateSpreadsheetFormatMenu(*menu, sheet);
    return menu;
}

// ============================================================================
// GRID INTEGRATION
// ============================================================================

void UltraCanvasSpreadsheet::ShowFormatMenuAt(int windowX, int windowY) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;   // not on screen yet: nothing to anchor the popup to

    if (!formatMenu_) {
        formatMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_FormatMenu", 0, 0, 260, 0);
        formatMenu_->SetMenuType(MenuType::PopupMenu);
    }
    // Rebuilt every time so the ticks match the cell that was just clicked;
    // the corrections for a misspelled word under the pointer come first.
    formatMenu_->Clear();
    const Point2Df origin = GetPositionInWindow();
    const CellAddress active = GetActiveCell();
    std::vector<MenuItemData> corrections = BuildSpellSuggestionItems(
        active.row, active.col, Point2Di(windowX - static_cast<int>(origin.x), windowY - static_cast<int>(origin.y)));
    for (const auto& item : corrections) formatMenu_->AddItem(item);
    if (!corrections.empty()) formatMenu_->AddItem(MenuItemData::Separator());
    for (const auto& item : BuildSpreadsheetCellMenuItems(this)) formatMenu_->AddItem(item);

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    formatMenu_->OpenMenu(Point2Di(windowX, windowY), *window, settings);
}

void UltraCanvasSpreadsheet::ShowHeaderMenuAt(bool columns, int windowX, int windowY) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    if (!headerMenu_) {
        headerMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_HeaderMenu", 0, 0, 240, 0);
        headerMenu_->SetMenuType(MenuType::PopupMenu);
    }
    headerMenu_->Clear();
    for (const auto& item : BuildSpreadsheetHeaderMenuItems(this, columns)) headerMenu_->AddItem(item);

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    headerMenu_->OpenMenu(Point2Di(windowX, windowY), *window, settings);
}

void UltraCanvasSpreadsheet::OpenFunctionMenu() {
    const Point2Df origin = GetPositionInWindow();
    Rect2Di anchor = FunctionMenuButtonRect();
    if (anchor.width <= 0) {
        const CellAddress active = IsEditing() ? editingCell_ : GetActiveCell();
        anchor = GetCellBounds(active.row, active.col);
    }
    ShowFunctionMenuAt(static_cast<int>(origin.x) + anchor.x, static_cast<int>(origin.y) + anchor.y + anchor.height);
}

// ============================================================================
// THE SELECTED ROWS AND COLUMNS
// ============================================================================

void UltraCanvasSpreadsheet::InsertSelectedRows(bool after) {
    const CellRange selected = GetSelection();
    if (selected.end.row >= SpreadsheetLimits::MaxRows - 1) return;   // whole columns
    if (IsEditing()) StopEditing(true);
    const int count = selected.RowCount();
    const int at = after ? selected.end.row + 1 : selected.start.row;
    InsertRowsAt(at, count);
    Select(CellRange(at, selected.start.col, at + count - 1, selected.end.col));   // the new ones
    EnsureCellVisible(at, GetActiveCell().col);
}

void UltraCanvasSpreadsheet::InsertSelectedColumns(bool after) {
    const CellRange selected = GetSelection();
    if (selected.end.col >= SpreadsheetLimits::MaxColumns - 1) return;   // whole rows
    if (IsEditing()) StopEditing(true);
    const int count = selected.ColCount();
    const int at = after ? selected.end.col + 1 : selected.start.col;
    InsertColumnsAt(at, count);
    Select(CellRange(selected.start.row, at, selected.end.row, at + count - 1));
    EnsureCellVisible(GetActiveCell().row, at);
}

void UltraCanvasSpreadsheet::DeleteSelectedRows() {
    const CellRange selected = GetSelection();
    if (selected.end.row >= SpreadsheetLimits::MaxRows - 1) return;
    if (IsEditing()) StopEditing(true);
    DeleteRowsAt(selected.start.row, selected.RowCount());
    if (selected.end.col >= SpreadsheetLimits::MaxColumns - 1) SelectRow(selected.start.row);
    else SelectCell(selected.start.row, selected.start.col);
}

void UltraCanvasSpreadsheet::DeleteSelectedColumns() {
    const CellRange selected = GetSelection();
    if (selected.end.col >= SpreadsheetLimits::MaxColumns - 1) return;
    if (IsEditing()) StopEditing(true);
    DeleteColumnsAt(selected.start.col, selected.ColCount());
    if (selected.end.row >= SpreadsheetLimits::MaxRows - 1) SelectColumn(selected.start.col);
    else SelectCell(selected.start.row, selected.start.col);
}

void UltraCanvasSpreadsheet::SetSelectedColumnsHidden(bool hidden) {
    const CellRange selected = GetSelection();
    if (selected.end.col >= SpreadsheetLimits::MaxColumns - 1) return;
    int first = selected.start.col, last = selected.end.col;
    if (!hidden) {
        // The hidden ones directly beside the selection too: a click cannot
        // select them, only their neighbours.
        while (first > 0 && IsColumnHidden(first - 1)) --first;
        while (last < SpreadsheetLimits::MaxColumns - 1 && IsColumnHidden(last + 1)) ++last;
    }
    for (int col = first; col <= last; ++col) SetColumnHidden(col, hidden);
    if (onStructureChange) onStructureChange();
}

void UltraCanvasSpreadsheet::SetSelectedRowsHidden(bool hidden) {
    const CellRange selected = GetSelection();
    if (selected.end.row >= SpreadsheetLimits::MaxRows - 1) return;
    int first = selected.start.row, last = selected.end.row;
    if (!hidden) {
        while (first > 0 && IsRowHidden(first - 1)) --first;
        while (last < SpreadsheetLimits::MaxRows - 1 && IsRowHidden(last + 1)) ++last;
    }
    SetRowsHidden(first, last, hidden);
    if (onStructureChange) onStructureChange();
}

namespace {

constexpr int kLargestSize = 2000;   // pixels, of a column or a row

// A size in pixels a person typed, or -1.
int TypedPixels(const std::string& text, int largest) {
    double value = 0.0;
    if (!TryParseFloat(text, value) || value < 1.0) return -1;
    return std::min(static_cast<int>(std::lround(value)), largest);
}

} // namespace

void UltraCanvasSpreadsheet::PromptColumnWidth() {
    const CellRange selected = GetSelection();
    if (selected.end.col >= SpreadsheetLimits::MaxColumns - 1) return;
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    UltraCanvasDialogManager::ShowInputDialog(
        Tr("Column width") + " (px):", Tr("Column width"), std::to_string(GetColumnWidth(selected.start.col)), InputType::Text,
        [weakSelf, selected](DialogResult result, const std::string& text) {
            const int width = result == DialogResult::OK ? TypedPixels(text, kLargestSize) : -1;
            auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (!self || width < 0) return;
            for (int col = selected.start.col; col <= selected.end.col; ++col) self->SetColumnWidth(col, width);
            if (self->onStructureChange) self->onStructureChange();
        },
        GetWindow());
}

void UltraCanvasSpreadsheet::PromptRowHeight() {
    const CellRange selected = GetSelection();
    if (selected.end.row >= SpreadsheetLimits::MaxRows - 1) return;
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    UltraCanvasDialogManager::ShowInputDialog(
        Tr("Row height") + " (px):", Tr("Row height"), std::to_string(GetRowHeight(selected.start.row)), InputType::Text,
        [weakSelf, selected](DialogResult result, const std::string& text) {
            const int height = result == DialogResult::OK ? TypedPixels(text, kLargestSize) : -1;
            auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (!self || height < 0) return;
            for (int row = selected.start.row; row <= selected.end.row; ++row) self->SetRowHeight(row, height);
            if (self->onStructureChange) self->onStructureChange();
        },
        GetWindow());
}

void UltraCanvasSpreadsheet::ShowSheetTabMenuAt(int sheetIndex, int windowX, int windowY) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    if (!sheetTabMenu_) {
        sheetTabMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_SheetTabMenu", 0, 0, 200, 0);
        sheetTabMenu_->SetMenuType(MenuType::PopupMenu);
    }
    // Rebuilt each time: what can move or be deleted depends on the tab.
    sheetTabMenu_->Clear();
    for (const auto& item : BuildSpreadsheetSheetTabMenuItems(this, sheetIndex)) sheetTabMenu_->AddItem(item);

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    sheetTabMenu_->OpenMenu(Point2Di(windowX, windowY), *window, settings);
}

void UltraCanvasSpreadsheet::AskValidationFailure(const ValidationFailure& failure,
                                                  std::function<void(ValidationAnswer)> answer) {
    const DataValidation& rule = failure.rule;
    const std::string title = rule.errorTitle.empty() ? Tr("Invalid entry") : rule.errorTitle;
    switch (rule.alertStyle) {
        case ValidationAlertStyle::Stop:
            UltraCanvasDialogManager::ShowMessage(failure.message, title, DialogType::Error,
                DialogButtons::RetryCancel,
                [answer](DialogResult result) {
                    answer(result == DialogResult::Retry ? ValidationAnswer::Retry : ValidationAnswer::Cancel);
                },
                GetWindow());
            break;
        case ValidationAlertStyle::Warning:
            UltraCanvasDialogManager::ShowMessage(failure.message + "\n\n" + Tr("Keep this value?"), title,
                DialogType::Warning, DialogButtons::YesNoCancel,
                [answer](DialogResult result) {
                    answer(result == DialogResult::Yes ? ValidationAnswer::Accept
                         : result == DialogResult::No  ? ValidationAnswer::Retry
                                                       : ValidationAnswer::Cancel);
                },
                GetWindow());
            break;
        case ValidationAlertStyle::Information:
            UltraCanvasDialogManager::ShowMessage(failure.message, title, DialogType::Information,
                DialogButtons::OKCancel,
                [answer](DialogResult result) {
                    answer(result == DialogResult::OK ? ValidationAnswer::Accept : ValidationAnswer::Cancel);
                },
                GetWindow());
            break;
    }
}

void UltraCanvasSpreadsheet::ShowValidationListAt(int row, int col, int windowX, int windowY) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    const auto items = GetValidationListItems(row, col);
    if (items.empty()) return;
    if (IsEditing()) StopEditing(true);
    if (!validationListMenu_) {
        validationListMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_ValidationList", 0, 0,
                                                                std::max(80, GetColumnWidth(col)), 0);
        validationListMenu_->SetMenuType(MenuType::PopupMenu);
    }
    // Rebuilt each time: the cell, its rule and its value all change. The
    // current value is the ticked one. `this` raw: the menu belongs to the grid.
    validationListMenu_->Clear();
    const std::string current = GetCellDisplayValue(row, col);
    for (const auto& item : items) {
        validationListMenu_->AddItem(MenuItemData::Radio(item, 1, item == current, [this, row, col, item]() {
            ChooseValidationListItem(row, col, item);
        }));
    }

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    validationListMenu_->OpenMenu(Point2Di(windowX, windowY), *window, settings);
}

void UltraCanvasSpreadsheet::PromptRenameSheet(int index) {
    const SpreadsheetSheet* target = GetSheet(index);
    if (!target) return;
    if (IsEditing()) StopEditing(true);

    // The dialog may outlive this element, so the callback holds it weakly,
    // and finds the sheet again by name in case the tabs moved meanwhile.
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    const std::string oldName = target->GetName();
    UltraCanvasDialogManager::ShowInputDialog(TrF("New name for sheet \"{0}\":", oldName), Tr("Rename sheet"),
        oldName, InputType::Text,
        [weakSelf, oldName](DialogResult result, const std::string& name) {
            if (result != DialogResult::OK) return;
            auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (!self) return;
            int at = -1;
            for (int i = 0; i < self->GetSheetCount(); ++i) {
                if (self->GetSheet(i)->GetName() == oldName) { at = i; break; }
            }
            if (at < 0 || name == oldName) return;
            const std::string problem = self->ValidateSheetName(at, name);
            if (problem.empty()) {
                self->RenameSheet(at, name);
                return;
            }
            // Say why, then ask again.
            std::weak_ptr<UltraCanvasUIElement> weakAgain = self->weak_from_this();
            UltraCanvasDialogManager::ShowMessage(problem, Tr("Rename sheet"), DialogType::Warning,
                DialogButtons::OK,
                [weakAgain, oldName](DialogResult) {
                    auto again = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakAgain.lock());
                    if (!again) return;
                    for (int i = 0; i < again->GetSheetCount(); ++i) {
                        if (again->GetSheet(i)->GetName() == oldName) { again->PromptRenameSheet(i); return; }
                    }
                },
                self->GetWindow());
        },
        GetWindow());
}

void UltraCanvasSpreadsheet::RequestRemoveSheet(int index) {
    const SpreadsheetSheet* target = GetSheet(index);
    if (!target || GetSheetCount() <= 1) return;
    if (IsEditing()) StopEditing(true);

    const std::string name = target->GetName();
    bool empty = true;
    target->ForEachCell([&empty](int, int, const SpreadsheetCell& cell) {
        if (!cell.IsEmpty()) empty = false;
    });
    if (empty) {
        RemoveSheet(index);
        return;
    }

    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    UltraCanvasDialogManager::ShowMessage(
        TrF("Delete sheet \"{0}\" and everything on it?", name) + "\n\n" +
            Tr("Formulas on other sheets that refer to it will show #REF!. "
               "Undo (Ctrl+Z) brings the sheet back."),
        Tr("Delete sheet"), DialogType::Warning, DialogButtons::OKCancel,
        [weakSelf, name](DialogResult result) {
            if (result != DialogResult::OK) return;
            auto self = std::static_pointer_cast<UltraCanvasSpreadsheet>(weakSelf.lock());
            if (!self || self->GetSheetCount() <= 1) return;
            for (int i = 0; i < self->GetSheetCount(); ++i) {
                if (self->GetSheet(i)->GetName() == name) { self->RemoveSheet(i); return; }
            }
        },
        GetWindow());
}

} // namespace UltraCanvas

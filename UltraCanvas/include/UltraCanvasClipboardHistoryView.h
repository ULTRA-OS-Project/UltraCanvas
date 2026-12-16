// include/UltraCanvasClipboardHistoryView.h
// A clipboard history in an UltraCanvasListView: the list model (entries,
// optionally under section headers) and the row painter (thumbnail, title,
// meta line, Copy / Edit / Delete, and Save as where the style asks for it). UltraDesktop's quick panel and the
// UltraClipboard application use the same two, in a dark compact style and a
// light regular one (Docs/Research/UltraClipboard/UltraClipboard-RowAnatomy.svg).
//
//   auto model = std::make_shared<ClipboardHistoryListModel>();
//   auto rows  = std::make_shared<ClipboardHistoryRowDelegate>(ClipboardRowStyle::Light());
//   list->SetModel(model);
//   list->SetDelegate(rows);
//   model->SetEntries(history.List(), true);
//   list->onCellClicked = [rows = rows.get()](int row, int, const Point2Di& at) {
//       switch (rows->ActionAt(row, at)) { case ClipboardRowAction::Copy: ...; }
//   };
//
// The actions are painted into the row, as UltraMail's contact list paints its
// bin, and hit-tested through onCellClicked; the keyboard reaches them too
// (Enter copies, F2 edits, Delete deletes - the window handles those keys).
// Version: 1.7.0 - the meta line without the program the entry came from; an image's
//                  reads "Dimensions 1200 × 730 pixels · 147 KB", its title "Image" alone
// Version: 1.6.0 - the age at the right end of the meta line, the text's lines and size gone from it;
//                  SetCoveredFrom: the selected row's actions stay clear of what covers the rows' right part
// Version: 1.5.0 - the Link tile's colours in the style (linkTile*, linkGlyph), dark under a dark theme;
//                  under a dark theme the selected row is the soft accent with ink, and the icons and
//                  the pin on a selected row take the selected title's colour
// Version: 1.4.0 - ClipboardRowStyle::FromTheme: the rows from the theme over Light() or Dark()
// Version: 1.3.0 - the text in the person's language (Tr); ClipboardEntryKindLabel,
//                  ClipboardEntryDisplayTitle
// Version: 1.2.0 - ClipboardRowAction::SaveAs, shown with ClipboardRowStyle::saveAction;
//                  the icons left of the text (ClipboardRowStyle::actionsLeftOfText)
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasTheme.h"
#include "UltraCanvasClipboardHistory.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasListModel.h"

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

struct ClipboardHistoryRow {
    bool header = false;
    std::string headerText;   // "PINNED", "TODAY", ...
    int headerCount = 0;
    ClipboardHistoryEntry entry;
};

class ClipboardHistoryListModel : public IListModel {
public:
    // sections: Pinned / Today / Yesterday / Earlier headers (the
    // application); compact: Pinned / Recent (the desktop's panel).
    enum class Sections { Flat, ByDay, PinnedAndRecent };
    // A section above the others: the first `count` entries under `title`
    // ("FOR ULTRAPAINT"), whatever their own section would be. The desktop's
    // quick panel puts what the window being pasted into takes there.
    struct LeadSection {
        std::string title;
        size_t count = 0;
    };
    void SetEntries(std::vector<ClipboardHistoryEntry> entries, Sections sections, const LeadSection& lead);
    void SetEntries(std::vector<ClipboardHistoryEntry> entries, Sections sections) {
        SetEntries(std::move(entries), sections, LeadSection{});
    }

    int GetRowCount() const override { return static_cast<int>(rows.size()); }
    int GetColumnCount() const override { return 1; }
    ListDataValue GetData(const ListIndex& index, ListDataRole role) const override;
    bool SetData(const ListIndex&, ListDataRole, const ListDataValue&) override { return false; }

    const ClipboardHistoryRow* GetRow(int row) const;
    const ClipboardHistoryEntry* GetEntry(int row) const;   // nullptr for a header
    int FindRow(int64_t entryId) const;                     // -1 when not listed
    // The first entry row from `row` going by `step` (+1 / -1), skipping
    // headers; -1 when there is none.
    int EntryRowFrom(int row, int step) const;
    size_t GetEntryCount() const { return entryCount; }

private:
    std::vector<ClipboardHistoryRow> rows;
    size_t entryCount = 0;
};

enum class ClipboardRowAction { NoAction, Copy, Edit, SaveAs, Delete };

struct ClipboardRowStyle {
    bool compact = false;             // 48 px rows, 32 px thumbnails, actions only on the active row
    int rowHeight = 64;
    int headerHeight = 28;
    int thumbnailSize = 48;
    int padding = 16;
    int actionSize = 32;              // hit target
    int actionGlyph = 18;
    bool saveAction = false;          // a Save as button between Edit and Delete (UltraClipboard)
    bool actionsLeftOfText = false;   // the icons between the thumbnail and the text, not at the right edge
    float titleSize = 10.5f;
    float metaSize = 9.0f;
    float headerSize = 8.0f;
    Color titleColor = Color(17, 24, 39);
    Color metaColor = Color(107, 114, 128);
    Color selectedTitleColor = Colors::White;
    Color selectedMetaColor = Color(220, 235, 250);
    Color headerColor = Color(107, 114, 128);
    Color headerBackground = Color(250, 251, 252);
    Color divider = Color(238, 240, 243);
    Color actionColor = Color(156, 163, 175);
    Color actionActiveColor = Color(55, 65, 81);
    Color actionHoverBackground = Color(204, 228, 247);
    Color deleteHoverColor = Color(220, 38, 38);
    Color deleteHoverBackground = Color(253, 226, 226);
    Color pinColor = Colors::Selection;
    Color copiedColor = Color(22, 163, 74);
    Color copiedBackground = Color(220, 252, 231);
    Color tileBackground = Color(243, 244, 246);
    Color tileBorder = Color(229, 231, 235);
    // A link's tile: its fill, its border (transparent: none) and the chain glyph
    Color linkTileBackground = Color(232, 241, 251);
    Color linkTileBorder = Color(207, 227, 247);
    Color linkGlyph = Colors::Selection;
    Color selectionBackground = Colors::Selection;
    Color hoverBackground = Colors::SelectionHover;
    Color listBackground = Colors::White;

    static ClipboardRowStyle Light();
    static ClipboardRowStyle Dark();   // the desktop's bar colours, compact
    // The theme's roles over a base's own shape (heights, sizes, flags):
    // the well for the list, ink and muted ink, the panel for the header and
    // a tile with hairlines, the actions in faint ink and ink when active
    // with the hover fill, danger for delete, the accent for the pin, the
    // hover fill; the selected row in the accent with the text on the
    // accent under a light theme, in the soft accent with ink under a dark
    // one (the dark accent is a light blue: white or dark text both read
    // poorly on it); a link's tile the soft accent with the accent glyph
    // under a dark theme, the base's light blue tile under a light one;
    // the "copied" green keeps its meaning. Without a base: Dark() or
    // Light() by the theme's flag
    static ClipboardRowStyle FromTheme(const UltraCanvasTheme& theme, const ClipboardRowStyle& base);
    static ClipboardRowStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, theme.dark ? Dark() : Light()); }
    static ClipboardRowStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

class ClipboardHistoryRowDelegate : public IItemDelegate {
public:
    explicit ClipboardHistoryRowDelegate(ClipboardRowStyle rowStyle = ClipboardRowStyle::Light());

    void RenderItem(IRenderContext* ctx, const IListModel* model, int row, int column,
                    const ListItemStyleOption& option) override;
    int GetRowHeight(const IListModel* model, int row) const override;

    // Which action a point in a row is on (posInCell from the list's cell
    // callbacks); NoAction for the rest of the row and for headers.
    // (Not "None": X11 defines that as a macro.)
    ClipboardRowAction ActionAt(int row, const Point2Di& posInCell) const;
    // From onCellHovered: the action under the pointer gets its highlight.
    // Returns true when that changed (the list wants a redraw).
    bool SetHover(int row, const Point2Di& posInCell);
    // The action under the pointer on `row`, NoAction elsewhere: for the tooltip.
    ClipboardRowAction GetHoverAction(int row) const { return row == hoverRow ? hoverAction : ClipboardRowAction::NoAction; }
    // Whether a point in a row (posInCell, as above) is on the thumbnail's
    // column - the tile's width, the row's whole height - so a pointer
    // resting there keeps its answer while the rows scroll under it. The
    // caller checks the row is an entry (GetEntry), not a header. UltraClipboard
    // opens its hover preview of an image from here.
    bool IsOverThumbnail(const Point2Di& posInCell) const;
    // The Copy glyph shows a check for a moment after a copy.
    void ShowCopied(int64_t entryId);
    bool IsShowingCopied() const;
    // "Copy  (Enter)", "Edit  (F2)", "Save as  (Ctrl+S)", "Delete  (Del)".
    static std::string ActionTooltip(ClipboardRowAction action);

    const ClipboardRowStyle& Style() const { return style; }
    // ClipboardHistoryPolicy::iconSide, applied: the list wants a redraw after.
    void SetActionsLeftOfText(bool left) { style.actionsLeftOfText = left; }
    // Something covers the rows from `x` (in the row, as posInCell) to their
    // right edge - UltraClipboard's preview: the selected row's actions, and
    // those of entry `entryId` (the one previewed), stand just left of it
    // instead of under it. 0 uncovers. Only for actions at the right edge;
    // left of the text they are clear already. Returns true when that
    // changed (the list wants a redraw).
    bool SetCoveredFrom(int x, int64_t entryId);
    // Folder of the action glyphs; defaults to <resources>/media/icons/clipboard/.
    std::string iconsDir;

private:
    ClipboardRowStyle style;
    int rowWidth = 0;          // as last painted
    int coveredFrom = 0;       // SetCoveredFrom
    int64_t coveredEntryId = 0;
    std::unordered_map<int, double> movedActionsLeft;   // row -> its actions' x, where they stand clear of the cover
    int hoverRow = -1;
    ClipboardRowAction hoverAction = ClipboardRowAction::NoAction;
    int64_t copiedId = 0;
    std::chrono::steady_clock::time_point copiedAt{};

    std::vector<ClipboardRowAction> Actions() const;   // left to right
    bool ActionsVisible(const ListItemStyleOption& option) const;
    double ActionsLeft(int width) const;
    double RowActionsLeft(int row) const;   // ActionsLeft, or where that row's actions were moved to
    void PaintThumbnail(IRenderContext* ctx, const ClipboardHistoryEntry& entry, const Rect2Dd& tile) const;
    void PaintActions(IRenderContext* ctx, const ClipboardHistoryEntry& entry, const ListItemStyleOption& option,
                      int row, double actionsLeft) const;
    // Returns the width the text takes; alignRight puts it at the rect's right end.
    double PaintText(IRenderContext* ctx, const std::string& text, const Rect2Dd& rect, float size,
                     FontWeight weight, const Color& color, bool monospace, bool alignRight = false) const;
};

// Everything below is in the person's language (Tr): the English shown in
// the examples is what an untranslated build shows.
//
// The meta line under a title: "Text · 5 min ago", "Dimensions 1200 × 730 pixels · 147 KB · 5 min ago"
// (compact leaves an image's bytes out); the program an entry came from is not
// shown. withAge false leaves the age out (the row paints it at the line's right end).
std::string DescribeClipboardEntry(const ClipboardHistoryEntry& entry, int64_t nowMs, bool compact,
                                   bool withAge = true);
// A kind's name to show: "Text", "Formatted text", "Image" ... (ClipboardEntryKindName
// is the English one search matches against).
std::string ClipboardEntryKindLabel(ClipboardEntryKind kind);
// The title to show for an entry: its stored title, but an image's "Image"
// (stored as "Image 1200 × 730": the meta line gives the dimensions) and
// copied files' "a, b and 2 more" made again in the person's language.
std::string ClipboardEntryDisplayTitle(const ClipboardHistoryEntry& entry);
// "just now", "5 min ago", "2 h ago", "today 09:41", "yesterday 16:20", "3 Oct", "3 Oct 2025".
std::string FormatClipboardAge(int64_t whenMs, int64_t nowMs);
// "512 bytes", "412 KB", "2.4 MB".
std::string FormatClipboardSize(uint64_t bytes);
// A colour literal (#RGB, #RRGGBB, #RRGGBBAA, rgb()/rgba()) as a Color; false when not one.
bool ParseClipboardColour(const std::string& text, Color& colour);

} // namespace UltraCanvas

// include/UltraCanvasTableFormatBox.h
// The table tools of a word processor in one box, for the table the caret of
// an UltraCanvasRichTextEdit is in:
//
//   - ready-made designs, each a small picture of itself: a grid, invisible
//     lines, a frame, a header row on grey ... (RichTableDesigns, or the
//     host's own: SetDesigns)
//   - the header row, on or off
//   - what the rest applies to: the selected cells, their rows, their columns
//     or the whole table
//   - the lines, a button each: all, outside, inside, none (invisible), top,
//     bottom, left, right, between the rows, between the columns. A button is
//     pressed while its lines are drawn; pressing it draws them, pressing it
//     again takes them away
//   - how a line is drawn: style, width and colour. Changing one changes the
//     lines the cells have at once, and is what the next line is drawn with
//   - the cells' background colour, or none
//
// Every change is one undo step of the editor. The box shows what the cells
// have (Sync, for the host to call when the caret, the selection or the
// document changes); a value the cells do not agree on is blank.
//
// It is a column of rows to put into a tool panel, or a popup under a button:
//
//     auto box = std::make_shared<UltraCanvasTableFormatBox>("table-box");
//     box->SetEditor(editor);
//     borderButton->onClick = [box, button = borderButton.get()]() { box->Toggle(*button); };
//     editor->onSelectionChanged = [box]() { box->Sync(); };
//
// The box holds the editor by a weak reference.
//
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasToolRows.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasCheckbox;
    class UltraCanvasRichTextEdit;
    class UltraCanvasSegmentedControl;

    class UltraCanvasTableFormatBox : public UltraCanvasContainer {
    public:
        // A width of 0 (or -1): what its place gives it, GetPopupWidth as a popup.
        explicit UltraCanvasTableFormatBox(const std::string& identifier, float width = 0.0f);

        // ===== THE TABLE =====
        // The editor whose caret's table the box shows and changes.
        void SetEditor(const std::shared_ptr<UltraCanvasRichTextEdit>& edit);
        std::shared_ptr<UltraCanvasRichTextEdit> GetEditor() const { return editor.lock(); }
        // Shows the caret's table and the cells of the scope again. Outside a
        // table, or in a read-only editor, the box is disabled.
        void Sync();

        // ===== WHAT IT APPLIES TO =====
        // The lines and the background: the selected cells (the caret's) at
        // first. The designs and the header row are always the whole table's.
        void SetScope(RichTableScope to);
        RichTableScope GetScope() const { return scope; }
        // The line the next one is drawn with: the first line the cells have,
        // else the one set last (half a point, solid, automatic at first).
        const RichBorder& GetLine() const { return line; }

        // ===== WHAT IT OFFERS =====
        // The designs (RichTableDesigns at first), by the name to show for
        // each: GetDesignName names the framework's own.
        void SetDesigns(const std::vector<RichTableDesign>& designs);
        static std::string GetDesignName(const std::string& designId);
        // The colours for the lines (automatic first) and the background (none first).
        void SetPalette(const std::vector<Color>& colors);

        // ===== WHAT ITS BUTTONS DO =====
        // For a host's own keys or menus. False when nothing changed.
        // The lines drawn as GetLine, or taken away.
        bool SetLines(const RichTableLines& lines, bool drawn);
        bool SetLineWidth(float widthPt);
        bool SetLineStyle(RichBorderStyle lineStyle);
        bool SetLineColor(const std::string& hex);          // "#RRGGBB"; empty: automatic
        bool SetBackground(const std::string& hex);         // empty: none
        bool SetHeaderRow(bool on);
        bool ApplyDesign(const RichTableDesign& design);

        // ===== AS A POPUP =====
        // Under `anchor` (above it where only there is room), kept inside the
        // window. `anchor` is the popup's owner: a press on it is no click
        // outside. A click outside and Escape close it.
        void OpenBelow(UltraCanvasUIElement& anchor);
        void Close();
        bool IsOpen() const { return IsPopupElement(); }
        void Toggle(UltraCanvasUIElement& anchor);
        void SetPopupWidth(float width) { popupWidth = width; }
        float GetPopupWidth() const { return popupWidth; }

        // ===== CALLBACKS =====
        // The box changed the table.
        std::function<void()> onChanged;
        // The popup went.
        std::function<void()> onClosed;

        // ===== OVERRIDES =====
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        PopupShadow GetPopupShadow() const override;

    protected:
        void OnPopupClosed(ClosePopupReason reason) override;

    private:
        void Build();
        void BuildDesigns();
        // A button for these lines (media/icons/table/borders-<name>.svg).
        void AddLineButton(UltraCanvasToolButtonRow& row, const std::string& name, const std::string& label,
                           const RichTableLines& lines);
        // After a change: the box in step, onChanged told, and - `done`, a
        // click rather than a value being typed - the keyboard back in the text.
        bool Changed(bool changed, bool done = true);
        void DressAsPopup(bool popup);

        std::weak_ptr<UltraCanvasRichTextEdit> editor;
        RichTableScope scope = RichTableScope::Cells;
        RichBorder line;
        RichCellBorderState state;
        bool hasTable = false;
        bool syncing = false;
        float popupWidth = 270.0f;
        std::vector<RichTableDesign> designs;

        // Children, owned by the container.
        std::shared_ptr<UltraCanvasContainer> designRow;
        std::shared_ptr<UltraCanvasCheckbox> headerRow;
        std::shared_ptr<UltraCanvasSegmentedControl> scopeChoice;
        std::shared_ptr<UltraCanvasToolButtonRow> lineButtons;   // the sets, and the lines between the cells
        std::shared_ptr<UltraCanvasToolButtonRow> sideButtons;   // the four sides
        std::shared_ptr<UltraCanvasDropdown> styleChoice;
        std::shared_ptr<UltraCanvasSpinner> widthValue;
        std::shared_ptr<UltraCanvasColorSwatchBar> lineColors;
        std::shared_ptr<UltraCanvasColorSwatchBar> backgrounds;
    };

    std::shared_ptr<UltraCanvasTableFormatBox> CreateTableFormatBox(const std::string& identifier,
                                                                    const std::shared_ptr<UltraCanvasRichTextEdit>& editor);

} // namespace UltraCanvas

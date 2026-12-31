// include/UltraCanvasTableSizePicker.h
// The size of a new table, picked on a grid of small squares: moving the
// pointer over the grid lights the rows and columns from its top-left corner
// to the square under the pointer, a label under the grid says "3 × 4 table"
// (rows × columns), and a click picks that size - the "Insert table" grid of
// a word processor.
//
// The grid starts at SetStartSize (6 rows of 8 columns) and grows by a row
// or a column whenever the pointer - or the keyboard - reaches its last one,
// up to SetMaximumSize (15 × 20) and to what the window has room for. It
// never shrinks while it is shown; Reset (and every OpenBelow) brings it back
// to its start size with nothing lit.
//
// The keyboard: the arrow keys move the lit corner (the first one lights the
// top-left square), Enter or the keypad's Enter picks the lit size, Escape
// cancels.
//
// Usually shown as a popup under a button (OpenBelow, Toggle, AttachTo):
// the popup takes the keyboard while it is up and gives it back to what had
// it when it goes, then reports the pick (onPick) or that it went without one
// (onCancel) - a click outside it, Escape, the button clicked again. It can
// also be placed in a layout like any element.
//
// Version: 1.1.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasTheme.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasButton;

    struct TableSizePickerStyle {
        Color background     = Color(250, 250, 250, 255);
        Color border         = Color(0, 0, 0, 40);           // round the whole picker
        Color cellFill       = Color(255, 255, 255, 255);
        Color cellBorder     = Color(190, 190, 196, 255);
        Color litFill        = Color(204, 228, 247, 255);    // the squares of the size
        Color litBorder      = Color(0, 120, 215, 255);
        Color text           = Color(32, 32, 36, 255);
        FontStyle font;                                      // the label's

        float cellSize       = 18.0f;   // a square's edge
        float cellGap        = 2.0f;    // between two squares
        float padding        = 6.0f;    // round the grid
        float labelHeight    = 22.0f;   // the label's line under the grid
        float borderWidth    = 1.0f;
        float cornerRadius   = ThemeRadius::Surface;   // or a number of pixels

        // The theme's roles over a base's own metrics: a raised surface with
        // the control border, the squares in the well with the control
        // border, the lit ones in the accent's tint ringed by the accent, the
        // label in ink, in the theme's body font
        static TableSizePickerStyle FromTheme(const UltraCanvasTheme& theme, const TableSizePickerStyle& base);
        static TableSizePickerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, TableSizePickerStyle()); }
        static TableSizePickerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

    class UltraCanvasTableSizePicker : public UltraCanvasUIElement {
    public:
        // ===== CONSTRUCTORS (REQUIRED PATTERN) =====
        // A size of 0 (or -1) is the picker's own: GetPreferredSize.
        UltraCanvasTableSizePicker(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasTableSizePicker(const std::string& identifier, float w, float h)
            : UltraCanvasTableSizePicker(identifier, -1, -1, w, h) {}
        explicit UltraCanvasTableSizePicker(const std::string& identifier)
            : UltraCanvasTableSizePicker(identifier, -1, -1, -1, -1) {}
        ~UltraCanvasTableSizePicker() override;

        // ===== THE GRID =====
        // The squares shown at first: `rows` × `columns` (6 × 8), at least
        // 1 × 1 and at most the maximum. Resets the grid.
        void SetStartSize(int rows, int columns);
        int GetStartRows() const { return startRows; }
        int GetStartColumns() const { return startColumns; }
        // The largest the grid grows to (15 × 20), at least the start size.
        void SetMaximumSize(int rows, int columns);
        int GetMaximumRows() const { return maximumRows; }
        int GetMaximumColumns() const { return maximumColumns; }
        // The squares shown now.
        int GetGridRows() const { return gridRows; }
        int GetGridColumns() const { return gridColumns; }
        // Back to the start size with nothing lit.
        void Reset();

        // ===== THE SIZE =====
        // Lights `rows` × `columns` from the top-left square, growing the
        // grid to hold it within the maximum; 0 × 0 lights nothing. Fires
        // onHighlightChanged when it changes, never onPick.
        void SetHighlight(int rows, int columns);
        int GetHighlightRows() const { return litRows; }
        int GetHighlightColumns() const { return litColumns; }
        bool HasHighlight() const { return litRows > 0 && litColumns > 0; }
        // What the label says: "3 × 4 table", or "Insert table" while
        // nothing is lit.
        std::string GetSizeText() const;
        // Picks the lit size as a click does: closes the popup and fires
        // onPick. False, doing nothing, while nothing is lit.
        bool Pick();

        // ===== AS A POPUP =====
        // Shows the picker, reset, under `anchor` (above it where the window
        // has no room below), its left edge at the anchor's and kept inside
        // the window; it takes the keyboard. `anchor` is the popup's owner:
        // a press on it is no click outside. Does nothing when `anchor` is in
        // no window.
        void OpenBelow(UltraCanvasUIElement& anchor);
        // Closes it, as a cancel (onCancel), when it is open.
        void Close();
        bool IsOpen() const { return IsPopupElement(); }
        // Closes it when it is open, else opens it below `anchor`: a button's
        // click.
        void Toggle(UltraCanvasUIElement& anchor);
        // Makes a click on `button` Toggle the picker under it (its onClick).
        // The button keeps the picker alive; the picker holds the button by
        // a weak reference only.
        void AttachTo(UltraCanvasButton& button);

        // The picker's size for the grid it shows now: the squares, the
        // padding round them and the label's line.
        Size2Df GetPreferredSize() const;

        // ===== APPEARANCE =====
        void SetStyle(const TableSizePickerStyle& s);
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        const TableSizePickerStyle& GetStyle() const { return style; }

        // ===== CALLBACKS =====
        // A size was picked (a click, Enter, Pick); after the popup closed.
        std::function<void(int rows, int columns)> onPick;
        // The popup went without a pick: Escape, a click outside, Close.
        std::function<void()> onCancel;
        // The lit size changed (0, 0: none).
        std::function<void(int rows, int columns)> onHighlightChanged;

        // ===== ACCESSIBILITY =====
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Group; }
        std::string GetAccessibleName() const override;
        std::string GetAccessibleValueText() const override;
        std::string GetAccessibleActionName() const override { return "press"; }
        bool DoAccessibleAction() override { return Pick(); }

        // ===== OVERRIDES =====
        bool AcceptsFocus() const override { return true; }
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        PopupShadow GetPopupShadow() const override;

    protected:
        void OnPopupClosed(ClosePopupReason reason) override;

    private:
        TableSizePickerStyle style;
        int startRows = 6, startColumns = 8;
        int maximumRows = 15, maximumColumns = 20;
        int gridRows = 6, gridColumns = 8;
        int litRows = 0, litColumns = 0;
        bool sizedByHost = false;      // given a size: the grid does not resize the element
        bool pressedInside = false;    // a press on the grid, whose release picks
        bool picking = false;          // the popup closes for a pick: no onCancel
        Rect2Df anchorRect;            // the anchor in window coordinates, while open
        bool placedAbove = false;      // the popup is above its anchor
        std::weak_ptr<UltraCanvasUIElement> focusBefore;   // the keyboard's owner before it opened

        float Step() const { return style.cellSize + style.cellGap; }
        Rect2Df CellRect(int row, int column) const;          // element-local, 0-based
        // The 1-based size a pointer at `local` lights; false when it is on
        // no square's row or column (the label, outside the picker).
        bool SizeAt(const Point2Df& local, int& rows, int& columns) const;
        // Grows the grid to hold `rows` × `columns` and one more of each on
        // its last row or column, within the maximum and the window.
        void GrowFor(int rows, int columns);
        // The most rows and columns the window has room for, at least the start size.
        int RoomForRows() const;
        int RoomForColumns() const;
        void ApplyGridSize();      // the element's size and place after the grid changed
        void PlacePopup();
        bool HandleKeyDown(const UCEvent& event);
    };

    inline std::shared_ptr<UltraCanvasTableSizePicker> CreateTableSizePicker(const std::string& identifier) {
        return std::make_shared<UltraCanvasTableSizePicker>(identifier);
    }

    inline std::shared_ptr<UltraCanvasTableSizePicker> CreateTableSizePicker(
            const std::string& identifier, float x, float y, float w, float h) {
        return std::make_shared<UltraCanvasTableSizePicker>(identifier, x, y, w, h);
    }

} // namespace UltraCanvas

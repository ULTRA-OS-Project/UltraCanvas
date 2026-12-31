// include/UltraCanvasDropdown.h
// Interactive dropdown/combobox component with icon support and multi-selection
// Version: 1.12.0 - 2026-12-31 - the button's corners are drawn, the theme's (ThemeRadius); one focus line
//                  instead of a second, square frame; the open list is a panel like a menu's, its rows
//                  the theme's height (DropdownStyle::RowHeight)
// Version: 1.11.1 - 2026-12-30 - Super+Space, Ctrl+Space and Alt+Space open nothing and tick nothing
// Version: 1.11.0 - 2026-12-23 - SetAccessibleValueText: assistive technology and scripts choose an item
// Version: 1.10.0 - 2026-12-22 - a text the button has no room for ends in "…" instead of being cut
//                  through a letter: a button given less than its items need (a narrow toolbar)
// Version: 1.9.0 - 2026-12-15 - an item's picture from memory (DropdownItem::picture) in a box as
//                  wide as it needs (DropdownStyle::iconWidth), and a list of pictures alone
//                  (DropdownStyle::listShowsText): a line style, an arrowhead, a colour ramp
//                  shown as itself rather than named
// Version: 1.8.0 - 2026-12-14 - ForgetDestroyedWindow reaches its popup list, which SetWindow reaches too
// Version: 1.7.0 - 2026-12-05 - SetFontSize: a size set by hand, kept when the theme changes
// Version: 1.6.0 - 2026-11-14 - an item's icon drawn as a mask in the item's text colour
//                  (DropdownItem::iconAsMask, SetIconsAsMask for all): a black line icon shows in
//                  the theme's ink on a dark dropdown
// Version: 1.5.0 - 2026-11-11 - SetFitWidthToItems: the button as wide as its widest item
//                  (a translated item shows whole), its declared width the least
// Version: 1.4.0 - 2026-11-10 - FromTheme sets the body font; the SetStyle rule and the constructor tail
// Version: 1.3.0 - 2026-11-03 - DropdownItem::fontFamily: a row's text drawn in its own font
//                  (a font list showing each font in itself), prepared in idle slices
//                  once the dropdown is on screen, the rows the list opens on first
// Version: 1.2.0 - 2026-10-27 - SetPlaceholderText: what the button reads while no item is
//                  selected (a zoom box showing a zoom that is none of its items)
// Version: 1.1.0 - 2026-10-21 - the button's text and the rows' are shaped once and kept
//                  (UltraCanvasTextLayoutCache)
// Version: 1.0.4 - 2026-10-15 - type-ahead in the dropdown and its open list; takes the keyboard
//                  focus (SetAcceptsFocus); Return in the list chooses the highlighted item
//                  (onItemActivated); DropdownItem::tooltip; DropdownStyle::buttonShowsText,
//                  the icon alone on the button
// Version: 1.0.3 - 2026-10-14 - DropdownStyle::FromTheme, ApplyTheme: the dropdown follows the theme
// Version: 1.0.2 - 2026-10-08 - describes itself to screen readers (the ComboBox role, its value)
// Version: 1.0.1 - 2026-10-06 - the context-menu cursor over the button, on Windows too
// Version: 1.0.0 - the dropdown: items with icons and values, single or multiple selection,
//                  the list in a popup (the numbers from 1.0.1 on were given afterwards,
//                  from the framework changelog)
// Uses ListView popup for rendering dropdown items
// Last Modified: 2026-12-30
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasListSelection.h"
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <algorithm>
#include <chrono>
#include <set>

namespace UltraCanvas {

// ===== DROPDOWN-SPECIFIC DATA ROLES =====
    constexpr auto DropdownValueRole     = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 0);
    constexpr auto DropdownEnabledRole   = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 1);
    constexpr auto DropdownSeparatorRole = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 2);
    constexpr auto DropdownSelectedRole  = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 3);
    constexpr auto DropdownFontRole      = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 4);
    constexpr auto DropdownIconMaskRole  = static_cast<ListDataRole>(static_cast<int>(ListDataRole::UserRole) + 5);

// ===== DROPDOWN ITEM DATA =====
    struct DropdownItem {
        std::string text;
        std::string value;
        std::string iconPath;
        // A picture made in memory - UCImage::FromRgba of a rendered sample,
        // say - drawn where the icon is, in the same box (DropdownStyle's
        // iconWidth x iconSize) and under the same mask rule. Where it is
        // set the file in iconPath is not read. For a choice that is better
        // seen than named: a line with its arrowhead, a dash pattern, a
        // colour ramp.
        std::shared_ptr<UCImage> picture;
        bool HasIcon() const { return picture != nullptr || !iconPath.empty(); }
        // Shown when the pointer rests on the item in the open list (the
        // list's ToolTipRole); empty shows none.
        std::string tooltip;
        // The row's text is drawn in this font family in the open list - a
        // font list showing each font in itself; empty, in the list's font.
        // The closed button keeps the list's font. Loading a font takes a
        // few milliseconds the first time, so the dropdown prepares these
        // rows in small idle slices once it is on screen - the rows its list
        // opens on first, then the rest - and a row not prepared yet when it
        // scrolls into view is prepared as it is drawn.
        std::string fontFamily;
        // The icon drawn as a mask - its shape in the item's text colour (the
        // ink, faint when disabled) - instead of in its own colours: for a
        // monochrome line icon, which is black in its file and would vanish
        // on a dark dropdown. UltraCanvasDropdown::SetIconsAsMask sets it for
        // every item.
        bool iconAsMask = false;
        bool enabled = true;
        bool separator = false;
        bool selected = false;  // for multi-selection support
        void* userData = nullptr;

        DropdownItem() = default;
        DropdownItem(const std::string& itemText) : text(itemText), value(itemText) {}
        DropdownItem(const std::string& itemText, const std::string& itemValue)
                : text(itemText), value(itemValue) {}
        DropdownItem(const std::string& itemText, const std::string& itemValue, const std::string& icon)
                : text(itemText), value(itemValue), iconPath(icon) {}
    };

// ===== DROPDOWN STYLING =====
    struct DropdownStyle {
        // Button appearance
        Color normalColor = Colors::White;
        Color hoverColor = Color(240, 245, 255, 255);
        Color pressedColor = Color(225, 235, 255, 255);
        Color disabledColor = Color(245, 245, 245, 255);
        Color borderColor = Color(180, 180, 180, 255);
        Color focusBorderColor = Color(100, 150, 255, 255);

        // Text colors
        Color normalTextColor = Colors::Black;
        Color disabledTextColor = Color(128, 128, 128, 255);

        // List appearance
        Color listBackgroundColor = Colors::White;
        Color listBorderColor = Color(180, 180, 180, 255);
        Color itemHoverColor = Color(240, 245, 255, 255);
        Color itemSelectedColor = Color(225, 235, 255, 255);

        // Multi-selection colors
        Color checkboxBorderColor = Color(180, 180, 180, 255);
        Color checkboxCheckedColor = Color(100, 150, 255, 255);
        Color checkmarkColor = Colors::White;

        // The theme's roles: the raised surface for the field (a button at
        // rest) and the list, hover and pressed fills, ink, control borders, the accent
        // behind a selected or checked item, the focus ring
        // over a base's own shape (sizes, fonts, flags), or a default one
        static DropdownStyle FromTheme(const UltraCanvasTheme& theme, const DropdownStyle& base);
        static DropdownStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, DropdownStyle()); }
        static DropdownStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // Dimensions
        float borderWidth = 1.0f;
        float cornerRadius = ThemeRadius::Control;   // of the button; the open list has a menu's
        float paddingLeft = 8.0f;
        float paddingRight = 20.0f;
        // A row of the open list. 0: UltraCanvasTheme::RowHeight, one height
        // for every list and menu, growing with the text; RowHeight() is
        // the height either way.
        float itemHeight = 0.0f;
        float RowHeight() const {
            return itemHeight > 0.0f ? itemHeight : static_cast<float>(UltraCanvasTheme::Current().RowHeight());
        }
        float maxItemWidth = 400;
        int maxVisibleItems = 8;
        float arrowSize = 8.0f;

        // Icon dimensions
        float iconSize = 16.0f;
        float iconPadding = 4.0f;
        // The icon box's width; 0 for a square of iconSize. A sample of a
        // line wants a box several times as wide as it is high.
        float iconWidth = 0.0f;
        float IconBoxWidth() const { return iconWidth > 0.0f ? iconWidth : iconSize; }
        // Every item's icon drawn as a mask in the item's text colour (see
        // DropdownItem::iconAsMask, which does it for one item)
        bool iconsAsMask = false;

        // The button shows the selected item's icon and text. Off, it shows
        // the icon alone, centred beside the arrow - a compact picker whose
        // list still names every item (and whose accessible value is still
        // the selected item's text).
        bool buttonShowsText = true;
        // The open list shows each item's text beside its icon. Off, a row
        // is its icon (or picture) alone: with buttonShowsText off as well,
        // a picker of pictures. The texts still name the items - to a screen
        // reader, to type-ahead - and an item's tooltip can say it to the
        // pointer.
        bool listShowsText = true;

        // Checkbox dimensions (for multi-select)
        float checkboxSize = 14.0f;
        float checkboxPadding = 6.0f;

        // Font
        std::string fontFamily;
        float fontSize = 11.0f;

        // Scrollbar style
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::DropDown());
    };

// ===== DROPDOWN LIST MODEL (adapter over vector<DropdownItem>) =====
    class DropdownListModel : public IListModel {
    public:
        void SetItems(const std::vector<DropdownItem>* itemsPtr) { items = itemsPtr; }
        void DataChanged() { NotifyDataChanged(); }
        // The item of a row, or null: what the roles cannot carry (its picture).
        const DropdownItem* ItemAt(int row) const {
            return items && row >= 0 && row < static_cast<int>(items->size()) ? &(*items)[static_cast<size_t>(row)] : nullptr;
        }

        int GetRowCount() const override;
        int GetColumnCount() const override { return 1; }
        ListDataValue GetData(const ListIndex& index, ListDataRole role) const override;
        bool SetData(const ListIndex& index, ListDataRole role, const ListDataValue& value) override { (void)index; (void)role; (void)value; return false; }

    private:
        const std::vector<DropdownItem>* items = nullptr;
    };

// ===== DROPDOWN ITEM DELEGATE =====
    class DropdownItemDelegate : public IItemDelegate {
    public:
        void SetStyle(const DropdownStyle* s) { style = s; }
        void SetMultiSelectEnabled(bool enabled) { multiSelectEnabled = enabled; }

        void RenderItem(IRenderContext* ctx, const IListModel* model,
                       int row, int column,
                       const ListItemStyleOption& option) override;

        int GetRowHeight(const IListModel* model, int row) const override;

        // Shapes a row's text now, as RenderItem would, and keeps it - so the
        // row draws at once later. False when there is nothing to shape.
        bool PrepareRow(IRenderContext* ctx, const IListModel* model, int row);

    private:
        // The layout key RenderItem draws a row's text with.
        bool RowKey(const IListModel* model, int row, TextLayoutKey& key) const;
        void RenderCheckbox(IRenderContext* ctx, bool checked, const Rect2Di& rect) const;
        void RenderIcon(IRenderContext* ctx, const std::string& iconPath, const Rect2Di& rect,
                        bool asMask, const Color& maskColor, const std::shared_ptr<UCImage>& picture = nullptr) const;

        const DropdownStyle* style = nullptr;
        bool multiSelectEnabled = false;
        // One kept layout per row (UltraCanvasTextLayoutCache): the list is
        // repainted on every hover, the rows' texts seldom change.
        std::vector<UltraCanvasTextLayoutCache> rowLayouts;
    };

// ===== DROPDOWN COMPONENT =====
    class UltraCanvasDropdown : public UltraCanvasUIElement {
    public:
        // ===== ACCESSIBILITY =====
        // A combo box whose value is the shown selection. Name it with
        // SetAccessibleName() - usually after the label beside it.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::ComboBox; }
        std::string GetAccessibleValueText() const override { return GetDisplayText(); }
        // Chooses the item of this text, as a click on it would; false when
        // there is none that can be chosen.
        bool SetAccessibleValueText(const std::string& text) override;

        // ===== CALLBACKS =====
        std::function<void(int, const DropdownItem&)> onSelectionChanged;
        std::function<void(int, const DropdownItem&)> onItemHovered;
        std::function<void()> onDropdownOpened;
        std::function<void()> onDropdownClosed;
        std::function<bool(const UCEvent&)> onKeyDown;

        // Multi-selection callbacks
        std::function<void(const std::vector<int>&)> onMultiSelectionChanged;
        std::function<void(const std::vector<DropdownItem>&)> onSelectedItemsChanged;

    private:
        std::vector<DropdownItem> items;
        // The closed button's text, shaped once and kept (UltraCanvasTextLayoutCache).
        UltraCanvasTextLayoutCache displayLayout_;
        int selectedIndex = -1;
        bool dropdownOpen = false;
        bool buttonPressed = false;

        // Type-ahead in the open list: what has been typed, and when the last
        // letter came (a pause starts a new prefix).
        std::string typeAheadPrefix;
        std::chrono::steady_clock::time_point typeAheadTime;
        bool HandleTypeAhead(const UCEvent& event);

        // Multi-selection support
        bool multiSelectEnabled = false;
        std::set<int> selectedIndices;
        std::string placeholderText;   // shown while nothing is selected

        // Takes the keyboard focus (Tab, a click), as a button does.
        bool canAcceptFocus = true;

        // SetFitWidthToItems: on, and the declared width it keeps as the least.
        bool fitWidthToItems = false;
        float fitFloorWidth = 0.f;
        // The width the widest item needs, border-box; 0 without a render
        // context to measure with.
        float WidthForItems();
        // The items, the placeholder or the font changed: a width that
        // follows them is measured again.
        void ItemsChangedWidth();

        DropdownStyle style;

        // Font previews (DropdownItem::fontFamily) prepared ahead of the
        // list opening: the rows still to prepare, in order, and the idle
        // timer working through them a slice at a time.
        std::vector<int> previewQueue;
        size_t previewNext = 0;
        unsigned int previewTimer = 0;
        bool previewsDirty = false;      // the items changed: queue them again
        void QueuePreviews();
        void PrepareNextPreviews();
        void StopPreviewTimer();

        // ListView popup components
        std::shared_ptr<UltraCanvasListView> popupListView;
        std::shared_ptr<DropdownListModel> dropdownModel;
        std::shared_ptr<DropdownItemDelegate> dropdownDelegate;

    public:
        UltraCanvasDropdown(const std::string& identifier, float x, float y, float w, float h);

        UltraCanvasDropdown(const std::string& identifier, float w, float h)
            : UltraCanvasDropdown(identifier, -1, -1, w, h) {}

        explicit UltraCanvasDropdown(const std::string& identifier)
            : UltraCanvasDropdown(identifier, -1, -1, -1, -1) {}

        ~UltraCanvasDropdown() override;

        // ===== ITEM MANAGEMENT =====
        void AddItem(const std::string& text);
        void AddItem(const std::string& text, const std::string& value);
        void AddItem(const std::string& text, const std::string& value, const std::string& iconPath);
        void AddItem(const DropdownItem& item);

        void AddSeparator();

        void ClearItems();
        void RemoveItem(int index);

        // ===== SELECTION MANAGEMENT =====
        void SetSelectedIndex(int index, bool runNotifications = true);

        int GetSelectedIndex() const {
            return selectedIndex;
        }

        const DropdownItem* GetSelectedItem() const;

        // What the button reads while no item is selected (single selection):
        // a value the list does not hold, such as a zoom box's "137%" between
        // its preset steps. Empty by default - the button is blank.
        void SetPlaceholderText(const std::string& text);
        const std::string& GetPlaceholderText() const { return placeholderText; }

        // Multi-selection management
        void SetMultiSelectEnabled(bool enabled);
        bool IsMultiSelectEnabled() const { return multiSelectEnabled; }

        void SetItemSelected(int index, bool selected);
        bool IsItemSelected(int index) const;

        void SelectAll();
        void DeselectAll();

        std::vector<int> GetSelectedIndices() const;
        std::vector<DropdownItem> GetSelectedItems() const;
        int GetSelectedCount() const { return static_cast<int>(selectedIndices.size()); }

        // ===== KEYBOARD FOCUS =====
        // A dropdown takes the focus like a button: Tab reaches it and a click
        // gives it the focus. Focused, Down or Space opens it, and while it is
        // open the keys move through the list and Return chooses. Off, it is
        // left out of the Tab order and only the mouse opens it.
        bool AcceptsFocus() const override { return canAcceptFocus; }
        void SetAcceptsFocus(bool accept) { canAcceptFocus = accept; }

        // ===== DROPDOWN STATE =====
        void OpenDropdown();
        void CloseDropdown();
        bool IsDropdownOpen() const { return dropdownOpen; }

        // ===== STYLING =====
        void SetStyle(const DropdownStyle& newStyle);
        const DropdownStyle& GetStyle() const { return style; }
        // The text's size (the button's and the open list's), kept when the
        // theme changes while the colours still follow it - as a label's.
        void SetFontSize(float size);

        // ===== WIDTH FROM THE ITEMS =====
        // On, the button is as wide as its widest item needs - icon, text and
        // arrow - so whichever item is chosen reads whole: a translation
        // longer than the English ("Automatisch abspielen") widens it rather
        // than being cut off. The width given to the constructor (or a fixed
        // size.width) stays the least it is, so a layout made for the
        // English text does not move where that text fits. It follows the
        // items, the placeholder and the style's font as they change. Off by
        // default: the width is the one set. Turning it off goes back to the
        // declared width.
        // In a flex row that can run out of room it may still give way: with
        // SetFlexShrink above 0 and a boxConstraints minWidth it narrows to
        // that, its text ending in "…"; the open list shows every item whole.
        void SetFitWidthToItems(bool fit);
        bool GetFitWidthToItems() const { return fitWidthToItems; }

        // Every item's icon - in the open list and on the button - drawn as
        // a mask in the item's text colour, so black line icons follow the
        // theme's ink (DropdownStyle::iconsAsMask; a single item can ask
        // with DropdownItem::iconAsMask). Not a SetStyle: the dropdown keeps
        // following the theme.
        void SetIconsAsMask(bool asMask);
        bool GetIconsAsMask() const { return style.iconsAsMask; }

        // ===== ENGINE-DRIVEN LAYOUT =====
        // With SetFitWidthToItems on, the width the items need (at least the
        // declared one); off, no own content (the declared size).
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;

        // ===== ACCESSORS =====
        const std::vector<DropdownItem>& GetItems() const {
            return items;
        }

        int GetItemCount() const { return (int)items.size(); }
        const DropdownItem* GetItem(int index) const;

        void SetWindow(UltraCanvasWindowBase* win) override;
        void ForgetDestroyedWindow() override;
        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        void ApplyTheme(const UltraCanvasTheme& theme) override;

    private:
        bool fontSizeByHand = false;     // SetFontSize: ApplyTheme keeps the size
        void CreatePopupListView();
        void WireListViewCallbacks();
        // Choose a row of the list - a click, or Return on the highlight:
        // select it and close (single), or toggle it (multi-selection).
        void ChooseRow(int row);
        void ApplyStyleToListView();
        void CalculateAndSetPopupSize();
        Point2Df CalculatePopupPosition();

        void RenderButton(IRenderContext* ctx);
        void RenderDropdownArrow(const Rect2Di& buttonRect, const Color& color, IRenderContext* ctx);

        std::string GetDisplayText() const;

        // ===== EVENT HANDLERS =====
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        void HandleMouseLeave(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);
        void HandleFocusLost();
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasDropdown> CreateDropdown(
            const std::string& identifier, float x, float y, float w, float h = 24) {
        return std::make_shared<UltraCanvasDropdown>(identifier, x, y, w, h);
    }
} // namespace UltraCanvas

// include/UltraCanvasAutoComplete.h
// AutoComplete text input with popup suggestion list (inherits TextInput, uses ListView popup)
// Version: 4.6.0 - AutoCompleteStyle::RowHeight: the theme's row height unless itemHeight states one;
//                  the suggestions in a panel like a menu's
// Version: 4.5.0 - completing part of the text: onApplyItem puts a picked suggestion into the text
//                  itself, SetTabCompletes (Tab picks, Enter only a highlighted row),
//                  AutoCompleteStyle::minPopupWidth for a list wider than a narrow field
// Version: 4.4.0 - ForgetDestroyedWindow reaches its suggestion list, which SetWindow reaches too
// Version: 4.3.0 - AutoCompleteStyle::FromTheme, ApplyTheme: the list follows the theme with the field; a
//                  SetAutocompleteStyle by hand stops the following
// Version: 4.2.0 - onItemContextMenu: a right press on a suggestion, for a menu that acts on it
// Version: 4.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasTextInput.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <algorithm>

namespace UltraCanvas {

// ===== AUTOCOMPLETE ITEM DATA =====
    struct AutoCompleteItem {
        std::string text;       // Display text (what the user sees)
        std::string value;      // Programmatic key
        void* userData = nullptr;

        AutoCompleteItem() = default;
        AutoCompleteItem(const std::string& itemText)
            : text(itemText), value(itemText) {}
        AutoCompleteItem(const std::string& itemText, const std::string& itemValue)
            : text(itemText), value(itemValue) {}
    };

// ===== AUTOCOMPLETE STYLING =====
    struct AutoCompleteStyle {
        // List/popup appearance
        Color listBackgroundColor = Colors::White;
        Color listBorderColor = Color(180, 180, 180, 255);
        Color itemHoverColor = Color(240, 245, 255, 255);
        Color itemTextColor = Colors::Black;

        // Dimensions
        float borderWidth = 1.0f;
        // A row of the open list. 0: UltraCanvasTheme::RowHeight, one height
        // for every list and menu, growing with the text; RowHeight() is
        // the height either way.
        float itemHeight = 0.0f;
        float RowHeight() const {
            return itemHeight > 0.0f ? itemHeight : static_cast<float>(UltraCanvasTheme::Current().RowHeight());
        }
        int maxVisibleItems = 8;
        int maxPopupWidth = 400;
        int minPopupWidth = 100;        // however narrow the field is

        // Font (for popup items; TextInput has its own font style)
        std::string fontFamily;
        float fontSize = 11.0f;

        // Scrollbar
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::DropDown());

        // The theme's roles over a base's own metrics: the raised surface
        // for the list with a hairline, the hover fill, ink, the interface
        // font at the body size, the scrollbar from ScrollbarStyle::FromTheme
        static AutoCompleteStyle FromTheme(const UltraCanvasTheme& theme, const AutoCompleteStyle& base);
        static AutoCompleteStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, AutoCompleteStyle()); }
        static AutoCompleteStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== AUTOCOMPLETE COMPONENT =====
    class UltraCanvasAutoComplete : public UltraCanvasTextInput {
    public:
        // ===== CALLBACKS =====
        std::function<void(int, const AutoCompleteItem&)> onItemSelected;
        // Set where a suggestion completes a part of the text (the word at the
        // caret, a function's name in a formula): it changes the text itself
        // and returns true, and the field leaves the text alone. Unset, or
        // false, a picked suggestion replaces the whole text.
        std::function<bool(int, const AutoCompleteItem&)> onApplyItem;
        std::function<void()> onAutocompletePopupOpened;
        std::function<void()> onAutocompletePopupClosed;

        // Dynamic suggestion provider callback
        // Called with current text; should return filtered suggestions
        std::function<std::vector<AutoCompleteItem>(const std::string&)> onRequestSuggestions;

        // A right press on a suggestion in the popup: the row's index and item,
        // and the event (open an UltraCanvasMenu of type PopupMenu at
        // event.pointerWindow). Unset, a right press picks the row like a left
        // one. The popup closes as the press takes the focus; a handler that
        // changes what would be suggested calls RefreshSuggestions afterwards.
        std::function<void(int, const AutoCompleteItem&, const UCEvent&)> onItemContextMenu;

    private:
        std::shared_ptr<UltraCanvasListView> popupListView;
        std::shared_ptr<UltraCanvasSimpleListModel> listModel;

        std::vector<AutoCompleteItem> allItems;         // Full static list
        std::vector<AutoCompleteItem> filteredItems;    // Currently displayed (post-filter)

        AutoCompleteStyle acStyle;
        bool popupOpen = false;
        // The popup list has been handed to the window and sits at a known place, so a
        // later size change may need to re-anchor it (see CalculateAndSetPopupSize).
        bool popupPlaced = false;
        int selectedIndex = -1;

        int minCharsToTrigger = 1;
        bool closeOnSelect = true;
        bool autoSelectFirst = false;
        // Browser omnibox behavior: the popup opens with no highlighted row (the inline completion in
        // the text field is the default), and moving the highlight with Up/Down copies the row's text
        // into the input so the field always reflects what will be navigated to.
        bool omniboxMode = false;
        bool tabCompletes = false;

    public:
        // ===== CONSTRUCTORS =====
        UltraCanvasAutoComplete(const std::string& identifier,
                                float x, float y, float w, float h);

        UltraCanvasAutoComplete(const std::string& identifier, float w, float h)
            : UltraCanvasAutoComplete(identifier, -1, -1, w, h) {}

        explicit UltraCanvasAutoComplete(const std::string& identifier)
            : UltraCanvasAutoComplete(identifier, -1, -1, -1, -1) {}

        // ===== ITEM MANAGEMENT (STATIC MODE) =====
        void AddItem(const std::string& text);
        void AddItem(const std::string& text, const std::string& value);
        void AddItem(const AutoCompleteItem& item);
        void SetItems(const std::vector<AutoCompleteItem>& items);
        void ClearItems();
        const std::vector<AutoCompleteItem>& GetAllItems() const { return allItems; }

        // ===== SELECTED ITEM =====
        const AutoCompleteItem* GetSelectedItem() const;
        int GetSelectedIndex() const { return selectedIndex; }

        // ===== POPUP STATE =====
        void OpenAutocompletePopup();
        void CloseAutocompletePopup();
        bool IsPopupOpen() const { return popupOpen; }

        // Re-pull suggestions from onRequestSuggestions for the current text and open/close the
        // popup accordingly. Needed when suggestions are provided asynchronously (a network-backed
        // provider whose data arrives after TextChanged has already run).
        void RefreshSuggestions();

        // ===== STYLING =====
        void SetAutocompleteStyle(const AutoCompleteStyle& newStyle);
        // The field from the text input's reader, the list from this one's
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        const AutoCompleteStyle& GetAutoCompleteStyle() const { return acStyle; }

        // ===== BEHAVIOR =====
        int GetMinCharsToTrigger() const { return minCharsToTrigger; }
        void SetMinCharsToTrigger(int value) { minCharsToTrigger = value; }

        bool GetCloseOnSelect() const { return closeOnSelect; }
        void SetCloseOnSelect(bool value) { closeOnSelect = value; }

        bool GetAutoSelectFirst() const { return autoSelectFirst; }
        void SetAutoSelectFirst(bool value) { autoSelectFirst = value; }

        bool GetOmniboxMode() const { return omniboxMode; }
        void SetOmniboxMode(bool value) { omniboxMode = value; }

        // Tab picks the highlighted suggestion, or the first one, while the
        // list is open; Enter picks only a row the arrow keys highlighted and
        // otherwise closes the list and ends the entry as without one; no
        // suggestions close the list. For text that is complete without them.
        bool GetTabCompletes() const { return tabCompletes; }
        void SetTabCompletes(bool value) { tabCompletes = value; }

        // ===== WINDOW =====
        void SetWindow(UltraCanvasWindowBase* win) override;
        void ForgetDestroyedWindow() override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;

    protected:
        void TextChanged() override;

    private:
        void CreatePopupListView();
        void WireListViewCallbacks();
        void ApplyStyleToListView();
        void PopulateListFromFiltered();
        void CalculateAndSetPopupSize();
        int PopupWidth() const;   // the field's, within the style's limits
        // Room left in the window for the popup, measured below the input and above it
        // (the larger of the two wins). 0 when the element has no window yet.
        int AvailablePopupHeight() const;
        // Where the popup list goes: below the input when it fits, above when it does
        // not, kept inside the window horizontally.
        Point2Di CalculatePopupPosition() const;

        void FilterSuggestions(const std::string& query);
        bool MatchesFilter(const std::string& itemText, const std::string& query) const;

        void SelectItem(int filteredIndex);
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasAutoComplete> CreateAutoComplete(
            const std::string& identifier, float x, float y, float w, float h = 28) {
        return std::make_shared<UltraCanvasAutoComplete>(identifier, x, y, w, h);
    }

} // namespace UltraCanvas

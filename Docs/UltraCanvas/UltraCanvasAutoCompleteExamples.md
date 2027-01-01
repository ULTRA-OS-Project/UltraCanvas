# UltraCanvasAutoComplete Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructor](#constructor)
  - [Factory Function](#factory-function)
  - [AutoCompleteItem Structure](#autocompleteitem-structure)
  - [Item Management (Static Mode)](#item-management-static-mode)
  - [Selected Item](#selected-item)
  - [Popup State](#popup-state)
  - [Styling](#styling)
  - [Behavior](#behavior)
- [AutoCompleteStyle Structure](#autocompletestyle-structure)
- [Events and Callbacks](#events-and-callbacks)
- [Usage Examples](#usage-examples)
  - [Basic Static AutoComplete](#basic-static-autocomplete)
  - [A Menu on a Suggestion](#a-menu-on-a-suggestion)
  - [Display Text vs. Programmatic Value (Country Codes)](#display-text-vs-programmatic-value-country-codes)
  - [Dynamic Suggestion Provider](#dynamic-suggestion-provider)
  - [Large List with Automatic Scrollbar](#large-list-with-automatic-scrollbar)
  - [Completing the Word at the Caret](#completing-the-word-at-the-caret)
  - [Listening to Popup and Text Events](#listening-to-popup-and-text-events)
  - [Custom Popup Style](#custom-popup-style)
- [Following the theme](#following-the-theme)
- [Behavior Notes](#behavior-notes)
- [See Also](#see-also)

## Overview

**UltraCanvasAutoComplete** is a text input control with a popup suggestion list. It inherits from `UltraCanvasTextInput` and uses an internal `UltraCanvasListView` to display filtered suggestions as the user types. Items can be supplied as a static list or generated on demand through a dynamic suggestion provider callback.

**Version:** 4.5.0 - `onApplyItem`, `SetTabCompletes`: suggestions that complete a part of the text; 4.1.0 - `AutoCompleteStyle::FromTheme`, `ApplyTheme`: the list follows the theme with the field
**Header:** `include/UltraCanvasAutoComplete.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasTextInput`

## Features

- **Static and Dynamic Modes**: Pre-populated item lists or runtime suggestion callbacks
- **Substring Filtering**: Filters items as the user types; capitals make no difference in any script, and accents may be left out (`uber` suggests `Übersetzer`)
- **Scrollable Popup**: Built-in scrollbar for long suggestion lists
- **Item Values**: Each item has a display text and a separate programmatic value
- **Configurable Trigger**: Minimum character count before the popup opens
- **Keyboard Navigation**: Inherits text input keyboard handling and adds popup navigation
- **Event Callbacks**: Selection, popup open/close, and request-suggestions events

## Header Include

```cpp
#include "UltraCanvasAutoComplete.h"
```

## Class Reference

### Constructor

```cpp
UltraCanvasAutoComplete(const std::string& identifier,
                        float x, float y, float w, float h);
UltraCanvasAutoComplete(const std::string& identifier, float w, float h);   // position -1, -1
explicit UltraCanvasAutoComplete(const std::string& identifier);            // size -1, -1 (layout decides)
```

### Factory Function

```cpp
std::shared_ptr<UltraCanvasAutoComplete> CreateAutoComplete(
    const std::string& identifier, float x, float y, float w, float h = 28);
```

### AutoCompleteItem Structure

```cpp
struct AutoCompleteItem {
    std::string text;       // Display text (what the user sees)
    std::string value;      // Programmatic key
    void* userData = nullptr;

    AutoCompleteItem() = default;
    AutoCompleteItem(const std::string& itemText);
    AutoCompleteItem(const std::string& itemText, const std::string& itemValue);
};
```

### Item Management (Static Mode)

```cpp
void AddItem(const std::string& text);
void AddItem(const std::string& text, const std::string& value);
void AddItem(const AutoCompleteItem& item);
void SetItems(const std::vector<AutoCompleteItem>& items);
void ClearItems();
const std::vector<AutoCompleteItem>& GetAllItems() const;
```

`SetItems()` is safe to call while the popup is open: the visible list is re-filtered
against the current text so what is on screen keeps matching the data behind it.

### Selected Item

```cpp
const AutoCompleteItem* GetSelectedItem() const;
int GetSelectedIndex() const;
```

### Popup State

```cpp
void OpenAutocompletePopup();
void CloseAutocompletePopup();
bool IsPopupOpen() const;
```

### Styling

```cpp
void SetAutocompleteStyle(const AutoCompleteStyle& newStyle);
const AutoCompleteStyle& GetAutoCompleteStyle() const;
```

### Behavior

```cpp
int  GetMinCharsToTrigger() const;
void SetMinCharsToTrigger(int value);

bool GetCloseOnSelect() const;
void SetCloseOnSelect(bool value);

bool GetAutoSelectFirst() const;
void SetAutoSelectFirst(bool value);

bool GetTabCompletes() const;
void SetTabCompletes(bool value);   // Tab picks; Enter only a highlighted row
```

## AutoCompleteStyle Structure

```cpp
struct AutoCompleteStyle {
    // List/popup appearance
    Color listBackgroundColor = Colors::White;
    Color listBorderColor     = Color(180, 180, 180, 255);
    Color itemHoverColor      = Color(240, 245, 255, 255);
    Color itemTextColor       = Colors::Black;

    // Dimensions
    float borderWidth     = 1.0f;
    float itemHeight      = 0.0f;   // 0: UltraCanvasTheme::RowHeight(); RowHeight() is the height either way
    int   maxVisibleItems = 8;
    int   maxPopupWidth   = 400;
    int   minPopupWidth   = 100;        // however narrow the field is

    // Font (popup items)
    std::string fontFamily;
    float fontSize = 11.0f;

    // Scrollbar
    ScrollbarStyle scrollbarStyle = ScrollbarStyle::DropDown();
};
```

## Events and Callbacks

```cpp
// Called when an item is selected (mouse click or Enter)
std::function<void(int, const AutoCompleteItem&)> onItemSelected;

// Called when the popup opens
std::function<void()> onAutocompletePopupOpened;

// Called when the popup closes
std::function<void()> onAutocompletePopupClosed;

// Dynamic suggestion provider: called with current text,
// should return filtered suggestions for the popup
std::function<std::vector<AutoCompleteItem>(const std::string&)> onRequestSuggestions;

// A right press on a suggestion: its index, the item and the event.
// Unset, a right press picks the row like a left one.
std::function<void(int, const AutoCompleteItem&, const UCEvent&)> onItemContextMenu;

// Puts a picked suggestion into the text itself and returns true.
// Unset, or false, the suggestion replaces the whole text.
std::function<bool(int, const AutoCompleteItem&)> onApplyItem;
```

In addition, callbacks inherited from `UltraCanvasTextInput` (such as `onTextChanged`) remain available.

## Usage Examples

### Basic Static AutoComplete

```cpp
auto fruitAC = CreateAutoComplete("FruitAC", 30, 100, 250);
fruitAC->SetPlaceholder("Type a fruit name...");
fruitAC->AddItem("Apple", "apple");
fruitAC->AddItem("Apricot", "apricot");
fruitAC->AddItem("Banana", "banana");
fruitAC->AddItem("Blueberry", "blueberry");
fruitAC->AddItem("Cherry", "cherry");
fruitAC->AddItem("Grape", "grape");
fruitAC->AddItem("Lemon", "lemon");
fruitAC->AddItem("Mango", "mango");
fruitAC->AddItem("Orange", "orange");
fruitAC->AddItem("Peach", "peach");
fruitAC->AddItem("Pear", "pear");
fruitAC->AddItem("Pineapple", "pineapple");
fruitAC->AddItem("Strawberry", "strawberry");
fruitAC->AddItem("Watermelon", "watermelon");

// Open popup as soon as the field gets focus, even with empty input
fruitAC->SetMinCharsToTrigger(0);

fruitAC->onItemSelected = [](int index, const AutoCompleteItem& item) {
    std::cerr << "Selected: " << item.text
              << " (value: " << item.value << ")" << std::endl;
};

container->AddChild(fruitAC);
```

### A Menu on a Suggestion

`onItemContextMenu` lets the user act on a suggestion without picking it -
UltraMail's recipient fields offer *Edit contact* and *Delete address* this
way. The popup closes as the press takes the focus; when the handler changes
what would be suggested, call `RefreshSuggestions()` afterwards.

<!-- doc-check: UltraCanvasWindowBase* MainWindow(); -->
```cpp
auto peopleAC = CreateAutoComplete("PeopleAC", 30, 160, 280);
peopleAC->AddItem("Anna Schmidt", "anna@example.com");
peopleAC->AddItem("Hans Annaberg", "hans@example.com");

// Held by the handler, so it outlives the call that opens it.
auto menu = std::make_shared<UltraCanvasMenu>("PeopleMenu", 0, 0, 180, 0);
menu->SetMenuType(MenuType::PopupMenu);
peopleAC->onItemContextMenu = [menu](int index, const AutoCompleteItem& item, const UCEvent& event) {
    menu->Clear();
    const std::string address = item.value;
    menu->AddItem(MenuItemData::Action("Forget " + address, [address]() {
        std::cerr << "Forget " << address << std::endl;
    }));
    PopupElementSettings settings;
    menu->OpenMenu(event.pointerWindow, *MainWindow(), settings);
};
```

### Display Text vs. Programmatic Value (Country Codes)

The `text` field is what the user sees; the `value` field is the key your code uses.

```cpp
auto countryAC = CreateAutoComplete("CountryAC", 30, 200, 280);
countryAC->SetPlaceholder("Search countries...");
countryAC->AddItem("Argentina",      "AR");
countryAC->AddItem("Australia",      "AU");
countryAC->AddItem("Brazil",         "BR");
countryAC->AddItem("Canada",         "CA");
countryAC->AddItem("France",         "FR");
countryAC->AddItem("Germany",        "DE");
countryAC->AddItem("Japan",          "JP");
countryAC->AddItem("United Kingdom", "GB");
countryAC->AddItem("United States",  "US");

countryAC->onItemSelected = [](int index, const AutoCompleteItem& item) {
    // item.text  = "United States"
    // item.value = "US"
    std::cerr << "Country code: " << item.value << std::endl;
};
```

### Dynamic Suggestion Provider

Instead of preloading a static list, supply an `onRequestSuggestions` callback that returns suggestions for the current query.

```cpp
auto dynamicAC = CreateAutoComplete("DynamicAC", 30, 300, 280);
dynamicAC->SetPlaceholder("Search programming topics...");

dynamicAC->onRequestSuggestions =
    [](const std::string& query) -> std::vector<AutoCompleteItem> {
        static const std::vector<std::pair<std::string, std::string>> allTopics = {
            {"C++", "cpp"}, {"C#", "csharp"}, {"C", "c"},
            {"Java", "java"}, {"JavaScript", "javascript"},
            {"Python", "python"}, {"PHP", "php"},
            {"Ruby", "ruby"}, {"Rust", "rust"},
            {"Go", "go"}, {"Swift", "swift"}, {"Kotlin", "kotlin"},
            {"TypeScript", "typescript"},
            {"Vue.js", "vuejs"}, {"Angular", "angular"},
            {"Node.js", "nodejs"}, {"Next.js", "nextjs"},
            {"Docker", "docker"}, {"Kubernetes", "kubernetes"},
        };

        if (query.empty()) return {};

        std::vector<AutoCompleteItem> results;
        std::string lowerQuery;
        for (char c : query)
            lowerQuery += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        for (const auto& [text, value] : allTopics) {
            std::string lowerText;
            for (char c : text)
                lowerText += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (lowerText.find(lowerQuery) != std::string::npos) {
                results.emplace_back(text, value);
            }
        }
        return results;
    };

dynamicAC->onItemSelected = [](int index, const AutoCompleteItem& item) {
    std::cerr << "Selected topic: " << item.text << std::endl;
};
```

### Large List with Automatic Scrollbar

When the number of filtered items exceeds `AutoCompleteStyle::maxVisibleItems`, a scrollbar appears automatically.

The popup is also clamped to the window: `maxVisibleItems` is an upper bound, never a
promise of height. If that many rows would not fit, the popup shrinks to the space
available (below the field, or above it when there is more room up there) and the
remaining items are reached by scrolling — rows are never pushed past the window edge,
where they could be neither seen nor clicked. Setting `maxVisibleItems` to a large
number is therefore a sound way to say "show as many as fit".

```cpp
auto statesAC = CreateAutoComplete("StatesAC", 30, 400, 280);
statesAC->SetPlaceholder("Search US states...");

statesAC->AddItem("Alabama",       "AL");
statesAC->AddItem("Alaska",        "AK");
statesAC->AddItem("Arizona",       "AZ");
// ... 47 more states ...
statesAC->AddItem("Wyoming",       "WY");

statesAC->onItemSelected = [](int index, const AutoCompleteItem& item) {
    std::cerr << "State: " << item.text << " (" << item.value << ")" << std::endl;
};
```

### Completing the Word at the Caret

A field whose suggestions complete a part of the text - the word at the caret, a
function's name in a formula - puts the picked one in itself (`onApplyItem`).
With `SetTabCompletes(true)` Tab takes the first suggestion, or the highlighted
one, and Enter ends the entry as it is unless a row was chosen with the arrow
keys, so a text that is complete without a suggestion stays as typed:

<!-- doc-check: std::shared_ptr<UltraCanvasAutoComplete> field; -->
```cpp
field->SetTabCompletes(true);
field->SetMinCharsToTrigger(1);
field->onRequestSuggestions = [](const std::string& text) {
    std::vector<AutoCompleteItem> fitting;
    const std::string word = text.substr(text.find_last_of(' ') + 1);
    for (const char* unit : {"kilogram", "kilometre", "litre"})
        if (!word.empty() && std::string(unit).rfind(word, 0) == 0) fitting.emplace_back(unit);
    return fitting;
};
field->onApplyItem = [raw = field.get()](int, const AutoCompleteItem& item) {
    const std::string text = raw->GetText();
    raw->SetText(text.substr(0, text.find_last_of(' ') + 1) + item.text);
    return true;
};
```

### Listening to Popup and Text Events

```cpp
auto interactiveAC = CreateAutoComplete("InteractiveAC", 30, 500, 250);
interactiveAC->SetPlaceholder("Type anything...");
interactiveAC->AddItem("Alpha",   "a");
interactiveAC->AddItem("Beta",    "b");
interactiveAC->AddItem("Gamma",   "g");
interactiveAC->AddItem("Delta",   "d");
interactiveAC->AddItem("Epsilon", "e");

interactiveAC->onTextChanged = [](const std::string& text) {
    std::cerr << "Text now: \"" << text << "\"" << std::endl;
};

interactiveAC->onItemSelected = [](int index, const AutoCompleteItem& item) {
    std::cerr << "Selected " << item.text
              << " at index " << index << std::endl;
};

interactiveAC->onAutocompletePopupOpened = []() {
    std::cerr << "Popup opened" << std::endl;
};

interactiveAC->onAutocompletePopupClosed = []() {
    std::cerr << "Popup closed" << std::endl;
};
```

### Custom Popup Style

```cpp
AutoCompleteStyle style;
style.listBackgroundColor = Color(252, 252, 252);
style.listBorderColor     = Color(150, 150, 200);
style.itemHoverColor      = Color(220, 235, 255);
style.itemTextColor       = Colors::Black;
style.itemHeight          = 28.0f;
style.maxVisibleItems     = 10;
style.maxPopupWidth       = 350;
style.fontSize            = 12.0f;

myAC->SetAutocompleteStyle(style);
```

## Following the theme

`AutoCompleteStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's metrics: the raised surface for
the list with a hairline, the hover fill, ink, the interface font at the
body size, the scrollbar from `ScrollbarStyle::FromTheme`. The field is the
text input's: under the theme policy a new auto-complete follows the theme
by itself, field and list (`ApplyTheme`); a `SetStyle` or
`SetAutocompleteStyle` by hand stops that, `SetFollowTheme(true)` after it
keeps both.

```cpp
auto search = std::make_shared<UltraCanvasAutoComplete>("search", 240, 26);
AutoCompleteStyle tall = search->GetAutoCompleteStyle();
tall.itemHeight = 28;
search->SetAutocompleteStyle(AutoCompleteStyle::FromTheme(UltraCanvasTheme::Current(), tall));
search->SetFollowTheme(true);
```

## Behavior Notes

- `SetMinCharsToTrigger(0)` causes the popup to appear as soon as the field receives focus.
- When both static items and `onRequestSuggestions` are present, the dynamic callback takes precedence when supplied.
- `SetCloseOnSelect(false)` keeps the popup open after a selection so the user can refine the query.
- `SetAutoSelectFirst(true)` highlights the first matching item, so pressing Enter accepts it immediately.

## See Also

- [UltraCanvasTextInput](UltraCanvasTextInputExamples.md) - Base class for text entry
- [UltraCanvasListView](UltraCanvasListViewExamples.md) - Used internally for the suggestion popup
- [UltraCanvasDropdown](../../UltraCanvas/include/UltraCanvasDropdown.h) - Dropdown selector with fixed list
- [UltraCanvasLabel](UltraCanvasLabelExamples.md) - Companion text display element

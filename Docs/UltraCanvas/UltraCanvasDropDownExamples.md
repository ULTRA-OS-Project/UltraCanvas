# UltraCanvasDropDown Control Documentation

<!-- doc-check: void ApplyTheme(const std::string& name); -->

## Contents

- [Overview](#overview)
- [File Structure](#file-structure)
- [Key Features](#key-features)
- [Class Structure](#class-structure)
  - [Main Class: `UltraCanvasDropdown`](#main-class-ultracanvasdropdown)
  - [Supporting Structures](#supporting-structures)
- [Public API](#public-api)
  - [Constructors](#constructors)
  - [Item Management Methods](#item-management-methods)
  - [Selection Management](#selection-management)
  - [Multi-selection](#multi-selection)
  - [Dropdown State Control](#dropdown-state-control)
  - [Keyboard Focus](#keyboard-focus)
  - [Styling](#styling)
  - [Width from the Items](#width-from-the-items)
  - [Event Callbacks](#event-callbacks)
- [Styles](#styles)
- [Icons drawn in the text colour](#icons-drawn-in-the-text-colour)
- [A list of pictures: each choice shown as itself](#a-list-of-pictures-each-choice-shown-as-itself)
- [A font list: each font shown in itself](#a-font-list-each-font-shown-in-itself)
- [Factory Functions](#factory-functions)
  - [CreateDropdown](#createdropdown)
- [Event Handling](#event-handling)
  - [Mouse Events](#mouse-events)
  - [Keyboard Events](#keyboard-events)
  - [Focus Events](#focus-events)
- [Implementation Details](#implementation-details)
  - [Rendering Pipeline](#rendering-pipeline)
  - [Scrolling System](#scrolling-system)
  - [Position Calculation](#position-calculation)
- [Usage Examples](#usage-examples)
  - [Basic Dropdown](#basic-dropdown)
  - [Dropdown with Separators](#dropdown-with-separators)
  - [Dropdown with Custom Styling](#dropdown-with-custom-styling)
  - [Dropdown with Event Handlers](#dropdown-with-event-handlers)
  - [Dynamic Item Management](#dynamic-item-management)
  - [Items with Icons and Multi-selection](#items-with-icons-and-multi-selection)
  - [Icon-only Button](#icon-only-button)
  - [Width that follows the items](#width-that-follows-the-items)
- [Performance Considerations](#performance-considerations)
- [Integration Notes](#integration-notes)
  - [Z-Order Management](#z-order-management)
  - [Window Coordination](#window-coordination)
- [Known Limitations](#known-limitations)
- [Future Enhancements](#future-enhancements)
- [Dependencies](#dependencies)
- [Version History](#version-history)

## Overview

The UltraCanvasDropDown is an interactive dropdown/combobox component that provides a user-friendly way to select from a list of options. It's part of the UltraCanvas Framework and offers styling, item icons, single or multiple selection, keyboard navigation, scrolling support, and event handling capabilities.

**Version:** 1.5.0  
**Last Modified:** 2026-12-22  
**Author:** UltraCanvas Framework

## File Structure

```
UltraCanvas/
├── include/
│   └── UltraCanvasDropdown.h      // Declarations
├── core/
│   └── UltraCanvasDropdown.cpp    // Implementations
```

## Key Features

- **Item Management**: Add, remove, and clear items dynamically
- **Icons**: An optional icon per item, shown in the list and on the button
- **Multi-selection**: Optional checkbox mode for picking several items
- **Styling**: One `DropdownStyle` structure for the button, the list and the scrollbar
- **Keyboard Navigation**: Arrow keys, Page Up/Down, Home, End, Enter, Space and Escape, and type-ahead (letters go to the item starting with them)
- **Mouse Interaction**: Click to open/close, hover states, item selection
- **Scrolling**: Automatic scrollbar when items exceed maximum visible count
- **Callbacks**: Event callbacks for selection changes, dropdown open/close events
- **Separators**: Support for visual separators between items
- **Popup List**: The list is an `UltraCanvasListView` opened as a window popup, so it draws above other elements

## Class Structure

### Main Class: `UltraCanvasDropdown`

Inherits from: `UltraCanvasUIElement`

### Supporting Structures

#### DropdownItem
```cpp
struct DropdownItem {
    std::string text;          // Display text
    std::string value;         // Associated value
    std::string iconPath;      // Optional icon path
    std::shared_ptr<UCImage> picture;   // Or a picture made in memory, drawn where the icon is
    std::string tooltip;       // Shown over the item in the open list (optional)
    std::string fontFamily;    // The row drawn in this font in the open list (optional)
    bool iconAsMask = false;   // The icon's shape in the item's text colour (a black line icon in the ink)
    bool enabled = true;       // Is item selectable
    bool separator = false;    // Is this a separator
    bool selected = false;     // Checked state in multi-selection mode
    void* userData = nullptr;  // Custom data

    DropdownItem() = default;
    DropdownItem(const std::string& itemText);   // value = text
    DropdownItem(const std::string& itemText, const std::string& itemValue);
    DropdownItem(const std::string& itemText, const std::string& itemValue, const std::string& icon);
};
```

#### DropdownStyle
```cpp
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

    // Dimensions
    float borderWidth = 1.0f;
    float cornerRadius = ThemeRadius::Control;   // the theme's, or a number of pixels
    float paddingLeft = 8.0f;
    float paddingRight = 20.0f;
    float itemHeight = 0.0f;   // 0: UltraCanvasTheme::RowHeight(); RowHeight() is the height either way
    float maxItemWidth = 400;
    int maxVisibleItems = 8;       // -1 = show every item
    float arrowSize = 8.0f;

    // Icon dimensions
    float iconSize = 16.0f;
    float iconPadding = 4.0f;
    // The icon box's width; 0 for a square of iconSize
    float iconWidth = 0.0f;
    // Every item's icon drawn as a mask in the item's text colour
    // (SetIconsAsMask sets it without a SetStyle)
    bool iconsAsMask = false;

    // false: the button shows the selected item's icon alone (the list
    // still shows icon and text) - a compact, icon-only selector
    bool buttonShowsText = true;
    // false: a row of the open list is its icon (or picture) alone
    bool listShowsText = true;

    // Checkbox dimensions (for multi-select)
    float checkboxSize = 14.0f;
    float checkboxPadding = 6.0f;

    // Font
    std::string fontFamily;        // empty = the default font
    float fontSize = 11.0f;

    // Scrollbar style
    ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::DropDown());
};
```

## Public API

### Constructors
```cpp
UltraCanvasDropdown(const std::string& identifier, float x, float y, float w, float h);
UltraCanvasDropdown(const std::string& identifier, float w, float h);   // positioned by a layout
explicit UltraCanvasDropdown(const std::string& identifier);            // sized by a layout too
```

### Item Management Methods

```cpp
// Add items
void AddItem(const std::string& text);
void AddItem(const std::string& text, const std::string& value);
void AddItem(const std::string& text, const std::string& value, const std::string& iconPath);
void AddItem(const DropdownItem& item);
void AddSeparator();

// Remove/Clear items
void ClearItems();
void RemoveItem(int index);

// Access items
const std::vector<DropdownItem>& GetItems() const;
int GetItemCount() const;
const DropdownItem* GetItem(int index) const;
```

### Selection Management

```cpp
void SetSelectedIndex(int index, bool runNotifications = true);   // false: no onSelectionChanged
int GetSelectedIndex() const;
const DropdownItem* GetSelectedItem() const;
// What the button reads while nothing is selected (single selection) - a
// value that is none of the items; empty (a blank button) by default
void SetPlaceholderText(const std::string& text);
const std::string& GetPlaceholderText() const;
```

`SetSelectedIndex(-1, false)` with a placeholder is how a box shows a value
between its items: the media viewer's zoom box marks *Fit* or the step it is
at, and reads `137%` between the steps.

### Multi-selection

```cpp
void SetMultiSelectEnabled(bool enabled);
bool IsMultiSelectEnabled() const;

void SetItemSelected(int index, bool selected);
bool IsItemSelected(int index) const;

void SelectAll();
void DeselectAll();

std::vector<int> GetSelectedIndices() const;
std::vector<DropdownItem> GetSelectedItems() const;
int GetSelectedCount() const;
```

In multi-selection mode each item shows a checkbox, a click toggles it and the
list stays open. The button shows the single checked item, `"N items selected"`,
or `"Select items..."` when nothing is checked.

### Dropdown State Control

```cpp
void OpenDropdown();
void CloseDropdown();
bool IsDropdownOpen() const;
```

### Keyboard Focus

```cpp
bool AcceptsFocus() const;          // true by default: Tab and a click focus it
void SetAcceptsFocus(bool accept);  // false: out of the Tab order, mouse only
```

### Styling

```cpp
void SetStyle(const DropdownStyle& newStyle);
const DropdownStyle& GetStyle() const;
// The text's size (button and open list), kept when the theme changes
void SetFontSize(float size);
```

`SetFontSize` is the way to give a dropdown that follows the theme a size of
its own - to match the 11 pt labels of a tool panel, say. Unlike a
`SetStyle`, it does not stop the following: a theme change brings the new
colours and keeps the size.

```cpp
auto kind = CreateDropdown("kind", 0, 0, 120, 24);
kind->SetFontSize(11.0f);
```

### Width from the Items

```cpp
void SetFitWidthToItems(bool fit);  // on: as wide as the widest item needs
bool GetFitWidthToItems() const;    // off by default: the width given
```

See [Width that follows the items](#width-that-follows-the-items).

### Event Callbacks

```cpp
// Selection changed callback
std::function<void(int, const DropdownItem&)> onSelectionChanged;

// Item hovered callback  
std::function<void(int, const DropdownItem&)> onItemHovered;

// Dropdown opened/closed callbacks
std::function<void()> onDropdownOpened;
std::function<void()> onDropdownClosed;

// Key pressed on the dropdown; return true to consume it
std::function<bool(const UCEvent&)> onKeyDown;

// Multi-selection callbacks
std::function<void(const std::vector<int>&)> onMultiSelectionChanged;
std::function<void(const std::vector<DropdownItem>&)> onSelectedItemsChanged;
```

## Styles

There are no predefined dropdown styles and no builder: start from a default
`DropdownStyle`, change the fields you need and pass it to `SetStyle()` (see
*Dropdown with Custom Styling* below). The look of the list scrollbar comes
from `scrollbarStyle`.

## Icons drawn in the text colour

An item's icon is drawn in its own colours. A monochrome line icon - black
in its file - vanishes on a dark dropdown, so it can be drawn as a **mask**
instead: its shape in the item's text colour (the theme's ink, faint when
the item or the dropdown is disabled), in the open list and on the button.
`SetIconsAsMask(true)` does it for every item and leaves the dropdown
following the theme (it is not a `SetStyle`); `DropdownItem::iconAsMask`
does it for one item.

```cpp
auto view = CreateDropdown("view", 0, 0, 152, 26);
view->SetIconsAsMask(true);                          // the glyphs follow the ink, dark or light
view->AddItem("Details", "Details", "media/icons/view-details.svg");
view->AddItem("List", "List", "media/icons/view-list.svg");
DropdownItem colourful("Treemap", "Treemap", "media/icons/view-treemap.svg");
colourful.iconAsMask = true;                         // or per item
view->AddItem(colourful);
bool masked = view->GetIconsAsMask();
```

## A list of pictures: each choice shown as itself

A choice that is better seen than named - a line with its arrowhead, a dash
pattern, a colour run - can be an item's **picture**: an image made in
memory (`UCImage::FromRgba` of a rendered sample) drawn where the icon is.
`DropdownStyle::iconWidth` makes the icon box as wide as the sample needs
(its height stays `iconSize`), `buttonShowsText = false` shows the picture
alone on the button and `listShowsText = false` in the rows. The item's text
still names it to a screen reader and to type-ahead, and its `tooltip` can
say it to the pointer. A black-on-nothing picture drawn as a mask
(`iconsAsMask`) follows the theme's ink.

<!-- doc-check: std::vector<uint8_t> rgba; -->
```cpp
auto styles = CreateDropdown("line-style", 0, 0, 90, 24);
DropdownStyle look = styles->GetStyle();
look.iconWidth = 56;            // a 56 x 16 sample
look.iconsAsMask = true;        // black samples, in the ink
look.buttonShowsText = false;
look.listShowsText = false;
styles->SetStyle(look);
styles->SetFollowTheme(true);   // the shape set by hand, the colours the theme's

DropdownItem dashed("Dashed");
dashed.picture = UCImage::FromRgba(rgba.data(), 112, 32);   // rendered at twice the box: sharp on a HiDPI screen
dashed.tooltip = "Dashed";
styles->AddItem(dashed);
```

## A font list: each font shown in itself

A row is drawn in its item's `fontFamily` when it has one, so a short font list
is an ordinary dropdown. For a word processor's font list - the closed box in
the current font, every installed font with its format icon, the document's
and the recent fonts on top, a family's styles beside it, symbol fonts with a
sample - use [`UltraCanvasFontPicker`](UltraCanvasFontPicker.md) instead.

```cpp
auto fonts = CreateDropdown("font", 0, 0, 210, 26);
for (const std::string& family : GetInstalledFontFamilies()) {
    DropdownItem item(family, family);
    item.fontFamily = family;      // the row reads "Liberation Serif" in Liberation Serif
    fonts->AddItem(item);
}
```

Loading a font costs a few milliseconds the first time it is drawn (measured:
2.6 ms on average, 6 ms for a colour emoji font), which for a computer's
hundreds of fonts would freeze the list for a second or more as it opens. So
the dropdown prepares these rows itself, lazily: once it is drawn on screen it
shapes them in small slices on the UI thread's timer (about 6 ms every 15 ms),
the rows its list opens on - around the selected item - first, then the rest.
A row not prepared yet when it scrolls into view is shaped as it is drawn, and
the list only ever draws the rows in view. The closed button keeps the list's
own font. `UltraCanvasTextFormatBar` builds its Font list this way.

## Factory Functions

### CreateDropdown
```cpp
inline std::shared_ptr<UltraCanvasDropdown> CreateDropdown(
        const std::string& identifier, float x, float y, float w, float h = 24);
```

## Event Handling

The dropdown handles various event types:

### Mouse Events
- **MouseDown / MouseDoubleClick**: Opens or closes the dropdown (every click toggles)
- **MouseUp**: Releases button press state
- **MouseMove**: Sets the cursor over the button
- **Item hover, click and wheel scrolling** are handled by the popup list view

### Keyboard Events
A dropdown takes the keyboard focus as a button does: **Tab** reaches it and a
click gives it the focus. It keeps the focus while its list is open - the
popup list does not take it - so a click on an entry leaves the focus on the
dropdown, drawn with `focusBorderColor`.
- **Down/Space** (closed): Opens the dropdown
- **Up/Down, Page Up/Page Down, Home/End** (open): Move the highlight through the list
- **Return** (open): Chooses the highlighted item and closes the list (toggles
  it in multi-selection mode)
- **Space** (open, multi-selection): Toggles the highlighted item
- Space with Super, Ctrl or Alt held does nothing here: it is a shortcut, the
  next keyboard layout most of all
- **Escape**: Closes the list and keeps the chosen item
- **Tab / Shift+Tab**: Move the focus on; an open list closes
- `onKeyDown` sees every key the focused dropdown gets first; returning true
  stops the default handling
- **Letters (type-ahead)**: go to the first item whose text starts with them,
  regardless of case - "libe" to *Liberation Mono* in a list of every
  installed font. Letters typed within a second of each other build one
  prefix, spaces included once it has begun ("liberation s"); the same
  letter again steps on to the next item starting with it; each opening of
  the list starts afresh. Return then chooses it. Focused, the
  dropdown takes the letters itself; one left out of the focus
  (`SetAcceptsFocus(false)`) leaves the keys to its open list, which passes
  them on through `UltraCanvasListView::onKeyDown` - type-ahead works either
  way.

`SetAcceptsFocus(false)` leaves a dropdown out of the Tab order and a click no
longer focuses it. Its open list still answers the keys then - the window hands
them to the open popup - with Return or Space choosing the highlighted item.

### Focus Events
- **FocusLost**: Closes the dropdown (not in multi-selection mode)

A disabled dropdown (`SetDisabled(true)`) ignores all input and is drawn with
`disabledColor` and `disabledTextColor`.

## Implementation Details

### Rendering Pipeline

1. **Main Button Rendering** (`Render`)
   - Draws button background with current state color
   - Renders the selected item's icon and text (or the multi-selection summary)
   - Draws dropdown arrow indicator
   - Handles focus border rendering

2. **Popup List** (an `UltraCanvasListView`)
   - Built once per dropdown, backed by a `DropdownListModel` over the items
   - Sized to the widest item (at least the button width, at most
     `maxItemWidth`) and `maxVisibleItems` rows of `itemHeight`
   - Draws the list background, border, hover and selection colors from the style

3. **Item Rendering** (`DropdownItemDelegate`)
   - Handles normal items and separators
   - Draws the checkbox in multi-selection mode and the item icon
   - Applies hover/selected state colors

### Scrolling System

The list view shows a scrollbar when items exceed `maxVisibleItems`:

- The scrollbar uses `DropdownStyle::scrollbarStyle`
- Mouse wheel scrolling is handled by the list view
- Opening the dropdown scrolls the selected item into view

### Position Calculation

The dropdown positions its popup:

1. Below the button when it fits
2. Above the button when it fits there instead
3. Otherwise on the side with more room, shortened to fit
4. Shifted left if it would extend beyond the window's right edge

## Usage Examples

### Basic Dropdown

```cpp
// Create dropdown
auto dropdown = std::make_shared<UltraCanvasDropdown>(
    "countrySelect", 50, 100, 200, 30);

// Add items
dropdown->AddItem("United States");
dropdown->AddItem("Canada");
dropdown->AddItem("Mexico");

// Set initial selection
dropdown->SetSelectedIndex(0);

// Add to container
container->AddChild(dropdown);
```

### Dropdown with Separators

```cpp
auto dropdown = CreateDropdown("fileMenu", 10, 40, 150);

dropdown->AddItem("New");
dropdown->AddItem("Open");
dropdown->AddItem("Save");
dropdown->AddSeparator();
dropdown->AddItem("Export");
dropdown->AddItem("Print");
dropdown->AddSeparator();
dropdown->AddItem("Exit");
```

### Dropdown with Custom Styling

```cpp
// Create custom style
DropdownStyle customStyle;
customStyle.normalColor = Color(250, 250, 250);
customStyle.hoverColor = Color(230, 240, 255);
customStyle.itemHeight = 32.0f;
customStyle.fontSize = 14.0f;
customStyle.maxVisibleItems = 10;

// Apply to dropdown
dropdown->SetStyle(customStyle);
```

### Dropdown with Event Handlers

```cpp
auto dropdown = CreateDropdown("themeSelector", 200, 50, 160);
for (const char* theme : {"Light", "Dark", "Blue", "High Contrast"}) {
    dropdown->AddItem(theme);
}

// Selection change handler
dropdown->onSelectionChanged = [](int index, const DropdownItem& item) {
    std::cerr << "Theme changed to: " << item.text << std::endl;
    ApplyTheme(item.text);
};

// Dropdown opened handler
dropdown->onDropdownOpened = []() {
    std::cerr << "Theme selector opened" << std::endl;
};
```

### Dynamic Item Management

```cpp
// Clear and repopulate based on context
void UpdateDropdownOptions(UltraCanvasDropdown* dropdown, 
                          const std::string& category) {
    dropdown->ClearItems();
    
    if (category == "Fruits") {
        dropdown->AddItem("Apple");
        dropdown->AddItem("Banana");
        dropdown->AddItem("Orange");
    } else if (category == "Vegetables") {
        dropdown->AddItem("Carrot");
        dropdown->AddItem("Broccoli");
        dropdown->AddItem("Spinach");
    }
    
    dropdown->SetSelectedIndex(0);
}

// For example, refill the item list when a category is picked
categoryDropdown->onSelectionChanged = [itemDropdown](int, const DropdownItem& item) {
    UpdateDropdownOptions(itemDropdown.get(), item.text);
};
```

### Items with Icons and Multi-selection

```cpp
auto langs = CreateDropdown("languages", 10, 80, 200);
langs->SetMultiSelectEnabled(true);
langs->AddItem("C++", "cpp", "media/icons/cpp.png");
langs->AddItem(DropdownItem("Python", "py", "media/icons/python.png"));
langs->AddItem("Rust", "rs");

langs->onSelectedItemsChanged = [](const std::vector<DropdownItem>& picked) {
    std::cerr << picked.size() << " languages selected" << std::endl;
};
```

### Icon-only Button

With `buttonShowsText` off, the button shows just the selected item's icon,
centred beside the arrow; the list still shows each item's icon and text, and
the accessible value is still the selected item's text. The colour picker's
design selector is one.

```cpp
auto view = CreateDropdown("view", 10, 120, 44, 24);
view->AddItem("Details", "details", "media/icons/view-details.svg");
view->AddItem("Icons", "icons", "media/icons/view-icons-medium.svg");
DropdownStyle compact = view->GetStyle();
compact.buttonShowsText = false;
compact.iconSize = 18.0f;
view->SetStyle(compact);
view->SetSelectedIndex(0, false);
view->SetAccessibleName("View");
```

### Width that follows the items

A dropdown sized for the English entries cuts a longer translation off:
the button clips its text, so German *Automatisch abspielen* reads
*Automatisch al…*. With `SetFitWidthToItems(true)` the button is as wide as
its widest item needs - the icon, the text and the arrow - and follows the
items, the placeholder and the style's font as they change. The width given
to the constructor stays the least it takes, so a layout made for the
English text does not move where that text fits; `SetFitWidthToItems(false)`
returns to that width.

The width becomes an automatic one, sized by the layout engine: use it in a
flex row - a toolbar, a form line - where an automatic width is the
content's. In block flow an automatic width fills the line, as any block's
does.

In a row that can run out of room, let the button give way down to a least
width: it ends its text in "…" there, and the list it opens still shows every
item whole. A caption beside it is better left at its full width.

```cpp
auto row = std::make_shared<UltraCanvasContainer>("toolbar", 0, 0, 600, 32);
row->layout.SetFlexRow().SetFlexGap(4);

auto video = CreateDropdown("video-mode", 0, 0, 104, 26);
video->AddItem("Autoplay");
video->AddItem("5 s clip");
video->AddItem("Still image");
video->SetSelectedIndex(0, false);
video->SetFitWidthToItems(true);   // 104 px, or what a translation needs
video->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
video->boxConstraints = CSSLayout::BoxConstraints{};
video->boxConstraints->minWidth = CSSLayout::Dimension::Px(84);   // "Automati…", never less
row->AddChild(video);
```

## Performance Considerations

1. **Popup Sizing on Open**: The list size is measured each time the dropdown opens
2. **Efficient Rendering**: The list view renders only the visible rows
3. **Shared Item Storage**: The list model reads the dropdown's own item vector, nothing is copied

## Integration Notes

### Z-Order Management
The dropdown uses the window's popup system for proper z-order:
- `OpenDropdown()` opens the list with `UltraCanvasWindowBase::OpenPopup()`
- `CloseDropdown()` closes it with `UltraCanvasWindowBase::ClosePopup()`; the
  window also closes it on Escape or a click outside, and `onDropdownClosed`
  fires in every case
- The list is shown in a window of its own, above every other window, like
  every popup (`UltraCanvasWindowBase::SetPopupsInOwnWindows`): no other
  window covers it. It still belongs to the dropdown's window - clicks in it
  reach the list as there - and it closes, too, when the focus leaves the
  application
- Composited onto its window instead - in the browser, on Android, with
  `SetPopupsInOwnWindows(false)` - the list has the drop shadow a menu has
  (`PopupShadow::Opened`), painted by the window outside the list's bounds

`OpenDropdown()` does nothing until the dropdown is in a window and has items.

### Window Coordination
The dropdown tracks its parent window for:
- Render context access
- Position calculations
- Bounds checking

## Known Limitations

1. Editable combobox functionality not implemented

## Future Enhancements

Planned features for future versions:
- Editable text input mode
- Custom item rendering callbacks
- Filtered/searchable dropdown
- Grouped items with headers
- Async item loading support

## Dependencies

- UltraCanvasUIElement (base class)
- UltraCanvasListView, UltraCanvasListModel, UltraCanvasListDelegate, UltraCanvasListSelection (popup list)
- UltraCanvasEvent (event system)
- UltraCanvasCommonTypes (geometric types)
- UltraCanvasRenderContext (rendering interface)
- Standard C++ libraries: vector, string, functional, memory, algorithm, set

## Version History

- **1.5.0** (2026-12-22): A button narrower than its text ends it in "…"
- **1.4.0** (2026-11-14): Icons drawn as masks in the item's text colour: `DropdownItem::iconAsMask`, `DropdownStyle::iconsAsMask`, `SetIconsAsMask()`
- **1.2.5** (2026-10-07): Match the header: real `DropdownStyle` fields, `float` constructors and `CreateDropdown()`, multi-selection and icon API, list-view popup; removed the nonexistent DropdownStyles presets, DropdownBuilder, CreateAutoDropdown and shadow fields
- **1.2.4** (2025-01-17): Popup rendering support
- **1.2.3**: Added keyboard navigation improvements
- **1.2.0**: Introduced builder pattern and predefined styles
- **1.0.0**: Initial implementation with basic functionality

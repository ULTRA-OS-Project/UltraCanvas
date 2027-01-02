# UltraCanvasMenu Documentation

<!-- doc-check: void OpenWithDefaultApplication(); void onToggleStandardToolbar(bool); void onToggleFormattingToolbar(bool); void onToggleDrawingToolbar(bool); void SetShowHiddenFiles(bool on); -->

## Contents

- [Overview](#overview)
- [Features](#features)
- [Class Structure](#class-structure)
  - [Main Classes](#main-classes)
- [Menu Types](#menu-types)
  - [MenuType Enumeration](#menutype-enumeration)
  - [MenuOrientation](#menuorientation)
- [Menu Items](#menu-items)
  - [MenuItemType](#menuitemtype)
  - [MenuItemData Structure](#menuitemdata-structure)
  - [Factory Methods for Menu Items](#factory-methods-for-menu-items)
- [Menu Styling](#menu-styling)
  - [MenuStyle Structure](#menustyle-structure)
  - [The Panel](#the-panel)
  - [Its Own Window](#its-own-window)
  - [Pre-built Themes](#pre-built-themes)
- [Core Methods](#core-methods)
  - [Construction and Initialization](#construction-and-initialization)
  - [Item Management](#item-management)
  - [Display Control](#display-control)
  - [Submenu Management](#submenu-management)
  - [Event Callbacks](#event-callbacks)
- [Menu Builder Pattern](#menu-builder-pattern)
- [Event Handling](#event-handling)
  - [Keyboard Navigation](#keyboard-navigation)
  - [Opened by a Key](#opened-by-a-key)
- [Usage Examples](#usage-examples)
  - [Creating a Menu Bar](#creating-a-menu-bar)
  - [Creating a Context Menu](#creating-a-context-menu)
  - [Creating Hierarchical Menus](#creating-hierarchical-menus)
  - [Radio Indicator Shape](#radio-indicator-shape)
  - [Checkbox Indicator Shape](#checkbox-indicator-shape)
  - [Icon and Indicator Columns](#icon-and-indicator-columns)
  - [Icon Colours](#icon-colours)
  - [Custom Styling](#custom-styling)
- [Animation Support](#animation-support)
- [Performance Considerations](#performance-considerations)
- [Platform-Specific Notes](#platform-specific-notes)
- [Thread Safety](#thread-safety)
- [Dependencies](#dependencies)
- [Known Limitations](#known-limitations)
- [Best Practices](#best-practices)
- [Future Enhancements](#future-enhancements)

## Overview

**UltraCanvasMenu** is a comprehensive menu component in the UltraCanvas framework that provides flexible menu functionality including menu bars, popup context menus, and hierarchical submenu support. It offers rich styling options, keyboard navigation, scrolling for long menus, and cross-platform compatibility.

**Version:** 1.24.0 - a context menu opened by a key: its first entry highlighted  
**Last Modified:** 2026-12-23  
**Author:** UltraCanvas Framework

## Features

- **Multiple Menu Types**: Support for menu bars, popup menus, and submenus
- **Flexible Orientation**: Vertical and horizontal layout options
- **Rich Item Types**: Actions, separators, section headers, checkboxes, radio buttons and submenus (static or built on demand)
- **Keyboard Navigation**: Full keyboard support with arrow keys, Enter, Escape
- **Current desktop look**: Popups and submenus drawn the way Windows 11, macOS and GNOME draw them - a rounded panel on a soft drop shadow, inner padding, rounded highlights inset from the edges (see *The Panel* below)
- **Theming**: Pre-built themes (Default, Dark, Flat) with extensive customization
- **Icons & Shortcuts**: Support for item icons, keyboard shortcuts and tooltips
- **Event System**: Callbacks for menu open/close, item selection and hover
- **Submenu Management**: Automatic positioning and cascade control
- **Placement**: A menu opened at a point (a context menu) goes below it, else ends at it; with room on neither side it moves up as far as it must to show whole
- **Long Menus**: Only a menu taller than the window gets a scrollbar (`HasScrollbar()`). Its scrollbar and the wheel over it work with a submenu open beside it; that submenu closes when the rows move

## Class Structure

### Main Classes

```cpp
namespace UltraCanvas {
    class UltraCanvasMenu;   // : public UltraCanvasUIElement
    struct MenuItemData;
    struct MenuStyle;
    class MenuBuilder;
}
```

## Menu Types

### MenuType Enumeration

```cpp
enum class MenuType {
    Menubar,        // Horizontal menu bar (typically at top of window)
    PopupMenu,      // Context/popup menu
    SubmenuMenu     // Cascading submenu
};
```

### MenuOrientation

```cpp
enum class MenuOrientation {
    Vertical,       // Traditional dropdown menu layout
    Horizontal      // Menu bar style layout
};
```

## Menu Items

### MenuItemType

```cpp
enum class MenuItemType {
    Action,         // Clickable menu item
    Separator,      // Visual separator line
    Checkbox,       // Toggle item with checkbox
    Radio,          // Radio button (mutually exclusive within group)
    Submenu,        // Item with cascading submenu
    Input,          // Reserved: no text-input item is implemented, and there is no factory for one
    Custom,         // Reserved: drawn like a plain item
    Header          // Section title; with HeaderSwitch, an on/off switch at its right end
};
```

### MenuItemData Structure

```cpp
struct MenuItemData {
    // Core properties
    MenuItemType type = MenuItemType::Action;
    std::string label;              // Display text
    std::string shortcut;           // Keyboard shortcut text (e.g., "Ctrl+C")
    std::string iconPath;           // Path to icon image
    std::shared_ptr<UCImage> iconImage;  // Already-decoded icon; drawn instead of iconPath
    std::string commandId;          // Stable id (e.g. "file.open") for saved menu layouts

    // State
    bool enabled = true;            // Item can be interacted with
    bool visible = true;            // Item is visible
    bool checked = false;           // For checkbox/radio items
    int radioGroup = 0;             // Radio button group ID
    bool closesMenu = false;        // Checkbox/radio: close the menu once toggled

    // Callbacks
    std::function<void()> onClick;          // Action and radio items (and a clickable submenu entry)
    std::function<void(bool)> onToggle;     // Checkbox items

    // Submenu: static items, or a provider called each time the submenu opens
    std::vector<MenuItemData> subItems;
    std::function<std::vector<MenuItemData>()> subItemsProvider;

    // Per-item font override (uses the menu's font if nullopt)
    std::optional<FontStyle> font;

    // Custom data
    void* userData = nullptr;         // User-defined data

    std::string tooltip;              // Hover hint (empty = no tooltip)
    EllipsizeMode ellipsize = EllipsizeMode::EllipsizeMiddle;  // How a too-long label is shortened
    int submenuMaxWidth = 0;          // Max width of the child menu (0 = MenuStyle::maxWidth)

    // Constructors
    MenuItemData() = default;
    MenuItemData(const std::string& itemLabel);
    MenuItemData(const std::string& itemLabel, std::function<void()> callback);
    MenuItemData(const std::string& itemLabel, const std::string& itemShortcut, std::function<void()> callback);

    bool HasSubmenu() const;
};
```

### Factory Methods for Menu Items

All are static members of `MenuItemData`. Each also has an overload that
takes a `const FontStyle& font` just before the callback (or the item list),
to give that item its own font.

```cpp
struct MenuItemData {
    // Create action item
    static MenuItemData Action(const std::string& label, std::function<void()> callback);
    static MenuItemData Action(const std::string& label, const std::string& iconPath, std::function<void()> callback);
    static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, std::function<void()> callback);
    static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, const std::string& iconPath, std::function<void()> callback);

    // Create separator
    static MenuItemData Separator();

    // Create a non-clickable section title
    static MenuItemData Header(const std::string& label);

    // Create a section title with an on/off switch at its right end: the
    // callback receives the new state; the menu stays open
    static MenuItemData HeaderSwitch(const std::string& label, bool on, std::function<void(bool)> callback,
                                     const std::string& onText = "", const std::string& offText = "");

    // Create checkbox: the callback receives the new checked state
    static MenuItemData Checkbox(const std::string& label, bool checked, std::function<void(bool)> callback);

    // Create radio button: the callback runs when the item is chosen
    static MenuItemData Radio(const std::string& label, int group, bool checked, std::function<void()> callback);

    // Create submenu
    static MenuItemData Submenu(const std::string& label, const std::vector<MenuItemData>& items);
    static MenuItemData Submenu(const std::string& label, const std::string& iconPath, const std::vector<MenuItemData>& items);

    // Create submenu whose items are built each time it opens
    static MenuItemData Submenu(const std::string& label, std::function<std::vector<MenuItemData>()> provider);
    static MenuItemData Submenu(const std::string& label, const std::string& iconPath, std::function<std::vector<MenuItemData>()> provider);
};
```

A submenu whose parent entry is itself clickable: hovering opens the child
list as always, activating the entry - a click on it, with the list open
beside it, or Enter - runs `onClick` and closes the menu.
(The Filer's "Open with" opens the default application this way.)

```cpp
MenuItemData openWith = MenuItemData::Submenu("Open with", appItems);
openWith.onClick = [] { OpenWithDefaultApplication(); };
```

A menu about one thing can carry that thing's on/off state in its title:
`HeaderSwitch` draws a switch at the right end of the header row - green
(`MenuStyle::switchOnColor`) with the thumb at the right when on, red
(`switchOffColor`) with the thumb at the left when off, the state's text
inside the track. A click on the row, or Enter once the arrow keys reach it,
flips it and calls the callback; the menu stays open, so the new state
shows and can be set back. The texts come translated from the caller.
(UltraDesktop's info-bar icons title their menu this way: "USB" with a
switch that hides or shows the icon.)

```cpp
bool usbShown = true;
MenuItemData title = MenuItemData::HeaderSwitch("USB", usbShown,
        [&usbShown](bool on) { usbShown = on; }, "On", "Off");
```

There is no text-input menu item: `MenuItemType::Input` is reserved, and
`MenuItemData` has no `Input()` factory. (One used to be declared without a
definition, so a call compiled and then failed to link; it was removed.)

## Menu Styling

### MenuStyle Structure

```cpp
struct MenuStyle {
    // Colors. Highlights and lines may be translucent: they are drawn over
    // the menu's own background.
    Color backgroundColor;      // Menu background
    Color borderColor;         // Border color
    Color hoverColor;          // Hover highlight (a row's rounded highlight)
    Color hoverTextColor;      // Text color when hovered
    Color pressedColor;        // Pressed state color
    Color selectedColor;       // Selected item background
    Color separatorColor;      // Separator line color
    Color textColor;          // Default text color
    Color shortcutColor;      // Shortcut text color
    Color disabledTextColor;  // Disabled item text
    Color headerTextColor;    // Header item text (dark grey by default)
    Color headerBackgroundColor;   // Header item band, darker than the panel; Transparent for none
    Color switchOnColor;      // A HeaderSwitch's track when on (green)
    Color switchOffColor;     // ... and when off (red)
    Color switchThumbColor;   // Its thumb (white)
    Color switchTextColor;    // The state's text inside the track (white)

    // Typography
    FontStyle font;           // Font family, size and weight

    // Dimensions
    int itemHeight;          // Height of menu items; 0 (default): the theme's, 28 at 12 pt - RowHeight() is the height either way
    int iconSize;            // Icon dimensions
    int paddingLeft;         // Space from a row's left end to its contents
    int paddingRight;        // Space from a row's contents to its right end
    int paddingTop;          // Panel padding above the first row (popup / submenu)
    int paddingBottom;       // Panel padding below the last row (popup / submenu)
    int itemInset;           // Gap between the panel's border and a row's highlight
    int itemCornerRadius;    // Rounding of a row's highlight; default ThemeRadius::Mark, the theme's
    int iconSpacing;         // Space between icon and text
    bool tintIcons;          // Every icon in the label's colour, coloured ones too (= MenuIconTint::AllIcons; default false)
    int shortcutSpacing;     // Space before shortcut text
    int separatorHeight;     // Height of a separator row; the 1px line is centred in it
    int borderWidth;         // Border thickness
    int borderRadius;        // Corner radius of the popup / submenu panel; default ThemeRadius::Surface
    int minWidth;            // Minimum menu width (0 = no minimum)
    int maxWidth;            // Maximum menu width (0 = none; labels ellipsize beyond it)
    MenuRadioShape radioShape;  // Outline of a Radio item's indicator: Round (default) or Square
    MenuCheckboxShape checkboxShape;  // Outline of a Checkbox item's indicator: Square (default) or Round
    MenuIconTint iconTint;   // Symbolic (default): grey icons take the text colour; Original; AllIcons

    // Submenu
    int submenuDelay;        // Hover delay before opening (ms)

    // Animation
    bool enableAnimations;   // Fade a popup in, panel and entries, as it opens (default false)
    float animationDuration; // Length of the fade (seconds)
    
    // Shadow (popups and submenus; painted by the window, outside the menu)
    bool showShadow;         // Display drop shadow
    Color shadowColor;       // Shadow color where fully overlapped
    Point2Di shadowOffset;   // Shadow offset
    int shadowBlur;          // Width of the fade, centred on the panel's outline (as CSS)

    // Scrollbar (for menus taller than the window)
    ScrollbarStyle scrollbarStyle;
};
```

### The Panel

A popup or submenu is drawn the way current desktops draw context and
drop-down menus - Windows 11 (WinUI's `MenuFlyout`), macOS and GNOME
(libadwaita's popover menus) agree on it:

- a **rounded panel** (`borderRadius`; the theme's 8 px, 0 or 12 where the
  person chose square or round corners) with a thin, low-contrast border;
- a **soft drop shadow**, mostly below the panel (`shadowColor`,
  `shadowBlur`, `shadowOffset`), so the menu reads as lifted off the window;
- **inner padding** (`paddingTop`, `paddingBottom`) above the first row and
  below the last;
- rows whose **highlight is a rounded rectangle** (`itemCornerRadius`) inset
  from the panel's sides (`itemInset`) in a neutral shade, not a full-width
  coloured bar;
- **shortcuts in a muted secondary colour**, right-aligned;
- **separators as faint hairlines** across the panel.

```
+-- border (borderRadius) ------------------+
|               paddingTop                  |
| itemInset (  row  1, highlighted  ) inset |
| itemInset    row  2                 inset |
|           -------- separator --------     |
| itemInset    row  3                 inset |
|               paddingBottom               |
+-------------------------------------------+
```

Inside a row the columns are as described under *Icon and Indicator
Columns*: `paddingLeft`, the indicator and icon columns, the label, the
shortcut, the submenu arrow, `paddingRight`.

`Default()` follows Windows 11's mouse metrics: an 8 px panel radius, 4 px
padding and inset, 4 px highlight radius, 28 px rows, a translucent black
hover (`Color(0, 0, 0, 15)`) that darkens whatever background the menu has,
and a shadow of `Color(0, 0, 0, 64)` fading over 18 px, 6 px down.

The shadow is not part of the menu: the window paints it beneath the popup,
outside the menu's surface (`UltraCanvasUIElement::GetPopupShadow`, which the
menu answers from its style), so the menu's bounds are its panel and the
shadow takes no clicks. Everything else a control opens over the page - a
dropdown's list, suggestions, a font list, a text area's completions, a
calendar, a time panel - answers with the same shadow, `PopupShadow::Opened()`,
which the menu's defaults are taken from: 64 of 255 black in a light look, 110
in a dark one, where a faint shadow does not show. `MenuStyle::FromTheme`
gives a menu the one of the theme's look unless its style states a colour of
its own. The window blends every popup over its content with its alpha, which is what lets the panel's corners show the window behind
them. A menubar has no panel: no padding, inset, radius or shadow - its
items run edge to edge and only their highlight is rounded.

### Its Own Window

A popup menu or submenu is shown in a window of its own (`WindowType::Popup`),
like every popup - see
`UltraCanvasWindowBase::SetPopupsInOwnWindows`. Composited onto the window it
was opened in, a menu was covered by any window above that one: the menus of
UltraDesktop's bars, whose window is kept below all others, opened under the
applications' windows. The menu stays that window's in every other way - it is
laid out and drawn there, keeps the keyboard there, and a click in its own
window reaches it as a click in that window, at the same place - so nothing
about building or handling a menu changes. A key that reaches the menu's own
window - where the focus follows the pointer, as on X11 with no window
manager - is handed to that window too, so Escape, the arrow keys and Enter
work in the menu whichever window the system gave the key to.

The menu's window is cut to the panel's outline (transparent outside it on
macOS and Wayland), so the rounded corners show whatever is beneath. It has no
drop shadow of its own - macOS and a compositing window manager give a popup
window one - and it does not fade in: `enableAnimations` shows it in full at
once. It closes on a click outside it, as before, and also when the focus
goes to another window - another program's, or another window of the same
application brought to the front - since it would otherwise float above that
window (a dialog of the menu's own window taking the focus leaves it open). It
closes when its window is hidden or minimised, and when its window is moved:
on Windows a press on the frame - the title bar or a border - counts as a click
outside (`UltraCanvasWindowBase::ClosePopupsOnFramePress`); on X11 and macOS,
where the window manager keeps that press to itself, the move does
(`ClosePopupsIfWindowMoved`). A popup that does not close on a click outside
follows its window instead.

That window is kept above the window the menu was opened in, not above every
window: a window that comes over that one - another program's, put in front
without taking the focus - covers the menu too (an owned window on Windows, a
child window on macOS). Only the menus of a window that is not in the ordinary
stack are above every window: a desktop's (`WindowType::Desktop`, kept below
every other, as UltraDesktop's bars are), a notification's, an overlay's, a lock
screen's, or one kept `alwaysOnTop` - see
`UltraCanvasWindowBase::PopupsAboveEveryWindow`. In the browser and on Android, and with
`SetPopupsInOwnWindows(false)`, the menu is composited onto its window as
described above.

To get the earlier square look back, take the panel's decoration off:

```cpp
MenuStyle square = MenuStyle::Default();
square.borderRadius = 0;
square.itemInset = 0;
square.itemCornerRadius = 0;
square.paddingTop = square.paddingBottom = 0;
square.showShadow = false;
menu->SetStyle(square);
```

### Pre-built Themes

All are static members of `MenuStyle`:

```cpp
struct MenuStyle {
    // Light theme with subtle styling
    static MenuStyle Default();

    // Dark theme for dark interfaces
    static MenuStyle Dark();

    // Minimal flat design
    static MenuStyle Flat();

    // The framework theme's roles over Dark() or Default() by its dark flag
    // (or over a base of your own): the menu agrees with the window's look
    static MenuStyle FromTheme(const UltraCanvasTheme& theme);
    static MenuStyle FromTheme(const UltraCanvasTheme& theme, const MenuStyle& base);
};
```

A menu asked to follow the theme (`menu->SetFollowTheme(true)`) takes
`FromTheme` over its own style now and on every theme change; see
`Docs/UltraCanvas/UltraCanvasTheme.md`.

`Dark()` and `Flat()` are `Default()` with colours (and, for `Flat()`, the
border, the panel's corner radius and the shadow) replaced — every metric is
shared, so a menu keeps its shape when it changes theme. `Dark()` outlines its
panel with a light hairline, which a dark border would lose against a dark
window. Build your own theme the same way:

```cpp
MenuStyle style = MenuStyle::Default();
style.backgroundColor = Color(30, 34, 40, 255);
style.textColor = Colors::White;
menu->SetStyle(style);
```

## Core Methods

### Construction and Initialization

```cpp
// Create menu
UltraCanvasMenu(const std::string& identifier, float x, float y, float w, float h);
UltraCanvasMenu(const std::string& identifier, float w, float h);   // position left to the layout
explicit UltraCanvasMenu(const std::string& identifier);            // position and size left to the layout

// Factory functions
std::shared_ptr<UltraCanvasMenu> CreateMenu(const std::string& identifier, float x, float y, float w, float h);
std::shared_ptr<UltraCanvasMenu> CreateMenuBar(const std::string& identifier, float x, float y, float w);  // 32 px high
std::shared_ptr<UltraCanvasMenu> CreateMenuBar(const std::string& identifier);  // placed by the layout

// Configuration
void SetMenuType(MenuType type);
MenuType GetMenuType() const;
void SetOrientation(MenuOrientation orient);
MenuOrientation GetOrientation() const;
void SetStyle(const MenuStyle& menuStyle);
const MenuStyle& GetStyle() const;
```

### Item Management

```cpp
// Add items
void AddItem(const MenuItemData& item);
void InsertItem(int index, const MenuItemData& item);

// Modify items
void UpdateItem(int index, const MenuItemData& item);
void RemoveItem(int index);
void Clear();

// Access items
std::vector<MenuItemData>& GetItems();
MenuItemData* GetItem(int index);
```

### Display Control

A popup menu is opened in a window at a window-relative position, and closed
again with `CloseMenu()`:

```cpp
// Open as a popup; pos is window-relative (e.g. UCEvent::pointerWindow)
void OpenMenu(const Point2Di& pos, UltraCanvasWindowBase& window, const PopupElementSettings& settings);

// Open for a widget whose bounds in the window are `anchor`: below it, or
// above it when it does not fit below
void OpenMenuAnchored(const Rect2Di& anchor, UltraCanvasWindowBase& window,
                      const PopupElementSettings& settings, int gap = 2,
                      MenuAnchorAlign align = MenuAnchorAlign::Left);

// Close the popup
void CloseMenu();
```

`OpenMenu` is for a context menu at the pointer: the menu's top-left corner
goes at `pos`, and when it does not fit below `pos` it ends there instead.
A menu that belongs to a widget - a drop-down button, a chip, a field -
opens with `OpenMenuAnchored` and the widget's bounds, as GTK's popovers and
Windows' `TrackPopupMenuEx` with an exclude rectangle place theirs: `gap`
pixels below the widget, or, when it does not fit there and does above,
ending `gap` pixels above it. It never covers the widget, and the caller
does not size it - the menu measures itself, panel padding and border
included. `MenuAnchorAlign::Right` lines the menu's right edge up with the
widget's (a button at the right end of a toolbar); a menu wider than the
room to the window's edge moves left to fit, as any menu does.

```cpp
void ShowAttachmentMenu(UltraCanvasMenu& menu, UltraCanvasUIElement& chip) {
    UltraCanvasWindowBase* window = chip.GetWindow();
    if (!window) return;
    PopupElementSettings settings;
    settings.popupOwner = chip.weak_from_this();   // clicks on the chip still reach it
    menu.OpenMenuAnchored(chip.GetBoundsInWindow(), *window, settings);
}
```

A menubar's drop-downs are anchored the same way to their item, so a bar at
the foot of a window opens them upwards instead of over itself.

```cpp
struct PopupElementSettings {
    bool closeByEscapeKey = true;      // Escape closes the menu
    bool closeByClickOutside = true;   // a click outside closes the menu
    std::weak_ptr<UltraCanvasUIElement> popupOwner;
};
```

Opening runs `onMenuOpened`, closing runs `onMenuClosed`.

An open menu, like any popup, can be shown at an opacity through its window
(0 = not seen, 1 = the default). The whole panel is mixed with what lies
beneath it; the menu is not repainted, and it still takes input:

```cpp
// bool UltraCanvasWindowBase::SetPopupOpacity(UltraCanvasUIElement& popup, float opacity);
// float UltraCanvasWindowBase::GetPopupOpacity(const UltraCanvasUIElement& popup) const;
void ShowHalfSeen(UltraCanvasMenu& menu) {
    if (auto* win = menu.GetWindow()) win->SetPopupOpacity(menu, 0.5f);
}
```

### Submenu Management

```cpp
void OpenSubmenu(int itemIndex);
void CloseActiveSubmenu();
void CloseAllSubmenus();
void CloseMenutree();
```

A submenu entry with `enabled = false` is drawn greyed out and does not open
its submenu — not on hover, not on click, not from the keyboard.

### Event Callbacks

Public callback members; assign a function to each:

```cpp
std::function<void()> onMenuOpened;
std::function<void()> onMenuClosed;
std::function<void(int)> onItemSelected;   // index of the executed item
std::function<void(int)> onItemHovered;    // index of the item under the pointer
```

```cpp
menu->onItemSelected = [](int index) {
    std::cerr << "Item " << index << " selected" << std::endl;
};
```

## Menu Builder Pattern

The MenuBuilder class provides a fluent interface for constructing menus:

```cpp
auto menu = MenuBuilder("FileMenu", 0, 0)
    .SetType(MenuType::PopupMenu)
    .SetStyle(MenuStyle::Dark())
    .AddAction("New", "Ctrl+N", []() { /* handler */ })
    .AddAction("Open", "Ctrl+O", []() { /* handler */ })
    .AddSeparator()
    .AddCheckbox("Auto Save", true, [](bool checked) { /* handler */ })
    .AddSubmenu("Recent Files", {
        MenuItemData::Action("file1.txt", []() { /* handler */ }),
        MenuItemData::Action("file2.txt", []() { /* handler */ })
    })
    .Build();
```

```cpp
MenuBuilder(const std::string& identifier, float x, float y, float w = 150, float h = 100);
```

The builder also has `AddItem()`, `AddHeader()`, and an `AddSubmenu()` that
takes an item provider.

## Event Handling

The menu system handles the following events:

- **Mouse Events**: MouseMove, MouseDown, MouseUp, MouseLeave
- **Mouse Wheel**: Scrolls a menu that is taller than the window
- **Keyboard Events**: Arrow keys for navigation, Enter/Space for selection, Escape to close

### Keyboard Navigation

- **Up/Down Arrows**: Navigate vertical menus
- **Left/Right Arrows**: Navigate horizontal menus or open/close submenus
- **Enter/Space**: Execute selected item (Space not with Super, Ctrl or Alt held: a shortcut)
- **Escape**: Close menu (when `PopupElementSettings::closeByEscapeKey` is set, the default).
  The application closes the topmost popup before the key reaches any element,
  so an open submenu closes first and its parent stays open. It does so on the
  key's press, one popup per press; the release closes nothing - not the
  parent menu, and not the window under the last popup, where a window closes
  on an Escape's release (the settings pages).

### Opened by a Key

A menu opened by the mouse has nothing highlighted until the pointer or an arrow
key says so. One opened by a key should have its first entry highlighted, so
Enter takes it and the arrow keys go on from there: call `HighlightFirstItem()`
once it is open. `HighlightFirstItemOf(window, subject)` does it for the menu on
top in a window, whoever opened it. `subject` is what the menu is about, in window
coordinates - the row, the word, the caret's line: where there is no room below it
the menu ends above it, rather than cover what the user is choosing for.

`IsContextMenuKey(event)` tells the key that asks for a context menu - the
context-menu key, or Shift+F10 on a keyboard without one - and
`ContextMenuEventAt(element, position)` makes the right-click it stands for, so
an element needs one handler for both:

<!-- doc-check: struct NoteList : UltraCanvasUIElement { Rect2Di selectedRow; bool ShowRowMenu(const UCEvent& event); bool HandleKey(const UCEvent& event); }; -->
```cpp
bool NoteList::HandleKey(const UCEvent& event) {
    if (!UltraCanvasMenu::IsContextMenuKey(event)) return false;
    // At the row's lower left corner; selectedRow is element-local.
    const Point2Di at(selectedRow.x, selectedRow.y + selectedRow.height - 1);
    const UCEvent click = UltraCanvasMenu::ContextMenuEventAt(*this, at);
    if (!ShowRowMenu(click)) return false;
    UltraCanvasMenu::HighlightFirstItemOf(
        *GetWindow(), Rect2Di(click.pointerWindow.x, click.pointerWindow.y + 1 - selectedRow.height,
                              selectedRow.width, selectedRow.height));
    return true;
}
```

The text area, the rich text editor and the spreadsheet do so already.

## Usage Examples

### Creating a Menu Bar

```cpp
// Create menu bar
auto menuBar = CreateMenuBar("MainMenuBar", 0, 0, windowWidth);

// Add File menu
menuBar->AddItem(MenuItemData::Submenu("File", {
    MenuItemData::ActionWithShortcut("New", "Ctrl+N", onNew),
    MenuItemData::ActionWithShortcut("Open", "Ctrl+O", onOpen),
    MenuItemData::ActionWithShortcut("Save", "Ctrl+S", onSave),
    MenuItemData::Separator(),
    MenuItemData::Action("Exit", onExit)
}));

// Add Edit menu
menuBar->AddItem(MenuItemData::Submenu("Edit", {
    MenuItemData::ActionWithShortcut("Undo", "Ctrl+Z", onUndo),
    MenuItemData::ActionWithShortcut("Redo", "Ctrl+Y", onRedo),
    MenuItemData::Separator(),
    MenuItemData::ActionWithShortcut("Cut", "Ctrl+X", onCut),
    MenuItemData::ActionWithShortcut("Copy", "Ctrl+C", onCopy),
    MenuItemData::ActionWithShortcut("Paste", "Ctrl+V", onPaste)
}));
```

### Creating a Context Menu

```cpp
// Create context menu
auto contextMenu = std::make_shared<UltraCanvasMenu>("ContextMenu", 0, 0, 200, 0);
contextMenu->SetMenuType(MenuType::PopupMenu);

// Add items with shortcuts and icons. The icons are flat ones of
// media/icons/menu/, not emoji in the label: an emoji draws only where a
// colour emoji font is installed, and shows as a box of hex digits elsewhere.
const std::string icons = GetResourcesDir() + "media/icons/menu/";
contextMenu->AddItem(MenuItemData::ActionWithShortcut("Copy", "Ctrl+C", icons + "copy.svg", []() {
    std::cerr << "Copy action executed" << std::endl;
}));

contextMenu->AddItem(MenuItemData::ActionWithShortcut("Cut", "Ctrl+X", icons + "cut.svg", []() {
    std::cerr << "Cut action executed" << std::endl;
}));

contextMenu->AddItem(MenuItemData::ActionWithShortcut("Paste", "Ctrl+V", icons + "paste.svg", []() {
    std::cerr << "Paste action executed" << std::endl;
}));

contextMenu->AddItem(MenuItemData::Separator());

// Add checkbox item
contextMenu->AddItem(MenuItemData::Checkbox("Show Grid", true, [](bool checked) {
    std::cerr << "Grid visibility: " << checked << std::endl;
}));

// A tick leaves the menu open, so several can be set in one visit. When it is
// the only choice left, closesMenu closes the menu after the toggle, as an
// Action does.
MenuItemData snap = MenuItemData::Checkbox("Snap to Grid", false, [](bool checked) {
    std::cerr << "Snap: " << checked << std::endl;
});
snap.closesMenu = true;
contextMenu->AddItem(snap);

// Show on right-click
element->SetEventCallback([contextMenu, owner = element.get()](const UCEvent& event) {
    if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Right) {
        if (auto* win = owner->GetWindow()) {
            contextMenu->OpenMenu(event.pointerWindow, *win, PopupElementSettings());
            return true;
        }
    }
    return false;
});
```

`SetEventCallback()` is run by the base `UltraCanvasUIElement::OnEvent()`; in a
widget class that overrides `OnEvent()`, open the menu from that override.

### Creating Hierarchical Menus

```cpp
// Create view menu with nested submenus
auto viewMenu = std::make_shared<UltraCanvasMenu>("ViewMenu", 0, 0, 250, 0);

viewMenu->AddItem(MenuItemData::Submenu("Toolbars", {
    MenuItemData::Checkbox("Standard", true, onToggleStandardToolbar),
    MenuItemData::Checkbox("Formatting", false, onToggleFormattingToolbar),
    MenuItemData::Checkbox("Drawing", false, onToggleDrawingToolbar)
}));

viewMenu->AddItem(MenuItemData::Submenu("Zoom", {
    MenuItemData::Action("Zoom In", "Ctrl++", onZoomIn),
    MenuItemData::Action("Zoom Out", "Ctrl+-", onZoomOut),
    MenuItemData::Separator(),
    MenuItemData::Radio("50%", 1, false, onZoom50),
    MenuItemData::Radio("100%", 1, true, onZoom100),
    MenuItemData::Radio("150%", 1, false, onZoom150),
    MenuItemData::Radio("200%", 1, false, onZoom200)
}));
```

### Radio Indicator Shape

A `Radio` item draws a dot inside a round outline, as `UltraCanvasRadio`
does. A style can ask for the same square box a `Checkbox` item gets instead:

```cpp
MenuStyle style = MenuStyle::Default();
style.radioShape = MenuRadioShape::Square;  // the earlier square box
menu->SetStyle(style);
```

Both shapes are `iconSize` wide and are centred on the row. The label is
centred on the row by its cap height rather than by its line box (which
holds the ascender and descender space too), so the indicator and the
visible text sit on one centre line whatever the item height.

### Checkbox Indicator Shape

A `Checkbox` item draws a tick inside a square box, as `UltraCanvasCheckbox`
does. `MenuCheckboxShape::Round` draws the same tick, smaller, inside a
circle - the outline a `Radio` item gets - for a menu whose indicators should
all be round:

```cpp
MenuStyle style = MenuStyle::Default();
style.checkboxShape = MenuCheckboxShape::Round;
menu->SetStyle(style);
```

An application that wants round checkboxes in **every** menu it shows sets the
default once, before it builds its windows. Every `MenuStyle` starts from it,
so it also reaches menus an element builds for itself, such as the file
display's context menu, which an application never gets to style:

```cpp
// UltraFiler's main(), after app.Initialize(...)
SetDefaultMenuCheckboxShape(MenuCheckboxShape::Round);
```

Until an application calls it the default is `Square`, so nothing changes for
one that never does.

### Icon and Indicator Columns

A vertical menu lines its labels up. When any visible item is a `Checkbox` or
`Radio`, the menu has an indicator column; when any has an icon (`iconPath`
or `iconImage`), it has an icon column beside that. Each column is
`iconSize + iconSpacing` wide, and **every** row steps over both, so an
`Action` without an icon starts its label where the others do:

```
| itemInset | paddingLeft | [indicator] | [icon] | label | gap | [shortcut] | [arrow] | paddingRight | itemInset |
```

An item can fill both columns: a checkbox with an icon shows the indicator,
then the icon, then the label.

```cpp
MenuItemData hidden = MenuItemData::Checkbox("Hidden files", showHidden,
        [this](bool on) { SetShowHiddenFiles(on); });
hidden.iconPath = iconDir + "hidden-files.svg";   // tick + icon + label
menu->AddItem(hidden);
```

A menubar (horizontal menu) lays each item out on its own and has no
columns.

### Icon Colours

Menu icons are mostly line glyphs drawn in black or grey - what GTK calls
*symbolic* icons, like the ones in `media/icons/menu`. Drawn as they are,
they vanish on a dark menu. With `iconTint` at its default,
`MenuIconTint::Symbolic`, the menu paints an icon drawn in one shade of grey
in the entry's text colour instead, exactly as it paints the label: in
`textColor`, in `hoverTextColor` while hovered, in `disabledTextColor` when
the entry is disabled - so one set of icons serves the light and the dark
theme. An icon with colour in it (an application's, a file type's), or in
more than one shade - black and white, as a half-filled disc for a theme
switch - keeps its colours, and such an icon on a disabled entry is drawn
faded (35 % opacity).
`MenuIconTint::Original` draws every icon as it is (the earlier behaviour);
`MenuIconTint::AllIcons` paints coloured icons in the text colour too.

```cpp
MenuStyle style = MenuStyle::Dark();
style.iconTint = MenuIconTint::Original;   // keep black icons black
menu->SetStyle(style);
```

`MenuStyle::tintIcons = true` draws every icon in its label's colour,
coloured ones too - the same as `MenuIconTint::AllIcons` - for a menu whose
icons are all meant to be flat:

```cpp
auto tinted = std::make_shared<UltraCanvasMenu>("Tinted", 0, 0, 200, 0);
MenuStyle style = MenuStyle::Default();
style.tintIcons = true;
tinted->SetStyle(style);
```

### Custom Styling

```cpp
// Create custom menu style
MenuStyle customStyle;
customStyle.backgroundColor = Color(40, 44, 52);
customStyle.textColor = Color(171, 178, 191);
customStyle.hoverColor = Color(50, 54, 62);
customStyle.hoverTextColor = Colors::White;
customStyle.borderColor = Color(30, 34, 42);
customStyle.font.fontSize = 14.0f;
customStyle.itemHeight = 28;
customStyle.paddingLeft = 12;
customStyle.paddingRight = 12;
customStyle.borderRadius = 6;
customStyle.itemCornerRadius = 3;
customStyle.showShadow = true;
customStyle.shadowColor = Color(0, 0, 0, 120);
customStyle.shadowOffset = Point2Di(0, 4);
customStyle.shadowBlur = 16;
customStyle.enableAnimations = true;
customStyle.animationDuration = 0.25f;

menu->SetStyle(customStyle);
```

## Animation Support

With `enableAnimations` set, a popup menu or submenu fades in over
`animationDuration` seconds when it opens:

```cpp
auto menu = CreateMenu("ContextMenu", 0, 0, 200, 0);
MenuStyle style = MenuStyle::Default();
style.enableAnimations = true;
style.animationDuration = 0.2f;  // 200ms
menu->SetStyle(style);
```

The whole panel fades - background, border, shadow and entries together -
over the window content beneath it. A menu shown in a window of its own (see
*Its Own Window*) does not fade: it appears in full once its opacity is above
0. The menu opens its popup at opacity 0 and
steps it to 1 about every frame with `UltraCanvasWindowBase::SetPopupOpacity`
(see Display Control), so a step only composites the window again and does
not repaint the menu. The menu bar does not animate, and closing is
immediate. Animations are off by default; an `animationDuration` of 0 or less
shows the menu in full at once.

## Performance Considerations

1. **Lazy Rendering**: Menu items are only rendered when visible
2. **Event Delegation**: Efficient event handling through parent-child delegation
3. **Resource Caching**: Icons and fonts are cached for reuse
4. **Smart Redraw**: Only redraws when necessary (hover, selection changes)

## Platform-Specific Notes

Menus are drawn by UltraCanvas itself on every platform. The one
platform-specific part is the shortcut text: it is passed through
`GetDisplayShortcut()`, which on macOS shows it in Mac style
(`UltraCanvas/OS/MacOS/UltraCanvasMacOSShortcutFormat.h`) and elsewhere returns
it unchanged.

## Thread Safety

UltraCanvasMenu is not thread-safe. All menu operations should be performed on the UI thread.

## Dependencies

- `UltraCanvasUIElement.h` - Base UI element class
- `UltraCanvasCommonTypes.h` - Common type definitions
- `UltraCanvasEvent.h` - Event system
- `UltraCanvasRenderContext.h` - Rendering context
- `UltraCanvasScrollbar.h` / `UltraCanvasSmoothScroll.h` - Scrolling for long menus

## Known Limitations

1. Maximum submenu depth is implementation-defined (typically 10 levels)
2. `Custom` and `Input` items have no special drawing or behaviour yet
3. Touch gesture support varies by platform
4. Only opening animates (see Animation Support)

## Best Practices

1. **Reuse Menu Instances**: Create menus once and show/hide as needed
2. **Use Factory Methods**: Leverage MenuItemData factory methods for consistency
3. **Keyboard Shortcuts**: Always provide keyboard shortcuts for common actions
4. **Accessibility**: Ensure keyboard navigation works
5. **Responsive Design**: Test menus at different screen resolutions
6. **Memory Management**: Use shared_ptr for menu lifetime management
7. **Event Handling**: Return true from event handlers to stop propagation

## Future Enhancements

- Touch gesture support
- Tear-off menus
- Menu search/filtering
- Voice control integration
- Custom item renderers
- Menu recording/replay for testing

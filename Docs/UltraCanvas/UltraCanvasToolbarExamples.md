# UltraCanvasToolbar Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructor](#constructor)
  - [Configuration](#configuration)
  - [Item Management](#item-management)
  - [Item Badges](#item-badges)
  - [Convenience Methods](#convenience-methods)
  - [Built from commands](#built-from-commands)
  - [Tool Groups](#tool-groups)
  - [Auto-Hide](#auto-hide)
  - [Drag and Drop](#drag-and-drop)
- [Enumerations](#enumerations)
  - [ToolbarOrientation](#toolbarorientation)
  - [ToolbarPosition](#toolbarposition)
  - [ToolbarStyle](#toolbarstyle)
  - [ToolbarOverflowMode](#toolbaroverflowmode)
  - [ToolbarIconSize](#toolbariconsize)
- [ToolbarAppearance Structure](#toolbarappearance-structure)
- [Items that grow under the pointer](#items-that-grow-under-the-pointer)
- [Items are widgets](#items-are-widgets)
- [Events and Callbacks](#events-and-callbacks)
- [Builder Pattern](#builder-pattern)
- [Preset Factories](#preset-factories)
- [Usage Examples](#usage-examples)
  - [Standard Horizontal Toolbar (Builder)](#standard-horizontal-toolbar-builder)
  - [Toolbar with Dropdowns and Toggles](#toolbar-with-dropdowns-and-toggles)
  - [Flat Style Toolbar](#flat-style-toolbar)
  - [Vertical Sidebar Toolbar](#vertical-sidebar-toolbar)
  - [Ribbon-Style Toolbar (Grouped)](#ribbon-style-toolbar-grouped)
  - [Badges and Reordering — a Taskbar](#badges-and-reordering--a-taskbar)
- [Implementation Notes](#implementation-notes)
- [See Also](#see-also)

## Overview

**UltraCanvasToolbar** is a comprehensive cross-platform toolbar component supporting buttons, toggle buttons, dropdowns, labels, separators, and spacers. It can be rendered as a horizontal toolbar, a vertical sidebar, a ribbon, a status bar, or a dock, with built-in overflow handling and optional drag-to-reorder.

**Version:** 1.8.1
**Header:** `include/UltraCanvasToolbar.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasContainer`

## Features

- **Item Types**: Button, ToggleButton, DropdownButton, ToolGroup (several tools in one slot, with a fold-out bar), Separator, Spacer (fixed and flex), Label, TextInput, SearchBox, Checkbox
- **Multiple Styles**: Standard, Flat, Raised, Docked (macOS-like), Ribbon, StatusBar, Sidebar
- **Orientation**: Horizontal or Vertical
- **Overflow Handling**: Wrap, overflow menu, scroll, or hide
- **Builder API**: Fluent `UltraCanvasToolbarBuilder`
- **Preset Factories**: One-call construction of common toolbar shapes
- **Item Badges and Tooltips**: a count, a short text or a status dot in the corner of any item (`SetItemBadge` / `SetItemBadgeCount` / `SetItemBadgeDot`), hover tooltips on the items themselves; the badge lets the pointer through, so a click on an item's count is a click on the item
- **Auto-Hide and Drag Modes**: optional auto-hide, drag-to-move the toolbar (`ToolbarDragMode::Movable`) and drag-to-reorder its items (`EnableItemReordering`)
- **Scrolling**: `ToolbarOverflowMode::Scroll` keeps the items at their size and scrolls a full toolbar with the mouse wheel; a chevron over the edge the items continue past says so, and a click on it scrolls a page (`SetScrollHints`)

## Header Include

```cpp
#include "UltraCanvasToolbar.h"
```

## Class Reference

### Constructor

```cpp
UltraCanvasToolbar(const std::string& identifier,
                   long x, long y, long width, long height);
```

### Configuration

```cpp
void SetOrientation(ToolbarOrientation orient);
void SetToolbarPosition(ToolbarPosition pos);
void SetAppearance(const ToolbarAppearance& app);
void SetOverflowMode(ToolbarOverflowMode mode);
ToolbarOverflowMode GetOverflowMode() const;
void SetScrollHints(bool show);          // Scroll mode: the chevron at the edge (default on)
bool ScrollHintsEnabled() const;
void SetVisibility(ToolbarVisibility vis);
void SetDragMode(ToolbarDragMode mode);

ToolbarOrientation       GetOrientation() const;
ToolbarPosition          GetPosition() const;
const ToolbarAppearance& GetAppearance() const;
```

### Item Management

The toolbar is a facade over its flex children: every `Add*` creates a real
widget and adds it as a child; removal works by id or by index. A badge set on
an item is a child too — an absolutely positioned overlay anchored to the item —
but never an *item*: the item helpers below skip it.

```cpp
void RemoveItem(const std::string& identifier);
void RemoveItemAt(int index);
void ClearItems();

std::shared_ptr<UltraCanvasUIElement> GetWidget(const std::string& identifier);
std::shared_ptr<UltraCanvasUIElement> GetWidgetAt(int index);   // items only
int GetItemCount() const;                                        // items only
std::vector<std::shared_ptr<UltraCanvasUIElement>> GetItems() const;
int GetItemIndex(const std::string& identifier) const;           // -1 if none
bool MoveItem(int fromIndex, int toIndex);                       // fires onItemReordered
std::vector<std::string> GetItemOrder() const;                   // ids in order, "" for unnamed
```

### Item Badges

```cpp
std::shared_ptr<UltraCanvasBadge> SetItemBadge(const std::string& id, const std::string& text,
                                               std::optional<Color> color = std::nullopt);
std::shared_ptr<UltraCanvasBadge> SetItemBadgeCount(const std::string& id, int count,
                                                    std::optional<Color> color = std::nullopt);
std::shared_ptr<UltraCanvasBadge> SetItemBadgeDot(const std::string& id, const Color& color);
std::shared_ptr<UltraCanvasBadge> GetItemBadge(const std::string& id);
void ClearItemBadge(const std::string& id);
void SetItemBadgeCorner(BadgeCorner corner, float offsetX = -7, float offsetY = 7);
void SetItemBadgeGrowInward(bool on);
bool GetItemBadgeGrowInward() const;
```

Each call replaces what the item showed before; a count of 0 hides the badge
(the `UltraCanvasBadge` rule), `ClearItemBadge` removes it. The badge follows
its item through reorders and scrolling. The returned badge is the real
[`UltraCanvasBadge`](UltraCanvasBadge.md) for any further styling.

A badge wider than it is tall - "99+", "100", "DEU" - is centred on its
corner, so half of what it gained in width hangs over the item's edge and is
cut off where the bar ends there. `SetItemBadgeGrowInward(true)` makes every
badge of the bar, the ones it has and the ones set later, keep a round
badge's place and widen towards the item's middle instead: what a bar along
the edge of the screen needs. Off by default.

### Convenience Methods

Each creates a real widget, adds it as a child, and returns the typed
`shared_ptr` for inline configuration.

```cpp
std::shared_ptr<UltraCanvasButton> AddButton(
        const std::string& id, const std::string& text,
        const std::string& icon = "", std::function<void()> onClick = nullptr);

std::shared_ptr<UltraCanvasButton> AddToggleButton(
        const std::string& id, const std::string& text,
        const std::string& icon = "", std::function<void(bool)> onToggle = nullptr);

std::shared_ptr<UltraCanvasDropdown> AddDropdownButton(
        const std::string& id, const std::string& text,
        const std::vector<std::string>& items,
        std::function<void(const std::string&)> onSelect = nullptr);

std::shared_ptr<UltraCanvasToolGroupButton> AddToolGroup(
        const std::string& id, const std::vector<ToolGroupItem>& items,
        std::function<void(const std::string&)> onSelect = nullptr);

std::shared_ptr<UltraCanvasSeparator> AddSeparator(const std::string& id = "");
std::shared_ptr<UltraCanvasSpacer> AddSpacer(int size = 8);
std::shared_ptr<UltraCanvasSpacer> AddStretch(float stretch = 1.0f);
std::shared_ptr<UltraCanvasLabel> AddLabel(const std::string& id, const std::string& text);
std::shared_ptr<UltraCanvasTextInput> AddSearchBox(
        const std::string& id, const std::string& placeholder = "Search...",
        std::function<void(const std::string&)> onTextChange = nullptr);
std::shared_ptr<UltraCanvasAutoComplete> AddAutoComplete(
        const std::string& id, const std::string& placeholder = "Search...",
        std::function<void(const std::string&)> onTextChange = nullptr);
// Any other widget as an item under `id` (a slider, a gauge)
std::shared_ptr<UltraCanvasUIElement> AddWidget(
        const std::string& id, std::shared_ptr<UltraCanvasUIElement> widget);
```

### Built from commands

A toolbar can be built from data instead: `MaterializeToolbar` fills it from
a `ToolbarLayout` - groups of command ids the user can show, hide, reorder
and fold - and the command registry menus are built from. Each item's id is
then its command id, and one call re-reads every command's state into its
button, so the program keeps no pointers to buttons the user may remove.
See [Toolbar Layout](UltraCanvasToolbarLayout.md).

```cpp
void SetCommandRegistry(const UltraCanvasCommandRegistry* registry);   // MaterializeToolbar sets it
const UltraCanvasCommandRegistry* GetCommandRegistry() const;
void RefreshCommandStates();   // isEnabled / isChecked / dynamicLabel into the items
// A right click on the bar or an item: the pointer in window coordinates and
// the item's id. InstallToolbarContextMenu gives a bar built from a layout the
// standard menu (its groups, Fold, Hide, Customise).
void SetOnContextMenu(ContextMenuHandler handler);
bool HasContextMenu() const;
```

### Tool Groups

`AddToolGroup` puts several tools in one slot, as a paint program's palette
groups its selection tools or its brushes. The slot shows one of them; resting
the pointer on it folds out a bar with the whole group - to the right in a
vertical toolbar, below in a horizontal one - and a click there picks a tool.
`onSelect` gets the id of the tool picked, by a click on the slot or in the
bar. The slot shows the tool last picked, or always the group's first tool
with `SetSlotShowsLastPicked(false)`. A group of one item is a plain toggle
button. See [UltraCanvasToolGroupButton.md](UltraCanvasToolGroupButton.md).

```cpp
auto palette = std::make_shared<UltraCanvasToolbar>("palette", 0, 0, 48, 0);
palette->SetOrientation(ToolbarOrientation::Vertical);
auto shapes = palette->AddToolGroup("shapes", {
        {"rectangle", "media/icons/ultrapaint/28/rect.svg",    "Rectangle (Q)"},
        {"ellipse",   "media/icons/ultrapaint/28/ellipse.svg", "Ellipse (P)"},
    },
    [](const std::string& toolId) { (void)toolId; /* make it the active tool */ });
```

### Auto-Hide

```cpp
void SetAutoHideDelay(float delay);
void ShowToolbar();
void HideToolbar();
bool IsAutoHidden() const;
```

### Drag and Drop

```cpp
void EnableItemReordering(bool enable);   // the user drags items into a new order
bool IsItemReorderingEnabled() const;
bool IsReorderingItem() const;            // a drag is in progress right now
void SetDragMode(ToolbarDragMode mode);   // Movable: drag the whole toolbar
```

With reordering on, a press on an item followed by a drag of six pixels along
the toolbar picks the item up; it moves past its neighbours as the pointer
does and `onItemReordered(from, to)` fires once on release when the order
changed. A plain click still clicks. Spacers and separators are not dragged
(they take no events). The toolbar watches the window's pointer events for
this — an item's button consumes the press before the toolbar would see it —
so the watch is installed when the toolbar reaches a window and removed with
it. The place the item is dropped into is counted in the order the
items are *drawn*, not the order they are in: a move reorders the bar's
children at once, while their rectangles follow only at the next layout, and
reading the pointer against the two mixed together would send the item
straight back where it came from.

With `ToolbarDragMode::Movable` (or `Both`) the bar is grabbed by its own
surface — the padding and the gaps between its items — never by an item: a
press on a label, a separator or a disabled button climbs to the toolbar too,
and is not a grab. The drag follows the pointer in window coordinates with
the mouse captured, so it keeps up however far the pointer leaves the bar,
and ends on the release wherever that happens. The bar stays where it is
dropped: dragging sets its CSS position (`SetElementAbsolutePosition`), so a
toolbar that sat in its parent's flow floats from then on.

## Enumerations

### ToolbarOrientation

```cpp
enum class ToolbarOrientation { Horizontal, Vertical };
```

### ToolbarPosition

```cpp
enum class ToolbarPosition { Top, Bottom, Left, Right, Floating };
```

### ToolbarStyle

```cpp
enum class ToolbarStyle {
    Standard,    // Classic toolbar
    Flat,        // Borderless
    Raised,      // With shadows
    Docked,      // macOS-style dock
    Ribbon,      // Office-style ribbon
    StatusBar,   // Status bar at bottom
    Sidebar      // Vertical sidebar
};
```

### ToolbarOverflowMode

```cpp
enum class ToolbarOverflowMode {
    OverflowNone, Wrap, Menu, Scroll, Hide
};
```

`Scroll` and `Menu` are the two that do something today. With `Scroll`, items keep their size instead
of shrinking to fit (`flex-shrink: 0`), the ones past the edge are laid out
beyond it, and the mouse wheel scrolls them into view along the toolbar's
axis — no scrollbar is shown. A desktop taskbar's running-apps group is the
case: it must not squeeze twenty icons into the room for eight.

While there is something past an edge, a 12 px strip in the toolbar's colour
covers that edge with a small chevron pointing the way the items go, so a
clipped bar never looks like a complete one; a click on the strip scrolls a
page (the visible length less the strip). The strip is drawn over the edge
of the item under it and takes that press, which is why the hint is a window
watch like the reorder drag and not a child. Nothing is drawn while the items
fit, and `SetScrollHints(false)` turns the strips off for a toolbar that
wants the wheel alone.

With `Menu`, items keep their size too, and the ones that do not fit are
taken off the end of the bar into a menu behind a chevron button there
(pointing down on a horizontal bar, right on a vertical one). The bar works
this out each time it is laid out, so a wider window puts them back. A
separator left at the end of the bar goes into the menu with the group after
it, and an item the program hid itself stays hidden either way.

```cpp
std::vector<std::string> GetOverflowItemIds() const;        // the items in the menu, in order
bool IsItemInOverflowMenu(const std::string& identifier) const;
std::shared_ptr<UltraCanvasButton> GetOverflowButton() const;   // the chevron (not an item)
std::vector<MenuItemData> GetOverflowMenuItems();           // what the menu shows
void OpenOverflowMenu();                                    // as a click on the chevron
```

The menu stands in for each item: a button is an entry with its icon and its
tooltip, whose `" (Ctrl+N)"` ending becomes the entry's shortcut; a toggle
button is a check; a tool group is a submenu of its tools, and picking one
picks it in the group (`UltraCanvasToolGroupButton::SelectItem`); a dropdown
is a submenu of its choices; separators are separators. A disabled item is
a disabled entry. A label, a slider or a text field has no menu entry: put
such a widget where it always fits, before the buttons.

```cpp
auto bar = std::make_shared<UltraCanvasToolbar>("Main", 0, 0, 0, 38);
bar->SetOverflowMode(ToolbarOverflowMode::Menu);
bar->AddButton("new", "", "media/icons/menu/new.svg", []() {})->SetTooltip("New (Ctrl+N)");
bar->AddSeparator("s1");
bar->AddButton("undo", "", "media/icons/menu/undo.svg", []() {})->SetTooltip("Undo (Ctrl+Z)");
// ...however many there are: what the window has no room for is in the chevron's menu.
```

### ToolbarIconSize

```cpp
enum class ToolbarIconSize {
    Small,      // 16x16
    Medium,     // 24x24
    Large,      // 32x32
    ExtraLarge, // 48x48
    Huge,       // 64x64
    Custom      // user-defined
};
```

Every button the toolbar adds draws its icon at this size, and
`SetAppearance()` applies it again to the buttons already there:
`ToolbarAppearance::IconPixelSize()` gives the pixels (Custom is
`customIconWidth` x `customIconHeight`; a button's `GetIconWidth()` /
`GetIconHeight()` read it back). Pick the size the icon set is drawn
for. A line icon is drawn on the pixel grid of one size, and at any other
size its lines fall between two pixels and blur: the shared 24 px sets
(`media/icons/menu/`, `media/icons/artcreator/`) want `Medium`, a 16 px set
`Small`. A button that needs another size sets it with `SetIconSize()` after
it is added, and again after a later `SetAppearance()`.

```cpp
auto bar = std::make_shared<UltraCanvasToolbar>("tools", 0, 0, 0, 38);
ToolbarAppearance look = bar->GetAppearance();
look.iconSize = ToolbarIconSize::Small;   // a set drawn on a 16 px grid
bar->SetAppearance(look);
auto play = bar->AddButton("play", "", "media/icons/ultravideo/play.svg", [] {});
int drawn = play->GetIconWidth();         // 16
```

## ToolbarAppearance Structure

```cpp
struct ToolbarAppearance {
    ToolbarStyle style = ToolbarStyle::Standard;

    Color foregroundColor          = Colors::Black;
    Color backgroundColor          = Color(245, 245, 245, 255);
    Color separatorColor           = Color(200, 200, 200, 255);
    Color hoverBackgroundColor     = Color(225, 235, 255, 255);
    Color activeBackgroundColor    = Color(204, 228, 247, 255);
    Color disabledBackgroundColor  = Color(220, 220, 220, 255);

    float itemSpacing  = 4.0f;   // between two items
    float groupSpacing = 8.0f;   // between two groups, across a separator

    // Shadow
    bool     hasShadow     = false;
    Color    shadowColor   = Color(0, 0, 0, 60);
    Point2Di shadowOffset  = Point2Di(0, 2);
    float    shadowBlur    = 4.0f;

    // Animation
    bool  enableAnimations  = true;
    float animationDuration = 0.2f;

    // Icons
    ToolbarIconSize iconSize        = ToolbarIconSize::Medium;
    int             customIconWidth  = 24;
    int             customIconHeight = 24;
    bool            showIconLabels   = true;
    bool            centerIcons      = false;

    // Dock magnification
    bool  enableMagnification  = false;
    float magnificationScale   = 1.5f;
    float magnificationRadius  = 100.0f;

    // Presets
    static ToolbarAppearance Default();
    static ToolbarAppearance Flat();
    static ToolbarAppearance MacOSDock();
    static ToolbarAppearance Ribbon();
    static ToolbarAppearance StatusBar();
    static ToolbarAppearance Sidebar();
};
```

A separator divides the bar into groups. `groupSpacing` is the gap from the
last item of one group to the first of the next, with the separator's line in
the middle; it is never less than the two `itemSpacing` gaps either side of
the line, so the default 8 (= 2 x 4) is a separator as it always looked, and
a bar that only tightens its items does not change. `Ribbon()` sets 16, and a
bar of small icons can set its groups apart without spacers around each
separator:

```cpp
auto iconBar = std::make_shared<UltraCanvasToolbar>("Icons", 0, 0, 0, 28);
ToolbarAppearance look = iconBar->GetAppearance();
look.itemSpacing = 2.0f;    // the buttons close together
look.groupSpacing = 14.0f;  // 7 px from a group's last button to the line, 7 px on
iconBar->SetAppearance(look);
```

## Items that grow under the pointer

`enableMagnification` makes a toolbar a dock: the item under the pointer grows
to `magnificationScale` times its size and the ones beside it less, up to
`magnificationRadius` px away. The point under the pointer stays where it is
and the other items move aside, so none lies over the next. Each item stands
on the edge of the bar that `SetToolbarPosition` names and grows away from it,
past the bar's own box - give the toolbar room there, or the container around
it cuts the grown items off. `enableAnimations` and `animationDuration` say
how it gets there; the system's *reduce motion* has it change at once. A
toolbar that scrolls keeps its items at their size while there is something to
scroll to. `ToolbarPresets::CreateDockStyleToolbar` has it on.

```cpp
auto dock = ToolbarPresets::CreateDockStyleToolbar("Dock");
ToolbarAppearance look = dock->GetAppearance();
look.magnificationScale = 2.0f;     // the one pointed at: twice its size
look.magnificationRadius = 110.0f;
dock->SetAppearance(look);
dock->SetToolbarPosition(ToolbarPosition::Bottom);   // they grow upwards
```

Several toolbars that are one dock to the person - with grounds or separators
of the host's between them - have to grow as one. The host then leaves
`enableMagnification` off, keeps one `ItemMagnification`
(`UltraCanvasItemMagnification.h`) for the whole row and gives each toolbar its
part. `Place` says where a point of the row at rest is now, for the toolbar's
own ends and everything else in the row:

```cpp
void PlaceGroup(UltraCanvasToolbar& group, const Rect2Df& rest, const ItemMagnification& row) {
    const float from = row.Place(rest.x), to = row.Place(rest.x + rest.width);
    group.SetBounds(Rect2Df(from, rest.y, to - from, rest.height));
    ItemMagnification part = row;
    part.pointer -= rest.x;                  // along this group
    group.Magnify(part, /*hostMovesBar=*/true);
}
```

`GetItemRestBounds(item)` is where an item is without it, `IsMagnified()`
whether any is grown now. A button's icon is drawn at the button's size
through `UltraCanvasButton::SetIconScale`.

## Items are widgets

There is no descriptor type: an item is the widget `AddButton`,
`AddToggleButton`, `AddDropdownButton`, `AddSeparator`, `AddSpacer`,
`AddStretch`, `AddLabel`, `AddSearchBox` or `AddAutoComplete` returns, and it
is configured on that widget — a tooltip with `SetTooltip`, a style with
`SetStyle`, a badge with the toolbar's `SetItemBadge*` calls. Anything the
convenience methods do not cover is done on the returned `shared_ptr`.

## Events and Callbacks

```cpp
std::function<void()>                       onToolbarShow;
std::function<void()>                       onToolbarHide;
std::function<void(const std::string&)>     onItemAdded;
std::function<void(const std::string&)>     onItemRemoved;
std::function<void(int, int)>               onItemReordered;
std::function<void(ToolbarPosition)>        onPositionChanged;
```

Per-item callbacks live on the widgets themselves (`UltraCanvasButton::onClick`, `onToggle`, `onContextMenu`, …).

## Builder Pattern

```cpp
auto toolbar = UltraCanvasToolbarBuilder("MyToolbar")
    .SetOrientation(ToolbarOrientation::Horizontal)
    .SetAppearance(ToolbarAppearance::Default())
    .SetDimensions(20, 100, 960, 48)
    .AddButton("new",   "", "media/icons/new-icon.png",   [](){ /* ... */ })
    .AddButton("open",  "", "media/icons/open-icon.png",  [](){ /* ... */ })
    .AddSeparator()
    .AddStretch(1.0f)
    .AddLabel("status", "Ready")
    .Build();
```

## Preset Factories

```cpp
namespace ToolbarPresets {
    std::shared_ptr<UltraCanvasToolbar> CreateStandardToolbar(const std::string& id = "Toolbar");
    std::shared_ptr<UltraCanvasToolbar> CreateDockStyleToolbar(const std::string& id = "Dock");
    std::shared_ptr<UltraCanvasToolbar> CreateRibbonToolbar(const std::string& id = "Ribbon");
    std::shared_ptr<UltraCanvasToolbar> CreateSidebarToolbar(const std::string& id = "Sidebar");
    std::shared_ptr<UltraCanvasToolbar> CreateStatusBar(const std::string& id = "StatusBar");
}
```

## Usage Examples

### Standard Horizontal Toolbar (Builder)

```cpp
auto standardToolbar = UltraCanvasToolbarBuilder("StandardToolbar")
    .SetOrientation(ToolbarOrientation::Horizontal)
    .SetAppearance(ToolbarAppearance::Default())
    .SetDimensions(20, 100, 960, 48)
    .AddButton("new",   "", "media/icons/new-icon.png",
               [](){ std::cerr << "New clicked"   << std::endl; })
    .AddButton("open",  "", "media/icons/open-icon.png",
               [](){ std::cerr << "Open clicked"  << std::endl; })
    .AddButton("save",  "", "media/icons/save-icon.png",
               [](){ std::cerr << "Save clicked"  << std::endl; })
    .AddSeparator()
    .AddButton("cut",   "", "media/icons/cut-icon.png",   [](){})
    .AddButton("copy",  "", "media/icons/copy-icon.png",  [](){})
    .AddButton("paste", "", "media/icons/paste-icon.png", [](){})
    .AddSeparator()
    .AddStretch(1.0f)             // Pushes status label to the right
    .AddLabel("status", "Ready")
    .Build();
container->AddChild(standardToolbar);
```

### Toolbar with Dropdowns and Toggles

```cpp
auto dropdownToolbar = std::make_shared<UltraCanvasToolbar>(
    "DropdownToolbar", 20, 200, 960, 48);
dropdownToolbar->SetOrientation(ToolbarOrientation::Horizontal);
dropdownToolbar->SetAppearance(ToolbarAppearance::Default());

dropdownToolbar->AddButton("undo", "", "media/icons/undo-icon.png",
                           [](){ std::cerr << "Undo" << std::endl; });
dropdownToolbar->AddButton("redo", "", "media/icons/redo-icon.png",
                           [](){ std::cerr << "Redo" << std::endl; });
dropdownToolbar->AddSeparator();

std::vector<std::string> fonts = {
    "Arial", "Times New Roman", "Courier New", "Verdana", "Georgia"
};
dropdownToolbar->AddDropdownButton("font", "Arial", fonts,
    [](const std::string& selected) {
        std::cerr << "Font selected: " << selected << std::endl;
    });

dropdownToolbar->AddSpacer(10);

std::vector<std::string> sizes = {"8", "10", "12", "14", "16", "18", "20", "24"};
dropdownToolbar->AddDropdownButton("size", "12", sizes,
    [](const std::string& selected) {
        std::cerr << "Size selected: " << selected << std::endl;
    });

dropdownToolbar->AddSeparator();

dropdownToolbar->AddToggleButton("bold", "B", "", [](bool checked) {
    std::cerr << "Bold: " << (checked ? "ON" : "OFF") << std::endl;
});
dropdownToolbar->AddToggleButton("italic", "I", "", [](bool checked) {
    std::cerr << "Italic: " << (checked ? "ON" : "OFF") << std::endl;
});
dropdownToolbar->AddToggleButton("underline", "U", "", [](bool checked) {
    std::cerr << "Underline: " << (checked ? "ON" : "OFF") << std::endl;
});
```

### Flat Style Toolbar

```cpp
auto flatToolbar = UltraCanvasToolbarBuilder("FlatToolbar")
    .SetOrientation(ToolbarOrientation::Horizontal)
    .SetAppearance(ToolbarAppearance::Flat())
    .SetDimensions(20, 300, 960, 48)
    .AddButton("home",     "", "media/icons/home-user.svg",     [](){})
    .AddButton("profile",  "", "media/icons/profile-icon.png",  [](){})
    .AddButton("settings", "", "media/icons/settings.png",      [](){})
    .AddStretch(1.0f)
    .AddButton("notifications", "", "media/icons/bell-icon.png",     [](){})
    .AddButton("messages",      "", "media/icons/envelope-icon.png", [](){})
    .Build();
```

### Vertical Sidebar Toolbar

```cpp
auto sidebarContainer = std::make_shared<UltraCanvasContainer>(
    "SidebarDemo", 20, 400, 960, 240);
sidebarContainer->SetBackgroundColor(Color(245, 245, 245, 255));
sidebarContainer->SetBorders(1, Color(220, 220, 220, 255));

auto verticalToolbar = UltraCanvasToolbarBuilder("VerticalToolbar")
    .SetOrientation(ToolbarOrientation::Vertical)
    .SetAppearance(ToolbarAppearance::Sidebar())
    .SetDimensions(10, 10, 50, 220)
    .AddButton("dashboard", "📊", "", [](){ /* ... */ })
    .AddButton("files",     "📁", "", [](){ /* ... */ })
    .AddButton("users",     "👥", "", [](){ /* ... */ })
    .AddSeparator()
    .AddButton("analytics", "📈", "", [](){ /* ... */ })
    .AddButton("reports",   "📋", "", [](){ /* ... */ })
    .Build();

sidebarContainer->AddChild(verticalToolbar);
```

### Ribbon-Style Toolbar (Grouped)

`AddLabel(...)` followed by buttons and `AddSpacer(...)` creates labeled groups that read like a Microsoft Office ribbon.

```cpp
auto ribbonToolbar = UltraCanvasToolbarBuilder("RibbonToolbar")
    .SetOrientation(ToolbarOrientation::Horizontal)
    .SetAppearance(ToolbarAppearance::Ribbon())
    .SetDimensions(20, 700, 960, 58)

    .AddLabel("clipboard", "Clipboard")
    .AddSpacer(5)
    .AddButton("cut",   "", "media/icons/cut-icon.png",   [](){})
    .AddButton("copy",  "", "media/icons/copy-icon.png",  [](){})
    .AddButton("paste", "", "media/icons/paste-icon.png", [](){})
    .AddSpacer(20)

    .AddLabel("format", "Format")
    .AddSpacer(5)
    .AddButton("bold",      "B", "", [](){})
    .AddButton("italic",    "I", "", [](){})
    .AddButton("underline", "U", "", [](){})
    .AddSpacer(20)

    .AddLabel("insert", "Insert")
    .AddSpacer(5)
    .AddButton("image", "", "media/icons/image-icon.png", [](){})
    .AddButton("table", "", "media/icons/table-icon.png", [](){})
    .AddButton("chart", "", "media/icons/chart-icon.png", [](){})
    .Build();
```

### Badges and Reordering — a Taskbar

```cpp
auto running = std::make_shared<UltraCanvasToolbar>("Running", 0, 0, 0, 0);
running->SetOrientation(ToolbarOrientation::Vertical);
running->SetOverflowMode(ToolbarOverflowMode::Scroll);   // wheel-scrolls when full, chevrons at the edges
running->EnableItemReordering(true);                     // drag to reorder
running->onItemReordered = [](int from, int to) { /* remember the order */ };

auto mail = running->AddButton("mail", "", "media/icons/desktop/mail.svg", [](){});
mail->SetTooltip("Email");
running->SetItemBadgeCount("mail", 14, Color(90, 90, 90, 255));   // a grey "14" pill
running->SetItemBadgeDot("webcam", Color(220, 30, 30, 255));      // a red dot: on
running->ClearItemBadge("webcam");                                // off again
```

## Implementation Notes

- Use `UltraCanvasToolbarBuilder` for fluent construction; for one-off items, the convenience methods on the toolbar itself are equivalent.
- `AddSpacer(size)` inserts a fixed-width spacer; `AddStretch(weight)` inserts a flexible spacer that consumes remaining space.
- `AddSeparator()` adds a thin visual divider that adapts to the toolbar's orientation.
- Horizontal and vertical orientations are fully supported by all styles.
- Built-in styles: `Standard`, `Flat`, `Docked` (macOS dock), `Ribbon`, `Sidebar`, `StatusBar`.

## See Also

- [UltraCanvasButton](UltraCanvasButtonExamples.md) - Building block for toolbar buttons
- [UltraCanvasToolGroupButton](UltraCanvasToolGroupButton.md) - Several tools in one slot, with a fold-out bar (`AddToolGroup`)
- [Toolbar Layout](UltraCanvasToolbarLayout.md) - A toolbar built from groups of commands, kept in the settings (`MaterializeToolbar`)
- [UltraCanvasMenu](UltraCanvasMenuExamples.md) - Used internally for dropdown buttons and overflow menus
- [UltraCanvasContainer](../../UltraCanvas/include/UltraCanvasContainer.h) - Base container class
- [UltraCanvasLayoutExamples](UltraCanvasLayoutExamples.md) - Layout managers used internally
- [UltraCanvasSegmentedControl](UltraCanvasSegmentedControlExamples.md) - Alternative for grouped toggle choices

# UltraCanvasBreadcrumb Documentation

## Contents

- [Overview](#overview)
- [Features](#features)
- [Header Include](#header-include)
- [Class Reference](#class-reference)
  - [Constructor](#constructor)
  - [Factory Function](#factory-function)
  - [BreadcrumbItem Structure](#breadcrumbitem-structure)
  - [Item Management](#item-management)
  - [Path Helpers](#path-helpers)
  - [Folder Path Mechanism](#folder-path-mechanism)
  - [Dropdowns](#dropdowns)
  - [Current Item](#current-item)
  - [Style Configuration](#style-configuration)
  - [Hover, Press and Readability](#hover-press-and-readability)
- [Enumerations](#enumerations)
  - [BreadcrumbSeparatorStyle](#breadcrumbseparatorstyle)
  - [BreadcrumbOverflowMode](#breadcrumboverflowmode)
  - [BreadcrumbItemStyle](#breadcrumbitemstyle)
- [Style Presets](#style-presets)
- [Following the theme](#following-the-theme)
- [Events and Callbacks](#events-and-callbacks)
- [Builder Pattern](#builder-pattern)
- [Usage Examples](#usage-examples)
  - [Default Breadcrumb](#default-breadcrumb)
  - [Style Presets](#style-presets-1)
  - [Building a Breadcrumb from a Path String](#building-a-breadcrumb-from-a-path-string)
  - [Iterating Separator Styles](#iterating-separator-styles)
  - [Item with Dropdown Menu](#item-with-dropdown-menu)
  - [Items with Icons](#items-with-icons)
  - [Live Navigation (Truncate Path on Click)](#live-navigation-truncate-path-on-click)
  - [Overflow: Collapse Middle Items](#overflow-collapse-middle-items)
  - [Overflow: Ellipsize per-item Text](#overflow-ellipsize-per-item-text)
  - [Overflow: ShrinkText](#overflow-shrinktext)
  - [Custom Rounded Strip Style](#custom-rounded-strip-style)
- [See Also](#see-also)

## Overview

**UltraCanvasBreadcrumb** is a hierarchical navigation control that renders a path of clickable segments separated by configurable separators. It supports per-item icons, per-item dropdown menus, several built-in style presets, and four different overflow strategies (clip, collapse, ellipsize, shrink-text) for narrow containers.

**Version:** 1.1.0 - `BreadcrumbStyle::FromTheme`, `ApplyTheme`: the breadcrumb follows the theme
**Header:** `include/UltraCanvasBreadcrumb.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasUIElement`

## Features

- **Path-based API**: Build a breadcrumb from a string with `SetPath`
- **Item-based API**: Add individual items with icons, dropdowns, and per-item callbacks
- **Multiple Separator Styles**: Chevron, slash, arrow, bullet, pipe, dot, custom text/icon
- **Item Styles**: Plain, Pill, Underline, and Tab rendering
- **Overflow Handling**: Collapse middle items into a `...` menu, ellipsize text, or shrink
- **Style Presets**: Default, Compact, Pills, FileExplorer, WebDocs
- **Builder Pattern**: Fluent `BreadcrumbBuilder` interface
- **Navigation Helpers**: `RemoveItemsAfter` for "click to navigate up" patterns

## Header Include

```cpp
#include "UltraCanvasBreadcrumb.h"
```

## Class Reference

### Constructor

```cpp
UltraCanvasBreadcrumb(const std::string& identifier,
                      float x, float y, float w, float h);
UltraCanvasBreadcrumb(const std::string& identifier, float w, float h);   // position -1, -1
explicit UltraCanvasBreadcrumb(const std::string& identifier = "");       // size -1, -1 (layout decides)
```

### Factory Function

```cpp
std::shared_ptr<UltraCanvasBreadcrumb> CreateBreadcrumb(
    const std::string& identifier,
    float x, float y, float w = 400, float h = 28);
```

### BreadcrumbItem Structure

```cpp
struct BreadcrumbItem {
    std::string id;                                  // Optional unique identifier
    std::string text;                                // Display text
    std::shared_ptr<UCImage> icon;                   // Optional leading icon
    std::string tooltip;
    bool clickable    = true;
    bool hasDropdown  = false;
    std::vector<MenuItemData> dropdownItems;
    std::function<std::vector<MenuItemData>()> dropdownItemsProvider; // Lazy
    std::function<bool()> dropdownAvailableProvider;  // "is there anything in it?" probe
    bool sortDropdownItems = false;                   // sort entries by label (case-insensitive)
    std::function<void()> onClick;
    std::function<std::vector<MenuItemData>()> contextMenuProvider;   // right-click menu; empty: none
    void* userData    = nullptr;

    // Static helpers
    static BreadcrumbItem WithIcon(const std::string& text, const std::string& iconPath);
    static BreadcrumbItem IconOnly(const std::string& iconPath, const std::string& tooltip = "");
    static BreadcrumbItem WithDropdown(const std::string& text,
                                       const std::vector<MenuItemData>& items);
};
```

### Item Management

```cpp
void AddItem(const BreadcrumbItem& item);
void AddItem(const std::string& text);
void AddItem(const std::string& text, std::function<void()> onClick);
void InsertItem(int index, const BreadcrumbItem& item);
bool RemoveItem(int index);
bool RemoveItemById(const std::string& id);
void RemoveItemsAfter(int index);    // Useful for "navigate up"
void Clear();

size_t GetItemCount() const;
bool   IsEmpty() const;
BreadcrumbItem*       GetItem(int index);
const BreadcrumbItem* GetItem(int index) const;
BreadcrumbItem*       GetItemById(const std::string& id);
int                   GetItemIndexById(const std::string& id) const;
const std::vector<BreadcrumbItem>& GetItems() const;
```

### Path Helpers

```cpp
// Splits a path by `separator` and creates one item per non-empty segment.
void SetPath(const std::string& path, char separator = '/');

// Joins item texts using `separator`.
std::string GetPath(char separator = '/') const;

void SetItems(std::vector<BreadcrumbItem> newItems);
```

### Folder Path Mechanism

`SetPath()` above only splits a string. For a real folder path — the one the
filer and the media viewer show — use the shared builder, which produces a
navigable strip instead of plain labels:

```cpp
// The drive roots / mounted volumes offered by the "Computer" node: the mounted
// letters on Windows (read from the mount table with GetLogicalDrives, so empty
// optical drives and disconnected network mappings are never touched), "/" plus
// the /media, /mnt and /Volumes entries elsewhere.
std::vector<std::string> ListDriveRoots();

struct FolderBreadcrumbOptions {
    bool showComputerItem = true;            // leading node listing all drives
    std::string computerLabel;               // empty: "Computer" in the language shown
    bool subFolderDropdowns = true;          // per-segment dropdown of that folder's sub-folders
    // What a click on the "Computer" node itself does. Unset, it navigates to
    // the drive root of the shown path; a host with a page of its own for the
    // machine (UltraFiler's Computer page) opens that instead. The node's
    // dropdown lists the drives either way.
    std::function<void()> onComputerClick;
    // What a drive or mounted volume is called on the strip - its own node and
    // its entry in the "Computer" node's list - given its root. Unset, or an
    // empty answer, keeps the drive letter ("D:") or the root path. Called on
    // the UI thread, so answer from names already read (ReadVolumeName, off
    // the UI thread), never by asking the disk.
    std::function<std::string(const std::string& root)> driveLabel;
    // The right-click menu of a node, given the folder a click on it goes to.
    // Unset: no menu. A "Computer" node with an onComputerClick has none.
    std::function<std::vector<MenuItemData>(const std::string& folder)> folderMenu;
};

// The ready-made right-click menu of a folder: Open folder, Copy path. With
// `selectedFile`, a file in it, Open folder shows that file selected.
std::vector<MenuItemData> FolderPathMenu(const std::string& folder, UltraCanvasBreadcrumb* crumb,
                                         const std::string& selectedFile = {});

// Rebuilds `crumb` as the path of `folderPath`: an optional "Computer" node, the
// drive / root node, then one node per folder — the path separator is never a
// node of its own. Clicking a node, or picking an entry from a dropdown, calls
// `onNavigate` with that folder.
void BuildFolderBreadcrumb(UltraCanvasBreadcrumb* crumb,
                           const std::string& folderPath,
                           std::function<void(const std::string&)> onNavigate,
                           const FolderBreadcrumbOptions& options = FolderBreadcrumbOptions());
```

Every node drops down its own sub-folders: `Computer` lists the drives, the
drive node the folders of that drive, and each folder node the folders inside
it — so the path can be extended one level straight from the strip. Entries are
sorted alphabetically, case-insensitively. **A folder without sub-folders shows
no dropdown chevron at all**, so the strip never offers a menu that would come
up empty.

Every list — including the drive list of the `Computer` node — is filled lazily
when that menu opens; while the strip is laid out, each segment only asks
whether it holds a *first* sub-folder (that is what decides the chevron), and
the answer is cached per item, so rebuilding the strip on each navigation (the
pattern below) stays cheap. Call `RefreshDropdownAvailability()` after the
folders under a visible path have changed to have the chevrons re-evaluated.

```cpp
// Keep a filer and its path strip in sync.
filer->onPathChanged = [crumb, filer](const std::string& path) {
    BuildFolderBreadcrumb(crumb, path,
                          [filer](const std::string& folder) { filer->SetPath(folder); });
};
```

A file manager that has the volumes' own names names its drives by them:

```cpp
std::map<std::string, std::string> volumeNames;   // "D:\\" -> "My Passport Ultra (D:)", filled off the UI thread

FolderBreadcrumbOptions options;
options.driveLabel = [&volumeNames](const std::string& root) {
    auto it = volumeNames.find(root);
    return it != volumeNames.end() ? it->second : std::string();
};
BuildFolderBreadcrumb(crumb, path, onNavigate, options);
```

`folderMenu` gives every node a right-click menu for its folder; beside the
nodes, and on the `...` of a collapsed path, it is the folder shown.
`FolderPathMenu` is that menu ready made, as the media viewer and the file
dialog have it: *Open folder*, in the system's file manager (left out where
there is none: the browser, Android, iOS), and *Copy path*. The media viewer
passes the file it shows, so the file manager opens with it selected. A file manager
gives its own instead - UltraFiler's *Open folder* opens the folder in its
window, with *Open in new tab* beside it.

```cpp
FolderBreadcrumbOptions options;
options.folderMenu = [crumb](const std::string& folder) { return FolderPathMenu(folder, crumb); };
BuildFolderBreadcrumb(crumb, path, onNavigate, options);
```

Pair it with `BreadcrumbOverflowMode::Collapse` (plus `keepFirstItemOnCollapse`
and `minVisibleAfterCollapse`) so a deep path collapses its middle into a `...`
menu rather than running past the strip.

### Dropdowns

Only one dropdown is ever open at a time — an item's dropdown or the overflow
(`...`) menu. Opening one closes whichever was open before, clicking the same
chevron again toggles it shut, clicking any segment label closes it, and so
does any change to the item list (the open menu belongs to the path it was
opened from). The menu is also closed if the breadcrumb itself is destroyed.

```cpp
bool IsDropdownOpen() const;
// Item index of the open dropdown; -1 when nothing is open or the open menu
// is the overflow menu.
int  GetOpenDropdownItemIndex() const;
void CloseDropdown();
// Does this item currently show a dropdown control at all?
bool ItemShowsDropdown(const BreadcrumbItem& item) const;
// Forget every cached dropdownAvailableProvider answer and re-lay out.
void RefreshDropdownAvailability();
```

**An item whose list is empty shows no chevron.** `hasDropdown` alone is not
enough: an item needs entries behind it, either in `dropdownItems` or from
`dropdownItemsProvider`. A lazily filled list is asked about through the
optional `dropdownAvailableProvider` — a cheap "is there a first entry?" probe
that must not build the whole list; it is consulted once per item and cached
(`RefreshDropdownAvailability()` clears the cache). Without a probe a lazy
provider is assumed to have entries; if it then comes back empty, the menu is
not opened and the chevron disappears.

Set `sortDropdownItems` on an item to have its entries sorted by label
(case-insensitive) before the menu opens — for lists gathered from elsewhere,
such as the folders of a directory. A hand-written menu keeps its own order.

**What opens the dropdown** is a zone at the trailing end of the item that
runs from the top to the bottom of the breadcrumb (its padding and border
included), not the 6px chevron glyph: the chevron, the gap in front of it and
the item's trailing padding, widened to at least
`BreadcrumbStyle::dropdownHitAreaMinWidth` (24px by default) and — in the
`Arrow` / `Parallelogram` item styles — extended over the tip drawn past the
segment's right edge, so the whole arrow head is clickable. The zone never
takes more than the trailing half of an item, so the label always keeps a
clickable area of its own.

The pointer says which parts open a menu: the dropdown zone — and the whole
overflow (`...`) item, which opens from anywhere on it, also top to bottom —
shows the menu cursor (`UCMouseCursor::ContextMenu`, the same one the dropdown
widget's button uses: an arrow with a small menu beside it - the system's own
context-menu pointer on macOS, drawn from `media/lib/cursor/context-menu.svg`
elsewhere), the rest of the strip shows the item cursor. Both are style
fields:

```cpp
BreadcrumbStyle s = bc->GetStyle();
s.itemCursor     = UCMouseCursor::Hand;         // default
s.dropdownCursor = UCMouseCursor::ContextMenu;  // default
bc->SetStyle(s);
```

### Current Item

```cpp
void SetCurrentIndex(int index);    // Defaults to last item
int  GetCurrentIndex() const;
```

### Style Configuration

```cpp
void SetStyle(const BreadcrumbStyle& newStyle);
const BreadcrumbStyle& GetStyle() const;
BreadcrumbStyle& GetStyle();

void SetSeparatorStyle(BreadcrumbSeparatorStyle s);
void SetCustomSeparatorText(const std::string& text);
void SetCustomSeparatorIcon(const std::string& iconPath);
void SetItemStyle(BreadcrumbItemStyle s);
void SetOverflowMode(BreadcrumbOverflowMode mode);
void SetFont(const std::string& family, float size,
             FontWeight weight = FontWeight::Normal);
void SetMaxItemTextWidth(int maxWidth);
```

### Hover, Press and Readability

The current item keeps its emphasis text colour through hover and press: those
states move its *background* instead. The generic `itemHoverBackgroundColor` /
`itemPressedBackgroundColor` are cut for the muted resting background, and
handing them the current item — which usually carries a saturated fill and a
white label — is what used to leave that label unreadable. By default the
feedback is derived from `currentItemBackgroundColor` itself, tinted towards
the other end of the luminance scale (a dark fill lightens, a light one
darkens); set the colours explicitly to override:

```cpp
BreadcrumbStyle s = bc->GetStyle();
s.currentItemHoverBackgroundColor   = Color(30, 140, 230, 255);  // 0 alpha = derive
s.currentItemPressedBackgroundColor = Color(0,  100, 190, 255);
// Readability guard: a label that cannot be made out against its own opaque
// background is redrawn black or white. The value is a WCAG contrast ratio
// (1..21); 0 switches the guard off.
s.minTextContrastRatio = 2.2f;                                   // default
bc->SetStyle(s);
```

## Enumerations

### BreadcrumbSeparatorStyle

```cpp
enum class BreadcrumbSeparatorStyle {
    Chevron,        // Drawn ">" shape (vector path)
    ChevronDouble,  // Drawn ">>" shape
    Slash,          // "/"
    BackSlash,      // "\"
    GreaterThan,    // ">"
    Arrow,          // "->"
    Bullet,         // "*"
    Pipe,           // "|"
    Dot,            // "."
    NoSeparator,
    CustomText,     // Use customSeparatorText
    CustomIcon      // Use customSeparatorIcon
};
```

### BreadcrumbOverflowMode

```cpp
enum class BreadcrumbOverflowMode {
    Clip,        // Clip whatever doesn't fit
    Collapse,    // Hide middle items behind a "..." menu
    Ellipsize,   // Trim per-item text
    ShrinkText   // Reduce maxTextWidth until everything fits
};
```

### BreadcrumbItemStyle

```cpp
enum class BreadcrumbItemStyle {
    Plain,         // Text only, background on hover
    Pill,          // Rounded background
    Underline,     // Underline on hover
    Tab,           // Tab-like with bottom border
    Arrow,         // Interlocking right-pointing arrow segments ("steps")
    Parallelogram  // Interlocking slanted segments
};
```

## Style Presets

```cpp
BreadcrumbStyle::Default();
BreadcrumbStyle::Compact();
BreadcrumbStyle::Pills();
BreadcrumbStyle::FileExplorer();
BreadcrumbStyle::WebDocs();
BreadcrumbStyle::Arrow();          // interlocking arrow segments
BreadcrumbStyle::Parallelogram();  // interlocking slanted segments
BreadcrumbStyle::Steps();          // Arrow segments + round numbered indicators
```

## Following the theme

`BreadcrumbStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's shape (the item and separator
styles, paddings, sizes, flags): a filled strip takes the panel with a
hairline, a transparent one stays so; the items in muted ink, the accent
hovered, ink for the current one on the soft accent when it is filled, the
hover and pressed fills, faint ink disabled and for the separator, the
level badge in the accent with text on it, the interface font at the body
size. Under the theme policy a new breadcrumb follows the theme by itself
(`ApplyTheme`); a `SetStyle` by hand stops that, `SetFollowTheme(true)`
after it keeps both.

```cpp
auto trail = std::make_shared<UltraCanvasBreadcrumb>("trail", 400, 28);
trail->SetStyle(BreadcrumbStyle::FromTheme(UltraCanvasTheme::Current(), BreadcrumbStyle::Pills()));   // the roles over the Pills shape
trail->SetFollowTheme(true);
```

## Events and Callbacks

```cpp
// Fired when a non-current item is clicked. `index` is the item's position.
std::function<void(int index, const BreadcrumbItem& item)> onItemClicked;

// Fired when an item's dropdown zone is clicked.
std::function<void(int index, const BreadcrumbItem& item)> onItemDropdown;

// Fired when the overflow ("...") menu is opened.
std::function<void()> onOverflowOpened;

// Fired when the path changes via SetPath / Add / Remove / Clear.
std::function<void()> onPathChanged;
```

Each `BreadcrumbItem` also carries its own `onClick` callback, which fires alongside the breadcrumb-level `onItemClicked`.

## Builder Pattern

```cpp
auto bc = BreadcrumbBuilder("MyBC", 10, 10, 600, 30)
    .SetStyle(BreadcrumbStyle::Pills())
    .AddItem("Home")
    .AddItem("Projects")
    .AddItem("UltraCanvas")
    .OnItemClicked([](int i, const BreadcrumbItem& item) {
        std::cerr << "clicked " << item.text << std::endl;
    })
    .Build();
```

## Usage Examples

### Default Breadcrumb

```cpp
auto bcDefault = CreateBreadcrumb("bc_default", 380, 90, 580, 30);
bcDefault->AddItem("Home");
bcDefault->AddItem("Documents");
bcDefault->AddItem("Projects");
bcDefault->AddItem("UltraCanvas");
bcDefault->onItemClicked = [](int idx, const BreadcrumbItem& item) {
    std::cerr << "Clicked '" << item.text << "' (index " << idx << ")" << std::endl;
};
container->AddChild(bcDefault);
```

### Style Presets

```cpp
// Compact (smaller font, tighter padding)
auto bcCompact = CreateBreadcrumb("bc_compact", 380, 150, 580, 24);
bcCompact->SetStyle(BreadcrumbStyle::Compact());
bcCompact->AddItem("Home");
bcCompact->AddItem("Documents");
bcCompact->AddItem("Projects");

// Pills (rounded backgrounds, no separators)
auto bcPills = CreateBreadcrumb("bc_pills", 380, 210, 580, 32);
bcPills->SetStyle(BreadcrumbStyle::Pills());
bcPills->AddItem("Dashboard");
bcPills->AddItem("Reports");
bcPills->AddItem("Q4 2025");
bcPills->AddItem("Summary");

// Web docs (slash separators, underline-on-hover)
auto bcWeb = CreateBreadcrumb("bc_web", 380, 330, 580, 26);
bcWeb->SetStyle(BreadcrumbStyle::WebDocs());
bcWeb->AddItem("Docs");
bcWeb->AddItem("Guides");
bcWeb->AddItem("UI Components");
bcWeb->AddItem("Breadcrumb");
```

### Building a Breadcrumb from a Path String

```cpp
auto bcExplorer = CreateBreadcrumb("bc_explorer", 380, 270, 580, 28);
bcExplorer->SetStyle(BreadcrumbStyle::FileExplorer());
bcExplorer->SetPath("/usr/local/share/applications", '/');
```

### Iterating Separator Styles

```cpp
struct SepEntry {
    BreadcrumbSeparatorStyle style;
    const char* label;
};
const SepEntry sepEntries[] = {
    {BreadcrumbSeparatorStyle::Chevron,       "Chevron"},
    {BreadcrumbSeparatorStyle::ChevronDouble, "ChevronDouble"},
    {BreadcrumbSeparatorStyle::Slash,         "Slash"},
    {BreadcrumbSeparatorStyle::GreaterThan,   "GreaterThan"},
    {BreadcrumbSeparatorStyle::Arrow,         "Arrow"},
    {BreadcrumbSeparatorStyle::Bullet,        "Bullet"},
    {BreadcrumbSeparatorStyle::Pipe,          "Pipe"},
    {BreadcrumbSeparatorStyle::Dot,           "Dot"},
};

int y = 500;
for (const auto& entry : sepEntries) {
    auto bc = CreateBreadcrumb(std::string("bc_sep_") + entry.label,
                               490, y, 470, 26);
    bc->SetSeparatorStyle(entry.style);
    bc->AddItem("Alpha");
    bc->AddItem("Beta");
    bc->AddItem("Gamma");
    bc->AddItem("Delta");
    container->AddChild(bc);
    y += 30;
}
```

### Item with Dropdown Menu

```cpp
auto bcDropdown = CreateBreadcrumb("bc_dropdown", 380, 760, 580, 30);
bcDropdown->AddItem("Workspace");

std::vector<MenuItemData> projectsMenu = {
    MenuItemData::Action("Open UltraCanvas", []() { /* ... */ }),
    MenuItemData::Action("Open DemoApp",     []() { /* ... */ }),
    MenuItemData::Action("Open Texter",      []() { /* ... */ }),
    MenuItemData::Separator(),
    MenuItemData::Action("New project...",   []() { /* ... */ }),
};

bcDropdown->AddItem(BreadcrumbItem::WithDropdown("Projects", projectsMenu));
bcDropdown->AddItem("UltraCanvas");
bcDropdown->AddItem("Source");

bcDropdown->onItemDropdown = [](int idx, const BreadcrumbItem& item) {
    std::cerr << "Dropdown chevron clicked on '" << item.text << "'" << std::endl;
};
```

### Items with Icons

```cpp
const std::string iconsRoot = "media/icons/";

auto bcIcons = CreateBreadcrumb("bc_icons", 380, 820, 580, 30);
bcIcons->AddItem(BreadcrumbItem::IconOnly(iconsRoot + "home-user.svg", "Home"));
bcIcons->AddItem(BreadcrumbItem::WithIcon("Documents", iconsRoot + "folder.png"));
bcIcons->AddItem(BreadcrumbItem::WithIcon("Projects",  iconsRoot + "folder.png"));
bcIcons->AddItem(BreadcrumbItem::WithIcon("Report.txt", iconsRoot + "document.png"));
```

### Live Navigation (Truncate Path on Click)

`RemoveItemsAfter(index)` is the idiomatic way to implement "click an ancestor to navigate up":

```cpp
const std::string initialPath = "/home/user/projects/ultracanvas/Apps/DemoApp";
auto bcNav = CreateBreadcrumb("bc_nav", 380, 880, 490, 30);
bcNav->SetPath(initialPath, '/');

// Capture by weak_ptr to avoid creating reference cycles.
std::weak_ptr<UltraCanvasBreadcrumb> bcNavWeak = bcNav;

bcNav->onItemClicked = [bcNavWeak](int idx, const BreadcrumbItem& item) {
    auto bc = bcNavWeak.lock();
    if (!bc) return;
    bc->RemoveItemsAfter(idx);                  // Truncate
    std::cerr << "New path: " << bc->GetPath('/') << std::endl;
};
```

### Overflow: Collapse Middle Items

When the breadcrumb is too narrow for all items, middle items are folded into an "..." menu.

```cpp
auto bcCollapse = CreateBreadcrumb("bc_collapse", 380, 940, 360, 30);
bcCollapse->SetOverflowMode(BreadcrumbOverflowMode::Collapse);
bcCollapse->AddItem("Root");
bcCollapse->AddItem("Engineering");
bcCollapse->AddItem("Frameworks");
bcCollapse->AddItem("Graphics");
bcCollapse->AddItem("2D");
bcCollapse->AddItem("Cairo");
bcCollapse->AddItem("Renderers");
bcCollapse->AddItem("Linux");
bcCollapse->AddItem("X11");

bcCollapse->onOverflowOpened = []() {
    std::cerr << "Overflow menu opened" << std::endl;
};
```

### Overflow: Ellipsize per-item Text

```cpp
auto bcEllipsize = CreateBreadcrumb("bc_ellipsize", 380, 1000, 580, 30);
bcEllipsize->SetOverflowMode(BreadcrumbOverflowMode::Ellipsize);
bcEllipsize->SetMaxItemTextWidth(60);
bcEllipsize->AddItem("A Very Long Workspace Name");
bcEllipsize->AddItem("Quarterly Financial Reports");
bcEllipsize->AddItem("Department of Cross-Platform Engineering");
bcEllipsize->AddItem("Final Approved Version 2025-Q4");
```

### Overflow: ShrinkText

```cpp
auto bcShrink = CreateBreadcrumb("bc_shrink", 380, 1060, 420, 30);
bcShrink->SetOverflowMode(BreadcrumbOverflowMode::ShrinkText);
bcShrink->AddItem("Customers");
bcShrink->AddItem("Acme Corporation");
bcShrink->AddItem("North America Division");
bcShrink->AddItem("Quarterly Reports");
bcShrink->AddItem("2026 Q2 Final");
```

### Custom Rounded Strip Style

```cpp
auto bcStrip = CreateBreadcrumb("bc_strip", 380, 1120, 420, 32);

BreadcrumbStyle stripStyle = BreadcrumbStyle::Default();
stripStyle.backgroundColor       = Color(243, 243, 243, 255);
stripStyle.cornerRadius          = 4.0f;
stripStyle.separatorStyle        = BreadcrumbSeparatorStyle::Chevron;
stripStyle.separatorColor        = Color(140, 140, 140, 255);
stripStyle.itemTextColor         = Color(60, 60, 60, 255);
stripStyle.currentItemTextColor  = stripStyle.itemTextColor;
stripStyle.currentItemBold       = false;
stripStyle.currentItemClickable  = true;
stripStyle.itemPaddingHorizontal = 10;
stripStyle.separatorSpacing      = 8;

bcStrip->SetStyle(stripStyle);
bcStrip->AddItem("PlantUML");
bcStrip->AddItem("Language specification");
bcStrip->AddItem("Yaml Diagram");
```

## See Also

- [UltraCanvasMenu](UltraCanvasMenuExamples.md) - Used internally for dropdown and overflow menus
- [UltraCanvasButton](UltraCanvasButtonExamples.md) - For "back" / "up" navigation buttons
- [UltraCanvasLabel](UltraCanvasLabelExamples.md) - Companion text element
- [UltraCanvasContainer](../../UltraCanvas/include/UltraCanvasContainer.h) - Hosting container

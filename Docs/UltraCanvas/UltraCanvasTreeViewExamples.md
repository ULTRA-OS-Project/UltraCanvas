# UltraCanvasTreeView Documentation

<!-- doc-check: void ShowPage(const std::string& pageId); void OpenItem(TreeNode* node); void LoadChildrenFromDisk(TreeNode* node); void ShowContextMenu(TreeNode* node, const UCEvent& event); void StartFetch(const std::string& nodeId); std::shared_ptr<UltraCanvasSplitPane> splitPane; Point2Di dropPoint; -->

## Contents

- [Overview](#overview)
- [Features](#features)
  - [Core Capabilities](#core-capabilities)
- [Class Architecture](#class-architecture)
  - [Main Classes](#main-classes)
- [Data Structures](#data-structures)
  - [Enumerations](#enumerations)
  - [TreeNodeIcon Structure](#treenodeicon-structure)
  - [TreeNodeData Structure](#treenodedata-structure)
  - [Columnar Layout: `UltraCanvasColumnsTreeView`](#columnar-layout-ultracanvascolumnstreeview)
  - [Sorting Modes](#sorting-modes)
- [API Reference](#api-reference)
  - [Constructor](#constructor)
  - [Tree Structure Management](#tree-structure-management)
  - [Rebuilding the Rows in Place](#rebuilding-the-rows-in-place)
  - [Selection Management](#selection-management)
  - [Expansion Management](#expansion-management)
  - [Filtering](#filtering)
  - [Visual Properties](#visual-properties)
  - [Check Flags (Checkable Nodes)](#check-flags-checkable-nodes)
  - [Scroll-to-Top and Scroll-to-Selection Buttons](#scroll-to-top-and-scroll-to-selection-buttons)
  - [Measuring the Tree](#measuring-the-tree)
  - [Color Properties](#color-properties)
  - [Following the theme](#following-the-theme)
  - [Event Callbacks](#event-callbacks)
- [Usage Examples](#usage-examples)
  - [Basic Tree Creation](#basic-tree-creation)
  - [File Explorer Example](#file-explorer-example)
  - [Event Handling](#event-handling)
  - [Rows still loading](#rows-still-loading)
  - [Dimmed rows](#dimmed-rows)
  - [Using TreeViewBuilder](#using-treeviewbuilder)
- [Keyboard Navigation](#keyboard-navigation)
- [Mouse Interaction](#mouse-interaction)
  - [Click Behaviors](#click-behaviors)
  - [Expand/Collapse Button](#expandcollapse-button)
  - [Check Flag](#check-flag)
  - [Dragging Rows](#dragging-rows)
  - [Scrolling](#scrolling)
- [Rendering Details](#rendering-details)
  - [Visual Elements](#visual-elements)
  - [Performance Optimizations](#performance-optimizations)
- [TreeNode Class Methods](#treenode-class-methods)
- [Default Values](#default-values)
- [Platform Integration](#platform-integration)
- [Best Practices](#best-practices)
- [Known Limitations](#known-limitations)
- [Version History](#version-history)
- [See Also](#see-also)

## Overview

The `UltraCanvasTreeView` is a hierarchical tree view control component that provides a powerful and flexible way to display tree-structured data with support for icons, custom styling, selection modes, and interactive features. It is part of the UltraCanvas cross-platform UI framework.

**Version:** 1.5.0 - a hand-set font size survives a theme change; a dark theme selects with the soft accent and ink  
**Last Modified:** 2026-11-14  
**Files:** 
- Header: `include/UltraCanvasTreeView.h` (columns variant: `include/UltraCanvasColumnsTreeView.h`)
- Implementation: `core/UltraCanvasTreeView.cpp`, `core/UltraCanvasColumnsTreeView.cpp`

## Features

### Core Capabilities
- **Hierarchical Data Display**: Multi-level tree structure with parent-child relationships
- **Dual Icon Support**: Left and right icons for each node
- **Selection Modes**: Single, multiple, or no selection
- **Check Flags**: Optional tri-state checkbox per row, with subtree propagation
- **Connecting Lines**: Dotted or solid parent/child connectors, root level included
- **Visual Customization**: Colors, fonts, line styles, and spacing
- **Scrolling**: Automatic scrollbar when content exceeds viewport
- **Scroll-to-Top / Scroll-to-Selection Buttons**: Floating "move to the top" and "go to the selected entry" affordances for long trees
- **Keyboard Navigation**: The tree takes the focus, and the arrow keys move the selection
- **Mouse Interaction**: Click, double-click, drag & drop support
- **Dynamic Updates**: Add, remove, expand, collapse nodes at runtime
- **Filtering**: Narrow the tree to the rows matching a text, expanded to them, and put it back afterwards
- **Event System**: Comprehensive event callbacks for user interactions

## Class Architecture

### Main Classes

#### `UltraCanvasTreeView`
The main tree view component class that extends `UltraCanvasUIElement`.

#### `TreeNode`
Represents individual nodes in the tree hierarchy.

#### `TreeNodeData`
Data structure containing node information (text, icons, styling).

#### `TreeViewBuilder`
Convenience builder class for fluent configuration.

## Data Structures

### Enumerations

```cpp
enum class TreeNodeState {
    Collapsed = 0,    // Node is collapsed
    Expanded = 1,     // Node is expanded
    Leaf = 2          // Node has no children
};

enum class TreeSelectionMode {
    NoSelection = 0,  // No selection allowed
    Single = 1,       // Single node selection
    Multiple = 2      // Multiple node selection
};

enum class TreeLineStyle {
    NoLine = 0,       // No connecting lines
    Dotted = 1,       // Dotted lines
    Solid = 2         // Solid lines
};

enum class TreeExpanderStyle {
    Box = 0,          // + or - in a square (the default)
    Chevron = 1       // An arrow: pointing right when closed, down when open
};

enum class TreeCheckState {
    Unchecked = 0,
    Checked = 1,
    Mixed = 2         // Part of the subtree is checked (see Check Flags)
};

enum class TreeSortMode {
    NoSort = 0,       // Preserve insertion order
    Alphabetic = 1,   // By display name (data.text), case-insensitive
    LastAccess = 2    // By data.accessSequence (most-recent first when descending)
};
```

### TreeNodeIcon Structure

```cpp
struct TreeNodeIcon {
    std::string iconPath;  // Path to icon file
    int width = 16;        // Icon width
    int height = 16;       // Icon height
    bool visible = true;   // Visibility flag
    bool drawnInTextColor = false;  // one-colour line icon: drawn in the row's text colour

    TreeNodeIcon() = default;
    TreeNodeIcon(const std::string& path, int w = 16, int h = 16);
};
```

A black line icon (an outline with no colours of its own - a cloud, a
server) drawn as it is stays black, which vanishes on a dark theme. Set
`drawnInTextColor` and the tree draws it as a mask in the row's text colour:
the selection text colour on the selected row, else a node's own `textColor`
where it has one, else the theme's ink. Leave it off for a coloured icon - every colour
in it would become the ink.

```cpp
TreeNodeData data;
data.nodeId = "cloud";
data.text = "Cloud Storage";
data.leftIcon = TreeNodeIcon("media/icons/cloud.svg", 16, 16);
data.leftIcon.drawnInTextColor = true;   // light on a dark theme, dark on a light one
```

### TreeNodeData Structure

```cpp
struct TreeNodeData {
    std::string nodeId;                    // Unique identifier
    std::string text;                      // Display text (plain unless SetTextIsMarkup(true))
    TreeNodeIcon leftIcon;                 // Left-side icon
    TreeNodeIcon rightIcon;                // Right-side icon
    bool enabled = true;                   // Interaction enabled
    bool visible = true;                   // Visibility flag
    bool showFirstChildOnExpand = true;    // false: opt out of "jump to first entry"
    Color textColor = Colors::Black;       // Text color
    Color backgroundColor = Colors::Transparent; // Background color
    std::string tooltip;                   // Shown while the pointer is on the row
    void* userData = nullptr;              // Custom user data

    // Check flag — drawn only while the tree runs with SetShowCheckboxes(true).
    TreeCheckState checkState = TreeCheckState::Unchecked;
    bool showCheckbox = true;              // false: keep the slot, draw no box

    // Optional columns — read by column tree views (UltraCanvasColumnsTreeView);
    // ignored by the base tree, so setting them is always safe.
    std::map<std::string, TreeCellData> cells; // per-column values, keyed by TreeViewColumn::id
    bool isGroupHeader = false;            // Full-width section-header bar

    void SetCell(const std::string& colId, std::string text, Color color = Colors::Transparent);
    const TreeCellData* GetCell(const std::string& colId) const;

    uint64_t accessSequence = 0;           // Sort key for TreeSortMode::LastAccess
    bool loading = false;                  // children being fetched: a bar slides along the row's foot
    bool dimmed = false;                   // label in the muted text colour (SetDimmedTextColor)

    TreeNodeData() = default;
    TreeNodeData(const std::string& id, const std::string& displayText);
};
```

A column cell is a text plus an optional colour:

```cpp
struct TreeCellData {
    std::string text;                          // cell text
    Color       textColor = Colors::Transparent; // Transparent => the column's default colour
};
```

### Columnar Layout: `UltraCanvasColumnsTreeView`

The base `UltraCanvasTreeView` always renders one text run per row (`data.text`). For
IDE-style debugger "Variables" / "Watch" panels, the framework provides the subclass
`UltraCanvasColumnsTreeView` (in `UltraCanvasColumnsTreeView.h`), which adds a columnar
row layout. It takes the same constructors as the base tree and renders each row in
one of two modes, switchable at runtime with `SetDisplayMode()`:

- **Columns** (default) — the aligned columns defined with `SetColumns()`. The tree
  column (`isTreeColumn = true`) holds the indent, expander and icon and draws
  `data.text`; every other column draws `data.cells[column.id]` (set with
  `data.SetCell()`). Nodes with `data.isGroupHeader = true` render as full-width
  section bars.
- **Classic** — delegates to the base single-text layout (`data.text` per row).

Hierarchy and expand/collapse work in both modes.
Cell texts and column titles are plain text, like the rows' text, unless the tree is
set to `SetTextIsMarkup(true)` (see *Text and Markup* below).

```cpp
enum class TreeDisplayMode {
    Classic = 0,      // single-text rows (delegates to the base tree)
    Columns = 1       // aligned, user-defined columns (default)
};

struct TreeViewColumn {
    std::string   id;                        // key into TreeNodeData::cells
    std::string   title;                     // header label (drawn only when a header is enabled)
    int           width      = 0;            // > 0 => fixed px; <= 0 => flexible (shares remaining space)
    int           minWidth   = 0;            // floor for flexible columns / resize
    float         flexWeight = 1.0f;         // relative share among flexible columns
    TextAlignment alignment  = TextAlignment::Left;
    Color         textColor  = Colors::Transparent;       // Transparent => the tree's text colour (the theme's ink)
    Color         accentBackground = Colors::Transparent; // optional fill behind the cell
    int           accentPadding    = 0;      // px added around the accent fill
    bool          isTreeColumn = false;      // hosts indent/expander/icon; draws node->data.text
};
```

```cpp
void SetDisplayMode(TreeDisplayMode mode);
TreeDisplayMode GetDisplayMode() const;

void SetColumns(std::vector<TreeViewColumn> cols);
const std::vector<TreeViewColumn>& GetColumns() const;
int  TreeColumnIndex() const;              // first isTreeColumn, else 0

void SetShowColumnHeader(bool show);       // header band with the titles; off by default
bool GetShowColumnHeader() const;

void SetColumnsResizable(bool on);         // drag column boundaries; on by default
bool GetColumnsResizable() const;

std::function<void(int column)> onHeaderClicked;          // a click on a column's title
void SetSortIndicator(int column, bool ascending);        // the triangle beside it; -1: none
void ClearSortIndicator();
int  GetSortIndicatorColumn() const;
bool GetSortIndicatorAscending() const;

void SetColumnStyle(const TreeColumnStyle& style);
const TreeColumnStyle& GetColumnStyle() const;
```

When `SetColumns()` is never called, a default Name / Type / Value set is installed
with the ids `"name"` (tree column), `"type"` (128 px, orange accent) and `"value"`.

`alignment` is the side of the column its title and its cells are on, whatever the
direction of their text: the Arabic or Hebrew title of a `Right` column stands over
the numbers under it, at the right.

Global geometry and colours that are not per column live in `TreeColumnStyle`:

```cpp
struct TreeColumnStyle {
    int   columnGap             = 8;      // horizontal gap between columns (px)
    bool  showColumnSeparators  = false;  // thin vertical rules between columns
    Color columnSeparatorColor  = Color(210, 210, 210);
    Color groupHeaderBackground = Colors::Black;   // full-width section-header bar
    Color groupHeaderTextColor  = Colors::White;   // section-header text

    // Header band (drawn only when SetShowColumnHeader(true)).
    int   headerHeight          = 22;
    Color headerBackground      = Color(60, 60, 60);
    Color headerTextColor       = Color(220, 220, 220);
    Color headerBorderColor     = Color(90, 90, 90);
    int   sortIndicatorSize     = 8;      // the sort triangle's width (px); 0 draws none
};
```

```cpp
auto varsTree = std::make_shared<UltraCanvasColumnsTreeView>("VarsTree", 300, 330);
varsTree->SetColumns({
    { "name",  "Name",  0,   0,  2.0f, TextAlignment::Left, Colors::Transparent, Colors::Transparent,  0, true  },
    // dark text on the light orange accent, in either look
    { "type",  "Type",  128, 0,  1.0f, TextAlignment::Left, Color(40, 40, 40),   Color(255, 190, 130), 4, false },
    { "value", "Value", 0,   48, 1.0f, TextAlignment::Left, Colors::Transparent, Colors::Transparent,  0, false },
});
varsTree->SetShowColumnHeader(true);

TreeNodeData section("grp_loop", "Loop");
section.isGroupHeader = true;
varsTree->SetRootNode(section);

TreeNodeData var("v_width", "width");
var.SetCell("type", "int");
var.SetCell("value", "257");
varsTree->AddNode("grp_loop", var);
varsTree->ExpandAll();
```

This layout is intended for IDE-style debugger "Variables" / "Watch" panels — the
full example is in `Apps/DemoApp/UltraCanvasTreeViewExamples.cpp`.

#### Sorting by a Column

A click on a column's title calls `onHeaderClicked` with the column's index in
`GetColumns()`. The view does not sort by itself: a cell is a text ("1.2 GB"), and only
its owner knows the number behind it. The handler sorts the owner's own records, says so
with `SetSortIndicator` - a small triangle beside the title, up for ascending, down for
descending - and fills the tree again. In a `TreeRebuildScope` the rows are measured
once; it also keeps the selected row at its height on screen, so the handler ends with a
`ScrollTo` of the first row, which is what a new order is looked at for:

```cpp
struct Program { std::string name; uint64_t bytes = 0; };
auto programs = std::make_shared<std::vector<Program>>();

auto list = std::make_shared<UltraCanvasColumnsTreeView>("programs", 400, 300);
list->SetColumns({
    { "name", "Name", 0,   160, 1.0f, TextAlignment::Left, Colors::Transparent, Colors::Transparent, 0, true },
    { "size", "Size", 110, 0,   1.0f, TextAlignment::Right },
});
list->SetShowColumnHeader(true);
list->SetRootVisible(false);

// raw: the view must not own itself
list->onHeaderClicked = [view = list.get(), programs](int column) {
    // the sorted column again: the other way round; a size starts with the largest
    const bool ascending = column == view->GetSortIndicatorColumn()
                               ? !view->GetSortIndicatorAscending() : column == 0;
    std::sort(programs->begin(), programs->end(), [&](const Program& a, const Program& b) {
        const Program& first = ascending ? a : b;
        const Program& second = ascending ? b : a;
        return column == 0 ? first.name < second.name : first.bytes < second.bytes;
    });
    view->SetSortIndicator(column, ascending);

    {
        TreeRebuildScope measuredOnce(*view);
        view->SetRootNode(TreeNodeData("root", ""));
        for (const Program& program : *programs) {
            TreeNodeData row(program.name, program.name);
            row.SetCell("size", UltraLocalisation::FormatFileSize(program.bytes));
            view->AddNode("root", row);
        }
    }
    view->ScrollTo(view->GetRootNode()->FirstChild());
};
```

A click is a left press and release on the same title; a drag of a column's boundary is
none, and a press on the header leaves the selection as it is. A title has to leave
14 pixels of its column (the triangle and the gap) to stay whole when its column is the
sorted one; without them it is shortened, and in a column narrower than that the triangle
is left out.

### Sorting Modes

`SetSortMode(TreeSortMode, bool ascending)` sorts the whole tree and remembers the
choice. `Alphabetic` compares `data.text` as a person reads it, in the interface's
language ([the order of names](../Modules/UltraLocalisation/README.md#the-order-of-names));
`LastAccess` compares
`data.accessSequence` (stamp it when a variable is read/written, then sort
descending to float the most recently touched entries to the top). Node-level and
alphabetical helpers remain available:

```cpp
void SetSortMode(TreeSortMode mode, bool ascending = true);
TreeSortMode GetSortMode() const;
bool GetSortAscending() const;

void SetAutoSortChildren(bool enable, bool ascending = true);  // keep children sorted on insert
bool GetAutoSortChildren() const;

void SortNodeChildren(const std::string& nodeId, bool recursive = false, bool ascending = true);
void SortNodeChildren(TreeNode* node, bool recursive = false, bool ascending = true);
void SortAllNodes(bool ascending = true);   // whole tree, from the root, recursively
```

```cpp
// IDE debugger Variables panel in columns, sorted by most-recent access
auto tree = std::make_shared<UltraCanvasColumnsTreeView>("vars");
tree->SetDisplayMode(TreeDisplayMode::Columns);   // Columns is the default
tree->SetSortMode(TreeSortMode::LastAccess, /*ascending=*/false);
```

## API Reference

### Constructor

```cpp
UltraCanvasTreeView(const std::string& identifier,
                    float x, float y, float w, float h);

UltraCanvasTreeView(const std::string& identifier,
                    float w, float h);

UltraCanvasTreeView(const std::string& identifier = "TreeView");
```

Creates a new tree view control.

**Parameters:**
- `identifier`: Unique string identifier for the control
- `x`, `y`: Position coordinates (omit them when a layout places the tree)
- `w`, `h`: Width and height dimensions

### Tree Structure Management

#### `SetRootNode`
```cpp
TreeNode* SetRootNode(const TreeNodeData& rootData);
TreeNode* GetRootNode() const;
```
Sets (or returns) the root node of the tree.

#### `SetRootVisible`
```cpp
void SetRootVisible(bool visible);   // default: true
bool IsRootVisible() const;
```
Hides the root row and draws its children as the top level, turning the tree
into a **forest** — several independent sections side by side instead of one
node with everything under it. The root still owns the nodes (`SetRootNode` /
`AddNode` are unchanged) and is kept expanded while it is hidden; it is simply
never drawn, hit-tested or counted as a row, so indentation, scrolling and
clicks all behave as if the children were the top of the tree.

```cpp
tree->SetRootVisible(false);
tree->SetRootNode(TreeNodeData("root", ""));   // never seen
tree->AddNode("root", TreeNodeData("pinned", "Pinned"));
tree->AddNode("root", TreeNodeData("computer", "Computer"));
```

A section can be taken out of the tree without removing its nodes with
`SetNodeVisible` — the UltraFiler's folder tree hides its whole "Pinned"
section that way while nothing is pinned.

#### `SetNodeVisible`
```cpp
void SetNodeVisible(TreeNode* node, bool visible);
```
Shows or hides `node` with its subtree (`node->data.visible`) and measures the
rows again, so the scrollbar and the scroll range follow at once. Prefer it to
setting `node->data.visible` by hand on a tree already on screen: that changes
what is drawn but leaves the scrollbar sized for the rows there were before.

```cpp
if (TreeNode* pinned = tree->FindNode("pinned"))
    tree->SetNodeVisible(pinned, !pinned->children.empty());
```

#### `AddNode`
```cpp
TreeNode* AddNode(const std::string& parentId, const TreeNodeData& nodeData);
```
Adds a new node as a child of the specified parent.

#### `RemoveNode`
```cpp
void RemoveNode(const std::string& nodeId);
```
Removes a node and all its children from the tree.

#### `FindNode`
```cpp
TreeNode* FindNode(const std::string& nodeId);
```
Finds a node by its ID.

#### `GetNodeAtY`
```cpp
TreeNode* GetNodeAtY(int y);
```
The row at an element-local y - as scrolled, so the y of `MapToLocal` of a
window point - or `nullptr` below the last row. For a drop that starts in
another element (a list's row dragged onto a category in the tree):

```cpp
// dropPoint: where the drag ended, in window coordinates (UCEvent::pointerWindow)
const Point2Df local = treeView->MapToLocal(Point2Df(dropPoint.x, dropPoint.y));
if (TreeNode* node = treeView->GetNodeAtY(static_cast<int>(local.y))) {
    ShowPage(node->data.nodeId);
}
```

### Rebuilding the Rows in Place

A tree built again from its source - a folder rescan, a refresh that calls
`SetRootNode` and then an `AddNode` per row - used to throw the view back to
the first row: `SetRootNode` leaves the tree empty for a moment, the measure
that follows finds no content at all, and the scroll offset is clamped to 0.
The rows came back under a view nobody asked for, with the row the user had
selected often off screen. Wrap the rebuild instead:

#### `BeginRebuild` / `EndRebuild`
```cpp
void BeginRebuild();
void EndRebuild();
bool IsRebuilding() const;
```
While a rebuild is open the tree is not measured, so a tree of *n* rows is
measured once at the end rather than after every `AddNode`. `EndRebuild()`
measures it and puts the view back:

- the scroll position is the one the tree had when the rebuild began;
- when the row that was selected is in the tree again, it is returned to the
  same height on screen, so rows added or dropped above it do not slide it;
- when another row is selected by the end of the rebuild - the account was
  switched, the folder is gone - that row is scrolled into view instead.

The rows, the selection and the expanded state stay the caller's to set, and
no callback fires. Calls nest; the outermost pair settles the view.

#### `TreeRebuildScope`
```cpp
class TreeRebuildScope {
public:
    explicit TreeRebuildScope(UltraCanvasTreeView& tree);
    ~TreeRebuildScope();
    void End();
};
```
`BeginRebuild()` / `EndRebuild()` around a block, so an early return cannot
leave a tree unmeasured. `End()` ends the rebuild before the block closes -
for a caller that goes on to measure the tree, since `GetRequiredWidth()`
counts the vertical scrollbar and `EndRebuild()` is what decides whether
there is one.

```cpp
// An account's folders, built again after every rescan: the user keeps the
// view - and the folder they are reading - exactly where it was.
void ShowFolders(UltraCanvasTreeView* tree,
                 const std::vector<std::string>& folders,
                 const std::string& currentFolder) {
    TreeRebuildScope keepTheView(*tree);
    tree->SetRootNode(TreeNodeData("root", "Folders"));
    for (const std::string& folder : folders) {
        tree->AddNode("root", TreeNodeData("folder:" + folder, folder));
    }
    tree->ExpandAll();
    if (TreeNode* node = tree->FindNode("folder:" + currentFolder)) {
        tree->SelectNode(node);
    }
}   // measured once here, and the view is back where the user left it
```

### Selection Management

#### `SelectNode`
```cpp
void SelectNode(TreeNode* node, bool addToSelection = false);
```
Selects a node, optionally adding to existing selection.

#### `DeselectNode` / `ClearSelection`
```cpp
void DeselectNode(TreeNode* node);
void ClearSelection();
```
Removes one node from the selection, or clears all selected nodes.

#### `GetSelectedNodes`
```cpp
const std::vector<TreeNode*>& GetSelectedNodes() const;
TreeNode* GetFirstSelectedNode() const;   // nullptr when nothing is selected
```
Returns all currently selected nodes, or the first of them.

### Expansion Management

#### `ExpandNode` / `CollapseNode` / `ToggleNode`
```cpp
void ExpandNode(TreeNode* node);
void CollapseNode(TreeNode* node);
void ToggleNode(TreeNode* node);
```
Expands or collapses a specific node; `ToggleNode` flips between the two.
All three fire `onNodeExpanded` / `onNodeCollapsed`, and every built-in
gesture that toggles a node — the expand button, a double-click, the Enter
key — goes through them. Hosts that lazily load children in
`onNodeExpanded` (see below) depend on that: `TreeNode::Expand()` /
`Collapse()` / `Toggle()` flip the state **without** notifying, so calling
those directly on a lazily-loaded tree leaves an expanded node showing only
its placeholder child.

#### `ExpandAll` / `CollapseAll`
```cpp
void ExpandAll();
void CollapseAll();
```
Expands or collapses all nodes in the tree.

#### Jump to first entry
```cpp
void SetShowFirstChildOnExpand(bool show);   // default false
bool GetShowFirstChildOnExpand() const;
void SetAutoExpandSelectedNode(bool expand); // default false
bool GetAutoExpandSelectedNode() const;
```
With "jump to first entry" on, expanding a parent - by its button, a double
click or Enter - selects its first child, and so does a single click on a
parent that is already open; the arrow keys step over open parents, from the
first child of one heading straight to the last child of the one before. It
suits a tree whose headings have no content
of their own, such as a settings tree where a heading shows its first sub
page: the heading is then never the row left selected. A node opts out
through `TreeNodeData::showFirstChildOnExpand = false`, keeping the
selection on itself (an overview page, say). With `SetAutoExpandSelectedNode`
on as well, selecting a collapsed parent opens it first, so the jump happens
from a click on a closed heading too.

```cpp
tree->SetShowFirstChildOnExpand(true);
tree->SetAutoExpandSelectedNode(true);
tree->ExpandAll();
tree->onNodeSelected = [](TreeNode* node) { ShowPage(node->data.nodeId); };
```

### Filtering

```cpp
void SetFilterText(const std::string& text);
void ClearFilter();                          // SetFilterText("")
const std::string& GetFilterText() const;
bool IsFiltered() const;
int GetFilterMatchCount() const;             // rows whose own text matched
```

`SetFilterText` narrows the tree to the rows whose text contains `text` -
ignoring case, in any script - and the rows above them, which it expands so
every match is on screen. A row that matches keeps the rows below it: a
matching heading stays as it was, and its entries are there when it is
expanded. Every other row is hidden, not removed, and the tree scrolls to the
top. The root is the tree's frame, not a row to match: its title never keeps
the whole tree on show.

An empty text ends the filter. Every row comes back, every node takes back
the expanded state it had before the filter began, and the selected row -
perhaps one picked while filtering - is scrolled into view, its parents
opened. Setting the same text again applies it again, to rows added since.

Under `SetTextIsMarkup(true)` a row is matched against the text it shows,
without its tags and with its entities decoded (`HTML::ExtractPlainText`).
That text is made once per row and kept on the node (`TreeNode::filterShownText`)
until the row's `data.text` changes, so each keystroke in a filter field costs
a string compare per row, not a parse (20,000 rows: about 5 ms a keystroke
after the first).

The filter hides rows with its own flag (`TreeNode::hiddenByFilter`), apart
from `TreeNodeData::visible`: a row the application hid neither matches nor
comes back when the filter ends. `TreeNode::IsShown()` is both together.
Only the nodes in the tree are searched - a lazily-loaded node's children
are found once they are loaded - and no expand callback fires for the rows
the filter opens.

A filter field over a tree is a text input with its clear button, here with
the word "Reset" on it (see [UltraCanvasTextInput](UltraCanvasTextInputExamples.md#clear-button)):

<!-- doc-check:
std::shared_ptr<UltraCanvasTreeView> tree;
std::shared_ptr<UltraCanvasLabel> status;
-->
```cpp
auto filter = std::make_shared<UltraCanvasTextInput>("TreeFilter", 0, 0, 300, 30);
filter->SetPlaceholder("Filter components");
filter->SetShowClearButton(true);
filter->SetClearButtonText("Reset");
filter->onTextChanged = [tree, status](const std::string& text) {
    tree->SetFilterText(text);
    status->SetText(text.empty() ? std::string()
                                 : std::to_string(tree->GetFilterMatchCount()) + " found");
};
```

The DemoApp's component tree has this field over it (`Apps/DemoApp/UltraCanvasDemo.cpp`).

### Visual Properties

#### Row Height
```cpp
void SetRowHeight(int height);
int GetRowHeight() const;
```
Sets/gets the height of each row in pixels.

#### Indentation
```cpp
void SetIndentSize(int size);
int GetIndentSize() const;
```
Sets/gets the indentation size per level (default 16).

Every row reserves the same 16px slot for the expand/collapse button, whether
or not the node has children, so the icon and the label of a childless node
line up with those of its expandable siblings instead of sliding one button
width to the left. `SetShowExpandButtons(false)` drops the slot from all rows.

#### Font Size
```cpp
void SetFontSize(float size);
float GetFontSize() const;
```
Sets/gets the font size used for the row labels (default 12). Also used by
`UltraCanvasColumnsTreeView` for its cell text, column headers and group
headers.

#### Selection Mode
```cpp
void SetSelectionMode(TreeSelectionMode mode);
TreeSelectionMode GetSelectionMode() const;
```
Sets/gets the selection mode.

#### Line Style
```cpp
void SetLineStyle(TreeLineStyle style);
TreeLineStyle GetLineStyle() const;
```
Sets/gets the connecting line style (default `TreeLineStyle::Dotted`; use
`TreeLineStyle::NoLine` for a tree without connectors).

The connectors are drawn the way a file manager draws them: a vertical line
descends from the centre of a parent's expand button through its children, a
horizontal stub joins each child's row to it, and the line stops at the last
child. Deeper levels keep the trunks of the ancestors that still have rows to
come below. The stub ends at the child's expand button, or reaches its icon
when the child has none. Lines are drawn over the row background, so they stay
visible on the selected row, and take `SetLineColor` (default gray).

#### Text and Markup
```cpp
void SetTextIsMarkup(bool markup);
bool GetTextIsMarkup() const;
```
Whether the rows' text is Pango markup. Off by default: a node's text, its
tooltip and, in `UltraCanvasColumnsTreeView`, a cell's text and a column's
title are shown exactly as written: `std::vector<int>`, `Order&`, or a file
named `Q&amp;A.txt` or `<b>draft</b>.txt`, reads as it is.

With it on, the text is markup (`<b>`, `<i>`, `<span foreground="...">`) and
every `<`, `>` and `&` that is not markup must be escaped as `&lt;`, `&gt;`
and `&amp;` - a text that does not parse as markup is shown as written
instead, but one that does is shown as markup. `GetRequiredWidth` measures
what the markup shows, and `SetFilterText` matches it: searching "b" does not
find every `<b>` row, and "Q&A" finds `Q&amp;A`.

```cpp
auto tree = std::make_shared<UltraCanvasTreeView>("typesTree");
tree->SetRootNode(TreeNodeData("root", "Types"));
tree->AddNode("root", TreeNodeData("vec", "std::vector<int>"));   // shown as written

auto nav = std::make_shared<UltraCanvasTreeView>("navTree");
nav->SetTextIsMarkup(true);
nav->SetRootNode(TreeNodeData("root", "<b>Pages</b>"));
nav->AddNode("root", TreeNodeData("qa", "Q&amp;A"));             // shows "Q&A"
```

#### Row Tooltips
A node's `data.tooltip` is shown while the pointer is on its row, in place of
the tree's own tooltip (`SetTooltip` / `SetTooltipContent`); a row without one
shows the tree's own. The tooltip is plain text, or markup when
`SetTextIsMarkup(true)`, like the row's text.

```cpp
TreeNodeData file("notes", "R&D <notes>.txt");
file.tooltip = "/home/me/R&D <notes>.txt";
tree->AddNode("root", file);
```

#### Expander Style
```cpp
void SetExpanderStyle(TreeExpanderStyle style);
TreeExpanderStyle GetExpanderStyle() const;
void SetExpanderArrowColor(const Color& color);
const Color& GetExpanderArrowColor() const;
```
How the expand button of a row with children looks. `TreeExpanderStyle::Box`
(the default) is the `+` / `-` in a square, coloured by
`SetExpandButtonColor` / `SetExpandButtonColors`. `TreeExpanderStyle::Chevron` is an arrow instead,
pointing right on a closed row and down on an open one, drawn with a 1.5 px
round stroke in `SetExpanderArrowColor` (default a mid grey,
`Color(0x70, 0x70, 0x78)`). It takes the same place and the same click as the
box, so switching changes no row's layout. A modern tree without connectors:

```cpp
auto tree = std::make_shared<UltraCanvasTreeView>("schemaTree");
tree->SetLineStyle(TreeLineStyle::NoLine);
tree->SetExpanderStyle(TreeExpanderStyle::Chevron);
tree->SetExpanderArrowColor(Color(88, 96, 110));
```

#### Root Lines
```cpp
void SetShowRootLines(bool show);
bool GetShowRootLines() const;
```
Connects the **top-level** rows to each other as well: a trunk down the left
margin with a stub into every top-level row, exactly as the levels below are
drawn. The rows move one indent right to make room for it, so the margin is
only taken while that trunk is actually drawn. Default: on.

It does nothing under `TreeLineStyle::NoLine`, and nothing on a tree whose root
is visible — there the root row already is the trunk every other row hangs
from. It is a forest (`SetRootVisible(false)`, several top-level rows) that has
something to connect.

### Check Flags (Checkable Nodes)

A tree can draw a check flag on every row, between the expand button and the
icon. The flags are independent of the row selection — selecting, expanding and
multi-selection all keep working as before — so one tree can answer both "which
row am I looking at" and "which rows did I tick".

```cpp
void SetShowCheckboxes(bool show);      // off by default
bool GetShowCheckboxes() const;

void SetCheckPropagation(bool enable);  // on by default
bool GetCheckPropagation() const;

void SetNodeChecked(TreeNode* node, bool checked);
void SetNodeChecked(const std::string& nodeId, bool checked);
void SetNodeCheckState(TreeNode* node, TreeCheckState state);
void ToggleNodeCheck(TreeNode* node);
TreeCheckState GetNodeCheckState(TreeNode* node) const;
bool IsNodeChecked(TreeNode* node) const;
std::vector<TreeNode*> GetCheckedNodes() const;
void SetAllChecked(bool checked);

void SetCheckboxColors(const Color& background, const Color& border, const Color& check);
std::function<void(TreeNode*, TreeCheckState)> onNodeCheckChanged;
```

`TreeCheckState` is `Unchecked`, `Checked` or `Mixed`. Mixed is what a parent
shows while only part of its subtree is flagged — a filled square rather than a
tick, so "some" never reads as "all"; clicking it completes the subtree.

With **propagation** on (the default) a flag carries down the subtree and every
ancestor follows as Checked or Mixed. With it off, each row carries its own flag
and nothing else moves.

The flag is toggled by a click on the box — which leaves the selection where it
was — or by the space bar on the focused row. `onNodeCheckChanged` fires once
per row whose state actually moved, propagated parents and children included,
so a "3 of 12 flagged" caption can be kept up to date from it. An individual row
can drop its box with `TreeNodeData::showCheckbox = false` (a section header, a
row that must not be picked); the row keeps the slot, so everything stays
aligned.

```cpp
auto backupTree = std::make_shared<UltraCanvasTreeView>("Backup", 20, 20, 300, 240);
backupTree->SetShowCheckboxes(true);
backupTree->SetRootVisible(false);
backupTree->SetRootNode(TreeNodeData("root", ""));
backupTree->AddNode("root", TreeNodeData("docs", "Documents"));
backupTree->AddNode("docs", TreeNodeData("invoice", "Invoice.odt"));
backupTree->AddNode("docs", TreeNodeData("report", "Report.pdf"));
backupTree->ExpandAll();
backupTree->SetNodeChecked("invoice", true);   // "Documents" turns Mixed

backupTree->onNodeCheckChanged = [backupTree](TreeNode*, TreeCheckState) {
    debugOutput << backupTree->GetCheckedNodes().size() << " rows flagged" << std::endl;
};
```

### Scroll-to-Top and Scroll-to-Selection Buttons

When a tree grows past its viewport, getting back to the root - or back to the
row you selected - can take a lot of wheel turns. The tree therefore draws two
small floating buttons over the bottom-right corner of its content area: a
**"move to the top"** button once the view has been scrolled down, and directly
above it a **"go to the selected entry"** button (a dot with an arrow pointing
at it) while the selected row is out of view.

```cpp
void SetShowScrollToTopButton(bool show);
bool GetShowScrollToTopButton() const;

void SetScrollToTopButtonStyle(const TreeScrollToTopStyle& style);
const TreeScrollToTopStyle& GetScrollToTopButtonStyle() const;

bool    IsScrollToTopButtonActive() const;   // on screen right now?
Rect2Di GetScrollToTopButtonRect() const;   // element-local rect (empty when inactive)

void ScrollToTop();                          // what the button does; callable directly

void SetShowScrollToSelectionButton(bool show);
bool GetShowScrollToSelectionButton() const;

bool    IsScrollToSelectionButtonActive() const;   // on screen right now?
Rect2Di GetScrollToSelectionButtonRect() const;   // element-local rect (empty when inactive)

void ScrollToSelection();                    // what that button does; callable directly
```

The other scrolling calls bring a node into view or move the view by pixels:

```cpp
void ScrollTo(TreeNode* node);
void ScrollBy(int deltaY);
```

The room the rows are shown in - and with it how far the view scrolls, where
`ScrollTo` leaves a row and how many rows **Page Up** / **Page Down** move - is
the tree's **content box**: its bounds less its border and its padding, and
less the fixed header band of `UltraCanvasColumnsTreeView`. A tree 120 px high
with the default 1 px border shows 118 px of rows, so size a tree that must
show *n* whole rows as `n * rowHeight` plus its border and padding.

Behaviour:

- **Enabled by default.** `SetShowScrollToTopButton(false)` turns it off, e.g.
  for short trees inside dense dialogs where any overlay is a distraction.
- **Appears only for genuinely long trees**: it stays hidden until *more than*
  `TreeScrollToTopStyle::minHiddenRows` (3 by default) rows sit outside the
  visible area, so a tree that overflows by a row or two never grows a button.
- **Appears only once the user has scrolled down**: while the first row is on
  screen there is nothing to go back to, so the button stays hidden.
- **Always rests in the corner**, also at the end of the list.
- **Never overlaps the vertical scrollbar** — it is placed to the left of it.
- Clicking it jumps back to the first row, animated when the scrollbar has
  smooth scrolling enabled. The click is consumed by the button, so the row
  underneath is neither selected nor expanded.

The scroll-to-selection button:

- **Enabled by default.** `SetShowScrollToSelectionButton(false)` turns it off.
- **Sits directly above the top button's corner slot** - in the same place
  whether or not the top button is showing, so it never jumps under the
  pointer.
- **Appears only while the selected row is not fully on screen**: scrolled
  away, or hidden under a collapsed parent. With no selection, or a selected
  row hidden by a filter, it stays hidden.
- Clicking it opens the collapsed parents of the first selected node and
  brings its row to the middle of the view, animated when the scrollbar has
  smooth scrolling enabled. The selection itself does not change, and the
  click does not reach the row underneath.
- It shares `TreeScrollToTopStyle` with the top button.

`UltraCanvasColumnsTreeView` inherits both buttons, and they are placed below
the optional column header band.

```cpp
struct TreeScrollToTopStyle {
    int   size            = 24;    // button width/height in px
    int   margin          = 8;     // gap between a button and the content edges / the other button
    int   minHiddenRows   = 3;     // top button: show only when MORE than this many rows are out of view
    float cornerRadius    = 12.0f; // 0 => square; >= size/2 => fully rounded
    Color background      = Color(0x3C, 0x3C, 0x3C, 0xC0);
    Color hoverBackground = Color(0x1E, 0x1E, 0x1E, 0xF0);
    Color borderColor     = Color(0xFF, 0xFF, 0xFF, 0x60);
    Color arrowColor      = Colors::White;
};
```

Example — larger, blue buttons that wait for five hidden rows:

```cpp
auto tree = std::make_shared<UltraCanvasTreeView>("FileTree", 20, 50, 300, 400);

TreeScrollToTopStyle style;
style.size            = 32;
style.minHiddenRows   = 5;
style.background      = Color(0x20, 0x60, 0xC0, 0xC0);
style.hoverBackground = Color(0x20, 0x60, 0xC0, 0xF0);
tree->SetScrollToTopButtonStyle(style);

// ...or switch the affordances off entirely:
// tree->SetShowScrollToTopButton(false);
// tree->SetShowScrollToSelectionButton(false);
```

### Measuring the Tree

```cpp
int GetRequiredWidth(IRenderContext* ctx = nullptr);
```

The width the tree needs to show its widest row in full: indent, expander and
check-flag slots, left icon and label text, plus the tree's right padding and
border, the row's right icon and the vertical scrollbar while one is shown. Only
the rows on show count - the children of a collapsed node do not. Text is
measured with `ctx`, or the window's render context when `ctx` is null; the
call returns 0 while there is neither (the tree is not in a window yet), so try
again once the window is up.

```cpp
// Fit a sidebar to its folder names, with 10 px to spare.
if (int need = tree->GetRequiredWidth(); need > 0)
    splitPane->SetPaneFixedSize(0, need + 10);
```

### Color Properties

```cpp
void SetBackgroundColor(const Color& color);
void SetSelectionColor(const Color& color);
void SetSelectionTextColor(const Color& color);
void SetHoverColor(const Color& color);
void SetFocusRingColor(const Color& color);
void SetLoadingBarColor(const Color& color);
void SetLineColor(const Color& color);
void SetTextColor(const Color& color);
void SetDimmedTextColor(const Color& color);   // a dimmed row's label; the theme's inkMuted
void SetExpandButtonColor(const Color& color);
void SetExpandButtonColors(const Color& fill, const Color& border, const Color& symbol);
void SetExpanderArrowColor(const Color& color);
void SetCheckboxColors(const Color& background, const Color& border, const Color& check);
```
Sets various color properties for the tree view. `SetBackgroundColor` is
inherited from `UltraCanvasUIElement`.

`SetSelectionTextColor` is the text of a selected row (every cell of it in
Columns mode, a node or cell coloured by hand included, so the whole row
reads on the selection). `Colors::Transparent`, the default, picks white -
or black on a selection too light for white text (under 3:1); the default
blue selection gets white. `SelectedRowTextColor()` returns the colour in
use. A light theme sets the colour that reads on the accent (`onAccent`); a dark
one selects with the soft accent and ink on it (below).

`SetExpandButtonColor` controls the background fill of the `+`/`-` node icon
(default `#E0E0E0`). `SetExpandButtonColors` sets the fill, the 1 px border
(default gray) and the `+`/`-` glyph (default black) together - what a dark
theme needs, where a black glyph on a light box stands out of the tree.
`SetExpanderArrowColor` is the arrow's colour under `TreeExpanderStyle::Chevron`
(see [Expander Style](#expander-style)).
`SetCheckboxColors` restyles the check flags: the box fill, its outline, and the
colour of both the tick and the Mixed square.
`SetLoadingBarColor` sets the bar a loading row slides along its foot (default
the accent blue `Color(37, 99, 235)`; see [Rows still loading](#rows-still-loading)).

### Following the theme

Under the theme policy a new tree follows the framework theme
(`UltraCanvasTheme.md`) by itself: `ApplyTheme` puts the roles onto the
colours above - the well behind the rows with the control border round it,
ink for the labels at the body size (a size set with `SetFontSize` stays),
the accent for the selection with the text on the accent - under a dark
theme the soft accent with ink, so a blue icon on the selected row does not
sink into a blue fill (`tree.selection` and `tree.on-selection` where a
theme names them) - the hover fill, the control border for the lines, the raised surface for the `+`/`-`
box with ink in it, muted ink for a chevron, the well and the accent for the
check flags, the accent for a drop target and the loading bar, the floating
buttons in muted ink with the panel for their arrow, the scrollbar from
`ScrollbarStyle::FromTheme`. The tree has no style struct, so a colour set
by hand does not stop the following (the next theme change puts the theme's
back): an application that colours the tree itself calls
`SetFollowTheme(false)` first. A font size is the exception: one set with
`SetFontSize` is the tree's own and stays through every theme change. `UltraCanvasColumnsTreeView` adds
`TreeColumnStyle::FromTheme` - hairline separators, the panel for the header
band with ink; a section header keeps its black bar unless the theme names
`columns-tree.group-header` and `columns-tree.on-group-header` - and a
`SetColumnStyle` by hand does stop its following.

```cpp
auto tree = std::make_shared<UltraCanvasTreeView>("tree", 0, 0, 240, 320);
tree->SetFollowTheme(false);                                  // styled by the application
tree->SetSelectionColor(Color(242, 165, 58));
auto columns = std::make_shared<UltraCanvasColumnsTreeView>("columns", 0, 0, 400, 320);
columns->SetColumnStyle(TreeColumnStyle::FromTheme(UltraCanvasTheme::Current(), columns->GetColumnStyle()));
columns->SetFollowTheme(true);                                // the roles over the hand-set columns, on every change
```

### Event Callbacks

The tree view provides several event callbacks:

```cpp
std::function<void(TreeNode*)> onNodeSelected;
std::function<void(TreeNode*)> onNodeDoubleClicked;
std::function<void(TreeNode*)> onNodeExpanded;
std::function<void(TreeNode*)> onNodeCollapsed;
// A row dragged onto another and released there (SetNodeDragEnabled, below)
std::function<void(TreeNode*, TreeNode*)> onNodeDragDrop;   // dragged, target
std::function<bool(TreeNode* dragged, TreeNode* target)> onNodeDragAccept;
std::function<void(TreeNode*, TreeCheckState)> onNodeCheckChanged;
// Files dragged in from elsewhere and dropped on a node: onFilesDragAccept
// decides whether a node is a valid target (only accepted nodes get the drop
// highlight); onFilesDroppedOnNode performs the drop and returns whether it did.
std::function<bool(TreeNode* target)> onFilesDragAccept;
std::function<bool(TreeNode* target,
                   const std::vector<std::string>& files)> onFilesDroppedOnNode;
// The row a drag over the tree would drop on right now (the highlighted one
// onFilesDragAccept accepted), or null - for a drag that carries no files and
// ends without a Drop, such as the file dialog's Save icon.
TreeNode* GetDropTargetNode() const;
// The local folder a node stands for ("" for none), asked when a Save
// dialog's file icon from another window or program is dropped on a node
// onFilesDragAccept accepts (a Drop carrying UCEvent::dropFolderReply).
std::function<std::string(TreeNode* node)> onDropFolderOfNode;
// Right mouse button released over a node; the event carries the pointer
// position (event.pointerWindow) for placing a context menu. A right press
// never changes the selection.
std::function<void(TreeNode*, const UCEvent&)> onNodeRightClicked;
```

## Usage Examples

### Basic Tree Creation

```cpp
// Create tree view
auto treeView = std::make_shared<UltraCanvasTreeView>(
    "MyTree", 10, 10, 300, 400);

// Configure appearance
treeView->SetRowHeight(24);
treeView->SetSelectionMode(TreeSelectionMode::Single);
treeView->SetLineStyle(TreeLineStyle::Solid);

// Set root node
TreeNodeData rootData("root", "Root Node");
rootData.leftIcon = TreeNodeIcon("folder.png", 16, 16);
TreeNode* root = treeView->SetRootNode(rootData);

// Add children
TreeNodeData childData("child1", "Child Node 1");
childData.leftIcon = TreeNodeIcon("file.png", 16, 16);
treeView->AddNode("root", childData);

// Add to window
window->AddChild(treeView);
```

### File Explorer Example

```cpp
// Create file explorer tree
auto fileTree = std::make_shared<UltraCanvasTreeView>(
    "FileExplorer", 0, 0, 350, 600);

// Configure for file browsing
fileTree->SetRowHeight(22);
fileTree->SetSelectionMode(TreeSelectionMode::Single);
fileTree->SetShowExpandButtons(true);

// Create directory structure
TreeNodeData computerData("computer", "My Computer");
computerData.leftIcon = TreeNodeIcon("computer.png");
TreeNode* computer = fileTree->SetRootNode(computerData);

// Add drives
TreeNodeData driveC("c_drive", "Local Disk (C:)");
driveC.leftIcon = TreeNodeIcon("drive.png");
fileTree->AddNode("computer", driveC);

// Add folders
TreeNodeData documents("docs", "Documents");
documents.leftIcon = TreeNodeIcon("folder-brown.svg");
fileTree->AddNode("c_drive", documents);

// Add files
TreeNodeData file("file1", "Document.txt");
file.leftIcon = TreeNodeIcon("text.png");
file.rightIcon = TreeNodeIcon("lock.png", 12, 12); // Security indicator
fileTree->AddNode("docs", file);

// Expand root (ExpandNode, unlike TreeNode::Expand(), fires onNodeExpanded)
fileTree->ExpandNode(computer);
```

### Event Handling

```cpp
// Handle selection
treeView->onNodeSelected = [](TreeNode* node) {
    std::cerr << "Selected: " << node->data.text << std::endl;
    // Update UI based on selection
};

// Handle double-click (the tree has already toggled a parent by then)
treeView->onNodeDoubleClicked = [](TreeNode* node) {
    if (!node->HasChildren()) {
        OpenItem(node);   // open the file or perform the row's action
    }
};

// Handle expansion: lazy loading. A folder is added with a single "..."
// placeholder child so it gets an expand button; on first expansion the host
// replaces the placeholder with the real children.
treeView->onNodeExpanded = [](TreeNode* node) {
    if (node->children.size() == 1 && node->children[0]->data.text == "...") {
        LoadChildrenFromDisk(node);
    }
};
```

### Rows still loading

When children come from somewhere slow - a server, a long scan - the
placeholder can stay hidden (`visible = false`: it still gives the row its
expand button) and the row itself say it is waiting. `TreeNodeData::loading`
makes the row slide a thin bar along its foot, from its icon to the right
edge, in the tree's loading colour (`SetLoadingBarColor`, the accent blue by
default) - the same sign the filer widget gives a folder being fetched. A
40 ms timer keeps the bar moving while such a row is on screen and stops once
none is drawn.

```cpp
TreeNodeData placeholder("remote/photos#placeholder", "...");
placeholder.visible = false;               // the expand button, without a row
treeView->AddNode("remote/photos", placeholder);

treeView->onNodeExpanded = [treeView](TreeNode* node) {
    node->data.loading = true;             // the bar slides until the answer is in
    treeView->RequestRedraw();
    StartFetch(node->data.nodeId);         // calls back on the UI thread
};
// ...when the children have arrived:
//     add them, remove the placeholder, node->data.loading = false, RequestRedraw()

// Handle right-click (open a context menu at the pointer)
treeView->onNodeRightClicked = [](TreeNode* node, const UCEvent& event) {
    // Show a context menu at event.pointerWindow
    ShowContextMenu(node, event);
};
```

### Dimmed rows

A row the tree normally leaves out but shows for now - a hidden folder the
user went to, an entry that is only there because a search found it - can
read as secondary with `TreeNodeData::dimmed`. Its label is drawn in the
tree's dimmed text colour (`SetDimmedTextColor`; under a theme its muted ink,
so it follows a switch to dark), not the text colour. A `textColor` of the
node's own still takes precedence, and on a selected row the selection text.

```cpp
TreeNodeData config("/home/me/.config", ".config");
config.dimmed = true;                      // drawn lighter than its siblings
treeView->AddNode("/home/me", config);
```

### Using TreeViewBuilder

```cpp
auto treeView = TreeViewBuilder("MyTree", 10, 10, 300, 400)
    .SetRowHeight(24)
    .SetIndentSize(20)
    .SetSelectionMode(TreeSelectionMode::Multiple)
    .SetLineStyle(TreeLineStyle::Dotted)
    .SetShowScrollToTopButton(true)
    .SetColors(Colors::White,             // background
               Colors::Blue,              // selection
               Color(230, 240, 250),      // hover
               Colors::Black)             // text
    .Build();
```

The builder also offers `SetShowRootLines()`, `SetShowCheckboxes()`,
`SetAutoSortChildren()`, `SetScrollToTopButtonStyle()`,
`SetShowScrollToSelectionButton()` and the callback setters
`OnNodeSelected()`, `OnNodeDoubleClicked()`, `OnNodeExpanded()`,
`OnNodeCollapsed()`, `OnNodeRightClicked()` and `OnNodeCheckChanged()`.

## Keyboard Navigation

The tree view takes the keyboard focus (`AcceptsFocus()` is true): a click on
it focuses it, and so does Tab from the element before it. While it holds the
focus the keys below act on it. Every key that moves the selection selects the
row it lands on, scrolls it into view, fires `onNodeSelected`, and - with
`SetAutoExpandSelectedNode(true)` - opens it, exactly as a click would.

| Key | Action |
|-----|--------|
| **↑** (Up Arrow) | Select the previous visible row |
| **↓** (Down Arrow) | Select the next visible row |
| **←** (Left Arrow) | Collapse an open parent; on a closed row or a leaf, go to the parent |
| **→** (Right Arrow) | Expand a closed parent; on an open one, go to its first child |
| **Enter** | Toggle a parent's expansion and fire `onNodeDoubleClicked` |
| **Space** | Toggle the row's check flag, or select the row when the tree has none (not with Super, Ctrl or Alt held: a shortcut) |
| **Ctrl+Space** | Add the row to a multi-selection, in a tree without check flags |
| **Home** | Select the first row |
| **End** | Select the last visible row |
| **Page Up** | Select the row one page of rows up (clamped to the first) |
| **Page Down** | Select the row one page of rows down (clamped to the last) |

Before any row was clicked or reached by key, **↓**, **→**, **Page Down** and
**Home** start at the first row and **↑**, **Page Up** and **End** at the
last, so a tree reached by Tab answers the first arrow. A hidden root
(`SetRootVisible(false)`) is never a row: **↑** from the first top-level row
stays there, and **←** on a top-level row does nothing. With
[Jump to first entry](#jump-to-first-entry) on, open parents are stepped
over. `GetFocusedNode()` returns the row the keys continue from, and while
the tree holds the focus that row carries a dashed one-pixel **focus ring**,
so it is told from a row that is merely selected; a selected tree that lost
the focus shows no ring. `SetFocusRingColor()` sets the ring's colour;
`Colors::Transparent` (the default) picks one that shows on the row: white
on the selection background, the selection colour on any other row.

The tree reads `UCEvent::virtualKey` (`UCKeys::Up`, `UCKeys::Down`, ...), which
every backend fills, and returns true from `OnEvent` for a key it acted on, so
a scrolling container above it does not scroll on the same arrow. A test or an
application sends a key to a focused tree the way the application does:

```cpp
UCEvent key;
key.type = UCEventType::KeyDown;
key.virtualKey = UCKeys::Down;
treeView->OnEvent(key);              // selects the next row
TreeNode* current = treeView->GetFocusedNode();
```

## Mouse Interaction

### Click Behaviors
- **Single Click**: Select node. With `SetShowFirstChildOnExpand(true)`, a
  click on a parent that is already open selects its first child instead
  (see [Jump to first entry](#jump-to-first-entry))
- **Ctrl+Click**: Add to selection (multi-select mode)
- **Double Click**: Toggle expansion or trigger action
- **Right Click**: Context menu

### Expand/Collapse Button
- Clicking the +/- button expands or collapses the node without selecting it

### Check Flag
- Clicking the check box toggles the row's flag and leaves the selection alone

### Dragging Rows
Off by default; `SetNodeDragEnabled(true)` lets the user drag a row onto
another one, as a menu or toolbar editor rearranges its entries:

```cpp
void SetNodeDragEnabled(bool enabled);
bool IsNodeDragEnabled() const;
bool IsDraggingNode() const;      // a press has become a drag
TreeNode* GetDraggedNode() const; // the row being dragged, or null
```

The press selects the row as always. Once the pointer has travelled six
pixels with the button down, the press is a drag: the row under the pointer
is drawn as the drop target when it accepts the dragged row, and a pointer
past the top or bottom edge scrolls a row at a time. Releasing over a target
fires `onNodeDragDrop(dragged, target)` after the drag has ended, so the
handler may rebuild the tree. A release anywhere else, or Escape, drops
nothing. Without `onNodeDragAccept`, every row is a target except the dragged
one and the rows inside it; with it, the callback decides alone. The tree
changes nothing itself: what a drop means is the handler's to do.

```cpp
auto tree = std::make_shared<UltraCanvasTreeView>("Layout", 0, 0, 300, 400);
tree->SetNodeDragEnabled(true);
// Commands go into groups, never into other commands.
tree->onNodeDragAccept = [](TreeNode*, TreeNode* target) { return target->HasChildren(); };
tree->onNodeDragDrop = [](TreeNode* dragged, TreeNode* target) {
    // move dragged->data.nodeId under target->data.nodeId in the model, then rebuild
};
```

### Scrolling
- **Mouse Wheel**: Scroll vertically
- **Scrollbar Drag**: Direct scrolling control
- **Scroll-to-Top Button**: Click the floating arrow in the bottom-right corner
  to jump back to the first row (see [Scroll-to-Top Button](#scroll-to-top-and-scroll-to-selection-buttons))

## Rendering Details

### Visual Elements
1. **Expand/Collapse Buttons**: +/- indicators for expandable nodes
2. **Connecting Lines**: Optional dotted or solid lines between nodes
3. **Icons**: Left and right icons with configurable sizes
4. **Selection Highlight**: Background color for selected nodes
5. **Hover Highlight**: Background color for hovered nodes
6. **Scrollbar**: Vertical scrollbar when content exceeds viewport
7. **Scroll-to-Top Button**: Floating "move to the top" arrow over the
   bottom-right corner of long trees that have been scrolled down

### Performance Optimizations
- Only visible nodes are rendered (viewport culling)
- Efficient tree traversal algorithms
- Smart scrollbar updates
- Cached layout calculations

## TreeNode Class Methods

```cpp
class TreeNode {
public:
    TreeNodeData data;
    TreeNodeState state;
    int level;                    // depth in tree (0 = root level)
    bool selected;
    bool hovered;
    TreeNode* parent;
    std::vector<std::unique_ptr<TreeNode>> children;

    bool hiddenByFilter = false;        // set by UltraCanvasTreeView::SetFilterText
    bool expandedBeforeFilter = false;  // the state the filter's end puts back

    // Child management
    TreeNode* AddChild(const TreeNodeData& childData);
    void RemoveChild(const std::string& nodeId);
    TreeNode* FindChild(const std::string& nodeId);
    TreeNode* FindDescendant(const std::string& nodeId);
    TreeNode* FirstChild();
    TreeNode* FirstShownChild();        // the first child IsShown(): under a filter, maybe not the first

    // Sorting of the direct children (recursive=true: every level below too)
    void SortChildNodes(bool recursive = false, bool ascending = true);   // alphabetic
    void SortChildNodes(TreeSortMode mode, bool recursive = false, bool ascending = true);

    // State management - these do not fire the tree's callbacks; use
    // UltraCanvasTreeView::ExpandNode / CollapseNode / ToggleNode for that
    void Expand();
    void Collapse();
    void Toggle();
    bool HasChildren() const;
    bool IsExpanded() const;
    bool IsVisible() const;   // shown, and every parent shown and expanded
    bool IsShown() const;     // data.visible and not hidden by a filter

    // Utility methods
    int GetVisibleChildCount() const;
    std::vector<TreeNode*> GetVisibleChildren();
};
```

## Default Values

| Property | Default Value |
|----------|--------------|
| Row Height | 20 pixels |
| Indent Size | 16 pixels |
| Icon Spacing | 4 pixels |
| Text Padding | 8 pixels |
| Selection Mode | Single |
| Line Style | Dotted |
| Text Is Markup | false |
| Show Expand Buttons | true |
| Show Root Lines | true |
| Show Checkboxes | false |
| Check Propagation | true |
| Scrollbar Width | 16 pixels |
| Background Color | White |
| Selection Color | Blue |
| Hover Color | Light Blue (#E5F3FF) |
| Line Color | Gray (#808080) |
| Text Color | Black |
| Show Scroll-to-Top Button | true |
| Scroll-to-Top Button Size | 24 pixels |
| Scroll-to-Top Min Hidden Rows | 3 |
| Scroll-to-Top Keep-Clear Rows | 3 |

## Platform Integration

The UltraCanvasTreeView integrates seamlessly with the UltraCanvas framework:

- **Cross-Platform**: Works on Windows, Linux, macOS through platform abstraction
- **Event System**: Uses UCEvent for unified event handling
- **Rendering**: Uses IRenderContext for platform-independent drawing
- **Layout**: Compatible with UltraCanvas layout system
- **Themes**: Supports framework theming system

## Best Practices

1. **Unique IDs**: Always use unique nodeId values for each node
2. **Lazy Loading**: For large trees, implement lazy loading in onNodeExpanded
3. **Icon Caching**: Pre-load frequently used icons for better performance
4. **Selection Handling**: Clear selection before removing nodes
5. **Memory Management**: Use smart pointers for node management
6. **Event Delegation**: Leverage callbacks for business logic separation

## Known Limitations

- Maximum tree depth depends on available stack size
- Icon loading is synchronous (may block for network resources)
- No built-in drag-and-drop reordering (requires custom implementation)
- Text editing requires external text input component

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.0.0 | 2024-12-19 | Initial release with full tree functionality |
| 1.1.0 | 2026-08-08 | Floating scroll-to-top button for long trees |
| 1.2.0 | 2026-10-02 | `GetRequiredWidth` - the width the widest row on show needs |
| 1.2.1 | 2026-10-07 | Docs: columns API (`SetColumns`, `TreeViewColumn`, `data.cells`), real constructors and builder calls |
| 1.3.0 | 2026-10-22 | `SetExpanderStyle`: the expand button as an arrow (`TreeExpanderStyle::Chevron`), `SetExpanderArrowColor` |
| 1.4.0 | 2026-11-16 | `TreeNodeData::dimmed` and `SetDimmedTextColor`: a row drawn in the muted text colour |
| 1.5.0 | 2026-12-05 | `SetTextIsMarkup`: rows are plain text by default (they were always markup); `TreeNodeData::tooltip` is shown on hover |

## See Also

- [UltraCanvasUIElement](../../UltraCanvas/include/UltraCanvasUIElement.h) - Base class documentation
- [UltraCanvasContainer](../../UltraCanvas/include/UltraCanvasContainer.h) - Container for tree views
- [UltraCanvasEvent](../../UltraCanvas/include/UltraCanvasEvent.h) - Event system documentation
- [UltraCanvasRenderContext](UltraCanvasRenderContext.md) - Rendering system

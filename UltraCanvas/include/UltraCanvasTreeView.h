// include/UltraCanvasTreeView.h
// Hierarchical tree view with icons and text for each row
// Version: 1.24.1 - 2026-12-30 - Space with Super or Alt held is not the tree's key; Ctrl+Space only adds
//                       to a multi-selection
// Version: 1.24.0 - 2026-12-30 - the scrollbar in the theme's shape
// Version: 1.23.0 - 2026-12-27 - OnWheelTravel: a wheel event's measured travel scrolls the rows
// Version: 1.22.0 - 2026-12-14 - ForgetDestroyedWindow reaches its scrollbar, which SetWindow reaches too
// Version: 1.21.1 - 2026-12-12 - ScrollTo measures the rows first, so a row that came on show
//                   since the last frame (a parent opened through TreeNode::Expand) is reached
// Version: 1.21.0 - 2026-12-05 - a row's text is plain text unless SetTextIsMarkup(true): it
//                   was always parsed as Pango markup, so a name that happens to be markup
//                   changed (a file "Q&amp;A.txt" showed as "Q&A.txt"). Under markup the
//                   filter matches what a row shows, not its tags (made once per row
//                   and text). SetSelectionTextColor's comment says what Transparent does. TreeNodeData::tooltip is
//                   shown while the pointer is on the row; it was stored and never shown
// Version: 1.20.0 - 2026-12-02 - a finger's drag scrolls the rows (CanScrollByTouch /
//                   ScrollByTouch); a press on the visible scrollbar is the bar's
// Version: 1.19.0 - 2026-12-02 - SetNodeVisible: a node (and its rows) shown or hidden with the
//                   rows measured again, so the scrollbar follows - setting data.visible by
//                   hand left it sized for the rows before
// Version: 1.17.0 - 2026-11-27 - a selected row's text reads on the selection: with no selection
//                   text colour set it is white (black only on a light selection, under 3:1
//                   for white) - it was the row's black on the blue - and it wins over a
//                   node's own text colour
// Version: 1.16.0 - 2026-11-21 - TreeNodeIcon::drawnInTextColor: a one-colour line icon drawn in
//                   the row's text colour, so a black icon reads on a dark theme
// Version: 1.15.0 - 2026-11-16 - TreeNodeData::dimmed: a row drawn in the tree's muted text colour
//                   (dimmedTextColor, the theme's inkMuted) - for an entry the tree normally
//                   leaves out, such as a hidden folder shown on demand
// Version: 1.14.1 - 2026-11-14 - GetNodeAtY stops at the foot of the rows' viewport (the padding
//                   and the border are over no row); ScrollTo does nothing for a row that is not
//                   on show, instead of jumping to the top
// Version: 1.14.0 - 2026-11-14 - a font size set by hand (SetFontSize) survives ApplyTheme; under a dark
//                   theme the selected row is the soft accent with ink on it (a blue icon no longer
//                   sinks into a blue fill); "tree.selection" / "tree.on-selection" roles
// Version: 1.13.1 - 2026-11-13 - the rows' viewport is the content box, not the whole element:
//                   the last row can be scrolled fully into view, and a page of rows (Page Up /
//                   Page Down) is the rows a page really shows
// Version: 1.13.0 - 2026-11-13 - BeginRebuild / EndRebuild (TreeRebuildScope): a tree rebuilt
//                   from its source keeps the view where the user left it instead of jumping back
//                   to the top, and is measured once instead of after every AddNode
// Version: 1.12.0 - 2026-11-10 - ApplyTheme: the tree follows the theme (rows, lines, the +/- box, the check
//                   flags, the floating buttons, the scrollbar); SetSelectionTextColor: the text of a
//                   selected row (the theme's text on the accent)
// Version: 1.11.0 - 2026-11-01 - SetExpandButtonColors: the +/- box's fill, border and symbol,
//                  so a dark theme gets a box it can read (the symbol was always black)
// Version: 1.10.0 - 2026-11-01 - GetNodeAtY is public: the row under a point, for a drop
//                  from another element
// Version: 1.9.0 - 2026-10-30 - SetNodeDragEnabled: rows dragged onto other rows, the target
//                  highlighted, onNodeDragAccept / onNodeDragDrop (declared since 1.0.0,
//                  never fired until now); Escape cancels the drag
// Version: 1.8.0 - 2026-10-22 - SetExpanderStyle: the expand button as an arrow (Chevron)
//                  instead of a +/- box, in SetExpanderArrowColor
// Version: 1.7.0 - 2026-10-19 - TreeNodeData::loading: a row whose children are being fetched
//                  slides a thin bar along its foot (SetLoadingBarColor); onDropFolderOfNode:
//                  the folder a node stands for, for a Save dialog's file icon dropped on it
//                  from another window or program
// Version: 1.6.0 - 2026-10-15 - SetFilterText: only the rows matching a text, expanded to them,
//                  and the tree put back when the filter ends (TreeNode::IsShown)
// Version: 1.5.0 - 2026-10-13 - the tree takes the keyboard focus; arrows, Page Up/Down, Home,
//                  End, Enter and Space act on the focused tree (UCKeys, every platform); a
//                  dashed focus ring on the focused row
// Version: 1.4.0 - 2026-10-12 - GetDropTargetNode, the row a drag would drop on
// Version: 1.3.1 - 2026-10-08 - describes itself to screen readers; default bodies mark
//                  unused parameters (void)
// Version: 1.3.0 - 2026-10-02 - GetRequiredWidth, the width the widest row on show needs
// Version: 1.2.1 - 2026-09-08 - "jump to first entry" also answers a click on an open parent
// Version: 1.2.0 - 2026-09-04 - the connecting lines are drawn (TreeLineStyle, SetLineColor);
//                  showRootLines has a setter and is read
// Version: 1.1.1 - 2026-09-01 - RemoveNode drops the selection, hover and focus pointers
//                  into the removed subtree
// Version: 1.0.0 - the tree view: rows with icons and text, expanders, check flags, lines
//                  (the numbers before 1.6.0 were given afterwards, from the framework changelog)
// Last Modified: 2026-12-30
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasScrollbar.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasTimer.h"
#include <chrono>
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>
#include <map>
#include <cstdint>

namespace UltraCanvas {

// ===== TREE VIEW ENUMS AND STRUCTURES =====

enum class TreeNodeState {
    Collapsed = 0,
    Expanded = 1,
    Leaf = 2        // No children, no expand/collapse button
};

enum class TreeSelectionMode {
    NoSelection = 0,        // No selection allowed
    Single = 1,     // Only one node can be selected
    Multiple = 2   // Multiple nodes can be selected
};

enum class TreeLineStyle {
    NoLine = 0,       // No connecting lines
    Dotted = 1,     // Dotted connecting lines
    Solid = 2       // Solid connecting lines
};

// How the expand button of a row with children looks
enum class TreeExpanderStyle {
    Box = 0,        // + or - in a square (the default)
    Chevron = 1     // an arrow: pointing right when closed, down when open
};

// ===== PER-ROW CHECK FLAG =====
// State of the optional checkbox a row carries when the tree runs with
// SetShowCheckboxes(true). Mixed is the parent state a partly-checked subtree
// produces while check propagation is on (see SetCheckPropagation).
enum class TreeCheckState {
    Unchecked = 0,
    Checked = 1,
    Mixed = 2
};

// ===== TREE SORT MODE =====
// Ordering applied to a node's children. LastAccess orders by TreeNodeData::accessSequence
// (largest first when ascending=false), which callers stamp when a value is touched.
// NB: value is NoSort (not "None") deliberately — <X11/Xlib.h>, pulled in by the
// Linux backend, #defines `None`, which would mangle an enumerator named None.
enum class TreeSortMode {
    NoSort = 0,      // preserve insertion order
    Alphabetic = 1,  // by display name (data.text), case-insensitive
    LastAccess = 2   // by data.accessSequence
};

// ===== SCROLL-TO-TOP BUTTON STYLE =====
// Look and thresholds of the floating buttons the tree draws over the
// bottom-right corner of its content area: "move to the top" (once the rows
// overflow the visible area and the view has been scrolled down) and, stacked
// directly above it, "go to the selected entry" (while the selected row is out
// of view). Both buttons share this style.
// See UltraCanvasTreeView::SetShowScrollToTopButton() and
// UltraCanvasTreeView::SetShowScrollToSelectionButton().
struct TreeScrollToTopStyle {
    int   size            = 24;    // button width/height in px
    int   margin          = 8;     // gap between a button and the content edges / the other button
    int   minHiddenRows   = 3;     // top button: show only when MORE than this many rows are out of view
    float cornerRadius    = 12.0f; // own corners: 0 => square; >= size/2 => fully rounded
    Color background      = Color(0x3C, 0x3C, 0x3C, 0xC0);  // translucent so rows stay readable
    Color hoverBackground = Color(0x1E, 0x1E, 0x1E, 0xF0);
    Color borderColor     = Color(0xFF, 0xFF, 0xFF, 0x60);
    Color arrowColor      = Colors::White;
};

struct TreeNodeIcon {
    std::string iconPath;
    int width = 16;
    int height = 16;
    bool visible = true;
    // A one-colour line icon (a black outline with no colours of its own):
    // drawn as a mask in the row's text colour (NodeTextColor), so it is the
    // theme's ink on any ground - light on a dark theme, the selection text
    // colour on the selected row - where drawn as it is it stays black. Leave
    // it false for a coloured icon, whose colours would all become the ink.
    bool drawnInTextColor = false;

    TreeNodeIcon() = default;
    TreeNodeIcon(const std::string& path, int w = 16, int h = 16) 
        : iconPath(path), width(w), height(h) {}
};

// ===== COLUMN CELL DATA =====
// One cell value for a column tree view (see UltraCanvasColumnsTreeView). The
// tree/name column reads its text from TreeNodeData::text; every other column
// reads its cell from TreeNodeData::cells, keyed by the column's id.
struct TreeCellData {
    std::string text;                          // cell text
    Color       textColor = Colors::Transparent; // Transparent => use the column's default color
    TreeCellData() = default;
    TreeCellData(std::string t, Color c = Colors::Transparent)
        : text(std::move(t)), textColor(c) {}
};

struct TreeNodeData {
    std::string nodeId;           // Unique identifier for the node
    std::string text;             // Display text
    TreeNodeIcon leftIcon;        // Optional icon on left side
    TreeNodeIcon rightIcon;       // Optional icon on right side
    bool enabled = true;          // Can be interacted with
    bool visible = true;          // Should be displayed
    bool showFirstChildOnExpand = true; // Per-node override of the tree's "jump to
                                        // first entry" behaviour: when false, selecting
                                        // /expanding this node does not jump to its first
                                        // child, so the node itself stays selected.
    Color textColor = Colors::Black;     // Text color (ARGB)
    Color backgroundColor = Colors::Transparent; // Background color (transparent by default)
    std::string tooltip;          // Shown while the pointer is on the row, in place of
                                  // the tree's own tooltip; plain text unless
                                  // SetTextIsMarkup(true), like the row's text
    void* userData = nullptr;     // Custom user data

    // ----- Optional check flag (drawn only while SetShowCheckboxes(true)) -----
    TreeCheckState checkState = TreeCheckState::Unchecked;
    bool showCheckbox = true;     // false: the row keeps the slot but draws no box
                                  // (a section header, a row that cannot be picked)

    // ----- Optional columns (used by column tree views, see UltraCanvasColumnsTreeView) -----
    // The base tree renders a single line from `text`. A column tree view treats
    // `text` as the tree/name column and reads `cells` (keyed by column id) for
    // every other column. `cells` is ignored by the base tree, so setting it is
    // always safe.
    std::map<std::string, TreeCellData> cells; // per-column values, keyed by TreeViewColumn::id
    bool  isGroupHeader = false;  // Render this row as a full-width section-header bar (Line/Loop/...)

    // Set/get a column cell by column id. The tree/name column uses `text`, not `cells`.
    void SetCell(const std::string& colId, std::string text, Color color = Colors::Transparent) {
        cells[colId] = TreeCellData(std::move(text), color);
    }
    const TreeCellData* GetCell(const std::string& colId) const {
        auto it = cells.find(colId);
        return it == cells.end() ? nullptr : &it->second;
    }
    // Ordering key for TreeSortMode::LastAccess. Callers stamp a monotonically
    // increasing value each time the variable is read/written so the most recently
    // accessed entries can float to the top.
    uint64_t accessSequence = 0;
    // The node's children are being fetched - a lazy-loading host waiting on a
    // server: the row slides a thin bar along its foot (the tree's
    // loadingBarColor) until the host clears this and redraws. In place of a
    // placeholder child whose text says "loading"; the host keeps such a child
    // only for the expand button, hidden (visible = false).
    bool loading = false;
    // The row reads as secondary - an entry the host normally leaves out (a
    // hidden folder shown because the user went there): its label is drawn in
    // the tree's dimmedTextColor, which follows the theme, instead of the
    // text colour. A textColor of its own and the selection text still win.
    bool dimmed = false;

    TreeNodeData() = default;
    TreeNodeData(const std::string& id, const std::string& displayText) 
        : nodeId(id), text(displayText) {}
};

// ===== TREE NODE CLASS =====
class TreeNode {
public:
    TreeNodeData data;
    TreeNodeState state;
    // Remembers that the node was expanded when its last child was removed,
    // so AddChild can restore the expanded state instead of collapsing.
    // Lazy-loading callers swap a placeholder child for the real children on
    // expansion; without this the node would silently snap shut.
    bool wasExpandedBeforeEmptied = false;
    // Set by UltraCanvasTreeView::SetFilterText on a row the filter leaves
    // out. It is kept apart from data.visible, which is the application's: a
    // filter must neither show a row the application hid nor forget that the
    // application hid it once the filter ends.
    bool hiddenByFilter = false;
    // Whether the node was expanded when the filter began - the state it
    // goes back to when the filter ends.
    bool expandedBeforeFilter = false;
    // Under SetTextIsMarkup(true) the filter matches what the row shows:
    // that text, and the data.text it was made from, so it is made again only
    // when the text changes - not for every row on every keystroke.
    std::string filterShownText;
    std::string filterShownSource;
    int level;                    // Depth in tree (0 = root level)
    bool selected;
    bool hovered;
    
    TreeNode* parent;
    std::vector<std::unique_ptr<TreeNode>> children;
    
    TreeNode(const TreeNodeData& nodeData, TreeNode* parentNode = nullptr);
    
    // ===== CHILD MANAGEMENT =====
    TreeNode* AddChild(const TreeNodeData& childData);
    
    void RemoveChild(const std::string& nodeId);
    
    TreeNode* FindChild(const std::string& nodeId);

    TreeNode* FindDescendant(const std::string& nodeId);

    TreeNode* FirstChild() { return children.empty() ? nullptr : children[0].get(); };
    // The first child on show (IsShown) - under a filter, perhaps not the first.
    TreeNode* FirstShownChild() {
        for (auto& child : children) if (child->IsShown()) return child.get();
        return nullptr;
    }

    // Sort direct children by data.text as a person reads it, in the interface's
    // language (UltraLocalisation::CompareText).
    // recursive=true also sorts every descendant level. ascending=false reverses.
    void SortChildNodes(bool recursive = false, bool ascending = true);

    // Sort direct children by the given mode (Alphabetic by data.text, or LastAccess
    // by data.accessSequence). TreeSortMode::NoSort is a no-op. recursive=true also sorts
    // every descendant level. ascending=false reverses the order.
    void SortChildNodes(TreeSortMode mode, bool recursive = false, bool ascending = true);

    // ===== STATE MANAGEMENT =====
    void Expand();
    
    void Collapse();
    
    void Toggle();

    bool HasChildren() const { return !children.empty(); }
    
    bool IsExpanded() const { return state == TreeNodeState::Expanded; }
    
    bool IsVisible() const;

    // The row itself is on show: hidden neither by the application
    // (data.visible) nor by the tree's filter. Says nothing about whether its
    // parents are expanded - that is IsVisible().
    bool IsShown() const { return data.visible && !hiddenByFilter; }
    
    // ===== UTILITY METHODS =====
    int GetVisibleChildCount() const;
    
    std::vector<TreeNode*> GetVisibleChildren();
};

// ===== TREE VIEW CLASS =====
class UltraCanvasTreeView : public UltraCanvasUIElement {
private:
    // ===== TREE VIEW SPECIFIC PROPERTIES =====
    std::unique_ptr<TreeNode> rootNode;
    bool rootVisible = true;      // false: the root's children are the top level
    TreeSelectionMode selectionMode;
    TreeLineStyle lineStyle;
    bool textIsMarkup = false;    // SetTextIsMarkup

    // The tooltip of the row under the pointer (TreeNodeData::tooltip) stands
    // in for the tree's own while the pointer is on that row: the row's text
    // in force ("" for none) and the tree's own tooltip content, put back after.
    std::string rowTooltipText;
    std::shared_ptr<TooltipContent> ownTooltipContent;
    void UpdateRowTooltip(const UCEvent& event, TreeNode* node);
    std::vector<TreeNode*> selectedNodes;
    TreeNode* hoveredNode;
    TreeNode* focusedNode;

    // SetFilterText: the text rows are matched against (empty: no filter)
    // and how many rows' own text matched it.
    std::string filterText;
    int filterMatchCount = 0;
    
    // Visual properties
    int rowHeight;                  // Height of each row in pixels
    int indentSize;                 // Indentation per level
    int iconSpacing;               // Space between icon and text
    int textPadding;               // Padding around text
    float fontSize = 12.0f;        // Row label font size
    bool fontSizeByHand = false;   // set by SetFontSize: ApplyTheme keeps it
    bool showRootLines;            // Show lines for root level
    bool showExpandButtons;        // Show +/- buttons
    bool showFirstChildOnExpand;   // auto open first child on expand node
    bool autoExpandSelectedNode;  // auto expand selected node
    bool showCheckboxes = false;   // draw a check flag on every row
    bool checkPropagation = true;  // checking a row checks its subtree, parents follow
    bool autoSortChildren = false; // keep children sorted alphabetically on insert
    bool autoSortAscending = true; // direction used by auto-sort

    // Active sort (applied by SetSortMode / re-applied by SortAllNodes)
    TreeSortMode sortMode = TreeSortMode::NoSort;
    bool sortAscending = true;

    // Colors
//    Color backgroundColor;       // Tree background color
    Color selectionColor;       // Selected row background
    Color hoverColor;           // Hovered row background
    Color lineColor;            // Connecting line color
    Color textColor;            // Default text color
    Color dimmedTextColor = Color(0x80, 0x80, 0x88); // a dimmed row's label (TreeNodeData::dimmed)
    Color expandButtonColor = Color(0xE0, 0xE0, 0xE0); // +/- node icon background
    Color expandButtonBorderColor = Colors::Gray;       // its 1 px border
    Color expandButtonSymbolColor = Colors::Black;      // the + / - itself
    TreeExpanderStyle expanderStyle = TreeExpanderStyle::Box;
    Color expanderArrowColor = Color(0x70, 0x70, 0x78);        // the Chevron style's arrow
    Color checkboxBackgroundColor = Colors::White;             // check flag box fill
    Color checkboxBorderColor = Color(0x70, 0x70, 0x78);       // check flag box outline
    Color checkboxCheckColor = Color(0x21, 0x7A, 0x35);        // tick / mixed square
    Color dropTargetColor = Color(0x33, 0x99, 0xFF, 0x66); // drag-drop target row
    // The bar a row whose children are being fetched (TreeNodeData::loading)
    // slides along its foot: the accent blue.
    Color loadingBarColor = Color(37, 99, 235, 255);
    // Keeps those bars sliding while one is on screen: a 40 ms timer started
    // by the frame that drew one and stopped by the first that drew none (and
    // by the destructor). The clock the bars' position follows.
    TimerId loadingTimer = InvalidTimerId;
    std::chrono::steady_clock::time_point loadingSince{};
    bool loadingDrawn = false;   // this frame drew a loading row
    void DrawLoadingBar(IRenderContext *ctx, int x, int nodeY, int width);
    void UpdateLoadingTicks();
    // The dashed outline round the focused row while the tree holds the
    // keyboard focus. Transparent (the default) picks a colour that shows on
    // the row: white on the selection background, the selection colour on
    // any other row.
    Color focusRingColor = Colors::Transparent;
    // The text of a selected row. Transparent (the default) picks white,
    // or black on a light selectionColor; the theme sets the colour
    // that reads on the accent (ThemeRoles::onAccent).
    Color selectionTextColor = Colors::Transparent;

    // The node currently highlighted as a drag-and-drop target, if any.
    TreeNode* dropTargetNode = nullptr;

    ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

    // Scrolling (using unified scrollbar)
    std::shared_ptr<UltraCanvasScrollbar> verticalScrollbar;

    // Scrolling
    int scrollOffsetY;             // Vertical scroll offset
    // Wheel scrolling normally goes through verticalScrollbar, which animates
    // itself. This drives the same glide for the direct ScrollBy() path used
    // when no scrollbar is up (see UltraCanvasSmoothScroll.h); everything that
    // positions the tree exactly — the scrollbar's own callback, revealing a
    // node, a rebuilt tree finding its place again — cancels it first.
    UltraCanvasSmoothScroll scrollAnim;
    int maxScrollY;                // Maximum scroll value

    // Rebuilding the rows in place (BeginRebuild / EndRebuild). While the
    // depth is above zero the tree is half-built - briefly empty, right after
    // SetRootNode - so it is not measured; EndRebuild() measures once and puts
    // the view back where these three recorded it.
    int rebuildDepth = 0;              // open BeginRebuild() calls
    int rebuildScrollOffset = 0;       // scrollOffsetY when the rebuild began
    std::string rebuildAnchorId;       // the row selected then, empty if none was on show
    int rebuildAnchorScreenY = 0;      // its height above the top of the view

    // Floating "move to the top" button (bottom-right of the content area)
    bool showScrollToTopButton = true;   // feature is on by default
    bool scrollToTopHovered = false;     // pointer currently over the button
    TreeScrollToTopStyle scrollToTopStyle;   // shared by both floating buttons

    // Floating "go to the selected entry" button, stacked above the top button
    bool showScrollToSelectionButton = true;   // feature is on by default
    bool scrollToSelectionHovered = false;     // pointer currently over the button

    // Dragging a row onto another (SetNodeDragEnabled). A press on a row is
    // a candidate; once the pointer travels NodeDragThreshold px with the
    // button down it is a drag, the row under the pointer that
    // onNodeDragAccept takes is drawn as the drop target (dropTargetNode),
    // and the release over it fires onNodeDragDrop.
    static constexpr int NodeDragThreshold = 6;
    bool nodeDragEnabled = false;
    TreeNode* dragCandidateNode = nullptr;   // the row pressed, null = none
    bool nodeDragActive = false;
    Point2Di nodeDragStart;
    
public:
    // ===== ACCESSIBILITY =====
    // A tree; like a list view, its nodes are drawn rather than elements.
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Tree; }

    // ===== EVENTS AND CALLBACKS =====
    std::function<void(TreeNode*)> onNodeSelected;
    std::function<void(TreeNode*)> onNodeDoubleClicked;
    std::function<void(TreeNode*)> onNodeExpanded;
    std::function<void(TreeNode*)> onNodeCollapsed;
    // A row's check flag changed - by a click on the box, the space bar, or one
    // of the Set*Checked calls. Fires once per node whose state actually moved,
    // propagated parents and children included.
    std::function<void(TreeNode*, TreeCheckState)> onNodeCheckChanged;
    // A row dragged onto another and released there (SetNodeDragEnabled):
    // the row dragged, then the row it was dropped on. Fired after the drag
    // has ended, so the handler may rebuild the tree.
    std::function<void(TreeNode*, TreeNode*)> onNodeDragDrop; // dragged, target
    // Whether `dragged` may be dropped on `target`: only a row it accepts is
    // drawn as the drop target and fires onNodeDragDrop. Unset, every row is
    // accepted but the dragged one and those inside it - a node cannot be
    // put into itself.
    std::function<bool(TreeNode* dragged, TreeNode* target)> onNodeDragAccept;
    // Files dragged in from elsewhere (the file list, another app) and dropped
    // on a node. `onFilesDragAccept` decides whether a node is a valid drop
    // target - only accepted nodes get the drop highlight. `onFilesDroppedOnNode`
    // performs the drop and returns whether it handled it.
    std::function<bool(TreeNode* target)> onFilesDragAccept;
    std::function<bool(TreeNode* target,
                       const std::vector<std::string>& files)> onFilesDroppedOnNode;
    // The row a drag over the tree would drop on right now - the one drawn
    // highlighted, which onFilesDragAccept accepted - or null. For a drag
    // that carries no files and so ends without a Drop (the file dialog's
    // Save icon, UltraCanvasFileDragIcon): its owner asks here on release.
    TreeNode* GetDropTargetNode() const { return dropTargetNode; }

    // ===== DRAGGING ROWS =====
    // Let the user drag a row onto another one (off by default, so a press
    // and a small slip of the mouse in a tree that does not reorder is still
    // only a click). The press selects the row as always; once the pointer
    // has travelled a few pixels with the button down, the row under it that
    // onNodeDragAccept takes is drawn as the drop target, a pointer past the
    // top or bottom edge scrolls a row at a time, and releasing over a target
    // fires onNodeDragDrop. Escape, or a release anywhere else, ends the drag
    // with nothing dropped. What a drop means - a move, a copy, a link - is
    // the handler's to do: the tree itself changes nothing.
    void SetNodeDragEnabled(bool enabled);
    bool IsNodeDragEnabled() const { return nodeDragEnabled; }
    // True from the moment a press became a drag until it ends.
    bool IsDraggingNode() const { return nodeDragActive; }
    // The row being dragged, or null when no drag is under way.
    TreeNode* GetDraggedNode() const { return nodeDragActive ? dragCandidateNode : nullptr; }
    // The local folder `node` stands for, or "" when it stands for none. Asked
    // when a Save dialog's file icon from another window or program is
    // dropped on a node onFilesDragAccept accepts (a Drop carrying
    // UCEvent::dropFolderReply): the file is saved in that folder.
    std::function<std::string(TreeNode* node)> onDropFolderOfNode;
    // Right mouse button released over a node. The event is passed along so a
    // handler can open a context menu at the pointer (event.pointerWindow).
    // A right press never changes the selection — the menu acts on the node
    // it was opened over, while the selected node stays where it was.
    std::function<void(TreeNode*, const UCEvent&)> onNodeRightClicked;
    
    // ===== CONSTRUCTOR =====
    UltraCanvasTreeView(const std::string& identifier, 
                       float x, float y, float w, float h);

    UltraCanvasTreeView(const std::string& identifier,
                        float w, float h);

    UltraCanvasTreeView(const std::string& identifier = "TreeView");
    ~UltraCanvasTreeView() override;

    // ===== TREE STRUCTURE MANAGEMENT =====
    TreeNode* SetRootNode(const TreeNodeData& rootData);
    
    TreeNode* GetRootNode() const { return rootNode.get(); }

    // Hide the root row and draw its children as the top level, so the tree
    // shows a forest rather than one node with everything under it. The root
    // still owns the nodes (SetRootNode / AddNode are unchanged) and is kept
    // expanded while it is hidden — it is simply never drawn, hit-tested or
    // counted as a row. Default: the root is visible.
    void SetRootVisible(bool visible);
    bool IsRootVisible() const { return rootVisible; }
    
    TreeNode* AddNode(const std::string& parentId, const TreeNodeData& nodeData);
    // Removes the node AND its whole subtree, dropping every pointer the view
    // holds into any of it (selection, hover, focus) - a node with children is
    // a normal thing to remove: a drive that was unmounted, a folder deleted
    // from under the tree.
    void RemoveNode(const std::string& nodeId);
    TreeNode* FindNode(const std::string& nodeId);
    // Shows or hides a node with its subtree (data.visible) and measures the
    // rows again, so the scrollbar and the scroll range follow at once. Use
    // it instead of setting node->data.visible by hand: that changes what is
    // drawn but leaves the scrollbar sized for the rows there were before.
    void SetNodeVisible(TreeNode* node, bool visible);
    // The row at element-local y (as scrolled: MapToLocal of a window
    // point), null below the last row - where something dragged from
    // another element (a list's row) is dropped. Null as well for a y outside
    // the rows' viewport: above it in the fixed header band, and below it in
    // the padding or on the bottom border, where Render draws no row either.
    TreeNode* GetNodeAtY(int y);

    // ===== REBUILDING THE ROWS IN PLACE =====
    // A tree built again from its source - a folder rescan, a refresh that
    // calls SetRootNode and AddNode for every row - used to throw the view
    // back to the top: SetRootNode leaves the tree empty for a moment, the
    // measure that follows finds no content at all, and the scroll offset is
    // clamped to 0, so once the rows come back the row the user had selected
    // is often off screen. Wrap the rebuild in BeginRebuild() / EndRebuild()
    // - or in a TreeRebuildScope, which does both - and the view stays where
    // the user left it:
    //   * while a rebuild is open the scrollbar is not re-measured, so a tree
    //     of n rows is measured once at the end instead of n times,
    //   * EndRebuild() puts the scroll offset back, and when the row that was
    //     selected is still there it is returned to the same height on screen,
    //     so rows added or removed above it do not shift it,
    //   * when another row is selected by the end of the rebuild (the account
    //     changed, the folder is gone), that row is scrolled into view instead.
    // Nothing else changes: the rows, the selection and the expanded state are
    // the caller's to set as before, and no callback fires. Calls nest, and
    // the outermost pair is the one that counts.
    void BeginRebuild();
    void EndRebuild();
    // True between BeginRebuild() and the EndRebuild() that closes it.
    bool IsRebuilding() const { return rebuildDepth > 0; }
    
    // ===== SELECTION MANAGEMENT =====
    void SelectNode(TreeNode* node, bool addToSelection = false);
    void DeselectNode(TreeNode* node);
    void ClearSelection();
    const std::vector<TreeNode*>& GetSelectedNodes() const { return selectedNodes; }
    TreeNode* GetFirstSelectedNode() const { return selectedNodes.empty() ? nullptr : selectedNodes[0]; }
    // The row the arrow keys continue from: the last row clicked or reached by
    // key. Null until a row was clicked or a key moved into the tree.
    TreeNode* GetFocusedNode() const { return focusedNode; }
    
    // ===== EXPANSION MANAGEMENT =====
    void ExpandNode(TreeNode* node);
    void CollapseNode(TreeNode* node);
    // Expand a collapsed node, collapse an expanded one - through ExpandNode /
    // CollapseNode, so onNodeExpanded / onNodeCollapsed always fire. Every
    // user gesture that toggles a node must go through here (or those two):
    // a bare TreeNode::Toggle() flips the state without notifying, and a
    // lazily-loaded tree then shows an expanded node with only its "..."
    // placeholder, because the host never got the callback that loads the
    // real children.
    void ToggleNode(TreeNode* node);
    void ExpandAll();
    void CollapseAll();

    // ===== FILTER =====
    // Show only the rows whose text contains `text` - in any case and any
    // script - with the rows above them, expanded so every match is on
    // screen, and the rows below a match (a heading that matches keeps its
    // entries; expand it to see them). The other rows are hidden, not
    // removed, and the tree scrolls to the top. An empty text ends the
    // filter: every row comes back, the tree takes back the expanded state it
    // had before the filter began, and the selected row - perhaps one picked
    // while filtering - is scrolled into view. Setting the same text again
    // applies it again, e.g. after rows were added. Only rows already in the
    // tree are searched: a lazily-loaded node's children are found once they
    // are loaded. A row the application hid (TreeNodeData::visible) stays
    // hidden either way. No callback fires: the rows the filter opens are not
    // the user's doing.
    void SetFilterText(const std::string& text);
    void ClearFilter() { SetFilterText(std::string()); }
    const std::string& GetFilterText() const { return filterText; }
    bool IsFiltered() const { return !filterText.empty(); }
    // How many rows' own text the filter matches (0 when there is no filter).
    int GetFilterMatchCount() const { return filterMatchCount; }

    // ===== VISUAL PROPERTIES =====
    void SetRowHeight(int height) { rowHeight = height; UpdateScrollbars(); }
    int GetRowHeight() const { return rowHeight; }

    // Restyle the vertical scrollbar after construction. The style was
    // previously only consumed once, inside CreateScrollbar(), so callers had
    // no way to change the track size / colours later. Re-applies to the live
    // scrollbar and re-measures so a new width takes effect immediately.
    void SetVerticalScrollbarStyle(const ScrollbarStyle& style);
    const ScrollbarStyle& GetVerticalScrollbarStyle() const { return scrollbarStyle; }
    
    void SetIndentSize(int size) { indentSize = size; }
    int GetIndentSize() const { return indentSize; }

    // A size set here is the tree's own: ApplyTheme keeps it while the
    // colours follow the theme.
    void SetFontSize(float size) {
        fontSize = size;
        if (!IsApplyingTheme()) fontSizeByHand = true;
        RequestRedraw();
    }
    float GetFontSize() const { return fontSize; }
    
    void SetSelectionMode(TreeSelectionMode mode);
    TreeSelectionMode GetSelectionMode() const { return selectionMode; }
    
    void SetLineStyle(TreeLineStyle style) { lineStyle = style; }
    TreeLineStyle GetLineStyle() const { return lineStyle; }

    // Whether the rows' text is Pango markup ("<b>New</b>", "Q&amp;A"): a
    // node's text and tooltip, and in UltraCanvasColumnsTreeView a cell's
    // text and a column's title. Off by default - the text is shown exactly
    // as it is written, so a name with <, > or & in it (std::vector<int>,
    // Order&, a file "Q&amp;A.txt") reads as it should. With it on, escape
    // those three (&lt; &gt; &amp;) in any text that is not meant as markup;
    // SetFilterText then matches what a row shows, not its tags.
    void SetTextIsMarkup(bool markup);
    bool GetTextIsMarkup() const { return textIsMarkup; }
    
    void SetShowExpandButtons(bool show) { showExpandButtons = show; RequestRedraw(); }
    bool GetShowExpandButtons() const { return showExpandButtons; }

    // The expand button's look: Box, + or - in a square (the default), or
    // Chevron, an arrow pointing right on a closed row and down on an open
    // one, drawn in the arrow colour. A click on it acts the same either way.
    void SetExpanderStyle(TreeExpanderStyle style) { expanderStyle = style; RequestRedraw(); }
    TreeExpanderStyle GetExpanderStyle() const { return expanderStyle; }
    void SetExpanderArrowColor(const Color& color) { expanderArrowColor = color; RequestRedraw(); }
    const Color& GetExpanderArrowColor() const { return expanderArrowColor; }

    // Connect the TOP-LEVEL rows to each other as well, the way a file manager
    // does: a trunk down the left margin with a stub into every top-level row.
    // The rows move one indent to the right to make room for it, so the gutter
    // is only taken while the lines are actually drawn — it does nothing under
    // TreeLineStyle::NoLine, nor on a tree whose root is visible, where the root
    // row already is the trunk every other row hangs from. Default: on.
    void SetShowRootLines(bool show) { showRootLines = show; RequestRedraw(); }
    bool GetShowRootLines() const { return showRootLines; }

    // ===== CHECK FLAGS =====
    // Draw a check flag on every row, between the expand button and the icon,
    // turning the tree into a multi-select list of flags that is independent of
    // the row selection (which keeps working as before). Default: off.
    void SetShowCheckboxes(bool show) { showCheckboxes = show; RequestRedraw(); }
    bool GetShowCheckboxes() const { return showCheckboxes; }

    // With propagation on (the default), checking a row checks its whole subtree
    // and every ancestor becomes Checked or Mixed to match; with it off, each row
    // carries its own flag and nothing else moves.
    void SetCheckPropagation(bool enable) { checkPropagation = enable; }
    bool GetCheckPropagation() const { return checkPropagation; }

    void SetNodeCheckState(TreeNode* node, TreeCheckState state);
    void SetNodeChecked(TreeNode* node, bool checked) {
        SetNodeCheckState(node, checked ? TreeCheckState::Checked : TreeCheckState::Unchecked);
    }
    void SetNodeChecked(const std::string& nodeId, bool checked);
    // Unchecked/Mixed -> Checked, Checked -> Unchecked (what a click on the box does).
    void ToggleNodeCheck(TreeNode* node);
    TreeCheckState GetNodeCheckState(TreeNode* node) const {
        return node ? node->data.checkState : TreeCheckState::Unchecked;
    }
    bool IsNodeChecked(TreeNode* node) const {
        return node && node->data.checkState == TreeCheckState::Checked;
    }
    // Every fully checked node, in display order. Mixed parents are not included.
    std::vector<TreeNode*> GetCheckedNodes() const;
    void SetAllChecked(bool checked);

    // "Jump to first entry": expanding a parent - by its button, a double
    // click or Enter - selects its first child, and so does a single click on
    // a parent that is already open; the arrow keys step over open parents.
    // For a tree whose headings have no content of their own (a settings
    // tree, where a heading shows its first sub page) the heading is then
    // never the row left selected. A node opts out through
    // TreeNodeData::showFirstChildOnExpand.
    void SetShowFirstChildOnExpand(bool show) { showFirstChildOnExpand = show; }
    bool GetShowFirstChildOnExpand() const { return showFirstChildOnExpand; }

    void SetAutoExpandSelectedNode(bool expand) {
        autoExpandSelectedNode = expand;
    }
    bool GetAutoExpandSelectedNode() const { return autoExpandSelectedNode; }

    // ===== COLOR PROPERTIES =====
    void SetSelectionColor(const Color &color) { selectionColor = color; }
    // The text of a selected row - every cell of it, over a node's or a
    // cell's own colour, so the whole row reads on the selection.
    // Colors::Transparent, the default, picks white, or black on a selection
    // too light for white (under 3:1) - see SelectedRowTextColor
    void SetSelectionTextColor(const Color &color) { selectionTextColor = color; RequestRedraw(); }
    Color GetSelectionTextColor() const { return selectionTextColor; }
    // The text colour a selected row is drawn in: the one set, else white,
    // or black on a selection too light for white (under 3:1).
    Color SelectedRowTextColor() const;
    void SetHoverColor(const Color &color) { hoverColor = color; }
    // The focus ring's colour; Colors::Transparent restores the automatic
    // choice (white on a selected row, the selection colour elsewhere).
    void SetFocusRingColor(const Color &color) { focusRingColor = color; RequestRedraw(); }
    // The bar a loading row (TreeNodeData::loading) slides along its foot.
    void SetLoadingBarColor(const Color &color) { loadingBarColor = color; RequestRedraw(); }
    const Color& GetLoadingBarColor() const { return loadingBarColor; }
    const Color& GetFocusRingColor() const { return focusRingColor; }
    void SetLineColor(const Color &color) { lineColor = color; }
    void SetTextColor(const Color &color) { textColor = color; }
    Color GetSelectionColor() const { return selectionColor; }
    Color GetHoverColor() const { return hoverColor; }
    Color GetLineColor() const { return lineColor; }
    Color GetTextColor() const { return textColor; }
    void SetDimmedTextColor(const Color &color) { dimmedTextColor = color; RequestRedraw(); }
    Color GetDimmedTextColor() const { return dimmedTextColor; }
    void SetExpandButtonColor(const Color &color) { expandButtonColor = color; }
    // The +/- box whole: its fill, its border and the + / - (TreeExpanderStyle::Box).
    void SetExpandButtonColors(const Color& fill, const Color& border, const Color& symbol) {
        expandButtonColor = fill;
        expandButtonBorderColor = border;
        expandButtonSymbolColor = symbol;
        RequestRedraw();
    }
    void SetCheckboxColors(const Color& background, const Color& border, const Color& check) {
        checkboxBackgroundColor = background;
        checkboxBorderColor = border;
        checkboxCheckColor = check;
    }

    // ===== SORTING =====
    // Persistent option: keep children alphabetically sorted as nodes are added.
    void SetAutoSortChildren(bool enable, bool ascending = true);
    bool GetAutoSortChildren() const { return autoSortChildren; }

    // Sort the whole tree by the given mode and remember it as the active sort
    // (re-applied by SortAllNodes()). Pass TreeSortMode::NoSort to leave order as-is.
    void SetSortMode(TreeSortMode mode, bool ascending = true);
    TreeSortMode GetSortMode() const { return sortMode; }
    bool GetSortAscending() const { return sortAscending; }

    // On-demand sort of a specified node's children (no-op if not found / null).
    void SortNodeChildren(const std::string& nodeId, bool recursive = false, bool ascending = true);
    void SortNodeChildren(TreeNode* node, bool recursive = false, bool ascending = true);

    // Convenience: sort the entire tree from the root, recursively.
    void SortAllNodes(bool ascending = true);

    // ===== SCROLLING =====
    // Scroll `node`'s row into view, by the shortest move that shows it whole.
    // A row with no place on screen - under a collapsed parent, hidden by the
    // application or by a filter - is left alone, since no scroll position
    // shows it; ScrollToSelection() opens the parents of the selected row
    // first and is what reveals one. The rows are measured first, so a row
    // that came on show since the last frame is reached as well.
    void ScrollTo(TreeNode* node);
    void ScrollBy(int deltaY);
    // Jump back to the first row (animated when the scrollbar has smooth scrolling on).
    void ScrollToTop();
    // Bring the first selected node into the middle of the view, expanding its
    // collapsed ancestors first (animated when the scrollbar has smooth
    // scrolling on). Does nothing without a selection.
    void ScrollToSelection();

    // ===== MEASURING =====
    // The width the tree needs to show its widest row in full: from its left
    // edge to the end of the longest label (indent, expander and check-flag
    // slots, left icon and text), plus its right padding and border, the right
    // icon of that row and the vertical scrollbar while one is shown. Only the
    // rows on show count - the children of a collapsed node do not. Text is
    // measured with `ctx`, or the window's render context when null; returns 0
    // when neither is there yet (the tree is not in a window), so a caller that
    // sizes a pane from it can try again once the window is up.
    int GetRequiredWidth(IRenderContext* ctx = nullptr);

    // ===== SCROLL-TO-TOP BUTTON =====
    // A floating "move to the top" button drawn over the bottom-right corner of
    // the content area. It appears once the view is scrolled down AND more than
    // TreeScrollToTopStyle::minHiddenRows rows are outside the visible area, and
    // always rests in that corner. Enabled by default.
    void SetShowScrollToTopButton(bool show);
    bool GetShowScrollToTopButton() const { return showScrollToTopButton; }

    void SetScrollToTopButtonStyle(const TreeScrollToTopStyle& style);
    const TreeScrollToTopStyle& GetScrollToTopButtonStyle() const { return scrollToTopStyle; }

    // The theme's roles onto the tree's colours: the well behind the rows
    // with the control border round it, ink for the labels at the body size
    // (a size set with SetFontSize stays),
    // the accent for the selection with the text on the accent (under a dark
    // theme the soft accent with ink, so a coloured icon on the selected row
    // keeps its contrast; "tree.selection" and "tree.on-selection" where a
    // theme names them), the hover fill, the control border for
    // the lines, the raised surface for the +/- box with ink in it, muted
    // ink for a chevron, the well and the accent for the check flags, the
    // accent for a drop target and the loading bar; the floating buttons in
    // muted ink with the panel for their arrow; the scrollbar from
    // ScrollbarStyle::FromTheme. The tree has no style struct, so a colour
    // set by hand does not stop the following: an application that styles
    // the tree itself calls SetFollowTheme(false)
    void ApplyTheme(const UltraCanvasTheme& theme) override;

    // True while the button is actually on screen (feature enabled, view scrolled
    // down AND enough rows hidden). Useful for tests and for callers that draw
    // their own overlay.
    bool IsScrollToTopButtonActive() const;

    // Element-local rect the button occupies right now; empty when not active.
    Rect2Di GetScrollToTopButtonRect() const;

    // ===== SCROLL-TO-SELECTION BUTTON =====
    // A floating "go to the selected entry" button (a dot with an arrow pointing
    // at it), stacked directly above the scroll-to-top button's corner slot. It
    // appears while a node is selected and its row is not fully on screen -
    // scrolled away, or hidden under a collapsed parent. Clicking it calls
    // ScrollToSelection(). Shares the scroll-to-top button's style. Enabled by
    // default.
    void SetShowScrollToSelectionButton(bool show);
    bool GetShowScrollToSelectionButton() const { return showScrollToSelectionButton; }

    // True while the button is actually on screen.
    bool IsScrollToSelectionButtonActive() const;

    // Element-local rect the button occupies right now; empty when not active.
    Rect2Di GetScrollToSelectionButtonRect() const;


    // ===== EVENT HANDLING =====
    bool OnEvent(const UCEvent& event) override;
    // A finger's drag scrolls the rows (UltraCanvasUIElement); one that
    // starts on a scrollbar is the bar's.
    bool CanScrollByTouch(int dx, int dy) const override;
    bool ScrollByTouch(int dx, int dy) override;
    bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;
    // The tree takes the keyboard focus - by Tab, or by a click on it - and
    // while it holds it the arrow keys move the selection: Up / Down to the
    // previous / next row, Left collapses or goes to the parent, Right expands
    // or goes to the first child, Page Up / Page Down move a page of rows,
    // Home / End go to the first / last row, Enter toggles a parent (and fires
    // onNodeDoubleClicked), Space toggles the check flag or selects the row.
    // The row the keys continue from carries a dashed focus ring while the
    // tree is focused (SetFocusRingColor), so it is told from a row that is
    // merely selected.
    // With no row focused yet, Down / Home start at the first row and Up / End
    // at the last. A handled key returns true so a scrolling parent does not
    // act on it too.
    bool AcceptsFocus() const override { return true; }
    
    // ===== RENDERING =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

    // ===== LAYOUT (CSS Measure/Arrange) =====
    // TreeView is externally sized (explicit size or parent stretch); it has no
    // intrinsic size, so the base block measure is sufficient. We only hook
    // Arrange to recompute scrollbar geometry against the resolved finalBounds.
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

// ==== WINDOW PROPAGATION =====
    void SetWindow(UltraCanvasWindowBase* win) override;
    void ForgetDestroyedWindow() override;

protected:
    // ===== ROW GEOMETRY =====
    // The expand/collapse button lives in a fixed-width slot at the left of every
    // row - reserved whether or not the node has children, so a leaf's icon and
    // label line up with those of its expandable siblings instead of sliding one
    // button-width to the left.
    static constexpr int kExpanderSlot = 16;         // width reserved on every row
    static constexpr int kExpanderButtonOffset = 6;  // button x inside the slot
    static constexpr int kExpanderButtonSize = 12;   // button width/height
    // The check flag takes its own slot right after the expander one, again on
    // every row, so a row that carries no box still lines up with one that does.
    // The lead keeps the box clear of the expand button, which overruns its own
    // slot by two pixels.
    static constexpr int kCheckboxSize = 14;
    static constexpr int kCheckboxLead = 4;                             // gap before the box
    static constexpr int kCheckboxSlot = kCheckboxLead + kCheckboxSize; // box + that gap

    // ===== ROW RENDERING EXTENSION POINTS =====
    // Hooks that let a subclass (e.g. UltraCanvasColumnsTreeView) customise how a
    // row is drawn without re-implementing the whole RenderNode traversal.

    // Draw a row that occupies the entire width (e.g. a section-header bar) instead
    // of the normal background/expander/label. Return true if the row was fully
    // handled, in which case RenderNode skips its own drawing for this node.
    virtual bool RenderNodeFullRow(IRenderContext* ctx, TreeNode* node, int nodeY,
                                   const Rect2Di& contentRect, int rowWidth) { (void)ctx; (void)node; (void)nodeY; (void)contentRect; (void)rowWidth; return false; }

    // Draw the row's content to the right of the expander/left-icon. The base draws
    // a single text run + optional right icon (Classic). Subclasses override to draw
    // columns.
    virtual void RenderNodeLabel(IRenderContext* ctx, TreeNode* node, int nodeY,
                                 int textX, int nodeWidth, int sbWidth,
                                 const Rect2Di& contentRect);

    // ===== OPTIONAL FIXED HEADER BAND =====
    // Height (px) of a fixed header band drawn at the top of the content area; the
    // rows scroll beneath it. The base tree has no header, so this returns 0 and
    // every layout/scroll/hit-test calculation below becomes a no-op. A subclass
    // (e.g. UltraCanvasColumnsTreeView) overrides both to draw column titles.
    virtual int  GetHeaderHeight() const { return 0; }
    virtual void RenderHeader(IRenderContext* ctx, const Rect2Di& headerRect) { (void)ctx; (void)headerRect; }

    // Read-only access for subclass renderers.
    int   GetTextPadding() const { return textPadding; }
    // The colour a node's label takes: on a selected row the selection text
    // colour (SelectedRowTextColor), so it reads on the selection; else the
    // node's own, else the muted colour on a dimmed row, else the tree's
    // text colour
    Color NodeTextColor(const TreeNode* node) const {
        if (node->selected) return SelectedRowTextColor();
        if (node->data.textColor != Colors::Black) return node->data.textColor;
        if (node->data.dimmed) return dimmedTextColor;
        return textColor;
    }
    // Draws a node's left or right icon into `rect`: as it is, or in the
    // row's text colour when the icon says so (drawnInTextColor).
    void DrawNodeIcon(IRenderContext* ctx, const TreeNode* node, const TreeNodeIcon& icon,
                      const Rect2Dd& rect) const;
    Color GetExpandButtonColor() const { return expandButtonColor; }
    Color GetExpandButtonBorderColor() const { return expandButtonBorderColor; }
    Color GetExpandButtonSymbolColor() const { return expandButtonSymbolColor; }
    // Width reserved on the right for the vertical scrollbar (0 when hidden).
    int   GetVerticalScrollbarWidth() const {
        return (verticalScrollbar && verticalScrollbar->IsVisible()) ? verticalScrollbar->GetWidth() : 0;
    }
    // Recompute scrollbar geometry (e.g. after a subclass changes GetHeaderHeight()).
    void  UpdateScrollbars();

private:
    // `node` and every descendant of it, appended to `out`. Used by RemoveNode
    // to find the pointers a subtree removal invalidates.
    static void CollectSubtree(TreeNode* node, std::vector<TreeNode*>& out);

    // ===== FILTER =====
    // Record every node's expanded state before a filter begins.
    static void SaveExpansionBeforeFilter(TreeNode* node);
    // Apply filterText to `node` and its subtree; `ancestorMatches` when a row
    // above it matched. Returns whether the node or a row below it matched.
    bool FilterSubtree(TreeNode* node, bool ancestorMatches);
    // Show every row again and restore the expanded state saved before.
    static void EndFilter(TreeNode* node);

    // ===== SCROLLBAR MANAGEMENT =====
    void CreateScrollbar();

    void ClampScrollOffset();

    // The height the rows are shown in: the content box (the element without
    // its border and padding), less the fixed header band - exactly what
    // Render() clips them to. Every measure of what fits, every scroll that
    // reveals a row and every page of rows is taken from this, not from
    // GetHeight(), which counts the border and the padding as room for rows.
    int GetRowsViewHeight() const;

    int GetTotalVisibleHeight();

    // ===== FLOATING SCROLL BUTTONS =====
    void RenderScrollToTopButton(IRenderContext* ctx);
    void RenderScrollToSelectionButton(IRenderContext* ctx);
    // Rounded backdrop shared by both floating buttons.
    void RenderFloatingButtonFrame(IRenderContext* ctx, const Rect2Di& r, bool hovered);
    // The rect of the floating button in corner slot `slot` (0 = bottom-right
    // corner, 1 = directly above it).
    Rect2Di GetFloatingButtonSlotRect(int slot) const;
    // Consume pointer events that land on either button (hover tracking + click).
    // Returns true when the event was handled and must not reach the rows.
    bool HandleScrollToTopButtonEvent(const UCEvent& event);
    // Display y (content coordinates) of `node`, or -1 when its row is not on
    // show (a collapsed or hidden ancestor, or filtered out).
    int FindShownNodeY(const TreeNode* node) const;

    int GetNodeDisplayY(TreeNode* node);
    
    // `pipes` carries one flag per drawn level down to this row, the top level
    // included: pipes[k] is true when the row's ancestor at display level k still
    // has a sibling row coming below, i.e. that level's vertical connector runs
    // through the row being drawn. pipes.size() == level + 1, and pipes[level] is
    // the node's own flag - false on the last visible child of its parent, which
    // is where its trunk stops.
    void RenderNode(IRenderContext *ctx, TreeNode* node, int& currentY, int level,
                    const Rect2Di& contentRect, std::vector<bool>& pipes);

    // Draw the visible children of `node` (which sits at display level `level`,
    // -1 for a hidden root whose children are the top level), pushing their
    // shared connector column onto `pipes` for the duration.
    void RenderChildNodes(IRenderContext *ctx, TreeNode* node, int& currentY, int level,
                          const Rect2Di& contentRect, std::vector<bool>& pipes);

    // ===== ROW / LINE GEOMETRY =====
    // Left margin the root-level connectors live in: one indent while they are
    // drawn, nothing otherwise, so a tree without them starts at the content edge.
    // A visible root is a single top-level row that already carries the trunk for
    // everything below it, so there is nothing for a root-level connector to join
    // and no gutter is taken.
    int  GetRootGutter() const {
        return (showRootLines && !rootVisible && lineStyle != TreeLineStyle::NoLine)
                       ? indentSize : 0;
    }
    // X where the row drawn at display level `level` starts (its expander slot).
    int  GetRowOriginX(const Rect2Di& contentRect, int level) const {
        return contentRect.x + GetRootGutter() + level * indentSize;
    }
    // X of the vertical connector that joins the node drawn at display level
    // `level` to its children: the centre of that node's expander slot. Level -1
    // is the root-level trunk, which lives in the gutter above.
    int  GetTreeLineX(const Rect2Di& contentRect, int level) const;
    void DrawTreeLineV(IRenderContext* ctx, int x, int yFrom, int yTo);
    void DrawTreeLineH(IRenderContext* ctx, int y, int xFrom, int xTo);

    void ExpandNodeRecursive(TreeNode* node);
    void CollapseNodeRecursive(TreeNode* node);

    // ===== CHECK FLAGS =====
    // The box of the row starting at `rowOriginX`, or an empty rect when this row
    // draws none.
    Rect2Di GetCheckboxRect(TreeNode* node, int rowOriginX, int nodeY) const;
    void RenderCheckbox(IRenderContext* ctx, TreeNode* node, const Rect2Di& box);
    // Force `state` on the node and everything under it (propagation on).
    void ApplyCheckStateToSubtree(TreeNode* node, TreeCheckState state);
    // Walk up from `node`, setting each parent to Checked / Unchecked / Mixed
    // after its children.
    void RefreshAncestorCheckStates(TreeNode* node);
    // Set one node's state, firing onNodeCheckChanged only on a real change.
    void AssignCheckState(TreeNode* node, TreeCheckState state);
    
    // ===== EVENT HANDLERS =====
    bool HandleMouseDown(const UCEvent& event);
    bool HandleMouseMove(const UCEvent& event);
    bool HandleMouseUp(const UCEvent& event);
    bool HandleMouseDoubleClick(const UCEvent& event);
    bool HandleMouseWheel(const UCEvent& event);
public:
    // A wheel event's measured travel scrolls the rows (UltraCanvasUIElement)
    bool OnWheelTravel(const UCEvent& event) override;
private:
    bool HandleKeyDown(const UCEvent& event);
    bool HandleDragOver(const UCEvent& event);
    bool HandleDrop(const UCEvent& event);
    // Dragging rows: whether `target` takes `dragged` (onNodeDragAccept, or
    // any row outside the dragged one's subtree), the target under the
    // pointer while dragging, and the end of a drag - dropped or not.
    bool NodeDragAccepts(TreeNode* dragged, TreeNode* target) const;
    void UpdateNodeDragTarget(const UCEvent& event);
    void EndNodeDrag();
    
    void NavigateUp();
    void NavigateDown();
    // Page Up / Page Down: as many rows as the view shows at once, clamped to
    // the first / last row.
    void NavigatePageUp();
    void NavigatePageDown();
    // Select `node`, make it the row the keys continue from, scroll it into
    // view and, with SetAutoExpandSelectedNode(true), open it. Every key that
    // moves the selection ends here.
    void MoveFocusTo(TreeNode* node);
    // An open parent the arrow keys pass over under "jump to first entry".
    bool IsSteppedOverByKeys(const TreeNode* node) const;
    
    // The rows on show, top to bottom: the hidden root is not one of them, and
    // neither is anything under a collapsed parent.
    std::vector<TreeNode*> GetVisibleNodeList();
    TreeNode* GetPreviousVisibleNode(TreeNode* current);
    TreeNode* GetNextVisibleNode(TreeNode* current);
    TreeNode* GetFirstVisibleNode();
    TreeNode* GetLastVisibleNode();

    // When a parent node (one that has children) is the bottom-most visible row,
    // nudge the scroll position down by a single row so the user can see that
    // more entries exist below it. Leaf nodes (no children) are left untouched.
    void ScrollDownIfLastVisibleParent(TreeNode* node);

    void ExpandFirstChildNode(TreeNode *node);
    void BuildVisibleNodeList(TreeNode* node, std::vector<TreeNode*>& list);
};

// ===== REBUILD SCOPE =====
// BeginRebuild() / EndRebuild() around a block, so an early return or an
// exception cannot leave a tree unmeasured:
//
//     {
//         TreeRebuildScope keepTheView(*folderTree);
//         folderTree->SetRootNode(...);
//         for (const Folder& folder : folders) folderTree->AddNode(...);
//     }   // measured once here, and the view is back where it was
class TreeRebuildScope {
public:
    explicit TreeRebuildScope(UltraCanvasTreeView& tree) : tree(tree) { tree.BeginRebuild(); }
    ~TreeRebuildScope() { End(); }
    TreeRebuildScope(const TreeRebuildScope&) = delete;
    TreeRebuildScope& operator=(const TreeRebuildScope&) = delete;

    // End the rebuild here instead of at the end of the block - for a caller
    // that goes on to measure the tree once the rows are back. Its required
    // width counts the vertical scrollbar, and EndRebuild() is what decides
    // whether there is one. Calling it again, or letting the destructor run
    // after it, does nothing.
    void End() {
        if (!open) return;
        open = false;
        tree.EndRebuild();
    }

private:
    UltraCanvasTreeView& tree;
    bool open = true;
};

// ===== FACTORY FUNCTIONS =====
//std::shared_ptr<UltraCanvasTreeView> CreateTreeView(
//    const std::string& identifier, float x, float y, float w, float h) {
//    return std::make_shared<UltraCanvasTreeView>(identifier, x, y, w, h);
//}

// ===== CONVENIENCE BUILDER CLASS =====
class TreeViewBuilder {
private:
    std::shared_ptr<UltraCanvasTreeView> treeView;
    
public:
    TreeViewBuilder(const std::string& identifier, float x, float y, float w, float h) {
        treeView = std::make_shared<UltraCanvasTreeView>(identifier, x, y, w, h);
        //treeView = CreateTreeView(identifier, x, y, w, h);
    }
    
    TreeViewBuilder& SetRowHeight(int height) {
        treeView->SetRowHeight(height);
        return *this;
    }
    
    TreeViewBuilder& SetIndentSize(int size) {
        treeView->SetIndentSize(size);
        return *this;
    }
    
    TreeViewBuilder& SetSelectionMode(TreeSelectionMode mode) {
        treeView->SetSelectionMode(mode);
        return *this;
    }
    
    TreeViewBuilder& SetLineStyle(TreeLineStyle style) {
        treeView->SetLineStyle(style);
        return *this;
    }

    TreeViewBuilder& SetShowRootLines(bool show) {
        treeView->SetShowRootLines(show);
        return *this;
    }

    TreeViewBuilder& SetShowCheckboxes(bool show) {
        treeView->SetShowCheckboxes(show);
        return *this;
    }

    TreeViewBuilder& OnNodeCheckChanged(std::function<void(TreeNode*, TreeCheckState)> callback) {
        treeView->onNodeCheckChanged = callback;
        return *this;
    }

    TreeViewBuilder& SetAutoSortChildren(bool enable, bool ascending = true) {
        treeView->SetAutoSortChildren(enable, ascending);
        return *this;
    }

    TreeViewBuilder& SetShowScrollToTopButton(bool show) {
        treeView->SetShowScrollToTopButton(show);
        return *this;
    }

    TreeViewBuilder& SetScrollToTopButtonStyle(const TreeScrollToTopStyle& style) {
        treeView->SetScrollToTopButtonStyle(style);
        return *this;
    }

    TreeViewBuilder& SetShowScrollToSelectionButton(bool show) {
        treeView->SetShowScrollToSelectionButton(show);
        return *this;
    }

    TreeViewBuilder& SetColors(const Color& bg, const Color& selection, const Color& hover, const Color& text) {
        treeView->SetBackgroundColor(bg);
        treeView->SetSelectionColor(selection);
        treeView->SetHoverColor(hover);
        treeView->SetTextColor(text);
        return *this;
    }
    
    TreeViewBuilder& OnNodeSelected(std::function<void(TreeNode*)> callback) {
        treeView->onNodeSelected = callback;
        return *this;
    }
    
    TreeViewBuilder& OnNodeDoubleClicked(std::function<void(TreeNode*)> callback) {
        treeView->onNodeDoubleClicked = callback;
        return *this;
    }
    
    TreeViewBuilder& OnNodeExpanded(std::function<void(TreeNode*)> callback) {
        treeView->onNodeExpanded = callback;
        return *this;
    }
    
    TreeViewBuilder& OnNodeCollapsed(std::function<void(TreeNode*)> callback) {
        treeView->onNodeCollapsed = callback;
        return *this;
    }
    
    TreeViewBuilder& OnNodeRightClicked(std::function<void(TreeNode*, const UCEvent&)> callback) {
        treeView->onNodeRightClicked = callback;
        return *this;
    }
    
    std::shared_ptr<UltraCanvasTreeView> Build() {
        return treeView;
    }
};

} // namespace UltraCanvas

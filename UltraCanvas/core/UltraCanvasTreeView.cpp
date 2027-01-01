// core/UltraCanvasTreeView.cpp
// Hierarchical tree view with icons and text for each row
// The history is in the header (include/UltraCanvasTreeView.h).
// Version: 1.24.1 - Space with Super or Alt held is not the tree's key; Ctrl+Space only adds to a multi-selection
// Version: 1.24.0 - the room beside the scrollbar is ScrollbarStyle::Gutter(), placed again when it changed
// Version: 1.23.1 - SortChildNodes: names are in the order of the interface's language, accents with their letter
// Version: 1.23.0 - OnWheelTravel: a wheel event's measured travel scrolls the rows (ScrollByTravel)
// Version: 1.22.0 - ForgetDestroyedWindow reaches its scrollbar, which SetWindow reaches too
// Version: 1.21.0 - ScrollTo measures the rows first: a row that came on show since the last
//                  frame (its parent opened through TreeNode::Expand) is reached, not stopped
//                  short of at the old end of the list
// Version: 1.20.0 - a finger's drag scrolls the rows; one on the scrollbar is the bar's
// Version: 1.19.0 - SetNodeVisible: shows / hides a node and measures the rows again
// Version: 1.18.0 - the stock selection blue drawn as the theme's accent (UltraCanvasTheme::Accented)
// Version: 1.17.0 - SelectedRowTextColor: a selected row's text contrasts with the selection
// Version: 1.11.0 - the +/- box in its own border and symbol colours (SetExpandButtonColors)
// Version: 1.8.0 - TreeExpanderStyle::Chevron, the expand button as an arrow
// Version: 1.7.0 - a loading row (TreeNodeData::loading) slides a thin bar along its foot
// Version: 1.6.0 - SetFilterText: rows hidden by a filter (TreeNode::IsShown)
// Version: 1.5.0 - keys read UCKeys and work once the tree is focused; focus ring
// Version: 1.3.0 - GetRequiredWidth, the width the widest row on show needs
#include "UltraCanvasTreeView.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasTooltipManager.h"
#include "HTMLReader/HTMLDocument.h"   // HTML::ExtractPlainText: what a markup row shows
#include "UltraLocalisation/UltraLocalisation.h"
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>
#include <algorithm>
#include <cmath>

namespace UltraCanvas {
    TreeNode::TreeNode(const TreeNodeData &nodeData, TreeNode *parentNode)
            : data(nodeData), parent(parentNode) {
        state = TreeNodeState::Leaf;
        level = parent ? parent->level + 1 : 0;
        selected = false;
        hovered = false;
    }

    TreeNode *TreeNode::AddChild(const TreeNodeData &childData) {
        auto child = std::make_unique<TreeNode>(childData, this);
        TreeNode *childPtr = child.get();
        children.push_back(std::move(child));

        // Update state if this was a leaf node, restoring the expanded state
        // if the node only became a leaf by having all its children removed
        // while expanded (e.g. a lazy-load placeholder being swapped out).
        if (state == TreeNodeState::Leaf) {
            state = wasExpandedBeforeEmptied ? TreeNodeState::Expanded
                                             : TreeNodeState::Collapsed;
        }
        wasExpandedBeforeEmptied = false;

        return childPtr;
    }

    void TreeNode::RemoveChild(const std::string &nodeId) {
        children.erase(
                std::remove_if(children.begin(), children.end(),
                               [&nodeId](const std::unique_ptr<TreeNode> &child) {
                                   return child->data.nodeId == nodeId;
                               }),
                children.end()
        );

        // Update state if no more children. Remember an expanded state so it
        // survives a transient empty phase (see wasExpandedBeforeEmptied).
        if (children.empty() && state != TreeNodeState::Leaf) {
            wasExpandedBeforeEmptied = (state == TreeNodeState::Expanded);
            state = TreeNodeState::Leaf;
        }
    }

    TreeNode *TreeNode::FindChild(const std::string &nodeId) {
        for (auto &child: children) {
            if (child->data.nodeId == nodeId) {
                return child.get();
            }
        }
        return nullptr;
    }

    TreeNode *TreeNode::FindDescendant(const std::string &nodeId) {
        if (data.nodeId == nodeId) {
            return this;
        }

        for (auto &child: children) {
            TreeNode *found = child->FindDescendant(nodeId);
            if (found) return found;
        }

        return nullptr;
    }

    void TreeNode::Expand() {
        if (state == TreeNodeState::Collapsed) {
            state = TreeNodeState::Expanded;
        }
    }

    void TreeNode::Collapse() {
        if (state == TreeNodeState::Expanded) {
            state = TreeNodeState::Collapsed;
        }
    }

    void TreeNode::Toggle() {
        if (state == TreeNodeState::Collapsed) {
            Expand();
        } else if (state == TreeNodeState::Expanded) {
            Collapse();
        }
    }

    bool TreeNode::IsVisible() const {
        if (!IsShown()) return false;
        if (!parent) return true; // The root is visible whenever it is shown

        return parent->IsVisible() && parent->IsExpanded();
    }

    int TreeNode::GetVisibleChildCount() const {
        if (state != TreeNodeState::Expanded) return 0;

        int count = 0;
        for (const auto &child: children) {
            if (child->IsShown()) {
                count++;
                count += child->GetVisibleChildCount();
            }
        }
        return count;
    }

    std::vector<TreeNode *> TreeNode::GetVisibleChildren() {
        std::vector<TreeNode *> visible;
        if (state == TreeNodeState::Expanded) {
            for (auto &child: children) {
                if (child->IsShown()) {
                    visible.push_back(child.get());
                    auto childVisible = child->GetVisibleChildren();
                    visible.insert(visible.end(), childVisible.begin(), childVisible.end());
                }
            }
        }
        return visible;
    }

    void TreeNode::SortChildNodes(bool recursive, bool ascending) {
        std::sort(children.begin(), children.end(),
                  [ascending](const std::unique_ptr<TreeNode> &a,
                              const std::unique_ptr<TreeNode> &b) {
                      return ascending
                             ? UltraLocalisation::CompareText(a->data.text, b->data.text) < 0
                             : UltraLocalisation::CompareText(b->data.text, a->data.text) < 0;
                  });
        if (recursive) {
            for (auto &child: children) {
                child->SortChildNodes(true, ascending);
            }
        }
    }

    void TreeNode::SortChildNodes(TreeSortMode mode, bool recursive, bool ascending) {
        if (mode == TreeSortMode::Alphabetic) {
            SortChildNodes(recursive, ascending);
            return;
        }
        if (mode == TreeSortMode::LastAccess) {
            std::sort(children.begin(), children.end(),
                      [ascending](const std::unique_ptr<TreeNode> &a,
                                  const std::unique_ptr<TreeNode> &b) {
                          // Ties fall back to a stable-ish name compare so equal
                          // sequences keep a predictable order.
                          if (a->data.accessSequence != b->data.accessSequence) {
                              return ascending
                                     ? a->data.accessSequence < b->data.accessSequence
                                     : a->data.accessSequence > b->data.accessSequence;
                          }
                          return UltraLocalisation::CompareText(a->data.text, b->data.text) < 0;
                      });
            if (recursive) {
                for (auto &child: children) {
                    child->SortChildNodes(mode, true, ascending);
                }
            }
            return;
        }
        // TreeSortMode::NoSort -> leave order untouched.
    }


    /* UltraCanvasTreeView */

    UltraCanvasTreeView::UltraCanvasTreeView(const std::string &identifier, float x, float y, float w, float h) :
            UltraCanvasUIElement(identifier, x, y, w, h) {

        // Tree view specific initialization
        rootNode = nullptr;
        selectionMode = TreeSelectionMode::Single;
        lineStyle = TreeLineStyle::Dotted;
        hoveredNode = nullptr;
        focusedNode = nullptr;

        // Visual defaults
        rowHeight = 20;
        indentSize = 16;
        iconSpacing = 4;
        textPadding = 8;
        showRootLines = true;
        showExpandButtons = true;
        showFirstChildOnExpand = false;
        autoExpandSelectedNode = false;

        // Color defaults
        selectionColor = Colors::Selection;       // the accent when drawn (UltraCanvasTheme::Accented)
        hoverColor = Color(0xE5, 0xF3, 0xFF);          // Light blue hover
        lineColor = Color(0x80, 0x80, 0x80);           // Gray lines
        textColor = Colors::Black;           // Black text

        // Scrolling defaults
        scrollAnim.Cancel();
        scrollOffsetY = 0;
        maxScrollY = 0;
        CreateScrollbar();


        // Interaction state
//        isDragging = false;
//        draggedNode = nullptr;

        SetBackgroundColor(Colors::White);
        SetBorders(1, Colors::Gray);
        ApplyThemeIfFollowing();
    }

    UltraCanvasTreeView::UltraCanvasTreeView(const std::string &identifier, float w, float h) :
            UltraCanvasUIElement(identifier, w, h) {

        // Tree view specific initialization
        rootNode = nullptr;
        selectionMode = TreeSelectionMode::Single;
        lineStyle = TreeLineStyle::Dotted;
        hoveredNode = nullptr;
        focusedNode = nullptr;

        // Visual defaults
        rowHeight = 20;
        indentSize = 16;
        iconSpacing = 4;
        textPadding = 8;
        showRootLines = true;
        showExpandButtons = true;
        showFirstChildOnExpand = false;
        autoExpandSelectedNode = false;

        // Color defaults
        selectionColor = Colors::Selection;       // the accent when drawn (UltraCanvasTheme::Accented)
        hoverColor = Color(0xE5, 0xF3, 0xFF);          // Light blue hover
        lineColor = Color(0x80, 0x80, 0x80);           // Gray lines
        textColor = Colors::Black;           // Black text

        // Scrolling defaults
        scrollAnim.Cancel();
        scrollOffsetY = 0;
        maxScrollY = 0;
        CreateScrollbar();


        // Interaction state
//        isDragging = false;
//        draggedNode = nullptr;

        SetBackgroundColor(Colors::White);
        SetBorders(1, Colors::Gray);
        ApplyThemeIfFollowing();
    }

    UltraCanvasTreeView::UltraCanvasTreeView(const std::string &identifier) :
            UltraCanvasUIElement(identifier) {

        // Tree view specific initialization
        rootNode = nullptr;
        selectionMode = TreeSelectionMode::Single;
        lineStyle = TreeLineStyle::Dotted;
        hoveredNode = nullptr;
        focusedNode = nullptr;

        // Visual defaults
        rowHeight = 20;
        indentSize = 16;
        iconSpacing = 4;
        textPadding = 8;
        showRootLines = true;
        showExpandButtons = true;
        showFirstChildOnExpand = false;
        autoExpandSelectedNode = false;

        // Color defaults
        selectionColor = Colors::Selection;       // the accent when drawn (UltraCanvasTheme::Accented)
        hoverColor = Color(0xE5, 0xF3, 0xFF);          // Light blue hover
        lineColor = Color(0x80, 0x80, 0x80);           // Gray lines
        textColor = Colors::Black;           // Black text

        // Scrolling defaults
        scrollAnim.Cancel();
        scrollOffsetY = 0;
        maxScrollY = 0;
        CreateScrollbar();


        // Interaction state
//        isDragging = false;
//        draggedNode = nullptr;

        SetBackgroundColor(Colors::White);
        SetBorders(1, Colors::Gray);
        ApplyThemeIfFollowing();
    }

    void UltraCanvasTreeView::SetRootVisible(bool visible) {
        if (rootVisible == visible) return;
        rootVisible = visible;
        // A hidden root must stay expanded: its children ARE the top level, and
        // a collapsed root would leave the tree looking empty.
        if (!rootVisible && rootNode) rootNode->Expand();
        UpdateScrollbars();
        RequestRedraw();
    }

    TreeNode *UltraCanvasTreeView::SetRootNode(const TreeNodeData &rootData) {
        // Replacing the root frees the previous node graph. Drop any pointers
        // into the old graph first so selection/hover/focus can't dangle when a
        // caller rebuilds the tree (e.g. the menu-configuration widget).
        selectedNodes.clear();
        hoveredNode = nullptr;
        focusedNode = nullptr;
        EndNodeDrag();
        rootNode = std::make_unique<TreeNode>(rootData);
        // A hidden root never shows an expander, so it must start expanded or
        // the whole forest below it would be invisible.
        if (!rootVisible) rootNode->Expand();
        UpdateScrollbars();
        return rootNode.get();
    }

    TreeNode *UltraCanvasTreeView::AddNode(const std::string &parentId, const TreeNodeData &nodeData) {
        if (!rootNode) {
            return SetRootNode(nodeData);
        }

        TreeNode *parent = rootNode->FindDescendant(parentId);
        if (parent) {
            TreeNode *newNode = parent->AddChild(nodeData);
            if (autoSortChildren) {
                parent->SortChildNodes(false, autoSortAscending);  // only this parent's row changed
            }
            UpdateScrollbars();
            return newNode;
        }

        return nullptr;
    }

    void UltraCanvasTreeView::RemoveNode(const std::string &nodeId) {
        if (!rootNode) return;

        TreeNode *node = rootNode->FindDescendant(nodeId);
        if (node && node->parent) {
            // RemoveChild destroys the whole subtree, not just this node, so
            // every pointer the view holds into ANY of it has to go - not only
            // the ones aimed at the node named here. Removing a populated node
            // (a drive whose folders had been expanded, an unmounted volume)
            // and then hovering the tree used to dereference a child that no
            // longer existed.
            std::vector<TreeNode *> doomed;
            CollectSubtree(node, doomed);
            const auto inSubtree = [&doomed](const TreeNode *candidate) {
                return std::find(doomed.begin(), doomed.end(), candidate) != doomed.end();
            };

            node->parent->RemoveChild(nodeId);

            selectedNodes.erase(
                    std::remove_if(selectedNodes.begin(), selectedNodes.end(), inSubtree),
                    selectedNodes.end()
            );
            if (inSubtree(hoveredNode)) hoveredNode = nullptr;
            if (inSubtree(focusedNode)) focusedNode = nullptr;
            // A drag of a row that is gone, or onto one, has nothing left to
            // drop.
            if (inSubtree(dragCandidateNode)) EndNodeDrag();
            if (inSubtree(dropTargetNode)) dropTargetNode = nullptr;

            UpdateScrollbars();
        }
    }

    void UltraCanvasTreeView::CollectSubtree(TreeNode *node,
                                             std::vector<TreeNode *> &out) {
        if (!node) return;
        out.push_back(node);
        for (const std::unique_ptr<TreeNode> &child : node->children)
            CollectSubtree(child.get(), out);
    }

    void UltraCanvasTreeView::SetNodeVisible(TreeNode *node, bool visible) {
        if (!node) return;
        if (node->data.visible != visible) {
            node->data.visible = visible;
            if (!visible) {
                // A hidden row can be neither hovered nor dragged.
                std::vector<TreeNode *> hidden;
                CollectSubtree(node, hidden);
                const auto inSubtree = [&hidden](const TreeNode *candidate) {
                    return std::find(hidden.begin(), hidden.end(), candidate) != hidden.end();
                };
                if (inSubtree(hoveredNode)) hoveredNode = nullptr;
                if (inSubtree(dropTargetNode)) dropTargetNode = nullptr;
            }
        }
        UpdateScrollbars();
        RequestRedraw();
    }

    TreeNode *UltraCanvasTreeView::FindNode(const std::string &nodeId) {
        return rootNode ? rootNode->FindDescendant(nodeId) : nullptr;
    }

    void UltraCanvasTreeView::BeginRebuild() {
        if (rebuildDepth++ > 0) return;       // an inner scope: the outermost one holds the view
        rebuildScrollOffset = scrollOffsetY;
        rebuildAnchorId.clear();
        rebuildAnchorScreenY = 0;
        // The row to put back where it is now: the selected one. Its id, not
        // its pointer - SetRootNode frees the whole node graph.
        if (const TreeNode *selected = GetFirstSelectedNode()) {
            const int nodeY = FindShownNodeY(selected);
            if (nodeY >= 0) {
                rebuildAnchorId = selected->data.nodeId;
                rebuildAnchorScreenY = nodeY - scrollOffsetY;
            }
        }
    }

    void UltraCanvasTreeView::EndRebuild() {
        if (rebuildDepth == 0) return;        // unbalanced call: no rebuild is open
        if (--rebuildDepth > 0) return;       // an inner scope closed
        // The rows are all there now: measure once, for the whole rebuild.
        UpdateScrollbars();
        // A wheel glide still in flight would write over the restored offset a
        // frame later.
        scrollAnim.Cancel();
        scrollOffsetY = rebuildScrollOffset;
        ClampScrollOffset();

        TreeNode *selected = GetFirstSelectedNode();
        const bool sameRow = selected && !rebuildAnchorId.empty()
                             && selected->data.nodeId == rebuildAnchorId;
        const int nodeY = sameRow ? FindShownNodeY(selected) : -1;
        if (nodeY >= 0) {
            // The same row as before: back to the height it was at, so rows
            // added or dropped above it do not slide it under the pointer.
            scrollOffsetY = nodeY - rebuildAnchorScreenY;
            ClampScrollOffset();
        } else if (selected) {
            // Another row is selected by now (the account was switched, the
            // folder the anchor stood for is gone): keep that one in view.
            ScrollTo(selected);
        }
        rebuildAnchorId.clear();
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetAutoSortChildren(bool enable, bool ascending) {
        autoSortChildren = enable;
        autoSortAscending = ascending;
        if (enable && rootNode) {              // sort existing tree immediately
            rootNode->SortChildNodes(true, ascending);
            UpdateScrollbars();
            RequestRedraw();
        }
    }

    void UltraCanvasTreeView::SortNodeChildren(const std::string &nodeId, bool recursive, bool ascending) {
        SortNodeChildren(FindNode(nodeId), recursive, ascending);
    }

    void UltraCanvasTreeView::SortNodeChildren(TreeNode *node, bool recursive, bool ascending) {
        if (!node) return;
        node->SortChildNodes(recursive, ascending);
        UpdateScrollbars();
        RequestRedraw();
    }

    void UltraCanvasTreeView::SortAllNodes(bool ascending) {
        if (!rootNode) return;
        rootNode->SortChildNodes(true, ascending);
        UpdateScrollbars();
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetSortMode(TreeSortMode mode, bool ascending) {
        sortMode = mode;
        sortAscending = ascending;
        if (rootNode && mode != TreeSortMode::NoSort) {
            rootNode->SortChildNodes(mode, true, ascending);
        }
        UpdateScrollbars();
        RequestRedraw();
    }

    void UltraCanvasTreeView::SelectNode(TreeNode *node, bool addToSelection) {
        if (!node || !node->data.enabled) return;

        if (selectionMode == TreeSelectionMode::NoSelection) return;

        if (selectionMode == TreeSelectionMode::Single || !addToSelection) {
            ClearSelection();
        }

        if (std::find(selectedNodes.begin(), selectedNodes.end(), node) == selectedNodes.end()) {
            selectedNodes.push_back(node);
            node->selected = true;

            if (onNodeSelected) {
                onNodeSelected(node);
            }
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::DeselectNode(TreeNode *node) {
        auto it = std::find(selectedNodes.begin(), selectedNodes.end(), node);
        if (it != selectedNodes.end()) {
            selectedNodes.erase(it);
            node->selected = false;
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::ClearSelection() {
        for (TreeNode *node: selectedNodes) {
            node->selected = false;
        }
        selectedNodes.clear();
        RequestRedraw();
    }

    void UltraCanvasTreeView::ExpandNode(TreeNode *node) {
        if (node && node->HasChildren()) {
            node->Expand();
            UpdateScrollbars();

            if (onNodeExpanded) {
                onNodeExpanded(node);
            }
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::CollapseNode(TreeNode *node) {
        if (node && node->HasChildren()) {
            node->Collapse();
            UpdateScrollbars();

            if (onNodeCollapsed) {
                onNodeCollapsed(node);
            }
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::ToggleNode(TreeNode *node) {
        if (!node) return;
        if (node->IsExpanded()) CollapseNode(node);
        else ExpandNode(node);
    }

    void UltraCanvasTreeView::ExpandAll() {
        if (rootNode) {
            ExpandNodeRecursive(rootNode.get());
            UpdateScrollbars();
            RequestRedraw();
        }
    }

    void UltraCanvasTreeView::CollapseAll() {
        if (rootNode) {
            CollapseNodeRecursive(rootNode.get());
            UpdateScrollbars();
            RequestRedraw();
        }
    }

    // ===== FILTER =====
    void UltraCanvasTreeView::SetFilterText(const std::string &text) {
        if (text.empty() && filterText.empty()) return;
        const bool starting = filterText.empty();
        filterText = text;
        filterMatchCount = 0;
        if (!rootNode) {
            RequestRedraw();
            return;
        }

        if (filterText.empty()) {
            EndFilter(rootNode.get());
            // The row picked while filtering stays in view: open the way to it.
            // A hidden root is never expanded, so the walk stops below it.
            if (TreeNode *selected = GetFirstSelectedNode()) {
                for (TreeNode *p = selected->parent; p && (rootVisible || p != rootNode.get()); p = p->parent) {
                    p->Expand();
                }
                UpdateScrollbars();
                ScrollTo(selected);
            }
        } else {
            if (starting) SaveExpansionBeforeFilter(rootNode.get());
            bool anyMatch = false;
            for (auto &child: rootNode->children) {
                if (FilterSubtree(child.get(), false)) anyMatch = true;
            }
            // The root is the frame, not a row to match: "Ultra" in its title
            // would otherwise keep every row on show. A hidden root's state is
            // never touched.
            if (rootVisible) {
                rootNode->hiddenByFilter = false;
                if (anyMatch) rootNode->Expand();
                else if (!rootNode->expandedBeforeFilter) rootNode->Collapse();
            }
            // The rows on show are new ones; start at the first.
            scrollAnim.Cancel();
            scrollOffsetY = 0;
        }
        UpdateScrollbars();
        RequestRedraw();
    }

    void UltraCanvasTreeView::SaveExpansionBeforeFilter(TreeNode *node) {
        node->expandedBeforeFilter = node->IsExpanded();
        for (auto &child: node->children) SaveExpansionBeforeFilter(child.get());
    }

    bool UltraCanvasTreeView::FilterSubtree(TreeNode *node, bool ancestorMatches) {
        // A row the application hid neither counts nor opens the way to itself.
        // Matched against what the row shows: under SetTextIsMarkup(true) the
        // tags and entities are not part of it - "b" must not find every
        // "<b>" row, nor "amp" a "Q&amp;A". That text is kept on the node and
        // made again only when data.text has changed since: a keystroke in a
        // filter field over a large tree is a string compare per row, not a
        // markup parse.
        const std::string *shown = &node->data.text;
        if (textIsMarkup) {
            if (node->filterShownSource != node->data.text) {
                node->filterShownText = HTML::ExtractPlainText(node->data.text);
                node->filterShownSource = node->data.text;
            }
            shown = &node->filterShownText;
        }
        const bool matches = node->data.visible && utf8_find(*shown, filterText, 0, false) >= 0;
        if (matches) ++filterMatchCount;
        bool matchBelow = false;
        for (auto &child: node->children) {
            if (FilterSubtree(child.get(), ancestorMatches || matches)) matchBelow = true;
        }
        // Open the way to a match; any other node is as it was before the
        // filter, so a narrower text closes again what a wider one opened.
        if (matchBelow || node->expandedBeforeFilter) node->Expand();
        else node->Collapse();
        node->hiddenByFilter = !(matches || matchBelow || ancestorMatches);
        return node->data.visible && (matches || matchBelow);
    }

    void UltraCanvasTreeView::EndFilter(TreeNode *node) {
        node->hiddenByFilter = false;
        if (node->expandedBeforeFilter) node->Expand();
        else node->Collapse();
        for (auto &child: node->children) EndFilter(child.get());
    }

    void UltraCanvasTreeView::SetSelectionMode(TreeSelectionMode mode) {
        selectionMode = mode;
        if (mode == TreeSelectionMode::NoSelection) {
            ClearSelection();
            RequestRedraw();
        }
    }

    void UltraCanvasTreeView::ScrollTo(TreeNode *node) {
        if (!node) return;
        // A row with no place on screen - under a collapsed parent, hidden by
        // the application or by a filter - cannot be revealed by scrolling,
        // and must not be answered with the top of the tree: GetNodeDisplayY
        // reports 0 for a row its walk never reaches, so revealing a hidden
        // row used to jump the view to the first one. ScrollToSelection(),
        // which opens the parents first, is what reveals such a row.
        if (FindShownNodeY(node) < 0) return;
        // Revealing a node positions the tree directly — it is normally the
        // answer to a keyboard move that has already happened.
        scrollAnim.Cancel();
        // The rows may have changed since the last frame measured them - a
        // parent opened through TreeNode::Expand() tells nobody - and a
        // scroll range that is too short stops the view above the row.
        UpdateScrollbars();

        int nodeY = GetNodeDisplayY(node);
        int viewHeight = GetRowsViewHeight();
        if (nodeY < scrollOffsetY) {
            scrollOffsetY = nodeY;
        } else if (nodeY >= scrollOffsetY + viewHeight - rowHeight) {
            scrollOffsetY = nodeY - viewHeight + rowHeight;
        }

        ClampScrollOffset();
        RequestRedraw();
    }

    void UltraCanvasTreeView::ScrollBy(int deltaY) {
        if (!scrollAnim.IsBound()) {
            scrollAnim.Bind([this] { return static_cast<double>(scrollOffsetY); },
                            [this](double v) {
                                scrollOffsetY = static_cast<int>(std::lround(v));
                                ClampScrollOffset();
                                RequestRedraw();
                            });
        }
        // Glide rather than jump, matching what the scrollbar does on the path
        // where one is visible (see UltraCanvasSmoothScroll.h).
        scrollAnim.AnimateBy(deltaY, 0, std::max(0, maxScrollY));
    }

    void UltraCanvasTreeView::ScrollToTop() {
        if (verticalScrollbar && verticalScrollbar->IsVisible()) {
            // Route through the scrollbar so the jump is animated when smooth
            // scrolling is on; onScrollChange writes scrollOffsetY back to us.
            verticalScrollbar->SmoothScrollTo(0);
        } else {
            scrollOffsetY = 0;
            ClampScrollOffset();
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::ScrollToSelection() {
        TreeNode *node = GetFirstSelectedNode();
        if (!node || !rootNode || rowHeight <= 0) return;

        // A row under a collapsed parent has no place on screen yet: open the
        // chain of parents above it, outermost first.
        std::vector<TreeNode *> collapsed;
        for (TreeNode *p = node->parent; p; p = p->parent) {
            if (p == rootNode.get() && !rootVisible) break;   // a hidden root shows its children anyway
            if (!p->IsExpanded()) collapsed.push_back(p);
        }
        for (auto it = collapsed.rbegin(); it != collapsed.rend(); ++it) ExpandNode(*it);

        int nodeY = FindShownNodeY(node);
        if (nodeY < 0) return;   // filtered out or hidden: nothing to scroll to

        // Centre the row in the visible area below the header band.
        int viewHeight = GetRowsViewHeight();
        int target = std::clamp(nodeY - (viewHeight - rowHeight) / 2, 0, std::max(0, maxScrollY));
        if (verticalScrollbar && verticalScrollbar->IsVisible()) {
            // Animated like ScrollToTop(); onScrollChange writes scrollOffsetY back.
            verticalScrollbar->SmoothScrollTo(target);
        } else {
            scrollAnim.Cancel();
            scrollOffsetY = target;
            ClampScrollOffset();
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetTextIsMarkup(bool markup) {
        if (textIsMarkup == markup) return;
        textIsMarkup = markup;
        RequestRedraw();
    }

    // A row with a tooltip of its own puts it in place of the tree's while the
    // pointer is on it - as a TooltipContent, the one form the manager shows as
    // plain text - and the tree's own comes back on a row without one. Called
    // on MouseEnter before the application reads the tooltip, so it shows the
    // row's from the start; afterwards the manager is told of each change.
    void UltraCanvasTreeView::UpdateRowTooltip(const UCEvent &event, TreeNode *node) {
        const std::string text = node ? node->data.tooltip : std::string();
        if (text == rowTooltipText) return;     // the common case: no row tooltips at all
        if (rowTooltipText.empty()) ownTooltipContent = tooltipContent;
        if (text.empty()) {
            tooltipContent = ownTooltipContent;
            ownTooltipContent.reset();
        } else {
            TooltipContent content;
            if (textIsMarkup) content.AddText(text);
            else content.AddPlainText(text);
            tooltipContent = std::make_shared<TooltipContent>(content);
        }
        rowTooltipText = text;

        UltraCanvasWindowBase *win = GetWindow();
        if (!win || event.type == UCEventType::MouseEnter) return;   // the application shows it
        if (event.type == UCEventType::MouseLeave || !HasTooltip()) {
            UltraCanvasTooltipManager::HideTooltip();
        } else if (tooltipContent && !tooltipContent->Empty()) {
            UltraCanvasTooltipManager::UpdateAndShowTooltip(win, *tooltipContent, event.pointerWindow);
        } else {
            UltraCanvasTooltipManager::UpdateAndShowTooltip(win, tooltip, event.pointerWindow);
        }
    }

    // ===== MEASURING =====

    int UltraCanvasTreeView::GetRequiredWidth(IRenderContext *ctx) {
        if (!ctx) ctx = GetRenderContext();
        if (!ctx || !rootNode) return 0;

        // The x each row's label ends at, laid out as RenderNode does with a
        // content rect starting at 0.
        const Rect2Di origin(0, 0, 0, 0);
        int widest = 0;
        ctx->PushState();
        ctx->SetFontSize(fontSize);
        // As RenderNodeLabel lays it out: markup measured as what it shows.
        auto TextWidth = [&](const std::string &text) -> int {
            if (text.empty()) return 0;
            if (!textIsMarkup) return ctx->GetTextLineWidth(text);
            auto layout = ctx->GetOrCreateTextLayout(text, Size2Di(0, 0), true);
            return layout ? layout->GetLayoutSize().width : 0;
        };
        std::function<void(TreeNode*, int)> measure = [&](TreeNode *node, int level) {
            if (!node || !node->IsShown()) return;
            int textX = GetRowOriginX(origin, level) + (showExpandButtons ? kExpanderSlot : 0)
                        + (showCheckboxes ? kCheckboxSlot : 0) + textPadding;
            if (node->data.leftIcon.visible && !node->data.leftIcon.iconPath.empty())
                textX += node->data.leftIcon.width + iconSpacing;
            int rowEnd = textX + TextWidth(node->data.text);
            if (node->data.rightIcon.visible && !node->data.rightIcon.iconPath.empty())
                rowEnd += textPadding + node->data.rightIcon.width + textPadding;
            widest = std::max(widest, rowEnd);
            if (!node->IsExpanded()) return;
            for (auto &child: node->children) measure(child.get(), level + 1);
        };
        if (rootVisible) {
            measure(rootNode.get(), 0);
        } else {
            for (auto &child: rootNode->children) measure(child.get(), 0);
        }
        ctx->PopState();

        return widest + static_cast<int>(std::ceil(GetTotalBorderHorizontal() + GetTotalPaddingHorizontal()))
               + GetVerticalScrollbarWidth();
    }

    void UltraCanvasTreeView::SetShowScrollToTopButton(bool show) {
        if (showScrollToTopButton == show) return;
        showScrollToTopButton = show;
        if (!show) scrollToTopHovered = false;
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetScrollToTopButtonStyle(const TreeScrollToTopStyle &style) {
        scrollToTopStyle = style;
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetShowScrollToSelectionButton(bool show) {
        if (showScrollToSelectionButton == show) return;
        showScrollToSelectionButton = show;
        if (!show) scrollToSelectionHovered = false;
        RequestRedraw();
    }

    bool UltraCanvasTreeView::IsScrollToTopButtonActive() const {
        if (!showScrollToTopButton || !rootNode || rowHeight <= 0) return false;
        if (maxScrollY <= 0) return false;

        // Nothing to go back to while the first row is already on screen, so the
        // button only appears once the user has actually scrolled down.
        if (scrollOffsetY <= 0) return false;

        // Rows that cannot be shown at once. maxScrollY is exactly the pixel
        // amount of content hanging outside the viewport, so a partially hidden
        // row still counts as hidden (round up).
        int hiddenRows = (maxScrollY + rowHeight - 1) / rowHeight;
        return hiddenRows > scrollToTopStyle.minHiddenRows;
    }

    bool UltraCanvasTreeView::IsScrollToSelectionButtonActive() const {
        if (!showScrollToSelectionButton || !rootNode || rowHeight <= 0) return false;
        const TreeNode *node = GetFirstSelectedNode();
        if (!node || !node->IsShown()) return false;

        // The row must be reachable: every parent on show (a collapsed one is
        // fine - ScrollToSelection() opens it).
        for (const TreeNode *p = node->parent; p; p = p->parent) {
            if (p == rootNode.get() && !rootVisible) break;
            if (!p->IsShown()) return false;
        }
        if (node == rootNode.get() && !rootVisible) return false;

        int nodeY = FindShownNodeY(node);
        if (nodeY < 0) return true;   // under a collapsed parent

        // Hidden as soon as the whole row is inside the visible area.
        int viewHeight = GetRowsViewHeight();
        bool fullyVisible = nodeY >= scrollOffsetY && nodeY + rowHeight <= scrollOffsetY + viewHeight;
        if (fullyVisible) return false;
        return GetFloatingButtonSlotRect(1).width > 0;
    }

    Rect2Di UltraCanvasTreeView::GetFloatingButtonSlotRect(int slot) const {
        Rect2Di contentRect = GetLocalContentRect();
        const int size = std::max(8, scrollToTopStyle.size);
        const int margin = std::max(0, scrollToTopStyle.margin);

        // Keep clear of the vertical scrollbar so the two never overlap.
        int x = contentRect.Right() - GetVerticalScrollbarWidth() - margin - size;
        x = std::max(contentRect.x, x);

        // Slot 0 rests in the bottom-right corner; each further slot stacks
        // one button (plus a margin) higher. A slot that would reach into the
        // header band does not fit, and comes back empty.
        int top = contentRect.Bottom() - margin - size - slot * (size + margin);
        if (top < contentRect.y + GetHeaderHeight() + margin) {
            if (slot > 0) return Rect2Di(0, 0, 0, 0);
            top = contentRect.y + GetHeaderHeight() + margin;
        }
        return Rect2Di(x, top, size, size);
    }

    Rect2Di UltraCanvasTreeView::GetScrollToTopButtonRect() const {
        if (!IsScrollToTopButtonActive()) return Rect2Di(0, 0, 0, 0);
        return GetFloatingButtonSlotRect(0);
    }

    Rect2Di UltraCanvasTreeView::GetScrollToSelectionButtonRect() const {
        if (!IsScrollToSelectionButtonActive()) return Rect2Di(0, 0, 0, 0);
        return GetFloatingButtonSlotRect(1);
    }

    int UltraCanvasTreeView::FindShownNodeY(const TreeNode *node) const {
        if (!rootNode || !node) return -1;

        int currentY = 0;
        std::function<bool(const TreeNode *)> walk = [&](const TreeNode *current) -> bool {
            if (current == node) return true;
            currentY += rowHeight;
            if (current->IsExpanded()) {
                for (auto &child: current->children) {
                    if (child->IsShown() && walk(child.get())) return true;
                }
            }
            return false;
        };

        if (rootVisible) {
            if (rootNode->IsShown() && walk(rootNode.get())) return currentY;
        } else {
            for (auto &child: rootNode->children) {
                if (child->IsShown() && walk(child.get())) return currentY;
            }
        }
        return -1;
    }

    void UltraCanvasTreeView::RenderFloatingButtonFrame(IRenderContext *ctx, const Rect2Di &r, bool hovered) {
        const TreeScrollToTopStyle &s = scrollToTopStyle;
        float radius = std::min(s.cornerRadius, r.width * 0.5f);
        ctx->DrawFilledRectangle(Rect2Dd(r.x, r.y, r.width, r.height),
                                 hovered ? s.hoverBackground : s.background,
                                 1.0f, s.borderColor, radius);
    }

    void UltraCanvasTreeView::RenderScrollToTopButton(IRenderContext *ctx) {
        Rect2Di r = GetScrollToTopButtonRect();
        if (r.width <= 0 || r.height <= 0) return;

        const TreeScrollToTopStyle &s = scrollToTopStyle;
        RenderFloatingButtonFrame(ctx, r, scrollToTopHovered);

        // Glyph: a short bar ("the top") with an arrow pointing up at it.
        double cx = r.x + r.width * 0.5;
        double halfWidth = r.width * 0.22;
        double barY = r.y + r.height * 0.26;
        double barHeight = std::max(1.0, r.height * 0.09);
        ctx->DrawFilledRectangle(Rect2Dd(cx - halfWidth, barY, halfWidth * 2, barHeight), s.arrowColor);

        double headTop = r.y + r.height * 0.40;
        double headBottom = r.y + r.height * 0.60;
        ctx->PushState();
        ctx->SetFillPaint(s.arrowColor);
        ctx->FillLinePath({Point2Dd(cx, headTop),
                           Point2Dd(cx + halfWidth, headBottom),
                           Point2Dd(cx - halfWidth, headBottom)});
        ctx->PopState();

        double stemWidth = std::max(2.0, r.width * 0.11);
        ctx->DrawFilledRectangle(Rect2Dd(cx - stemWidth * 0.5, headBottom - 1,
                                         stemWidth, r.y + r.height * 0.78 - headBottom + 1),
                                 s.arrowColor);
    }

    void UltraCanvasTreeView::RenderScrollToSelectionButton(IRenderContext *ctx) {
        Rect2Di r = GetScrollToSelectionButtonRect();
        if (r.width <= 0 || r.height <= 0) return;

        const TreeScrollToTopStyle &s = scrollToTopStyle;
        RenderFloatingButtonFrame(ctx, r, scrollToSelectionHovered);

        // Glyph: a dot ("the selected entry") on the left with an arrow coming
        // from the right and pointing at it.
        double cy = r.y + r.height * 0.5;
        double dotRadius = std::max(1.5, r.width * 0.10);
        ctx->DrawFilledCircle(Point2Dd(r.x + r.width * 0.26, cy), static_cast<float>(dotRadius), s.arrowColor);

        double headTip = r.x + r.width * 0.42;
        double headBase = r.x + r.width * 0.60;
        double halfHeight = r.height * 0.20;
        ctx->PushState();
        ctx->SetFillPaint(s.arrowColor);
        ctx->FillLinePath({Point2Dd(headTip, cy),
                           Point2Dd(headBase, cy - halfHeight),
                           Point2Dd(headBase, cy + halfHeight)});
        ctx->PopState();

        double stemHeight = std::max(2.0, r.height * 0.11);
        ctx->DrawFilledRectangle(Rect2Dd(headBase - 1, cy - stemHeight * 0.5,
                                         r.x + r.width * 0.80 - headBase + 1, stemHeight),
                                 s.arrowColor);
    }

    bool UltraCanvasTreeView::HandleScrollToTopButtonEvent(const UCEvent &event) {
        bool isPointerEvent = event.type == UCEventType::MouseMove ||
                              event.type == UCEventType::MouseDown ||
                              event.type == UCEventType::MouseUp ||
                              event.type == UCEventType::MouseDoubleClick ||
                              event.type == UCEventType::MouseLeave;
        if (!isPointerEvent) return false;

        bool leaving = event.type == UCEventType::MouseLeave;
        Rect2Di topRect = leaving ? Rect2Di(0, 0, 0, 0) : GetScrollToTopButtonRect();
        Rect2Di selRect = leaving ? Rect2Di(0, 0, 0, 0) : GetScrollToSelectionButtonRect();
        bool overTop = topRect.width > 0 && topRect.Contains(event.pointer);
        bool overSel = selRect.width > 0 && selRect.Contains(event.pointer);

        if (overTop != scrollToTopHovered || overSel != scrollToSelectionHovered) {
            bool wasOverButton = scrollToTopHovered || scrollToSelectionHovered;
            bool overButton = overTop || overSel;
            scrollToTopHovered = overTop;
            scrollToSelectionHovered = overSel;
            // The row under a button must not keep its hover highlight while
            // the pointer is really over the button.
            if (overButton && hoveredNode) {
                hoveredNode->hovered = false;
                hoveredNode = nullptr;
            }
            if (!leaving && overButton != wasOverButton) {
                SetMouseCursor(overButton ? UCMouseCursor::Hand : UCMouseCursor::Default);
            }
            RequestRedraw();
        }
        if (event.type == UCEventType::MouseMove || leaving) return overTop || overSel;

        if (!overTop && !overSel) return false;

        // Swallow every button event over a glyph so the row underneath is
        // neither selected nor toggled; MouseDown does the actual scrolling.
        if (event.type == UCEventType::MouseDown) {
            if (overSel) ScrollToSelection();
            else ScrollToTop();
        }
        return true;
    }

    bool UltraCanvasTreeView::OnEvent(const UCEvent &event) {
        if (IsDisabled() || !IsVisible()) return false;

        // The row under the pointer brings its own tooltip, if it has one.
        if (event.type == UCEventType::MouseEnter || event.type == UCEventType::MouseMove) {
            UpdateRowTooltip(event, GetNodeAtY(event.pointer.y));
        } else if (event.type == UCEventType::MouseLeave) {
            UpdateRowTooltip(event, nullptr);
        }

        if (verticalScrollbar->TakeFromView(event)) return true;

        // The floating scroll buttons sit on top of the rows, so they get first
        // refusal on pointer events inside their rects.
        if (HandleScrollToTopButtonEvent(event)) {
            return true;
        }

        switch (event.type) {
            case UCEventType::MouseDown:
                return HandleMouseDown(event);
                break;
            case UCEventType::MouseMove:
                return HandleMouseMove(event);
                break;
            case UCEventType::MouseUp:
                return HandleMouseUp(event);
                break;
            case UCEventType::MouseDoubleClick:
                return HandleMouseDoubleClick(event);
                break;
            case UCEventType::MouseWheel:
                return HandleMouseWheel(event);
                break;
            case UCEventType::KeyDown:
                return HandleKeyDown(event);
            case UCEventType::DragEnter:
            case UCEventType::DragOver:
                return HandleDragOver(event);
            case UCEventType::DragLeave:
                if (dropTargetNode) { dropTargetNode = nullptr; RequestRedraw(); }
                return false;
            case UCEventType::Drop:
                return HandleDrop(event);
            default:
                break;
        }
        return false;
    }

    bool UltraCanvasTreeView::HandleDragOver(const UCEvent &event) {
        // Highlight the row under the pointer only when a handler accepts it as
        // a drop target, so the user sees where a drop would land.
        TreeNode *target = GetNodeAtY(event.pointer.y);
        TreeNode *accepted =
                (target && onFilesDragAccept && onFilesDragAccept(target))
                ? target : nullptr;
        if (accepted != dropTargetNode) {
            dropTargetNode = accepted;
            RequestRedraw();
        }
        return accepted != nullptr;
    }

    bool UltraCanvasTreeView::HandleDrop(const UCEvent &event) {
        TreeNode *target = GetNodeAtY(event.pointer.y);
        // Clear the highlight before the handler runs: it may rebuild the tree
        // (e.g. adding a pinned node), which would dangle dropTargetNode.
        dropTargetNode = nullptr;
        RequestRedraw();
        // A Save dialog's file icon asks which folder it landed on.
        if (event.dropFolderReply) {
            if (!target || !onDropFolderOfNode) return false;
            if (onFilesDragAccept && !onFilesDragAccept(target)) return false;
            const std::string folder = onDropFolderOfNode(target);
            if (folder.empty()) return false;
            event.dropFolderReply(folder);
            return true;
        }
        if (event.droppedFiles.empty() || !onFilesDroppedOnNode || !target)
            return false;
        return onFilesDroppedOnNode(target, event.droppedFiles);
    }

// ===== DRAGGING ROWS =====

    void UltraCanvasTreeView::SetNodeDragEnabled(bool enabled) {
        if (nodeDragEnabled == enabled) return;
        nodeDragEnabled = enabled;
        if (!enabled) EndNodeDrag();
    }

    bool UltraCanvasTreeView::NodeDragAccepts(TreeNode *dragged, TreeNode *target) const {
        if (!dragged || !target) return false;
        if (onNodeDragAccept) return onNodeDragAccept(dragged, target);
        // Not onto itself, nor into its own subtree.
        for (TreeNode *n = target; n; n = n->parent) {
            if (n == dragged) return false;
        }
        return true;
    }

    void UltraCanvasTreeView::UpdateNodeDragTarget(const UCEvent &event) {
        // Past the top or bottom of the rows the tree scrolls a row per move,
        // so a target out of view can be reached; the pointer is captured, so
        // the moves keep coming out there.
        const Rect2Df content = UltraCanvasUIElement::GetLocalContentRect();
        const int top = static_cast<int>(content.y) + GetHeaderHeight();
        const int bottom = static_cast<int>(content.y + content.height);
        int scrollBy = 0;
        if (event.pointer.y < top) scrollBy = -rowHeight;
        else if (event.pointer.y >= bottom) scrollBy = rowHeight;
        if (scrollBy != 0) {
            const int before = scrollOffsetY;
            scrollAnim.Cancel();
            scrollOffsetY += scrollBy;
            ClampScrollOffset();
            if (scrollOffsetY != before) RequestRedraw();
        }

        // The row under the pointer, kept inside the rows while it is past
        // an edge.
        const int y = std::clamp(event.pointer.y, top, std::max(top, bottom - 1));
        TreeNode *under = GetNodeAtY(y);
        TreeNode *accepted = NodeDragAccepts(dragCandidateNode, under) ? under : nullptr;
        if (accepted != dropTargetNode) {
            dropTargetNode = accepted;
            RequestRedraw();
        }
    }

    void UltraCanvasTreeView::EndNodeDrag() {
        const bool hadDrag = dragCandidateNode != nullptr;
        if (nodeDragActive && dropTargetNode) {
            dropTargetNode = nullptr;
            RequestRedraw();
        }
        dragCandidateNode = nullptr;
        nodeDragActive = false;
        if (hadDrag) {
            auto *app = UltraCanvasApplication::GetInstance();
            if (app && app->GetCapturedElement() == this) app->ReleaseMouse();
        }
    }

    void UltraCanvasTreeView::Arrange(const Rect2Df &finalRect, const CSSLayout::LayoutContext &ctx) {
        // The engine has resolved our final bounds (explicit size or parent
        // stretch). Set finalBounds + damage via the base, then recompute the
        // scrollbar against the now-valid width/height.
        UltraCanvasUIElement::Arrange(finalRect, ctx);

        // Fix for the right-side gap: scrollbar visibility used to be computed
        // only from the tree mutators (AddNode/Expand/...), which ran while
        // finalBounds.height was still 0 and so wrongly marked the scrollbar
        // visible. Computing it here, with valid bounds, keeps row width correct.
        UpdateScrollbars();
    }

    void UltraCanvasTreeView::Render(IRenderContext *ctx, const Rect2Df& dirtyRect) {
        // Another width of the scrollbars in the theme since they were placed
        if (verticalScrollbar->IsVisible() && verticalScrollbar->GetWidth() != verticalScrollbar->GetStyle().Gutter()) {
            UpdateScrollbars();
        }
        // Draw background / border
        UltraCanvasUIElement::Render(ctx, dirtyRect);
        // Build local-space content rect (ctx is translated to element origin)
        Rect2Di contentRect = GetLocalContentRect();
        const int headerHeight = GetHeaderHeight();
        if (rootNode) {
            // Clip the rows to their viewport: below the header band and left of the
            // scrollbar. Without this the rows are only kept out of the header and the
            // scrollbar column by opaque overdraw, so a scrolled row's top edge leaks
            // above the header and cell content sits against/under the scrollbar.
            const int sbWidth = GetVerticalScrollbarWidth();   // 0 when hidden
            ctx->PushState();
            ctx->ClipRect(Rect2Di(contentRect.x,
                                  contentRect.y + headerHeight,
                                  contentRect.width  - sbWidth,
                                  contentRect.height - headerHeight));
            loadingDrawn = false;
            // Rows start below the (optional) fixed header band and scroll beneath it.
            int currentY = contentRect.y + headerHeight - scrollOffsetY;
            // One flag per drawn level, the top level included (pipes[0]) - see the
            // declaration of RenderNode.
            std::vector<bool> pipes;
            if (rootVisible) {
                pipes.push_back(false);   // the root row has no sibling below it
                RenderNode(ctx, rootNode.get(), currentY, 0, contentRect, pipes);
            } else {
                // Hidden root: its children are the top level, at depth 0.
                RenderChildNodes(ctx, rootNode.get(), currentY, -1, contentRect, pipes);
            }
            ctx->PopState();
            // A loading row on screen keeps the bars sliding; none stops them.
            UpdateLoadingTicks();
        }

        // Draw the fixed header band last so rows scrolled up are covered by it.
        if (headerHeight > 0) {
            RenderHeader(ctx, Rect2Di(contentRect.x, contentRect.y, contentRect.width, headerHeight));
        }

        // Draw scrollbar if needed (translate to scrollbar's bounds origin)
        if (verticalScrollbar->IsVisible()) {
            ctx->PushState();
            auto sbB = verticalScrollbar->GetBounds();
            ctx->Translate(sbB.TopLeft());
            verticalScrollbar->Render(ctx, dirtyRect);
            ctx->PopState();
        }

        // Floating "go to selection" / "move to the top" buttons, drawn over
        // everything else.
        RenderScrollToSelectionButton(ctx);
        RenderScrollToTopButton(ctx);
    }

    void UltraCanvasTreeView::UpdateScrollbars() {
        // Mid-rebuild the tree is half-built - right after SetRootNode it is
        // empty - so measuring it now would clamp the scroll offset against a
        // content height that is not the real one, which is exactly how a
        // rebuilt tree used to jump back to the top. EndRebuild() measures.
        if (rebuildDepth > 0) return;
        if (!rootNode) {
            maxScrollY = 0;
            verticalScrollbar->SetVisible(false);
            return;
        }

        int headerHeight = GetHeaderHeight();
        int totalHeight = GetTotalVisibleHeight();
        int viewHeight = GetRowsViewHeight();   // what the rows are actually shown in

        maxScrollY = std::max(0, totalHeight - viewHeight);
        bool hasVerticalScrollbar = maxScrollY > 0;

        verticalScrollbar->SetVisible(hasVerticalScrollbar);

        if (hasVerticalScrollbar) {
            // Position scrollbar in element-local space, below the header band.
            int localPaddingX = GetBorderLeftWidth();
            int localPaddingY = GetBorderTopWidth();
            int paddingW = GetWidth() - GetTotalBorderHorizontal();
            int paddingH = GetHeight() - GetTotalBorderVertical();
            int scrollbarWidth = verticalScrollbar->GetStyle().Gutter();
            int sbX = localPaddingX + paddingW - scrollbarWidth;
            int sbY = localPaddingY + headerHeight;
            int sbHeight = paddingH - headerHeight;

            verticalScrollbar->SetPosition(sbX, sbY);
            verticalScrollbar->SetSize(scrollbarWidth, sbHeight);
            verticalScrollbar->SetViewportSize(viewHeight);
            verticalScrollbar->SetContentSize(totalHeight);
        }
        ClampScrollOffset();
    }

    void UltraCanvasTreeView::ClampScrollOffset() {
        scrollOffsetY = std::max(0, std::min(scrollOffsetY, maxScrollY));
        if (verticalScrollbar->IsVisible()) {
            verticalScrollbar->SetScrollPosition(scrollOffsetY);
        }
    }

    int UltraCanvasTreeView::GetRowsViewHeight() const {
        // Exactly what Render() clips the rows to: the content box - the
        // element without its border and padding - less the fixed header band.
        // GetHeight() counts the border and the padding as room for rows,
        // which it is not: a tree with a 1 px border measured two pixels more
        // than it shows, so the last row ended under the content edge, the
        // scroll range stopped that much short of it, and a page of rows was
        // one row longer than a page.
        const Rect2Di content = UltraCanvasUIElement::GetLocalContentRect();
        return std::max(0, content.height - GetHeaderHeight());
    }

    int UltraCanvasTreeView::GetTotalVisibleHeight() {
        if (!rootNode) return 0;
        if (rootVisible) {
            return (1 + rootNode->GetVisibleChildCount()) * rowHeight;
        }
        // A hidden root never enters the Expanded state, yet Render() and
        // GetNodeAtY() always walk its children as the top level. Mirror that
        // here instead of calling rootNode->GetVisibleChildCount(), which gates
        // on the (never-expanded) root and would report zero content — leaving
        // maxScrollY at 0 so the scrollbar and wheel scrolling never engaged.
        int count = 0;
        for (const auto &child : rootNode->children) {
            if (child->IsShown()) {
                count++;
                count += child->GetVisibleChildCount();
            }
        }
        return count * rowHeight;
    }

    int UltraCanvasTreeView::GetNodeDisplayY(TreeNode *node) {
        if (!rootNode || !node) return 0;

        int y = 0;
        std::function<bool(TreeNode *, int &)> findNodeY = [&](TreeNode *current, int &currentY) -> bool {
            if (current == node) {
                y = currentY;
                return true;
            }

            currentY += rowHeight;

            if (current->IsExpanded()) {
                for (auto &child: current->children) {
                    if (child->IsShown() && findNodeY(child.get(), currentY)) {
                        return true;
                    }
                }
            }

            return false;
        };

        int currentY = 0;
        if (rootVisible) {
            findNodeY(rootNode.get(), currentY);
        } else {
            for (auto &child: rootNode->children) {
                if (child->IsShown() && findNodeY(child.get(), currentY)) break;
            }
        }
        return y;
    }

    TreeNode *UltraCanvasTreeView::GetNodeAtY(int y) {
        if (!rootNode) return nullptr;

        // y is element-local now; subtract local content offset + header band + add scroll
        int localContentY = GetBorderTopWidth() + GetPaddingTop() + GetHeaderHeight();
        // Below the rows' viewport - in the padding or on the bottom border -
        // there is no row, however many rows the scroll offset puts under that
        // y further down the content. Render() stops the rows at the same
        // edge, so a point past it is over nothing: it used to name the row
        // that would have been drawn there, and a click on the bottom border
        // selected it.
        if (y >= localContentY + GetRowsViewHeight()) return nullptr;
        int relativeY = y - localContentY + scrollOffsetY;
        if (relativeY < 0) return nullptr;   // click landed in the fixed header band
        int nodeIndex = relativeY / rowHeight;

        if (nodeIndex < 0) return nullptr;

        int currentIndex = 0;
        std::function<TreeNode *(TreeNode *)> findNode = [&](TreeNode *current) -> TreeNode * {
            if (currentIndex == nodeIndex) {
                return current;
            }

            currentIndex++;

            if (current->IsExpanded()) {
                for (auto &child: current->children) {
                    if (child->IsShown()) {
                        TreeNode *found = findNode(child.get());
                        if (found) return found;
                    }
                }
            }

            return nullptr;
        };

        if (rootVisible) return findNode(rootNode.get());
        for (auto &child: rootNode->children) {
            if (!child->IsShown()) continue;
            if (TreeNode *found = findNode(child.get())) return found;
        }
        return nullptr;
    }

    int UltraCanvasTreeView::GetTreeLineX(const Rect2Di &contentRect, int level) const {
        return GetRowOriginX(contentRect, level) + kExpanderButtonOffset + kExpanderButtonSize / 2;
    }

    // Both helpers expect the caller to have pushed the render state: they leave
    // the stroke width and the dash pattern behind them.
    void UltraCanvasTreeView::DrawTreeLineV(IRenderContext *ctx, int x, int yFrom, int yTo) {
        if (!ctx || yTo <= yFrom) return;
        // The line sits on a half-pixel so a 1px stroke covers exactly one column
        // of pixels. The dashes are measured from yFrom, and the offset pulls the
        // dots onto even device rows - so the trunks of separate rows, and the
        // horizontal stubs below, all land on one shared dot grid.
        if (lineStyle == TreeLineStyle::Dotted) {
            ctx->SetLineDash(UCDashPattern({1.0, 1.0}, static_cast<double>(yFrom & 1)));
        }
        ctx->SetStrokeWidth(1.0);
        ctx->DrawLine(Point2Dd(x + 0.5, yFrom), Point2Dd(x + 0.5, yTo), lineColor);
    }

    void UltraCanvasTreeView::DrawTreeLineH(IRenderContext *ctx, int y, int xFrom, int xTo) {
        if (!ctx || xTo <= xFrom) return;
        if (lineStyle == TreeLineStyle::Dotted) {
            ctx->SetLineDash(UCDashPattern({1.0, 1.0}, static_cast<double>(xFrom & 1)));
        }
        ctx->SetStrokeWidth(1.0);
        ctx->DrawLine(Point2Dd(xFrom, y + 0.5), Point2Dd(xTo, y + 0.5), lineColor);
    }

    void UltraCanvasTreeView::RenderChildNodes(IRenderContext *ctx, TreeNode *node, int &currentY, int level,
                                               const Rect2Di &contentRect, std::vector<bool> &pipes) {
        // The last visible child ends its parent's connector: everything above it
        // keeps the trunk running down to the next sibling.
        TreeNode *lastVisible = nullptr;
        for (auto &child: node->children) {
            if (child->IsShown()) lastVisible = child.get();
        }
        if (!lastVisible) return;

        pipes.push_back(false);
        for (auto &child: node->children) {
            if (!child->IsShown()) continue;
            pipes.back() = (child.get() != lastVisible);
            RenderNode(ctx, child.get(), currentY, level + 1, contentRect, pipes);
        }
        pipes.pop_back();
    }

    void UltraCanvasTreeView::RenderNode(IRenderContext *ctx, TreeNode *node, int &currentY, int level,
                                         const Rect2Di &contentRect, std::vector<bool> &pipes) {
        if (!node || !node->IsShown()) return;

        const int nodeY = currentY;
        currentY += rowHeight;

        // Rows scrolled out of the viewport cost nothing but their height; their
        // children still have to be walked so the ones below land correctly. The top
        // edge is the header bottom, not contentRect.y, so rows fully behind the fixed
        // header band are culled rather than drawn and clipped away.
        const bool offscreen = (nodeY + rowHeight < contentRect.y + GetHeaderHeight()
                                || nodeY > contentRect.Bottom());

        if (!offscreen) {
            const int nodeX = GetRowOriginX(contentRect, level);
            const int sbWidth = verticalScrollbar->IsVisible() ? verticalScrollbar->GetWidth() : 0;
            const int nodeWidth = contentRect.width - sbWidth;

            // Let a subclass fully own the row (e.g. a full-width section-header bar).
            if (RenderNodeFullRow(ctx, node, nodeY, contentRect, nodeWidth)) {
                if (node->IsExpanded()) RenderChildNodes(ctx, node, currentY, level, contentRect, pipes);
                return;
            }

            // Draw node background
            Color bgColor = backgroundColor;
            if (node == dropTargetNode) {
                bgColor = dropTargetColor;
            } else if (node->selected) {
                bgColor = UltraCanvasTheme::Accented(selectionColor);
            } else if (node->hovered) {
                bgColor = hoverColor;
            } else if (node->data.backgroundColor != Colors::Transparent) {
                bgColor = node->data.backgroundColor;
            }

            if (bgColor != backgroundColor) {
                ctx->DrawFilledRectangle(Rect2Di(contentRect.x + 1, nodeY, nodeWidth - 2, rowHeight), bgColor);
            }

            // The focus ring: a dashed one-pixel outline round the row the keys
            // continue from, only while the tree holds the keyboard focus - so
            // a focused row is told from one that is merely selected, and a
            // selected tree that lost the focus shows no ring. Drawn over the
            // background and under the lines, icon and label. The automatic
            // colour contrasts with the row it sits on: the selection text
            // colour (SelectedRowTextColor) on the selection background,
            // the selection colour on any other row.
            if (node == focusedNode && IsFocused()) {
                const Color onSelection = SelectedRowTextColor();
                const Color ring = focusRingColor.a > 0 ? focusRingColor
                                 : (bgColor == UltraCanvasTheme::Accented(selectionColor) ? onSelection : UltraCanvasTheme::Accented(selectionColor));
                ctx->PushState();
                ctx->SetLineDash(UCDashPattern({2.0, 2.0}));
                ctx->DrawFilledRectangle(Rect2Di(contentRect.x + 2, nodeY + 1, nodeWidth - 4, rowHeight - 2),
                                         Colors::Transparent, 1.0f, ring);
                ctx->SetLineDash(UCDashPattern::EMPTY);
                ctx->PopState();
            }

            const bool hasExpander = showExpandButtons && node->HasChildren();
            // The expander slot - and the check flag slot behind it - are reserved on
            // every row, so the icon and label of a childless or unflagged node sit at
            // the same x as those of its siblings.
            const int slotEnd = nodeX + (showExpandButtons ? kExpanderSlot : 0);
            int textX = slotEnd + (showCheckboxes ? kCheckboxSlot : 0) + textPadding;

            // Connecting lines: the trunks of the ancestors that continue past this
            // row, plus the elbow that ties this row to its parent's trunk. Drawn
            // after the row background (so they stay visible on a selected row) and
            // before the expander button, which caps the elbow. Column -1 is the
            // root-level trunk, drawn only when there is a gutter to hold it.
            const int firstColumn = GetRootGutter() > 0 ? -1 : 0;
            if (lineStyle != TreeLineStyle::NoLine && level - 1 >= firstColumn) {
                const int rowMidY = nodeY + rowHeight / 2;
                ctx->PushState();   // the dash pattern must not outlive the row
                for (int column = firstColumn; column + 1 < level; ++column) {
                    if (pipes[column + 1]) {
                        DrawTreeLineV(ctx, GetTreeLineX(contentRect, column), nodeY, nodeY + rowHeight);
                    }
                }
                const int trunkX = GetTreeLineX(contentRect, level - 1);
                // A last child stops the trunk at its own row centre; the others let
                // it run on to the sibling below.
                DrawTreeLineV(ctx, trunkX, nodeY, pipes[level] ? nodeY + rowHeight : rowMidY + 1);
                // The stub runs to the expander button, else to the check flag, else
                // all the way to the icon - stopping a hair short of it, so a dotted
                // line never touches a glyph on a row that carries no icon.
                const int stubEnd = hasExpander ? nodeX + kExpanderButtonOffset
                                                : (showCheckboxes ? slotEnd + kCheckboxLead
                                                                  : textX - 2);
                DrawTreeLineH(ctx, rowMidY, trunkX, stubEnd);
                ctx->PopState();
            }

            // Draw expand/collapse button
            if (hasExpander) {
                int buttonX = nodeX + kExpanderButtonOffset;
                int buttonY = nodeY + (rowHeight - kExpanderButtonSize) / 2;

                if (expanderStyle == TreeExpanderStyle::Chevron) {
                    // An arrow in the button's square: > closed, v open.
                    const double cx = buttonX + kExpanderButtonSize / 2.0;
                    const double cy = buttonY + kExpanderButtonSize / 2.0;
                    std::vector<Point2Dd> arrow;
                    if (node->IsExpanded()) arrow = {{cx - 3.5, cy - 1.75}, {cx, cy + 1.75}, {cx + 3.5, cy - 1.75}};
                    else                    arrow = {{cx - 1.75, cy - 3.5}, {cx + 1.75, cy}, {cx - 1.75, cy + 3.5}};
                    ctx->PushState();
                    ctx->SetStrokePaint(expanderArrowColor);
                    ctx->SetStrokeWidth(1.5);
                    ctx->SetLineCap(LineCap::Round);
                    ctx->SetLineJoin(LineJoin::Round);
                    ctx->DrawLinePath(arrow, false);
                    ctx->PopState();
                } else {
                    // Draw button background
                    ctx->DrawFilledRectangle(Rect2Di(buttonX, buttonY, kExpanderButtonSize, kExpanderButtonSize),
                                             expandButtonColor, 1.0, expandButtonBorderColor);

                    // Draw +/- symbol
                    ctx->DrawFilledRectangle(Rect2Di(buttonX + 3, buttonY + 5, 6, 2), expandButtonSymbolColor);
                    if (!node->IsExpanded()) {
                        ctx->DrawFilledRectangle(Rect2Di(buttonX + 5, buttonY + 3, 2, 6), expandButtonSymbolColor);
                    }
                }
            }

            // Draw the check flag
            if (showCheckboxes) {
                RenderCheckbox(ctx, node, GetCheckboxRect(node, nodeX, nodeY));
            }

            // Draw left icon
            if (node->data.leftIcon.visible && !node->data.leftIcon.iconPath.empty()) {
                DrawNodeIcon(ctx, node, node->data.leftIcon,
                             Rect2Dd(textX, nodeY + (rowHeight - node->data.leftIcon.height) / 2,
                                     node->data.leftIcon.width, node->data.leftIcon.height));
                textX += node->data.leftIcon.width + iconSpacing;
            }

            // Draw the row's label/content (Classic single text run; subclasses draw columns).
            RenderNodeLabel(ctx, node, nodeY, textX, nodeWidth, sbWidth, contentRect);

            // Its children being fetched: the bar along the foot of the row,
            // from the icon to the right edge.
            if (node->data.loading) {
                DrawLoadingBar(ctx, slotEnd, nodeY, contentRect.x + nodeWidth - 4 - slotEnd);
                loadingDrawn = true;
            }
        }

        // Render children if expanded
        if (node->IsExpanded()) {
            RenderChildNodes(ctx, node, currentY, level, contentRect, pipes);
        }
    }

    // ===== LOADING ROWS =====

    UltraCanvasTreeView::~UltraCanvasTreeView() {
        // The timer's callback captures `this`.
        if (loadingTimer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(loadingTimer);
            loadingTimer = InvalidTimerId;
        }
    }

    void UltraCanvasTreeView::DrawLoadingBar(IRenderContext *ctx, int x, int nodeY, int width) {
        if (width <= 0) return;
        // The folder display's bar in small: a faint track, and a segment a
        // quarter of its width sliding across once every 1.2 s - a fetch has
        // no total to fill towards, and the movement says it is still going.
        const int height = 2;
        const Rect2Di bar(x, nodeY + rowHeight - height - 1, width, height);
        Color track = loadingBarColor;
        track.a = 50;
        if (loadingTimer == InvalidTimerId)
            loadingSince = std::chrono::steady_clock::now();
        const double elapsed = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - loadingSince).count();
        const double phase = std::fmod(elapsed, 1.2) / 1.2;
        const double segment = std::max(16.0, width / 4.0);
        const double segX = bar.x - segment + phase * (bar.width + segment);
        ctx->PushState();
        ctx->ClipRect(bar);
        ctx->SetFillPaint(track);
        ctx->FillRectangle(Rect2Dd(bar));
        ctx->SetFillPaint(loadingBarColor);
        ctx->FillRectangle(Rect2Dd(segX, bar.y, segment, bar.height));
        ctx->PopState();
    }

    void UltraCanvasTreeView::UpdateLoadingTicks() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        if (!loadingDrawn) {
            if (loadingTimer != InvalidTimerId) {
                app->StopTimer(loadingTimer);
                loadingTimer = InvalidTimerId;
            }
            return;
        }
        if (loadingTimer != InvalidTimerId) return;
        // 40 ms: a smooth slide; the frame it asks for decides whether to go on.
        loadingTimer = app->StartTimer(40, true, [this](TimerId) { RequestRedraw(); });
    }

    // ===== CHECK FLAGS =====

    Rect2Di UltraCanvasTreeView::GetCheckboxRect(TreeNode *node, int rowOriginX, int nodeY) const {
        if (!showCheckboxes || !node || !node->data.showCheckbox) return Rect2Di(0, 0, 0, 0);
        const int boxX = rowOriginX + (showExpandButtons ? kExpanderSlot : 0) + kCheckboxLead;
        return Rect2Di(boxX, nodeY + (rowHeight - kCheckboxSize) / 2, kCheckboxSize, kCheckboxSize);
    }

    void UltraCanvasTreeView::RenderCheckbox(IRenderContext *ctx, TreeNode *node, const Rect2Di &box) {
        if (!ctx || box.width <= 0) return;

        ctx->DrawFilledRectangle(box, checkboxBackgroundColor, 1.0, checkboxBorderColor);

        switch (node->data.checkState) {
            case TreeCheckState::Checked: {
                // A tick drawn as two strokes, inset so it never touches the border.
                ctx->PushState();
                ctx->SetStrokeWidth(2.0);
                const double left = box.x + box.width * 0.24;
                const double mid = box.x + box.width * 0.44;
                const double right = box.x + box.width * 0.78;
                const double midY = box.y + box.height * 0.52;
                const double lowY = box.y + box.height * 0.74;
                const double highY = box.y + box.height * 0.26;
                ctx->DrawLine(Point2Dd(left, midY), Point2Dd(mid, lowY), checkboxCheckColor);
                ctx->DrawLine(Point2Dd(mid, lowY), Point2Dd(right, highY), checkboxCheckColor);
                ctx->PopState();
                break;
            }
            case TreeCheckState::Mixed: {
                // Part of the subtree is checked: a filled square rather than a tick,
                // so "some" never reads as "all" at a glance.
                const int inset = std::max(3, box.width / 4);
                ctx->DrawFilledRectangle(Rect2Di(box.x + inset, box.y + inset,
                                                 box.width - 2 * inset, box.height - 2 * inset),
                                         checkboxCheckColor);
                break;
            }
            case TreeCheckState::Unchecked:
            default:
                break;
        }
    }

    void UltraCanvasTreeView::AssignCheckState(TreeNode *node, TreeCheckState state) {
        if (!node || node->data.checkState == state) return;
        node->data.checkState = state;
        if (onNodeCheckChanged) onNodeCheckChanged(node, state);
    }

    void UltraCanvasTreeView::ApplyCheckStateToSubtree(TreeNode *node, TreeCheckState state) {
        if (!node) return;
        AssignCheckState(node, state);
        for (auto &child: node->children) {
            ApplyCheckStateToSubtree(child.get(), state);
        }
    }

    void UltraCanvasTreeView::RefreshAncestorCheckStates(TreeNode *node) {
        for (TreeNode *parent = node ? node->parent : nullptr; parent; parent = parent->parent) {
            int checked = 0;
            int total = 0;
            bool anyMixed = false;
            for (auto &child: parent->children) {
                total++;
                if (child->data.checkState == TreeCheckState::Checked) checked++;
                else if (child->data.checkState == TreeCheckState::Mixed) anyMixed = true;
            }
            TreeCheckState state = TreeCheckState::Unchecked;
            if (total > 0 && checked == total) state = TreeCheckState::Checked;
            else if (anyMixed || checked > 0) state = TreeCheckState::Mixed;
            AssignCheckState(parent, state);
        }
    }

    void UltraCanvasTreeView::SetNodeCheckState(TreeNode *node, TreeCheckState state) {
        if (!node) return;
        if (checkPropagation && state != TreeCheckState::Mixed) {
            ApplyCheckStateToSubtree(node, state);
        } else {
            AssignCheckState(node, state);
        }
        if (checkPropagation) RefreshAncestorCheckStates(node);
        RequestRedraw();
    }

    void UltraCanvasTreeView::SetNodeChecked(const std::string &nodeId, bool checked) {
        SetNodeChecked(FindNode(nodeId), checked);
    }

    void UltraCanvasTreeView::ToggleNodeCheck(TreeNode *node) {
        if (!node) return;
        // Mixed counts as "not yet checked": the click that follows a partial
        // subtree completes it rather than clearing it.
        SetNodeCheckState(node, node->data.checkState == TreeCheckState::Checked
                                        ? TreeCheckState::Unchecked
                                        : TreeCheckState::Checked);
    }

    std::vector<TreeNode *> UltraCanvasTreeView::GetCheckedNodes() const {
        std::vector<TreeNode *> checked;
        std::function<void(TreeNode *)> collect = [&](TreeNode *node) {
            if (!node) return;
            if (node->data.checkState == TreeCheckState::Checked) checked.push_back(node);
            for (const auto &child: node->children) collect(child.get());
        };
        if (rootNode) {
            if (rootVisible) collect(rootNode.get());
            else for (const auto &child: rootNode->children) collect(child.get());
        }
        return checked;
    }

    void UltraCanvasTreeView::SetAllChecked(bool checked) {
        if (!rootNode) return;
        const TreeCheckState state = checked ? TreeCheckState::Checked : TreeCheckState::Unchecked;
        if (rootVisible) {
            ApplyCheckStateToSubtree(rootNode.get(), state);
        } else {
            // The hidden root is not a row, but it still carries the state its
            // children agree on so a later propagation reads it correctly.
            rootNode->data.checkState = state;
            for (auto &child: rootNode->children) ApplyCheckStateToSubtree(child.get(), state);
        }
        RequestRedraw();
    }

    void UltraCanvasTreeView::RenderNodeLabel(IRenderContext *ctx, TreeNode *node, int nodeY,
                                              int textX, int nodeWidth, int sbWidth,
                                              const Rect2Di &contentRect) {
        // Classic mode: single text run + optional right icon.
        Color nodeTextColor = NodeTextColor(node);
        ctx->SetFontSize(fontSize);
        ctx->SetTextPaint(nodeTextColor);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        auto layout = ctx->GetOrCreateTextLayout(node->data.text, Size2Di(nodeWidth - textX, rowHeight), textIsMarkup);
        if (layout) {
            ctx->DrawTextLayout(*layout, Point2Dd(textX, nodeY));
        }

        // Draw right icon
        if (node->data.rightIcon.visible && !node->data.rightIcon.iconPath.empty()) {
            int rightIconX = contentRect.Right() - node->data.rightIcon.width - textPadding - sbWidth;

            DrawNodeIcon(ctx, node, node->data.rightIcon,
                         Rect2Dd(rightIconX, nodeY + (rowHeight - node->data.rightIcon.height) / 2,
                                 node->data.rightIcon.width, node->data.rightIcon.height));
        }
    }

    void UltraCanvasTreeView::DrawNodeIcon(IRenderContext *ctx, const TreeNode *node,
                                           const TreeNodeIcon &icon, const Rect2Dd &rect) const {
        if (!ctx || !node || icon.iconPath.empty()) return;
        if (icon.drawnInTextColor) {
            ctx->DrawMask(NodeTextColor(node), icon.iconPath, rect, ImageFitMode::Contain);
        } else {
            ctx->DrawImage(icon.iconPath, rect, ImageFitMode::Contain);
        }
    }

    void UltraCanvasTreeView::ExpandNodeRecursive(TreeNode *node) {
        if (node && node->HasChildren()) {
            node->Expand();
            for (auto &child: node->children) {
                ExpandNodeRecursive(child.get());
            }
        }
    }

    void UltraCanvasTreeView::CollapseNodeRecursive(TreeNode *node) {
        if (node && node->HasChildren()) {
            node->Collapse();
            for (auto &child: node->children) {
                CollapseNodeRecursive(child.get());
            }
        }
    }

    bool UltraCanvasTreeView::HandleMouseDown(const UCEvent &event) {
        if (!Contains(event.pointer)) return false;

        // The right button belongs to the context menu (fired on MouseUp) —
        // it must not move the selection to the node under the cursor.
        if (event.button == UCMouseButton::Right) {
            return onNodeRightClicked != nullptr;
        }

        // A click gives the tree the keyboard focus, so the arrow keys continue
        // from the row it lands on - the list view does the same.
        SetFocus(true);

//        lastMousePos = Point2Di(event.pointer.x, event.pointer.y);

        // Check if clicking on scrollbar
//        if (hasVerticalScrollbar && event.pointer.x >= GetX() + GetWidth() - scrollbarWidth) {
//            isDragging = true;
//            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
//            return true;
//        }

        TreeNode *clickedNode = GetNodeAtY(event.pointer.y);
        if (clickedNode) {
            // nodeX in element-local space. node->level is absolute depth from
            // the root, but Render() draws a hidden root's children as the top
            // level (display level 0) — so mirror that offset here, otherwise
            // the expand-button hit box lands one indent too far right (over the
            // node icon instead of the "+"). GetRowOriginX adds the root-line
            // gutter, which shifts every row when the root connectors are drawn.
            Rect2Di localContentRect = GetLocalContentRect();
            int displayLevel = clickedNode->level - (rootVisible ? 0 : 1);
            int nodeX = GetRowOriginX(localContentRect, displayLevel);

            // Check if clicking on expand/collapse button
            if (showExpandButtons && clickedNode->HasChildren() &&
                event.pointer.x >= nodeX &&
                event.pointer.x <= nodeX + kExpanderButtonOffset + kExpanderButtonSize) {
                ToggleNode(clickedNode);
                if (clickedNode->IsExpanded() && showFirstChildOnExpand) {
                    ExpandFirstChildNode(clickedNode);
                }
                return true;
            }

            // Check if clicking the row's check flag: it toggles the flag and
            // leaves the selection where it was.
            if (showCheckboxes) {
                Rect2Di box = GetCheckboxRect(clickedNode, nodeX, 0);
                if (box.width > 0 && event.pointer.x >= box.x && event.pointer.x < box.Right()) {
                    ToggleNodeCheck(clickedNode);
                    return true;
                }
            }

            // Regular node selection
            bool addToSelection = (event.ctrl && selectionMode == TreeSelectionMode::Multiple);
            SelectNode(clickedNode, addToSelection);
            // The press may become a drag of this row once the pointer has
            // travelled far enough (HandleMouseMove). Captured, the moves
            // past the tree's edge - which scroll it - and the release
            // arrive wherever the pointer goes.
            if (nodeDragEnabled && event.button == UCMouseButton::Left) {
                dragCandidateNode = clickedNode;
                nodeDragActive = false;
                nodeDragStart = event.pointer;
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
            }
            focusedNode = clickedNode;
            if (autoExpandSelectedNode && !focusedNode->children.empty() && !focusedNode->IsExpanded()) {
                ExpandNode(focusedNode);
                if (showFirstChildOnExpand) {
                    ExpandFirstChildNode(focusedNode);
                }
            } else if (showFirstChildOnExpand && !addToSelection &&
                       focusedNode->IsExpanded()) {
                // "Jump to first entry" is about selecting a heading, not only
                // about opening it: a click on a parent that is already open
                // (an ExpandAll'd settings tree, say) moves on to its first
                // child too, so a heading whose page is its first sub page is
                // never the row left selected.
                ExpandFirstChildNode(focusedNode);
            }

            // If a parent node sitting at the bottom of the view was clicked,
            // nudge the scroll down one row to reveal that more entries follow.
            ScrollDownIfLastVisibleParent(clickedNode);
        } else {
            ClearSelection();
            focusedNode = nullptr;
        }
        return true;
    }

    bool UltraCanvasTreeView::HandleMouseMove(const UCEvent &event) {
        if (dragCandidateNode) {
            if (!nodeDragActive) {
                const int dx = event.pointer.x - nodeDragStart.x;
                const int dy = event.pointer.y - nodeDragStart.y;
                if (dx * dx + dy * dy >= NodeDragThreshold * NodeDragThreshold) nodeDragActive = true;
            }
            if (nodeDragActive) {
                UpdateNodeDragTarget(event);
                return true;
            }
        }

        // Update hover state
        TreeNode *newHovered = GetNodeAtY(event.pointer.y);
        if (newHovered != hoveredNode) {
            if (hoveredNode) hoveredNode->hovered = false;
            hoveredNode = newHovered;
            if (hoveredNode) hoveredNode->hovered = true;
            RequestRedraw();
            return true;
        }
        return false;
    }

    bool UltraCanvasTreeView::HandleMouseUp(const UCEvent &event) {
        if (dragCandidateNode && event.button == UCMouseButton::Left) {
            const bool wasDragging = nodeDragActive;
            TreeNode *dragged = dragCandidateNode;
            TreeNode *target = wasDragging ? dropTargetNode : nullptr;
            // The drag is over before the handler runs: it may rebuild the
            // tree, which would leave every pointer above dangling.
            EndNodeDrag();
            if (dragged && target && onNodeDragDrop) onNodeDragDrop(dragged, target);
            if (wasDragging) return true;
        }

        // Right-click context menu on the node under the cursor. Only the
        // right button fires it — this used to trigger on every release.
        if (event.button == UCMouseButton::Right) {
            TreeNode *rightClickedNode = GetNodeAtY(event.pointer.y);
            if (rightClickedNode && onNodeRightClicked) {
                onNodeRightClicked(rightClickedNode, event);
                return true;
            }
        }
        return false;
    }

    bool UltraCanvasTreeView::HandleMouseDoubleClick(const UCEvent &event) {
        TreeNode *doubleClickedNode = GetNodeAtY(event.pointer.y);
        if (doubleClickedNode) {
            if (doubleClickedNode->HasChildren()) {
                ToggleNode(doubleClickedNode);
            }

            if (onNodeDoubleClicked) {
                onNodeDoubleClicked(doubleClickedNode);
            }
            if (showFirstChildOnExpand && doubleClickedNode->IsExpanded()) {
                ExpandFirstChildNode(doubleClickedNode);
            }
            RequestRedraw();
            return true;
        }
        return false;
    }

    // ===== FINGER-DRAG SCROLLING =====

    bool UltraCanvasTreeView::CanScrollByTouch(int dx, int dy) const {
        if (std::abs(dy) < std::abs(dx)) return false;   // the rows move up and down only
        if (dy < 0) return scrollOffsetY < maxScrollY;
        return dy > 0 && scrollOffsetY > 0;
    }

    bool UltraCanvasTreeView::ScrollByTouch(int dx, int dy) {
        (void)dx;
        if (dy == 0) return false;
        if (verticalScrollbar && verticalScrollbar->IsVisible()) {
            // onScrollChange writes scrollOffsetY back.
            return verticalScrollbar->FollowFinger(dy);
        }
        const int before = scrollOffsetY;
        scrollOffsetY -= dy;
        ClampScrollOffset();
        if (scrollOffsetY == before) return false;
        RequestRedraw();
        return true;
    }

    bool UltraCanvasTreeView::ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const {
        (void)dx;
        (void)dy;
        if (!verticalScrollbar || !verticalScrollbar->IsVisible()) return false;
        const Point2Df origin = GetPositionInWindow();
        const Point2Df local(static_cast<float>(pressInWindow.x) - origin.x,
                             static_cast<float>(pressInWindow.y) - origin.y);
        return verticalScrollbar->GetBounds().Contains(local);
    }

    bool UltraCanvasTreeView::HandleMouseWheel(const UCEvent &event) {
        if (verticalScrollbar->IsVisible()) {
            // Route through the scrollbar so wheel scrolling is smoothly
            // animated; one line step = one row, wheelScrollLines rows/notch.
            verticalScrollbar->GetStyleRef().scrollSpeed = std::max(1, rowHeight);
            return verticalScrollbar->ScrollByTravel(event.WheelTravel());
        }
        int scrollAmount = event.wheelDelta * rowHeight * 3; // Scroll 3 rows per wheel notch
        ScrollBy(-scrollAmount);
        return true;
    }

    bool UltraCanvasTreeView::OnWheelTravel(const UCEvent &event) {
        // The rows follow a touchpad's travel as it comes, through the
        // scrollbar; a tree with no bar showing has nothing to scroll and
        // leaves the travel to the view around it.
        if (IsDisabled() || !IsVisible() || !verticalScrollbar->IsVisible()) return false;
        HandleMouseWheel(event);
        return true;
    }

    // Keys arrive here only while the tree holds the window's focus (the
    // application sends keyboard events to the focused element), which a click
    // on the tree or a Tab gives it. The keys are read from the platform
    // independent virtualKey: nativeKeyCode is the backend's own code, and
    // the Windows virtual-key numbers this once compared against matched
    // nothing on Linux or macOS. Returns true for a key the tree acted on, so
    // a scrolling container above it does not scroll on the same arrow.
    bool UltraCanvasTreeView::HandleKeyDown(const UCEvent &event) {
        if (nodeDragActive && event.virtualKey == UCKeys::Escape) {
            EndNodeDrag();
            return true;
        }
        if (!rootNode) return false;

        // No row yet (the tree was reached by Tab, or the row it had was
        // removed): the first key into the tree picks an end to start from.
        if (!focusedNode) {
            switch (event.virtualKey) {
                case UCKeys::Down:
                case UCKeys::Right:
                case UCKeys::PageDown:
                case UCKeys::Home: {
                    TreeNode *first = GetFirstVisibleNode();
                    while (IsSteppedOverByKeys(first)) first = GetNextVisibleNode(first);
                    if (!first) return false;
                    MoveFocusTo(first);
                    return true;
                }
                case UCKeys::Up:
                case UCKeys::PageUp:
                case UCKeys::End: {
                    TreeNode *last = GetLastVisibleNode();
                    while (IsSteppedOverByKeys(last)) last = GetPreviousVisibleNode(last);
                    if (!last) return false;
                    MoveFocusTo(last);
                    return true;
                }
                default:
                    return false;
            }
        }

        switch (event.virtualKey) {
            case UCKeys::Up:
                NavigateUp();
                return true;
            case UCKeys::Down:
                NavigateDown();
                return true;
            case UCKeys::PageUp:
                NavigatePageUp();
                return true;
            case UCKeys::PageDown:
                NavigatePageDown();
                return true;
            case UCKeys::Left:
                if (focusedNode->IsExpanded() && focusedNode->HasChildren()) {
                    CollapseNode(focusedNode);
                } else if (focusedNode->parent &&
                           (rootVisible || focusedNode->parent != rootNode.get())) {
                    // The hidden root is not a row, so the top level has no
                    // parent to go to.
                    MoveFocusTo(focusedNode->parent);
                }
                return true;
            case UCKeys::Right:
                if (focusedNode->HasChildren()) {
                    if (!focusedNode->IsExpanded()) {
                        ExpandNode(focusedNode);
                        if (showFirstChildOnExpand) {
                            ExpandFirstChildNode(focusedNode);
                        }
                    } else {
                        NavigateDown();
                    }
                }
                return true;
            case UCKeys::Enter:
                if (focusedNode->HasChildren()) {
                    ToggleNode(focusedNode);
                }
                if (onNodeDoubleClicked) {
                    onNodeDoubleClicked(focusedNode);
                }
                if (showFirstChildOnExpand && focusedNode->IsExpanded()) {
                    ExpandFirstChildNode(focusedNode);
                }
                return true;
            case UCKeys::Space: {
                const bool ticks = showCheckboxes && focusedNode->data.showCheckbox;
                // Ctrl+Space adds the row to a multi-selection. Any other
                // modifier makes it somebody's shortcut (Super+Space is the
                // next keyboard layout), not the tree's key.
                const bool adds = event.ctrl && !ticks && selectionMode == TreeSelectionMode::Multiple;
                if (event.alt || event.meta || (event.ctrl && !adds)) return false;
                // With check flags on, the space bar is the keyboard equivalent of
                // clicking the box - the row is already focused, so selecting it
                // again would do nothing visible.
                if (ticks) {
                    ToggleNodeCheck(focusedNode);
                } else {
                    SelectNode(focusedNode, adds);
                }
                return true;
            }
            case UCKeys::Home: {
                TreeNode *first = GetFirstVisibleNode();
                while (IsSteppedOverByKeys(first)) first = GetNextVisibleNode(first);
                if (first) MoveFocusTo(first);
                return true;
            }
            case UCKeys::End: {
                TreeNode *last = GetLastVisibleNode();
                while (IsSteppedOverByKeys(last)) last = GetPreviousVisibleNode(last);
                if (last) MoveFocusTo(last);
                return true;
            }
            default:
                break;
        }
        return false;
    }

    // With "jump to first entry" on, an open heading is never the row left
    // selected, so the arrow keys step over it: from the first child of one
    // heading straight to the last child of the one before, the way a list
    // of pages reads. A closed heading is still stepped onto - it can be
    // opened from there - and so is one that opted out per node.
    bool UltraCanvasTreeView::IsSteppedOverByKeys(const TreeNode* node) const {
        return node && showFirstChildOnExpand && node->data.showFirstChildOnExpand &&
               node->HasChildren() && node->IsExpanded();
    }

    void UltraCanvasTreeView::MoveFocusTo(TreeNode *node) {
        if (!node) return;
        SelectNode(node);
        focusedNode = node;
        ScrollTo(focusedNode);
        if (autoExpandSelectedNode && !focusedNode->children.empty() && !focusedNode->IsExpanded()) {
            ExpandNode(focusedNode);
            if (showFirstChildOnExpand) {
                ExpandFirstChildNode(focusedNode);
            }
        }
    }

    void UltraCanvasTreeView::NavigateUp() {
        if (!focusedNode) return;

        TreeNode *prevNode = GetPreviousVisibleNode(focusedNode);
        while (IsSteppedOverByKeys(prevNode)) prevNode = GetPreviousVisibleNode(prevNode);
        MoveFocusTo(prevNode);
    }

    void UltraCanvasTreeView::NavigateDown() {
        if (!focusedNode) return;

        TreeNode *nextNode = GetNextVisibleNode(focusedNode);
        while (IsSteppedOverByKeys(nextNode)) nextNode = GetNextVisibleNode(nextNode);
        MoveFocusTo(nextNode);
    }

    void UltraCanvasTreeView::NavigatePageUp() {
        if (!focusedNode) return;

        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        auto it = std::find(visibleNodes.begin(), visibleNodes.end(), focusedNode);
        if (it == visibleNodes.end()) return;
        const int rowsPerPage = std::max(1, GetRowsViewHeight() / std::max(1, rowHeight));
        int index = static_cast<int>(it - visibleNodes.begin());
        // Already on the first row: nothing above to go to.
        if (index == 0) return;
        index = std::max(0, index - rowsPerPage);
        // A page that lands on an open heading under "jump to first entry"
        // continues to the row above it, the way Up would; the first row has
        // nothing above, so from there it is the row below instead.
        while (index > 0 && IsSteppedOverByKeys(visibleNodes[index])) --index;
        while (index < static_cast<int>(visibleNodes.size()) && IsSteppedOverByKeys(visibleNodes[index])) ++index;
        if (index < static_cast<int>(visibleNodes.size())) MoveFocusTo(visibleNodes[index]);
    }

    void UltraCanvasTreeView::NavigatePageDown() {
        if (!focusedNode) return;

        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        auto it = std::find(visibleNodes.begin(), visibleNodes.end(), focusedNode);
        if (it == visibleNodes.end()) return;
        const int rowsPerPage = std::max(1, GetRowsViewHeight() / std::max(1, rowHeight));
        const int last = static_cast<int>(visibleNodes.size()) - 1;
        int index = static_cast<int>(it - visibleNodes.begin());
        if (index >= last) return;
        index = std::min(last, index + rowsPerPage);
        while (index < last && IsSteppedOverByKeys(visibleNodes[index])) ++index;
        while (index >= 0 && IsSteppedOverByKeys(visibleNodes[index])) --index;
        if (index >= 0) MoveFocusTo(visibleNodes[index]);
    }

    std::vector<TreeNode *> UltraCanvasTreeView::GetVisibleNodeList() {
        std::vector<TreeNode *> visibleNodes;
        if (!rootNode) return visibleNodes;
        if (rootVisible) {
            BuildVisibleNodeList(rootNode.get(), visibleNodes);
        } else {
            // The hidden root is not a row: Up from the first top-level row
            // stays there instead of selecting a row nobody can see.
            for (auto &child: rootNode->children) {
                BuildVisibleNodeList(child.get(), visibleNodes);
            }
        }
        return visibleNodes;
    }

    TreeNode *UltraCanvasTreeView::GetPreviousVisibleNode(TreeNode *current) {
        if (!current || !rootNode) return nullptr;

        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        for (size_t i = 1; i < visibleNodes.size(); i++) {
            if (visibleNodes[i] == current) {
                return visibleNodes[i - 1];
            }
        }
        return nullptr;
    }

    TreeNode *UltraCanvasTreeView::GetFirstVisibleNode() {
        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        return visibleNodes.empty() ? nullptr : visibleNodes.front();
    }

    TreeNode *UltraCanvasTreeView::GetLastVisibleNode() {
        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        return visibleNodes.empty() ? nullptr : visibleNodes.back();
    }

    void UltraCanvasTreeView::ScrollDownIfLastVisibleParent(TreeNode *node) {
        // Only parent nodes hint at hidden content; leaves are ignored so a
        // childless row at the bottom does not move the view.
        if (!node || !node->HasChildren()) return;

        // Nothing below to reveal: already scrolled to the bottom.
        if (scrollOffsetY >= maxScrollY) return;

        int nodeY = GetNodeDisplayY(node);
        int visibleBottom = scrollOffsetY + GetRowsViewHeight();

        // The node counts as the last visible row when the row directly beneath
        // it would not fully fit inside the current viewport. In that case scroll
        // down exactly one row so the next entry peeks into view.
        if (nodeY + 2 * rowHeight > visibleBottom) {
            ScrollBy(rowHeight);
        }
    }

    TreeNode *UltraCanvasTreeView::GetNextVisibleNode(TreeNode *current) {
        if (!current || !rootNode) return nullptr;

        std::vector<TreeNode *> visibleNodes = GetVisibleNodeList();
        for (size_t i = 0; i + 1 < visibleNodes.size(); i++) {
            if (visibleNodes[i] == current) {
                return visibleNodes[i + 1];
            }
        }
        return nullptr;
    }

    void UltraCanvasTreeView::BuildVisibleNodeList(TreeNode *node, std::vector<TreeNode *> &list) {
        if (!node || !node->IsShown()) return;

        list.push_back(node);

        if (node->IsExpanded()) {
            for (auto &child: node->children) {
                BuildVisibleNodeList(child.get(), list);
            }
        }
    }

    void UltraCanvasTreeView::ExpandFirstChildNode(TreeNode *node) {
        if (!node || !node->HasChildren()) return;
        // Per-node opt-out: nodes that carry their own content (e.g. an overview page)
        // keep the selection on themselves instead of jumping to the first child.
        if (!node->data.showFirstChildOnExpand) return;
        // The first row on show: under a filter the first child may be hidden.
        TreeNode *first = node->FirstShownChild();
        if (!first) return;
        SelectNode(first, false);
        // The row the jump selects is the one the arrow keys continue from.
        focusedNode = first;
    }

    void UltraCanvasTreeView::SetWindow(UltraCanvasWindowBase *win) {
        UltraCanvasUIElement::SetWindow(win);
        if (verticalScrollbar) {
            verticalScrollbar->SetWindow(win);
        }
    }

    void UltraCanvasTreeView::ForgetDestroyedWindow() {
        UltraCanvasUIElement::ForgetDestroyedWindow();
        if (verticalScrollbar) verticalScrollbar->ForgetDestroyedWindow();
    }

    void UltraCanvasTreeView::CreateScrollbar() {
        verticalScrollbar = std::make_shared<UltraCanvasScrollbar>(
                GetIdentifier() + "_vscroll", 0, 0, scrollbarStyle.Gutter(), 100,
                ScrollbarOrientation::Vertical);
        verticalScrollbar->onScrollChange = [this](int pos) {
            scrollAnim.Cancel();   // the scrollbar owns the position here
            scrollOffsetY = pos;
            RequestRedraw();
        };
        verticalScrollbar->SetStyle(scrollbarStyle);
        verticalScrollbar->SetView(this);
        verticalScrollbar->SetVisible(false);
    }

    void UltraCanvasTreeView::SetVerticalScrollbarStyle(const ScrollbarStyle& style) {
        scrollbarStyle = style;
        if (verticalScrollbar) {
            verticalScrollbar->SetStyle(scrollbarStyle);
        }
        // The bar's width feeds row width (rows shrink by sbWidth) and the
        // scrollbar's own bounds, both resolved in UpdateScrollbars().
        UpdateScrollbars();
        RequestRedraw();
    }

// ===== THE THEME =====
    Color UltraCanvasTreeView::SelectedRowTextColor() const {
        if (selectionTextColor.a > 0) return selectionTextColor;
        // White wherever it reads (3:1): on the default blue black would
        // score a hair higher by the numbers (4.7 against 4.5), yet black on
        // a saturated blue is the pairing that reads worst. Black only on a
        // light selection.
        return UltraCanvasTheme::Contrast(Colors::White, UltraCanvasTheme::Accented(selectionColor)) >= 3.0
               ? Colors::White : Colors::Black;
    }

    void UltraCanvasTreeView::ApplyTheme(const UltraCanvasTheme& theme) {
        const ThemeRoles& r = theme.roles;
        SetBackgroundColor(r.well);
        SetBordersColor(r.lineStrong);
        if (!fontSizeByHand) fontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Body));
        // The full accent under a light theme; under a dark one its light
        // blue swallowed a blue icon on the selected row, so the soft accent
        // with ink on it there.
        selectionColor = theme.Role("tree.selection", theme.dark ? r.accentSoft : r.accent);
        selectionTextColor = theme.Role("tree.on-selection", theme.dark ? r.ink : r.onAccent);
        hoverColor = r.hover;
        lineColor = r.lineStrong;
        textColor = r.ink;
        dimmedTextColor = r.inkMuted;
        expandButtonColor = r.raised;
        expandButtonBorderColor = r.lineStrong;
        expandButtonSymbolColor = r.ink;
        expanderArrowColor = r.inkMuted;
        checkboxBackgroundColor = r.well;
        checkboxBorderColor = r.lineStrong;
        checkboxCheckColor = theme.Role("checkbox.mark", r.accent);
        dropTargetColor = r.accent.WithAlpha(0x66);
        loadingBarColor = r.accent;
        TreeScrollToTopStyle buttons = scrollToTopStyle;
        buttons.background = r.inkMuted.WithAlpha(0xC0);
        buttons.hoverBackground = r.ink.WithAlpha(0xF0);
        buttons.borderColor = r.panel.WithAlpha(0x60);
        buttons.arrowColor = r.panel;
        scrollToTopStyle = buttons;
        SetVerticalScrollbarStyle(ScrollbarStyle::FromTheme(theme, scrollbarStyle));
        RequestRedraw();
    }
}

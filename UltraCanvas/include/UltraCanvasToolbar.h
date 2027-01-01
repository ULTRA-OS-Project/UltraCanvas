// include/UltraCanvasToolbar.h
// Comprehensive cross-platform toolbar component with advanced features
//
// A toolbar is as thick as the items in it: the height passed to a horizontal
// toolbar (the width of a vertical one) is treated as a minimum, and the
// toolbar grows past it when its buttons need the room. Hosts therefore
// cannot clip their own icons by guessing a number that was right before the
// button metrics changed.
//
// Items can carry a badge - a count, a short text or a status dot in a corner
// of the item - through SetItemBadge / SetItemBadgeCount / SetItemBadgeDot,
// which anchor an UltraCanvasBadge to the item. With EnableItemReordering
// the user drags items into a new order and onItemReordered says which moved
// where; with ToolbarOverflowMode::Scroll a toolbar whose items outgrow it
// scrolls them with the mouse wheel instead of clipping them, and a chevron
// at the edge the items continue past says so and scrolls a page when
// clicked (SetScrollHints).
//
// AddToolGroup puts several tools in one slot - an UltraCanvasToolGroupButton
// showing one of them, whose bar of all of them folds out while the pointer
// rests on it - as a paint program's palette groups its selection tools.
//
// A separator divides the bar into groups, and ToolbarAppearance::groupSpacing
// is the gap between two of them, the separator's line in its middle. With
// ToolbarOverflowMode::Menu the items that do not fit are taken off the end
// of the bar and a chevron button there lists them in a popup menu: a button
// as an entry, a toggle as a check, a tool group or a dropdown as a submenu.
// A toolbar can be built from data: MaterializeToolbar (UltraCanvasToolbarLayout.h)
// fills it from a ToolbarLayout - groups of command ids - and a command
// registry, and RefreshCommandStates re-reads each command's enabled, checked
// and label state into its button.
// Version: 1.19.0 - 2027-01-01 - the items grow under the pointer (enableMagnification, which did nothing);
//                  Magnify, IsMagnified, GetItemRestBounds
// Version: 1.18.1 - 2026-12-27 - removing an item that is in the overflow menu takes it off the menu's list
// Version: 1.18.0 - 2026-12-15 - SetItemBadgeGrowInward: every item badge of the bar grows
//                  towards its item's middle when it is wider than tall ("99+", "100"), so a
//                  count on a bar at the screen's edge is not cut off
// Version: 1.17.0 - 2026-12-13 - an item reorder ends when its press ended elsewhere (a move
//                  with no button held, a new press): an item no longer sticks to the pointer
// Version: 1.16.0 - 2026-12-05 - a theme change re-styles the buttons' faces, pressed fills and
//                  borders too: the toolbar's own SetStyle on them stops their following, and
//                  after a switch from dark to light they kept a dark face under dark text
// Version: 1.10.1 - re-applying the appearance keeps a button's useIconAsMask (an icon in its own colours stays
//                  so) and an icon size the host set itself
// Version: 1.16.0 - GetOverflowMode
// Version: 1.15.1 - a dragged item is placed by where the items are drawn, not by where they
//                  are in the list: a move changes the list at once and the rectangles only at
//                  the next layout, so two drag steps inside one frame put the item back where
//                  it started and the drop reordered nothing (ItemAtLocal / ItemSlotAtLocal)
// Version: 1.15.0 - the SetAppearance rule and the constructor tail of a bar that follows by default
// Version: 1.14.0 - RefreshCommandStates: a folded group of check commands shows the
//                   checked one, pressed
// Version: 1.13.0 - SetOnContextMenu: a right click on the bar or an item, with the item's id
// Version: 1.12.0 - AddWidget; SetCommandRegistry / RefreshCommandStates for a bar built
//                   from commands (MaterializeToolbar)
// Version: 1.11.0 - groupSpacing is the gap across a separator (it was never read);
//                   ToolbarOverflowMode::Menu works (it did nothing): the items past the
//                   end go into a menu behind a chevron button
// Version: 1.10.0 - ToolbarAppearance::FromTheme, ApplyTheme
// Version: 1.9.0 - ToolbarAppearance::IconPixelSize(); buttons use it
// Version: 1.8.0 - AddToolGroup: several tools sharing one slot, with a fold-out bar
// Version: 1.7.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_TOOLBAR_H
#define ULTRACANVAS_TOOLBAR_H

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasToolGroupButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasSpacer.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasItemMagnification.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <optional>
#include <set>
#include <unordered_map>

namespace UltraCanvas {

// ===== FORWARD DECLARATIONS =====
    class UltraCanvasToolbar;
    class UltraCanvasCommandRegistry;

// ===== TOOLBAR ENUMERATIONS =====

    enum class ToolbarOrientation {
        Horizontal = 0,
        Vertical = 1
    };

    enum class ToolbarPosition {
        Top = 0,
        Bottom = 1,
        Left = 2,
        Right = 3,
        Floating = 4
    };

    enum class ToolbarStyle {
        Standard = 0,      // Classic toolbar with buttons
        Flat = 1,          // Flat design without borders
        Raised = 2,        // Raised with shadows
        Docked = 3,        // Docked style (like macOS dock)
        Ribbon = 4,        // Ribbon-style with multiple rows
        StatusBar = 5,     // Status bar at bottom
        Sidebar = 6        // Vertical sidebar
    };

    enum class ToolbarOverflowMode {
        OverflowNone = 0,           // No overflow handling
        Wrap = 1,           // Wrap items to new line
        Menu = 2,           // Items past the end go into a menu behind a chevron button
        Scroll = 3,         // Allow scrolling
        Hide = 4            // Hide overflow items
    };

    enum class ToolbarIconSize {
        Small = 0,          // 16x16
        Medium = 1,         // 24x24
        Large = 2,          // 32x32
        ExtraLarge = 3,     // 48x48
        Huge = 4,           // 64x64
        Custom = 5          // User-defined size
    };

    enum class ToolbarVisibility {
        AlwaysVisible = 0,
        AutoHide = 1,
        OnHover = 2,
        OnDemand = 3
    };

    enum class ToolbarDragMode {
        DragNone = 0,
        Movable = 1,
        ReorderItems = 2,
        Both = 3
    };

// ===== TOOLBAR APPEARANCE CONFIGURATION =====

    struct ToolbarAppearance {
        // Colors
        ToolbarStyle style = ToolbarStyle::Standard;
        
        Color foregroundColor = Colors::Black;
        Color backgroundColor = Color(245, 245, 245, 255);
        Color separatorColor = Color(200, 200, 200, 255);
        Color hoverBackgroundColor = Color(225, 235, 255, 255);
        Color activeBackgroundColor = Color(204, 228, 247, 255);
        Color disabledBackgroundColor = Color(220, 220, 220, 255);
        // Foreground (icon/text) color for disabled/inactive items. Used to grey
        // out icons rather than reusing the background color for the foreground.
        Color disabledForegroundColor = Color(150, 150, 150, 255);

        // The theme's roles: the panel behind the bar, ink, hairline
        // separators, the hover and pressed fills, faint ink when disabled
        // over a base's own shape (sizes, fonts, flags), or a default one
        static ToolbarAppearance FromTheme(const UltraCanvasTheme& theme, const ToolbarAppearance& base);
        static ToolbarAppearance FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ToolbarAppearance()); }
        static ToolbarAppearance FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

//        Color hoverForegroundColor = Colors::Black;
//        Color activeForegroundColor = Colors::Black;

        // Spacing. itemSpacing is the gap between two items; groupSpacing the
        // gap between two groups - from the last item before a separator to
        // the first after it, the separator's line in the middle. It is never
        // less than the two item gaps on either side of the separator, so the
        // default (8 = 2 x 4) is the separator as it always looked; a ribbon
        // (16) sets its groups further apart.
        float itemSpacing = 4.0f;
        float groupSpacing = 8.0f;

        // Shadow (for Docked style)
        bool hasShadow = false;
        Color shadowColor = Color(0, 0, 0, 60);
        Point2Df shadowOffset = Point2Df(0, 2);
        float shadowBlur = 4.0f;

        // Animation
        bool enableAnimations = true;
        float animationDuration = 0.2f; // seconds

        // Icon appearance
        ToolbarIconSize iconSize = ToolbarIconSize::Medium;
        int customIconWidth = 24;
        int customIconHeight = 24;

        // The pixel size the buttons' icons are drawn at: Small 16, Medium 24,
        // Large 32, ExtraLarge 48, Huge 64, Custom customIconWidth x
        // customIconHeight. A line icon is drawn on the pixel grid of one size
        // and is sharp only at it, so this is the size the icon set was drawn for.
        Size2Di IconPixelSize() const {
            switch (iconSize) {
                case ToolbarIconSize::Small:      return Size2Di(16, 16);
                case ToolbarIconSize::Large:      return Size2Di(32, 32);
                case ToolbarIconSize::ExtraLarge: return Size2Di(48, 48);
                case ToolbarIconSize::Huge:       return Size2Di(64, 64);
                case ToolbarIconSize::Custom:     return Size2Di(customIconWidth, customIconHeight);
                case ToolbarIconSize::Medium:
                default:                          return Size2Di(24, 24);
            }
        }
        bool showIconLabels = true;
        bool centerIcons = false;

        // The items grow under the pointer as those of a dock do: the one
        // it is on magnificationScale times its size, the ones beside it
        // less, up to magnificationRadius px away. They grow away from the
        // edge the bar lies on (SetToolbarPosition), past the bar's own box,
        // which keeps its size - so leave room there, and nothing over it.
        // The movement is the one enableAnimations and animationDuration
        // describe. Not while a scrolling bar has items out of view.
        bool enableMagnification = false;
        float magnificationScale = 1.5f;
        float magnificationRadius = 100.0f;

        static ToolbarAppearance Default() {
            return ToolbarAppearance();
        }

        static ToolbarAppearance Flat() {
            ToolbarAppearance app;
            app.style = ToolbarStyle::Flat;
            app.hasShadow = false;
            app.backgroundColor = Color(240, 240, 240, 255);
            app.hoverBackgroundColor = Color(220, 220, 255);
            return app;
        }

        static ToolbarAppearance MacOSDock() {
            ToolbarAppearance app;
            app.style = ToolbarStyle::Docked;
            app.backgroundColor = Color(255, 255, 255, 200);
            app.hasShadow = true;
            app.shadowColor = Color(0, 0, 0, 100);
            app.shadowOffset = Point2Di(0, 4);
            app.shadowBlur = 8.0f;
            app.enableMagnification = true;
            app.magnificationScale = 1.8f;
            app.showIconLabels = false;
            app.centerIcons = true;
            app.iconSize = ToolbarIconSize::Large;
            return app;
        }

        static ToolbarAppearance Ribbon() {
            ToolbarAppearance app;
            app.style = ToolbarStyle::Ribbon;
            app.backgroundColor = Color(248, 248, 248, 255);
            app.groupSpacing = 16.0f;
            return app;
        }

        static ToolbarAppearance StatusBar() {
            ToolbarAppearance app;
            app.style = ToolbarStyle::StatusBar;
            return app;
        }

        static ToolbarAppearance Sidebar() {
            ToolbarAppearance app;
            app.style = ToolbarStyle::Sidebar;
            return app;
        }
    };

// ===== MAIN TOOLBAR CLASS =====

    class UltraCanvasToolbar : public UltraCanvasContainer {
    private:
        // Configuration
        ToolbarOrientation toolbarOrientation = ToolbarOrientation::Horizontal;
        ToolbarPosition toolbarPosition = ToolbarPosition::Top;
        ToolbarAppearance toolbarAppearance;
        ToolbarOverflowMode overflowMode = ToolbarOverflowMode::OverflowNone;
        ToolbarVisibility toolbarVisibility = ToolbarVisibility::AlwaysVisible;
        ToolbarDragMode toolbarDragMode = ToolbarDragMode::DragNone;

        // Layout is configured directly on the inherited CSSLayout::Element::layout
        // (display = Flex, direction set per orientation). No separate pointer.

        // Widgets are stored as real children (CSSLayout::Element::Children()).
        // This map provides id-based lookup for GetWidget(id); only identified
        // widgets are mapped (anonymous spacers/separators are not).
        std::unordered_map<std::string, std::shared_ptr<UltraCanvasUIElement>> widgetMap;

        // Overflow management
        std::shared_ptr<UltraCanvasMenu> overflowMenu;
        std::shared_ptr<UltraCanvasButton> overflowButton;

        // Auto-hide state
        bool isAutoHidden = false;
        bool isHovered = false;
        float autoHideDelay = 0.5f; // seconds

        // Drag state (ToolbarDragMode::Movable: the whole toolbar moves)
        bool isDragging = false;
        Point2Di dragStartPos;
        Point2Di originalPos;

        // Item badges, keyed by the item's id. A badge is a child of this
        // container too - an absolutely positioned overlay anchored to its
        // item - so the item helpers (GetItemCount, GetWidgetAt, MoveItem)
        // skip whatever is in this set.
        std::unordered_map<std::string, std::shared_ptr<UltraCanvasBadge>> badgeMap;
        std::set<const UltraCanvasUIElement*> badgeSet;

        // Item reordering (ToolbarDragMode::ReorderItems). A press on an item
        // is a candidate; once the pointer travels ReorderDragThreshold px
        // with the button down, the item follows the pointer past its
        // neighbours until release.
        static constexpr int ReorderDragThreshold = 6;
        int      reorderCandidate = -1;   // item index pressed, -1 = none
        int      reorderIndex     = -1;   // where that item currently sits
        bool     reorderActive    = false;
        Point2Di reorderStart;
        // The press is over without a release here - it went to the window
        // that came up over the pointer: a drag under way ends where it is,
        // a candidate is forgotten.
        void EndStaleReorder();

        // Scroll hints (ToolbarOverflowMode::Scroll): a chevron drawn over
        // the edge the items continue past, and a page scroll on a click
        // there. Shown only while there is something to scroll to, so a
        // toolbar whose items fit looks as it always did.
        static constexpr float ScrollHintSize = 12.0f;
        bool scrollHints = true;

        // The window-level pointer watch serves both the reorder drag and the
        // hint click: an item's button consumes a press before this container
        // would see it, so both have to look before the target does.
        bool pointerFilterInstalled = false;

        // The registry the items came from (SetCommandRegistry).
        const UltraCanvasCommandRegistry* commandRegistry = nullptr;

        // Magnification (ToolbarAppearance::enableMagnification, Magnify):
        // what it is now, and where every child was laid out at rest.
        ItemMagnification magnification;
        bool magnificationFollowed = false;   // the host moves the bar's own ends too
        bool magnified = false;               // the children are not at rest
        std::unordered_map<const UltraCanvasUIElement*, Rect2Df> restBounds;
        // The bar's own easing in and out: a timer while it runs.
        bool pointerNear = false;
        TimerId magnificationTimer = 0;
        std::chrono::steady_clock::time_point magnificationStep;

    public:
        // ===== ACCESSIBILITY =====
        // A toolbar; its buttons are reached as its children.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Toolbar; }

        UltraCanvasToolbar(const std::string& identifier, float x, float y,
                           float width, float height);

        UltraCanvasToolbar(const std::string& identifier, float width, float height)
            : UltraCanvasToolbar(identifier, -1, -1, width, height) {}

        explicit UltraCanvasToolbar(const std::string& identifier)
            : UltraCanvasToolbar(identifier, -1, -1, -1, -1) {}

        virtual ~UltraCanvasToolbar();

        // ===== CONFIGURATION =====
        void SetOrientation(ToolbarOrientation orient);
        void SetToolbarPosition(ToolbarPosition pos);
        void SetAppearance(const ToolbarAppearance& app);
        void SetOverflowMode(ToolbarOverflowMode mode);
        // In Scroll mode, draw a chevron at the edge the items continue past
        // and scroll a page that way when it is clicked (on by default). The
        // wheel scrolls either way; the hint is for seeing that there is
        // more, and for pointers without a wheel.
        void SetScrollHints(bool show);
        bool ScrollHintsEnabled() const { return scrollHints; }
        void SetVisibility(ToolbarVisibility vis);
        void SetDragMode(ToolbarDragMode mode);
        // The toolbar's thickness - height when horizontal, width when
        // vertical - as a floor, replacing any floor set before. This is what
        // a later size request means: SetOrientation() alone keeps whatever
        // the constructor's width or height was as the floor.
        void SetThickness(float px);

        ToolbarOrientation GetOrientation() const { return toolbarOrientation; }
        ToolbarOverflowMode GetOverflowMode() const { return overflowMode; }
        ToolbarPosition GetPosition() const { return toolbarPosition; }
        const ToolbarAppearance& GetAppearance() const { return toolbarAppearance; }

        // ===== ITEM MANAGEMENT =====
        // The toolbar is a facade over its flex children: each Add* creates a
        // real widget and adds it as a child. Removal works by id or index.
        void RemoveItem(const std::string& identifier);
        void RemoveItemAt(int index);
        void ClearItems();

        // Widget access. GetWidget(id) returns the widget registered under id;
        // GetWidgetAt(index) returns the child at the given position.
        std::shared_ptr<UltraCanvasUIElement> GetWidget(const std::string& identifier);
        std::shared_ptr<UltraCanvasUIElement> GetWidgetAt(int index);
        // Items only: a badge anchored to an item is a child of this
        // container but never an item.
        int GetItemCount() const;
        // The items in their current order, one shared_ptr each.
        std::vector<std::shared_ptr<UltraCanvasUIElement>> GetItems() const;
        // The position of the item registered under `identifier`, -1 if none.
        int GetItemIndex(const std::string& identifier) const;
        // Move the item at `fromIndex` so that it sits at `toIndex` (indices
        // among the items, as GetItems() lists them). Fires onItemReordered.
        bool MoveItem(int fromIndex, int toIndex);
        // The ids of the items in order; an unnamed spacer or separator is "".
        std::vector<std::string> GetItemOrder() const;

        // ===== ITEM BADGES =====
        // A badge in the top-right corner of the item registered under `id`:
        // a short text ("14"), a count (caps at 99+, 0 hides it) or a plain
        // status dot in `color` (a red dot = the webcam is on, a yellow one =
        // traffic). Each call replaces what the item showed before; the
        // returned badge can be styled further. Without `color` the badge
        // keeps UltraCanvasBadge's default variant. The badge is not
        // interactive: a click or a hover on it reaches the item below
        // (SetInteractive(true) on it, with an onClick, to make it a target).
        std::shared_ptr<UltraCanvasBadge> SetItemBadge(const std::string& id, const std::string& text,
                                                      std::optional<Color> color = std::nullopt);
        std::shared_ptr<UltraCanvasBadge> SetItemBadgeCount(const std::string& id, int count,
                                                           std::optional<Color> color = std::nullopt);
        std::shared_ptr<UltraCanvasBadge> SetItemBadgeDot(const std::string& id, const Color& color);
        std::shared_ptr<UltraCanvasBadge> GetItemBadge(const std::string& id);
        void ClearItemBadge(const std::string& id);
        // Where the badge straddles the item; changes apply to badges set
        // afterwards. Defaults keep an 18 px pill inside a 44 px item.
        void SetItemBadgeCorner(BadgeCorner corner, float offsetX = -7.0f, float offsetY = 7.0f);
        // A badge wider than it is tall ("99+", "100", "DEU") is centred on
        // its corner by default, so half of what it gained in width hangs
        // over the item's edge - and is cut off where the bar ends there, as
        // on a bar along the screen's edge. With grow-inward on, every badge
        // of this bar - the ones it has and the ones set later - keeps a
        // round badge's place at the corner and widens towards the item's
        // middle instead (UltraCanvasBadge::SetGrowInward). Off by default.
        void SetItemBadgeGrowInward(bool on);
        bool GetItemBadgeGrowInward() const { return badgeGrowInward; }

        // ===== MAGNIFICATION =====
        // ToolbarAppearance::enableMagnification makes the bar follow the
        // pointer by itself. A host that puts several bars together - a
        // dock's groups - drives them instead, all with one pointer: `by`
        // along this bar, 0 at its leading edge at rest. `hostMovesBar`:
        // the host puts the bar's own ends through the same magnification,
        // as the ground the bars share grows with them; else the bar stays
        // where it is and its items spread past its ends. An inactive one
        // puts the items back. No layout runs; one that does puts the items
        // where they belong afterwards.
        void Magnify(const ItemMagnification& by, bool hostMovesBar = false);
        bool IsMagnified() const { return magnified; }
        // Where the layout put an item, whatever it has grown to since.
        Rect2Df GetItemRestBounds(const UltraCanvasUIElement& item) const;

        // Convenience builders — each creates a real widget, adds it as a child,
        // and returns the typed shared_ptr for inline configuration.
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
        // Several tools sharing one slot: a toggle button showing one of
        // them, a bar of all of them folding out beside it while the pointer
        // rests on it (to the right in a vertical toolbar, below in a
        // horizontal one). `onSelect` gets the id of the tool picked, by a
        // click on the slot or in the bar. A group of one item is a plain
        // toggle button. See UltraCanvasToolGroupButton.h.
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
        // Any other widget as an item, registered under `id` like the ones
        // above (GetWidget, the order, badges): a slider, a progress gauge.
        std::shared_ptr<UltraCanvasUIElement> AddWidget(
                const std::string& id, std::shared_ptr<UltraCanvasUIElement> widget);

        // ===== COMMANDS =====
        // The registry the bar's items came from (MaterializeToolbar sets it;
        // it must outlive the bar). An item whose id is a command id there -
        // a button, a toggle, a widget, a tool group's tools - follows that
        // command's state on RefreshCommandStates.
        void SetCommandRegistry(const UltraCanvasCommandRegistry* registry) { commandRegistry = registry; }
        const UltraCanvasCommandRegistry* GetCommandRegistry() const { return commandRegistry; }
        // Re-reads every command's isEnabled, isChecked and dynamicLabel into
        // its item: a disabled command greys its button, a checked one presses
        // its toggle, and the tooltip follows the label ("Undo Move (Ctrl+Z)").
        // A tool group is enabled while any of its tools is, and a group of
        // check commands (a palette's tools) shows the checked one, pressed. The program calls
        // this where its state changes - after an edit, a selection - instead
        // of keeping pointers to the buttons, which the user may have removed.
        void RefreshCommandStates();

        // ===== LAYOUT =====
        // Lays the items out again for the overflow mode. The Menu mode works
        // out what fits whenever the bar is laid out (Arrange), so this only
        // asks for a layout.
        void HandleOverflow();
        // ToolbarOverflowMode::Menu: the bar is laid out, then the items that
        // do not fit before the chevron button are taken off its end.
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // ===== OVERFLOW MENU (ToolbarOverflowMode::Menu) =====
        // The items taken off the end of the bar, in order: they are hidden
        // from the bar and listed in the chevron button's menu instead. Their
        // ids ("" for an unnamed separator) - empty while everything fits.
        std::vector<std::string> GetOverflowItemIds() const;
        bool IsItemInOverflowMenu(const std::string& identifier) const;
        // The chevron button at the end of the bar, shown while something is
        // in the menu; null until the Menu mode first lays the bar out.
        std::shared_ptr<UltraCanvasButton> GetOverflowButton() const { return overflowButton; }
        // The entries the menu shows for the items in it: a button is an
        // entry with its icon and tooltip (the "(Ctrl+N)" ending as the
        // shortcut), a toggle button a check, a tool group a submenu of its
        // tools, a dropdown a submenu of its choices, a separator a
        // separator. A widget a menu cannot stand in for (a slider, a text
        // field) is left out.
        std::vector<MenuItemData> GetOverflowMenuItems();
        // Opens the menu below the chevron button (beside it, in a vertical
        // bar), as a click on the button does. Does nothing while the menu is
        // empty or the bar is in no window.
        void OpenOverflowMenu();

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        // The theme's colours over each button's own style (its variant's
        // face, pressed fill and border), then the appearance from the theme
        // over the bar and its items. The appearance styles a button with
        // SetStyle, which stops the button following the theme itself.
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        // The reorder drag watches the window's pointer events (an item's
        // button consumes the press before this container would see it), so
        // the watch is installed when the toolbar reaches a window.
        void SetWindow(UltraCanvasWindowBase* win) override;

        // ===== AUTO-HIDE =====
        void SetAutoHideDelay(float delay) { autoHideDelay = delay; }
        void ShowToolbar();
        void HideToolbar();
        bool IsAutoHidden() const { return isAutoHidden; }

        // ===== DRAG & DROP =====
        // Let the user drag an item along the toolbar into a new place.
        // onItemReordered(from, to) fires on release when the order changed.
        void EnableItemReordering(bool enable);
        bool IsItemReorderingEnabled() const {
            return toolbarDragMode == ToolbarDragMode::ReorderItems ||
                   toolbarDragMode == ToolbarDragMode::Both;
        }
        bool IsReorderingItem() const { return reorderActive; }
        // Moving the bar itself (ToolbarDragMode::Movable / Both). Positions
        // are in window coordinates: the bar moves under the pointer, so one
        // local to it would shift with every step.
        void BeginDrag(const Point2Di& startPosInWindow);
        void UpdateDrag(const Point2Di& currentPosInWindow);
        void EndDrag();

        // ===== CALLBACKS =====
        std::function<void()> onToolbarShow;
        std::function<void()> onToolbarHide;
        std::function<void(const std::string&)> onItemAdded;
        std::function<void(const std::string&)> onItemRemoved;
        std::function<void(int, int)> onItemReordered;
        std::function<void(ToolbarPosition)> onPositionChanged;

        // A right click on the bar - on an item or between them - with the
        // pointer in window coordinates and the id of the item under it ("" for
        // none, or an unnamed one): where a context menu opens. The press does
        // not reach the item, and the handler runs on the release, so the menu
        // it opens does not take that release as a pick.
        // InstallToolbarContextMenu (UltraCanvasToolbarLayout.h) gives a bar
        // built from a ToolbarLayout the standard one. A setter, as the toolbar
        // watches the window's pointer for it only while one is set.
        using ContextMenuHandler = std::function<void(const Point2Di& posInWindow, const std::string& itemId)>;
        void SetOnContextMenu(ContextMenuHandler handler);
        bool HasContextMenu() const { return static_cast<bool>(contextMenuHandler); }

    private:
        ContextMenuHandler contextMenuHandler;
        bool contextPressPending = false;   // a right press taken, its release to come
        bool HandleContextMenuEvent(const UCEvent& event);
        // Internal helpers
        void CreateLayout();
        // Whether a press landed on one of the bar's items rather than on the
        // bar's own surface (a movable bar is dragged by the latter only).
        bool PressOnItem(const UCEvent& event);
        // The height a horizontal toolbar was constructed with (the width of a
        // vertical one) becomes a FLOOR rather than a fixed size, so a host
        // that guesses low gets a toolbar that still fits its buttons instead
        // of clipping them. See the .cpp for why a toolbar knows this better
        // than its host does.
        void AdoptThicknessAsMinimum();
        // Add `w` as a child and, if `id` is non-empty, register it for lookup.
        std::shared_ptr<UltraCanvasUIElement> RegisterWidget(
                const std::string& id, std::shared_ptr<UltraCanvasUIElement> w);
        // Apply the toolbar appearance (style/colors/icon size) to one button.
        // `added`: the button is new to the toolbar, and its icon is drawn as
        // a mask (the toolbar's monochrome glyphs, tinted); a re-application
        // (SetAppearance, a theme, the orientation) keeps the choice the
        // host made since - an application's own icon in its own colours
        // used to turn into a black silhouette at the first re-styling.
        // The icon size likewise: a new button gets the appearance's; a
        // re-application moves only a button still at `previousIconSize`
        // (the toolbar's size before it) to the new one, and leaves one the
        // host sized itself as it is.
        void ApplyButtonAppearance(const std::shared_ptr<UltraCanvasButton>& button, bool added = false,
                                   Size2Di previousIconSize = Size2Di(0, 0));
        // Re-apply the toolbar appearance across all current children;
        // `previousIconSize` as above.
        void ApplyAppearanceToChildren(Size2Di previousIconSize);
        void CreateOverflowMenu();
        void UpdateOverflowButton();
        // The window-level pointer watch (reorder drag, hint click) and the
        // geometry the two need.
        bool NeedsPointerFilter() const;
        void UpdatePointerFilter();
        std::string PointerFilterId() const;
        bool HandlePointerEvent(const UCEvent& event);
        bool HandleReorderEvent(const UCEvent& event);
        // The two questions a point over the bar can be asked, kept apart
        // because a reorder answers them differently until the layout that
        // follows it has run: MoveItem puts the item at its new index in the
        // list at once, while every item keeps the rectangle it was last
        // drawn in. A hit test that walked the list and read the rectangles
        // answered with the index of whichever item used to be there.
        //
        // ItemAtLocal: the item drawn under the point - what was clicked,
        // right-clicked or pressed - whatever index it currently has.
        std::shared_ptr<UltraCanvasUIElement> ItemAtLocal(const Point2Df& local) const;
        // ItemSlotAtLocal: the place under the point, counting the items in
        // the order they are drawn (0 = the first). What a drag wants: the
        // place the item is being dropped into, which is where it will be in
        // the list once the layout has caught up.
        int  ItemSlotAtLocal(const Point2Df& local) const;
        // Where an item sits in the list of items now, or -1.
        int  IndexOfItem(const UltraCanvasUIElement* item) const;
        bool ScrollHintsActive() const;
        // -1: the hint at the start edge, +1: at the end edge, 0: neither.
        int  ScrollHintAtLocal(const Point2Df& local) const;
        bool HandleScrollHintEvent(const UCEvent& event);
        void RenderScrollHints(IRenderContext* ctx);
        bool IsItem(const CSSLayout::Element* child) const;
        void ApplyOverflowToChild(const std::shared_ptr<UltraCanvasUIElement>& child);
        // groupSpacing: the margins either side of a separator along the bar.
        void ApplySeparatorSpacing(const std::shared_ptr<UltraCanvasSeparator>& separator);
        // The Menu mode's layout, and the items it took off the bar (shown
        // again before each layout, and when the mode changes). Their badges
        // are hidden with them.
        void ArrangeWithOverflowMenu(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx);
        void RestoreOverflowItems();
        // Takes an item or badge that leaves the bar out of the two lists below.
        void ForgetOverflowItem(UltraCanvasUIElement* element);
        void KeepOverflowButtonLast();
        std::vector<UltraCanvasUIElement*> overflowItems;
        std::vector<UltraCanvasBadge*> overflowBadges;
        // Badge placement.
        BadgeCorner badgeCorner = BadgeCorner::TopRight;
        float badgeOffsetX = -7.0f;
        float badgeOffsetY = 7.0f;
        bool badgeGrowInward = false;
        std::shared_ptr<UltraCanvasBadge> EnsureItemBadge(const std::string& id);
        // The pointer over or beside the bar, and away from it.
        bool HandleMagnificationEvent(const UCEvent& event);
        bool CanMagnify() const;
        void SetPointerNear(bool isNear);
        void StepMagnification();
        void StopMagnificationTimer();
        void KeepRestBounds();
        void ApplyMagnification();
        void RenderShadow(IRenderContext* ctx);
    };

// ===== TOOLBAR BUILDER =====

    class UltraCanvasToolbarBuilder {
    private:
        std::shared_ptr<UltraCanvasToolbar> toolbar;
        // Width and height from SetDimensions(), if it was called. The toolbar's
        // thickness is taken from these again whenever the orientation or the
        // dimensions change, so the order of the two calls does not matter.
        bool dimensionsSet = false;
        int requestedWidth = 0;
        int requestedHeight = 0;
        void ApplyThickness();

    public:
        UltraCanvasToolbarBuilder(const std::string& identifier);

        UltraCanvasToolbarBuilder& SetOrientation(ToolbarOrientation orient);
        UltraCanvasToolbarBuilder& SetToolbarPosition(ToolbarPosition pos);
        UltraCanvasToolbarBuilder& SetAppearance(const ToolbarAppearance& app);
        UltraCanvasToolbarBuilder& SetOverflowMode(ToolbarOverflowMode mode);
        UltraCanvasToolbarBuilder& SetDimensions(int x, int y, int width, int height);

        UltraCanvasToolbarBuilder& AddButton(const std::string& id, const std::string& text,
                                             const std::string& icon = "",
                                             std::function<void()> onClick = nullptr);
        UltraCanvasToolbarBuilder& AddToggleButton(const std::string& id, const std::string& text,
                                                   const std::string& icon = "",
                                                   std::function<void(bool)> onToggle = nullptr);
        UltraCanvasToolbarBuilder& AddDropdownButton(const std::string& id, const std::string& text,
                                                     const std::vector<std::string>& items,
                                                     std::function<void(const std::string&)> onSelect = nullptr);
        UltraCanvasToolbarBuilder& AddToolGroup(const std::string& id, const std::vector<ToolGroupItem>& items,
                                                std::function<void(const std::string&)> onSelect = nullptr);
        UltraCanvasToolbarBuilder& AddSeparator(const std::string& id = "");
        UltraCanvasToolbarBuilder& AddSpacer(int size = 8);
        UltraCanvasToolbarBuilder& AddStretch(float stretch = 1.0f);
        UltraCanvasToolbarBuilder& AddLabel(const std::string& id, const std::string& text);

        std::shared_ptr<UltraCanvasToolbar> Build();
    };

// ===== PRESET TOOLBAR FACTORIES =====

    namespace ToolbarPresets {
        // Standard horizontal toolbar
        std::shared_ptr<UltraCanvasToolbar> CreateStandardToolbar(
                const std::string& identifier = "Toolbar"
        );

        // macOS-style dock
        std::shared_ptr<UltraCanvasToolbar> CreateDockStyleToolbar(
                const std::string& identifier = "Dock"
        );

        // Ribbon-style toolbar with multiple rows
        std::shared_ptr<UltraCanvasToolbar> CreateRibbonToolbar(
                const std::string& identifier = "Ribbon"
        );

        // Vertical sidebar
        std::shared_ptr<UltraCanvasToolbar> CreateSidebarToolbar(
                const std::string& identifier = "Sidebar"
        );

        // Status bar
        std::shared_ptr<UltraCanvasToolbar> CreateStatusBar(
                const std::string& identifier = "StatusBar"
        );
    }

} // namespace UltraCanvas

#endif // ULTRACANVAS_TOOLBAR_H

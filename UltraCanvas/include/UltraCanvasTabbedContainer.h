// include/UltraCanvasTabbedContainer.h
// Enhanced tabbed container component with overflow dropdown, search, drag-out, drag-in
// Version: 2.17.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 2.16.0 - SetActiveTabIndicatorEdge: the Modern style's line at the page (as before) or at the
//                   strip's outer edge; SetActiveTabMarkerColor: the open tab's own modified dot;
//                   SetActiveTabIconPlateColor: a plate behind the open tab's icon
// Version: 2.15.0 - SetAccessibleValueText: assistive technology and scripts show a tab by its title
// Version: 2.14.0 - SetOverflowListOrder: the overflow list and its search popup in tab order,
//                   most recently used first, or alphabetical (OverflowListOrder)
// Version: 2.13.0 - SetKeyboardFocusOnRequest / FocusTabStrip: the strip takes the keyboard when asked
//                   (an application's F6), never from a click, and draws a focus ring round the open tab
//                   while it has it (focusRingColor, the theme's focus role)
// Version: 2.12.0 - SetIconAfterTitle: the icon at the tab's right end, after its title
// Version: 2.11.0 - ApplyTheme sets the titles' size (the caption size); the constructor tail
// Version: 2.10.0 - ApplyTheme
// Version: 2.9.0 - the Modern style's indicator line has a colour and a thickness of its own
// Version: 2.8.0 - drag reorder on vertical bars, auto-scroll at the strip's ends, a pill ghost
// Version: 2.7.0 - a truncated title fills its width, one X weight, the open tab's own X colour
// Version: 2.6.0 - TabStyle::Pill, capsule tabs floating in the bar
// Version: 2.5.0 - a tab list to screen readers, named after the open tab
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasImageAnimation.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasUtils.h"
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <algorithm>
#include <cctype>
#include <cstdint>

namespace UltraCanvas {

// ===== TAB POSITIONS =====
    enum class TabPosition {
        Top,
        Bottom,
        Left,
        Right
    };

// ===== TAB STYLES =====
    enum class TabStyle {
        Classic,        // Traditional rectangular tabs
        Modern,         // Flat with subtle borders
        Flat,           // Minimal style, no borders
        Rounded,        // Browser-style rounded tops
        Pill,           // Capsules floating in the bar: the open tab outlined, the others plain
        Custom          // User-defined rendering
    };

// ===== THE OPEN TAB'S LINE (TabStyle::Modern) =====
    enum class TabIndicatorEdge {
        Page,           // On the edge the page is on: under the tab of a strip at the top (the default)
        Outer           // On the edge away from the page: over the tab of a strip at the top
    };

// ===== TAB CLOSE BEHAVIOR =====
    enum class TabCloseMode {
        NoClose,           // No close buttons
        Closable,          // Close buttons on all tabs
        ClosableExceptFirst // Close buttons on all except first tab
    };

// ===== OVERFLOW DROPDOWN POSITION =====
    enum class OverflowDropdownPosition {
        Off,        // No dropdown shown
        Left,       // Dropdown at left side of tabs
        Right       // Dropdown at right side of tabs
    };

// ===== OVERFLOW LIST ORDER =====
    // The order of the tabs in the overflow button's list and in its search
    // popup. The strip itself always keeps its own order.
    enum class OverflowListOrder {
        TabOrder,       // As the tabs stand in the strip (the default)
        RecentFirst,    // The tab used last first, then back in time; a new tab counts as used
        Alphabetical    // By title, letter case ignored
    };

// ===== NEW TAB BUTTON POSITION =====
    enum class NewTabButtonPosition {
        AfterTabs,         // Right after the last tab
        FarRight,          // At the far right of the tab bar
        BeforeTabs         // Left of the first tab
    };

// ===== NEW TAB BUTTON SHAPE =====
    // The "+" is not a full-height block of the tab bar: it is a small shape
    // centred in its slot, so its hover highlight sits clear of the tab
    // outlines next to it.
    enum class NewTabButtonShape {
        RoundedSquare,     // Square with rounded corners (newTabButtonCornerRadius)
        Circle             // Round highlight
    };

// ===== TAB DATA =====
    struct TabData {
        std::string title;
        std::string tooltip;
        std::string iconPath;           // Path to tab icon (16x16 recommended)
        // Optional already-decoded icon image (e.g. a favicon built with UCImage::LoadFromMemory);
        // drawn in place of iconPath when set, so no temp file is needed.
        std::shared_ptr<UCImage> iconImage;
        // Optional animated icon (e.g. a loading spinner GIF); when playing it overrides the
        // static icon above and its frames advance on the app timer.
        std::shared_ptr<UCImageAnimationController> iconAnimation;
        std::string badgeText;
        int badgeWidth = 0;
        int badgeHeight = 0;
        bool enabled = true;
        bool visible = true;
        bool closable = true;
        bool hasIcon = false;
        bool showBadge = false;
        bool showMarker = false;            // Show dot marker on tab
        Color markerColor = Colors::Transparent;  // Per-tab marker color (transparent = use container default)
        Color textColor = Colors::Black;
        Color backgroundColor = Color(240, 240, 240);
        Color badgeBackgroundColor = Color(220, 50, 50);
        std::shared_ptr<UltraCanvasUIElement> content = nullptr;
        void* userData = nullptr;
        // When the tab was last opened or added, on the container's own
        // counter (OverflowListOrder::RecentFirst sorts by it).
        uint64_t lastUsedSerial = 0;

        TabData(const std::string& tabTitle) : title(tabTitle) {}
    };

// ===== V2.0.0: TAB TRANSFER DATA (for drag-out / drag-in between containers) =====
    struct TabTransferData {
        std::string title;
        std::shared_ptr<UltraCanvasUIElement> content;
        std::string iconPath;
        bool showMarker = false;
        bool closable = true;
        void* userData = nullptr;     // Application-defined data (e.g., DocumentTab*)
    };

// ===== TABBED CONTAINER COMPONENT =====
    class UltraCanvasTabbedContainer : public UltraCanvasContainer {
    public:
        // ===== ACCESSIBILITY =====
        // A tab list named after the open tab (unless SetAccessibleName() says
        // otherwise); the open tab's content is reached as its children.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::TabList; }
        std::string GetAccessibleName() const override {
            if (!GetAccessibleNameOverride().empty()) return GetAccessibleNameOverride();
            return activeTabIndex >= 0 ? GetTabTitle(activeTabIndex) : std::string();
        }
        // Shows the tab of this title, as a click on it would.
        bool SetAccessibleValueText(const std::string& title) override {
            if (IsDisabled()) return false;
            for (int i = 0; i < GetTabCount(); ++i) {
                if (GetTabTitle(i) != title) continue;
                SetActiveTab(i);
                return true;
            }
            return false;
        }

        // ===== TAB MANAGEMENT =====
        std::vector<std::unique_ptr<TabData>> tabs;
        int activeTabIndex = -1;
        int hoveredTabIndex = -1;
        int hoveredCloseButtonIndex = -1;

        // ===== TAB BAR LAYOUT =====
        TabPosition tabPosition = TabPosition::Top;
        TabStyle tabStyle = TabStyle::Rounded;
        TabCloseMode closeMode = TabCloseMode::NoClose;
        int tabHeight = 32;
        int tabMinWidth = 80;
        int tabMaxWidth = 200;
        int tabSpacing = 0;
        int tabPadding = 12;
        bool tabbarLayoutDirty = true;
        int contentTopPadding = 0;
        int contentLeftPadding = 0;

        // ===== TAB STYLING =====
        float tabCornerRadius = ThemeRadius::Surface;   // or a number of pixels
        float tabElevation = 1.0f;
        int fontSize = 11;
        int iconSize = 16;
        int iconPadding = 4;
        // false: the icon leads the title (the default); true: it sits at
        // the tab's right end, after the title and before a badge or the X.
        bool iconAfterTitle = false;
        int closeButtonSize = 16;
        int closeButtonMargin = 4;
        bool showTabSeparators = false;

        // ===== PILL STYLE =====
        // TabStyle::Pill draws each tab as a capsule floating inside its slot
        // of the tab bar, the way a browser or mail client shows its open
        // pages as chips. The open tab is filled with activeTabColor and
        // outlined with activeTabBorderColor; an inactive tab is filled with
        // inactiveTabColor (set it transparent for a text-only tab) and
        // outlined with inactiveTabBorderColor; a hovered one with
        // hoveredTabColor and hoveredTabBorderColor. The capsule is inset
        // from the slot by pillInsetY above and below and pillInsetX at each
        // side, so neighbouring pills keep a gap even with tabSpacing 0, and
        // a click in that gap still lands on the tab. The whole slot stays
        // the hit area; icon, text and close button are laid out in it as in
        // every other style, so tabPadding is measured from the slot edge.
        int pillInsetX = 2;
        int pillInsetY = 4;
        float pillBorderWidth = 1.0f;
        // 0 = a full capsule (half the pill's height); > 0 = a chip with
        // corners of that radius.
        float pillCornerRadius = 0.0f;

        // ===== COLORS =====
        Color tabBarColor = Colors::Transparent;
        Color activeTabColor = Color(255, 255, 255);
        Color inactiveTabColor = Color(236, 236, 236);
        Color hoveredTabColor = Color(240, 240, 255);
        Color disabledTabColor = Color(200, 200, 200);
        Color tabBorderColor = Colors::Gray;
        Color tabContentBorderColor = Colors::Gray;
        // Outlines of the pills (TabStyle::Pill only); the other styles
        // outline every tab with tabBorderColor.
        Color activeTabBorderColor = Color(96, 146, 224);
        Color inactiveTabBorderColor = Colors::Transparent;
        Color hoveredTabBorderColor = Colors::Transparent;
        // The line under (beside) the open tab in TabStyle::Modern.
        Color activeTabIndicatorColor = Color(33, 150, 243);
        // The ring round the open tab while the strip has the keyboard
        // (SetKeyboardFocusOnRequest).
        Color focusRingColor = Color(0, 120, 215);
        bool focusOnRequest = false;
        bool focusRequested = false;
        int activeTabIndicatorThickness = 2;
        TabIndicatorEdge activeTabIndicatorEdge = TabIndicatorEdge::Page;
        Color activeTabTextColor = Colors::Black;
        Color inactiveTabTextColor = Color(80, 80, 80);
        Color disabledTabTextColor = Color(150, 150, 150);
        Color closeButtonColor = Color(120, 120, 120);
        // The X of the open tab, when it needs a colour of its own (white on
        // a solid accent pill); transparent means closeButtonColor.
        Color activeTabCloseButtonColor = Colors::Transparent;
        Color closeButtonHoverColor = Color(200, 50, 50);
        float closeButtonStrokeWidth = 1.0f;
        Color contentAreaColor = Color(255, 255, 255);
        Color badgeTextColor = Colors::White;
        Color tabSeparatorColor = Color(200, 200, 200);
        Color navButtonBackgroundColor = Color(220, 220, 220);
        Color navButtonIconColor = Colors::Black;

        Color modifiedMarkerColor = Color(195, 30, 3);    // #C31E03
        // The open tab's dot, when it needs a colour of its own (on a solid
        // accent pill the red one is lost); transparent means
        // modifiedMarkerColor. A colour set for the one tab wins over both.
        Color activeTabMarkerColor = Colors::Transparent;
        // The plate behind the open tab's icon, for a tab in a strong colour an
        // icon would drown in (transparent = none).
        Color activeTabIconPlateColor = Colors::Transparent;
        int modifiedMarkerRadius = 4;

        // ===== OVERFLOW DROPDOWN =====
        OverflowDropdownPosition overflowDropdownPosition = OverflowDropdownPosition::Off;
        bool showOverflowDropdown = false;
        bool overflowDropdownVisible = false;
        int overflowDropdownWidth = 24;
        OverflowListOrder overflowListOrder = OverflowListOrder::TabOrder;
        uint64_t tabUseCounter = 0;        // hands out TabData::lastUsedSerial
        std::shared_ptr<UltraCanvasButton> overflowButton = nullptr;
        std::shared_ptr<UltraCanvasAutoComplete> searchAutoComplete = nullptr;
        // The plain list the overflow button opens when the search popup is
        // not used: one Radio entry per visible tab, the active one checked.
        std::shared_ptr<UltraCanvasMenu> overflowListMenu = nullptr;

        // ===== DROPDOWN SEARCH =====
        // The overflow button opens the "Search tabs..." popup when search is
        // enabled and at least dropdownSearchThreshold tabs are listed (visible
        // ones); with fewer, or with search off, it opens the plain list.
        bool enableDropdownSearch = true;
        int dropdownSearchThreshold = 5;
        bool dropdownSearchActive = false;
        std::string dropdownSearchText = "";

        // ===== NEW TAB BUTTON =====
        NewTabButtonPosition newTabButtonPosition = NewTabButtonPosition::AfterTabs;
        bool showNewTabButton = false;
        int newTabButtonWidth = 32;              // Width of the slot reserved in the tab bar
        // Space kept clear between the tab list and the "+" slot. A rounded tab
        // strokes its outline half a pixel outside its bounds, so a slot that
        // starts exactly where the last tab ends paints over that edge.
        int newTabButtonGap = 4;
        NewTabButtonShape newTabButtonShape = NewTabButtonShape::RoundedSquare;
        int newTabButtonSize = 24;               // Side of the shape, centred in the slot (clamped to fit)
        float newTabButtonCornerRadius = ThemeRadius::Control;   // RoundedSquare only
        bool hoveredNewTabButton = false;
        Color newTabButtonColor = Color(240, 240, 240);
        Color newTabButtonHoverColor = Color(220, 220, 255);
        Color newTabButtonIconColor = Color(100, 100, 100);
        std::function<void()> onNewTabRequest = nullptr;

        // ===== DETACHED CONTENT AREA =====
        // Browser-style layout: the tab strip stands on its own (typically as
        // the window's topmost bar) while the pages are shown in a container
        // somewhere else in the element tree. With a host set, tab contents
        // become children of that host instead of this element: the host's own
        // layout sizes them, and this element is nothing but the tab bar --
        // give it a height of GetTabHeight() and let the host take the space
        // the pages need. Set through SetContentHost().
        std::shared_ptr<UltraCanvasContainer> contentHost = nullptr;

        // ===== SCROLLING =====
        bool enableTabScrolling = true;
        int tabScrollOffset = 0;
        int maxVisibleTabs = 0;
        bool showScrollButtons = false;

        // ===== DRAG AND DROP =====
        bool allowTabReordering = false;
        bool allowTabDragOut = false;
        int draggingTabIndex = -1;
        Point2Di dragStartPosition;
        bool isDraggingTab = false;

        // ===== V2.0.0: ENHANCED DRAG STATE =====
        int dragInsertionIndex = -1;          // Where the insertion line is drawn (-1 = none)
        int dragOutThreshold = 40;            // Pixels beyond tab bar to trigger drag-out
        bool dragOutTriggered = false;        // True once drag-out callback has fired for this drag
        Point2Di dragCurrentPosition;         // Current mouse position during drag (for ghost rendering)
        Point2Di dragGlobalAnchor;            // Screen coords at drag start (for cross-window delta)
        Color dragInsertionColor = Color(0, 120, 215, 230);   // Blue insertion indicator
        Color dragGhostBorderColor = Color(0, 120, 215, 120); // Ghost tab border

        // ===== DRAG AUTO-SCROLL =====
        // While a tab is dragged into the last dragAutoScrollZone pixels at
        // either end of the strip (or past it), it is carried one place
        // towards that end every dragAutoScrollIntervalMs and the strip
        // scrolls to keep it in view, so a tab reaches a place beyond the
        // visible range in one drag with the pointer held still.
        int dragAutoScrollZone = 24;
        unsigned int dragAutoScrollIntervalMs = 250;
        int dragAutoScrollDirection = 0;                      // -1, 0 or +1 during a drag
        TimerId dragAutoScrollTimer = InvalidTimerId;

        // ===== TAB CONTEXT MENU =====
        std::shared_ptr<UltraCanvasMenu> tabContextMenu;
        int contextMenuTabIndex = -1;  // Index of the tab that was right-clicked

        // ===== CALLBACKS (USING CORRECT BASE VERB FORMS) =====
        std::function<void(int, int)> onTabChange;           // (oldIndex, newIndex)
        std::function<void(int)> onTabSelect;                // (tabIndex)
        std::function<bool(int)> onTabClose;                 // (tabIndex) - return false to prevent
        std::function<void(int, int)> onTabReorder;          // (fromIndex, toIndex)
        std::function<void(int, const std::string&)> onTabRename; // (tabIndex, newTitle)
        std::function<void()> onTabBarRightClick;
        std::function<void(int, int, int)> onTabContextMenu;  // (tabIndex, windowX, windowY) on right-click
        std::function<void(int)> onTabHover;                  // (tabIndex, or -1 when no tab is hovered)

        // ===== V2.0.0: DRAG-OUT / DRAG-IN CALLBACKS =====
        /// Tab dragged out of the tab bar beyond threshold.
        /// @param tabIndex Index of the dragged tab
        /// @param screenX Screen X coordinate of mouse at drag-out
        /// @param screenY Screen Y coordinate of mouse at drag-out
        /// @return true if the handler removed the tab (e.g., moved to new window)
        std::function<bool(int tabIndex, int screenX, int screenY)> onTabDragOut;

        /// External tab offered for insertion via AcceptTabTransfer().
        /// @param data Transfer data for the incoming tab
        /// @param insertionIndex Suggested insertion position
        /// @return New tab index if accepted, -1 to reject
        std::function<int(const TabTransferData& data, int insertionIndex)> onTabDragIn;

        UltraCanvasTabbedContainer(const std::string& elementId, float posX, float posY, float w, float h);
        ~UltraCanvasTabbedContainer() override;

        UltraCanvasTabbedContainer(const std::string& elementId, float w, float h)
            : UltraCanvasTabbedContainer(elementId, -1, -1, w, h) {}

        explicit UltraCanvasTabbedContainer(const std::string& elementId)
            : UltraCanvasTabbedContainer(elementId, -1, -1, -1, -1) {}

        void InvalidateTabbar() { tabbarLayoutDirty = true; InvalidateLayout(); RequestRedraw(); }

        void SetTabHeight(int th);
        int GetTabHeight() const { return tabHeight; }
        void SetTabMinWidth(int w);
        int GetTabMinWidth() const { return tabMinWidth; }
        void SetTabMaxWidth(int w);
        int GetTabMaxWidth() const { return tabMaxWidth; }
        void SetTabCornerRadius(float radius) { tabCornerRadius = radius; InvalidateTabbar(); }
        float GetTabCornerRadius() const { return tabCornerRadius; }
        void SetTabElevation(float elevation) { tabElevation = elevation; InvalidateTabbar(); }
        float GetTabElevation() const { return tabElevation; }
        void SetContentTopPadding(int padding) { if (contentTopPadding != padding) { contentTopPadding = padding; InvalidateTabbar(); } }
        int GetContentTopPadding() const { return contentTopPadding; }
        void SetContentLeftPadding(int padding) { if (contentLeftPadding != padding) { contentLeftPadding = padding; InvalidateTabbar(); } }
        int GetContentLeftPadding() const { return contentLeftPadding; }
        void SetIconSize(int size) { iconSize = size; InvalidateTabbar(); }
        int GetIconSize() const { return iconSize; }
        void SetIconAfterTitle(bool after) { iconAfterTitle = after; InvalidateTabbar(); }
        bool IsIconAfterTitle() const { return iconAfterTitle; }
        bool CalcBadgeDimensions(TabData* tabData);

        void SetNewTabButtonWidth(int w) { newTabButtonWidth = w; InvalidateTabbar(); }
        void SetNewTabButtonGap(int gap) { newTabButtonGap = std::max(0, gap); InvalidateTabbar(); }
        int GetNewTabButtonGap() const { return newTabButtonGap; }
        void SetNewTabButtonShape(NewTabButtonShape shape) { newTabButtonShape = shape; InvalidateTabbar(); }
        NewTabButtonShape GetNewTabButtonShape() const { return newTabButtonShape; }
        void SetNewTabButtonSize(int size) { newTabButtonSize = std::max(0, size); InvalidateTabbar(); }
        int GetNewTabButtonSize() const { return newTabButtonSize; }
        void SetNewTabButtonCornerRadius(float radius) { newTabButtonCornerRadius = radius; InvalidateTabbar(); }
        float GetNewTabButtonCornerRadius() const { return newTabButtonCornerRadius; }
        void SetInactiveTabBackgroundColor(const Color& c) { inactiveTabColor = c; }
        void SetActiveTabBackgroundColor(const Color& c) { activeTabColor = c; }
        void SetHoveredTabBackgroundColor(const Color& c) { hoveredTabColor = c; }
        void SetInactiveTabTextColor(const Color& c) { inactiveTabTextColor = c; }
        void SetActiveTabTextColor(const Color& c) { activeTabTextColor = c; }
        void SetTabBarColor(const Color& c) { tabBarColor = c; RequestRedraw(); }
        void SetNewButtonColor(const Color& c) { newTabButtonColor = c; }
        void SetCloseButtonColor(const Color& c) { closeButtonColor = c; RequestRedraw(); }
        void SetActiveTabCloseButtonColor(const Color& c) { activeTabCloseButtonColor = c; RequestRedraw(); }
        Color GetActiveTabCloseButtonColor() const { return activeTabCloseButtonColor; }
        void SetCloseButtonHoverColor(const Color& c) { closeButtonHoverColor = c; RequestRedraw(); }
        void SetCloseButtonStrokeWidth(float width) { closeButtonStrokeWidth = std::max(0.5f, width); RequestRedraw(); }
        float GetCloseButtonStrokeWidth() const { return closeButtonStrokeWidth; }

        // ===== PILL STYLE CONFIGURATION (TabStyle::Pill) =====
        void SetPillInset(int horizontal, int vertical) {
            pillInsetX = std::max(0, horizontal);
            pillInsetY = std::max(0, vertical);
            InvalidateTabbar();
        }
        int GetPillInsetX() const { return pillInsetX; }
        int GetPillInsetY() const { return pillInsetY; }
        void SetPillBorderWidth(float width) { pillBorderWidth = std::max(0.0f, width); InvalidateTabbar(); }
        float GetPillBorderWidth() const { return pillBorderWidth; }
        // 0 keeps the full capsule; a positive radius makes a rounded chip.
        void SetPillCornerRadius(float radius) { pillCornerRadius = std::max(0.0f, radius); InvalidateTabbar(); }
        float GetPillCornerRadius() const { return pillCornerRadius; }
        void SetActiveTabIndicatorColor(const Color& c) { activeTabIndicatorColor = c; RequestRedraw(); }
        Color GetActiveTabIndicatorColor() const { return activeTabIndicatorColor; }
        void SetActiveTabIndicatorThickness(int px) { activeTabIndicatorThickness = std::max(1, px); RequestRedraw(); }
        void SetActiveTabIndicatorEdge(TabIndicatorEdge edge) { activeTabIndicatorEdge = edge; RequestRedraw(); }
        TabIndicatorEdge GetActiveTabIndicatorEdge() const { return activeTabIndicatorEdge; }

        // ===== THE KEYBOARD =====
        // A strip that takes the keyboard only when asked - FocusTabStrip(),
        // as an application's F6 does going from pane to pane - and never
        // from a click, so a click on a tab leaves the keyboard in the page.
        // While it has it, Left and Right go from tab to tab and a focus ring
        // is drawn round the open tab. Off by default: the strip never takes
        // the keyboard.
        void SetKeyboardFocusOnRequest(bool on) { focusOnRequest = on; if (!on) focusRequested = false; }
        bool IsKeyboardFocusOnRequest() const { return focusOnRequest; }
        // Gives the strip the keyboard; false when it is not on request, or
        // cannot take it (hidden, disabled).
        bool FocusTabStrip();
        bool AcceptsFocus() const override { return focusOnRequest && focusRequested; }
        void SetFocusRingColor(const Color& c) { focusRingColor = c; RequestRedraw(); }
        Color GetFocusRingColor() const { return focusRingColor; }
        int GetActiveTabIndicatorThickness() const { return activeTabIndicatorThickness; }
        void SetActiveTabBorderColor(const Color& c) { activeTabBorderColor = c; RequestRedraw(); }
        Color GetActiveTabBorderColor() const { return activeTabBorderColor; }
        void SetInactiveTabBorderColor(const Color& c) { inactiveTabBorderColor = c; RequestRedraw(); }
        Color GetInactiveTabBorderColor() const { return inactiveTabBorderColor; }
        void SetHoveredTabBorderColor(const Color& c) { hoveredTabBorderColor = c; RequestRedraw(); }
        Color GetHoveredTabBorderColor() const { return hoveredTabBorderColor; }
        // The capsule drawn for a tab in TabStyle::Pill: its slot (GetTabBounds)
        // inset by pillInsetX / pillInsetY. Empty for a tab that is not shown.
        Rect2Di GetPillBounds(int index);

        // ===== OVERFLOW DROPDOWN CONFIGURATION =====
        void SetOverflowDropdownPosition(OverflowDropdownPosition position);
        OverflowDropdownPosition GetOverflowDropdownPosition() const { return overflowDropdownPosition; }
        void SetOverflowDropdownWidth(int width);
        // The order of the tabs in the overflow list and its search popup.
        void SetOverflowListOrder(OverflowListOrder order);
        OverflowListOrder GetOverflowListOrder() const { return overflowListOrder; }
        // The visible tabs' indices in the order the overflow list shows them.
        std::vector<int> GetOverflowListIndices() const;
        // ===== DROPDOWN SEARCH CONFIGURATION =====
        void SetDropdownSearchEnabled(bool enabled);
        bool IsDropdownSearchEnabled() const { return enableDropdownSearch; }
        void SetDropdownSearchThreshold(int threshold);
        int GetDropdownSearchThreshold() const { return dropdownSearchThreshold; }
        void ClearDropdownSearch();
        std::string GetDropdownSearchText() const { return dropdownSearchText; }

        // ===== NEW TAB BUTTON CONFIGURATION =====
        void SetNewTabButtonPosition(NewTabButtonPosition position);
        NewTabButtonPosition GetNewTabButtonPosition() const { return newTabButtonPosition; }
        void SetShowNewTabButton(bool show);
        bool GetShowNewTabButton() const { return showNewTabButton; }

        // ===== DETACHED CONTENT AREA =====
        // Shows the tab pages inside `host` instead of inside this element, so
        // the tab strip can live apart from the pages it switches (a browser's
        // tabs above its toolbars, for instance). Pages that were already added
        // move over; pass nullptr to take them back. The host displays exactly
        // one page at a time -- the active tab's, the others are hidden -- so
        // give it a stretching layout and its pages a growing layout item.
        void SetContentHost(const std::shared_ptr<UltraCanvasContainer>& host);
        const std::shared_ptr<UltraCanvasContainer>& GetContentHost() const { return contentHost; }
        bool IsContentDetached() const { return contentHost != nullptr; }

        // ===== TAB CONTEXT MENU =====
        void SetTabContextMenu(std::shared_ptr<UltraCanvasMenu> menu) { tabContextMenu = menu; }
        std::shared_ptr<UltraCanvasMenu> GetTabContextMenu() const { return tabContextMenu; }
        int GetContextMenuTabIndex() const { return contextMenuTabIndex; }

        // ===== TAB MANAGEMENT =====
        int AddTab(const std::string& title, std::shared_ptr<UltraCanvasUIElement> content = nullptr);
        void RemoveTab(int index);
        void SetActiveTab(int index);
        // Swap the UI element shown for an existing tab. Used when the tab's
        // content type changes (e.g. plain TextArea swapped for a PDF view
        // when the loaded file turns out to be a PDF).
        void SetTabContent(int index, std::shared_ptr<UltraCanvasUIElement> content);
        std::shared_ptr<UltraCanvasUIElement> GetTabContent(int index) const;

        // ===== TAB ICON AND BADGE METHODS =====
        void SetTabIcon(int index, const std::string& iconPath);
        // Set the tab icon from an already-decoded, in-memory image (pass nullptr to clear).
        void SetTabIconImage(int index, std::shared_ptr<UCImage> image);
        // Set an animated tab icon (e.g. a loading spinner) from an animated image; it plays and
        // overrides the static icon while set. Pass nullptr to stop and clear the animation.
        void SetTabIconAnimation(int index, std::shared_ptr<UCImage> animated);
        std::string GetTabIcon(int index) const;
        void SetTabBadge(int index, const std::string & text, bool show = true);
        void SetTabBadgeColor(int index, const Color& color);
        void ClearTabBadge(int index);
        std::string GetTabBadgeText(int index);
        bool IsTabBadgeVisible(int index) const;

        // ===== TAB MODIFIED MARKER =====
        void SetTabShowMarker(int index, bool show);
        bool IsTabShowMarker(int index) const;
        void SetTabMarkerColor(int index, const Color& color);
        Color GetTabMarkerColor(int index) const;
        void SetModifiedMarkerColor(const Color& color) { modifiedMarkerColor = color; InvalidateTabbar(); }
        Color GetModifiedMarkerColor() const { return modifiedMarkerColor; }
        void SetActiveTabMarkerColor(const Color& color) { activeTabMarkerColor = color; InvalidateTabbar(); }
        Color GetActiveTabMarkerColor() const { return activeTabMarkerColor; }
        void SetActiveTabIconPlateColor(const Color& color) { activeTabIconPlateColor = color; InvalidateTabbar(); }
        Color GetActiveTabIconPlateColor() const { return activeTabIconPlateColor; }
        void SetModifiedMarkerRadius(int radius) { modifiedMarkerRadius = radius; InvalidateTabbar(); }
        int GetModifiedMarkerRadius() const { return modifiedMarkerRadius; }

        // ===== OVERFLOW DROPDOWN METHODS =====
        void InitializeOverflowDropdown();
        void UpdateOverflowDropdown();
        void UpdateOverflowDropdownVisibility();
        bool CheckIfOverflowDropdownNeeded();
        void PositionOverflowDropdown();
        void ShowSearchAutoComplete();
        void HideSearchAutoComplete();
        void PopulateSearchAutoComplete();
        // What the overflow button does: the search popup when
        // UsesDropdownSearch(), the plain list of tabs otherwise.
        void OpenOverflowList();
        // True when search is enabled and the visible tabs reach the threshold.
        bool UsesDropdownSearch() const;
        void ShowOverflowListMenu();
        void HideOverflowListMenu();

        // ===== LAYOUT =====
        void SetBounds(const Rect2Df& b) override;
        // CSS layout: lay out the tab bar + active content in Arrange (the engine
        // owns finalBounds; the container is externally sized so no custom measure).
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        void RenderTabBar(IRenderContext* ctx);
        void RenderTab(int index, IRenderContext* ctx);
        void RenderTabIcon(int index, IRenderContext* ctx);
        void RenderTabBadge(int index, IRenderContext* ctx);
        void RenderCloseButton(int index, IRenderContext* ctx);
        void RenderModifiedMarker(int index, IRenderContext* ctx);
        void RenderScrollButtons(IRenderContext* ctx);
        void RenderContentArea(IRenderContext* ctx, const Rect2Di& dirtyRect);
        void RenderNewTabButton(IRenderContext* ctx);
        void RenderOverflowButton(IRenderContext* ctx);

        // ===== V2.0.0: DRAG VISUAL FEEDBACK RENDERING =====
        void RenderDragInsertionIndicator(IRenderContext* ctx);
        void RenderDraggedTabGhost(IRenderContext* ctx);

        // ===== EVENT HANDLING (CORRECTED TO RETURN BOOL) =====
        bool OnEvent(const UCEvent& event) override;
        // The theme's roles: the panel behind the bar and the content, the
        // hover fill, ink and muted ink for the tabs, the accent indicator,
        // hairline borders, the raised surface and ink for the nav buttons
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);

        // ===== UTILITY METHODS =====
        int CalculateTabWidth(int index);
        int CalculateMaxTabWidth();
        std::string GetTruncatedTabText(IRenderContext* ctx, const std::string& text, int maxWidth) const;
        Rect2Di GetTabAreaBounds();
        Rect2Di GetTabBarBounds();
        Rect2Di GetContentAreaBounds();
        Rect2Di GetTabBounds(int index);
        Rect2Di GetCloseButtonBounds(int index);
        Rect2Di GetNewTabButtonBounds();        // The slot reserved in the tab bar
        Rect2Di GetNewTabButtonShapeBounds();   // The drawn (and clickable) shape inside the slot
        int GetNewTabButtonReservedSpace() const { return newTabButtonWidth + newTabButtonGap + tabSpacing; }
        int GetTabAtPosition(int x, int y);
        bool ShouldShowCloseButton(const TabData* tab);
        void CalculateLayout();
        void ScrollTabs(int direction);
        void ReorderTabs(int fromIndex, int toIndex);
        void EnsureTabVisible(int index);
        void PackTabBar();
        void PositionTabContent(int index);
        void UpdateContentVisibility();

        // ===== V2.0.0: DRAG-OUT / DRAG-IN METHODS =====

        /// Set pixel threshold beyond tab bar that triggers drag-out (default: 40)
        void SetDragOutThreshold(int pixels) { dragOutThreshold = pixels; }
        int GetDragOutThreshold() const { return dragOutThreshold; }

        /// Enable/disable drag-out support
        void SetAllowTabDragOut(bool allow) { allowTabDragOut = allow; }
        bool GetAllowTabDragOut() const { return allowTabDragOut; }

        /// Enable/disable reordering by dragging a tab along the bar
        void SetAllowTabReordering(bool allow) { allowTabReordering = allow; }
        bool GetAllowTabReordering() const { return allowTabReordering; }
        void SetDragAutoScrollZone(int pixels) { dragAutoScrollZone = std::max(0, pixels); }
        int GetDragAutoScrollZone() const { return dragAutoScrollZone; }
        void SetDragAutoScrollInterval(unsigned int milliseconds) { dragAutoScrollIntervalMs = std::max(16u, milliseconds); }
        unsigned int GetDragAutoScrollInterval() const { return dragAutoScrollIntervalMs; }

        bool IsVerticalTabBar() const { return tabPosition == TabPosition::Left || tabPosition == TabPosition::Right; }

        // ===== DRAG REORDER STEPS (public so a test can drive a drag without a window) =====
        /// Swap the dragged tab with the tab under (x, y) once the pointer has
        /// passed that tab's centre along the bar's axis; otherwise mark it as
        /// the insertion target.
        void UpdateDragReorder(int x, int y);
        /// Start, keep or stop the auto-scroll timer for a pointer at (x, y).
        void UpdateDragAutoScroll(int x, int y);
        /// One auto-scroll step: carry the dragged tab one place in
        /// dragAutoScrollDirection and scroll the strip to keep it in view.
        void DragAutoScrollTick();
        void StopDragAutoScroll();
        /// The next tab shown in the bar from `from` in `direction` (+1 / -1),
        /// skipping hidden tabs; -1 at the end.
        int NextVisibleTab(int from, int direction) const;

        /// Accept an external tab transfer into this container at the given position.
        /// If onTabDragIn callback is set, it is called first and can reject by returning -1.
        /// @param data Tab transfer data
        /// @param insertionIndex Position to insert (-1 = append at end)
        /// @return New tab index, or -1 if rejected
        int AcceptTabTransfer(const TabTransferData& data, int insertionIndex = -1);

        /// Extract transfer data from an existing tab (for use when dragging out)
        /// @param index Tab index to extract data from
        /// @return TabTransferData populated from the tab
        TabTransferData GetTabTransferData(int index) const;

        // ===== GETTERS AND SETTERS =====
        int GetActiveTab() const { return activeTabIndex; }
        int GetTabCount() const { return (int)tabs.size(); }

        void SetTabTitle(int index, const std::string& title);
        std::string GetTabTitle(int index) const;

        void SetTabTooltip(int index, const std::string& tooltip);
        std::string GetTabTooltip(int index) const;

        void SetTabEnabled(int index, bool enabled);
        bool IsTabEnabled(int index) const;

        void SetTabPosition(TabPosition position);
        TabPosition GetTabPosition() const { return tabPosition; }

        void SetTabStyle(TabStyle style) { tabStyle = style; InvalidateTabbar(); }
        TabStyle GetTabStyle() const { return tabStyle; }

        void SetCloseMode(TabCloseMode mode);
        TabCloseMode GetCloseMode() const { return closeMode; }

        // ===== PER-TAB STYLING =====
        void SetShowTabSeparators(bool show);
        bool GetShowTabSeparators() const { return showTabSeparators; }
        void SetTabSeparatorColor(const Color& color);
        Color GetTabSeparatorColor() const { return tabSeparatorColor; }

        void SetTabBackgroundColor(int index, const Color& color);
        Color GetTabBackgroundColor(int index) const;
        void SetTabTextColor(int index, const Color& color);
        Color GetTabTextColor(int index) const;

    private:
        // Parent / unparent a tab page into whichever element owns the pages
        // right now: this container, or the detached content host.
        void AttachTabContent(const std::shared_ptr<UltraCanvasUIElement>& content);
        void DetachTabContent(const std::shared_ptr<UltraCanvasUIElement>& content);

        std::string ToLowerCase(const std::string& str) const {
            std::string result = str;
            std::transform(result.begin(), result.end(), result.begin(), ::tolower);
            return result;
        }
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasTabbedContainer> CreateTabbedContainerWithDropdown(
            const std::string& id, float x, float y, float width, float height,
            OverflowDropdownPosition dropdownPos = OverflowDropdownPosition::Left,
            bool enableSearch = true, int searchThreshold = 5) {

        auto container = std::make_shared<UltraCanvasTabbedContainer>(id, x, y, width, height);
        container->SetOverflowDropdownPosition(dropdownPos);
        container->SetDropdownSearchEnabled(enableSearch);
        container->SetDropdownSearchThreshold(searchThreshold);
        return container;
    }

    inline std::shared_ptr<UltraCanvasTabbedContainer> CreateTabbedContainer(
            const std::string& id, float x, float y, float width, float height) {
        return std::make_shared<UltraCanvasTabbedContainer>(id, x, y, width, height);
    }

} // namespace UltraCanvas

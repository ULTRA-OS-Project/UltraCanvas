// include/UltraCanvasMenu.h
// Interactive menu component with styling options and submenu support
// Version: 1.26.0 - a panel's corners, a highlight's and the height of a row are the theme's while the
//                  style states none (MenuStyle::RowHeight)
// Version: 1.25.0 - the scrollbar in the theme's shape
// Version: 1.24.2 - a click on a row with a submenu and an action of its own runs the action
// Version: 1.24.1 - the scroll bar of a menu too long for the screen answers with a submenu open beside it
// Version: 1.24.0 - a context menu opened by a key: IsContextMenuKey, ContextMenuEventAt,
//                  HighlightFirstItem / HighlightFirstItemOf
// Version: 1.23.0 - MenuItemData::HeaderSwitch: a header row with an on/off switch at its right end,
//                  green when on, red when off; toggling it leaves the menu open (MenuStyle::switch*)
// Version: 1.22.0 - MenuItemData::closesMenu: a Checkbox or Radio entry that closes the menu once
//                  toggled, like an Action - for a tick that is the only choice the menu offers
// Version: 1.21.0 - HasScrollbar: whether the open menu scrolls
// Version: 1.20.0 - MenuStyle::headerBackgroundColor: a header row on a darker band; the header text dark grey
// Version: 1.19.0 - FromTheme sets the entries' font at the body size; the SetStyle rule and the constructor tail
// Version: 1.18.1 - the kept layout and width are one slot per entry, moved with the entries
// Version: 1.18.0 - an entry's width is measured once and kept with what it was measured from
// Version: 1.17.0 - the labels are shaped once and kept (UltraCanvasTextLayoutCache)
// Version: 1.16.0 - MenuStyle::FromTheme, ApplyTheme
// Version: 1.15.0 - OpenMenuAnchored: a menu opens below a widget, or above it when it
//                  does not fit below, without the caller sizing it; menubar drop-downs
//                  flip above their item; MenuStyle::iconTint paints symbolic (grey)
//                  icons in the entry's text colour, so they follow the theme;
//                  tintIcons is iconTint's AllIcons, and Dark() leaves it off
// Version: 1.14.0 - MenuStyle::tintIcons: icons drawn in the label's colour (on in Dark())
// Version: 1.13.0 - a current-desktop look for popups and submenus (Windows 11, macOS,
//                  GNOME): rounded panel with a soft drop shadow, inner padding, rounded
//                  highlights inset from the edges, neutral hover, muted shortcuts;
//                  MenuStyle::itemInset / itemCornerRadius
// Version: 1.12.0 - a menu to screen readers
// Version: 1.10.0 - enableAnimations fades the entries in when a popup opens; the
//                  MenuItemData::Input() declarations, never defined, are gone
// Version: 1.9.0 - round Checkbox indicators, aligned check and icon columns
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasScrollbar.h"
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <chrono>
#include <algorithm>
#include <optional>

// ===== PLATFORM SHORTCUT FORMATTER =====
// Each OS backend provides GetDisplayShortcut(). On non-macOS platforms
// the fallback header returns the string unchanged — zero runtime cost.
#if defined(__APPLE__)
#include <TargetConditionals.h>
  #if TARGET_OS_MAC && !TARGET_OS_IPHONE
    #include "../OS/MacOS/UltraCanvasMacOSShortcutFormat.h"
  #endif
#endif

#ifndef ULTRACANVAS_PLATFORM_SHORTCUT_DEFINED
// Fallback for Linux, Windows, iOS, Android, WASM — pass-through
namespace UltraCanvas {
    inline std::string GetDisplayShortcut(const std::string& s) { return s; }
}
#define ULTRACANVAS_PLATFORM_SHORTCUT_DEFINED
#endif

namespace UltraCanvas {
    class UltraCanvasWindowBase;
// ===== MENU TYPES AND ENUMS =====
    enum class MenuType {
        Menubar,
        PopupMenu,
        SubmenuMenu
    };

    enum class MenuOrientation {
        Vertical,
        Horizontal
    };

    enum class MenuItemType {
        Action,
        Separator,
        Checkbox,
        Radio,
        Submenu,
        Input,      // Reserved: no text-input item is implemented, and there is no factory for one
        Custom,
        Header
    };

// ===== MENU ITEM DATA =====
    struct MenuItemData {
        MenuItemType type = MenuItemType::Action;
        std::string label;
        std::string shortcut;
        std::string iconPath;
        // Optional already-decoded icon image (e.g. built with UCImage::LoadFromMemory).
        // When set it is drawn in the icon column instead of loading iconPath from a file.
        std::shared_ptr<UCImage> iconImage;

        // Stable, serializable identifier for this action (e.g. "file.open").
        // Empty by default so existing code is unaffected. When set, it lets the
        // item be referenced from a persisted MenuLayout and rebuilt via
        // UltraCanvasCommandRegistry (see UltraCanvasCommandRegistry.h / UltraCanvasMenuLayout.h).
        // Lambdas cannot be serialized, so this id is what a saved menu stores.
        std::string commandId;
        bool enabled = true;
        bool visible = true;
        bool checked = false;
        int radioGroup = 0;
        // A Checkbox or Radio entry leaves the menu open once toggled, so
        // several ticks can be set in one visit. Set closesMenu to close the
        // whole menu after the toggle, as an Action does - for a tick that is
        // the only thing left to choose there. Ignored by the other types and
        // in a menu bar.
        bool closesMenu = false;
        // A Header made by HeaderSwitch: the texts inside its switch for the
        // two states (both empty for a plain switch). The state is `checked`,
        // and onToggle hears a change.
        std::string switchOnText, switchOffText;

        // Callbacks. onClick on a Submenu item makes the parent entry itself
        // actionable: hovering opens the child list as always, activating the
        // entry runs the action and closes the menu (the Filer's "Open with"
        // opens the default application that way). Without it, activating a
        // submenu entry only opens its list.
        std::function<void()> onClick;
        std::function<void(bool)> onToggle;

        // Submenu items — either static (subItems) or lambda-provided (subItemsProvider).
        // If subItemsProvider is set, it is invoked each time the submenu opens,
        // and the returned vector is used instead of subItems.
        std::vector<MenuItemData> subItems;
        std::function<std::vector<MenuItemData>()> subItemsProvider;

        // Per-item font override (uses parent menu font if nullopt)
        std::optional<FontStyle> font;

        // Custom data
        void* userData = nullptr;

        // Optional hover hint shown via UltraCanvasTooltipManager (empty = no tooltip)
        std::string tooltip;

        // How the label is shortened when it doesn't fit horizontally.
        EllipsizeMode ellipsize = EllipsizeMode::EllipsizeMiddle;

        // For Submenu items: max width applied to the auto-opened child menu
        // (0 = inherit from parent's MenuStyle::maxWidth).
        int submenuMaxWidth = 0;

        // Constructors
        MenuItemData() = default;
        MenuItemData(const std::string& itemLabel) : label(itemLabel) {}
        MenuItemData(const std::string& itemLabel, std::function<void()> callback)
                : label(itemLabel), onClick(callback) {}
        MenuItemData(const std::string& itemLabel, const std::string& itemShortcut, std::function<void()> callback)
                : label(itemLabel), shortcut(itemShortcut), onClick(callback) {}

        // Factory methods
        static MenuItemData Action(const std::string& label, std::function<void()> callback);
        static MenuItemData Action(const std::string& label, const std::string& iconPath, std::function<void()> callback);
        static MenuItemData Action(const std::string& label, const FontStyle& font, std::function<void()> callback);
        static MenuItemData Action(const std::string& label, const std::string& iconPath, const FontStyle& font, std::function<void()> callback);
        static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, const std::string& iconPath, std::function<void()> callback);
        static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, std::function<void()> callback);
        static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, const FontStyle& font, std::function<void()> callback);
        static MenuItemData ActionWithShortcut(const std::string& label, const std::string& itemShortcut, const std::string& iconPath, const FontStyle& font, std::function<void()> callback);
        static MenuItemData Separator();
        static MenuItemData Header(const std::string& label);
        // A header with an on/off switch at its right end - the title of a
        // menu about one thing, and whether that thing is on: green when on,
        // red when off (MenuStyle::switchOnColor / switchOffColor), the
        // state's text inside the track. A click on the row, or Enter on it,
        // flips the switch and calls `callback` with the new state; the menu
        // stays open, so the person sees the switch change and can set it
        // back. onText / offText come translated from the caller.
        static MenuItemData HeaderSwitch(const std::string& label, bool on, std::function<void(bool)> callback,
                                         const std::string& onText = "", const std::string& offText = "");
        static MenuItemData Checkbox(const std::string& label, bool checked, std::function<void(bool)> callback);
        static MenuItemData Checkbox(const std::string& label, bool checked, const FontStyle& font, std::function<void(bool)> callback);
        static MenuItemData Radio(const std::string& label, int group, bool checked, std::function<void()> callback);
        static MenuItemData Radio(const std::string& label, int group, bool checked, const FontStyle& font, std::function<void()> callback);
        static MenuItemData Submenu(const std::string& label, const std::vector<MenuItemData>& items);
        static MenuItemData Submenu(const std::string& label, const std::string& iconPath, const std::vector<MenuItemData>& items);
        static MenuItemData Submenu(const std::string& label, const FontStyle& font, const std::vector<MenuItemData>& items);
        static MenuItemData Submenu(const std::string& label, const std::string& iconPath, const FontStyle& font, const std::vector<MenuItemData>& items);
        static MenuItemData Submenu(const std::string& label, std::function<std::vector<MenuItemData>()> provider);
        static MenuItemData Submenu(const std::string& label, const std::string& iconPath, std::function<std::vector<MenuItemData>()> provider);
        static MenuItemData Submenu(const std::string& label, const FontStyle& font, std::function<std::vector<MenuItemData>()> provider);
        static MenuItemData Submenu(const std::string& label, const std::string& iconPath, const FontStyle& font, std::function<std::vector<MenuItemData>()> provider);

        bool HasSubmenu() const { return type == MenuItemType::Submenu; }
        // A header carrying an on/off switch (HeaderSwitch).
        bool HasSwitch() const { return type == MenuItemType::Header && static_cast<bool>(onToggle); }
    };

// ===== MENU STYLING =====
    // Outline of a Radio item's indicator. The dot inside is always round; this
    // picks the ring around it.
    enum class MenuRadioShape {
        Round,      // a circle, as UltraCanvasRadio draws it (the default)
        Square      // the same box a Checkbox item gets (the earlier look)
    };

    // Outline of a Checkbox item's indicator. The tick inside is the same
    // either way, so a round checkbox still reads as "on / off" rather than
    // as one choice of several.
    enum class MenuCheckboxShape {
        Square,     // a box, as UltraCanvasCheckbox draws it (the default)
        Round       // a circle, the outline a Round Radio item gets
    };

    // How an entry's icon is coloured (MenuStyle::iconTint).
    enum class MenuIconTint {
        // Icons drawn in one shade of grey - line glyphs such as the menu
        // icons in media/icons/menu, which GTK calls "symbolic" - are painted
        // in the entry's text colour, so they follow the theme, the hover and
        // the disabled state as the label does: light on a dark menu, where
        // their own black vanished. A coloured icon (an application's), or
        // one in black and white, keeps its colours. The default.
        Symbolic,
        // Every icon in its own colours (the earlier behaviour).
        Original,
        // Every icon painted in the text colour, coloured ones too.
        // (Not "Always": X11's X.h defines that name as a macro.)
        AllIcons
    };

    // Which edges of a menu opened with OpenMenuAnchored line up with the
    // anchor's.
    enum class MenuAnchorAlign {
        Left,       // the menu's left edge under the anchor's left edge (the default)
        Right       // the menu's right edge under the anchor's right edge
    };

    // ===== APPLICATION-WIDE CHECKBOX SHAPE =====
    // The checkboxShape every MenuStyle starts with. An application that wants
    // one look in every menu it shows sets it once at start-up, and it reaches
    // the menus elements build for themselves (a file display's context menu)
    // as well as the application's own - UltraFiler draws only round
    // indicators this way. Square until an application changes it, so
    // nothing changes for one that never calls it.
    void SetDefaultMenuCheckboxShape(MenuCheckboxShape shape);
    MenuCheckboxShape GetDefaultMenuCheckboxShape();

    struct MenuStyle {
        // Colors. Highlights and lines may be translucent: they are drawn
        // over the menu's own background, so a translucent black hover reads
        // as a darker shade of whatever background a menu is given.
        Color backgroundColor = Color(249, 249, 249);
        Color borderColor = Color(0, 0, 0, 36);
        Color hoverColor = Color(0, 0, 0, 15);
        Color hoverTextColor = Color(26, 26, 26);
        Color pressedColor = Color(0, 0, 0, 10);
        Color selectedColor = Color(25, 118, 210, 50);
        Color separatorColor = Color(0, 0, 0, 24);
        Color textColor = Color(26, 26, 26);
        Color shortcutColor = Color(110, 110, 110);
        Color disabledTextColor = Color(160, 160, 160);
        Color headerTextColor = Color(64, 64, 64);
        // A header row sits on a band darker than the panel, so a menu's
        // title stands apart from its entries; Transparent for none.
        Color headerBackgroundColor = Color(0, 0, 0, 22);
        // A HeaderSwitch's track when on and when off, its thumb, and the
        // state's text inside the track.
        Color switchOnColor = Color(46, 160, 67);
        Color switchOffColor = Color(209, 52, 56);
        Color switchThumbColor = Colors::White;
        Color switchTextColor = Colors::White;

        // Typography
        FontStyle font;

        // Dimensions. A popup or submenu is a panel: borderWidth, then
        // paddingTop / paddingBottom above the first and below the last row,
        // and itemInset on both sides of every row. A row's highlight fills
        // the row, rounded by itemCornerRadius, and its contents start
        // paddingLeft inside it and end paddingRight before its right end.
        // A menubar has no panel padding or inset: its items run edge to edge.
        // itemHeight 0: UltraCanvasTheme::RowHeight, one height for every menu
        // and list, growing with the text; RowHeight() is the height either
        // way. The two radii are the theme's too, or a number of pixels.
        int itemHeight = 0;
        int RowHeight() const { return itemHeight > 0 ? itemHeight : UltraCanvasTheme::Current().RowHeight(); }
        int iconSize = 16;
        int paddingLeft = 10;
        int paddingRight = 12;
        int paddingTop = 4;
        int paddingBottom = 4;
        int itemInset = 4;          // Gap between the panel's border and a row's highlight
        int itemCornerRadius = static_cast<int>(ThemeRadius::Mark);   // Rounding of a row's highlight
        int iconSpacing = 10;
        // Every icon drawn in the label's colour, as a mask - coloured ones
        // too: the same as iconTint = MenuIconTint::AllIcons. Off (the
        // default) iconTint decides, and by default grey (symbolic) icons
        // are drawn in the label's colour anyway.
        bool tintIcons = false;
        int shortcutSpacing = 24;
        int separatorHeight = 9;
        int borderWidth = 1;
        int borderRadius = static_cast<int>(ThemeRadius::Surface);    // Rounding of the popup / submenu panel
        int minWidth = 0;       // Minimum menu width (0 = no minimum)
        int maxWidth = 0;       // Maximum menu width (0 = no maximum, items ellipsize when exceeded)
        MenuRadioShape radioShape = MenuRadioShape::Round;   // Outline of a Radio item's indicator
        MenuCheckboxShape checkboxShape = GetDefaultMenuCheckboxShape();   // Outline of a Checkbox item's indicator
        MenuIconTint iconTint = MenuIconTint::Symbolic;   // How entry icons are coloured

        // Submenu
        int submenuDelay = 300;  // milliseconds

        // Animation. When enabled, a popup or submenu fades in as a whole -
        // background, border, shadow and entries - over animationDuration
        // seconds as it opens, by stepping its opacity on the window
        // (UltraCanvasWindowBase::SetPopupOpacity) from 0 to 1.
        bool enableAnimations = false;
        float animationDuration = 0.15f;

        // Shadow: a soft drop shadow under a popup or submenu, painted by the
        // window outside the menu's bounds (see PopupShadow). shadowColor is
        // its colour where fully overlapped; it fades out over shadowBlur
        // pixels centred on the panel's outline (half of it past the edge, as
        // a CSS box-shadow's blur) and is moved by shadowOffset - down, so
        // the panel reads as lifted towards the light. A menubar has none.
        bool showShadow = true;
        Color shadowColor = Color(0, 0, 0, 64);
        Point2Di shadowOffset = Point2Di(0, 6);
        int shadowBlur = 18;

        // Scrollbar (for overflow menus)
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        static MenuStyle Default();
        static MenuStyle Dark();
        // The theme's roles over Default(): the raised surface for the
        // panel, hairlines, ink, muted ink for shortcuts and headers, faint
        // ink when disabled, the hover and pressed fills, the accent tint
        // behind the selected item. Dark() and Light differ in colour only.
        static MenuStyle FromTheme(const UltraCanvasTheme& theme, const MenuStyle& base);
        static MenuStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, theme.dark ? Dark() : Default()); }
        static MenuStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
        static MenuStyle Flat();
    };

// ===== MAIN MENU CLASS =====
    class UltraCanvasMenu : public UltraCanvasUIElement {
    private:
        // Menu properties
        MenuType menuType = MenuType::PopupMenu;
        MenuOrientation orientation = MenuOrientation::Vertical;
        MenuStyle style;

        // Menu items
        std::vector<MenuItemData> items;
        // What is kept per entry between draws and layout passes, one slot
        // per item and in step with `items` (AddItem, InsertItem, RemoveItem
        // and Clear move the slots as they move the items): the label's
        // layout (UltraCanvasTextLayoutCache - a menu is repainted on every
        // hover) and the measured width with what it was measured from (a
        // layout pass asks for every width, and the measure shapes the
        // label each time it is taken).
        struct ItemWidth {
            std::string label, shortcut;
            FontStyle font;
            std::string switchOnText, switchOffText;
            bool icon = false, submenu = false, check = false, vertical = false, headerSwitch = false;
            int iconSize = 0, iconSpacing = 0, shortcutSpacing = 0;
            int width = -1;
            bool operator==(const ItemWidth&) const = default;
        };
        struct EntryCache {
            UltraCanvasTextLayoutCache label;
            ItemWidth width;
        };
        mutable std::vector<EntryCache> entryCaches;
        // The slot for `index`, made if `items` grew past the caches.
        EntryCache& CacheFor(int index) const {
            if (index >= static_cast<int>(entryCaches.size())) entryCaches.resize(static_cast<size_t>(index) + 1);
            return entryCaches[static_cast<size_t>(index)];
        }

        // Navigation state
        int activeIndex = -1;
        int selectedIndex = -1;

        PopupElementSettings menuPopupSettings;

        // What the open menu was placed against, in window coordinates: the
        // widget OpenMenuAnchored was given, or the point OpenMenu was (a
        // rectangle of no size). The menu opens anchorGap below it, or ends
        // anchorGap above it when it fits there and not below.
        Rect2Di anchorRect;
        int anchorGap = 0;
        MenuAnchorAlign anchorAlign = MenuAnchorAlign::Left;

        // Submenu management
        std::shared_ptr<UltraCanvasMenu> activeSubmenu;
        std::weak_ptr<UltraCanvasMenu> parentMenu;
        int parentItemIndex = -1;  // Index of the parent item that opened this submenu
        std::vector<std::shared_ptr<UltraCanvasMenu>> childMenus;

        // Scroll support for overflow menus
        std::shared_ptr<UltraCanvasScrollbar> menuScrollbar;
        int scrollOffsetPixels = 0;
        // Wheel notches glide the item list to their target instead of jumping
        // (see UltraCanvasSmoothScroll.h). Opening the menu, revealing an item
        // under the keyboard focus and the scrollbar's own callback all cancel
        // the glide and position the list directly.
        UltraCanvasSmoothScroll scrollAnim;
        int totalContentHeight = 0;
        int clampedMenuHeight = 0;
        bool needsScrollbar = false;

        // Opening fade (MenuStyle::enableAnimations). Progress runs 0 -> 1 over
        // style.animationDuration from OpenMenu(); 1 means fully shown. It is
        // the popup's opacity on the window. Each timer tick reads the clock,
        // so the fade follows real time however late a tick is.
        std::chrono::steady_clock::time_point animationStartTime;
        float animationProgress = 1.0f;
        TimerId animationTimerId = InvalidTimerId;

        // Events
    public:
        // ===== ACCESSIBILITY =====
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Menu; }

        std::function<void()> onMenuOpened;
        std::function<void()> onMenuClosed;
        std::function<void(int)> onItemSelected;
        std::function<void(int)> onItemHovered;

        // ===== CONSTRUCTORS =====
        UltraCanvasMenu(const std::string& identifier, float x, float y, float w, float h)
                : UltraCanvasUIElement(identifier, x, y, w, h) {
            style = MenuStyle::Default();
            ApplyThemeIfFollowing();
        }

        UltraCanvasMenu(const std::string& identifier, float w, float h)
                : UltraCanvasMenu(identifier, -1, -1, w, h) {}

        explicit UltraCanvasMenu(const std::string& identifier)
                : UltraCanvasMenu(identifier, -1, -1, -1, -1) {}

        virtual ~UltraCanvasMenu() {
            StopAnimation();   // its timer captures `this`
            CloseAllSubmenus();
        }

        // ===== CORE RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // Publishes the menu's content-driven desired size into the CSS engine's
        // measure cache. Runs on every layout pass, so the menu's size stays correct
        // when the window re-lays-out (e.g. when a submenu opens), instead of being
        // reset to a stale constructor size.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(MenuStyle::FromTheme(theme, GetStyle())); }

        // ===== MENU TYPE AND CONFIGURATION =====
        void SetMenuType(MenuType type);
        MenuType GetMenuType() const { return menuType; }

        void SetOrientation(MenuOrientation orient) {
            orientation = orient;
            InvalidateLayout();
        }

        MenuOrientation GetOrientation() const { return orientation; }

        void SetStyle(const MenuStyle& menuStyle) {
            StyleSetByHand();
            style = menuStyle;
            InvalidateLayout();
        }
        const MenuStyle& GetStyle() const { return style; }

        // ===== ITEM MANAGEMENT =====
        void AddItem(const MenuItemData& item);
        void InsertItem(int index, const MenuItemData& item);
        void RemoveItem(int index);
        void UpdateItem(int index, const MenuItemData& item);

        void Clear();

        std::vector<MenuItemData>& GetItems() { return items; }

        MenuItemData* GetItem(int index);

        // Opens the menu with its top-left corner at `pos` (window
        // coordinates) - where a context menu goes, at the pointer. When it
        // does not fit below `pos` it ends there instead, above it.
        void OpenMenu(const Point2Di& pos, UltraCanvasWindowBase& window, const PopupElementSettings& settings);

        // Opens the menu for a widget - a button, a chip, a field - whose
        // bounds in the window are `anchor`: `gap` pixels below it, or, when
        // it does not fit below and does above, ending `gap` pixels above it,
        // so it never covers the widget (as GTK's popovers and Windows'
        // TrackPopupMenuEx with an exclude rectangle place theirs). The menu
        // measures itself: the caller does not size it. `align` picks which
        // edges line up; a menu wider than the room to the window's right
        // edge is moved left to fit, as any menu is.
        void OpenMenuAnchored(const Rect2Di& anchor, UltraCanvasWindowBase& window,
                              const PopupElementSettings& settings, int gap = 2,
                              MenuAnchorAlign align = MenuAnchorAlign::Left);
        void CloseMenu();

        // ===== OPENED BY A KEY =====
        // Highlights the first entry that can be chosen, so Enter takes it
        // and the arrow keys go on from there: what a menu opened by a key
        // shows, while one opened by the mouse has nothing highlighted until
        // the pointer or an arrow key says so. Call it once the menu is open.
        void HighlightFirstItem();
        // The same for the menu on top in `window`, whoever opened it - an
        // element's own or one the host put up in answer to onContextMenu.
        // `subject` is what the menu is about, in window coordinates - a word,
        // the caret's line, a cell: a menu opened at a point of it that has no
        // room below then ends above it instead of covering it. False when no
        // menu is open.
        static bool HighlightFirstItemOf(UltraCanvasWindowBase& window, const Rect2Di& subject = Rect2Di());

        // The key that asks for a context menu: the context-menu key, or
        // Shift+F10 on a keyboard without one.
        static bool IsContextMenuKey(const UCEvent& event);
        // The right-click at `position` (in the element's own coordinates)
        // that such a key stands for, for a handler that takes right-clicks.
        static UCEvent ContextMenuEventAt(const UltraCanvasUIElement& element, const Point2Di& position);

        // The open menu is taller than the window can hold and scrolls (a menu
        // opened at a point first moves up to fit the window whole).
        bool HasScrollbar() const { return needsScrollbar; }

        // Embedded mode: for composite components (e.g. AutoComplete) that
        // manage their own overlay lifecycle but use Menu for rendering/events.
        // void ShowAsEmbedded(int x, int y);
        // void HideAsEmbedded();

//        bool IsMenuVisible() const {
//            return currentState == MenuState::Visible || currentState == MenuState::Opening;
//        }
//
//        MenuState GetMenuState() const { return currentState; }

        // ===== SUBMENU MANAGEMENT =====
        void OpenSubmenu(int itemIndex);
        void CloseActiveSubmenu();
        void CloseAllSubmenus();
        void CloseMenutree();

        // UPDATE: Fix for GetItemX method to properly calculate horizontal positions
        int GetItemX(int index) const;
        int GetItemY(int index) const;

        bool ContainsInWindow(const Point2Df& point) override;

        // The style's soft drop shadow, for a popup or submenu with
        // showShadow; none for a menubar.
        PopupShadow GetPopupShadow() const override;

    protected:
        void OnPopupClosed(ClosePopupReason reason) override;

    private:
        // ===== CALCULATION METHODS =====
        // Pure measurement: computes the menu's content-driven size from its
        // items/style (honoring an explicit menubar width + style min/max).
        // Returns the size instead of mutating finalBounds, so the CSS engine
        // owns sizing (Measure/Arrange model).
        Size2Df MeasureMenuContent(IRenderContext* ctx) const;

        // Clear the CSS `size` (folding any fixed width into style.minWidth) so a
        // vertical popup/submenu sizes to its content through MeasureOwnContent.
        void MakeContentSized();

        Rect2Di GetItemBounds(int index) const;

        int CalculateItemWidth(const MenuItemData& item) const;   // kept per entry (entryCaches)
        int MeasureItemWidth(const MenuItemData& item) const;     // the measure itself

        // The columns in front of the labels of a vertical menu: one for the
        // Checkbox / Radio indicators when any visible item has one, one for
        // icons when any has an icon. Every label starts after both, so the
        // labels line up down the menu whichever items carry what.
        struct LeadingColumns {
            bool check = false;
            bool icon = false;
        };
        LeadingColumns GetLeadingColumns() const;
        LeadingColumns leadingColumns;   // taken at the start of each Render()


        // ===== POSITIONING =====
        Point2Di GetPositionSubmenu(const UltraCanvasMenu& submenu, int itemIndex);
        // Opens the popup at `pos`, its anchor already recorded.
        void ShowPopupAt(const Point2Di& pos, UltraCanvasWindowBase& window, const PopupElementSettings& settings);

        // ===== RENDERING HELPERS =====
        void RenderItem(int index, const MenuItemData& item, IRenderContext* ctx);
        void RenderSeparator(const Rect2Di& bounds, IRenderContext* ctx);
        void RenderHeader(int index, const MenuItemData& item, const Rect2Di& bounds, IRenderContext* ctx);
        // A HeaderSwitch's switch, at the right end of its row, and its size.
        void RenderHeaderSwitch(int index, const MenuItemData& item, const Rect2Di& bounds, IRenderContext* ctx);
        Size2Di SwitchTrackSize(const MenuItemData& item, IRenderContext* ctx) const;
        void RenderCheckbox(const MenuItemData& item, const Point2Di& position, IRenderContext* ctx);
        void RenderSubmenuArrow(const Point2Di& position, IRenderContext* ctx);
        // An entry's icon in `rect`, tinted with `textColor` when the style's
        // iconTint says so (see MenuIconTint).
        void RenderIcon(UCImage& icon, const MenuItemData& item, const Rect2Dd& rect,
                        const Color& textColor, IRenderContext* ctx);
        // Top of the first row of a vertical menu, before scrolling: the
        // panel's border and its top padding.
        int GetContentTop() const { return style.borderWidth + style.paddingTop; }
        // Height of a row: separators have their own.
        int GetRowHeight(const MenuItemData& item) const {
            return item.type == MenuItemType::Separator ? style.separatorHeight : style.RowHeight();
        }

        // ===== UTILITY METHODS =====
        Color GetItemBackgroundColor(int index, const MenuItemData& item) const;

        int GetItemUnderPointer(const UCEvent& ev) const;

        // ===== SCROLL SUPPORT =====
        void CreateMenuScrollbar();
        void ClampMenuToWindow();
        void ClampMenuToWindowHorizontal();
        void EnsureActiveItemVisible();
        // Where the scrollbar of an overflowing menu runs, in the menu's own
        // coordinates.
        Rect2Di GetScrollbarBounds() const;
        // The pointer is on the scrollbar's side of the rows: over no row.
        bool IsOverScrollbar(const UCEvent& event) const;
        // `event` for the scrollbar, in its coordinates.
        UCEvent ForScrollbar(const UCEvent& event) const;
        // An open submenu is the topmost popup and gets every pointer event,
        // the ones over the menus it came from too. The menu of the tree under
        // the pointer, this one or the nearest it came from; none: nullptr.
        std::shared_ptr<UltraCanvasMenu> MenuUnderPointer(const UCEvent& event);
        // The menu whose row a click is on: the one under the pointer, but not
        // the menubar a drop-down hangs from, whose item is open already.
        std::shared_ptr<UltraCanvasMenu> MenuToClick(const UCEvent& event);
        // A press on the scrollbar of the menu under the pointer goes to it.
        bool PressScrollbarUnderPointer(const UCEvent& event);
        // The rows are about to move: the open submenu, which stands beside
        // its row, closes, and pointing at a row opens one again.
        void CloseSubmenuToScroll();

        // ===== EVENT HANDLERS =====
        bool HandleMouseMove(const UCEvent& event);
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);
        bool HandleMouseWheel(const UCEvent& event);

        // ===== KEYBOARD NAVIGATION =====
        // The arrow keys stop at `item`: it is shown and can be chosen.
        static bool IsNavigable(const MenuItemData& item) {
            return item.visible && item.enabled && item.type != MenuItemType::Separator &&
                   (item.type != MenuItemType::Header || item.HasSwitch());
        }
        void NavigateUp();
        void NavigateDown();
        void NavigateLeft() {
            // For horizontal menus
            NavigateUp();
        }
        void NavigateRight() {
            // For horizontal menus
            NavigateDown();
        }

        void OpenSubmenuFromKeyboard();

        void CloseSubmenu();

        // ===== ITEM EXECUTION =====
        void ExecuteItem(int index);

        // ===== ANIMATION =====
        void BindScrollAnimator();
        void StartAnimation();
        void UpdateAnimation();
        // Hands animationProgress to the window as this popup's opacity.
        void ApplyAnimationOpacity();
        void StopAnimation();
    };

// Rest of the file remains the same (factory functions, builder pattern, etc.)
// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasMenu> CreateMenu(
            const std::string& identifier, float x, float y, float w, float h) {
        return UltraCanvasUIElementFactory::Create<UltraCanvasMenu>(
                identifier, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasMenu> CreateMenuBar(
            const std::string& identifier, float x, float y, float w) {
        auto menu = CreateMenu(identifier, x, y, w, 32);
        menu->SetMenuType(MenuType::Menubar);
        return menu;
    }

    inline std::shared_ptr<UltraCanvasMenu> CreateMenuBar(
            const std::string& identifier) {
        auto menu = CreateMenu(identifier, -1, -1, -1, 32);
        menu->SetMenuType(MenuType::Menubar);
        return menu;
    }

// ===== BUILDER PATTERN =====
    class MenuBuilder {
    private:
        std::shared_ptr<UltraCanvasMenu> menu;

    public:
        MenuBuilder(const std::string& identifier, float x, float y, float w = 150, float h = 100) {
            menu = CreateMenu(identifier, x, y, w, h);
        }

        MenuBuilder& SetType(MenuType type) {
            menu->SetMenuType(type);
            return *this;
        }

        MenuBuilder& SetStyle(const MenuStyle& style) {
            menu->SetStyle(style);
            return *this;
        }

        MenuBuilder& AddItem(const MenuItemData& item) {
            menu->AddItem(item);
            return *this;
        }

        MenuBuilder& AddAction(const std::string& label, std::function<void()> callback) {
            menu->AddItem(MenuItemData::Action(label, callback));
            return *this;
        }

        MenuBuilder& AddAction(const std::string& label, const std::string& shortcut, std::function<void()> callback) {
            auto item = MenuItemData::Action(label, callback);
            item.shortcut = shortcut;
            menu->AddItem(item);
            return *this;
        }

        MenuBuilder& AddSeparator() {
            menu->AddItem(MenuItemData::Separator());
            return *this;
        }

        MenuBuilder& AddHeader(const std::string& label) {
            menu->AddItem(MenuItemData::Header(label));
            return *this;
        }

        MenuBuilder& AddCheckbox(const std::string& label, bool checked, std::function<void(bool)> callback) {
            menu->AddItem(MenuItemData::Checkbox(label, checked, callback));
            return *this;
        }

        MenuBuilder& AddSubmenu(const std::string& label, const std::vector<MenuItemData>& items) {
            menu->AddItem(MenuItemData::Submenu(label, items));
            return *this;
        }

        MenuBuilder& AddSubmenu(const std::string& label, std::function<std::vector<MenuItemData>()> provider) {
            menu->AddItem(MenuItemData::Submenu(label, std::move(provider)));
            return *this;
        }

        std::shared_ptr<UltraCanvasMenu> Build() {
            return menu;
        }
    };

// ===== STYLE FACTORY IMPLEMENTATIONS =====
    // The look current desktops share for context and drop-down menus -
    // Windows 11 (WinUI MenuFlyout), macOS and GNOME (libadwaita popover
    // menus): a rounded panel lifted off the window by a soft shadow, a thin
    // low-contrast border, a few pixels of padding inside it, rows whose
    // highlight is a rounded rectangle inset from the panel's edges in a
    // neutral shade, shortcuts in a muted secondary colour and separators as
    // faint hairlines. The corners and the height of a row are the theme's
    // (ThemeRadius, UltraCanvasTheme::RowHeight), 4 px the padding and inset.
    inline MenuStyle MenuStyle::Default() {
        MenuStyle style;
        style.backgroundColor = Color(249, 249, 249, 255);
        style.borderColor = Color(0, 0, 0, 36);
        style.textColor = Color(26, 26, 26, 255);
        style.hoverColor = Color(0, 0, 0, 15);
        style.hoverTextColor = Color(26, 26, 26, 255);
        style.pressedColor = Color(0, 0, 0, 10);
        style.disabledTextColor = Color(160, 160, 160, 255);
        style.shortcutColor = Color(110, 110, 110, 255);
        style.separatorColor = Color(0, 0, 0, 24);
        style.headerTextColor = Color(64, 64, 64, 255);
        style.headerBackgroundColor = Color(0, 0, 0, 22);

        style.paddingTop = 4;
        style.paddingBottom = 4;
        style.paddingLeft = 10;
        style.paddingRight = 12;
        style.itemInset = 4;

        style.iconSize = 16;
        style.iconSpacing = 10;
        style.shortcutSpacing = 24;
        // The separator row holds a 1px line centred in it, so it needs a few
        // pixels of its own: at separatorHeight = 1 the line sits flush against
        // the neighbouring items and reads as a hairline rather than a divider.
        style.separatorHeight = 9;
        style.borderWidth = 1;
        style.font.fontSize = 11.0f;

        style.showShadow = true;
        style.shadowColor = Color(0, 0, 0, 64);
        style.shadowOffset = Point2Di(0, 6);
        style.shadowBlur = 18;
        style.enableAnimations = false;
        style.animationDuration = 0.2f;

        return style;
    }

    inline MenuStyle MenuStyle::Dark() {
        // Built on Default() so the themes differ in colour only: starting from a
        // bare MenuStyle gave the dark menu its own item height, padding, corner
        // radius, shadow and separator height, and the same menu changed shape
        // when it changed theme. A light hairline outlines the panel, which a
        // dark border would lose against a dark window.
        MenuStyle style = Default();
        style.backgroundColor = Color(44, 44, 44, 255);
        style.borderColor = Color(255, 255, 255, 28);
        style.textColor = Colors::White;
        style.hoverTextColor = Colors::White;
        style.hoverColor = Color(255, 255, 255, 22);
        style.pressedColor = Color(255, 255, 255, 14);
        style.disabledTextColor = Color(120, 120, 120, 255);
        style.shortcutColor = Color(190, 190, 190, 255);
        style.separatorColor = Color(255, 255, 255, 26);
        style.headerTextColor = Color(190, 190, 190, 255);
        style.headerBackgroundColor = Color(0, 0, 0, 70);
        style.shadowColor = Color(0, 0, 0, 110);
        // A grey icon drawn for a light menu would vanish on this one: the
        // default iconTint (Symbolic) draws it in the light text colour,
        // and leaves a coloured icon - an application's - its colours.
        return style;
    }

    inline MenuStyle MenuStyle::Flat() {
        // No panel decoration - no border, square corners, no shadow - on
        // white; the rows keep Default()'s rounded, inset highlight.
        MenuStyle style = Default();
        style.backgroundColor = Colors::White;
        style.borderWidth = 0;
        style.borderRadius = 0;
        style.showShadow = false;
        style.hoverColor = Color(0, 0, 0, 12);
        return style;
    }

// ===== MENU ITEM FACTORY IMPLEMENTATIONS =====
    inline MenuItemData MenuItemData::Action(const std::string& label, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Action(const std::string& label, const std::string& iconPath, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.iconPath = iconPath;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Action(const std::string& label, const FontStyle& font, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.font = font;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Action(const std::string& label, const std::string& iconPath, const FontStyle& font, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.iconPath = iconPath;
        item.font = font;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::ActionWithShortcut(const std::string& label, const std::string& shortcut, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.shortcut = shortcut;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::ActionWithShortcut(const std::string& label, const std::string& shortcut, const std::string& iconPath, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.shortcut = shortcut;
        item.iconPath = iconPath;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::ActionWithShortcut(const std::string& label, const std::string& shortcut, const FontStyle& font, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.shortcut = shortcut;
        item.font = font;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::ActionWithShortcut(const std::string& label, const std::string& shortcut, const std::string& iconPath, const FontStyle& font, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Action;
        item.label = label;
        item.shortcut = shortcut;
        item.iconPath = iconPath;
        item.font = font;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Separator() {
        MenuItemData item;
        item.type = MenuItemType::Separator;
        return item;
    }

    inline MenuItemData MenuItemData::Header(const std::string& label) {
        MenuItemData item;
        item.type = MenuItemType::Header;
        item.label = label;
        item.enabled = false;
        return item;
    }

    inline MenuItemData MenuItemData::HeaderSwitch(const std::string& label, bool on, std::function<void(bool)> callback,
                                                   const std::string& onText, const std::string& offText) {
        MenuItemData item;
        item.type = MenuItemType::Header;
        item.label = label;
        item.checked = on;
        item.onToggle = std::move(callback);
        item.switchOnText = onText;
        item.switchOffText = offText;
        return item;
    }

    inline MenuItemData MenuItemData::Checkbox(const std::string& label, bool checked, std::function<void(bool)> callback) {
        MenuItemData item;
        item.type = MenuItemType::Checkbox;
        item.label = label;
        item.checked = checked;
        item.onToggle = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Checkbox(const std::string& label, bool checked, const FontStyle& font, std::function<void(bool)> callback) {
        MenuItemData item;
        item.type = MenuItemType::Checkbox;
        item.label = label;
        item.checked = checked;
        item.font = font;
        item.onToggle = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Radio(const std::string& label, int group, bool checked, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Radio;
        item.label = label;
        item.checked = checked;
        item.radioGroup = group;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Radio(const std::string& label, int group, bool checked, const FontStyle& font, std::function<void()> callback) {
        MenuItemData item;
        item.type = MenuItemType::Radio;
        item.label = label;
        item.checked = checked;
        item.radioGroup = group;
        item.font = font;
        item.onClick = callback;
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const std::vector<MenuItemData>& items) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.subItems = items;
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const std::string& iconPath, const std::vector<MenuItemData>& items) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.iconPath = iconPath;
        item.subItems = items;
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const FontStyle& font, const std::vector<MenuItemData>& items) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.font = font;
        item.subItems = items;
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const std::string& iconPath, const FontStyle& font, const std::vector<MenuItemData>& items) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.iconPath = iconPath;
        item.font = font;
        item.subItems = items;
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, std::function<std::vector<MenuItemData>()> provider) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.subItemsProvider = std::move(provider);
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const std::string& iconPath, std::function<std::vector<MenuItemData>()> provider) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.iconPath = iconPath;
        item.subItemsProvider = std::move(provider);
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const FontStyle& font, std::function<std::vector<MenuItemData>()> provider) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.font = font;
        item.subItemsProvider = std::move(provider);
        return item;
    }

    inline MenuItemData MenuItemData::Submenu(const std::string& label, const std::string& iconPath, const FontStyle& font, std::function<std::vector<MenuItemData>()> provider) {
        MenuItemData item;
        item.type = MenuItemType::Submenu;
        item.label = label;
        item.iconPath = iconPath;
        item.font = font;
        item.subItemsProvider = std::move(provider);
        return item;
    }

} // namespace UltraCanvas

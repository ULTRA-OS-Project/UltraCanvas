// include/UltraCanvasBreadcrumb.h
// Hierarchical breadcrumb navigation control with overflow handling and per-item dropdowns
// Version: 1.11.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.10.0 - BreadcrumbItem::contextMenuProvider: a right-click menu;
//                  FolderBreadcrumbOptions::folderMenu: that menu for a folder;
//                  FolderPathMenu: Open folder - with a file selected - and Copy path, ready made
// Version: 1.9.1 - FolderBreadcrumbOptions::computerLabel empty by default: "Computer" in the
//                  language shown
// Version: 1.9.0 - BreadcrumbStyle::FromTheme, ApplyTheme: the breadcrumb follows the theme; a SetStyle by hand
//                  stops the following
// Version: 1.8.0 - FolderBreadcrumbOptions::driveLabel: what a drive is called on the
//                  strip ("My Passport Ultra (D:)" for "D:")
// Version: 1.7.0 - drop-downs open anchored to their crumb (SlotRectInWindow)
// Version: 1.6.1
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_BREADCRUMB_H
#define ULTRACANVAS_BREADCRUMB_H

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasImage.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>

namespace UltraCanvas {

// ===== SEPARATOR STYLES =====
    enum class BreadcrumbSeparatorStyle {
        Chevron,        // Drawn ">" shape (vector path)
        ChevronDouble,  // Drawn ">>" shape (vector path)
        Slash,          // Text "/"
        BackSlash,      // Text "\\"
        GreaterThan,    // Text ">"
        Arrow,          // Text "->"
        Bullet,         // Text "*"
        Pipe,           // Text "|"
        Dot,            // Text "."
        NoSeparator,    // No separator drawn between items
        CustomText,     // Use customSeparatorText from style
        CustomIcon      // Use customSeparatorIcon from style
    };

// ===== OVERFLOW MODES =====
    enum class BreadcrumbOverflowMode {
        Clip,           // No overflow handling, clip whatever doesn't fit
        Collapse,       // Collapse middle items into a "..." menu
        Ellipsize,      // Ellipsize individual item texts
        ShrinkText      // Reduce per-item maxTextWidth until everything fits
    };

// ===== ITEM RENDER STYLE =====
    enum class BreadcrumbItemStyle {
        Plain,          // Text only (default), background only on hover/press
        Pill,           // Each item drawn with rounded background
        Underline,      // Text with hover underline
        Tab,            // Tab-like with bottom border
        Arrow,          // Interlocking right-pointing arrow/chevron segments ("steps")
        Parallelogram   // Interlocking slanted (skewed) segments
    };

// ===== LEVEL INDICATOR =====
// Optional leading badge that shows each item's level number (1-based).
    enum class BreadcrumbLevelIndicatorBackground {
        NoBackground,   // Number only, no background fill (named to avoid X11's `None` macro)
        Round,          // Number inside a filled circle
        Rectangle       // Number inside a filled rounded rectangle
    };

// ===== BREADCRUMB ITEM =====
    struct BreadcrumbItem {
        std::string id;                                 // Optional unique identifier
        std::string text;                               // Display text
        std::shared_ptr<UCImage> icon;                  // Optional leading icon
        std::string tooltip;                            // Tooltip text
        bool clickable = true;                          // Whether this item responds to clicks
        bool hasDropdown = false;                       // Show dropdown chevron next to item
        std::vector<MenuItemData> dropdownItems;        // Items shown when dropdown is opened
        std::function<std::vector<MenuItemData>()> dropdownItemsProvider; // Lazy provider
        // Cheap "does this dropdown have anything in it?" probe for a lazily
        // filled dropdown. When it answers false the item shows no chevron and
        // reserves no dropdown click area — an empty list gets no control at
        // all. Asked once per item and cached (see RefreshDropdownAvailability),
        // so it must be much cheaper than dropdownItemsProvider: it only has to
        // find the *first* entry, not build them all.
        std::function<bool()> dropdownAvailableProvider;
        // Sort the dropdown entries by label (case-insensitive) before showing
        // them. Off by default: a hand-written menu is usually already in the
        // order its author meant. Lists gathered from elsewhere — the folders
        // of a directory, the mounted drives — set it.
        bool sortDropdownItems = false;
        std::function<void()> onClick;                  // Per-item click callback
        // What a right-click on the item opens at the pointer, asked for as it
        // opens. Unset, or an empty answer: no menu. A right-click on the strip
        // beside the items, or on the overflow "...", opens the current item's.
        std::function<std::vector<MenuItemData>()> contextMenuProvider;
        void* userData = nullptr;                       // Arbitrary user data

        // Cached answer of dropdownAvailableProvider: -1 unknown, 0 empty,
        // 1 has entries. Mutable because layout only ever reads an item.
        mutable int cachedDropdownAvailability = -1;

        BreadcrumbItem() = default;
        BreadcrumbItem(const std::string& itemText) : text(itemText) {}
        BreadcrumbItem(const std::string& itemText, std::function<void()> callback)
                : text(itemText), onClick(std::move(callback)) {}
        BreadcrumbItem(const std::string& itemId, const std::string& itemText)
                : id(itemId), text(itemText) {}

        static BreadcrumbItem WithIcon(const std::string& itemText, const std::string& iconPath) {
            BreadcrumbItem item(itemText);
            if (!iconPath.empty()) item.icon = UCImage::Get(iconPath);
            return item;
        }

        static BreadcrumbItem IconOnly(const std::string& iconPath, const std::string& itemTooltip = "") {
            BreadcrumbItem item;
            if (!iconPath.empty()) item.icon = UCImage::Get(iconPath);
            item.tooltip = itemTooltip;
            return item;
        }

        static BreadcrumbItem WithDropdown(const std::string& itemText,
                                           const std::vector<MenuItemData>& items) {
            BreadcrumbItem item(itemText);
            item.hasDropdown = true;
            item.dropdownItems = items;
            return item;
        }
    };

// ===== STYLE =====
    struct BreadcrumbStyle {
        // Background of the whole breadcrumb strip
        Color backgroundColor = Colors::Transparent;
        Color borderColor = Colors::Transparent;
        float borderWidth = 0.0f;
        float cornerRadius = 0.0f;

        // Item text colors per state
        Color itemTextColor = Color(80, 80, 80, 255);
        Color itemHoverTextColor = Color(0, 90, 180, 255);
        Color itemPressedTextColor = Color(0, 60, 130, 255);
        Color disabledItemTextColor = Color(160, 160, 160, 255);

        // Current (last) item — usually emphasized, often non-clickable
        Color currentItemTextColor = Color(20, 20, 20, 255);
        bool currentItemBold = true;
        bool currentItemClickable = false;

        // Item background per state (used by Pill / Tab item styles, and on hover)
        Color itemBackgroundColor = Colors::Transparent;
        Color itemHoverBackgroundColor = Color(225, 235, 245, 255);
        Color itemPressedBackgroundColor = Color(200, 220, 240, 255);
        Color currentItemBackgroundColor = Color(235, 240, 245, 255);
        // Hover / press feedback for the *current* item. Transparent (the
        // default) means "derive it from currentItemBackgroundColor" by tinting
        // that colour towards the opposite end of the luminance scale. The
        // generic hover colours are cut for the muted resting background, so
        // handing them the current item — which usually carries a saturated
        // fill and a white label — used to leave the label unreadable.
        Color currentItemHoverBackgroundColor = Colors::Transparent;
        Color currentItemPressedBackgroundColor = Colors::Transparent;
        // Readability guard. When an item's label ends up on an opaque
        // background it cannot be read against, the label falls back to black
        // or white — whichever the background allows. The threshold is a
        // contrast ratio (WCAG, 1..21); 0 switches the guard off. It sits well
        // below the WCAG AA text minimum (4.5) on purpose: it is there to catch
        // colour pairs that are effectively invisible, not to overrule a
        // deliberate low-contrast palette.
        float minTextContrastRatio = 2.2f;

        // Separator
        BreadcrumbSeparatorStyle separatorStyle = BreadcrumbSeparatorStyle::Chevron;
        Color separatorColor = Color(140, 140, 140, 255);
        float separatorThickness = 1.5f;        // For drawn chevron
        int separatorSize = 6;                  // Width of the drawn chevron
        std::string customSeparatorText = ">";  // Used when separatorStyle == CustomText
        std::shared_ptr<UCImage> customSeparatorIcon;
        int separatorSpacing = 6;               // Horizontal padding around separator

        // Item layout
        BreadcrumbItemStyle itemStyle = BreadcrumbItemStyle::Plain;
        int itemPaddingHorizontal = 6;
        int itemPaddingVertical = 3;
        int itemCornerRadius = static_cast<int>(ThemeRadius::Mark);
        int arrowSize = 10;                     // Depth of the arrow tip / slant (Arrow & Parallelogram styles)

        // Level indicator (leading numbered badge, e.g. step "1", "2", ...)
        bool showLevelIndicator = false;
        BreadcrumbLevelIndicatorBackground levelIndicatorBackground = BreadcrumbLevelIndicatorBackground::Round;
        bool levelIndicatorBorder = false;      // Outline the indicator background
        int levelIndicatorSize = 20;            // Diameter / box size in pixels
        Color levelIndicatorColor = Color(0, 120, 215, 255);        // Background fill
        Color levelIndicatorTextColor = Colors::White;              // Number color
        Color levelIndicatorBorderColor = Color(255, 255, 255, 255);
        float levelIndicatorBorderWidth = 2.0f;
        int iconSize = 16;
        int iconTextSpacing = 4;
        int dropdownChevronSize = 6;
        int dropdownChevronSpacing = 4;
        // The chevron glyph is a 6px mark — far too small to aim at. What
        // actually opens the dropdown is a full-height zone at the trailing end
        // of the item: the chevron, the gap in front of it and the item's
        // trailing padding, widened to at least this many pixels (and, in the
        // Arrow / Parallelogram styles, extended over the tip drawn past the
        // segment's right edge, so the whole arrow head is clickable).
        // The zone never eats more than the trailing half of an item.
        int dropdownHitAreaMinWidth = 24;
        bool underlineOnHover = false;          // For Plain style only
        bool underlineCurrent = false;

        // Font
        FontStyle fontStyle;

        // Mouse cursor. `dropdownCursor` marks the parts that open a menu
        // rather than navigate — an item's dropdown chevron and the whole
        // overflow ("...") item — the same cursor the dropdown widget's
        // button uses; `itemCursor` covers the rest of the strip.
        UCMouseCursor itemCursor = UCMouseCursor::Hand;
        UCMouseCursor dropdownCursor = UCMouseCursor::ContextMenu;

        // Overflow
        BreadcrumbOverflowMode overflowMode = BreadcrumbOverflowMode::Collapse;
        std::string overflowEllipsisText = "...";
        int minVisibleAfterCollapse = 1;        // Always keep at least N trailing items visible
        bool keepFirstItemOnCollapse = true;    // Always keep first item (root) visible
        int maxItemTextWidth = 200;             // 0 = no per-item limit

        // ===== PRESETS =====
        static BreadcrumbStyle Default();
        static BreadcrumbStyle Compact();
        static BreadcrumbStyle Pills();
        // The theme's roles over a base's own shape (the item and separator
        // styles, paddings, sizes, flags) and its fills: a filled strip
        // takes the panel with a hairline, a transparent one stays so; the
        // items in muted ink, the accent hovered, ink for the current one on
        // the soft accent when it is filled, the hover and pressed fills,
        // faint ink disabled and for the separator; the level badge in the
        // accent with text on it; the interface font at the body size
        static BreadcrumbStyle FromTheme(const UltraCanvasTheme& theme, const BreadcrumbStyle& base);
        static BreadcrumbStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, Default()); }
        static BreadcrumbStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
        static BreadcrumbStyle FileExplorer();
        static BreadcrumbStyle WebDocs();
        static BreadcrumbStyle Arrow();
        static BreadcrumbStyle Parallelogram();
        static BreadcrumbStyle Steps();        // Arrow segments + round numbered indicators
    };

    class UltraCanvasBreadcrumb;

// ===== FOLDER PATH MECHANISM (shared by the Filer and the Media Viewer) =====
// The drive roots / mounted volumes offered by the leading "Computer" node: the
// mounted drive letters on Windows (read from the mount table, so no drive is
// touched), "/" plus the entries of /media, /mnt and /Volumes elsewhere.
    std::vector<std::string> ListDriveRoots();

    // Every dropdown below - the drives under "Computer" as much as the
    // sub-folders under a path segment - is filled when it opens, so building
    // the strip can be redone on each navigation without delaying it. All a
    // segment asks the filesystem while it is laid out is whether it holds a
    // first sub-folder at all: a segment with nothing under it shows no
    // dropdown chevron rather than opening an empty menu.
    struct FolderBreadcrumbOptions {
        // Leading node listing every drive / mounted volume in its dropdown.
        bool showComputerItem = true;
        // Empty: "Computer" in the language shown.
        std::string computerLabel;
        // Per-segment dropdown listing the folders inside that segment, so the
        // path can be extended one level straight from the strip.
        bool subFolderDropdowns = true;
        // What a click on the "Computer" node itself does. Unset, it
        // navigates to the drive root of the shown path; a file manager with
        // a page of its own for the machine (UltraFiler's Computer page)
        // opens that instead. The node's dropdown lists the drives either way.
        std::function<void()> onComputerClick;
        // What a drive or mounted volume is called on the strip - its own node
        // and its entry in the "Computer" node's list - given its root ("D:\\",
        // "/media/bob/USB STICK"). Unset, or an empty answer, keeps the
        // default: the drive letter on Windows, the root path elsewhere. A
        // file manager that has read the volumes' own names answers with
        // "My Passport Ultra (D:)". Called on the UI thread as the strip is
        // built and as the list opens, so it must answer from what is already
        // known, not by asking the disk.
        std::function<std::string(const std::string& root)> driveLabel;
        // The right-click menu of a node, given the folder a click on it goes
        // to: FolderPathMenu below, or a host's own. Unset: no menu. A "Computer" node
        // with an onComputerClick of its own has none: it is no folder.
        std::function<std::vector<MenuItemData>(const std::string& folder)> folderMenu;
    };

// Rebuilds `crumb` as the path of `folderPath`: an optional "Computer" node,
// the drive / root node, then one node per path segment. Clicking any node —
// or picking an entry from a dropdown — calls `onNavigate` with that folder.
    void BuildFolderBreadcrumb(UltraCanvasBreadcrumb* crumb,
                               const std::string& folderPath,
                               std::function<void(const std::string&)> onNavigate,
                               const FolderBreadcrumbOptions& options = FolderBreadcrumbOptions());

// The right-click menu of a folder on a path strip, for
// FolderBreadcrumbOptions::folderMenu: "Open folder", in the system's file
// manager - left out where there is none (the browser, Android, iOS) - and
// "Copy path". `crumb` is the strip the menu opens on; a folder that cannot
// be opened says why over its window. `selectedFile` is a file in `folder`
// the file manager shows selected (FileAssociations::ShowInFileManager),
// empty for none.
    std::vector<MenuItemData> FolderPathMenu(const std::string& folder, UltraCanvasBreadcrumb* crumb,
                                             const std::string& selectedFile = {});

// ===== MAIN BREADCRUMB CLASS =====
    class UltraCanvasBreadcrumb : public UltraCanvasUIElement {
    public:
        // ===== EVENTS =====
        // Fired when a (non-current) item is clicked. index is the item index in the path.
        std::function<void(int index, const BreadcrumbItem& item)> onItemClicked;
        // Fired when the dropdown chevron of an item is clicked.
        std::function<void(int index, const BreadcrumbItem& item)> onItemDropdown;
        // Fired when the overflow ("...") menu is opened.
        std::function<void()> onOverflowOpened;
        // Fired when the path changes via SetPath / Add / Remove / Clear.
        std::function<void()> onPathChanged;

        // ===== CONSTRUCTORS =====
        UltraCanvasBreadcrumb(const std::string& identifier,
                              float x, float y, float w, float h);

        UltraCanvasBreadcrumb(const std::string& identifier,
                              float w, float h)
              : UltraCanvasBreadcrumb(identifier, -1, -1, w, h) {};

        explicit UltraCanvasBreadcrumb(const std::string& identifier = "")
                : UltraCanvasBreadcrumb(identifier, -1, -1, -1, -1) {};

        // Closes a still-open dropdown so it cannot outlive the breadcrumb:
        // the window holds the popup menu alive as one of its children.
        ~UltraCanvasBreadcrumb() override;

        // ===== ITEM MANAGEMENT =====
        void AddItem(const BreadcrumbItem& item);
        void AddItem(const std::string& text);
        void AddItem(const std::string& text, std::function<void()> onClick);
        void InsertItem(int index, const BreadcrumbItem& item);
        bool RemoveItem(int index);
        bool RemoveItemById(const std::string& id);
        // Removes items after `index` (exclusive). Useful when navigating up.
        void RemoveItemsAfter(int index);
        void Clear();

        size_t GetItemCount() const { return items.size(); }
        bool IsEmpty() const { return items.empty(); }
        BreadcrumbItem* GetItem(int index);
        const BreadcrumbItem* GetItem(int index) const;
        BreadcrumbItem* GetItemById(const std::string& id);
        int GetItemIndexById(const std::string& id) const;
        const std::vector<BreadcrumbItem>& GetItems() const { return items; }

        // ===== PATH HELPERS =====
        // Splits a path by separator and creates one item per segment.
        // Empty leading/trailing segments are skipped.
        void SetPath(const std::string& path, char separator = '/');
        // Returns reconstructed path joining item texts with `separator`.
        std::string GetPath(char separator = '/') const;
        // Replaces the entire item list.
        void SetItems(std::vector<BreadcrumbItem> newItems);

        // ===== DROPDOWNS =====
        // Only one menu (an item's sibling list, the overflow "..." menu or a
        // right-click menu) is ever open at a time: opening one closes whichever
        // was open before, and clicking the same chevron again toggles it shut.
        bool IsDropdownOpen() const;
        // Index of the item whose dropdown is open, -1 when none is open or the
        // open menu is the overflow menu or a right-click menu.
        int GetOpenDropdownItemIndex() const;
        void CloseDropdown();
        // Does this item currently show a dropdown control? False for an item
        // whose list is known to be empty — no chevron, no click area, nothing
        // to open (see BreadcrumbItem::dropdownAvailableProvider).
        bool ItemShowsDropdown(const BreadcrumbItem& item) const;
        // Forgets every cached dropdownAvailableProvider answer and relays out,
        // so chevrons appear/disappear after the thing they list has changed
        // (a folder gained its first sub-folder, a drive was mounted).
        void RefreshDropdownAvailability();

        // ===== CURRENT ITEM (the "leaf" / active position) =====
        // By default the current item is the last one. SetCurrentIndex lets a
        // caller mark a different item as current — items after it remain
        // visible but rendered as non-current style.
        void SetCurrentIndex(int index);
        int GetCurrentIndex() const;

        // ===== STYLE =====
        void SetStyle(const BreadcrumbStyle& newStyle);
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(BreadcrumbStyle::FromTheme(theme, style)); }
        const BreadcrumbStyle& GetStyle() const { return style; }
        BreadcrumbStyle& GetStyle() { return style; }

        void SetSeparatorStyle(BreadcrumbSeparatorStyle s);
        void SetCustomSeparatorText(const std::string& text);
        void SetCustomSeparatorIcon(const std::string& iconPath);
        void SetItemStyle(BreadcrumbItemStyle s);
        void SetOverflowMode(BreadcrumbOverflowMode mode);
        void SetFont(const std::string& family, float size, FontWeight weight = FontWeight::Normal);
        void SetMaxItemTextWidth(int maxWidth);

        // ===== OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        bool AcceptsFocus() const override { return false; }

        // ===== LAYOUT (CSS Measure/Arrange) =====
        // Content box = size to render all items uncollapsed (Button pattern).
        // Arrange runs RecalculateLayout (incl. overflow handling) against finalBounds.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

    protected:
        // ===== INTERNAL TYPES =====
        struct ItemSlot {
            int itemIndex = -1;           // -1 means this is the overflow placeholder
            Rect2Di rect;                 // Slot rect (whole clickable item box)
            Rect2Di indicatorRect;        // Level-indicator badge (empty if disabled)
            Rect2Di iconRect;
            Rect2Di textRect;
            Rect2Di dropdownRect;         // Chevron glyph box (empty if no dropdown)
            Rect2Di dropdownHitRect;      // Zone that opens the dropdown: top to bottom of the strip
            std::string displayText;      // Original item text (kept for overflow menu / debugging)
            Size2Dd textSize;             // Cached logical size from textLayout
            std::unique_ptr<ITextLayout> textLayout;
            bool isOverflow = false;
            bool isCurrent = false;

            ItemSlot() = default;
            ItemSlot(ItemSlot&&) noexcept = default;
            ItemSlot& operator=(ItemSlot&&) noexcept = default;
            ItemSlot(const ItemSlot&) = delete;
            ItemSlot& operator=(const ItemSlot&) = delete;
        };

        // ===== STATE =====
        std::vector<BreadcrumbItem> items;
        BreadcrumbStyle style;

        // Overridden current-index. -1 means "use last".
        int explicitCurrentIndex = -1;

        // Hover/press tracking
        int hoveredSlotIdx = -1;
        bool hoveredOnDropdown = false;
        int pressedSlotIdx = -1;
        bool pressedOnDropdown = false;

        // Layout cache — recomputed when geometry is dirty.
        std::vector<ItemSlot> slots;
        std::vector<int> overflowItemIndices; // Indices of items collapsed into "..."
        std::unique_ptr<ITextLayout> separatorLayout; // For text-based separators
        int separatorWidth = 0;               // Cached separator width
        int separatorHeight = 0;
        int rowHeight = 0;
        bool layoutDirty = true;

        // Active dropdown menu (kept alive while shown). At most one is open at
        // a time — the window stacks popups (submenus rely on it) and never
        // dismisses one because another opened, and a click on the breadcrumb
        // is a click on the popup's owner, so it isn't a click-outside either.
        // Both mean the previous menu has to be closed here.
        std::shared_ptr<UltraCanvasMenu> activePopupMenu;
        // Which menu activePopupMenu is: the item index for an item dropdown,
        // kOverflowDropdown for the overflow ("...") menu, kContextMenu for a
        // right-click menu, kNoDropdown for none.
        static constexpr int kNoDropdown = -1;
        static constexpr int kOverflowDropdown = -2;
        static constexpr int kContextMenu = -3;
        int activeDropdownItem = kNoDropdown;

        // ===== HELPERS =====
        int ResolvedCurrentIndex() const;
        void RecalculateLayout(IRenderContext* ctx);
        // Natural content size (all items uncollapsed), excluding padding/border.
        Size2Df MeasureContentSize(IRenderContext* ctx) const;
        // Narrowest renderable content width once Collapse has hidden everything
        // it may (0 for the other overflow modes, which keep every item).
        float MeasureCollapsedContentWidth(IRenderContext* ctx) const;
        std::unique_ptr<ITextLayout> BuildItemLayout(IRenderContext* ctx, const std::string& text,
                                                    bool bold, int maxWidth) const;
        int ComputeItemSlotWidth(const BreadcrumbItem& item, const Size2Dd& textSize,
                                 bool includeDropdown) const;
        int MeasureSeparator(IRenderContext* ctx);
        // Full-height click zone at the trailing end of a slot, covering the
        // chevron and — in the segment styles — the arrow tip past its right
        // edge. `tipExtra` is that overhang, 0 for every other item style;
        // `maxRight` is the clipped right edge of the content area. "Full
        // height" is the whole breadcrumb, padding and border included.
        Rect2Di ComputeDropdownHitRect(const Rect2Di& slotRect, const Rect2Di& chevronRect,
                                       int tipExtra, int maxRight) const;
        // `rect` stretched to the top and bottom of the element's bounds.
        Rect2Di FullHeightBand(const Rect2Di& rect) const;

        // Hit testing (returns slot index or -1).
        int HitTest(const Point2Di& localPoint, bool& onDropdown) const;
        // Picks style.dropdownCursor / style.itemCursor for what the pointer is
        // over. While the pointer is inside the strip (pointerInside) the new
        // shape is pushed to the window immediately instead of waiting for the
        // next mouse event.
        void ApplyHoverCursor(int slotIdx, bool onDropdown, bool pointerInside);

        // Rendering.
        void RenderBackground(IRenderContext* ctx);
        void RenderSlot(IRenderContext* ctx, const ItemSlot& slot, int slotIdx);
        // Fills an interlocking arrow/chevron segment for the Arrow item style.
        // leftNotch carves a matching concave wedge on the left; rightTip extends a
        // pointed wedge past the right edge so it nests into the next item's notch.
        void RenderArrowBackground(IRenderContext* ctx, const Rect2Di& rect,
                                   bool leftNotch, bool rightTip, const Color& fillColor);
        // Fills a slanted segment for the Parallelogram item style. leftSlant/rightSlant
        // pick which edges are skewed (outer edges of the first/last item stay vertical).
        void RenderParallelogramBackground(IRenderContext* ctx, const Rect2Di& rect,
                                           bool leftSlant, bool rightSlant, const Color& fillColor);
        // Draws the leading numbered level badge for an item slot.
        void RenderLevelIndicator(IRenderContext* ctx, const ItemSlot& slot);
        void RenderSeparator(IRenderContext* ctx, int x, int centerY);
        void RenderDropdownChevron(IRenderContext* ctx, const Rect2Di& rect, const Color& color);

        void OpenDropdownForSlot(int slotIdx);
        void OpenOverflowMenu(int slotIdx);
        // The right-click menu for a slot (-1: beside the items); false where
        // there is none.
        bool OpenContextMenu(int slotIdx, const Point2Di& windowPoint);
        // A slot's box in window coordinates: what its drop-down is anchored to.
        Rect2Di SlotRectInWindow(const ItemSlot& slot) {
            return Rect2Di(static_cast<int>(GetXInWindow()) + slot.rect.x,
                           static_cast<int>(GetYInWindow()) + slot.rect.y,
                           slot.rect.width, slot.rect.height);
        }

        void HandleClickOnSlot(int slotIdx, bool onDropdown);
        void NotifyPathChanged();
    };

// ===== FACTORY =====
    inline std::shared_ptr<UltraCanvasBreadcrumb> CreateBreadcrumb(
            const std::string& identifier, float x, float y, float w = 400, float h = 28) {
        return std::make_shared<UltraCanvasBreadcrumb>(identifier, x, y, w, h);
    }

// ===== BUILDER =====
    class BreadcrumbBuilder {
    private:
        std::shared_ptr<UltraCanvasBreadcrumb> breadcrumb;

    public:
        explicit BreadcrumbBuilder(const std::string& identifier = "Breadcrumb",
                                   float x = 0, float y = 0, float w = 400, float h = 28) {
            breadcrumb = std::make_shared<UltraCanvasBreadcrumb>(identifier, x, y, w, h);
        }

        BreadcrumbBuilder& AddItem(const BreadcrumbItem& item) {
            breadcrumb->AddItem(item);
            return *this;
        }
        BreadcrumbBuilder& AddItem(const std::string& text) {
            breadcrumb->AddItem(text);
            return *this;
        }
        BreadcrumbBuilder& AddItem(const std::string& text, std::function<void()> cb) {
            breadcrumb->AddItem(text, std::move(cb));
            return *this;
        }
        BreadcrumbBuilder& SetPath(const std::string& path, char separator = '/') {
            breadcrumb->SetPath(path, separator);
            return *this;
        }
        BreadcrumbBuilder& SetStyle(const BreadcrumbStyle& s) {
            breadcrumb->SetStyle(s);
            return *this;
        }
        BreadcrumbBuilder& SetSeparator(BreadcrumbSeparatorStyle s) {
            breadcrumb->SetSeparatorStyle(s);
            return *this;
        }
        BreadcrumbBuilder& SetItemStyle(BreadcrumbItemStyle s) {
            breadcrumb->SetItemStyle(s);
            return *this;
        }
        BreadcrumbBuilder& SetOverflowMode(BreadcrumbOverflowMode m) {
            breadcrumb->SetOverflowMode(m);
            return *this;
        }
        BreadcrumbBuilder& SetFont(const std::string& family, float size,
                                   FontWeight weight = FontWeight::Normal) {
            breadcrumb->SetFont(family, size, weight);
            return *this;
        }
        BreadcrumbBuilder& OnItemClicked(
                std::function<void(int, const BreadcrumbItem&)> cb) {
            breadcrumb->onItemClicked = std::move(cb);
            return *this;
        }
        BreadcrumbBuilder& OnPathChanged(std::function<void()> cb) {
            breadcrumb->onPathChanged = std::move(cb);
            return *this;
        }

        std::shared_ptr<UltraCanvasBreadcrumb> Build() { return breadcrumb; }
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_BREADCRUMB_H

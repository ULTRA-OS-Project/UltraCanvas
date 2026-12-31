// UltraCanvasMenu.cpp
// Interactive menu component with styling options and submenu support
// Version: 1.24.0 - corners and row height from the theme (ThemeCorners, MenuStyle::RowHeight)
// Version: 1.23.1 - Super+Space, Ctrl+Space and Alt+Space do not run the entry
// Version: 1.23.0 - the room beside the scrollbar is ScrollbarStyle::Gutter()
// Version: 1.22.2 - a click on a row with a submenu and an action of its own runs the action: hovering it
//                  opens the submenu, which as the topmost popup got the click and dropped it
// Version: 1.22.1 - the scrollbar of a menu too long for the screen: the pointer over it is over no row
//                  (it opened the submenu of the row beside it), and a press or the wheel over it
//                  reaches it with a submenu open, which got every event as the topmost popup;
//                  a notch of the wheel turns it by a row (its glide stopped at the first step)
// Version: 1.22.0 - HighlightFirstItem (the menu then stays clear of what it is about), ContextMenuEventAt; the arrow keys no longer spin for ever in a
//                  menu whose entries are all disabled
// Version: 1.21.0 - a HeaderSwitch header: its switch drawn and measured, a click or Enter flips it, the menu stays open
// Version: 1.20.0 - a Checkbox or Radio entry with closesMenu closes the menu after its toggle
// Version: 1.19.0 - a menu opened at a point that fits the window moves up to fit it whole, rather
//                  than taking a scrollbar when it fits neither below nor above the point
// Version: 1.18.0 - a header row on a band darker than the panel (headerBackgroundColor), reaching the border
//                  at the top; FromTheme: the header in the ink a shade lighter
// Version: 1.17.2 - the scroll bar of a menu too long for the screen follows the theme (MenuStyle::FromTheme)
// Version: 1.17.1 - the kept layout and width are one slot per entry, moved with the entries
// Version: 1.17.0 - an entry's width is measured once and kept (CalculateItemWidth over MeasureItemWidth)
// Version: 1.16.0 - the labels are shaped once and kept
// Version: 1.15.1 - an item is measured in its own font, not the one the context was
//                  left in (a menu bar's first label was ellipsized to "...")
// Version: 1.15.0 - MenuStyle::FromTheme
// Version: 1.14.0 - OpenMenuAnchored (below a widget, or above it when there is no
//                  room below); menubar drop-downs flip above their item; symbolic
//                  icons painted in the entry's text colour (MenuStyle::iconTint);
//                  CloseAllSubmenus no longer walks childMenus while closing a
//                  child erases it from them
// Version: 1.13.0 - MenuStyle::tintIcons draws an item's icon as a mask in its
//                  label's colour
// Version: 1.12.0 - a current-desktop look for popups and submenus: a rounded panel
//                  with a soft drop shadow (painted by the window), inner padding,
//                  rounded highlights inset from the panel's edges, full-width
//                  hairline separators; separators no longer take the hover highlight
// Version: 1.11.0 - the opening fade takes in the whole panel (background, border,
//                  shadow, entries): the menu steps its popup's opacity on the
//                  window instead of painting only its entries as a group
// Version: 1.10.0 - enableAnimations fades the entries in when a popup opens (the
//                  progress was computed and never drawn); activating an item
//                  without an application no longer dereferences a null one
// Version: 1.9.0 - round Checkbox indicators, aligned check and icon columns
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include <algorithm>
#include <vector>
#include "UltraCanvasMenu.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasTooltipManager.h"

namespace UltraCanvas {

// ===== APPLICATION-WIDE CHECKBOX SHAPE =====
    namespace {
        MenuCheckboxShape g_defaultMenuCheckboxShape = MenuCheckboxShape::Square;

        // Reports an activated item to the application's event queue. A menu
        // used before the application exists (a test, a tool) has no queue;
        // its item's callbacks have run already.
        void PostMenuClick(UltraCanvasUIElement* menu, MenuItemData& item) {
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            UCEvent ev;
            ev.type = UCEventType::MenuClick;
            ev.targetElement = menu;
            ev.userDataPtr = &item;
            app->PushEvent(ev);
        }

        // An icon drawn in one shade of grey - a line glyph such as those in
        // media/icons/menu, what GTK calls a symbolic icon - as it is
        // rasterised for `rect`. Every pixel solid enough to judge must be
        // grey (no colour) and of the one shade: an icon in black and white -
        // a half-filled disc - keeps its two tones, which painting it in one
        // colour would lose. Antialiased edges, too faint to judge, are
        // skipped; an icon with no ink at all is not symbolic.
        bool IsSymbolicIcon(UCImage& icon, const Rect2Dd& rect, IRenderContext* ctx) {
            auto pixmap = icon.GetPixmap(static_cast<int>(rect.width), static_cast<int>(rect.height),
                                         ImageFitMode::Contain, ctx->GetDeviceScale());
            if (!pixmap) return false;
            const uint32_t* pixels = pixmap->GetPixelData();
            if (!pixels) return false;
            const int count = pixmap->GetRawWidth() * pixmap->GetRawHeight();
            constexpr int kFaint = 48;        // alpha below which a pixel is an edge
            constexpr int kGreySpread = 24;   // channel spread a grey pixel may have
            constexpr int kShadeSpread = 80;  // lightness spread one shade may have
            int darkest = 255, lightest = 0;
            bool inked = false;
            for (int i = 0; i < count; ++i) {
                const uint32_t p = pixels[i];
                const int a = static_cast<int>(p >> 24);
                if (a < kFaint) continue;
                // Premultiplied: scale back to the colour before comparing.
                const int r = static_cast<int>((p >> 16) & 0xFF) * 255 / a;
                const int g = static_cast<int>((p >> 8) & 0xFF) * 255 / a;
                const int b = static_cast<int>(p & 0xFF) * 255 / a;
                const int hi = std::max({r, g, b});
                const int lo = std::min({r, g, b});
                if (hi - lo > kGreySpread) return false;
                darkest = std::min(darkest, lo);
                lightest = std::max(lightest, hi);
                if (lightest - darkest > kShadeSpread) return false;
                inked = true;
            }
            return inked;
        }
    }

    void SetDefaultMenuCheckboxShape(MenuCheckboxShape shape) {
        g_defaultMenuCheckboxShape = shape;
    }

    MenuCheckboxShape GetDefaultMenuCheckboxShape() {
        return g_defaultMenuCheckboxShape;
    }

    void UltraCanvasMenu::OpenMenu(const Point2Di &pos, UltraCanvasWindowBase &win,
                                   const PopupElementSettings &popupSettings) {
        if (IsVisible() && isPopup) return;
        // A point is an anchor of no size: below it, or ending at it.
        anchorRect = Rect2Di(pos.x, pos.y, 0, 0);
        anchorGap = 0;
        anchorAlign = MenuAnchorAlign::Left;
        ShowPopupAt(pos, win, popupSettings);
    }

    void UltraCanvasMenu::OpenMenuAnchored(const Rect2Di &anchor, UltraCanvasWindowBase &win,
                                           const PopupElementSettings &popupSettings, int gap,
                                           MenuAnchorAlign align) {
        if (IsVisible() && isPopup) return;
        anchorRect = anchor;
        anchorGap = std::max(0, gap);
        anchorAlign = align;
        // Below the anchor to begin with; Arrange() moves it above the anchor
        // (ClampMenuToWindow) and lines its right edge up (ClampMenuToWindow-
        // Horizontal) once the menu knows its size.
        ShowPopupAt(Point2Di(anchor.x, anchor.y + anchor.height + anchorGap), win, popupSettings);
    }

    void UltraCanvasMenu::ShowPopupAt(const Point2Di &pos, UltraCanvasWindowBase &win,
                                      const PopupElementSettings &popupSettings) {
        menuPopupSettings = popupSettings;

        win.OpenPopup(pos, *this, menuPopupSettings);

        if (style.enableAnimations) {
            StartAnimation();
        }

        activeIndex = -1;
        InvalidateLayout();
        scrollAnim.Cancel();   // a menu opens at the top, at once
        scrollOffsetPixels = 0;
        needsScrollbar = false;

        if (onMenuOpened) onMenuOpened();

        // Force immediate redraw with z-order update
        RequestRedraw();

        debugOutput << "Menu '" << GetIdentifier()
                    << "' shown with Z=" << GetZOrder() << std::endl;
    }

    void UltraCanvasMenu::CloseMenu() {
        UltraCanvasTooltipManager::HideTooltip();
        // Already closed: closing a popup detaches it from its window, and an
        // item's action can dismiss the menu from inside its own click (a
        // breadcrumb dropdown entry navigates, which rebuilds the strip and
        // closes the menu) — ExecuteItem then still runs its own CloseMenutree.
        if (!window) return;
        window->ClosePopup(*this, ClosePopupReason::Manual);
        debugOutput << "Menu '" << GetIdentifier() << "' hidden.  Visible: " << IsVisible() << std::endl;
    }

    void UltraCanvasMenu::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        // The CSS engine has already sized us from the measure pass (content-driven) and
        // placed us at our requested position. Post-layout, clamp the vertical popup
        // to the window (flip above / shift left, add a scrollbar on overflow). This
        // runs on EVERY layout pass and adjusts finalBounds for the current frame only
        // (no SetElementSize/SetElementAbsolutePosition), so it stays stable across
        // re-layouts and window resizes.
        UltraCanvasUIElement::Arrange(finalRect, ctx);

        if (orientation == MenuOrientation::Vertical &&
            (menuType == MenuType::PopupMenu || menuType == MenuType::SubmenuMenu)) {
            ClampMenuToWindow();
            ClampMenuToWindowHorizontal();
        }
    }

    void UltraCanvasMenu::Render(IRenderContext *ctx, const Rect2Df& dirtyRect) {
        leadingColumns = GetLeadingColumns();
        // FIX: Simplified visibility check - if not visible at all, don't render
        if (menuType == MenuType::Menubar) {

            // Render background in element-local space
            Rect2Di bounds = GetLocalBounds();
            ctx->DrawFilledRectangle(bounds, style.backgroundColor, style.borderWidth, style.borderColor);

            // Draw border
            // Render items
            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                if (items[i].visible) {
                    RenderItem(i, items[i], ctx);
                }
            }

        } else { // submenu or popup
            // Opening fade: the window composites the whole popup at the
            // animation's progress (ApplyAnimationOpacity), so the menu draws
            // itself in full. The timer steps the fade; with no application
            // there is no timer, and a repaint moves it on to where the clock
            // has got.
            if (style.enableAnimations && animationProgress < 1.0f) {
                UpdateAnimation();
                ApplyAnimationOpacity();
            }

            Rect2Di bounds = GetLocalBounds();
            const int bw = std::max(0, style.borderWidth);
            const double radius = ThemeCorners(static_cast<float>(style.borderRadius));

            // A popup has a surface of its own, which the window blends over
            // its content: the panel's rounded corners stay transparent, and
            // what is repainted is cleared first so the corners' antialiased
            // edges do not build up. The shadow under the panel is the
            // window's (GetPopupShadow).
            if (IsPopupElement()) {
                ctx->Clear(Colors::Transparent);
            }

            // The panel: background and border, opaque, so nothing of the
            // window shows through inside its outline.
            ctx->DrawFilledRectangle(bounds, style.backgroundColor,
                                     static_cast<float>(bw), style.borderColor,
                                     static_cast<float>(radius));

            // Entries, and the scrollbar of an overflowing menu, are clipped
            // to the inside of the border, rounded as the panel is: rows
            // scrolled half out of view and the scrollbar's ends stay inside
            // the corners.
            ctx->PushState();
            const double innerRadius = std::max(0.0, radius - bw);
            ctx->ClipRoundedRectangle(Rect2Dd(bw, bw, finalBounds.width - bw * 2, finalBounds.height - bw * 2),
                                      innerRadius, innerRadius, innerRadius, innerRadius);

            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                if (items[i].visible) {
                    RenderItem(i, items[i], ctx);
                }
            }

            // Render scrollbar for overflow menus (bounds stored in menu-local space;
            // translate ctx so the scrollbar can draw from (0,0) as per element-local convention).
            // It runs between the panel's top and bottom padding, clear of the corners.
            if (needsScrollbar && menuScrollbar) {
                menuScrollbar->SetBounds(GetScrollbarBounds());
                menuScrollbar->SetScrollPosition(scrollOffsetPixels);
                ctx->PushState();
                auto sbB = menuScrollbar->GetBounds();
                ctx->Translate(Point2Di(sbB.x, sbB.y));
                menuScrollbar->Render(ctx, dirtyRect);
                ctx->PopState();
            }

            ctx->PopState();  // releases the clip region
        }
    }

    // Handle the event
    bool UltraCanvasMenu::OnEvent(const UCEvent &event) {
        if (!IsVisible()) return false;

//        if (menuType == MenuType::PopupMenu || menuType == MenuType::SubmenuMenu) {
//            if (currentState == MenuState::Hidden) {
//                return false;
//            }
//        }

        switch (event.type) {
            case UCEventType::MouseMove:
                return HandleMouseMove(event);

            case UCEventType::MouseDown:
                return HandleMouseDown(event);

            case UCEventType::MouseDoubleClick:
                // The second of two quick presses on the scrollbar's track or
                // thumb is a press like the first.
                if (PressScrollbarUnderPointer(event)) return true;
                break;

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::KeyDown:
                return HandleKeyDown(event);

            case UCEventType::MouseWheel:
                return HandleMouseWheel(event);

            case UCEventType::MouseLeave:
                if (menuScrollbar) menuScrollbar->TakeFromView(event);
                activeIndex = -1;
                UltraCanvasTooltipManager::HideTooltip();
                break;

            default:
                break;
        }

        if (UltraCanvasUIElement::OnEvent(event)) {
            return true;
        }
        return false;
    }

    void UltraCanvasMenu::SetMenuType(MenuType type) {
        menuType = type;

        // Adjust default properties based on type
        switch (type) {
            case MenuType::Menubar:
                orientation = MenuOrientation::Horizontal;
                style.itemHeight = 32.0f;
                style.paddingLeft = 10.0f;
                style.paddingRight = 10.0f;
                break;
            case MenuType::PopupMenu:
                orientation = MenuOrientation::Vertical;
                style.showShadow = true;
                SetVisible(false);
                MakeContentSized();
                break;
            case MenuType::SubmenuMenu:
                SetVisible(false);
                orientation = MenuOrientation::Vertical;
                MakeContentSized();
                break;
        }
    }

    void UltraCanvasMenu::MakeContentSized() {
        // Vertical popups/submenus size to their content via MeasureOwnContent. Any fixed
        // width stamped by the constructor (e.g. CreateMenu(..., 200, 0)) would
        // otherwise pin the CSS `size`, and the absolute-position solver would reset
        // the menu to that width on every re-layout (shrinking it when a submenu
        // opens). Fold that width into style.minWidth and clear the CSS size so the
        // engine uses the measured, content-driven size instead.
        if (!size.width.isAuto()) {
            float ctorWidth = dimPx(size.width);
            if (ctorWidth > style.minWidth) {
                style.minWidth = (int)ctorWidth;
            }
        }
        size.width  = CSSLayout::Dimension::Auto();
        size.height = CSSLayout::Dimension::Auto();
        InvalidateLayout();
    }

    void UltraCanvasMenu::OpenSubmenu(int itemIndex) {
        auto parentWindow = GetWindow();
        if (!parentWindow || itemIndex < 0 || itemIndex >= static_cast<int>(items.size())) return;
        if (activeSubmenu && activeSubmenu->parentItemIndex == itemIndex) return;

        const MenuItemData &item = items[itemIndex];
        if (item.subItems.empty() && !item.subItemsProvider) return;
        // Greyed out means unavailable: the entry shows what is there but
        // offers none of it, by hover, click or keyboard alike.
        if (!item.enabled) return;

        // Close existing submenu
        CloseActiveSubmenu();

        // Create and show new submenu. No fixed size — it sizes to its content via
        // MeasureOwnContent (see MakeContentSized in SetMenuType).
        activeSubmenu = std::make_shared<UltraCanvasMenu>(
                GetIdentifier() + "_submenu_" + std::to_string(itemIndex),
                0, 0, 0, 0
        );

        activeSubmenu->SetMenuType(MenuType::SubmenuMenu);
        MenuStyle subStyle = style;
        // The bar's height is its own; the rows it opens are a menu's.
        if (menuType == MenuType::Menubar) subStyle.itemHeight = 0;
        if (item.submenuMaxWidth > 0) subStyle.maxWidth = item.submenuMaxWidth;
        activeSubmenu->SetStyle(subStyle);
        activeSubmenu->parentMenu = std::static_pointer_cast<UltraCanvasMenu>(shared_from_this());
        activeSubmenu->parentItemIndex = itemIndex;

        // Add items to submenu — if a provider lambda is set, invoke it fresh on every open.
        std::vector<MenuItemData> providedItems;
        const std::vector<MenuItemData> &sourceItems =
                item.subItemsProvider ? (providedItems = item.subItemsProvider(), providedItems)
                                      : item.subItems;
        for (const auto &subItem: sourceItems) {
            activeSubmenu->AddItem(subItem);
        }

        if (orientation == MenuOrientation::Horizontal) {
            // A menubar's drop-down hangs below its item, the panel's edge
            // under the item's highlight - or, for a bar at the foot of the
            // window, stands above it - and never covers the bar.
            const Rect2Di item = GetItemBounds(itemIndex);
            const Rect2Di anchor(static_cast<int>(GetXInWindow()) + item.x,
                                 static_cast<int>(GetYInWindow()),
                                 item.width, static_cast<int>(GetHeight()));
            activeSubmenu->OpenMenuAnchored(anchor, *parentWindow, menuPopupSettings, 0);
        } else {
            activeSubmenu->OpenMenu(GetPositionSubmenu(*activeSubmenu, itemIndex),
                                    *parentWindow, menuPopupSettings);
        }
        childMenus.push_back(activeSubmenu);
    }

    void UltraCanvasMenu::CloseActiveSubmenu() {
        // Local copy keeps the submenu alive across CloseMenu(): OnPopupClosed
        // (line ~844) resets this->activeSubmenu reentrantly, which would otherwise
        // destroy the submenu while it is still inside its own CloseMenu() frame.
        if (auto sub = activeSubmenu) {
            sub->CloseMenu();

            // Remove from child menus
            auto it = std::find(childMenus.begin(), childMenus.end(), sub);
            if (it != childMenus.end()) {
                childMenus.erase(it);
            }

            activeSubmenu.reset();
        }
    }

    void UltraCanvasMenu::CloseAllSubmenus() {
        // Taken out of the members first: closing a child runs its
        // OnPopupClosed, which erases it from this menu's childMenus and
        // resets activeSubmenu - while this loop walked childMenus, which
        // invalidated the loop and freed the child inside its own
        // CloseMenu(). The local list keeps every child alive until it is
        // closed.
        std::vector<std::shared_ptr<UltraCanvasMenu>> children;
        children.swap(childMenus);
        activeSubmenu.reset();
        for (auto &child: children) {
            if (child) {
                child->CloseMenu();
            }
        }
    }

    void UltraCanvasMenu::CloseMenutree() {
        auto parentMnu = parentMenu.lock();
        if (!parentMnu) {
            CloseMenu();
        } else if (parentMnu->menuType == MenuType::Menubar) {
            parentMnu->CloseActiveSubmenu();
        } else {
            auto mnu = parentMnu;
            while (parentMnu && parentMnu->menuType != MenuType::Menubar) {
                mnu = parentMnu;
                parentMnu = parentMnu->parentMenu.lock();
            }
            if (parentMnu) {
                parentMnu->CloseActiveSubmenu();
            } else {
                mnu->CloseMenu();
            }
        }
    }

    int UltraCanvasMenu::GetItemX(int index) const {
        if (orientation == MenuOrientation::Vertical) {
            return 0.0f;
        }

        int x = style.paddingLeft;

        for (int i = 0; i < index && i < static_cast<int>(items.size()); ++i) {
            if (!items[i].visible) continue;
            x += CalculateItemWidth(items[i]) + style.paddingRight + style.paddingLeft;
        }

        return x;
    }

    int UltraCanvasMenu::GetItemY(int index) const {
        // A menubar's items are all at the top; a vertical menu's rows start
        // below its border and top padding. Before scrolling.
        if (orientation == MenuOrientation::Horizontal) {
            return 0;
        }
        int y = GetContentTop();

        for (int i = 0; i < index && i < static_cast<int>(items.size()); ++i) {
            if (!items[i].visible) continue;
            y += GetRowHeight(items[i]);
        }

        return y;
    }

    bool UltraCanvasMenu::ContainsInWindow(const Point2Df& point) {
        if (menuType == MenuType::PopupMenu || menuType == MenuType::SubmenuMenu) {
            // Only check bounds if menu is actually visible
            if (!IsVisible()) {
                return false;
            }
        }

        if (GetBoundsInWindow().Contains(point)) {
            return true;
        }

        // look bottom on tree
        auto mnu = activeSubmenu;
        while (mnu) {
            if (mnu->GetBoundsInWindow().Contains(point)) return true;
            mnu = mnu->activeSubmenu;
        }

        // look top on tree
        mnu = parentMenu.lock();
        while (mnu) {
            if (mnu->GetBoundsInWindow().Contains(point)) return true;
            mnu = mnu->parentMenu.lock();
        }

        return false;
    }

    Size2Df UltraCanvasMenu::MeasureOwnContent(std::optional<float> /*definiteContentWidth*/,
                                               const CSSLayout::LayoutContext& /*ctx*/) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) {
            // No surface to measure text against yet — report a usable default so
            // a menu with no explicit size still gets sane dimensions. (The block
            // path still honors an explicit size.width/height if one is set.)
            return Size2Df(100.f, (float)style.RowHeight());
        }
        // MeasureMenuContent returns the full content-driven size (it already
        // honors an explicit menubar width and its own style min/max). The block
        // layout adds CSS padding/border (zero here) and applies size.*/constraints.
        rc->PushState();
        Size2Df content = MeasureMenuContent(rc);
        rc->PopState();
        return content;
    }

    Size2Df UltraCanvasMenu::MeasureMenuContent(IRenderContext *ctx) const {
        ctx->SetFontStyle(style.font);

        if (items.empty()) {
            return Size2Df(100.0f, style.RowHeight());
        }

        if (orientation == MenuOrientation::Horizontal) {
            // Horizontal (menubar) layout calculation
            int totalWidth = 0;
            int maxHeight = style.RowHeight();

            for (const auto &item: items) {
                if (!item.visible) continue;
                ctx->SetFontStyle(item.font.value_or(style.font));
                totalWidth += CalculateItemWidth(item) + style.paddingLeft + style.paddingRight;
            }
            // Honor an explicit CSS width (menubar is created with a fixed width);
            // otherwise size to the summed item widths.
            float width = !size.width.isAuto() ? dimPx(size.width) : (float)totalWidth;
            return Size2Df(width, (float)maxHeight);

        } else {
            // ============================================================
            // VERTICAL LAYOUT - Column-based width calculation
            // ============================================================
            // Menu item layout (left to right):
            // | paddingLeft | [checkbox] | [icon] | label | gap | [shortcut] | [arrow] | paddingRight |
            // ============================================================

            // Column width accumulators - find MAX for each column across ALL items
            bool hasAnyShortcut = false;
            bool hasAnySubmenu = false;

            int maxLabelWidth = 0;
            int maxShortcutWidth = 0;
            // The panel: border and padding above the first row and below the last.
            int totalHeight = 2 * style.borderWidth + style.paddingTop + style.paddingBottom;

            // First pass: scan all items to determine column requirements
            for (const auto &item: items) {
                if (!item.visible) continue;

                // Apply per-item font for accurate measurement
                ctx->SetFontStyle(item.font.value_or(style.font));

                // Find maximum label width
                if (!item.label.empty()) {
                    int labelWidth = ctx->GetTextLineWidth(item.label.c_str());
                    maxLabelWidth = std::max(maxLabelWidth, labelWidth);
                }

                // Find maximum shortcut width
                if (!item.shortcut.empty()) {
                    hasAnyShortcut = true;
                    int shortcutWidth = ctx->GetTextLineWidth(item.shortcut.c_str());
                    maxShortcutWidth = std::max(maxShortcutWidth, shortcutWidth);
                }

                // Check for submenu arrow column
                if (item.HasSubmenu()) {
                    hasAnySubmenu = true;
                }

                // Calculate height
                totalHeight += GetRowHeight(item);
            }

            // ============================================================
            // Calculate total width from columns
            // ============================================================
            // The panel's border and the rows' inset, both sides.
            int totalWidth = 2 * (style.borderWidth + style.itemInset);

            // Left padding
            totalWidth += style.paddingLeft;

            // Checkbox/Radio column and icon column, each reserved when ANY
            // item has one. An item can have both - a checkbox with an icon -
            // so the two are side by side, not one shared column: sharing it
            // pushed that item's label one column past the width measured here.
            const LeadingColumns columns = GetLeadingColumns();
            if (columns.check) {
                totalWidth += style.iconSize + style.iconSpacing;
            }
            if (columns.icon) {
                totalWidth += style.iconSize + style.iconSpacing;
            }

            // Label column (maximum label width)
            totalWidth += maxLabelWidth;

            // Gap + Shortcut column (only if ANY item has shortcut)
            if (hasAnyShortcut) {
                // Calculate 3-character minimum gap using 'M' width (widest character)
                int threeCharGap = ctx->GetTextLineWidth("MMM");
                int effectiveGap = std::max(style.shortcutSpacing, threeCharGap);

                totalWidth += effectiveGap + maxShortcutWidth;
            }

            // Submenu arrow column (reserve space if ANY item has submenu)
            if (hasAnySubmenu) {
                totalWidth += 20;  // Arrow space
            }

            // Right padding
            totalWidth += style.paddingRight;

            float width = (float)totalWidth;
            if (style.minWidth > 0) {
                width = std::max(width, (float)style.minWidth);
            }
            if (style.maxWidth > 0) {
                width = std::min(width, (float)style.maxWidth);
            }

            // Publish the FULL content height. The window-overflow clamp (and the
            // scrollbar it triggers) is applied later in Arrange()/ClampMenuToWindow,
            // which knows our resolved on-screen position.
            return Size2Df(width, (float)totalHeight);
        }
    }

    void UltraCanvasMenu::RenderItem(int index, const MenuItemData &item, IRenderContext *ctx) {
        if (!item.visible) return;
        Rect2Di itemBounds = GetItemBounds(index);

        // Draw item background: a rounded highlight filling the row, which a
        // vertical menu already insets from the panel's edges (GetItemBounds).
        // A menubar's is inset from the bar's top and bottom instead.
        Color bgColor = GetItemBackgroundColor(index, item);
        if (bgColor.a > 0) {
            Rect2Di highlight = itemBounds;
            if (orientation == MenuOrientation::Horizontal) {
                const int inset = std::min(3, std::max(0, (highlight.height - 16) / 4));
                highlight.y += inset;
                highlight.height -= 2 * inset;
            }
            ctx->DrawFilledRectangle(highlight, bgColor, 0, Colors::Transparent,
                                     ThemeCorners(static_cast<float>(style.itemCornerRadius), highlight.width, highlight.height));
        }

        // Handle separator
        if (item.type == MenuItemType::Separator) {
            RenderSeparator(itemBounds, ctx);
            return;
        }

        // Handle header
        if (item.type == MenuItemType::Header) {
            RenderHeader(index, item, itemBounds, ctx);
            return;
        }

        ctx->SetFontStyle(item.font.value_or(style.font));

        int currentX = itemBounds.x + style.paddingLeft;
        int textY = ctx->TextTopCentredOnCaps(itemBounds, item.font.value_or(style.font));

        // A vertical menu keeps its columns on every row - an item without an
        // indicator or an icon still steps over the column - so the labels
        // line up. A menubar lays each item out on its own.
        const bool vertical = orientation == MenuOrientation::Vertical;
        const bool checkable = item.type == MenuItemType::Checkbox ||
                               item.type == MenuItemType::Radio;
        const bool hasIcon = item.iconImage || !item.iconPath.empty();

        // Render checkbox/radio. The indicator is centred on the row, the same
        // line the label's capitals are centred on (TextTopCentredOnCaps), so the box
        // and the text stay level whatever the item height. It used to be
        // nudged one pixel up, which read as the box floating above the text.
        if (checkable) {
            int checkboxY = itemBounds.y + (itemBounds.height - style.iconSize) / 2;
            RenderCheckbox(item, Point2Di(currentX, checkboxY), ctx);
        }
        if (checkable || (vertical && leadingColumns.check)) {
            currentX += style.iconSize + style.iconSpacing;
        }

        // The label's colour: hovered, normal or greyed out. A symbolic
        // icon is painted in it too (MenuStyle::iconTint).
        const Color textColor = item.enabled ?
                                (index == activeIndex ? style.hoverTextColor : style.textColor) :
                                style.disabledTextColor;

        // Render icon (from an in-memory image if provided, else the file
        // path; "-" reserves the column and draws nothing).
        if (hasIcon) {
            int iconY = itemBounds.y + (itemBounds.height - style.iconSize) / 2;
            std::shared_ptr<UCImage> icon = item.iconImage;
            if (!icon && item.iconPath != "-") icon = UCImage::Get(item.iconPath);
            if (icon) {
                RenderIcon(*icon, item, Rect2Dd(currentX, iconY, style.iconSize, style.iconSize),
                           textColor, ctx);
            }
        }
        if (hasIcon || (vertical && leadingColumns.icon)) {
            currentX += style.iconSize + style.iconSpacing;
        }

        // Render text
        if (!item.label.empty()) {

            // Compute the horizontal space available for the label, so the
            // text layout can ellipsize correctly when the menu is width-clamped.
            int labelRightX = itemBounds.x + itemBounds.width - style.paddingRight;
            if (item.HasSubmenu() && orientation == MenuOrientation::Vertical) {
                labelRightX -= 20;  // submenu arrow column
            }
            if (!item.shortcut.empty() && orientation == MenuOrientation::Vertical) {
                std::string displayShortcut = GetDisplayShortcut(item.shortcut);
                labelRightX -= ctx->GetTextLineWidth(displayShortcut.c_str()) + style.shortcutSpacing;
            }
            int labelMaxWidth = std::max(0, labelRightX - currentX);

            // Shaped once and kept while the label, the font, the room and
            // the shortening stay: the menu is repainted on every hover.
            TextLayoutKey key;
            key.text = item.label;
            key.font = item.font.value_or(style.font);
            key.wrap = TextWrap::WrapNone;
            key.ellipsize = item.ellipsize;
            key.width = labelMaxWidth;
            ctx->SetTextPaint(textColor);
            if (ITextLayout* labelLayout = CacheFor(index).label.Get(ctx, key))
                ctx->DrawTextLayout(*labelLayout, Point2Di(currentX, textY));
        }

        // Render shortcut (for vertical menus)
        if (!item.shortcut.empty() && orientation == MenuOrientation::Vertical) {
            std::string displayShortcut = GetDisplayShortcut(item.shortcut);
            int shortcutX = itemBounds.x + itemBounds.width - style.paddingRight -
                            ctx->GetTextLineWidth(displayShortcut.c_str());
            ctx->SetTextPaint(style.shortcutColor);
            ctx->DrawText(displayShortcut, Point2Di(shortcutX, textY));
        }

        // Render submenu arrow (for vertical menus)
        if (item.HasSubmenu() && orientation == MenuOrientation::Vertical) {
            RenderSubmenuArrow(Point2Di(itemBounds.x + itemBounds.width - style.paddingRight - 2,
                                        itemBounds.y + itemBounds.height / 2), ctx);
        }
    }

    Rect2Di UltraCanvasMenu::GetItemBounds(int index) const {
        // Returns element-local coordinates (ctx is translated to element origin at render time)
        Rect2Di rect;

        if (orientation == MenuOrientation::Horizontal) {
            int currentX = 0;

            for (int i = 0; i < index && i < static_cast<int>(items.size()); ++i) {
                if (items[i].visible) {
                    currentX += CalculateItemWidth(items[i]) + style.paddingLeft + style.paddingRight;
                }
            }

            rect.x = currentX;
            rect.y = 0;
            rect.width = CalculateItemWidth(items[index]) + style.paddingLeft + style.paddingRight;
            rect.height = style.RowHeight();
        } else {
            // Rows start below the border and top padding, are inset from
            // both sides of the panel, and stop short of the scrollbar.
            int currentY = GetContentTop() - scrollOffsetPixels;

            for (int i = 0; i < index && i < static_cast<int>(items.size()); ++i) {
                if (items[i].visible) {
                    currentY += GetRowHeight(items[i]);
                }
            }

            const int side = style.borderWidth + style.itemInset;
            const int scrollbarWidth = needsScrollbar ? style.scrollbarStyle.Gutter() : 0;
            rect.x = side;
            rect.y = currentY;
            rect.width = std::max(0, static_cast<int>(GetWidth()) - 2 * side - scrollbarWidth);
            rect.height = GetRowHeight(items[index]);
        }

        return rect;
    }

    UltraCanvasMenu::LeadingColumns UltraCanvasMenu::GetLeadingColumns() const {
        LeadingColumns columns;
        for (const auto &item: items) {
            if (!item.visible) continue;
            if (item.type == MenuItemType::Checkbox || item.type == MenuItemType::Radio) {
                columns.check = true;
            }
            if (!item.iconPath.empty() || item.iconImage) {
                columns.icon = true;
            }
        }
        return columns;
    }

    int UltraCanvasMenu::CalculateItemWidth(const MenuItemData &item) const {
        // Measured once per entry and kept with what it was measured from;
        // a layout pass asks for every width, and shaping the label for
        // each ask is what made a menubar's layout dear.
        ItemWidth measured;
        measured.label = item.label;
        measured.shortcut = item.shortcut;
        measured.font = item.font.value_or(style.font);
        measured.icon = !item.iconPath.empty() || item.iconImage != nullptr;
        measured.submenu = item.HasSubmenu();
        measured.check = item.type == MenuItemType::Checkbox || item.type == MenuItemType::Radio;
        measured.headerSwitch = item.HasSwitch();
        measured.switchOnText = item.switchOnText;
        measured.switchOffText = item.switchOffText;
        measured.vertical = orientation == MenuOrientation::Vertical;
        measured.iconSize = style.iconSize;
        measured.iconSpacing = style.iconSpacing;
        measured.shortcutSpacing = style.shortcutSpacing;
        // The entry's slot, when `item` is one of ours (every caller's is).
        const bool ours = !items.empty() && &item >= items.data() && &item < items.data() + items.size();
        const size_t slot = ours ? static_cast<size_t>(&item - items.data()) : 0;
        if (ours) {
            const ItemWidth& kept = CacheFor(static_cast<int>(slot)).width;
            measured.width = kept.width;
            if (kept == measured && kept.width >= 0) return kept.width;
        }
        const int width = MeasureItemWidth(item);
        if (ours) {
            measured.width = width;
            CacheFor(static_cast<int>(slot)).width = measured;
        }
        return width;
    }

    int UltraCanvasMenu::MeasureItemWidth(const MenuItemData &item) const {
        int width = 0;
        auto ctx = GetRenderContext();
        // Icon space
        if (!item.iconPath.empty() || item.iconImage) {
            width += style.iconSize + style.iconSpacing;
        }

        // The texts are measured in the item's font, as RenderItem draws
        // them, whatever font the context was left in: GetItemBounds and
        // GetItemX run before RenderItem sets it, and a menu bar's first item
        // took the font of the text drawn or measured last - a colour
        // picker's smaller one - and had its label ellipsized into that
        // width ("File" drawn as "..."). Without a window there is no context
        // to measure with (a menu drawn into an offscreen surface by a test):
        // a rough width per character keeps the entries apart instead of a
        // null dereference.
        const FontStyle font = item.font.value_or(style.font);
        auto textWidth = [&](const std::string& text) -> int {
            if (ctx) return ctx->GetTextLineWidth(text);
            return static_cast<int>(text.size() * font.fontSize * 0.6);
        };
        if (ctx) {
            ctx->PushState();
            ctx->SetFontStyle(font);
        }
        if (!item.label.empty()) {
            width += textWidth(item.label);
        }
        // A shortcut is only shown in a vertical menu.
        if (orientation == MenuOrientation::Vertical && !item.shortcut.empty()) {
            width += style.shortcutSpacing + textWidth(GetDisplayShortcut(item.shortcut));
        }
        if (ctx) ctx->PopState();

        // The following elements are only rendered in vertical menus
        // (dropdowns/popups/submenus), never in the horizontal menubar
        if (orientation == MenuOrientation::Vertical) {
            // Submenu arrow
            if (item.HasSubmenu()) {
                width += 20;  // Arrow space
            }

            // Checkbox/radio space
            if (item.type == MenuItemType::Checkbox || item.type == MenuItemType::Radio) {
                width += style.iconSize + style.iconSpacing;
            }

            // A header's switch, apart from the title
            if (item.HasSwitch()) {
                width += style.shortcutSpacing + SwitchTrackSize(item, ctx).width;
            }
        }

        return width;
    }

    Point2Di UltraCanvasMenu::GetPositionSubmenu(const UltraCanvasMenu &submenu, int itemIndex) {
        // A vertical menu's submenu (a menubar's drop-downs are anchored to
        // their item instead, see OpenSubmenu): to the right of the item, its
        // first row level with the item (as scrolled) - the submenu's panel
        // starts its border and top padding above it.
        Point2Di submenuPos;
        submenuPos.x = GetXInWindow() + GetWidth();
        submenuPos.y = GetYInWindow() + GetItemBounds(itemIndex).y -
                       (submenu.style.borderWidth + submenu.style.paddingTop);

        // Adjust for window boundaries
        auto win = GetWindow();
        if (win) {
            int windowWidth = win->GetWidth();
            int windowHeight = win->GetHeight();

            // Measure the submenu's content up-front so overflow flipping uses its
            // real size. The submenu has no surface or layout yet (it isn't opened
            // until below), so measure it against THIS menu's render context.
            int submenuWidth = (int)submenu.finalBounds.width;
            int submenuHeight = (int)submenu.finalBounds.height;
            if (IRenderContext* rc = GetRenderContext()) {
                rc->PushState();
                Size2Df sz = submenu.MeasureMenuContent(rc);
                rc->PopState();
                submenuWidth = (int)sz.width;
                submenuHeight = (int)sz.height;
            }

            // Horizontal: flip to left side if overflows right edge
            if (submenuPos.x + submenuWidth > windowWidth) {
                submenuPos.x = GetXInWindow() - submenuWidth;
                if (submenuPos.x < 0) submenuPos.x = 0;
            }

            // Vertical: shift up if overflows bottom edge
            if (submenuPos.y + submenuHeight > windowHeight) {
                submenuPos.y = windowHeight - submenuHeight;
                if (submenuPos.y < 0) submenuPos.y = 0;
            }
        }

        return submenuPos;
    }

    void UltraCanvasMenu::RenderSeparator(const Rect2Di &bounds, IRenderContext *ctx) {
        // bounds is element-local (see GetItemBounds); rendering happens in the
        // ctx translated to element origin, so use bounds, not finalBounds.
        // A hairline across the whole panel, inside its border - past the
        // rows' inset, as Windows 11 draws it - filled on one pixel row
        // rather than stroked, so it stays sharp.
        int centerY = bounds.y + bounds.height / 2;
        int startX = bounds.x - style.itemInset;
        int endX = bounds.x + bounds.width + style.itemInset;

        ctx->DrawFilledRectangle(Rect2Dd(startX, centerY, std::max(0, endX - startX), 1),
                                 style.separatorColor, 0, Colors::Transparent);
    }

    void UltraCanvasMenu::RenderHeader(int index, const MenuItemData &item, const Rect2Di &bounds, IRenderContext *ctx) {
        // The band, across the panel as a separator is; a title at the top
        // takes the padding above it too, up to the border (the panel's
        // rounded clip shapes its corners).
        if (style.headerBackgroundColor.a > 0) {
            const int startX = bounds.x - style.itemInset;
            const int endX = bounds.x + bounds.width + style.itemInset;
            bool first = true;
            for (int i = 0; i < index && i < static_cast<int>(items.size()); ++i) {
                if (items[i].visible) {
                    first = false;
                    break;
                }
            }
            const int top = first ? std::min(bounds.y, std::max(0, style.borderWidth)) : bounds.y;
            ctx->DrawFilledRectangle(Rect2Dd(startX, top, std::max(0, endX - startX), bounds.y + bounds.height - top),
                                     style.headerBackgroundColor, 0, Colors::Transparent);
        }
        FontStyle headerFont = item.font.value_or(style.font);
        headerFont.fontWeight = FontWeight::Bold;
        ctx->SetFontStyle(headerFont);

        int textX = bounds.x + style.paddingLeft;
        int textY = ctx->TextTopCentredOnCaps(bounds, headerFont);

        ctx->SetTextPaint(style.headerTextColor);
        TextLayoutKey key;
        key.text = item.label;
        key.font = headerFont;
        if (ITextLayout* layout = CacheFor(index).label.Get(ctx, key))
            ctx->DrawTextLayout(*layout, Point2Di(textX, textY));

        if (item.HasSwitch()) RenderHeaderSwitch(index, item, bounds, ctx);
    }

    // The font of the text inside a header's switch: a size below the menu's, bold.
    static FontStyle SwitchFont(const FontStyle& menuFont) {
        FontStyle font = menuFont;
        font.fontSize = std::max(7.0f, static_cast<float>(menuFont.fontSize) * 0.78f);
        font.fontWeight = FontWeight::Bold;
        return font;
    }

    Size2Di UltraCanvasMenu::SwitchTrackSize(const MenuItemData &item, IRenderContext *ctx) const {
        // A pill as tall as a checkbox and a bit, wide enough for the thumb
        // and the longer of the two texts beside it.
        const int height = std::max(14, style.iconSize + 4);
        const int thumb = height - 4;
        int textWidth = 0;
        const FontStyle font = SwitchFont(item.font.value_or(style.font));
        for (const std::string* text : {&item.switchOnText, &item.switchOffText}) {
            if (text->empty()) continue;
            int w = static_cast<int>(text->size() * font.fontSize * 0.6);
            if (ctx) {
                ctx->PushState();
                ctx->SetFontStyle(font);
                w = ctx->GetTextLineWidth(*text);
                ctx->PopState();
            }
            textWidth = std::max(textWidth, w);
        }
        const int width = textWidth > 0 ? thumb + textWidth + 14 : thumb * 2 + 4;
        return Size2Di(std::max(width, height * 2), height);
    }

    void UltraCanvasMenu::RenderHeaderSwitch(int index, const MenuItemData &item, const Rect2Di &bounds,
                                             IRenderContext *ctx) {
        const Size2Di size = SwitchTrackSize(item, ctx);
        const double x = bounds.x + bounds.width - style.paddingRight - size.width;
        const double y = bounds.y + (bounds.height - size.height) / 2.0;
        const Rect2Dd track(x, y, size.width, size.height);
        const bool on = item.checked;
        const double radius = size.height / 2.0;
        // Pointed at, or reached with the keyboard: a ring just outside the track.
        if (index == activeIndex) {
            const Color ring(style.textColor.r, style.textColor.g, style.textColor.b, 110);
            ctx->DrawFilledRectangle(Rect2Dd(x - 3.0, y - 3.0, size.width + 6.0, size.height + 6.0),
                                     Colors::Transparent, 1.5f, ring, static_cast<float>(radius + 3.0));
        }
        ctx->DrawFilledRectangle(track, on ? style.switchOnColor : style.switchOffColor,
                                 0.0f, Colors::Transparent, static_cast<float>(radius));
        // The thumb at the end the state names: right when on, left when off.
        const double thumbRadius = radius - 2.0;
        const double thumbX = on ? x + size.width - radius : x + radius;
        ctx->DrawFilledCircle(Point2Dd(thumbX, y + radius), static_cast<float>(thumbRadius),
                              style.switchThumbColor, Colors::Transparent, 0.0f);
        // The state's text in the rest of the track.
        const std::string& text = on ? item.switchOnText : item.switchOffText;
        if (text.empty()) return;
        const FontStyle font = SwitchFont(item.font.value_or(style.font));
        ctx->PushState();
        ctx->SetFontStyle(font);
        const int textWidth = ctx->GetTextLineWidth(text);
        const double room = size.width - 2.0 * radius;           // the track less the thumb's end
        const double freeX = on ? x + 2.0 : x + 2.0 * radius - 2.0;
        const double textX = freeX + std::max(0.0, (room - textWidth) / 2.0);
        const int textY = ctx->TextTopCentredOnCaps(track, font);
        ctx->SetTextPaint(style.switchTextColor);
        ctx->DrawText(text, Point2Dd(textX, textY));
        ctx->PopState();
    }

    void UltraCanvasMenu::RenderCheckbox(const MenuItemData &item, const Point2Di &position, IRenderContext *ctx) {
        // DrawFilledRectangle / DrawFilledCircle keep the 1px outline inside
        // the given box, on whole pixels, so its centre is position + iconSize / 2.
        const double size = static_cast<double>(style.iconSize);
        const Point2Dd center(position.x + size / 2.0, position.y + size / 2.0);
        const bool round = item.type == MenuItemType::Radio
                ? style.radioShape == MenuRadioShape::Round
                : style.checkboxShape == MenuCheckboxShape::Round;

        // Outlined in the muted secondary colour, not the panel's border
        // colour: that is a faint hairline, too light to read as a box.
        const Color outline = item.enabled ? style.shortcutColor : style.disabledTextColor;
        if (round) {
            ctx->DrawFilledCircle(center, static_cast<float>(size / 2.0),
                                  Colors::Transparent, outline, 1.0f);
        } else {
            Rect2Dd checkRect(position.x, position.y, size, size);
            ctx->DrawFilledRectangle(checkRect, Colors::Transparent, 1, outline,
                                     ThemeCorners(ThemeRadius::Mark, checkRect.width, checkRect.height));
        }

        if (item.checked) {
            Color markColor = item.enabled ? style.textColor : style.disabledTextColor;

            if (item.type == MenuItemType::Checkbox) {
                // Draw checkmark. In a box it reaches into the corners; in a
                // circle there are no corners, so it is drawn smaller and
                // centred, clear of the ring.
                ctx->SetStrokePaint(markColor);
                ctx->SetStrokeWidth(2.0f);
                Point2Dd p1, p2, p3;
                if (round) {
                    p1 = Point2Dd(position.x + size * 0.27, position.y + size * 0.52);
                    p2 = Point2Dd(position.x + size * 0.44, position.y + size * 0.69);
                    p3 = Point2Dd(position.x + size * 0.73, position.y + size * 0.33);
                } else {
                    p1 = Point2Dd(position.x + 3, position.y + style.iconSize / 2);
                    p2 = Point2Dd(position.x + style.iconSize / 2, position.y + style.iconSize - 3);
                    p3 = Point2Dd(position.x + style.iconSize - 3, position.y + 3);
                }
                ctx->DrawLine(p1, p2);
                ctx->DrawLine(p2, p3);
            } else {
                // Draw the radio dot: a filled disc, not a stroked ring, so it
                // has no hole at small sizes and the same centre as the outline.
                ctx->DrawFilledCircle(center, static_cast<float>(size / 4.0), markColor, Colors::Transparent, 0.0f);
            }
        }
    }

    void UltraCanvasMenu::RenderSubmenuArrow(const Point2Di &position, IRenderContext *ctx) {
        ctx->SetStrokePaint(style.textColor);
        ctx->SetStrokeWidth(1.5f);

        if (orientation == MenuOrientation::Vertical) {
            // Right arrow
            Point2Di p1(position.x - 3, position.y - 4);
            Point2Di p2(position.x + 3, position.y);
            Point2Di p3(position.x - 3, position.y + 4);
            ctx->DrawLine(p1, p2);
            ctx->DrawLine(p2, p3);
        } else {
            // Down arrow
            Point2Di p1(position.x - 4, position.y - 3);
            Point2Di p2(position.x, position.y + 3);
            Point2Di p3(position.x + 4, position.y - 3);
            ctx->DrawLine(p1, p2);
            ctx->DrawLine(p2, p3);
        }
    }

    void UltraCanvasMenu::RenderIcon(UCImage &icon, const MenuItemData &item, const Rect2Dd &rect,
                                     const Color &textColor, IRenderContext *ctx) {
        // A symbolic icon takes the label's colour, as text does: light on a
        // dark menu, greyed with a disabled label.
        const bool tint = style.tintIcons || style.iconTint == MenuIconTint::AllIcons ||
                          (style.iconTint == MenuIconTint::Symbolic && IsSymbolicIcon(icon, rect, ctx));
        if (tint) {
            ctx->DrawMask(textColor, icon, rect, ImageFitMode::Contain);
            return;
        }
        // In its own colours; a disabled item's icon is faded with its
        // label, as a disabled button's is.
        if (!item.enabled) {
            ctx->PushState();
            ctx->SetAlpha(0.35f);
        }
        ctx->DrawImage(icon, rect, ImageFitMode::Contain);
        if (!item.enabled) ctx->PopState();
    }


    PopupShadow UltraCanvasMenu::GetPopupShadow() const {
        PopupShadow shadow;
        if (!style.showShadow || menuType == MenuType::Menubar) return shadow;
        shadow.color = style.shadowColor;
        shadow.blur = std::max(0, style.shadowBlur);
        shadow.offset = style.shadowOffset;
        shadow.cornerRadius = ThemeCorners(static_cast<float>(style.borderRadius));
        return shadow;
    }

    int UltraCanvasMenu::GetItemUnderPointer(const UCEvent & ev) const {
        // Check if position is within menu bounds
        Rect2Di bnds = GetBoundsInWindow();
        if (!bnds.Contains(ev.pointerWindow) || IsOverScrollbar(ev)) {
            return -1;
        }

        // For horizontal menus, iterate through items by X position
        if (orientation == MenuOrientation::Horizontal) {
            int currentX = bnds.x;

            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                if (!items[i].visible) continue;

                int itemWidth = CalculateItemWidth(items[i]) + style.paddingLeft + style.paddingRight;
                if (items[i].type == MenuItemType::Checkbox || items[i].type == MenuItemType::Radio ||
                    !items[i].iconPath.empty()) {
                    itemWidth += style.iconSpacing;
                }

                if (ev.pointerWindow.x >= currentX && ev.pointerWindow.x < currentX + itemWidth) {
                    return i;
                }

                currentX += itemWidth;
            }
        } else {
            // For vertical menus, iterate through items by Y position. The
            // panel's padding above the first row and below the last is no
            // item's; the inset beside a row is that row's.
            int currentY = bnds.y + GetContentTop() - scrollOffsetPixels;

            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                if (!items[i].visible) continue;

                int itemHeight = GetRowHeight(items[i]);

                if (ev.pointerWindow.y >= currentY && ev.pointerWindow.y < currentY + itemHeight) {
                    return i;
                }

                currentY += itemHeight;
            }
        }

        return -1;
    }

    void UltraCanvasMenu::OnPopupClosed(ClosePopupReason reason) {
        // CloseMenutree() below can release the last external shared_ptr to *this
        // (the menubar resets its activeSubmenu ref); pin lifetime for the rest of this method.
        auto selfGuard = shared_from_this();
        UltraCanvasTooltipManager::HideTooltip();
        if (reason == ClosePopupReason::ClickOutside) {
            CloseMenutree();
        } else {
            CloseAllSubmenus();
        }
        InvalidateLayout();
        scrollAnim.Cancel();
        StopAnimation();
        scrollOffsetPixels = 0;
        needsScrollbar = false;
        if (onMenuClosed) onMenuClosed();

        // Clear parent menu's reference to this submenu so it can be reopened
        auto parentMnu = parentMenu.lock();
        if (parentMnu && parentMnu->activeSubmenu.get() == this) {
            auto it = std::find(parentMnu->childMenus.begin(), parentMnu->childMenus.end(), parentMnu->activeSubmenu);
            if (it != parentMnu->childMenus.end()) {
                parentMnu->childMenus.erase(it);
            }
            parentMnu->activeSubmenu.reset();
        }

        UltraCanvasUIElement::OnPopupClosed(reason);
    }


    bool UltraCanvasMenu::HandleMouseMove(const UCEvent &event) {
        // Held, or pointed at: the bar's own, and no row's.
        if (needsScrollbar && menuScrollbar && menuScrollbar->TakeFromView(event)) return true;
        // On the way to the scrollbar, or on it: the row left last keeps its
        // highlight and its submenu.
        if (IsOverScrollbar(event)) return true;
        // The rows are gliding past: the one the pointer rests on when they
        // stop is not known yet. A submenu closed by the wheel makes some
        // systems report the pointer as moved, which it has not.
        if (scrollAnim.IsAnimating()) return true;

        int newHoveredIndex = GetItemUnderPointer(event);

        if (newHoveredIndex != activeIndex) {
            activeIndex = newHoveredIndex;

            if (onItemHovered && activeIndex >= 0) {
                onItemHovered(activeIndex);
            }
            RequestRedraw();

            // Drive per-item tooltip on hover transition
            UltraCanvasTooltipManager::HideTooltip();
            if (activeIndex >= 0 && activeIndex < static_cast<int>(items.size()) &&
                !items[activeIndex].tooltip.empty()) {
                UltraCanvasTooltipManager::UpdateAndShowTooltip(
                        GetWindow(), items[activeIndex].tooltip, event.pointerWindow);
            }

            // Auto-open submenu on hover (with delay)
            if (activeIndex >= 0 && activeIndex < static_cast<int>(items.size())) {
                const MenuItemData &item = items[activeIndex];
                if (item.HasSubmenu() && item.enabled) {
                    // In a complete implementation, you'd add a timer for submenu delay
                    OpenSubmenu(activeIndex);
                } else {
                    if (activeSubmenu && activeSubmenu->parentItemIndex != activeIndex) {
                        CloseActiveSubmenu();
                    }
                }
            }
        } else if (activeIndex >= 0 && activeIndex < static_cast<int>(items.size()) &&
                   !items[activeIndex].tooltip.empty()) {
            // Same item, mouse moved — track position for followCursor styles (no-op otherwise)
            UltraCanvasTooltipManager::UpdateTooltipPosition(event.pointerWindow);
        }
        if (newHoveredIndex >= 0) {
            return true;
        } else {
            auto parentMnu = parentMenu.lock();
            if (parentMnu) {
                parentMnu->HandleMouseMove(event);
            }
        }
        return false;
    }

    bool UltraCanvasMenu::HandleMouseDown(const UCEvent &event) {
        if (PressScrollbarUnderPointer(event)) return true;

        const auto menu = MenuToClick(event);
        if (!menu) return true;
        const int clickedIndex = menu->GetItemUnderPointer(event);
        if (clickedIndex >= 0 && clickedIndex < static_cast<int>(menu->items.size())) {
            menu->selectedIndex = clickedIndex;
            menu->RequestRedraw();
        }
        return true;
    }

    bool UltraCanvasMenu::HandleMouseUp(const UCEvent &event) {
        // Pin lifetime: ExecuteItem -> CloseMenutree may release the last
        // external shared_ptr to *this synchronously inside this call stack.
        auto selfGuard = shared_from_this();

        // The end of a press on the scrollbar, wherever it is let go.
        if (menuScrollbar && menuScrollbar->OnEvent(ForScrollbar(event))) return true;

        // The press ends here, whichever menu of the tree it was in and
        // wherever it is let go; released on the row it began on, it is a click.
        const auto menu = MenuToClick(event);
        const int pressedIndex = menu ? menu->selectedIndex : -1;
        for (auto pressed = std::static_pointer_cast<UltraCanvasMenu>(selfGuard); pressed;
             pressed = pressed->parentMenu.lock()) {
            if (pressed->selectedIndex < 0) continue;
            pressed->selectedIndex = -1;
            pressed->RequestRedraw();
        }
        if (!menu) return false;

        const int clickedIndex = menu->GetItemUnderPointer(event);
        if (clickedIndex >= 0 && clickedIndex == pressedIndex) menu->ExecuteItem(clickedIndex);
        return true;
    }

    bool UltraCanvasMenu::HandleKeyDown(const UCEvent &event) {

        switch (event.virtualKey) {
            case UCKeys::Up:
                NavigateUp();
                EnsureActiveItemVisible();
                RequestRedraw();
                return true;

            case UCKeys::Down:
                NavigateDown();
                EnsureActiveItemVisible();
                RequestRedraw();
                return true;

            case UCKeys::Left:
                if (orientation == MenuOrientation::Horizontal) {
                    NavigateLeft();
                } else {
                    CloseSubmenu();
                }
                RequestRedraw();
                return true;

            case UCKeys::Right:
                if (orientation == MenuOrientation::Horizontal) {
                    NavigateRight();
                } else {
                    OpenSubmenuFromKeyboard();
                }
                RequestRedraw();
                return true;

            case UCKeys::Space:
                // With a modifier it is somebody's shortcut (Super+Space is
                // the next keyboard layout), not the choice of this entry.
                if (event.ctrl || event.alt || event.meta) return false;
                [[fallthrough]];
            case UCKeys::Return:
                if (activeIndex >= 0) {
                    auto selfGuard = shared_from_this();   // ExecuteItem may destroy *this
                    ExecuteItem(activeIndex);
                    RequestRedraw();
                }
                return true;

            // Escape is not handled here: the application closes the topmost
            // popup on Escape before the key reaches any element, when its
            // PopupElementSettings::closeByEscapeKey is set (the default).

            default:
                break;
        }

        return false;
    }

    void UltraCanvasMenu::NavigateUp() {
        // With nothing to stop at - every entry disabled - the highlight stays.
        if (std::none_of(items.begin(), items.end(), IsNavigable)) return;

        do {
            activeIndex = (activeIndex <= 0) ? static_cast<int>(items.size()) - 1 : activeIndex - 1;
        } while (!IsNavigable(items[activeIndex]));
    }

    void UltraCanvasMenu::NavigateDown() {
        if (std::none_of(items.begin(), items.end(), IsNavigable)) return;

        do {
            activeIndex = (activeIndex >= static_cast<int>(items.size()) - 1) ? 0 : activeIndex + 1;
        } while (!IsNavigable(items[activeIndex]));
    }

    void UltraCanvasMenu::HighlightFirstItem() {
        activeIndex = -1;
        NavigateDown();
        RequestRedraw();
    }

    bool UltraCanvasMenu::HighlightFirstItemOf(UltraCanvasWindowBase& window, const Rect2Di& subject) {
        PopupElement* popup = window.GetActivePopupElement();
        auto* menu = popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
        if (!menu) return false;
        menu->HighlightFirstItem();
        // OpenMenu's point becomes an anchor that reaches up to the subject's
        // top. One opened for a widget, or somewhere else, is where it belongs.
        const Rect2Di point = menu->anchorRect;
        if (point.width == 0 && point.height == 0 && point.y > subject.y && point.y <= subject.y + subject.height) {
            menu->anchorRect = Rect2Di(point.x, subject.y, 1, point.y - subject.y);
            menu->InvalidateLayout();
        }
        return true;
    }

    bool UltraCanvasMenu::IsContextMenuKey(const UCEvent& event) {
        if (event.type != UCEventType::KeyDown || event.ctrl || event.alt || event.meta) return false;
        return (event.virtualKey == UCKeys::Menu && !event.shift) ||
               (event.virtualKey == UCKeys::F10 && event.shift);
    }

    UCEvent UltraCanvasMenu::ContextMenuEventAt(const UltraCanvasUIElement& element, const Point2Di& position) {
        UCEvent event;
        event.type = UCEventType::MouseDown;
        event.button = UCMouseButton::Right;
        event.pointer = position;
        const Point2Df origin = element.GetPositionInWindow();
        event.pointerWindow = Point2Di(static_cast<int>(origin.x) + position.x,
                                       static_cast<int>(origin.y) + position.y);
        event.pointerGlobal = event.pointerWindow;
        if (UltraCanvasWindowBase* window = element.GetWindow()) {
            int x = 0, y = 0;
            window->GetContentScreenOrigin(x, y);
            event.pointerGlobal = window->PhysicalToLogical(Point2Di(x, y));
            event.pointerGlobal.x += event.pointerWindow.x;
            event.pointerGlobal.y += event.pointerWindow.y;
        }
        return event;
    }

    void UltraCanvasMenu::OpenSubmenuFromKeyboard() {
        if (activeIndex >= 0 && activeIndex < static_cast<int>(items.size())) {
            const MenuItemData &item = items[activeIndex];
            if (item.HasSubmenu()) {
                OpenSubmenu(activeIndex);
                if (activeSubmenu) {
                    activeSubmenu->activeIndex = 0;
                }
            }
        }
    }

    void UltraCanvasMenu::CloseSubmenu() {
        CloseActiveSubmenu();
    }

    void UltraCanvasMenu::ExecuteItem(int index) {
        if (index < 0 || index >= static_cast<int>(items.size())) return;

        MenuItemData &item = items[index];
        if (!item.enabled) return;

        // A submenu entry may carry an action of its own (the Filer's
        // "Open with" opens the default application when clicked). Noted
        // before the action runs: it may dismiss the menu from inside its
        // own callback.
        const bool submenuAction = item.type == MenuItemType::Submenu &&
                                   static_cast<bool>(item.onClick);
        // A tick that asks to close the menu once toggled (closesMenu) -
        // read before the callbacks too, as one may rebuild the items.
        const bool closingTick = item.closesMenu &&
                (item.type == MenuItemType::Checkbox || item.type == MenuItemType::Radio);

        UltraCanvasTooltipManager::HideTooltip();

        // Handle different item types
        switch (item.type) {
            case MenuItemType::Action: {
                if (item.onClick) {
                    item.onClick();
                }
                PostMenuClick(this, item);
                break;
            }

            case MenuItemType::Checkbox: {
                item.checked = !item.checked;
                // Propagate checked state back to parent menu's subItems.
                // Note: for lambda-provided submenus (subItemsProvider), the submenu is
                // regenerated on every open — checked state does not persist here and
                // must be sourced from the caller's own model via the lambda.
                if (auto parent = parentMenu.lock()) {
                    if (parentItemIndex >= 0) {
                        auto &subItems = parent->items[parentItemIndex].subItems;
                        if (index < static_cast<int>(subItems.size())) {
                            subItems[index].checked = item.checked;
                        }
                    }
                }
                if (item.onToggle) {
                    item.onToggle(item.checked);
                }
                PostMenuClick(this, item);
                break;
            }

            case MenuItemType::Radio: {
                // Uncheck other radio items in the same group
                for (auto &otherItem: items) {
                    if (otherItem.type == MenuItemType::Radio &&
                        otherItem.radioGroup == item.radioGroup) {
                        otherItem.checked = false;
                    }
                }
                item.checked = true;
                // Propagate radio states back to parent menu's subItems
                if (auto parent = parentMenu.lock()) {
                    if (parentItemIndex >= 0) {
                        auto &subItems = parent->items[parentItemIndex].subItems;
                        for (size_t i = 0; i < items.size() && i < subItems.size(); i++) {
                            if (items[i].type == MenuItemType::Radio &&
                                items[i].radioGroup == item.radioGroup) {
                                subItems[i].checked = items[i].checked;
                            }
                        }
                    }
                }
                if (item.onClick) {
                    item.onClick();
                }
                PostMenuClick(this, item);
                break;
            }

            case MenuItemType::Header: {
                // A header's switch flips; the menu stays open, so the new
                // state shows and can be set back.
                if (!item.HasSwitch()) break;
                item.checked = !item.checked;
                const bool on = item.checked;
                auto toggle = item.onToggle;   // a copy: the callback may rebuild the items
                PostMenuClick(this, item);
                RequestRedraw();
                toggle(on);
                break;
            }

            case MenuItemType::Submenu:
                // Activating the parent entry runs its action; hovering has
                // already opened the child list, so both stay reachable.
                if (submenuAction) {
                    item.onClick();
                    PostMenuClick(this, item);
                } else {
                    OpenSubmenu(index);
                }
                break;

            default:
                break;
        }

        if (onItemSelected) {
            onItemSelected(index);
        }

        // An activated submenu entry (one with its own action) closes the
        // menu like a plain action would; one that only opened its child
        // list leaves the tree standing. A tick stays open unless its entry
        // asks to close (closesMenu).
        if ((item.type == MenuItemType::Action || submenuAction || closingTick) &&
            menuType != MenuType::Menubar) {
            CloseMenutree();
        }
    }

    Color UltraCanvasMenu::GetItemBackgroundColor(int index, const MenuItemData &item) const {
        if (!item.enabled || item.type == MenuItemType::Header ||
            item.type == MenuItemType::Separator) return Colors::Transparent;

        if (index == activeIndex) {
            return style.hoverColor;
        }

        if (index == selectedIndex) {
            return style.pressedColor;
        }

        return Colors::Transparent;
    }

    // ===== SCROLL SUPPORT =====

    void UltraCanvasMenu::CreateMenuScrollbar() {
        menuScrollbar = std::make_shared<UltraCanvasScrollbar>(
                GetIdentifier() + "_scroll", 0, 0, style.scrollbarStyle.Gutter(), 100,
                ScrollbarOrientation::Vertical);

        menuScrollbar->SetStyle(style.scrollbarStyle);
        menuScrollbar->SetView(this);

        menuScrollbar->onScrollChange = [this](int pos) {
            // The wheel's glide and the keys move the thumb after the rows:
            // that answer is no drag, and would stop the glide at its first step.
            if (pos == scrollOffsetPixels) return;
            int maxScroll = std::max(0, totalContentHeight - clampedMenuHeight);
            scrollAnim.Cancel();   // the scrollbar drives the position here
            scrollOffsetPixels = std::clamp(pos, 0, maxScroll);
            RequestRedraw();
        };
    }

    Rect2Di UltraCanvasMenu::GetScrollbarBounds() const {
        // Between the panel's top and bottom padding, clear of the corners.
        const int bw = std::max(0, style.borderWidth);
        const int width = style.scrollbarStyle.Gutter();
        return Rect2Di(static_cast<int>(finalBounds.width) - width - bw,
                       bw + style.paddingTop,
                       width,
                       static_cast<int>(finalBounds.height) - bw * 2 - style.paddingTop - style.paddingBottom);
    }

    bool UltraCanvasMenu::IsOverScrollbar(const UCEvent& event) const {
        if (!needsScrollbar || !menuScrollbar) return false;
        const Rect2Di bounds = GetBoundsInWindow();
        return bounds.Contains(event.pointerWindow) &&
               event.pointerWindow.x >= bounds.x + GetScrollbarBounds().x;
    }

    UCEvent UltraCanvasMenu::ForScrollbar(const UCEvent& event) const {
        const Rect2Di bounds = GetBoundsInWindow();
        const Rect2Di bar = GetScrollbarBounds();
        UCEvent local = event;
        local.pointer = Point2Di(event.pointerWindow.x - bounds.x - bar.x,
                                 event.pointerWindow.y - bounds.y - bar.y);
        return local;
    }

    std::shared_ptr<UltraCanvasMenu> UltraCanvasMenu::MenuUnderPointer(const UCEvent& event) {
        auto menu = std::static_pointer_cast<UltraCanvasMenu>(shared_from_this());
        while (menu && !menu->GetBoundsInWindow().Contains(event.pointerWindow)) menu = menu->parentMenu.lock();
        return menu;
    }

    std::shared_ptr<UltraCanvasMenu> UltraCanvasMenu::MenuToClick(const UCEvent& event) {
        auto menu = MenuUnderPointer(event);
        if (menu && menu.get() != this && menu->menuType == MenuType::Menubar) return nullptr;
        return menu;
    }

    bool UltraCanvasMenu::PressScrollbarUnderPointer(const UCEvent& event) {
        // Holds this menu too: as a submenu it is closed, and let go of by the
        // menu it came from, inside this call.
        const auto selfGuard = shared_from_this();
        const auto menu = MenuUnderPointer(event);
        if (!menu || !menu->IsOverScrollbar(event)) return false;
        menu->CloseSubmenuToScroll();
        menu->scrollAnim.Cancel();   // the hand on the thumb stops a glide
        menu->menuScrollbar->OnEvent(menu->ForScrollbar(event));
        return true;
    }

    void UltraCanvasMenu::CloseSubmenuToScroll() {
        if (!activeSubmenu) return;
        CloseActiveSubmenu();
        activeIndex = -1;
        RequestRedraw();
    }

    // Post-layout vertical clamp. The engine has already placed us at our requested
    // position with our full measured height; here we flip above / shrink + add a
    // scrollbar when we'd run off the bottom of the window. We mutate finalBounds
    // directly (frame-local) rather than calling SetElementSize/SetElementAbsolutePosition
    // — those would invalidate layout and re-run this every frame. Because Arrange()
    // re-derives the full size from the measure pass each time, recomputing the clamp here
    // is stable and survives window resizes.
    void UltraCanvasMenu::ClampMenuToWindow() {
        if (orientation != MenuOrientation::Vertical) return;

        auto win = GetWindow();
        if (!win) return;

        int windowHeight = win->GetHeight();
        // The menu was placed below its anchor (OpenMenu's point, or the
        // widget OpenMenuAnchored was given). Opened above, it ends anchorGap
        // above the anchor's top, so it never covers the anchor.
        int menuY = (int)finalBounds.y;
        int aboveBottom = menuY - (anchorRect.height + 2 * anchorGap);
        int fullHeight = (int)finalBounds.height;

        totalContentHeight = fullHeight;

        int spaceBelow = windowHeight - menuY;
        int spaceAbove = std::max(0, aboveBottom);

        const int minMenuHeight = style.RowHeight() * 3;

        if (fullHeight <= spaceBelow) {
            needsScrollbar = false;
            clampedMenuHeight = fullHeight;
        } else if (fullHeight <= spaceAbove) {
            // Flip above
            finalBounds.y = aboveBottom - fullHeight;
            needsScrollbar = false;
            clampedMenuHeight = fullHeight;
        } else if (anchorRect.width == 0 && anchorRect.height == 0 && fullHeight <= windowHeight) {
            // Opened at a point (a context menu), not under a widget: it fits
            // neither below nor above the point, but it fits the window - so
            // it moves up just as far as it has to, whole, with no scrollbar.
            // One entry more (a search's "Open path") used to tip it into a
            // scrollbar while the window had the room.
            finalBounds.y = windowHeight - fullHeight;
            needsScrollbar = false;
            clampedMenuHeight = fullHeight;
        } else {
            // Clamp to larger available space
            int availableHeight = std::max(spaceBelow, spaceAbove);
            clampedMenuHeight = std::max(minMenuHeight, availableHeight);
            needsScrollbar = true;

            if (spaceAbove > spaceBelow) {
                finalBounds.y = aboveBottom - clampedMenuHeight;
            }

            finalBounds.height = clampedMenuHeight;
            // The scrollbar runs beside the rows, not over their shortcuts:
            // the panel widens by it (ClampMenuToWindowHorizontal, next,
            // keeps it on the window).
            finalBounds.width += style.scrollbarStyle.Gutter();

            if (!menuScrollbar) CreateMenuScrollbar();
            menuScrollbar->SetContentSize(totalContentHeight);
            menuScrollbar->SetViewportSize(clampedMenuHeight);
            menuScrollbar->SetScrollPosition(scrollOffsetPixels);
            menuScrollbar->SetWindow(win);
        }
    }

    void UltraCanvasMenu::ClampMenuToWindowHorizontal() {
        auto win = GetWindow();
        if (!win) return;

        int windowWidth = win->GetWidth();
        int menuX = (int)finalBounds.x;
        int menuWidth = (int)finalBounds.width;

        // Anchored by its right edge: the menu was placed at the anchor's
        // left edge before it knew its width.
        if (anchorAlign == MenuAnchorAlign::Right) {
            menuX += anchorRect.width - menuWidth;
            finalBounds.x = std::max(0, menuX);
        }

        if (menuX + menuWidth > windowWidth) {
            int newX = windowWidth - menuWidth;
            if (newX < 0) newX = 0;
            finalBounds.x = newX;
        }
    }

    void UltraCanvasMenu::EnsureActiveItemVisible() {
        if (!needsScrollbar || activeIndex < 0) return;

        // The keyboard item's top in the panel before scrolling, and the
        // band of the panel rows are seen in: inside the border and padding.
        int itemY = GetItemY(activeIndex);
        int itemHeight = GetRowHeight(items[activeIndex]);
        const int viewTop = GetContentTop();
        const int viewBottom = clampedMenuHeight - style.borderWidth - style.paddingBottom;

        // Scroll up if item is above visible area
        // Revealing the focused item has to be true at once (the keyboard is
        // already on it), so it positions the list directly.
        scrollAnim.Cancel();
        if (itemY - scrollOffsetPixels < viewTop) {
            scrollOffsetPixels = itemY - viewTop;
        }
            // Scroll down if item is below visible area
        else if (itemY + itemHeight - scrollOffsetPixels > viewBottom) {
            scrollOffsetPixels = itemY + itemHeight - viewBottom;
        }

        int maxScroll = std::max(0, totalContentHeight - clampedMenuHeight);
        scrollOffsetPixels = std::clamp(scrollOffsetPixels, 0, maxScroll);

        if (menuScrollbar) {
            menuScrollbar->SetScrollPosition(scrollOffsetPixels);
        }
    }

    bool UltraCanvasMenu::HandleMouseWheel(const UCEvent &event) {
        // The menu under the pointer turns, not the submenu open beside it.
        const auto selfGuard = shared_from_this();   // as a submenu it closes inside this call
        const auto menu = MenuUnderPointer(event);
        if (menu && menu.get() != this) return menu->HandleMouseWheel(event);
        if (!needsScrollbar || !menu) return false;

        int delta = event.wheelDelta > 0 ? -style.RowHeight() : style.RowHeight();
        int maxScroll = std::max(0, totalContentHeight - clampedMenuHeight);
        // At the end already: the rows stay, and so does the submenu.
        if (!scrollAnim.IsAnimating() && scrollOffsetPixels == (delta < 0 ? 0 : maxScroll)) return true;
        CloseSubmenuToScroll();
        if (!scrollAnim.IsBound()) BindScrollAnimator();
        // Glide to the new position; each eased step repaints and carries the
        // scrollbar thumb with it (see UltraCanvasSmoothScroll.h).
        scrollAnim.AnimateBy(delta, 0, maxScroll);
        return true;
    }

    // Each eased step of a wheel glide is written here, so the list, the
    // scrollbar thumb and the repaint stay in step exactly as they do when the
    // offset is set directly.
    void UltraCanvasMenu::BindScrollAnimator() {
        scrollAnim.Bind([this] { return static_cast<double>(scrollOffsetPixels); },
                        [this](double v) {
                            scrollOffsetPixels = static_cast<int>(std::lround(v));
                            if (menuScrollbar) menuScrollbar->SetScrollPosition(scrollOffsetPixels);
                            RequestRedraw();
                        });
    }

    void UltraCanvasMenu::StartAnimation() {
        StopAnimation();
        if (style.animationDuration <= 0.0f) return;   // nothing to fade: drawn in full
        animationStartTime = std::chrono::steady_clock::now();
        animationProgress = 0.0f;
        // Hidden before the first frame shows it, then about every frame a
        // step more opaque until the fade is complete. A step only composites
        // the window again; the menu is not repainted. Without an application
        // (headless) there is no timer, and each Render() moves the fade on
        // as far as the clock has got.
        ApplyAnimationOpacity();
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            animationTimerId = app->StartTimer(16, true, [this](TimerId) {
                UpdateAnimation();
                ApplyAnimationOpacity();
                if (animationProgress >= 1.0f) StopAnimation();
            });
        }
    }

    void UltraCanvasMenu::ApplyAnimationOpacity() {
        // Only an open popup has an opacity on its window; a closed menu's
        // window pointer is not used.
        if (window && isPopup) window->SetPopupOpacity(*this, animationProgress);
    }

    void UltraCanvasMenu::UpdateAnimation() {
        if (style.animationDuration <= 0.0f) {
            animationProgress = 1.0f;
            return;
        }
        const float elapsedSeconds = std::chrono::duration<float>(
                std::chrono::steady_clock::now() - animationStartTime).count();
        animationProgress = std::clamp(elapsedSeconds / style.animationDuration, 0.0f, 1.0f);
    }

    void UltraCanvasMenu::StopAnimation() {
        animationProgress = 1.0f;
        ApplyAnimationOpacity();
        if (animationTimerId == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(animationTimerId);
        animationTimerId = InvalidTimerId;
    }

    void UltraCanvasMenu::AddItem(const MenuItemData &item) {
        items.push_back(item);
        InvalidateLayout();
    }

    // The kept layouts and widths move with the entries, so an insertion or
    // a removal rebuilds nothing for the entries that only shifted.
    void UltraCanvasMenu::InsertItem(int index, const MenuItemData &item) {
        if (index >= 0 && index <= static_cast<int>(items.size())) {
            items.insert(items.begin() + index, item);
            if (index < static_cast<int>(entryCaches.size())) entryCaches.emplace(entryCaches.begin() + index);
            InvalidateLayout();
        }
    }

    void UltraCanvasMenu::RemoveItem(int index) {
        if (index >= 0 && index < static_cast<int>(items.size())) {
            items.erase(items.begin() + index);
            if (index < static_cast<int>(entryCaches.size())) entryCaches.erase(entryCaches.begin() + index);
            InvalidateLayout();
        }
    }

    void UltraCanvasMenu::UpdateItem(int index, const MenuItemData &item) {
        if (index >= 0 && index < static_cast<int>(items.size())) {
            items[index] = item;
            InvalidateLayout();
        }
    }

    void UltraCanvasMenu::Clear() {
        items.clear();
        entryCaches.clear();
        CloseAllSubmenus();
        InvalidateLayout();
    }

    MenuItemData *UltraCanvasMenu::GetItem(int index) {
        if (index >= 0 && index < static_cast<int>(items.size())) {
            return &items[index];
        }
        return nullptr;
    }


    MenuStyle MenuStyle::FromTheme(const UltraCanvasTheme& theme, const MenuStyle& base) {
        MenuStyle s = base;
        const ThemeRoles& r = theme.roles;
        // the entries in the interface font at the body size, as the
        // desktops' menus are; an entry with a font of its own keeps it
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.font.fontFamily = body.fontFamily;
        s.font.fontSize = body.fontSize;
        s.backgroundColor = r.raised;
        s.borderColor = r.line;
        s.hoverColor = r.hover;
        s.hoverTextColor = r.ink;
        s.pressedColor = r.pressed;
        s.selectedColor = r.accentSoft;
        s.separatorColor = r.line;
        s.textColor = r.ink;
        s.shortcutColor = r.inkMuted;
        s.disabledTextColor = r.inkFaint;
        // The title: the ink a shade lighter - dark grey on a light menu,
        // light grey on a dark one - on a band darker than the panel.
        s.headerTextColor = Color(r.ink.r, r.ink.g, r.ink.b, 200);
        s.headerBackgroundColor = Color(0, 0, 0, theme.dark ? 70 : 22);
        // and the bar of a menu too long for the screen: the light look's
        // grey bar stood out down the side of a dark menu
        s.scrollbarStyle = ScrollbarStyle::FromTheme(theme, base.scrollbarStyle);
        return s;
    }
}

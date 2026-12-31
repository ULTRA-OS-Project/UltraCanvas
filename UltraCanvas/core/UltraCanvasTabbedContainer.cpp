// core/UltraCanvasTabbedContainer.cpp
// Enhanced tabbed container component with overflow dropdown and search functionality
// Version: 2.17.0 - the corners and the focus line are the theme's
// Version: 2.16.1 - the alphabetical overflow list: names are in the order of the interface's language, accents with their letter
// Version: 2.16.0 - the Modern style's line at either edge of the tab; the open tab's own modified dot
// Version: 2.14.0 - the overflow list and its search popup follow SetOverflowListOrder; every tab
//                  carries when it was last opened or added (lastUsedSerial)
// Version: 2.13.0 - FocusTabStrip, the focus ring round the open tab while the strip has the keyboard
// Version: 2.12.0 - SetIconAfterTitle: the icon drawn at the tab's right end, after the title
// Version: 2.11.1 - tab titles and the drag ghost's title are centred on their capitals
// Version: 2.11.0 - ApplyTheme: the tabs from the theme roles
// Version: 2.10.0 - the overflow list opens anchored to its button: above it when there
//                  is no room below
// Version: 2.9.0 - the Modern style's indicator line has a colour and a thickness of its own
// Version: 2.8.0 - drag reorder on vertical bars, auto-scroll at the strip's ends, a pill ghost
// Version: 2.7.0 - a truncated title fills its width, one X weight, the open tab's own X colour
// Version: 2.6.0 - TabStyle::Pill: capsules floating in the bar, the open one outlined
// Version: 2.4.0 - a tab switch is announced to screen readers as a new name
// Version: 2.2.0 - Arrange takes its box without a block-layout pass over the tab
//                 contents, which reset the active page's scroll position on a resize
// Version: 2.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasControlFrame.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>

namespace UltraCanvas {

    UltraCanvasTabbedContainer::UltraCanvasTabbedContainer(const std::string &elementId, float posX,
                                                           float posY, float w, float h)
            : UltraCanvasContainer(elementId, posX, posY, w, h) {
        InitializeOverflowDropdown();
        ApplyThemeIfFollowing();
    }

    UltraCanvasTabbedContainer::~UltraCanvasTabbedContainer() {
        // The auto-scroll timer calls back into this element; it must not
        // outlive it.
        StopDragAutoScroll();
    }

    void UltraCanvasTabbedContainer::SetBounds(const Rect2Df& b) {
        UltraCanvasContainer::SetBounds(b);
        InvalidateTabbar();
    }

    // CSS layout entry point. The tabbed container is externally sized (explicit
    // w/h or stretched by its parent), so no custom measure is needed. We take our
    // finalBounds from the engine, then run the tab-bar layout and arrange the
    // ACTIVE tab's content subtree into the content area. We intentionally do NOT
    // delegate to the base container's child-flow: tab contents are overlaid (only
    // one visible), so flowing/stacking all of them would be wrong and would
    // inflate the container's scroll range.
    void UltraCanvasTabbedContainer::Arrange(const Rect2Df& finalRect,
                                             const CSSLayout::LayoutContext& ctx) {
        // Take the box only. The ordinary block layout would first stack the
        // tab contents, each as tall as its content - and in that throwaway
        // pass every scroll view in the active tab saw a viewport as tall as
        // what it holds and was clamped to the top: a resize sent a scrolled
        // page back to its start. The active content and the overflow button
        // are placed below; a hidden page is laid out when it is switched to
        // (SetActiveTab).
        ArrangeOwnBox(finalRect);

        // Deterministic tab-bar layout (GetTabAreaBounds no longer mutates finalBounds).
        CalculateLayout();
        UpdateOverflowDropdown();
        EnsureTabVisible(activeTabIndex);
        PackTabBar();
        CalculateLayout();
        UpdateContentVisibility();
        PositionOverflowDropdown();
        tabbarLayoutDirty = false;

        // Arrange ONLY the active tab's content into the content area so its subtree
        // lays out at the right size. Inactive contents are hidden and skipped.
        // A detached host owns its children's layout, so there is nothing to do
        // here beyond the visibility switch UpdateContentVisibility() just made.
        if (!contentHost && activeTabIndex >= 0 && activeTabIndex < (int)tabs.size()) {
            if (auto* content = tabs[activeTabIndex]->content.get()) {
                Rect2Di cb = GetContentAreaBounds();
                // Drop any stale (indefinite-height) measurement / grid-track state cached on
                // this subtree during the base block pass or a previous tab activation, so the
                // Exact re-measure below actually recomputes. (InvalidateLayout only bubbles
                // UP, never down to the tab content, so a switched-to grid/flex tab would
                // otherwise reuse collapsed rows and render its children stacked at the origin.)
                content->InvalidateSubtree();
                CSSLayout::MeasureConstraints mc{
                        { CSSLayout::ConstraintMode::Exact, (float)cb.width },
                        { CSSLayout::ConstraintMode::Exact, (float)cb.height } };
                content->Measure(mc, ctx);
                content->Arrange(Rect2Df(cb.x, cb.y, cb.width, cb.height), ctx);
            }
        }

        // The overflow button is a real child but is painted manually; arrange it
        // (and any subtree) at the rect PositionOverflowDropdown() just set.
        if (overflowButton && overflowDropdownVisible) {
            Rect2Df ob = overflowButton->GetBounds();
            CSSLayout::MeasureConstraints mc{
                    { CSSLayout::ConstraintMode::Exact, ob.width },
                    { CSSLayout::ConstraintMode::Exact, ob.height } };
            overflowButton->Measure(mc, ctx);
            overflowButton->Arrange(ob, ctx);
        }
    }

    void UltraCanvasTabbedContainer::SetTabHeight(int th) {
        tabHeight = th;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetTabMinWidth(int w) {
        tabMinWidth = w;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetTabMaxWidth(int w) {
        tabMaxWidth = w;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetOverflowDropdownPosition(OverflowDropdownPosition position) {
        if (position != OverflowDropdownPosition::Off &&
            (tabPosition == TabPosition::Left || tabPosition == TabPosition::Right)) {
            std::cerr << "UltraCanvasTabbedContainer: Overflow dropdown not supported "
                         "for vertical tabs" << std::endl;
        }
        overflowDropdownPosition = position;
        showOverflowDropdown = (position != OverflowDropdownPosition::Off);
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetOverflowDropdownWidth(int width) {
        overflowDropdownWidth = std::max(16, width);
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetOverflowListOrder(OverflowListOrder order) {
        if (overflowListOrder == order) return;
        overflowListOrder = order;
        HideOverflowListMenu();      // an open list would show the old order
        UpdateOverflowDropdown();
    }

    std::vector<int> UltraCanvasTabbedContainer::GetOverflowListIndices() const {
        std::vector<int> indices;
        for (int i = 0; i < (int)tabs.size(); i++) {
            if (tabs[i]->visible) indices.push_back(i);
        }
        switch (overflowListOrder) {
            case OverflowListOrder::RecentFirst:
                std::stable_sort(indices.begin(), indices.end(), [this](int a, int b) {
                    return tabs[a]->lastUsedSerial > tabs[b]->lastUsedSerial;
                });
                break;
            case OverflowListOrder::Alphabetical:
                std::stable_sort(indices.begin(), indices.end(), [this](int a, int b) {
                    return UltraLocalisation::CompareText(tabs[a]->title, tabs[b]->title) < 0;
                });
                break;
            case OverflowListOrder::TabOrder:
            default:
                break;
        }
        return indices;
    }

    void UltraCanvasTabbedContainer::SetDropdownSearchEnabled(bool enabled) {
        enableDropdownSearch = enabled;
        if (!enabled) {
            ClearDropdownSearch();
        }
        UpdateOverflowDropdown();
    }

    void UltraCanvasTabbedContainer::SetDropdownSearchThreshold(int threshold) {
        dropdownSearchThreshold = std::max(1, threshold);
    }

    void UltraCanvasTabbedContainer::ClearDropdownSearch() {
        dropdownSearchText = "";
        dropdownSearchActive = false;
        HideSearchAutoComplete();
    }

    void UltraCanvasTabbedContainer::SetShowNewTabButton(bool show) {
        showNewTabButton = show;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetNewTabButtonPosition(NewTabButtonPosition position) {
        newTabButtonPosition = position;
        InvalidateTabbar();
    }

    int UltraCanvasTabbedContainer::AddTab(const std::string &title, std::shared_ptr<UltraCanvasUIElement> content) {
        auto tab = std::make_unique<TabData>(title);
        tab->content = content;
        tab->lastUsedSerial = ++tabUseCounter;   // a new tab counts as used

        if (content) {
            AttachTabContent(content);
            content->SetVisible(false);
        }

        tabs.push_back(std::move(tab));

        if (activeTabIndex == -1) {
            activeTabIndex = 0;
            UpdateContentVisibility();
        }

        InvalidateTabbar();
        UpdateOverflowDropdown();
        return (int)tabs.size() - 1;
    }

    void UltraCanvasTabbedContainer::RemoveTab(int index) {
        if (index < 0 || index >= (int)tabs.size()) return;

        if (onTabClose && !onTabClose(index)) {
            return;
        }

        if (tabs[index]->content) {
            DetachTabContent(tabs[index]->content);
        }

        tabs.erase(tabs.begin() + index);

        if (activeTabIndex >= (int)tabs.size()) {
            activeTabIndex = (int)tabs.size() - 1;
        }

        InvalidateTabbar();

        if (activeTabIndex >= 0) {
            for (int i = activeTabIndex; i >= 0; i--) {
                if (tabs[i]->enabled) {
                    SetActiveTab(i);
                    break;
                }
            }
        }

        UpdateOverflowDropdown();
    }

    void UltraCanvasTabbedContainer::SetTabContent(int index,
                                                   std::shared_ptr<UltraCanvasUIElement> content) {
        if (index < 0 || index >= (int)tabs.size()) return;
        if (tabs[index]->content == content) return;
        if (tabs[index]->content) {
            DetachTabContent(tabs[index]->content);
        }
        tabs[index]->content = content;
        if (content) {
            AttachTabContent(content);
            content->SetVisible(activeTabIndex == index);
        }
        InvalidateTabbar();
    }

    // ===== DETACHED CONTENT AREA =====

    void UltraCanvasTabbedContainer::AttachTabContent(
            const std::shared_ptr<UltraCanvasUIElement>& content) {
        if (!content) return;
        if (contentHost) contentHost->AddChild(content);
        else AddChild(content);
    }

    void UltraCanvasTabbedContainer::DetachTabContent(
            const std::shared_ptr<UltraCanvasUIElement>& content) {
        if (!content) return;
        if (contentHost) contentHost->RemoveChild(content);
        else RemoveChild(content);
    }

    void UltraCanvasTabbedContainer::SetContentHost(
            const std::shared_ptr<UltraCanvasContainer>& host) {
        if (contentHost == host) return;
        // Hand the pages that already exist over to their new owner, so the host
        // can be set either before or after the tabs are added.
        for (auto& tab : tabs) DetachTabContent(tab->content);
        contentHost = host;
        for (auto& tab : tabs) AttachTabContent(tab->content);
        UpdateContentVisibility();
        InvalidateTabbar();
    }

    std::shared_ptr<UltraCanvasUIElement>
    UltraCanvasTabbedContainer::GetTabContent(int index) const {
        if (index < 0 || index >= (int)tabs.size()) return nullptr;
        return tabs[index]->content;
    }

    void UltraCanvasTabbedContainer::SetActiveTab(int index) {
        if (index < 0 || index >= (int)tabs.size() || !tabs[index]->enabled) return;

        int oldIndex = activeTabIndex;
        activeTabIndex = index;
        tabs[index]->lastUsedSerial = ++tabUseCounter;
        if (oldIndex != index && GetAccessibleNameOverride().empty()) {
            NotifyAccessibility(AccessibilityEventType::NameChanged);   // named after the open tab
        }

        EnsureTabVisible(index);
        UpdateContentVisibility();

        // Lay out the newly-active content immediately. A deferred window relayout
        // does not reliably re-arrange a nested TabbedContainer on a mere tab switch
        // (the InvalidateLayout bubble does not trigger an Arrange of this subtree),
        // so the new tab's content would otherwise stay at its un-arranged constructor
        // positions and render blank. Doing it here guarantees a correct layout the
        // instant the tab changes, against the current content-area bounds.
        if (auto* content = tabs[index]->content.get()) {
            if (contentHost) {
                // The host lays its children out itself; the page only has to
                // drop the measurements it cached while it was hidden, and the
                // host has to be told to run its layout again.
                content->InvalidateSubtree();
                contentHost->InvalidateLayout();
                contentHost->RequestRedraw();
            } else if (GetWidth() > 0 && GetHeight() > 0) {
                content->InvalidateSubtree();
                CSSLayout::LayoutContext lctx;
                if (auto* w = GetWindow()) {
                    lctx.viewportWidth  = (float)w->GetWidth();
                    lctx.viewportHeight = (float)w->GetHeight();
                }
                Rect2Di cb = GetContentAreaBounds();
                CSSLayout::MeasureConstraints mc{
                        { CSSLayout::ConstraintMode::Exact, (float)cb.width },
                        { CSSLayout::ConstraintMode::Exact, (float)cb.height } };
                content->Measure(mc, lctx);
                content->Arrange(Rect2Df(cb.x, cb.y, cb.width, cb.height), lctx);
            }
        }

        // Re-run layout (arranges the newly active content) AND invalidate the whole
        // element so the CONTENT region repaints — not just the tab strip. Without
        // this the header changed but the content area kept the previous tab.
        InvalidateTabbar();

        if (onTabChange) onTabChange(oldIndex, index);
        if (onTabSelect) onTabSelect(index);
    }

    void UltraCanvasTabbedContainer::SetTabIcon(int index, const std::string& iconPath) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->iconPath = iconPath;
            tabs[index]->hasIcon = !iconPath.empty() || tabs[index]->iconImage != nullptr;
            InvalidateTabbar();
        }
    }
    void UltraCanvasTabbedContainer::SetTabIconImage(int index, std::shared_ptr<UCImage> image) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->iconImage = std::move(image);
            tabs[index]->hasIcon = tabs[index]->iconImage != nullptr || tabs[index]->iconAnimation != nullptr || !tabs[index]->iconPath.empty();
            InvalidateTabbar();
        }
    }
    void UltraCanvasTabbedContainer::SetTabIconAnimation(int index, std::shared_ptr<UCImage> animated) {
        if (index < 0 || index >= (int)tabs.size())
            return;
        auto* tab = tabs[index].get();
        tab->iconAnimation.reset();
        if (animated && animated->IsAnimated()) {
            if (auto anim = animated->GetAnimation()) {
                auto controller = std::make_shared<UCImageAnimationController>();
                controller->SetAnimation(anim);
                controller->SetLoopForever(true);
                controller->onFrameChanged = [this]() { InvalidateTabbar(); };
                controller->Play();
                tab->iconAnimation = std::move(controller);
            }
        }
        tab->hasIcon = tab->iconAnimation != nullptr || tab->iconImage != nullptr || !tab->iconPath.empty();
        InvalidateTabbar();
    }

    std::string UltraCanvasTabbedContainer::GetTabIcon(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->iconPath;
        }
        return "";
    }

    void UltraCanvasTabbedContainer::SetTabBadge(int index, const std::string& text, bool show) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->badgeText = text;
            tabs[index]->showBadge = show && (!text.empty());
            InvalidateTabbar();
        }
    }

    void UltraCanvasTabbedContainer::SetTabBadgeColor(int index, const Color &color)
    {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->badgeBackgroundColor = color;
            InvalidateTabbar();
        }
    }

    void UltraCanvasTabbedContainer::ClearTabBadge(int index) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->badgeText = "";
            tabs[index]->showBadge = false;
            InvalidateTabbar();
        }
    }

    std::string UltraCanvasTabbedContainer::GetTabBadgeText(int index) {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->badgeText;
        }
        return std::string();
    }

    bool UltraCanvasTabbedContainer::IsTabBadgeVisible(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->showBadge;
        }
        return false;
    }

    void UltraCanvasTabbedContainer::InitializeOverflowDropdown() {
        overflowButton = std::make_shared<UltraCanvasButton>(
                GetIdentifier() + "_overflow", 0, 0, overflowDropdownWidth, tabHeight, "");
        overflowButton->SetIcon(NormalizePath(GetResourcesDir()+"media/icons/arrow_down_solid.svg"));
        AddChild(overflowButton);
        overflowButton->SetVisible(false);
        overflowButton->SetBorder(0, Colors::Transparent);

        overflowButton->onClick = [this]() {
            OpenOverflowList();
        };

        // Create AutoComplete for tab search
        searchAutoComplete = std::make_shared<UltraCanvasAutoComplete>(
                GetIdentifier() + "_search", 0, 0, 200, 28);
        searchAutoComplete->SetPlaceholder("Search tabs...");
        searchAutoComplete->SetMinCharsToTrigger(0);
        searchAutoComplete->SetShowPlaceholderAlways(true);
        searchAutoComplete->SetCloseOnSelect(true);
        // searchAutoComplete->SetVisible(false);
        // AddChild(searchAutoComplete);

        AutoCompleteStyle acStyle;
        acStyle.maxVisibleItems = 999;  // Maximize to window height
        searchAutoComplete->SetAutocompleteStyle(acStyle);

        searchAutoComplete->onItemSelected = [this](int index, const AutoCompleteItem& item) {
            int tabIndex = item.value.empty() ? index : std::stoi(item.value);
            if (tabIndex >= 0 && tabIndex < (int)tabs.size()) {
                SetActiveTab(tabIndex);
            }
            HideSearchAutoComplete();
        };

        searchAutoComplete->onAutocompletePopupClosed = [this]() {
            HideSearchAutoComplete();
        };
    }

    void UltraCanvasTabbedContainer::UpdateOverflowDropdown() {
        PopulateSearchAutoComplete();
        PositionOverflowDropdown();
    }

    void UltraCanvasTabbedContainer::UpdateOverflowDropdownVisibility() {
        bool needed = CheckIfOverflowDropdownNeeded();
        overflowDropdownVisible = showOverflowDropdown && needed;

        if (overflowButton) {
            overflowButton->SetVisible(overflowDropdownVisible);
        }

        if (overflowDropdownVisible) {
            UpdateOverflowDropdown();
        }
    }

    bool UltraCanvasTabbedContainer::CheckIfOverflowDropdownNeeded() {
        if (!showOverflowDropdown || overflowDropdownPosition == OverflowDropdownPosition::Off) {
            return false;
        }

        // The overflow dropdown is not supported for vertical tab layouts
        // (Left/Right). It produces a faulty display and is not usable there,
        // so it is deactivated regardless of the configured position.
        if (tabPosition == TabPosition::Left || tabPosition == TabPosition::Right) {
            return false;
        }

        if (enableTabScrolling && tabScrollOffset > 0) {
            return true;
        }

        Rect2Di tabBarBounds = GetTabBarBounds();
        bool isVertical = (tabPosition == TabPosition::Left || tabPosition == TabPosition::Right);
        int availableSpace = isVertical ? tabBarBounds.height : tabBarBounds.width;

        if (overflowDropdownPosition == OverflowDropdownPosition::Left) {
            availableSpace -= overflowDropdownWidth + tabSpacing;
        }

        if (showScrollButtons) {
            bool canPrev = activeTabIndex > 0;
            bool canNext = activeTabIndex < (int)tabs.size() - 1;
            if (canPrev) availableSpace -= 24;
            if (canNext) availableSpace -= 24;
        }

        if (showNewTabButton) {
            availableSpace -= GetNewTabButtonReservedSpace();
        }

        int totalTabSpace = 0;

        for (int i = 0; i < (int)tabs.size(); i++) {
            if (!tabs[i]->visible) continue;

            // For vertical tabs, each tab takes fixed tabHeight
            // For horizontal tabs, each tab takes calculated tabWidth
            int tabSize = isVertical ? tabHeight : CalculateTabWidth(i);
            totalTabSpace += tabSize + tabSpacing;

            if (totalTabSpace > availableSpace) {
                return true;
            }
        }

        return false;
    }

    void UltraCanvasTabbedContainer::PositionOverflowDropdown() {
        if (!overflowButton || !overflowDropdownVisible) return;

        Rect2Di tabBarBounds = GetTabBarBounds();

        switch (overflowDropdownPosition) {
            case OverflowDropdownPosition::Left:
                overflowButton->SetPosition(0, 0);
                break;

            case OverflowDropdownPosition::Right:
                overflowButton->SetPosition(tabBarBounds.width - overflowDropdownWidth, 0);
                break;

            default:
                break;
        }

        overflowButton->SetElementSize(Size2Df(overflowDropdownWidth, tabBarBounds.height));
    }

    void UltraCanvasTabbedContainer::OpenOverflowList() {
        if (UsesDropdownSearch()) {
            ShowSearchAutoComplete();
        } else {
            ShowOverflowListMenu();
        }
    }

    bool UltraCanvasTabbedContainer::UsesDropdownSearch() const {
        if (!enableDropdownSearch) return false;
        int listed = 0;
        for (const auto& tab : tabs) {
            if (tab->visible) ++listed;
        }
        return listed >= dropdownSearchThreshold;
    }

    // Too few tabs to be worth searching, or search turned off: the tabs as
    // a plain menu below the overflow button, the active one checked and the
    // disabled ones greyed out. Choosing an entry activates its tab.
    void UltraCanvasTabbedContainer::ShowOverflowListMenu() {
        if (!window || !overflowButton) return;
        if (!overflowListMenu) {
            overflowListMenu = CreateMenu(GetIdentifier() + "_overflowList", 0, 0, 0, 0);
            overflowListMenu->SetMenuType(MenuType::PopupMenu);
        } else {
            HideOverflowListMenu();
        }
        overflowListMenu->Clear();
        for (int i : GetOverflowListIndices()) {
            MenuItemData item = MenuItemData::Radio(tabs[i]->title, 1, i == activeTabIndex,
                                                    [this, i]() { SetActiveTab(i); });
            item.enabled = tabs[i]->enabled;
            overflowListMenu->AddItem(item);
        }

        // Below the button, like the search popup - or above it when there
        // is no room below; Escape and a click outside close it (the default
        // settings).
        const Point2Di buttonTopLeft = overflowButton->MapFromLocal(Point2Di(0, 0), nullptr);
        const Rect2Di button(buttonTopLeft.x, buttonTopLeft.y,
                             static_cast<int>(overflowButton->GetBounds().width),
                             static_cast<int>(overflowButton->GetBounds().height));
        overflowListMenu->OpenMenuAnchored(button, *window, PopupElementSettings(), 0);
    }

    void UltraCanvasTabbedContainer::HideOverflowListMenu() {
        if (overflowListMenu) overflowListMenu->CloseMenu();   // no-op when not open
    }

    void UltraCanvasTabbedContainer::ShowSearchAutoComplete() {
        if (!searchAutoComplete || !window || !overflowButton) return;

        PopulateSearchAutoComplete();

        // Position below the overflow button (container-relative coords)
        Rect2Di dropdownBounds = overflowButton->GetBounds();

        // Width based on longest tab name: fontSize * maxLen + padding, capped by container width
        int maxLen = 0;
        for (auto& tab : tabs) {
            int len = (int)tab->title.length();
            if (len > maxLen) maxLen = len;
        }
        auto acStyle = searchAutoComplete->GetAutoCompleteStyle();
        int containerWidth = GetBounds().width;
        int acWidth = std::min(containerWidth, std::max(200, static_cast<int>(acStyle.fontSize * maxLen + 12)));

        searchAutoComplete->SetSize(acWidth, 28);
        searchAutoComplete->SetText("");

        Point2Di searchAutoCompletePos(0, dropdownBounds.height);
        searchAutoCompletePos = overflowButton->MapFromLocal(searchAutoCompletePos, nullptr);
        window->OpenPopup(searchAutoCompletePos, *searchAutoComplete, PopupElementSettings());
        searchAutoComplete->SetFocus(true);

        dropdownSearchActive = true;
    }

    void UltraCanvasTabbedContainer::HideSearchAutoComplete() {
        if (!searchAutoComplete) return;
        // Turning search off on a container that is in no window yet (the
        // CreateTabbedContainerWithDropdown factory does) has nothing to close,
        // and no window to call through.
        if (window) window->ClosePopup(*searchAutoComplete);
        dropdownSearchActive = false;
        dropdownSearchText = "";
    }

    void UltraCanvasTabbedContainer::PopulateSearchAutoComplete() {
        if (!searchAutoComplete) return;
        std::vector<AutoCompleteItem> items;
        for (int i : GetOverflowListIndices()) {
            std::string displayTitle = tabs[i]->title;
            if (!tabs[i]->enabled) {
                displayTitle = "[" + displayTitle + "]";
            }
            items.emplace_back(displayTitle, std::to_string(i));
        }
        searchAutoComplete->SetItems(items);
    }

    void UltraCanvasTabbedContainer::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Layout is computed deterministically in Arrange(); Render only paints.
        ctx->PushState();
        // ctx is already translated to element origin by the parent container.
        // A detached container paints the tab bar only - the host paints the pages.
        if (!contentHost) RenderContentArea(ctx, dirtyRect);
        RenderTabBar(ctx);
        ctx->PopState();

         // V2.0.0: Draw dragged tab ghost overlay (on top of everything)
         if (isDraggingTab && draggingTabIndex >= 0) {
             ctx->PushState();
             RenderDraggedTabGhost(ctx);
             ctx->PopState();
         }

        //UltraCanvasContainer::Render(ctx, dirtyRect);
    }

    void UltraCanvasTabbedContainer::RenderTabBar(IRenderContext *ctx) {
        Rect2Di tabBarBounds = GetTabBarBounds();

        if (tabBarColor.a > 0) {
            ctx->DrawFilledRectangle(tabBarBounds, tabBarColor);
        }

        Rect2Di tabAreaBounds = GetTabAreaBounds();

        for (int i = tabScrollOffset; i < std::min(tabScrollOffset + maxVisibleTabs, (int)tabs.size()); i++) {
            if (!tabs[i]->visible) continue;
            RenderTab(i, ctx);
        }

        // The keyboard is on the strip: a ring round the open tab.
        if (focusOnRequest && IsFocused() && activeTabIndex >= 0 && activeTabIndex < (int)tabs.size() &&
            tabs[activeTabIndex]->visible) {
            const Rect2Di tab = GetTabBounds(activeTabIndex);
            if (tab.width > 4 && tab.height > 4) {
                DrawFocusLine(ctx, Rect2Dd(tab.x + 1.0, tab.y + 1.0, tab.width - 2.0, tab.height - 2.0), focusRingColor,
                              ThemeRadius::Mark);
            }
        }

        if (isDraggingTab && dragInsertionIndex >= 0) {
            RenderDragInsertionIndicator(ctx);
        }

        if (showScrollButtons) {
            RenderScrollButtons(ctx);
        }

        if (showNewTabButton) {
            RenderNewTabButton(ctx);
        }

//        RenderDragGhost(ctx);
//        RenderDockIndicator(ctx);

        ctx->PushState();
        if (overflowDropdownVisible && overflowButton) {
            RenderOverflowButton(ctx);
        }

        ctx->PopState();

    }

    void UltraCanvasTabbedContainer::RenderTabIcon(int index, IRenderContext *ctx) {
        if (index < 0 || index >= (int)tabs.size()) return;

        TabData* tab = tabs[index].get();
        if (!tab->hasIcon) return;

        Rect2Di tabBounds = GetTabBounds(index);
        int iconX = tabBounds.x + tabPadding;
        if (iconAfterTitle) {
            // At the right end of the tab, left of a badge and the X.
            iconX = tabBounds.x + tabBounds.width - tabPadding - iconSize;
            if (ShouldShowCloseButton(tab)) iconX -= closeButtonSize + closeButtonMargin;
            if (tab->showBadge) iconX -= tab->badgeWidth + iconPadding;
        }
        int iconY = tabBounds.y + (tabBounds.height - iconSize) / 2;

        if (index == activeTabIndex && activeTabIconPlateColor.a > 0) {
            const int rim = std::max(1, iconSize / 12);   // clear of the title
            ctx->DrawFilledRectangle(Rect2Dd(iconX - rim, iconY - rim, iconSize + 2 * rim, iconSize + 2 * rim),
                                     activeTabIconPlateColor, 0, Colors::Transparent, iconSize / 4.0);
        }

        // An animated icon (e.g. a loading spinner) takes precedence: draw its current frame.
        if (tab->iconAnimation) {
            if (auto pixmap = tab->iconAnimation->GetCurrentFramePixmap()) {
                ctx->DrawPixmap(*pixmap, Rect2Dd(iconX, iconY, iconSize, iconSize), ImageFitMode::Contain);
                return;
            }
        }

        // Otherwise prefer an in-memory image (e.g. a favicon); fall back to a file path.
        if (tab->iconImage)
            ctx->DrawImage(*tab->iconImage, Rect2Dd(iconX, iconY, iconSize, iconSize), ImageFitMode::Contain);
        else if (!tab->iconPath.empty())
            ctx->DrawImage(tab->iconPath, Rect2Dd(iconX, iconY, iconSize, iconSize), ImageFitMode::Contain);
    }

    void UltraCanvasTabbedContainer::RenderTabBadge(int index, IRenderContext *ctx) {
        if (index < 0 || index >= (int)tabs.size()) return;

        TabData* tab = tabs[index].get();
        if (!tab->showBadge || tab->badgeText.empty()) return;
        Rect2Di tabBounds = GetTabBounds(index);

        int badgeX = tabBounds.x + tabBounds.width - tabPadding - closeButtonSize - closeButtonMargin - tab->badgeWidth;
        if (!ShouldShowCloseButton(tab)) {
            badgeX = tabBounds.x + tabBounds.width - tabPadding - tab->badgeWidth;
        }
        int badgeY = tabBounds.y + (tabBounds.height - tab->badgeHeight) / 2;

        ctx->DrawFilledRectangle(Rect2Di(badgeX, badgeY, tab->badgeWidth, tab->badgeHeight), tab->badgeBackgroundColor, 0, Colors::Transparent, std::min(tab->badgeHeight, tab->badgeWidth)/2);

//        std::string badgeText = (tab->badgeCount > 99) ? "99+" : std::to_string(tab->badgeCount);
        ctx->PushState();
        ctx->SetFontSize(9);
        ctx->SetTextPaint(badgeTextColor);
        //      int txtW, txtH;
//        ctx->GetTextLineDimensions(badgeText, txtW, txtH);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(tab->badgeText, Rect2Dd(badgeX, badgeY, tab->badgeWidth, tab->badgeHeight));
        ctx->PopState();
    }

    void UltraCanvasTabbedContainer::RenderCloseButton(int index, IRenderContext *ctx) {
        Rect2Di closeBounds = GetCloseButtonBounds(index);
        if (closeBounds.width <= 0) return;

        // The open tab's X may have a colour of its own (white on a solid
        // accent pill, say); transparent means the common one.
        Color buttonColor = closeButtonColor;
        if (index == activeTabIndex && activeTabCloseButtonColor.a > 0) buttonColor = activeTabCloseButtonColor;
        if (index == hoveredCloseButtonIndex) buttonColor = closeButtonHoverColor;

        Point2Di center(closeBounds.x + closeBounds.width / 2, closeBounds.y + closeBounds.height / 2);

        int halfSize = closeButtonSize / 4;
        // One weight of X on every tab (closeButtonStrokeWidth); until
        // 2.7.0 an inactive tab drew a 2px X against the active tab's 1px.
        ctx->SetStrokeWidth(closeButtonStrokeWidth);
        ctx->SetLineCap(LineCap::Round);
        ctx->SetStrokePaint(buttonColor);
        ctx->DrawLine(Point2Dd(center.x - halfSize, center.y - halfSize),
                      Point2Dd(center.x + halfSize, center.y + halfSize));
        ctx->DrawLine(Point2Dd(center.x + halfSize, center.y - halfSize),
                      Point2Dd(center.x - halfSize, center.y + halfSize));
        ctx->SetStrokeWidth(1.0f); // Restore default   
    }

    void UltraCanvasTabbedContainer::RenderScrollButtons(IRenderContext *ctx) {
        if (!showScrollButtons) return;

        bool canGoPrev = activeTabIndex > 0;
        bool canGoNext = activeTabIndex < (int)tabs.size() - 1;
        if (!canGoPrev && !canGoNext) return;

        Rect2Di tabBarBounds = GetTabBarBounds();

        ctx->SetFillPaint(navButtonIconColor);
        ctx->SetStrokePaint(navButtonIconColor);
        ctx->SetLineJoin(LineJoin::Round);
        ctx->SetLineCap(LineCap::Round);
        ctx->SetStrokeWidth(3);

        switch (tabPosition) {
            case TabPosition::Top:
            case TabPosition::Bottom: {
                int prevBtnX = tabBarBounds.x;
                if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Left) {
                    prevBtnX += overflowDropdownWidth + tabSpacing;
                }

                if (canGoPrev && canGoNext) {
                    // Prev button after overflow button, next button at right edge
                    Rect2Di prevBtn(prevBtnX, tabBarBounds.y, 24, tabBarBounds.height);
                    Rect2Di nextBtn(tabBarBounds.x + tabBarBounds.width - 24, tabBarBounds.y, 24, tabBarBounds.height);
                    ctx->DrawFilledRectangle(prevBtn, navButtonBackgroundColor, 0.0, Colors::Transparent);
                    ctx->DrawFilledRectangle(nextBtn, navButtonBackgroundColor, 0.0, Colors::Transparent);
//                    ctx->DrawFilledRectangle(prevBtn, Color(220, 220, 220), 1.0, tabBorderColor);
//                    ctx->DrawFilledRectangle(nextBtn, Color(220, 220, 220), 1.0, tabBorderColor);
                    // Left arrow
                    { Point2Di c(prevBtn.x + prevBtn.width / 2, prevBtn.y + prevBtn.height / 2); int s = 3;
                      ctx->ClearPath(); ctx->MoveTo(c.x - s, c.y); ctx->LineTo(c.x + s, c.y - (s+s)); ctx->LineTo(c.x + s, c.y + (s+s));
                      ctx->ClosePath(); ctx->FillPathPreserve(); ctx->Stroke(); }
                    // Right arrow
                    { Point2Di c(nextBtn.x + nextBtn.width / 2, nextBtn.y + nextBtn.height / 2); int s = 3;
                      ctx->ClearPath(); ctx->MoveTo(c.x + s, c.y); ctx->LineTo(c.x - s, c.y - (s+s)); ctx->LineTo(c.x - s, c.y + (s+s));
                      ctx->ClosePath(); ctx->FillPathPreserve(); ctx->Stroke(); }
                } else {
                    // Single button: prev after overflow, next at right edge
                    Rect2Di btn = canGoPrev
                        ? Rect2Di(prevBtnX, tabBarBounds.y, 24, tabBarBounds.height)
                        : Rect2Di(tabBarBounds.x + tabBarBounds.width - 24, tabBarBounds.y, 24, tabBarBounds.height);
                    ctx->DrawFilledRectangle(btn, navButtonBackgroundColor, 0.0, Colors::Transparent);
                    Point2Di c(btn.x + btn.width / 2, btn.y + btn.height / 2); int s = 3;
                    ctx->ClearPath();
                    if (canGoPrev) {
                        // Left arrow
                        ctx->MoveTo(c.x - s, c.y); ctx->LineTo(c.x + s, c.y - (s+s)); ctx->LineTo(c.x + s, c.y + (s+s));
                    } else {
                        // Right arrow
                        ctx->MoveTo(c.x + s, c.y); ctx->LineTo(c.x - s, c.y - (s+s)); ctx->LineTo(c.x - s, c.y + (s+s));
                    }
                    ctx->ClosePath(); ctx->FillPathPreserve(); ctx->Stroke();
                }
                break;
            }

            case TabPosition::Left:
            case TabPosition::Right: {
                int prevBtnY = tabBarBounds.y;
                if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Left) {
                    prevBtnY += overflowDropdownWidth + tabSpacing;
                }

                if (canGoPrev && canGoNext) {
                    // Prev button after overflow, next button at bottom
                    Rect2Di prevBtn(tabBarBounds.x, prevBtnY, tabBarBounds.width, 24);
                    Rect2Di nextBtn(tabBarBounds.x, tabBarBounds.y + tabBarBounds.height - 24, tabBarBounds.width, 24);
                    ctx->DrawFilledRectangle(prevBtn, navButtonBackgroundColor, 0.0, Colors::Transparent);
                    ctx->DrawFilledRectangle(nextBtn, navButtonBackgroundColor, 0.0, Colors::Transparent);
                    // Up arrow
                    { Point2Di c(prevBtn.x + prevBtn.width / 2, prevBtn.y + prevBtn.height / 2); int s = 3;
                      ctx->ClearPath(); ctx->MoveTo(c.x, c.y - s); ctx->LineTo(c.x + (s+s), c.y + s); ctx->LineTo(c.x - (s+s), c.y + s);
                      ctx->ClosePath(); ctx->Fill(); }
                    // Down arrow
                    { Point2Di c(nextBtn.x + nextBtn.width / 2, nextBtn.y + nextBtn.height / 2); int s = 3;
                      ctx->ClearPath(); ctx->MoveTo(c.x, c.y + s); ctx->LineTo(c.x - (s+s), c.y - s); ctx->LineTo(c.x + (s+s), c.y - s);
                      ctx->ClosePath(); ctx->Fill(); }
                } else {
                    // Single button: prev after overflow, next at bottom
                    Rect2Di btn = canGoPrev
                        ? Rect2Di(tabBarBounds.x, prevBtnY, tabBarBounds.width, 24)
                        : Rect2Di(tabBarBounds.x, tabBarBounds.y + tabBarBounds.height - 24, tabBarBounds.width, 24);
                    ctx->DrawFilledRectangle(btn, navButtonBackgroundColor, 0.0, Colors::Transparent);
                    Point2Di c(btn.x + btn.width / 2, btn.y + btn.height / 2); int s = 3;
                    ctx->ClearPath();
                    if (canGoPrev) {
                        // Up arrow
                        ctx->MoveTo(c.x, c.y - s); ctx->LineTo(c.x + (s+s), c.y + s); ctx->LineTo(c.x - (s+s), c.y + s);
                    } else {
                        // Down arrow
                        ctx->MoveTo(c.x, c.y + s); ctx->LineTo(c.x - (s+s), c.y - s); ctx->LineTo(c.x + (s+s), c.y - s);
                    }
                    ctx->ClosePath(); ctx->Fill();
                }
                break;
            }
        }
    }

    void UltraCanvasTabbedContainer::RenderContentArea(IRenderContext *ctx, const Rect2Di& dirtyRect) {

        ctx->PushState();
        Rect2Di contentBounds = GetContentAreaBounds();
        if (tabStyle == TabStyle::Pill) {
            // The pills float above the page, so the page gets no frame -
            // just a hairline on the side the tab bar is on, snapped to the
            // pixel centre so it is one pixel wide. tabContentBorderColor
            // transparent leaves even that out.
            ctx->DrawFilledRectangle(contentBounds, contentAreaColor);
            if (tabContentBorderColor.a > 0 && contentBounds.width > 0 && contentBounds.height > 0) {
                Point2Dd from, to;
                switch (tabPosition) {
                    case TabPosition::Top:
                        from = Point2Dd(contentBounds.x, contentBounds.y + 0.5);
                        to = Point2Dd(contentBounds.x + contentBounds.width, contentBounds.y + 0.5);
                        break;
                    case TabPosition::Bottom:
                        from = Point2Dd(contentBounds.x, contentBounds.y + contentBounds.height - 0.5);
                        to = Point2Dd(contentBounds.x + contentBounds.width, contentBounds.y + contentBounds.height - 0.5);
                        break;
                    case TabPosition::Left:
                        from = Point2Dd(contentBounds.x + 0.5, contentBounds.y);
                        to = Point2Dd(contentBounds.x + 0.5, contentBounds.y + contentBounds.height);
                        break;
                    case TabPosition::Right:
                        from = Point2Dd(contentBounds.x + contentBounds.width - 0.5, contentBounds.y);
                        to = Point2Dd(contentBounds.x + contentBounds.width - 0.5, contentBounds.y + contentBounds.height);
                        break;
                }
                ctx->SetStrokePaint(tabContentBorderColor);
                ctx->SetStrokeWidth(1.0f);
                ctx->DrawLine(from, to);
            }
        } else if (tabStyle != TabStyle::Flat) {
            ctx->DrawFilledRectangle(contentBounds, contentAreaColor, 1.0, tabContentBorderColor);
        } else {
            ctx->DrawFilledRectangle(contentBounds, contentAreaColor);
        }

        ctx->ClipRect(contentBounds);
        auto hScroll = GetHorizontalScrollPosition();
        auto vScroll = GetVerticalScrollPosition();
        if (hScroll != 0 || vScroll != 0) {
            ctx->Translate(- hScroll, - vScroll);
        }

        if (activeTabIndex >= 0 && activeTabIndex < (int)tabs.size()) {
            auto content = tabs[activeTabIndex]->content.get();
            if (content && content->IsVisible()) {
                // Translate to child's origin — content widgets now draw from (0,0) in their local space
                ctx->PushState();
                auto cb = content->GetBounds();
                ctx->ClipRect(cb);
                ctx->Translate(Point2Di(cb.x, cb.y));
                // Translate dirtyRect into the child's local space — must use the
                // same compound offset we just translated ctx by.
                Rect2Di childDirty(dirtyRect.x - cb.x,
                                   dirtyRect.y - cb.y,
                                   dirtyRect.width, dirtyRect.height);
                content->Render(ctx, childDirty);
                ctx->PopState();
            }
        }

        ctx->PopState();
    }

    void UltraCanvasTabbedContainer::RenderNewTabButton(IRenderContext *ctx) {
        if (!showNewTabButton) return;

        Rect2Di shape = GetNewTabButtonShapeBounds();
        if (shape.width <= 0 || shape.height <= 0) return;

        // Only the shape is painted - never the whole slot - so the button
        // cannot cover the outline of the tab next to it, and the hover
        // highlight reads as a small rounded button rather than a block cut
        // out of the tab bar.
        Color bgColor = hoveredNewTabButton ? newTabButtonHoverColor : newTabButtonColor;
        Point2Dd center(shape.x + shape.width / 2.0, shape.y + shape.height / 2.0);

        if (bgColor.a > 0) {
            if (newTabButtonShape == NewTabButtonShape::Circle) {
                ctx->DrawFilledCircle(center, shape.width / 2.0f, bgColor, Colors::Transparent, 0.0f);
            } else {
                const float radius = ThemeCorners(newTabButtonCornerRadius, shape.width, shape.height);
                ctx->DrawFilledRectangle(shape, bgColor, 0.0f, Colors::Transparent, radius);
            }
        }

        // The "+" itself: two 1px strokes snapped to pixel centres so they
        // come out crisp instead of as a two-pixel smear.
        int arm = std::max(3, shape.width * 5 / 24);
        double cx = std::floor(center.x) + 0.5;
        double cy = std::floor(center.y) + 0.5;

        ctx->PushState();
        ctx->SetStrokePaint(newTabButtonIconColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(cx - arm, cy), Point2Dd(cx + arm, cy));
        ctx->DrawLine(Point2Dd(cx, cy - arm), Point2Dd(cx, cy + arm));
        ctx->PopState();
    }

    void UltraCanvasTabbedContainer::RenderOverflowButton(IRenderContext* ctx) {
        if (!overflowButton) return;

        Rect2Di btnBounds = overflowButton->GetBounds();
        double bx = btnBounds.x, by = btnBounds.y;
        double bw = btnBounds.width, bh = btnBounds.height;

        // Background - use hover color from the button's state
        Color bgColor = overflowButton->IsHovered() ? hoveredTabColor : navButtonBackgroundColor;
        if (bgColor.a > 0) {
            ctx->DrawFilledRectangle(btnBounds, bgColor);
        }

        // Draw ▼ arrow in upper half
        ctx->SetFillPaint(inactiveTabTextColor);
        ctx->SetStrokePaint(inactiveTabTextColor);
        ctx->SetStrokeWidth(1);
        double cx = bx + bw / 2;
        double cy = by + bh / 3;
        int s = 3;
        ctx->ClearPath();
        ctx->MoveTo(cx, cy + s);
        ctx->LineTo(cx - (s + s), cy - s);
        ctx->LineTo(cx + (s + s), cy - s);
        ctx->ClosePath();
        ctx->FillPathPreserve();
        ctx->Stroke();

        // Draw tab count in lower half
        std::string countText = std::to_string((int)tabs.size());
        ctx->SetFontSize(9);
        ctx->SetTextPaint(inactiveTabTextColor);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(countText, {bx, by + bh / 2, bw, bh / 2});
    }

    bool UltraCanvasTabbedContainer::OnEvent(const UCEvent &event) {
        if (!IsVisible() || IsDisabled()) return false;

        switch (event.type) {
            case UCEventType::KeyDown:
                if (HandleKeyDown(event)) return true;
                break;

            // The ring round the open tab comes and goes with the keyboard;
            // once it has gone, only FocusTabStrip brings it back.
            case UCEventType::FocusGained:
                if (focusOnRequest) RequestRedraw();
                break;
            case UCEventType::FocusLost:
                if (focusOnRequest) {
                    focusRequested = false;
                    RequestRedraw();
                }
                break;

            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the tab scroll arrows and close buttons must react
            // to every click.
            case UCEventType::MouseDoubleClick:
                if (HandleMouseDown(event)) return true;
                break;

            case UCEventType::MouseUp:
                if (HandleMouseUp(event)) return true;
                break;

            case UCEventType::MouseMove:
                if (HandleMouseMove(event)) return true;
                break;
            case UCEventType::MouseLeave:
                if (HandleMouseMove(event)) return true;
                break;
            default:
                break;
        }

        return UltraCanvasContainer::OnEvent(event);
    }

    bool UltraCanvasTabbedContainer::HandleMouseDown(const UCEvent &event) {
        // event.pointer is already in element-local space
        int x = event.pointer.x;
        int y = event.pointer.y;
        Rect2Di tabBarBounds = GetTabBarBounds();

        if (!tabBarBounds.Contains(x, y)) return false;

        if (overflowDropdownVisible && overflowButton) {
            Rect2Di dropdownBounds = overflowButton->GetBounds();
            if (dropdownBounds.Contains(x, y)) {
                return false;
            }
        }

        if (showNewTabButton) {
            Rect2Di newTabBounds = GetNewTabButtonShapeBounds();
            if (newTabBounds.Contains(x, y)) {
                if (onNewTabRequest) {
                    onNewTabRequest();
                }
                return true;
            }
        }

        if (showScrollButtons) {
            bool canGoPrev = activeTabIndex > 0;
            bool canGoNext = activeTabIndex < (int)tabs.size() - 1;

            int prevBtnX = tabBarBounds.x;
            if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Left) {
                prevBtnX += overflowDropdownWidth + tabSpacing;
            }

            if (canGoPrev && canGoNext) {
                // Prev after overflow button, next at right edge
                Rect2Di prevBtn(prevBtnX, tabBarBounds.y, 24, tabBarBounds.height);
                Rect2Di nextBtn(tabBarBounds.x + tabBarBounds.width - 24, tabBarBounds.y, 24, tabBarBounds.height);
                if (prevBtn.Contains(x, y)) { SetActiveTab(activeTabIndex - 1); return true; }
                if (nextBtn.Contains(x, y)) { SetActiveTab(activeTabIndex + 1); return true; }
            } else if (canGoPrev || canGoNext) {
                Rect2Di btn = canGoPrev
                    ? Rect2Di(prevBtnX, tabBarBounds.y, 24, tabBarBounds.height)
                    : Rect2Di(tabBarBounds.x + tabBarBounds.width - 24, tabBarBounds.y, 24, tabBarBounds.height);
                if (btn.Contains(x, y)) {
                    SetActiveTab(canGoPrev ? activeTabIndex - 1 : activeTabIndex + 1);
                    return true;
                }
            }
        }

        for (int i = tabScrollOffset; i < std::min(tabScrollOffset + maxVisibleTabs, (int)tabs.size()); i++) {
            if (!tabs[i]->visible) continue;

            Rect2Di closeBounds = GetCloseButtonBounds(i);
            if (closeBounds.width > 0 && closeBounds.Contains(x, y)) {
                RemoveTab(i);
                return true;
            }
        }

        int clickedTab = GetTabAtPosition(x, y);
        if (clickedTab >= 0 && event.button == UCMouseButton::Right) {
            contextMenuTabIndex = clickedTab;
            // Notify the app-provided handler (window-relative coords) so it can pop up its own menu.
            if (onTabContextMenu) {
                onTabContextMenu(clickedTab, event.pointerWindow.x, event.pointerWindow.y);
                return true;
            }
            if (tabContextMenu) {
                UltraCanvas::PopupElementSettings settings;
                settings.closeByEscapeKey = true;
                settings.closeByClickOutside = true;
                tabContextMenu->OpenMenu(UltraCanvas::Point2Di(event.pointerWindow.x, event.pointerWindow.y), *window, settings);
                return true;
            }
        }
        if (clickedTab >= 0) {
            if ((allowTabReordering || allowTabDragOut) && event.button == UCMouseButton::Left) {
                draggingTabIndex = clickedTab;
                dragStartPosition = Point2Di(x, y);
                dragGlobalAnchor = Point2Di(event.pointerGlobal.x, event.pointerGlobal.y);
                isDraggingTab = false;
                // A headless host (a test) has no application to capture for;
                // the drag then simply follows the events it is sent.
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
            }

            SetActiveTab(clickedTab);
            return true;
        }

        return false;
    }

    bool UltraCanvasTabbedContainer::HandleMouseUp(const UCEvent &event) {
        if (draggingTabIndex >= 0) {
            StopDragAutoScroll();
            // Tab was dragged outside the bar — fire drag-out on drop
            if (isDraggingTab && dragOutTriggered && allowTabDragOut && onTabDragOut) {
                int tabIdx = draggingTabIndex;
                draggingTabIndex = -1;
                isDraggingTab = false;
                dragInsertionIndex = -1;
                dragOutTriggered = false;

                onTabDragOut(tabIdx, event.pointerGlobal.x, event.pointerGlobal.y);
                RequestRedraw();
                return true;
            }

            draggingTabIndex = -1;
            isDraggingTab = false;
            dragInsertionIndex = -1;
            dragOutTriggered = false;
            RequestRedraw();
            return true;
        }
        return false;
    }

    bool UltraCanvasTabbedContainer::HandleMouseMove(const UCEvent &event) {
        // event.pointer is already in element-local space
        int x = event.pointer.x;
        int y = event.pointer.y;

        // When dragging with mouse capture, use global coordinate deltas
        // so coords stay correct even when mouse moves to another window
        if (draggingTabIndex >= 0) {
            x = dragStartPosition.x + (event.pointerGlobal.x - dragGlobalAnchor.x);
            y = dragStartPosition.y + (event.pointerGlobal.y - dragGlobalAnchor.y);
        }

        Rect2Di tabBarBounds = GetTabBarBounds();

        if (tabBarBounds.Contains(x, y)) {
            int newHoveredTab = GetTabAtPosition(x, y);
            bool needsRepaint = false;

            if (newHoveredTab != hoveredTabIndex) {
                hoveredTabIndex = newHoveredTab;
                needsRepaint = true;

                if (onTabHover) onTabHover(hoveredTabIndex);

                // Show per-tab tooltip when hovered tab changes
                if (hoveredTabIndex >= 0 && !tabs[hoveredTabIndex]->tooltip.empty()) {
                    UltraCanvasTooltipManager::UpdateAndShowTooltip(
                        GetWindow(), tabs[hoveredTabIndex]->tooltip,
                        Point2Di(event.pointerWindow.x, event.pointerWindow.y));
                } else {
                    UltraCanvasTooltipManager::HideTooltip();
                }
            }

            // Track close button hover (also used for modified marker → close button swap)
            int newHoveredClose = -1;
            if (newHoveredTab >= 0 && ShouldShowCloseButton(tabs[newHoveredTab].get())) {
                Rect2Di closeBounds = GetCloseButtonBounds(newHoveredTab);
                if (closeBounds.width > 0 && closeBounds.Contains(x, y)) {
                    newHoveredClose = newHoveredTab;
                }
            }
            if (newHoveredClose != hoveredCloseButtonIndex) {
                hoveredCloseButtonIndex = newHoveredClose;
                needsRepaint = true;
            }

            if (showNewTabButton) {
                Rect2Di newTabBounds = GetNewTabButtonShapeBounds();
                bool wasHovered = hoveredNewTabButton;
                hoveredNewTabButton = newTabBounds.Contains(x, y);
                if (wasHovered != hoveredNewTabButton) {
                    needsRepaint = true;
                }
            }

            // === V2.0.0: Enhanced tab drag with insertion indicator ===
            if (draggingTabIndex >= 0 && allowTabReordering) {
                float dragDistance = std::sqrt(
                        std::pow(x - dragStartPosition.x, 2) +
                        std::pow(y - dragStartPosition.y, 2)
                );

                if (!isDraggingTab && dragDistance > 5) {
                    isDraggingTab = true;
                    dragOutTriggered = false;
                }

                if (isDraggingTab) {
                    dragCurrentPosition = Point2Di(x, y);

                    // Mouse is within tab bar: reorder along the bar's axis,
                    // and carry the tab on past the strip's ends.
                    dragOutTriggered = false;
                    UpdateDragReorder(x, y);
                    UpdateDragAutoScroll(x, y);
                    needsRepaint = true;
                }
            }

            if (needsRepaint) {
                RequestRedraw();
            }
            return true;
        } else {
            // Mouse is outside tab bar
            if (hoveredTabIndex != -1 || hoveredNewTabButton) {
                bool had_hovered_tab = hoveredTabIndex != -1;
                hoveredTabIndex = -1;
                hoveredCloseButtonIndex = -1;
                hoveredNewTabButton = false;
                UltraCanvasTooltipManager::HideTooltip();
                if (had_hovered_tab && onTabHover) onTabHover(-1);
                RequestRedraw();
            }

            // === V2.0.0: Drag-out detection when mouse leaves tab bar ===
            if (isDraggingTab && draggingTabIndex >= 0 && allowTabDragOut) {
                dragCurrentPosition = Point2Di(x, y);

                // Check if mouse has crossed the drag-out threshold, measured
                // across the bar: below or above a horizontal strip, beside
                // a vertical one.
                Rect2Di expandedBar = tabBarBounds;
                if (IsVerticalTabBar()) {
                    expandedBar.x -= dragOutThreshold;
                    expandedBar.width += dragOutThreshold * 2;
                } else {
                    expandedBar.y -= dragOutThreshold;
                    expandedBar.height += dragOutThreshold * 2;
                }

                if (!expandedBar.Contains(x, y)) {
                    dragOutTriggered = true;
                    dragInsertionIndex = -1;
                    StopDragAutoScroll();
                } else if (allowTabReordering) {
                    UpdateDragAutoScroll(x, y);
                }

                RequestRedraw();
                return true;
            }

            // A reorder drag that has slipped off the bar still carries the
            // tab along when the pointer sits past either end of the strip.
            if (isDraggingTab && draggingTabIndex >= 0 && allowTabReordering) {
                dragCurrentPosition = Point2Di(x, y);
                UpdateDragAutoScroll(x, y);
                RequestRedraw();
                return true;
            }
        }
        return false;
    }

    bool UltraCanvasTabbedContainer::FocusTabStrip() {
        if (!focusOnRequest) return false;
        focusRequested = true;
        if (SetFocus(true)) {
            RequestRedraw();
            return true;
        }
        focusRequested = false;
        return false;
    }

    bool UltraCanvasTabbedContainer::HandleKeyDown(const UCEvent &event) {
        switch (event.virtualKey) {
            case UCKeys::Left:
                if (activeTabIndex > 0) {
                    SetActiveTab(activeTabIndex - 1);
                    return true;
                }
                break;

            case UCKeys::Right:
                if (activeTabIndex < (int)tabs.size() - 1) {
                    SetActiveTab(activeTabIndex + 1);
                    return true;
                }
                break;

            case UCKeys::W:
                if (event.ctrl) {
                    if (activeTabIndex >= 0 && ShouldShowCloseButton(tabs[activeTabIndex].get())) {
                        RemoveTab(activeTabIndex);
                        return true;
                    }
                }
                break;
//            case UCKeys::Escape:
//              if (draggingTabIndex >= 0 && isDraggingTab) {
//                  CancelDrag();
//                  return true;
//              }
//              break;

            case UCKeys::Tab:
                if (event.ctrl && tabs.size() > 1) {
                    int newIndex;
                    if (event.shift) {
                        newIndex = (activeTabIndex > 0) ? activeTabIndex - 1 : (int)tabs.size() - 1;
                    } else {
                        newIndex = (activeTabIndex < (int)tabs.size() - 1) ? activeTabIndex + 1 : 0;
                    }
                    SetActiveTab(newIndex);
                    return true;
                }
                break;

            default:
                break;
        }
        return false;
    }

    int UltraCanvasTabbedContainer::CalculateMaxTabWidth() {
        int w = 0;
        for(int i = 0; i < (int)tabs.size(); i++) {
            w = std::min(tabMaxWidth, std::max(w, CalculateTabWidth(i)));
        }
        return w;
    }

    int UltraCanvasTabbedContainer::CalculateTabWidth(int index) {
        if (index < 0 || index >= (int)tabs.size()) return tabMinWidth;

        TabData* tab = tabs[index].get();
        int width = tabPadding * 2;

        if (tab->hasIcon) {
            width += iconSize + iconPadding;
        }

        auto ctx = GetRenderContext();
        if (ctx) {
            ctx->SetFontSize(fontSize);
            Size2Di textSize = ctx->GetTextLineDimensions(tab->title);
            width += textSize.width;
        } else {
            width += (int)tab->title.length() * 8;
        }

        if (tab->showBadge) {
            CalcBadgeDimensions(tab);
            width += tab->badgeWidth + iconPadding;
        }

        if (ShouldShowCloseButton(tab)) {
            width += closeButtonSize + closeButtonMargin;
        }

        return std::clamp(width, tabMinWidth, tabMaxWidth);
    }

    std::string UltraCanvasTabbedContainer::GetTruncatedTabText(IRenderContext *ctx, const std::string &text,
                                                                int maxWidth) const {
        if (!ctx) return text;

        ctx->SetFontSize(fontSize);
        Size2Di textSize = ctx->GetTextLineDimensions(text);

        if (textSize.width <= maxWidth) {
            return text;
        }

        // Take whole UTF-8 characters off the end until the text and its
        // ellipsis fit the width given - all of it, so the title runs up to
        // the close button (or the padding) instead of stopping short.
        std::string truncated = text;
        textSize = ctx->GetTextLineDimensions(truncated + "...");
        while (textSize.width > maxWidth && !truncated.empty()) {
            size_t cut = truncated.size() - 1;
            while (cut > 0 && (static_cast<unsigned char>(truncated[cut]) & 0xC0) == 0x80) --cut;
            truncated.erase(cut);
            textSize = ctx->GetTextLineDimensions(truncated + "...");
        }

        return truncated + "...";
    }

    Rect2Di UltraCanvasTabbedContainer::GetCloseButtonBounds(int index) {
        if (!ShouldShowCloseButton(tabs[index].get())) {
            return Rect2Di(0, 0, 0, 0);
        }

        Rect2Di tabBounds = GetTabBounds(index);
        int closeX = tabBounds.x + tabBounds.width - tabPadding - closeButtonSize;
        int closeY = tabBounds.y + (tabBounds.height - closeButtonSize) / 2;

        return Rect2Di(closeX, closeY, closeButtonSize, closeButtonSize);
    }

    Rect2Di UltraCanvasTabbedContainer::GetNewTabButtonBounds() {
        if (!showNewTabButton) {
            return Rect2Di(0, 0, 0, 0);
        }

        Rect2Di tabBarBounds = GetTabBarBounds();
        Rect2Di tabAreaBounds = GetTabAreaBounds();

        int xPos = 0;

        switch (newTabButtonPosition) {
            case NewTabButtonPosition::AfterTabs: {
                // The slot starts a gap behind the last tab, not flush against
                // it: the tab's outline is stroked half a pixel past its bounds
                // and must stay uncovered.
                xPos = tabAreaBounds.x;
                for (int i = tabScrollOffset; i < std::min(tabScrollOffset + maxVisibleTabs, (int)tabs.size()); i++) {
                    if (!tabs[i]->visible) continue;
                    xPos += CalculateTabWidth(i) + tabSpacing;
                }
                xPos += newTabButtonGap;
                break;
            }

            case NewTabButtonPosition::FarRight:
                if (showScrollButtons) {
                    bool canNext = activeTabIndex < (int)tabs.size() - 1;
                    // Only the next button is at the right edge now
                    xPos = tabBarBounds.width - newTabButtonWidth - (canNext ? 24 : 0);
                } else {
                    xPos = tabBarBounds.width - newTabButtonWidth;
                }
                break;

            case NewTabButtonPosition::BeforeTabs:
                xPos = tabAreaBounds.x;
                break;
        }

        return Rect2Di(xPos, tabBarBounds.y, newTabButtonWidth, tabBarBounds.height);
    }

    Rect2Di UltraCanvasTabbedContainer::GetNewTabButtonShapeBounds() {
        Rect2Di slot = GetNewTabButtonBounds();
        if (slot.width <= 0 || slot.height <= 0) {
            return Rect2Di(0, 0, 0, 0);
        }

        // A square no larger than the slot, centred in it. Keeping at least a
        // pixel of slot around it means the highlight never touches the tab
        // bar's edges or the neighbouring tab.
        int side = std::min({newTabButtonSize, slot.width - 2, slot.height - 2});
        if (side <= 0) {
            return Rect2Di(0, 0, 0, 0);
        }

        return Rect2Di(slot.x + (slot.width - side) / 2,
                       slot.y + (slot.height - side) / 2,
                       side, side);
    }

    int UltraCanvasTabbedContainer::GetTabAtPosition(int x, int y) {
        for (int i = tabScrollOffset; i < std::min(tabScrollOffset + maxVisibleTabs, (int)tabs.size()); i++) {
            if (!tabs[i]->visible) continue;

            Rect2Di tabBounds = GetTabBounds(i);
            if (tabBounds.Contains(x, y)) {
                return i;
            }
        }
        return -1;
    }

    bool UltraCanvasTabbedContainer::ShouldShowCloseButton(const TabData *tab) {
        if (closeMode == TabCloseMode::NoClose) return false;
        if (!tab->closable) return false;

        if (closeMode == TabCloseMode::ClosableExceptFirst) {
            for (int i = 0; i < (int)tabs.size(); i++) {
                if (tabs[i].get() == tab) {
                    return i > 0;
                }
            }
        }

        return true;
    }

    void UltraCanvasTabbedContainer::CalculateLayout() {
        UpdateOverflowDropdownVisibility();

        Rect2Di tabAreaBounds = GetTabAreaBounds();
        int availableSpace = 0;
        bool isVertical = (tabPosition == TabPosition::Left || tabPosition == TabPosition::Right);

        if (isVertical) {
            // For vertical tabs, calculate based on height (number of tabs that fit vertically)
            availableSpace = tabAreaBounds.height;

            if (showNewTabButton && newTabButtonPosition != NewTabButtonPosition::FarRight) {
                availableSpace -= GetNewTabButtonReservedSpace();
            }

            if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Right) {
                availableSpace -= overflowDropdownWidth + tabSpacing;
            }

            // Note: scroll button space is already subtracted by GetTabAreaBounds()

            maxVisibleTabs = 0;
            int totalSpace = 0;

            for (int i = tabScrollOffset; i < (int)tabs.size(); i++) {
                if (!tabs[i]->visible) continue;

                // For vertical tabs, each tab takes up tabHeight + spacing
                if (totalSpace + tabHeight > availableSpace) {
                    break;
                }

                totalSpace += tabHeight + tabSpacing;
                maxVisibleTabs++;
            }
        } else {
            // For horizontal tabs, calculate based on width
            availableSpace = tabAreaBounds.width;

            if (showNewTabButton && newTabButtonPosition != NewTabButtonPosition::FarRight) {
                availableSpace -= GetNewTabButtonReservedSpace();
            }

            if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Right) {
                availableSpace -= overflowDropdownWidth + tabSpacing;
            }

            // Note: scroll button space is already subtracted by GetTabAreaBounds()

            maxVisibleTabs = 0;
            int totalSpace = 0;

            for (int i = tabScrollOffset; i < (int)tabs.size(); i++) {
                if (!tabs[i]->visible) continue;

                int tabWidth = CalculateTabWidth(i);
                if (totalSpace + tabWidth > availableSpace) {
                    break;
                }

                totalSpace += tabWidth + tabSpacing;
                maxVisibleTabs++;
            }
        }

        showScrollButtons = enableTabScrolling && (tabScrollOffset > 0 ||
                                                   tabScrollOffset + maxVisibleTabs < (int)tabs.size());

        for (int i = 0; i < (int)tabs.size(); i++) {
            PositionTabContent(i);
        }
    }

    void UltraCanvasTabbedContainer::ScrollTabs(int direction) {
        if (!enableTabScrolling) return;

        int oldOffset = tabScrollOffset;
        tabScrollOffset += direction;
        tabScrollOffset = std::max(0, std::min(tabScrollOffset, (int)tabs.size() - maxVisibleTabs));

        if (tabScrollOffset != oldOffset) {
            CalculateLayout();
            RequestRedraw();
        }
    }

    void UltraCanvasTabbedContainer::ReorderTabs(int fromIndex, int toIndex) {
        if (fromIndex == toIndex || fromIndex < 0 || toIndex < 0 ||
            fromIndex >= (int)tabs.size() || toIndex >= (int)tabs.size()) {
            return;
        }

        auto tab = std::move(tabs[fromIndex]);
        tabs.erase(tabs.begin() + fromIndex);
        tabs.insert(tabs.begin() + toIndex, std::move(tab));

        // Every index that names a tab follows the tab it named: the active
        // one, the hovered one and its close button, the right-clicked one.
        auto follow = [&](int& index) {
            if (index < 0) return;
            if (index == fromIndex) {
                index = toIndex;
            } else if (fromIndex < index && toIndex >= index) {
                index--;
            } else if (fromIndex > index && toIndex <= index) {
                index++;
            }
        };
        follow(activeTabIndex);
        follow(hoveredTabIndex);
        follow(hoveredCloseButtonIndex);
        follow(contextMenuTabIndex);

        if (onTabReorder) onTabReorder(fromIndex, toIndex);
        UpdateOverflowDropdown();
    }

    int UltraCanvasTabbedContainer::NextVisibleTab(int from, int direction) const {
        if (direction == 0) return -1;
        for (int i = from + direction; i >= 0 && i < (int)tabs.size(); i += direction) {
            if (tabs[i]->visible) return i;
        }
        return -1;
    }

    void UltraCanvasTabbedContainer::UpdateDragReorder(int x, int y) {
        if (draggingTabIndex < 0 || draggingTabIndex >= (int)tabs.size()) return;

        int targetTab = GetTabAtPosition(x, y);
        if (targetTab < 0 || targetTab == draggingTabIndex) {
            dragInsertionIndex = -1;
            return;
        }

        // The insertion line sits on the target until the pointer passes its
        // centre - measured along the bar: x on a horizontal strip, y on a
        // vertical one, where every tab spans the full width and x says
        // nothing about which way the pointer is heading.
        dragInsertionIndex = targetTab;
        Rect2Di targetBounds = GetTabBounds(targetTab);
        const bool vertical = IsVerticalTabBar();
        const int pointer = vertical ? y : x;
        const int targetCentre = vertical ? targetBounds.y + targetBounds.height / 2
                                          : targetBounds.x + targetBounds.width / 2;

        const bool pastCentre = (targetTab > draggingTabIndex && pointer > targetCentre) ||
                                (targetTab < draggingTabIndex && pointer < targetCentre);
        if (pastCentre) {
            ReorderTabs(draggingTabIndex, targetTab);
            draggingTabIndex = targetTab;
            dragInsertionIndex = -1;
        }
    }

    void UltraCanvasTabbedContainer::UpdateDragAutoScroll(int x, int y) {
        int direction = 0;
        if (isDraggingTab && draggingTabIndex >= 0) {
            Rect2Di area = GetTabAreaBounds();
            const bool vertical = IsVerticalTabBar();
            const int pointer = vertical ? y : x;
            const int start = vertical ? area.y : area.x;
            const int end = start + (vertical ? area.height : area.width);
            if (pointer < start + dragAutoScrollZone) direction = -1;
            else if (pointer > end - dragAutoScrollZone) direction = +1;
            // Nothing to carry the tab past: no scrolling in that direction.
            if (direction != 0 && NextVisibleTab(draggingTabIndex, direction) < 0) direction = 0;
        }

        if (direction == dragAutoScrollDirection && (direction == 0 || dragAutoScrollTimer != InvalidTimerId)) return;

        StopDragAutoScroll();
        if (direction == 0) return;
        dragAutoScrollDirection = direction;
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            // The timer is stopped before this element goes away (destructor,
            // mouse-up), so the raw capture is safe.
            dragAutoScrollTimer = app->StartTimer(dragAutoScrollIntervalMs, true,
                                                  [this](TimerId) { DragAutoScrollTick(); });
        }
    }

    void UltraCanvasTabbedContainer::DragAutoScrollTick() {
        if (!isDraggingTab || draggingTabIndex < 0 || dragAutoScrollDirection == 0) {
            StopDragAutoScroll();
            return;
        }
        int target = NextVisibleTab(draggingTabIndex, dragAutoScrollDirection);
        if (target < 0) {
            StopDragAutoScroll();
            return;
        }
        ReorderTabs(draggingTabIndex, target);
        draggingTabIndex = target;
        dragInsertionIndex = -1;
        EnsureTabVisible(target);
        CalculateLayout();
        RequestRedraw();
    }

    void UltraCanvasTabbedContainer::StopDragAutoScroll() {
        if (dragAutoScrollTimer != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(dragAutoScrollTimer);
            dragAutoScrollTimer = InvalidTimerId;
        }
        dragAutoScrollDirection = 0;
    }

    void UltraCanvasTabbedContainer::EnsureTabVisible(int index) {
        if (!enableTabScrolling || index < 0 || index >= (int)tabs.size()) return;

        if (index < tabScrollOffset) {
            tabScrollOffset = index;
        } else if (index >= tabScrollOffset + maxVisibleTabs) {
            tabScrollOffset = index - maxVisibleTabs + 1;
        }

        tabScrollOffset = std::max(0, std::min(tabScrollOffset, (int)tabs.size() - maxVisibleTabs));
    }

    void UltraCanvasTabbedContainer::PackTabBar() {
        if (!enableTabScrolling || tabScrollOffset <= 0) return;

        bool isVertical = (tabPosition == TabPosition::Left || tabPosition == TabPosition::Right);
        Rect2Di tabAreaBounds = GetTabAreaBounds();
        int availableSpace = isVertical ? tabAreaBounds.height : tabAreaBounds.width;

        if (showNewTabButton && newTabButtonPosition != NewTabButtonPosition::FarRight) {
            availableSpace -= GetNewTabButtonReservedSpace();
        }
        if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Right) {
            availableSpace -= overflowDropdownWidth + tabSpacing;
        }

        // Calculate total space used by tabs from tabScrollOffset onward
        int totalSpace = 0;
        for (int i = tabScrollOffset; i < (int)tabs.size(); i++) {
            if (!tabs[i]->visible) continue;
            int tabSize = isVertical ? tabHeight : CalculateTabWidth(i);
            if (totalSpace + tabSize > availableSpace) break;
            totalSpace += tabSize + tabSpacing;
        }

        // Try to include tabs before tabScrollOffset to fill remaining space
        while (tabScrollOffset > 0) {
            int prevIndex = tabScrollOffset - 1;
            if (!tabs[prevIndex]->visible) {
                tabScrollOffset--;
                continue;
            }
            int prevTabSize = isVertical ? tabHeight : CalculateTabWidth(prevIndex);
            if (totalSpace + prevTabSize <= availableSpace) {
                tabScrollOffset--;
                totalSpace += prevTabSize + tabSpacing;
            } else {
                break;
            }
        }
    }

    void UltraCanvasTabbedContainer::PositionTabContent(int index) {
        if (index < 0 || index >= (int)tabs.size()) return;

        // A detached host places its own children; this container must not
        // overwrite the bounds the host's layout gave them.
        if (contentHost) return;

        auto content = tabs[index]->content.get();
        if (!content) return;

        Rect2Di contentBounds = GetContentAreaBounds();
        content->SetBounds(contentBounds.x, contentBounds.y, contentBounds.width, contentBounds.height);
    }

    void UltraCanvasTabbedContainer::UpdateContentVisibility() {
        for (int i = 0; i < (int)tabs.size(); i++) {
            auto content = tabs[i]->content.get();
            if (content) {
                content->SetVisible(i == activeTabIndex);
            }
        }
    }

    void UltraCanvasTabbedContainer::SetTabTitle(int index, const std::string &title) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->title = title;
            if (onTabRename) onTabRename(index, title);
            InvalidateTabbar();
        }
    }

    std::string UltraCanvasTabbedContainer::GetTabTitle(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->title;
        }
        return "";
    }

    void UltraCanvasTabbedContainer::SetTabTooltip(int index, const std::string &tooltip) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->tooltip = tooltip;
        }
    }

    std::string UltraCanvasTabbedContainer::GetTabTooltip(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->tooltip;
        }
        return "";
    }

    void UltraCanvasTabbedContainer::SetTabEnabled(int index, bool enabled) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->enabled = enabled;

            if (!enabled && index == activeTabIndex) {
                for (int i = 0; i < (int)tabs.size(); i++) {
                    if (i != index && tabs[i]->enabled) {
                        SetActiveTab(i);
                        break;
                    }
                }
            }
            InvalidateTabbar();
        }
    }

    void UltraCanvasTabbedContainer::SetTabPosition(TabPosition position) {
        if ((position == TabPosition::Left || position == TabPosition::Right) &&
            showOverflowDropdown && overflowDropdownPosition != OverflowDropdownPosition::Off) {
            std::cerr << "UltraCanvasTabbedContainer: Overflow dropdown not supported "
                         "for vertical tabs" << std::endl;
        }
        tabPosition = position;
        InvalidateTabbar();
    }

    bool UltraCanvasTabbedContainer::IsTabEnabled(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->enabled;
        }
        return false;
    }

    void UltraCanvasTabbedContainer::SetCloseMode(TabCloseMode mode) {
        closeMode = mode;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetShowTabSeparators(bool show) {
        showTabSeparators = show;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetTabSeparatorColor(const Color& color) {
        tabSeparatorColor = color;
        InvalidateTabbar();
    }

    void UltraCanvasTabbedContainer::SetTabBackgroundColor(int index, const Color& color) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->backgroundColor = color;
            InvalidateTabbar();
        }
    }

    Color UltraCanvasTabbedContainer::GetTabBackgroundColor(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->backgroundColor;
        }
        return Color(240, 240, 240);
    }

    void UltraCanvasTabbedContainer::SetTabTextColor(int index, const Color& color) {
        if (index >= 0 && index < (int)tabs.size()) {
            tabs[index]->textColor = color;
            InvalidateTabbar();
        }
    }

    Color UltraCanvasTabbedContainer::GetTabTextColor(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->textColor;
        }
        return Colors::Black;
    }

    bool UltraCanvasTabbedContainer::CalcBadgeDimensions(TabData* tab) {
        if (!tab->badgeText.empty()) {
            auto ctx = GetRenderContext();
            ctx->SetFontSize(9);
            Size2Di sz = ctx->GetTextLineDimensions(tab->badgeText);
            tab->badgeWidth = std::max(sz.width, 12);
            tab->badgeHeight = sz.height;
            tab->badgeWidth += 6;
            tab->badgeHeight += 6;
            return true;
        } else {
            tab->badgeWidth = tab->badgeHeight = 0;
            return false;
        }
    }



    Rect2Di UltraCanvasTabbedContainer::GetTabBarBounds() {
        Rect2Di bounds = GetBounds();
        int verticalTabWidth;
        switch (tabPosition) {
            case TabPosition::Top:
                return Rect2Di(0, 0, finalBounds.width, tabHeight);

            case TabPosition::Bottom:
                return Rect2Di(0, finalBounds.height - tabHeight, finalBounds.width, tabHeight);

            case TabPosition::Left:
                return Rect2Di(0, 0, CalculateMaxTabWidth(), finalBounds.height);

            case TabPosition::Right:
                verticalTabWidth = CalculateMaxTabWidth();
                return Rect2Di(finalBounds.width - verticalTabWidth, 0, verticalTabWidth, finalBounds.height);

            default:
                return Rect2Di(0, 0, finalBounds.width, tabHeight);
        }
    }

    Rect2Di UltraCanvasTabbedContainer::GetContentAreaBounds() {
        Rect2Di bounds = GetBounds();
        int verticalTabWidth;

        // Detached: the pages live in the content host, so this element holds
        // nothing but the tab bar and has no content area of its own.
        if (contentHost) return Rect2Di(0, 0, 0, 0);

        switch (tabPosition) {
            case TabPosition::Top:
                return Rect2Di(contentLeftPadding, tabHeight + contentTopPadding,
                               finalBounds.width - contentLeftPadding,
                               finalBounds.height - tabHeight - contentTopPadding);

            case TabPosition::Bottom:
                return Rect2Di(contentLeftPadding, contentTopPadding,
                               finalBounds.width - contentLeftPadding,
                               finalBounds.height - tabHeight - contentTopPadding);

            case TabPosition::Left:
                verticalTabWidth = CalculateMaxTabWidth();
                return Rect2Di(verticalTabWidth + contentLeftPadding, contentTopPadding,
                               finalBounds.width - verticalTabWidth - contentLeftPadding,
                               finalBounds.height - contentTopPadding);

            case TabPosition::Right:
                return Rect2Di(contentLeftPadding, contentTopPadding,
                               finalBounds.width - CalculateMaxTabWidth() - contentLeftPadding,
                               finalBounds.height - contentTopPadding);

            default:
                return Rect2Di(contentLeftPadding, tabHeight + contentTopPadding,
                               finalBounds.width - contentLeftPadding,
                               finalBounds.height - tabHeight - contentTopPadding);
        }
    }

    Rect2Di UltraCanvasTabbedContainer::GetTabBounds(int index) {
        if (index < tabScrollOffset || index >= tabScrollOffset + maxVisibleTabs) {
            return Rect2Di(0, 0, 0, 0);
        }

        Rect2Di tabArea = GetTabAreaBounds();

        switch (tabPosition) {
            case TabPosition::Top:
            case TabPosition::Bottom: {
                // Horizontal tab layout
                int tabWidth = CalculateTabWidth(index);
                int xOffset = tabArea.x;
                for (int i = tabScrollOffset; i < index; i++) {
                    if (!tabs[i]->visible) continue;
                    xOffset += CalculateTabWidth(i) + tabSpacing;
                }

                if (tabPosition == TabPosition::Top) {
                    return Rect2Di(xOffset, 0, tabWidth, tabHeight);
                } else {
                    Rect2Di bounds = GetBounds();
                    return Rect2Di(xOffset, finalBounds.height - tabHeight, tabWidth, tabHeight);
                }
            }

            case TabPosition::Left:
            case TabPosition::Right: {
                // Vertical tab layout - tabs stacked vertically with horizontal text
                // Each tab has fixed height (tabHeight) and variable width (tabWidth)
                int verticalTabWidth = CalculateMaxTabWidth();
                int yOffset = tabArea.y;
                for (int i = tabScrollOffset; i < index; i++) {
                    if (!tabs[i]->visible) continue;
                    yOffset += tabHeight + tabSpacing;  // Changed from CalculateTabWidth to tabHeight
                }

                if (tabPosition == TabPosition::Left) {
                    return Rect2Di(0, yOffset, verticalTabWidth, tabHeight);  // Swapped: width first, then height
                } else {
                    Rect2Di bounds = GetBounds();
                    return Rect2Di(finalBounds.width - verticalTabWidth, yOffset, verticalTabWidth, tabHeight);
                }
            }

            default: {
                // Fallback to top position
                int tabWidth = CalculateTabWidth(index);
                int xOffset = tabArea.x;
                for (int i = tabScrollOffset; i < index; i++) {
                    if (!tabs[i]->visible) continue;
                    xOffset += CalculateTabWidth(i) + tabSpacing;
                }
                return Rect2Di(xOffset, 0, tabWidth, tabHeight);
            }
        }
    }

    Rect2Di UltraCanvasTabbedContainer::GetPillBounds(int index) {
        Rect2Di slot = GetTabBounds(index);
        if (slot.width <= 0 || slot.height <= 0) return Rect2Di(0, 0, 0, 0);
        int insetX = std::min(pillInsetX, std::max(0, (slot.width - 1) / 2));
        int insetY = std::min(pillInsetY, std::max(0, (slot.height - 1) / 2));
        return Rect2Di(slot.x + insetX, slot.y + insetY,
                       slot.width - 2 * insetX, slot.height - 2 * insetY);
    }

    Rect2Di UltraCanvasTabbedContainer::GetTabAreaBounds() {
        // Compute the reduced tab strip (the space left for the tabs themselves
        // after the overflow/scroll/new-tab controls) on a LOCAL COPY. This must
        // NOT mutate finalBounds — doing so corrupted the element's real geometry
        // on every layout/render pass (content drift, bottom-tab hit-test misses,
        // flickering overflow detection).
        Rect2Di area = GetTabBarBounds();

        switch (tabPosition) {
            case TabPosition::Top:
            case TabPosition::Bottom: {
                // Horizontal tab bar - adjust width
                if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Left) {
                    area.x += overflowDropdownWidth + tabSpacing;
                    area.width -= overflowDropdownWidth + tabSpacing;
                }

                if (showScrollButtons) {
                    bool canPrev = activeTabIndex > 0;
                    bool canNext = activeTabIndex < (int)tabs.size() - 1;
                    if (canPrev) {
                        area.x += 24;
                        area.width -= 24;
                    }
                    if (canNext) {
                        area.width -= 24;
                    }
                }

                if (showNewTabButton && newTabButtonPosition == NewTabButtonPosition::FarRight) {
                    area.width -= GetNewTabButtonReservedSpace();
                }
                break;
            }

            case TabPosition::Left:
            case TabPosition::Right: {
                // Vertical tab bar - adjust height
                if (overflowDropdownVisible && overflowDropdownPosition == OverflowDropdownPosition::Left) {
                    area.y += overflowDropdownWidth + tabSpacing;
                    area.height -= overflowDropdownWidth + tabSpacing;
                }

                if (showScrollButtons) {
                    bool canPrev = activeTabIndex > 0;
                    bool canNext = activeTabIndex < (int)tabs.size() - 1;
                    if (canPrev) {
                        area.y += 24;
                        area.height -= 24;
                    }
                    if (canNext) {
                        area.height -= 24;
                    }
                }

                if (showNewTabButton && newTabButtonPosition == NewTabButtonPosition::FarRight) {
                    area.height -= GetNewTabButtonReservedSpace();
                }
                break;
            }
        }

        return area;
    }

    void UltraCanvasTabbedContainer::RenderTab(int index, IRenderContext *ctx) {
        if (index < 0 || index >= (int)tabs.size()) return;

        Rect2Di tabBounds = GetTabBounds(index);
        if (tabBounds.width <= 0 || tabBounds.height <= 0) return;

        TabData* tab = tabs[index].get();

        Color bgColor = inactiveTabColor;
        Color textColor = inactiveTabTextColor;

        if (!tab->enabled) {
            bgColor = disabledTabColor;
            textColor = disabledTabTextColor;
        } else if (index == activeTabIndex) {
            bgColor = activeTabColor;
            textColor = activeTabTextColor;
        } else if (index == hoveredTabIndex) {
            bgColor = hoveredTabColor;
            textColor = inactiveTabTextColor;
        }

        if (tab->backgroundColor != Color(240, 240, 240)) {
            bgColor = tab->backgroundColor;
        }
        if (tab->textColor != Colors::Black) {
            textColor = tab->textColor;
        }
        ctx->PushState();

        // Render tab background based on style
        switch (tabStyle) {
            case TabStyle::Rounded: {
                if (ThemeCorners(tabCornerRadius) > 0) {
                    // Browser-style rounded tabs with custom path
                    ctx->ClearPath();

                    // Align the outline to the pixel grid. A 1px stroke centred on an
                    // integer coordinate straddles two pixel rows, so the straight
                    // edges come out as a pale two-pixel smear while the corner arcs -
                    // which are not axis aligned - land as a crisp single-pixel line.
                    // Snapping to pixel centres gives the corners and the straight
                    // edges the same weight.
                    const double strokeWidth = 1.0;
                    const double align = (tabBorderColor.a > 0) ? strokeWidth * 0.5 : 0.0;

                    double x = static_cast<double>(tabBounds.x) + align;
                    double y = static_cast<double>(tabBounds.y) + align;
                    double w = static_cast<double>(tabBounds.width);
                    double h = static_cast<double>(tabBounds.height);
                    // Keep the corners circular: a radius larger than half the tab
                    // would make the two arcs of an edge overlap and invert the outline.
                    double radius = std::min(static_cast<double>(ThemeCorners(tabCornerRadius)),
                                             std::min(w, h) * 0.5);

                    // Every arc below is traversed with an increasing angle, because
                    // IRenderContext::Arc() maps onto cairo_arc(), which always sweeps
                    // from startAngle upwards - passing endAngle < startAngle silently
                    // draws the 270 degree arc the long way round instead of the corner.

                    // Adjust based on tab position
                    switch (tabPosition) {
                        case TabPosition::Top:
                            // Rounded top corners, square bottom corners
                            // Start at bottom-left, up the left edge
                            ctx->MoveTo(x, y + h);
                            ctx->LineTo(x, y + radius);
                            // Top-left corner, across the top, top-right corner
                            ctx->Arc(x + radius, y + radius, radius, M_PI, 3 * M_PI / 2);
                            ctx->Arc(x + w - radius, y + radius, radius, 3 * M_PI / 2, 2 * M_PI);
                            // Down the right edge; ClosePath draws the bottom edge
                            ctx->LineTo(x + w, y + h);
                            break;

                        case TabPosition::Bottom:
                            // Square top corners, rounded bottom corners
                            // Across the top, down the right edge
                            ctx->MoveTo(x, y);
                            ctx->LineTo(x + w, y);
                            ctx->LineTo(x + w, y + h - radius);
                            // Bottom-right corner, across the bottom, bottom-left corner
                            ctx->Arc(x + w - radius, y + h - radius, radius, 0, M_PI / 2);
                            ctx->Arc(x + radius, y + h - radius, radius, M_PI / 2, M_PI);
                            // ClosePath draws the left edge
                            break;

                        case TabPosition::Left:
                            // Rounded left corners, square right corners
                            // Along the bottom, right to left
                            ctx->MoveTo(x + w, y + h);
                            ctx->LineTo(x + radius, y + h);
                            // Bottom-left corner, up the left edge, top-left corner
                            ctx->Arc(x + radius, y + h - radius, radius, M_PI / 2, M_PI);
                            ctx->Arc(x + radius, y + radius, radius, M_PI, 3 * M_PI / 2);
                            // Across the top; ClosePath draws the right edge
                            ctx->LineTo(x + w, y);
                            break;

                        case TabPosition::Right:
                            // Square left corners, rounded right corners
                            // Across the top, left to right
                            ctx->MoveTo(x, y);
                            ctx->LineTo(x + w - radius, y);
                            // Top-right corner, down the right edge, bottom-right corner
                            ctx->Arc(x + w - radius, y + radius, radius, 3 * M_PI / 2, 2 * M_PI);
                            ctx->Arc(x + w - radius, y + h - radius, radius, 0, M_PI / 2);
                            // Along the bottom; ClosePath draws the left edge
                            ctx->LineTo(x, y + h);
                            break;
                    }

                    ctx->ClosePath();

                    // Fill and stroke
                    ctx->SetFillPaint(bgColor);
                    ctx->FillPathPreserve();
                    if (tabBorderColor.a > 0) {
                        ctx->SetStrokePaint(tabBorderColor);
                        ctx->SetStrokeWidth(strokeWidth);
                        ctx->StrokePathPreserve();
                    }
                    ctx->ClearPath();

                } else {
                    ctx->DrawFilledRectangle(tabBounds, bgColor, 1.0, tabBorderColor);
                }
                break;
            }

            case TabStyle::Pill: {
                // Pill style: a capsule floating inside the slot. The fill
                // and the outline follow the tab's state; a transparent
                // colour simply leaves that part out, so an inactive tab can
                // be nothing but its text until it is hovered.
                Rect2Di pill = GetPillBounds(index);
                if (pill.width <= 0 || pill.height <= 0) break;

                Color borderColor = inactiveTabBorderColor;
                if (!tab->enabled) {
                    borderColor = Colors::Transparent;
                } else if (index == activeTabIndex) {
                    borderColor = activeTabBorderColor;
                } else if (index == hoveredTabIndex) {
                    borderColor = hoveredTabBorderColor;
                }

                // A capsule unless a chip radius was asked for; either way no
                // larger than half the shorter side, or the arcs would cross.
                float maxRadius = std::min(pill.width, pill.height) / 2.0f;
                float radius = (pillCornerRadius > 0.0f) ? std::min(pillCornerRadius, maxRadius) : maxRadius;

                // DrawFilledRectangle strokes inside the rectangle and snaps
                // the stroke to the pixel grid, so a 1px outline is one crisp
                // pixel wide on the straight runs and matches the arcs.
                ctx->DrawFilledRectangle(Rect2Dd(pill.x, pill.y, pill.width, pill.height),
                                         bgColor, pillBorderWidth, borderColor, radius);
                break;
            }

            case TabStyle::Classic: {
                // Classic style: 3D raised effect with shadows
                ctx->DrawFilledRectangle(tabBounds, bgColor, 1.0, tabBorderColor);
                break;
            }

            case TabStyle::Modern: {
                // Modern style: Flat with indicator line for active tab
                ctx->DrawFilledRectangle(tabBounds, bgColor, 1, bgColor);

                // Draw indicator for active tab based on position
                if (index == activeTabIndex) {
                    int indicatorHeight = activeTabIndicatorThickness;
                    Color indicatorColor = activeTabIndicatorColor;
                    // On the page's side of the tab, or on the side away
                    // from it (activeTabIndicatorEdge).
                    const bool atPage = activeTabIndicatorEdge == TabIndicatorEdge::Page;
                    Rect2Di indicatorRect = tabBounds;

                    switch (tabPosition) {
                        case TabPosition::Top:
                        case TabPosition::Bottom:
                            if ((tabPosition == TabPosition::Top) == atPage)
                                indicatorRect.y += tabBounds.height - indicatorHeight;
                            indicatorRect.height = indicatorHeight;
                            break;

                        case TabPosition::Left:
                        case TabPosition::Right:
                            if ((tabPosition == TabPosition::Left) == atPage)
                                indicatorRect.x += tabBounds.width - indicatorHeight;
                            indicatorRect.width = indicatorHeight;
                            break;
                    }

                    ctx->DrawFilledRectangle(indicatorRect, indicatorColor, 1, indicatorColor);
                }
                break;
            }

            case TabStyle::Flat: {
                // Flat style: Minimal design, no borders except for active tab background
                ctx->SetFillPaint(bgColor);
                ctx->FillRectangle(tabBounds);
                break;
            }

            default:
                // Fallback to simple rectangle
                ctx->DrawFilledRectangle(tabBounds, bgColor, 1.0, tabBorderColor);
                break;
        }

        // The thick line in the tab's own colour hides the content border
        // under the open tab, joining tab and page. A pill floats above the
        // page and joins nothing; Modern draws its indicator instead.
        if (index == activeTabIndex && tabStyle != TabStyle::Modern && tabStyle != TabStyle::Pill) {
            switch (tabPosition) {
                case TabPosition::Top:
                    ctx->SetStrokePaint(activeTabColor);
                    ctx->SetStrokeWidth(3.0f);
                    ctx->DrawLine(tabBounds.BottomLeft(), tabBounds.BottomRight());
                    break;
                case TabPosition::Bottom:
                    ctx->SetStrokePaint(activeTabColor);
                    ctx->SetStrokeWidth(3.0f);
                    ctx->DrawLine(tabBounds.TopLeft(), tabBounds.TopRight());
                    break;
                default:
                    break;
            }
            ctx->SetStrokeWidth(1.0f);
        }

        // Render tab content (text, icons, badges, close button)
        Rect2Di contentArea = tabBounds;
        contentArea.x += tabPadding;
        contentArea.width -= tabPadding * 2;

        int xOffset = contentArea.x;

        if (tab->hasIcon) {
            RenderTabIcon(index, ctx);
            if (!iconAfterTitle) xOffset += iconSize + iconPadding;
            contentArea.width -= (iconSize + iconPadding);
        }

        if (ShouldShowCloseButton(tab)) {
            contentArea.width -= (closeButtonSize + closeButtonMargin);
        }

        if (tab->showBadge) {
            contentArea.width -= (tab->badgeWidth + iconPadding);
        }

        if (contentArea.width > 0) {
            std::string displayText = GetTruncatedTabText(ctx, tab->title, contentArea.width);

            ctx->SetTextPaint(textColor);
            ctx->SetFontSize(fontSize);
            Size2Di txtSize = ctx->GetTextLineDimensions(displayText);
            // Centred on its capitals, as a button's caption is, not on the
            // line box, which sits high or low with the font.
            int textY = ctx->TextTopCentredOnCaps(Rect2Dd(tabBounds.x, tabBounds.y, tabBounds.width, tabBounds.height));
            ctx->DrawText(displayText, Point2Di(xOffset, textY));

            xOffset += txtSize.width + iconPadding;
        }

        if (tab->showBadge) {
            RenderTabBadge(index, ctx);
        }

        if (tab->showMarker && ShouldShowCloseButton(tab)) {
            // Tab with marker: show close button on hover, otherwise show dot marker
            if (index == hoveredCloseButtonIndex) {
                RenderCloseButton(index, ctx);
            } else {
                RenderModifiedMarker(index, ctx);
            }
        } else if (ShouldShowCloseButton(tab)) {
            RenderCloseButton(index, ctx);
        }

        // Draw tab separator if enabled
        if (showTabSeparators && index < (int)tabs.size() - 1) {
            ctx->SetStrokePaint(tabSeparatorColor);
            ctx->DrawLine(Point2Di(tabBounds.x + tabBounds.width - 1, tabBounds.y + 4),
                          Point2Di(tabBounds.x + tabBounds.width - 1, tabBounds.y + tabBounds.height - 4));
        }
        ctx->PopState();
    }

     void UltraCanvasTabbedContainer::SetTabShowMarker(int index, bool show) {
        if (index >= 0 && index < (int)tabs.size()) {
            if (tabs[index]->showMarker != show) {
                tabs[index]->showMarker = show;
                InvalidateTabbar();
            }
        }
    }

    bool UltraCanvasTabbedContainer::IsTabShowMarker(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->showMarker;
        }
        return false;
    }

    void UltraCanvasTabbedContainer::SetTabMarkerColor(int index, const Color& color) {
        if (index >= 0 && index < (int)tabs.size()) {
            if (tabs[index]->markerColor != color) {
                tabs[index]->markerColor = color;
                InvalidateTabbar();
            }
        }
    }

    Color UltraCanvasTabbedContainer::GetTabMarkerColor(int index) const {
        if (index >= 0 && index < (int)tabs.size()) {
            return tabs[index]->markerColor;
        }
        return Colors::Transparent;
    }

    void UltraCanvasTabbedContainer::RenderModifiedMarker(int index, IRenderContext* ctx) {
        if (index < 0 || index >= (int)tabs.size()) return;

        TabData* tab = tabs[index].get();
        if (!tab->showMarker) return;

        // Position: replace the close button with the modified dot
        int dotX = 0;
        int dotY = 0;

        if (ShouldShowCloseButton(tab)) {
            Rect2Di closeBounds = GetCloseButtonBounds(index);
            dotX = closeBounds.x + closeBounds.width / 2;
            dotY = closeBounds.y + closeBounds.height / 2;
        } else {
            Rect2Di tabBounds = GetTabBounds(index);
            dotX = tabBounds.x + tabBounds.width - tabPadding - modifiedMarkerRadius;
            dotY = tabBounds.y + tabBounds.height / 2;
        }

        // Use per-tab color if set, otherwise fall back to container default
        Color color = modifiedMarkerColor;
        if (index == activeTabIndex && activeTabMarkerColor.a > 0) color = activeTabMarkerColor;
        if (tab->markerColor.a > 0) color = tab->markerColor;
        ctx->DrawFilledCircle(
            Point2Di(dotX, dotY),
            static_cast<float>(modifiedMarkerRadius),
            color
        );
    }

// =========================================================================
// NEW: RenderDragInsertionIndicator
// =========================================================================

    void UltraCanvasTabbedContainer::RenderDragInsertionIndicator(IRenderContext* ctx) {
        if (dragInsertionIndex < 0 || dragInsertionIndex >= (int)tabs.size()) return;

        Rect2Di targetBounds = GetTabBounds(dragInsertionIndex);
        if (targetBounds.width <= 0 || targetBounds.height <= 0) return;

        // The line sits on the edge of the target the dragged tab will land
        // on: before it when coming from after, after it otherwise. On a
        // vertical bar the tabs are stacked, so the line is horizontal.
        const bool before = draggingTabIndex >= 0 && dragInsertionIndex < draggingTabIndex;
        const int arrowSize = 5;

        if (IsVerticalTabBar()) {
            int lineY = before ? targetBounds.y - 1 : targetBounds.y + targetBounds.height - 1;
            ctx->DrawFilledRectangle(Rect2Di(targetBounds.x + 2, lineY, targetBounds.width - 4, 2), dragInsertionColor);
            ctx->DrawFilledRectangle(Rect2Di(targetBounds.x, lineY - arrowSize / 2, 3, arrowSize), dragInsertionColor);
            ctx->DrawFilledRectangle(Rect2Di(targetBounds.x + targetBounds.width - 3, lineY - arrowSize / 2, 3, arrowSize), dragInsertionColor);
        } else {
            int lineX = before ? targetBounds.x - 1 : targetBounds.x + targetBounds.width - 1;
            ctx->DrawFilledRectangle(Rect2Di(lineX, targetBounds.y + 2, 2, targetBounds.height - 4), dragInsertionColor);
            ctx->DrawFilledRectangle(Rect2Di(lineX - arrowSize / 2, targetBounds.y, arrowSize, 3), dragInsertionColor);
            ctx->DrawFilledRectangle(Rect2Di(lineX - arrowSize / 2, targetBounds.y + targetBounds.height - 3, arrowSize, 3), dragInsertionColor);
        }
    }


// =========================================================================
// NEW: RenderDraggedTabGhost
// =========================================================================

    void UltraCanvasTabbedContainer::RenderDraggedTabGhost(IRenderContext* ctx) {
        if (draggingTabIndex < 0 || draggingTabIndex >= (int)tabs.size()) return;

        Rect2Di tabBounds = GetTabBounds(draggingTabIndex);
        if (tabBounds.width <= 0) return;

        // Semi-transparent background
        Color ghostBg = activeTabColor;
        ghostBg.a = 160;

        if (tabStyle == TabStyle::Pill) {
            // The ghost is the capsule being dragged: the pill's size, its
            // corners and its outline, centred on the pointer.
            Rect2Di pill = GetPillBounds(draggingTabIndex);
            if (pill.width <= 0 || pill.height <= 0) return;
            float maxRadius = std::min(pill.width, pill.height) / 2.0f;
            float radius = (pillCornerRadius > 0.0f) ? std::min(pillCornerRadius, maxRadius) : maxRadius;
            Color border = (activeTabBorderColor.a > 0) ? activeTabBorderColor : dragGhostBorderColor;
            Rect2Dd ghost(dragCurrentPosition.x - pill.width / 2.0, dragCurrentPosition.y - pill.height / 2.0,
                          pill.width, pill.height);
            ctx->DrawFilledRectangle(ghost, ghostBg, pillBorderWidth, border, radius);

            Color ghostText = activeTabTextColor;
            ghostText.a = 180;
            ctx->SetTextPaint(ghostText);
            ctx->SetFontSize(static_cast<float>(fontSize));
            ctx->SetFontWeight(FontWeight::Normal);
            std::string title = GetTruncatedTabText(ctx, tabs[draggingTabIndex]->title,
                                                    std::max(0, pill.width - 2 * tabPadding));
            Size2Di textSize = ctx->GetTextLineDimensions(title);
            ctx->DrawText(title, Point2Di(static_cast<int>(ghost.x) + (pill.width - textSize.width) / 2,
                                          ctx->TextTopCentredOnCaps(ghost)));
            return;
        }

        // Position ghost centered on current mouse position
        int ghostX = dragCurrentPosition.x - tabBounds.width / 2;
        int ghostY = dragCurrentPosition.y - tabBounds.height / 2;

        // Third argument is the border width, not the radius - pass the corner
        // radius in the slot that actually rounds the rectangle.
        const float ghostRadius = ThemeCorners(tabCornerRadius, tabBounds.width, tabBounds.height);
        ctx->DrawFilledRectangle(Rect2Di(ghostX, ghostY, tabBounds.width, tabBounds.height),
                    ghostBg, 0.0f, Colors::Transparent, ghostRadius);

        // Ghost border
        ctx->SetStrokePaint(dragGhostBorderColor);
        ctx->SetStrokeWidth(1.0f);
        if (ghostRadius > 0) {
            ctx->DrawRoundedRectangle(
                    {ghostX, ghostY, tabBounds.width, tabBounds.height},
                    ghostRadius
            );
        } else {
            ctx->DrawRectangle(Rect2Dd(ghostX, ghostY, tabBounds.width, tabBounds.height));
        }

        // Tab title text on ghost
        Color ghostText = activeTabTextColor;
        ghostText.a = 180;
        ctx->SetTextPaint(ghostText);
        ctx->SetFontSize(static_cast<float>(fontSize));
        ctx->SetFontWeight(FontWeight::Normal);

        std::string title = tabs[draggingTabIndex]->title;
        Size2Di textSize = ctx->GetTextLineDimensions(title);
        int textX = ghostX + (tabBounds.width - textSize.width) / 2;
        int textY = ctx->TextTopCentredOnCaps(Rect2Dd(ghostX, ghostY, tabBounds.width, tabBounds.height));
        ctx->DrawText(title, Point2Di(textX, textY));

        // Restore stroke width
        ctx->SetStrokeWidth(1.0f);
    }


// =========================================================================
// NEW: AcceptTabTransfer
// =========================================================================

    int UltraCanvasTabbedContainer::AcceptTabTransfer(const TabTransferData& data,
                                                      int insertionIndex) {
        // Let the application callback decide whether to accept
        if (onTabDragIn) {
            int result = onTabDragIn(data, insertionIndex);
            if (result < 0) return -1;  // Rejected
        }

        // Add the tab
        int newIndex = AddTab(data.title, data.content);

        if (newIndex >= 0) {
            // Set properties from transfer data
            if (!data.iconPath.empty()) {
                SetTabIcon(newIndex, data.iconPath);
            }
            SetTabShowMarker(newIndex, data.showMarker);

            if (newIndex >= 0 && newIndex < (int)tabs.size()) {
                tabs[newIndex]->closable = data.closable;
                tabs[newIndex]->userData = data.userData;
            }

            // Move to requested insertion position if needed
            if (insertionIndex >= 0 && insertionIndex < (int)tabs.size() && newIndex != insertionIndex) {
                ReorderTabs(newIndex, insertionIndex);
                newIndex = insertionIndex;
            }

            SetActiveTab(newIndex);
        }

        return newIndex;
    }


// =========================================================================
// NEW: GetTabTransferData
// =========================================================================

    TabTransferData UltraCanvasTabbedContainer::GetTabTransferData(int index) const {
        TabTransferData data;
        if (index >= 0 && index < (int)tabs.size()) {
            data.title = tabs[index]->title;
            data.content = tabs[index]->content;
            data.iconPath = tabs[index]->iconPath;
            data.showMarker = tabs[index]->showMarker;
            data.closable = tabs[index]->closable;
            data.userData = tabs[index]->userData;
        }
        return data;
    }

    void UltraCanvasTabbedContainer::ApplyTheme(const UltraCanvasTheme& theme) {
        const ThemeRoles& r = theme.roles;
        tabBarColor = r.panel;
        activeTabColor = r.panel;
        inactiveTabColor = r.panel;
        hoveredTabColor = r.hover;
        disabledTabColor = r.panel;
        tabBorderColor = r.line;
        tabContentBorderColor = r.line;
        activeTabBorderColor = r.line;
        inactiveTabBorderColor = Colors::Transparent;
        hoveredTabBorderColor = Colors::Transparent;
        activeTabIndicatorColor = r.accent;
        activeTabTextColor = r.ink;
        inactiveTabTextColor = r.inkMuted;
        disabledTabTextColor = r.inkFaint;
        closeButtonColor = r.inkMuted;
        closeButtonHoverColor = r.danger;
        contentAreaColor = r.panel;
        tabSeparatorColor = r.line;
        navButtonBackgroundColor = r.raised;
        navButtonIconColor = r.ink;
        newTabButtonColor = r.panel;
        newTabButtonHoverColor = r.hover;
        newTabButtonIconColor = r.inkMuted;
        dragInsertionColor = r.accent;
        dragGhostBorderColor = r.accent.WithAlpha(120);
        focusRingColor = r.focus;
        // the titles at the caption size
        fontSize = static_cast<int>(std::lround(theme.FontSize(ThemeTextRole::Caption)));
        RequestRedraw();
    }
} // namespace UltraCanvas

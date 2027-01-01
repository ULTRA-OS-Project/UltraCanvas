// include/UltraCanvasToolbar.cpp
// Implementation of comprehensive toolbar component
// Version: 1.16.0 - 2027-01-01 - magnification: the items grow under the pointer
// Version: 1.15.1 - 2026-12-27 - an item (or its badge) removed while it is in the overflow menu leaves
//                  the menu's list too: the next layout read it after it was gone
// Version: 1.15.0 - 2026-12-15 - SetItemBadgeGrowInward: the bar's item badges grow inward
// Version: 1.14.0 - 2026-12-13 - an item reorder whose release went to another window ends at
//                  the next move with no button held, or the next press: the item no longer
//                  follows the pointer, and the bar's clicks are no longer swallowed
// Version: 1.13.0 - 2026-12-05 - ApplyTheme puts the theme over each button's face, pressed fill
//                  and border before the appearance: they kept the theme the button was built under
// Version: 1.10.1 - a re-styling (SetAppearance, ApplyTheme, SetOrientation) keeps each button's
//                  useIconAsMask - an application's icon no longer turns into a black silhouette -
//                  and an icon size the host set; buttons still at the toolbar's size follow it
// Version: 1.12.0 - RefreshCommandStates presses a folded group of check commands on the checked one
// Version: 1.11.0 - SetOnContextMenu (a right click, watched at the window)
// Version: 1.10.0 - AddWidget, RefreshCommandStates
// Version: 1.9.0 - groupSpacing sets a separator's margins; ToolbarOverflowMode::Menu
//                  (Arrange takes what does not fit off the end, behind a chevron button)
// Version: 1.8.1 - a label is as wide as its text; a dropdown button shows its
//                  initial text (it opened empty)
// Version: 1.8.0 - ToolbarAppearance::FromTheme
// Version: 1.7.1 - buttons draw their icons at the size ToolbarAppearance::iconSize
//                  names (IconPixelSize), not at 20 px whatever it said
// Version: 1.7.0 - AddToolGroup
// Version: 1.6.1 - a movable bar is dragged by its own surface only, in window
//                  coordinates, with the mouse captured, and stays where it
//                  is dropped (its CSS position moves, not just its bounds)
// Version: 1.6.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasToolbar.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasCommandRegistry.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace UltraCanvas {

// ===== MAIN TOOLBAR IMPLEMENTATION =====

    UltraCanvasToolbar::UltraCanvasToolbar(const std::string& identifier,
                                           float x, float y, float width, float height)
            : UltraCanvasContainer(identifier, x, y, width, height) {

        // Set default background color and border
        SetBackgroundColor(toolbarAppearance.backgroundColor);
        SetBorders(1, Color(180, 180, 180, 255));

        ContainerStyle noScroll;
        noScroll.autoShowScrollbars = false;
        noScroll.forceShowVerticalScrollbar = false;
        noScroll.forceShowHorizontalScrollbar = false;
        SetContainerStyle(noScroll);

        CreateLayout();
        ApplyThemeIfFollowing();
    }

    void UltraCanvasToolbar::CreateLayout() {
        if (toolbarOrientation == ToolbarOrientation::Vertical) {
            SetPadding(3, 5);
            layout.SetFlexColumn();
        } else {
            SetPadding(5, 3);
            layout.SetFlexRow();
        }
        layout.SetFlexGap(toolbarAppearance.itemSpacing);
        layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
        AdoptThicknessAsMinimum();
    }

    void UltraCanvasToolbar::AdoptThicknessAsMinimum() {
        // A toolbar's thickness is decided by what is in it - the button box,
        // the icon inside it, this class's own padding and border - and none of
        // that is knowable to the host that picks a number in a constructor
        // call. A number that is too small does not scroll or wrap: the
        // buttons are simply cut off at the bottom edge, which is how
        // UltraPaint's 38 px toolbar clipped 32 px buttons that sit in 5 px of
        // padding inside a 1 px border.
        //
        // So the constructed thickness is kept as a floor and the size itself
        // goes back to auto: a host still gets at least the bar it asked for
        // (a 48 px toolbar stays 48 px even when its items are small), and the
        // items are never clipped by it.
        CSSLayout::BoxConstraints limits = boxConstraints.value_or(CSSLayout::BoxConstraints{});
        if (toolbarOrientation == ToolbarOrientation::Vertical) {
            if (!size.width.isAuto()) {
                limits.minWidth = size.width;
                size.width = CSSLayout::Dimension::Auto();
            }
            // An orientation flip must not leave the other axis pinned by the
            // floor set for the shape this toolbar no longer has.
            limits.minHeight = CSSLayout::Dimension::Auto();
        } else {
            if (!size.height.isAuto()) {
                limits.minHeight = size.height;
                size.height = CSSLayout::Dimension::Auto();
            }
            limits.minWidth = CSSLayout::Dimension::Auto();
        }
        boxConstraints = limits;
        InvalidateLayout();
    }

    void UltraCanvasToolbar::SetThickness(float px) {
        if (toolbarOrientation == ToolbarOrientation::Vertical) {
            size.width = CSSLayout::Dimension::Px(px);
        } else {
            size.height = CSSLayout::Dimension::Px(px);
        }
        AdoptThicknessAsMinimum();
    }

    void UltraCanvasToolbar::SetOrientation(ToolbarOrientation orient) {
        if (toolbarOrientation != orient) {
            toolbarOrientation = orient;
            CreateLayout(); // Recreate layout with new orientation
            // The separators' margins run along the bar, and the chevron
            // points the way the overflow menu opens.
            ApplyAppearanceToChildren(toolbarAppearance.IconPixelSize());
            UpdateOverflowButton();
            InvalidateLayout();
        }
    }

    void UltraCanvasToolbar::SetToolbarPosition(ToolbarPosition pos) {
        toolbarPosition = pos;
        if (onPositionChanged) {
            onPositionChanged(pos);
        }
    }

    void UltraCanvasToolbar::SetAppearance(const ToolbarAppearance& app) {
        StyleSetByHand();
        const Size2Di previousIconSize = toolbarAppearance.IconPixelSize();
        toolbarAppearance = app;

        // Update toolbar container appearance
        SetBackgroundColor(toolbarAppearance.backgroundColor);

        // Update border based on appearance
        if (toolbarAppearance.style == ToolbarStyle::Flat) {
            SetBorders(0, Colors::Transparent);
        } else if (toolbarAppearance.style == ToolbarStyle::Docked) {
            SetBorders(1, Color(180, 180, 180, 180), 12);
        } else {
            SetBorders(1, Color(180, 180, 180, 255));
        }

        layout.SetFlexGap(toolbarAppearance.itemSpacing);

        // Re-style existing child widgets
        ApplyAppearanceToChildren(previousIconSize);

        if (!toolbarAppearance.enableMagnification && magnificationTimer != 0) {
            StopMagnificationTimer();
            magnification.amount = 0.0f;
            ApplyMagnification();
        }
        UpdatePointerFilter();
    }

    void UltraCanvasToolbar::SetOverflowMode(ToolbarOverflowMode mode) {
        overflowMode = mode;
        if (mode == ToolbarOverflowMode::Menu) {
            CreateOverflowMenu();
        } else if (overflowButton) {
            // Every item back on the bar, and no chevron.
            RestoreOverflowItems();
            if (overflowMenu) overflowMenu->CloseMenu();
            RemoveChild(overflowButton);
            overflowButton.reset();
        }
        for (auto& c : Children()) {
            ApplyOverflowToChild(std::static_pointer_cast<UltraCanvasUIElement>(c));
        }
        HandleOverflow();
        UpdatePointerFilter();
        InvalidateLayout();
    }

    void UltraCanvasToolbar::SetScrollHints(bool show) {
        if (scrollHints == show) return;
        scrollHints = show;
        UpdatePointerFilter();
        RequestRedraw();
    }

    void UltraCanvasToolbar::ApplyOverflowToChild(const std::shared_ptr<UltraCanvasUIElement>& child) {
        if (!child || !IsItem(child.get())) return;
        // A flex item shrinks to fit by default, which is right for every mode
        // but one: a scrolling toolbar keeps its items at their size and lets
        // the ones past the edge scroll into view instead of squeezing all of
        // them into the box. One with an overflow menu keeps them at their
        // size as well, and moves the ones that do not fit into the menu.
        if (overflowMode == ToolbarOverflowMode::Scroll || overflowMode == ToolbarOverflowMode::Menu) {
            child->layoutItem.SetFlexShrink(0.0f);
        }
    }

    void UltraCanvasToolbar::SetVisibility(ToolbarVisibility vis) {
        toolbarVisibility = vis;
    }

    void UltraCanvasToolbar::SetDragMode(ToolbarDragMode mode) {
        toolbarDragMode = mode;
    }

// ===== ITEM MANAGEMENT =====

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasToolbar::RegisterWidget(
            const std::string& id, std::shared_ptr<UltraCanvasUIElement> w) {
        if (!w) return w;
        if (!id.empty()) {
            widgetMap[id] = w;
        }
        AddChild(w);
        ApplyOverflowToChild(w);
        KeepOverflowButtonLast();
        if (!id.empty() && onItemAdded) {
            onItemAdded(id);
        }
        InvalidateLayout();
        return w;
    }

    void UltraCanvasToolbar::RemoveItem(const std::string& identifier) {
        auto it = widgetMap.find(identifier);
        if (it == widgetMap.end()) return;

        auto widget = it->second;
        widgetMap.erase(it);
        ClearItemBadge(identifier);

        if (widget) {
            ForgetOverflowItem(widget.get());
            RemoveChild(widget);
        }

        if (onItemRemoved) {
            onItemRemoved(identifier);
        }

        InvalidateLayout();
    }

    void UltraCanvasToolbar::RemoveItemAt(int index) {
        auto widget = GetWidgetAt(index);
        if (!widget) return;

        // Drop any map entry that points at this widget (spacers/separators
        // may be unmapped), and the badge it carried.
        for (auto it = widgetMap.begin(); it != widgetMap.end(); ++it) {
            if (it->second == widget) {
                const std::string id = it->first;
                widgetMap.erase(it);
                ClearItemBadge(id);
                break;
            }
        }

        ForgetOverflowItem(widget.get());
        RemoveChild(widget);
        InvalidateLayout();
    }

    void UltraCanvasToolbar::ClearItems() {
        widgetMap.clear();
        badgeMap.clear();
        badgeSet.clear();
        overflowItems.clear();
        overflowBadges.clear();
        if (overflowMenu) overflowMenu->CloseMenu();
        overflowButton.reset();
        ClearChildren();
        // The chevron is not an item, and stays for the items to come.
        if (overflowMode == ToolbarOverflowMode::Menu) CreateOverflowMenu();
        InvalidateLayout();
    }

    bool UltraCanvasToolbar::IsItem(const CSSLayout::Element* child) const {
        if (!child) return false;
        if (overflowButton && child == static_cast<const CSSLayout::Element*>(overflowButton.get())) return false;
        return badgeSet.count(static_cast<const UltraCanvasUIElement*>(child)) == 0;
    }

    int UltraCanvasToolbar::GetItemCount() const {
        int n = 0;
        for (auto& c : Children()) {
            if (IsItem(c.get())) ++n;
        }
        return n;
    }

    std::vector<std::shared_ptr<UltraCanvasUIElement>> UltraCanvasToolbar::GetItems() const {
        std::vector<std::shared_ptr<UltraCanvasUIElement>> items;
        items.reserve(Children().size());
        for (auto& c : Children()) {
            if (IsItem(c.get())) items.push_back(std::static_pointer_cast<UltraCanvasUIElement>(c));
        }
        return items;
    }

    int UltraCanvasToolbar::GetItemIndex(const std::string& identifier) const {
        auto it = widgetMap.find(identifier);
        if (it == widgetMap.end()) return -1;
        int index = 0;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            if (c.get() == it->second.get()) return index;
            ++index;
        }
        return -1;
    }

    std::vector<std::string> UltraCanvasToolbar::GetItemOrder() const {
        std::vector<std::string> order;
        for (const auto& item : GetItems()) {
            std::string id;
            for (const auto& entry : widgetMap) {
                if (entry.second == item) { id = entry.first; break; }
            }
            order.push_back(id);
        }
        return order;
    }

    bool UltraCanvasToolbar::MoveItem(int fromIndex, int toIndex) {
        auto items = GetItems();
        const int n = static_cast<int>(items.size());
        if (fromIndex < 0 || fromIndex >= n || toIndex < 0 || toIndex >= n) return false;
        if (fromIndex == toIndex) return true;

        auto moved = items[fromIndex];
        items.erase(items.begin() + fromIndex);
        items.insert(items.begin() + toIndex, moved);

        // Rank every child: items by their new place, badges after them in
        // the order they had (the z-order sort at Arrange keeps them on top
        // anyway). A stable sort by rank is the reorder primitive the layout
        // element offers.
        std::unordered_map<const CSSLayout::Element*, int> rank;
        for (int i = 0; i < n; ++i) rank[items[i].get()] = i;
        int next = n;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) rank[c.get()] = next++;
        }
        SortChildren([&rank](const std::shared_ptr<CSSLayout::Element>& a,
                             const std::shared_ptr<CSSLayout::Element>& b) {
            return rank[a.get()] < rank[b.get()];
        });
        InvalidateLayout();
        RequestRedraw();
        if (onItemReordered) onItemReordered(fromIndex, toIndex);
        return true;
    }

// ===== ITEM BADGES =====

    void UltraCanvasToolbar::SetItemBadgeCorner(BadgeCorner corner, float offsetX, float offsetY) {
        badgeCorner  = corner;
        badgeOffsetX = offsetX;
        badgeOffsetY = offsetY;
    }

    void UltraCanvasToolbar::SetItemBadgeGrowInward(bool on) {
        if (badgeGrowInward == on) return;
        badgeGrowInward = on;
        for (auto& entry : badgeMap) entry.second->SetGrowInward(on);
        InvalidateLayout();
        RequestRedraw();
    }

    std::shared_ptr<UltraCanvasBadge> UltraCanvasToolbar::EnsureItemBadge(const std::string& id) {
        auto found = badgeMap.find(id);
        if (found != badgeMap.end()) return found->second;
        auto item = GetWidget(id);
        if (!item) return nullptr;

        auto badge = std::make_shared<UltraCanvasBadge>(id + ".badge");
        badge->SetOverlayRing(false);
        // A mark on the item, not a control of its own: the pointer goes
        // through it to the item, whose corner it covers - a click on a
        // button's count is a click on the button. A host that gives the
        // badge an onClick of its own makes it interactive again.
        badge->SetInteractive(false);
        badge->SetGrowInward(badgeGrowInward);
        badgeMap[id] = badge;
        badgeSet.insert(badge.get());
        AddChild(badge);
        // Anchoring takes the badge out of the flex flow; it follows the item
        // from then on, through reorders and scrolling alike.
        badge->AnchorTo(item, badgeCorner, badgeOffsetX, badgeOffsetY);
        return badge;
    }

    std::shared_ptr<UltraCanvasBadge> UltraCanvasToolbar::SetItemBadge(
            const std::string& id, const std::string& text, std::optional<Color> color) {
        auto badge = EnsureItemBadge(id);
        if (!badge) return nullptr;
        badge->SetText(text);
        if (color) badge->SetColor(*color);
        InvalidateLayout();
        RequestRedraw();
        return badge;
    }

    std::shared_ptr<UltraCanvasBadge> UltraCanvasToolbar::SetItemBadgeCount(
            const std::string& id, int count, std::optional<Color> color) {
        auto badge = EnsureItemBadge(id);
        if (!badge) return nullptr;
        badge->SetCount(count);
        if (color) badge->SetColor(*color);
        InvalidateLayout();
        RequestRedraw();
        return badge;
    }

    std::shared_ptr<UltraCanvasBadge> UltraCanvasToolbar::SetItemBadgeDot(
            const std::string& id, const Color& color) {
        auto badge = EnsureItemBadge(id);
        if (!badge) return nullptr;
        badge->SetDot(true);
        badge->SetColor(color);
        InvalidateLayout();
        RequestRedraw();
        return badge;
    }

    std::shared_ptr<UltraCanvasBadge> UltraCanvasToolbar::GetItemBadge(const std::string& id) {
        auto found = badgeMap.find(id);
        return found != badgeMap.end() ? found->second : nullptr;
    }

    void UltraCanvasToolbar::ClearItemBadge(const std::string& id) {
        auto found = badgeMap.find(id);
        if (found == badgeMap.end()) return;
        auto badge = found->second;
        badgeMap.erase(found);
        badgeSet.erase(badge.get());
        ForgetOverflowItem(badge.get());
        RemoveChild(badge);
        InvalidateLayout();
        RequestRedraw();
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasToolbar::GetWidget(const std::string& identifier) {
        auto it = widgetMap.find(identifier);
        return (it != widgetMap.end()) ? it->second : nullptr;
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasToolbar::GetWidgetAt(int index) {
        if (index < 0) return nullptr;
        int i = 0;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            if (i == index) return std::static_pointer_cast<UltraCanvasUIElement>(c);
            ++i;
        }
        return nullptr;
    }

// ===== CONVENIENCE METHODS =====

    std::shared_ptr<UltraCanvasButton> UltraCanvasToolbar::AddButton(
            const std::string& id, const std::string& text,
            const std::string& icon, std::function<void()> onClick) {
        auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, 0, 32, text);
        if (!icon.empty()) {
            button->SetIcon(icon);
            button->SetIconSize(24, 24);
        }
        if (onClick) {
            button->onClick = onClick;
        }
        ApplyButtonAppearance(button, true);
        RegisterWidget(id, button);
        return button;
    }

    std::shared_ptr<UltraCanvasButton> UltraCanvasToolbar::AddToggleButton(
            const std::string& id, const std::string& text,
            const std::string& icon, std::function<void(bool)> onToggle) {
        auto button = std::make_shared<UltraCanvasButton>(id, 0, 0, 0, 32, text);
        if (!icon.empty()) {
            button->SetIcon(icon);
            button->SetIconSize(24, 24);
        }
        button->SetCanToggled(true);
        if (onToggle) {
            button->onToggle = std::move(onToggle);
        }
        ApplyButtonAppearance(button, true);
        RegisterWidget(id, button);
        return button;
    }

    std::shared_ptr<UltraCanvasDropdown> UltraCanvasToolbar::AddDropdownButton(
            const std::string& id, const std::string& text,
            const std::vector<std::string>& items,
            std::function<void(const std::string&)> onSelect) {
        auto dropdown = std::make_shared<UltraCanvasDropdown>(id, 0, 0, 120, 24);
        for (const auto& s : items) {
            dropdown->AddItem(s);
        }
        // `text` is what the dropdown shows to begin with: the item that
        // reads so. It used to be ignored, and the dropdown opened empty.
        const auto shown = std::find(items.begin(), items.end(), text);
        if (shown != items.end()) {
            dropdown->SetSelectedIndex(static_cast<int>(shown - items.begin()), false);
        }
        if (onSelect) {
            // Map the selected index back to its string for the public callback.
            auto captured = items;
            dropdown->onSelectionChanged =
                    [onSelect, captured](int index, const DropdownItem&) {
                        if (index >= 0 && index < static_cast<int>(captured.size())) {
                            onSelect(captured[index]);
                        }
                    };
        }
        RegisterWidget(id, dropdown);
        return dropdown;
    }

    std::shared_ptr<UltraCanvasToolGroupButton> UltraCanvasToolbar::AddToolGroup(
            const std::string& id, const std::vector<ToolGroupItem>& items,
            std::function<void(const std::string&)> onSelect) {
        auto group = std::make_shared<UltraCanvasToolGroupButton>(id, 0, 0, 0, 32);
        group->SetItems(items);
        if (onSelect) {
            group->onItemSelected = std::move(onSelect);
        }
        // The toolbar's button look, which the fold-out bar's buttons copy.
        // ApplyButtonAppearance sets the icon size too, so the items' icons
        // come out at the toolbar's size like any other button's.
        ApplyButtonAppearance(group, true);
        RegisterWidget(id, group);
        return group;
    }

    std::shared_ptr<UltraCanvasSeparator> UltraCanvasToolbar::AddSeparator(const std::string& id) {
        bool vertical = (toolbarOrientation == ToolbarOrientation::Horizontal);
        auto sep = std::make_shared<UltraCanvasSeparator>(
                vertical, 1, 24, toolbarAppearance.separatorColor);
        ApplySeparatorSpacing(sep);
        RegisterWidget(id, sep);
        return sep;
    }

    std::shared_ptr<UltraCanvasSpacer> UltraCanvasToolbar::AddSpacer(int size) {
        return UltraCanvasContainer::AddSpacer(static_cast<float>(size));
    }

    std::shared_ptr<UltraCanvasSpacer> UltraCanvasToolbar::AddStretch(float stretch) {
        return UltraCanvasContainer::AddStretchSpacer(stretch);
    }

    std::shared_ptr<UltraCanvasLabel> UltraCanvasToolbar::AddLabel(
            const std::string& id, const std::string& text) {
        // As wide as its text, which a translation makes longer: a fixed
        // width cut "Clipboard" in German.
        auto label = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 24, text);
        label->SetAlignment(TextAlignment::Left);
        RegisterWidget(id, label);
        return label;
    }

    std::shared_ptr<UltraCanvasTextInput> UltraCanvasToolbar::AddSearchBox(
            const std::string& id, const std::string& placeholder,
            std::function<void(const std::string&)> onTextChange) {
        auto searchBox = std::make_shared<UltraCanvasTextInput>(id, 0, 0, 150, 24);
        searchBox->SetPlaceholder(placeholder);
        if (onTextChange) {
            searchBox->onTextChanged = onTextChange;
        }
        RegisterWidget(id, searchBox);
        return searchBox;
    }

    std::shared_ptr<UltraCanvasAutoComplete> UltraCanvasToolbar::AddAutoComplete(
            const std::string& id, const std::string& placeholder,
            std::function<void(const std::string&)> onTextChange) {
        auto autoComplete = std::make_shared<UltraCanvasAutoComplete>(id, 0, 0, 150, 24);
        autoComplete->SetPlaceholder(placeholder);
        if (onTextChange) {
            autoComplete->onTextChanged = onTextChange;
        }
        RegisterWidget(id, autoComplete);
        return autoComplete;
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasToolbar::AddWidget(
            const std::string& id, std::shared_ptr<UltraCanvasUIElement> widget) {
        return RegisterWidget(id, std::move(widget));
    }

// ===== COMMANDS =====

    void UltraCanvasToolbar::RefreshCommandStates() {
        if (!commandRegistry) return;
        for (const auto& entry : widgetMap) {
            const std::string& id = entry.first;
            const auto& widget = entry.second;
            if (auto group = std::dynamic_pointer_cast<UltraCanvasToolGroupButton>(widget)) {
                // A folded group: its tools are the commands. A group of
                // check commands (a palette's tools) shows the checked one,
                // pressed, and is released when none of its tools is.
                bool anyEnabled = false, anyCommand = false, anyChecked = false, allChecks = true;
                std::string checkedTool;
                for (const auto& tool : group->GetItems()) {
                    const MenuCommand* cmd = commandRegistry->Find(tool.id);
                    if (!cmd) continue;
                    anyCommand = true;
                    if (cmd->IsEnabledNow()) anyEnabled = true;
                    if (!cmd->isChecked) { allChecks = false; continue; }
                    if (!anyChecked && cmd->isChecked()) { anyChecked = true; checkedTool = tool.id; }
                }
                if (anyCommand && group->IsDisabled() == anyEnabled) group->SetDisabled(!anyEnabled);
                if (anyCommand && allChecks) {
                    if (anyChecked) group->SetCurrentItem(checkedTool);
                    if (group->IsPressed() != anyChecked) group->SetPressed(anyChecked);
                }
                continue;
            }
            const MenuCommand* cmd = commandRegistry->Find(id);
            if (!cmd) continue;
            const bool enabled = cmd->IsEnabledNow();
            if (widget->IsDisabled() == enabled) widget->SetDisabled(!enabled);
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(widget)) {
                const std::string tip = cmd->TooltipText();
                if (button->GetTooltip() != tip) button->SetTooltip(tip);
                if (button->CanToggle() && cmd->isChecked) {
                    const bool checked = cmd->isChecked();
                    if (button->IsPressed() != checked) button->SetPressed(checked);
                }
                // A button that shows its label shows the current one.
                if (toolbarAppearance.showIconLabels && cmd->dynamicLabel) {
                    const std::string label = cmd->dynamicLabel();
                    if (button->GetText() != label) button->SetText(label);
                }
            }
        }
        RequestRedraw();
    }

// ===== APPEARANCE =====

    void UltraCanvasToolbar::ApplyButtonAppearance(const std::shared_ptr<UltraCanvasButton>& button, bool added,
                                                   Size2Di previousIconSize) {
        if (!button) return;

        ButtonStyle style = button->GetStyle();
        style.fontSize = (toolbarAppearance.iconSize == ToolbarIconSize::Small) ? 10.0f : 12.0f;
        style.borderWidth = (toolbarAppearance.style == ToolbarStyle::Flat) ? 0 : 1;

        style.hoverColor = toolbarAppearance.hoverBackgroundColor;
        style.normalTextColor = toolbarAppearance.foregroundColor;
        style.hoverTextColor = toolbarAppearance.foregroundColor;
        style.disabledColor = toolbarAppearance.disabledBackgroundColor;
        // Grey the icon/text itself when disabled instead of reusing the
        // background colour, so inactive icons read as greyed-out rather than
        // staying full-strength black.
        style.disabledTextColor = toolbarAppearance.disabledForegroundColor;
        // A new button's icon is a glyph tinted through its mask; after that
        // the mask is the host's to switch off (SetUseIconAsMask(false) for
        // an icon in its own colours), and a re-styling leaves it as it is.
        if (added) style.useIconAsMask = true;
        if (toolbarAppearance.style == ToolbarStyle::Flat) {
            style.normalColor = Colors::Transparent;
            // Flat toolbars have no button box; keep disabled buttons flat too so
            // inactive icons don't sit on a darker background patch.
            style.disabledColor = Colors::Transparent;
        }
        button->SetStyle(style);
        // The size the appearance asks for. Every button used to get 20 px
        // whatever was set, and the line icons drawn on a 24 px grid (most of
        // media/icons) were scaled to 5/6 and blurred; a 16 px set was blown
        // up to 20 and blurred the other way.
        // A re-styling moves a button still at the toolbar's earlier size
        // and leaves one the host sized itself (UltraDesktop's bar icons):
        // those used to snap to the toolbar's size at every theme refresh.
        const Size2Di icon = toolbarAppearance.IconPixelSize();
        const bool atToolbarSize = button->GetIconWidth() == previousIconSize.width &&
                                   button->GetIconHeight() == previousIconSize.height;
        if (added || atToolbarSize) button->SetIconSize(icon.width, icon.height);
    }

    void UltraCanvasToolbar::ApplyTheme(const UltraCanvasTheme& theme) {
        // A button the toolbar styled (ApplyButtonAppearance's SetStyle) no
        // longer follows the theme, and the appearance sets only its hover,
        // text and disabled colours: its face, pressed fill and border stayed
        // those of the theme it was built under - a dark face under the light
        // theme's dark text after a switch. So the theme's colours go over
        // each button's own style first (its shape and its useIconAsMask
        // kept), and the appearance over them as before.
        for (auto& c : Children()) {
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(c)) {
                button->SetStyle(ButtonStyle::FromTheme(theme, button->GetStyle(), button->GetThemeVariant()));
            }
        }
        SetAppearance(ToolbarAppearance::FromTheme(theme, GetAppearance()));
    }

    void UltraCanvasToolbar::ApplyAppearanceToChildren(Size2Di previousIconSize) {
        for (auto& c : Children()) {
            auto w = std::static_pointer_cast<UltraCanvasUIElement>(c);
            if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(w)) {
                ApplyButtonAppearance(button, false, previousIconSize);
            } else if (auto sep = std::dynamic_pointer_cast<UltraCanvasSeparator>(w)) {
                sep->SetColor(toolbarAppearance.separatorColor);
                ApplySeparatorSpacing(sep);
            }
        }
    }

    void UltraCanvasToolbar::ApplySeparatorSpacing(const std::shared_ptr<UltraCanvasSeparator>& separator) {
        if (!separator) return;
        // The flex gap already puts itemSpacing on either side of the line;
        // the margins make up the rest of groupSpacing, split evenly. Never
        // less than the gaps: a groupSpacing under 2 x itemSpacing leaves the
        // separator as it was, so a bar that tightened its items but never
        // set groupSpacing does not change.
        const float extra = std::max(0.0f,
                (toolbarAppearance.groupSpacing - 2.0f * toolbarAppearance.itemSpacing) / 2.0f);
        if (toolbarOrientation == ToolbarOrientation::Horizontal) {
            separator->SetMargin(0, extra, 0, extra);
        } else {
            separator->SetMargin(extra, 0, extra, 0);
        }
    }

// ===== LAYOUT =====

    void UltraCanvasToolbar::HandleOverflow() {
        // What fits is worked out where the bar is laid out (Arrange).
        InvalidateLayout();
    }

    void UltraCanvasToolbar::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        if (overflowMode == ToolbarOverflowMode::Menu && overflowButton) {
            ArrangeWithOverflowMenu(finalRect, ctx);
        } else {
            UltraCanvasContainer::Arrange(finalRect, ctx);
        }
        // The layout put the items at rest; grown ones grow again.
        if (magnified) {
            KeepRestBounds();
            ApplyMagnification();
        }
    }

    void UltraCanvasToolbar::ArrangeWithOverflowMenu(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        // Up to three passes, as the container makes a second one for its
        // scrollbar: the items alone, to see whether they fit; with the
        // chevron, to know its size; and without the items that do not fit
        // before it. Display is switched on the layout directly - SetVisible
        // would ask for a new layout from inside this one, every time - so the
        // flex lines this bar keeps for its size are dropped before each pass,
        // or the pass would place the items that were shown before.
        const auto layOut = [this, &finalRect, &ctx]() {
            if (layoutComputed) layoutComputed->valid = false;
            UltraCanvasContainer::Arrange(finalRect, ctx);
        };
        RestoreOverflowItems();
        KeepOverflowButtonLast();
        overflowButton->layout.Hide();
        layOut();

        const bool vertical = (toolbarOrientation == ToolbarOrientation::Vertical);
        const Rect2Df content = GetLocalContentRect();
        const float end = vertical ? content.y + content.height : content.x + content.width;
        const auto farEdge = [vertical](const UltraCanvasUIElement* e) {
            const Rect2Df b = e->GetBounds();
            return vertical ? b.y + b.height : b.x + b.width;
        };
        // Only what is shown: an item the program hid is none of this.
        std::vector<UltraCanvasUIElement*> shown;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            auto* e = static_cast<UltraCanvasUIElement*>(c.get());
            if (e->IsVisible()) shown.push_back(e);
        }
        if (shown.empty() || farEdge(shown.back()) <= end + 0.5f) return;

        overflowButton->layout.Show();
        layOut();
        const Rect2Df chevron = overflowButton->GetBounds();
        const float limit = end - (vertical ? chevron.height : chevron.width) - toolbarAppearance.itemSpacing;

        size_t cut = shown.size();
        for (size_t i = 0; i < shown.size(); ++i) {
            if (farEdge(shown[i]) > limit + 0.5f) { cut = i; break; }
        }
        // A separator or spacer left at the end of the bar divides nothing.
        while (cut > 0 && (dynamic_cast<UltraCanvasSeparator*>(shown[cut - 1]) ||
                           dynamic_cast<UltraCanvasSpacer*>(shown[cut - 1]))) {
            --cut;
        }
        for (size_t i = cut; i < shown.size(); ++i) {
            shown[i]->layout.Hide();
            overflowItems.push_back(shown[i]);
        }
        // A badge follows its item off the bar (it would stay where the item was).
        for (auto& entry : badgeMap) {
            auto item = widgetMap.find(entry.first);
            if (item == widgetMap.end() || !entry.second->IsVisible()) continue;
            if (std::find(overflowItems.begin(), overflowItems.end(), item->second.get()) == overflowItems.end()) continue;
            entry.second->layout.Hide();
            overflowBadges.push_back(entry.second.get());
        }
        layOut();
    }

    void UltraCanvasToolbar::RestoreOverflowItems() {
        // Only what this bar took off: an item the program hid stays hidden.
        for (auto* item : overflowItems) item->layout.Show();
        for (auto* badge : overflowBadges) badge->layout.Show();
        overflowItems.clear();
        overflowBadges.clear();
    }

    void UltraCanvasToolbar::ForgetOverflowItem(UltraCanvasUIElement* element) {
        // The two lists hold plain pointers, and the next layout shows every
        // element in them again: one that leaves the bar must leave them, and
        // leaves shown, as it was before the bar took it off.
        const auto forget = [element](auto& list) {
            auto found = std::find(list.begin(), list.end(), element);
            if (found == list.end()) return;
            element->layout.Show();
            list.erase(found);
        };
        forget(overflowItems);
        forget(overflowBadges);
    }

    void UltraCanvasToolbar::KeepOverflowButtonLast() {
        if (!overflowButton) return;
        const auto& children = Children();
        // The chevron among the items that flow; the badges after it are
        // anchored, not in the flow, so it is enough to follow every item.
        bool itemAfter = false, seen = false;
        for (auto& c : children) {
            if (c.get() == static_cast<CSSLayout::Element*>(overflowButton.get())) { seen = true; continue; }
            if (seen && IsItem(c.get())) { itemAfter = true; break; }
        }
        if (!seen || !itemAfter) return;
        const CSSLayout::Element* chevron = overflowButton.get();
        SortChildren([chevron](const std::shared_ptr<CSSLayout::Element>& a,
                               const std::shared_ptr<CSSLayout::Element>& b) {
            return a.get() != chevron && b.get() == chevron;
        });
    }

    std::vector<std::string> UltraCanvasToolbar::GetOverflowItemIds() const {
        std::vector<std::string> ids;
        for (auto* item : overflowItems) {
            std::string id;
            for (const auto& entry : widgetMap) {
                if (entry.second.get() == item) { id = entry.first; break; }
            }
            ids.push_back(id);
        }
        return ids;
    }

    bool UltraCanvasToolbar::IsItemInOverflowMenu(const std::string& identifier) const {
        auto it = widgetMap.find(identifier);
        if (it == widgetMap.end()) return false;
        return std::find(overflowItems.begin(), overflowItems.end(), it->second.get()) != overflowItems.end();
    }

    namespace {
        // A toolbar button's tooltip as a menu entry: "Undo Move (Ctrl+Z)" is
        // the label "Undo Move" and the shortcut "Ctrl+Z".
        void SplitTooltip(const std::string& tooltip, std::string& label, std::string& shortcut) {
            label = tooltip;
            shortcut.clear();
            const size_t open = tooltip.rfind(" (");
            if (open == std::string::npos || tooltip.empty() || tooltip.back() != ')') return;
            label = tooltip.substr(0, open);
            shortcut = tooltip.substr(open + 2, tooltip.size() - open - 3);
        }

        // What a menu entry calls an item: its text, else its tooltip, else its id.
        std::string EntryName(const std::string& text, const std::string& tooltip, const std::string& id) {
            if (!text.empty()) return text;
            if (!tooltip.empty()) return tooltip;
            return id;
        }
    }

    std::vector<MenuItemData> UltraCanvasToolbar::GetOverflowMenuItems() {
        std::vector<MenuItemData> entries;
        const auto addSeparator = [&entries]() {
            // Never first, never two in a row; a trailing one is dropped below.
            if (!entries.empty() && entries.back().type != MenuItemType::Separator) {
                entries.push_back(MenuItemData::Separator());
            }
        };
        for (auto* item : overflowItems) {
            // Weak references: the entries may outlive an item the program
            // removes while the menu is open.
            std::weak_ptr<UltraCanvasUIElement> weak =
                    std::static_pointer_cast<UltraCanvasUIElement>(item->shared_from_this());
            if (dynamic_cast<UltraCanvasSeparator*>(item)) {
                addSeparator();
            } else if (auto* group = dynamic_cast<UltraCanvasToolGroupButton*>(item)) {
                std::vector<MenuItemData> tools;
                const std::string current = group->GetCurrentItem();
                for (const auto& tool : group->GetItems()) {
                    std::string label, shortcut;
                    SplitTooltip(tool.tooltip.empty() ? tool.id : tool.tooltip, label, shortcut);
                    const std::string toolId = tool.id;
                    MenuItemData entry = MenuItemData::ActionWithShortcut(label, shortcut, tool.iconPath, [weak, toolId]() {
                        if (auto g = std::dynamic_pointer_cast<UltraCanvasToolGroupButton>(weak.lock())) g->SelectItem(toolId);
                    });
                    entry.checked = group->IsPressed() && tool.id == current;
                    entry.enabled = !group->IsDisabled();
                    tools.push_back(std::move(entry));
                }
                std::string label, shortcut;
                SplitTooltip(EntryName("", group->GetTooltip(), group->GetIdentifier()), label, shortcut);
                MenuItemData sub = MenuItemData::Submenu(label, tools);
                sub.iconImage = group->GetIconImage();
                entries.push_back(std::move(sub));
            } else if (auto* button = dynamic_cast<UltraCanvasButton*>(item)) {
                std::string label, shortcut;
                SplitTooltip(EntryName(button->GetText(), button->GetTooltip(), button->GetIdentifier()), label, shortcut);
                MenuItemData entry;
                if (button->CanToggle()) {
                    entry = MenuItemData::Checkbox(label, button->IsPressed(), [weak](bool on) {
                        auto b = std::dynamic_pointer_cast<UltraCanvasButton>(weak.lock());
                        if (!b) return;
                        b->SetPressed(on);
                        if (b->onToggle) b->onToggle(on);
                    });
                    entry.shortcut = shortcut;
                } else {
                    entry = MenuItemData::ActionWithShortcut(label, shortcut, [weak]() {
                        auto b = std::dynamic_pointer_cast<UltraCanvasButton>(weak.lock());
                        if (b && b->onClick) b->onClick();
                    });
                }
                entry.iconImage = button->GetIconImage();
                entry.enabled = !button->IsDisabled();
                entries.push_back(std::move(entry));
            } else if (auto* dropdown = dynamic_cast<UltraCanvasDropdown*>(item)) {
                std::vector<MenuItemData> choices;
                const auto& options = dropdown->GetItems();
                for (size_t i = 0; i < options.size(); ++i) {
                    const int index = static_cast<int>(i);
                    choices.push_back(MenuItemData::Radio(options[i].text, 1, index == dropdown->GetSelectedIndex(), [weak, index]() {
                        if (auto d = std::dynamic_pointer_cast<UltraCanvasDropdown>(weak.lock())) d->SetSelectedIndex(index);
                    }));
                }
                const int selected = dropdown->GetSelectedIndex();
                const std::string shownText = (selected >= 0 && selected < static_cast<int>(options.size()))
                        ? options[selected].text : std::string();
                MenuItemData sub = MenuItemData::Submenu(
                        EntryName(dropdown->GetTooltip(), shownText, dropdown->GetIdentifier()), choices);
                sub.enabled = !dropdown->IsDisabled();
                entries.push_back(std::move(sub));
            }
            // A spacer, a label, a slider, a text field: nothing a menu entry
            // can stand in for.
        }
        while (!entries.empty() && entries.back().type == MenuItemType::Separator) entries.pop_back();
        return entries;
    }

    void UltraCanvasToolbar::OpenOverflowMenu() {
        if (!overflowButton || overflowItems.empty()) return;
        auto* win = GetWindow();
        if (!win) return;
        if (overflowMenu) overflowMenu->CloseMenu();
        overflowMenu = std::make_shared<UltraCanvasMenu>(GetIdentifier() + ".overflow-menu", 0, 0, 220, 0);
        overflowMenu->SetMenuType(MenuType::PopupMenu);
        for (auto& entry : GetOverflowMenuItems()) overflowMenu->AddItem(entry);
        PopupElementSettings settings;
        settings.popupOwner = weak_from_this();
        const Rect2Df b = overflowButton->GetBoundsInWindow();
        const Rect2Di anchor(static_cast<int>(b.x), static_cast<int>(b.y),
                             static_cast<int>(b.width), static_cast<int>(b.height));
        // Under the chevron, its right edge on the button's: the button sits
        // at the end of the bar, so the menu opens inward, not past the window.
        overflowMenu->OpenMenuAnchored(anchor, *win, settings, 1, MenuAnchorAlign::Right);
    }

// ===== RENDERING =====

    void UltraCanvasToolbar::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // Render shadow if enabled (for Docked style)
        if (toolbarAppearance.hasShadow) {
            RenderShadow(ctx);
        }
        // Use base class rendering for background and border
        UltraCanvasContainer::Render(ctx, dirtyRect);

        // Where the items run past an edge, say so over that edge.
        if (overflowMode == ToolbarOverflowMode::Scroll) {
            RenderScrollHints(ctx);
        }
    }

    bool UltraCanvasToolbar::OnEvent(const UCEvent& event) {
        // Handle auto-hide behavior
        if (toolbarVisibility == ToolbarVisibility::AutoHide || toolbarVisibility == ToolbarVisibility::OnHover) {
            if (event.type == UCEventType::MouseEnter) {
                isHovered = true;
                ShowToolbar();
            } else if (event.type == UCEventType::MouseLeave) {
                isHovered = false;
                HideToolbar();
            }
        }

        // A scrolling toolbar answers the wheel along its own axis. Items that
        // outgrow the box are laid out past its edge (ApplyOverflowToChild
        // stops them shrinking) and the container's scroll offset brings
        // them into view; no scrollbar is shown, the wheel is the control.
        if (overflowMode == ToolbarOverflowMode::Scroll && event.type == UCEventType::MouseWheel) {
            const int step = 40 * -event.wheelDelta;   // one notch, natural direction
            const bool scrolled = (toolbarOrientation == ToolbarOrientation::Vertical)
                    ? ScrollByVertical(step) : ScrollByHorizontal(step);
            if (scrolled) {
                RequestRedraw();
                return true;
            }
        }

        // Handle dragging of the toolbar itself. Item reordering is not this:
        // it is driven by the window-level watch (HandleReorderEvent), because
        // the item's own button consumes the press before it could bubble here.
        if (toolbarDragMode == ToolbarDragMode::Movable || toolbarDragMode == ToolbarDragMode::Both) {
            // The bar is grabbed by its own surface - the padding and the gaps
            // between items. A press an item did not take (a label, a
            // separator, a disabled button) climbs here as well, and must not
            // carry the whole bar off.
            if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Left &&
                !PressOnItem(event)) {
                // Window coordinates: the bar moves under the pointer, so a
                // position local to it shifts with every step of the drag.
                BeginDrag(event.pointerWindow);
                // Captured, the moves and the release arrive however far the
                // pointer leaves the bar; uncaptured, the drag stuck on.
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                return true;
            } else if (event.type == UCEventType::MouseMove && isDragging) {
                UpdateDrag(event.pointerWindow);
                return true;
            } else if (event.type == UCEventType::MouseUp && isDragging) {
                EndDrag();
                return true;
            }
        }

        return UltraCanvasContainer::OnEvent(event);
    }

// ===== AUTO-HIDE =====

    void UltraCanvasToolbar::ShowToolbar() {
        if (toolbarVisibility != ToolbarVisibility::AlwaysVisible) {
            isAutoHidden = false;
            SetVisible(true);
            if (onToolbarShow) {
                onToolbarShow();
            }
        }
    }

    void UltraCanvasToolbar::HideToolbar() {
        if (toolbarVisibility == ToolbarVisibility::AutoHide || toolbarVisibility == ToolbarVisibility::OnHover) {
            isAutoHidden = true;
            SetVisible(false);
            if (onToolbarHide) {
                onToolbarHide();
            }
        }
    }

// ===== DRAG & DROP =====

    void UltraCanvasToolbar::EnableItemReordering(bool enable) {
        if (enable) {
            SetDragMode(toolbarDragMode == ToolbarDragMode::Movable
                        ? ToolbarDragMode::Both : ToolbarDragMode::ReorderItems);
        } else {
            if (toolbarDragMode == ToolbarDragMode::ReorderItems) {
                SetDragMode(ToolbarDragMode::DragNone);
            } else if (toolbarDragMode == ToolbarDragMode::Both) {
                SetDragMode(ToolbarDragMode::Movable);
            }
            reorderCandidate = -1;
            reorderActive = false;
        }
        UpdatePointerFilter();
    }

    void UltraCanvasToolbar::SetWindow(UltraCanvasWindowBase* win) {
        if (win != GetWindow() && pointerFilterInstalled) {
            if (auto* old = GetWindow()) old->UnInstallWindowEventFilter(PointerFilterId());
            pointerFilterInstalled = false;
            reorderCandidate = -1;
            reorderActive = false;
        }
        // Out of its window the pointer is not over it.
        if (win != GetWindow()) {
            StopMagnificationTimer();
            pointerNear = false;
            magnification.amount = 0.0f;
            ApplyMagnification();
        }
        UltraCanvasContainer::SetWindow(win);
        UpdatePointerFilter();
    }

    std::string UltraCanvasToolbar::PointerFilterId() const {
        std::ostringstream id;
        id << "toolbar.pointer." << GetIdentifier() << '.' << static_cast<const void*>(this);
        return id.str();
    }

    bool UltraCanvasToolbar::NeedsPointerFilter() const {
        return IsItemReorderingEnabled() || HasContextMenu() || toolbarAppearance.enableMagnification ||
               (overflowMode == ToolbarOverflowMode::Scroll && scrollHints);
    }

    void UltraCanvasToolbar::SetOnContextMenu(ContextMenuHandler handler) {
        contextMenuHandler = std::move(handler);
        contextPressPending = false;
        UpdatePointerFilter();
    }

    bool UltraCanvasToolbar::HandleContextMenuEvent(const UCEvent& event) {
        if (!contextMenuHandler || !IsVisible()) return false;
        if (event.button != UCMouseButton::Right) return false;
        if (event.type != UCEventType::MouseDown && event.type != UCEventType::MouseUp) return false;
        const Point2Df local = MapToLocal(Point2Df(static_cast<float>(event.pointerWindow.x),
                                                   static_cast<float>(event.pointerWindow.y)));
        if (!GetLocalBounds().Contains(local)) {
            if (event.type == UCEventType::MouseUp) contextPressPending = false;
            return false;
        }
        // The press is taken, so no item reacts to it; the release opens the
        // menu, which then does not see a release it would take for a pick.
        if (event.type == UCEventType::MouseDown) {
            contextPressPending = true;
            return true;
        }
        if (!contextPressPending) return false;
        contextPressPending = false;
        std::string itemId;
        const int index = IndexOfItem(ItemAtLocal(local).get());
        if (index >= 0) {
            const auto order = GetItemOrder();
            if (index < static_cast<int>(order.size())) itemId = order[static_cast<size_t>(index)];
        }
        // A copy: the handler may rebuild the bar and set another handler.
        ContextMenuHandler handler = contextMenuHandler;
        handler(event.pointerWindow, itemId);
        return true;
    }

    void UltraCanvasToolbar::UpdatePointerFilter() {
        auto* win = GetWindow();
        const bool needed = win && NeedsPointerFilter();
        if (needed && !pointerFilterInstalled) {
            win->InstallEventFilter(PointerFilterId(),
                                    [this](const UCEvent& e) { return HandlePointerEvent(e); },
                                    {UCEventType::MouseDown, UCEventType::MouseMove, UCEventType::MouseUp,
                                     UCEventType::MouseLeave});
            pointerFilterInstalled = true;
        } else if (!needed && pointerFilterInstalled) {
            if (win) win->UnInstallWindowEventFilter(PointerFilterId());
            pointerFilterInstalled = false;
            reorderCandidate = -1;
            reorderActive = false;
        }
    }

    bool UltraCanvasToolbar::HandlePointerEvent(const UCEvent& event) {
        HandleMagnificationEvent(event);
        return HandleContextMenuEvent(event) || HandleScrollHintEvent(event) || HandleReorderEvent(event);
    }

// ===== SCROLL HINTS =====

    bool UltraCanvasToolbar::ScrollHintsActive() const {
        if (overflowMode != ToolbarOverflowMode::Scroll || !scrollHints) return false;
        const auto& bar = (toolbarOrientation == ToolbarOrientation::Vertical)
                ? verticalScrollbar : horizontalScrollbar;
        return bar && bar->GetMaxScrollPosition() > 0;
    }

    int UltraCanvasToolbar::ScrollHintAtLocal(const Point2Df& local) const {
        if (!ScrollHintsActive()) return 0;
        const Rect2Df b = GetLocalBounds();
        if (!b.Contains(local)) return 0;
        const bool vertical = toolbarOrientation == ToolbarOrientation::Vertical;
        const auto& bar = vertical ? verticalScrollbar : horizontalScrollbar;
        const int pos = bar->GetScrollPosition();
        const int max = bar->GetMaxScrollPosition();
        const float along = vertical ? local.y - b.y : local.x - b.x;
        const float length = vertical ? b.height : b.width;
        if (pos > 0 && along < ScrollHintSize) return -1;
        if (pos < max && along >= length - ScrollHintSize) return +1;
        return 0;
    }

    bool UltraCanvasToolbar::HandleScrollHintEvent(const UCEvent& event) {
        if (event.type != UCEventType::MouseDown || event.button != UCMouseButton::Left) return false;
        if (!IsVisible() || reorderActive || !ScrollHintsActive()) return false;
        const Point2Df local = MapToLocal(Point2Df(static_cast<float>(event.pointerWindow.x),
                                                   static_cast<float>(event.pointerWindow.y)));
        const int direction = ScrollHintAtLocal(local);
        if (direction == 0) return false;
        // A page: what is in view less the hint over its edge, so the item
        // under the chevron is the first one shown after the step.
        const bool vertical = toolbarOrientation == ToolbarOrientation::Vertical;
        const Rect2Di content = GetContentArea();
        const int page = std::max(1, static_cast<int>(
                (vertical ? content.height : content.width) - ScrollHintSize));
        if (vertical) ScrollByVertical(direction * page);
        else          ScrollByHorizontal(direction * page);
        RequestRedraw();
        return true;   // the item under the chevron does not get the press
    }

    void UltraCanvasToolbar::RenderScrollHints(IRenderContext* ctx) {
        if (!ctx || !ScrollHintsActive()) return;
        const bool vertical = toolbarOrientation == ToolbarOrientation::Vertical;
        const auto& bar = vertical ? verticalScrollbar : horizontalScrollbar;
        const int pos = bar->GetScrollPosition();
        const int max = bar->GetMaxScrollPosition();
        const Rect2Df b = GetLocalBounds();
        const double s = ScrollHintSize;

        // The strip covers the clipped edge of the item under it in the
        // toolbar's own colour; the triangle points the way the items go.
        auto chevron = [&](const Rect2Dd& strip, int direction) {
            ctx->SetFillPaint(toolbarAppearance.backgroundColor);
            ctx->FillRectangle(strip);
            const double cx = strip.x + strip.width / 2.0;
            const double cy = strip.y + strip.height / 2.0;
            const double half = 5.0, depth = 3.0;
            ctx->ClearPath();
            if (vertical) {
                const double tip = cy + direction * depth, base = cy - direction * depth;
                ctx->MoveTo(cx - half, base);
                ctx->LineTo(cx, tip);
                ctx->LineTo(cx + half, base);
            } else {
                const double tip = cx + direction * depth, base = cx - direction * depth;
                ctx->MoveTo(base, cy - half);
                ctx->LineTo(tip, cy);
                ctx->LineTo(base, cy + half);
            }
            ctx->ClosePath();
            ctx->SetFillPaint(toolbarAppearance.foregroundColor);
            ctx->FillPathPreserve();
            ctx->ClearPath();
        };
        if (vertical) {
            if (pos > 0)   chevron(Rect2Dd(b.x, b.y, b.width, s), -1);
            if (pos < max) chevron(Rect2Dd(b.x, b.y + b.height - s, b.width, s), +1);
        } else {
            if (pos > 0)   chevron(Rect2Dd(b.x, b.y, s, b.height), -1);
            if (pos < max) chevron(Rect2Dd(b.x + b.width - s, b.y, s, b.height), +1);
        }
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasToolbar::ItemAtLocal(const Point2Df& local) const {
        // Children's bounds are in this container's frame, before the scroll
        // offset that Render subtracts; put the pointer into the same frame.
        auto* self = const_cast<UltraCanvasToolbar*>(this);
        const Point2Df p(local.x + self->GetHorizontalScrollPosition(),
                         local.y + self->GetVerticalScrollPosition());
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            auto item = std::static_pointer_cast<UltraCanvasUIElement>(c);
            if (item->IsVisible() && item->GetBounds().Contains(p)) return item;
        }
        return nullptr;
    }

    int UltraCanvasToolbar::IndexOfItem(const UltraCanvasUIElement* item) const {
        if (!item) return -1;
        int index = 0;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            if (static_cast<const UltraCanvasUIElement*>(c.get()) == item) return index;
            ++index;
        }
        return -1;
    }

    int UltraCanvasToolbar::ItemSlotAtLocal(const Point2Df& local) const {
        auto item = ItemAtLocal(local);
        if (!item) return -1;
        // The place it occupies on screen, not the place it has in the list:
        // the items are counted along the bar, by the rectangles they were
        // last drawn in. The two agree except between a reorder and the
        // layout that carries it out - which is exactly when a drag asks.
        const bool vertical = (toolbarOrientation == ToolbarOrientation::Vertical);
        const Rect2Df mine = item->GetBounds();
        const float minePos = vertical ? mine.y : mine.x;
        int slot = 0;
        for (auto& c : Children()) {
            if (!IsItem(c.get())) continue;
            auto* other = static_cast<UltraCanvasUIElement*>(c.get());
            if (other == item.get() || !other->IsVisible()) continue;
            const Rect2Df bounds = other->GetBounds();
            if ((vertical ? bounds.y : bounds.x) < minePos) ++slot;
        }
        return slot;
    }

    bool UltraCanvasToolbar::HandleReorderEvent(const UCEvent& event) {
        if (!IsItemReorderingEnabled() || !IsVisible()) return false;
        // The filter sees every dispatch of a pointer event, with `pointer`
        // already mapped to the target element; the window position is the
        // one frame every dispatch of one event shares.
        const Point2Df local = MapToLocal(Point2Df(static_cast<float>(event.pointerWindow.x),
                                                   static_cast<float>(event.pointerWindow.y)));
        auto* app = UltraCanvasApplication::GetInstance();

        switch (event.type) {
            case UCEventType::MouseDown: {
                if (event.button != UCMouseButton::Left) return false;
                // A press while a drag is under way: the release that ended
                // the last one went to another window (a button that brought
                // an application up over the pointer). That drag is over -
                // swallowing this press kept every click on the bar from
                // its buttons.
                if (reorderActive) EndStaleReorder();
                if (!GetLocalBounds().Contains(local)) { reorderCandidate = -1; return false; }
                auto item = ItemAtLocal(local);
                // Spacers and separators take no events and are not dragged.
                if (!item || !item->Contains(item->MapToLocal(Point2Df(
                        static_cast<float>(event.pointerWindow.x),
                        static_cast<float>(event.pointerWindow.y))))) {
                    reorderCandidate = -1;
                    return false;
                }
                const int index = IndexOfItem(item.get());
                if (index < 0) { reorderCandidate = -1; return false; }
                reorderCandidate = index;
                reorderIndex = index;
                reorderStart = event.pointerWindow;
                return false;   // the item still gets its press
            }
            case UCEventType::MouseMove: {
                if (reorderCandidate < 0) return false;
                // No button held (where the platform says): the press ended
                // in another window. Taken for a drag, it had the item
                // follow the pointer the next time it came over the bar.
                if (event.heldButtons >= 0 && (event.heldButtons & static_cast<int>(UCMouseButton::Left)) == 0) {
                    EndStaleReorder();
                    return false;
                }
                if (!reorderActive) {
                    const int dx = event.pointerWindow.x - reorderStart.x;
                    const int dy = event.pointerWindow.y - reorderStart.y;
                    const int along = (toolbarOrientation == ToolbarOrientation::Vertical) ? dy : dx;
                    if (std::abs(along) < ReorderDragThreshold) return false;
                    reorderActive = true;
                    // The press becomes a drag: a plain button would otherwise
                    // stay drawn pressed, since the release never reaches it.
                    if (auto button = std::dynamic_pointer_cast<UltraCanvasButton>(GetWidgetAt(reorderIndex))) {
                        if (!button->CanToggle()) button->SetPressed(false);
                    }
                    if (app) app->CaptureMouse(this);
                }
                // The place under the pointer, counted in the order the
                // items are drawn - not their order in the list, which a
                // move changes at once while the rectangles follow only at
                // the next layout. Asking the list was what sent a dragged
                // item straight back where it came from.
                const int target = ItemSlotAtLocal(local);
                if (target >= 0 && target != reorderIndex) {
                    // Move without the public callback: one notification on
                    // release says where the item ended up.
                    auto saved = std::move(onItemReordered);
                    onItemReordered = nullptr;
                    MoveItem(reorderIndex, target);
                    onItemReordered = std::move(saved);
                    reorderIndex = target;
                }
                return true;
            }
            case UCEventType::MouseUp: {
                if (reorderCandidate < 0) return false;
                const bool wasDragging = reorderActive;
                const int from = reorderCandidate;
                const int to = reorderIndex;
                reorderCandidate = -1;
                reorderIndex = -1;
                reorderActive = false;
                if (!wasDragging) return false;   // a click: the item handles it
                if (app) app->ReleaseMouse();
                if (from != to && onItemReordered) onItemReordered(from, to);
                RequestRedraw();
                return true;
            }
            default:
                return false;
        }
    }

    void UltraCanvasToolbar::EndStaleReorder() {
        const bool wasDragging = reorderActive;
        const int from = reorderCandidate;
        const int to = reorderIndex;
        reorderCandidate = -1;
        reorderIndex = -1;
        reorderActive = false;
        if (!wasDragging) return;
        // The item stays where the drag took it, as on a release.
        if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
        if (from >= 0 && to >= 0 && from != to && onItemReordered) onItemReordered(from, to);
        RequestRedraw();
    }

    bool UltraCanvasToolbar::PressOnItem(const UCEvent& event) {
        // Hit-tested as the window hit-tests the press (scrolling, clipping,
        // the bar's own scroll area), from the parent's frame, where
        // FindElementAtPoint starts.
        const Rect2Df bounds = GetBounds();
        UltraCanvasUIElement* hit = FindElementAtPoint(
                Point2Df(bounds.x + event.pointer.x, bounds.y + event.pointer.y), true);
        return hit && hit != this;
    }

    void UltraCanvasToolbar::BeginDrag(const Point2Di& startPos) {
        isDragging = true;
        dragStartPos = startPos;
        originalPos = Point2Di(static_cast<int>(GetX()), static_cast<int>(GetY()));
    }

    void UltraCanvasToolbar::UpdateDrag(const Point2Di& currentPos) {
        if (!isDragging) return;

        int deltaX = currentPos.x - dragStartPos.x;
        int deltaY = currentPos.y - dragStartPos.y;

        // The CSS position, which the layout resolves from: SetPosition only
        // wrote the laid-out bounds, and the next layout pass put the bar
        // back where it was. A bar that sat in its parent's flow floats from
        // here on, where it was dropped.
        SetElementAbsolutePosition(Point2Df(static_cast<float>(originalPos.x + deltaX),
                                            static_cast<float>(originalPos.y + deltaY)));
        RequestRedraw();
    }

    void UltraCanvasToolbar::EndDrag() {
        isDragging = false;
    }

// ===== INTERNAL HELPERS =====

    void UltraCanvasToolbar::CreateOverflowMenu() {
        // The chevron at the end of the bar; the menu itself is made each
        // time it opens, from the items in it then (OpenOverflowMenu).
        if (overflowButton) return;
        overflowButton = std::make_shared<UltraCanvasButton>(GetIdentifier() + ".overflow", 0, 0, 0, 32, "");
        overflowButton->SetTooltip("More");
        overflowButton->onClick = [this]() { OpenOverflowMenu(); };
        overflowButton->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        // Shown by Arrange only while something does not fit.
        overflowButton->layout.Hide();
        AddChild(overflowButton);
        UpdateOverflowButton();
        InvalidateLayout();
    }

    void UltraCanvasToolbar::UpdateOverflowButton() {
        if (!overflowButton) return;
        // Down in a horizontal bar, whose menu opens below; right in a
        // vertical one, beside it.
        const bool vertical = (toolbarOrientation == ToolbarOrientation::Vertical);
        overflowButton->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/menu/" +
                                              (vertical ? "chevron-right.svg" : "chevron-down.svg")));
        ApplyButtonAppearance(overflowButton, true);
    }

// ===== MAGNIFICATION =====

    UltraCanvasToolbar::~UltraCanvasToolbar() {
        StopMagnificationTimer();
    }

    Rect2Df UltraCanvasToolbar::GetItemRestBounds(const UltraCanvasUIElement& item) const {
        const auto found = restBounds.find(&item);
        return found != restBounds.end() ? found->second : const_cast<UltraCanvasUIElement&>(item).GetBounds();
    }

    void UltraCanvasToolbar::KeepRestBounds() {
        restBounds.clear();
        for (auto& c : Children()) {
            auto* child = static_cast<UltraCanvasUIElement*>(c.get());
            if (child) restBounds[child] = child->GetBounds();
        }
    }

    void UltraCanvasToolbar::Magnify(const ItemMagnification& by, bool hostMovesBar) {
        magnification = by;
        magnificationFollowed = hostMovesBar;
        // Items past the bar's own box are drawn, not cut off.
        if (by.IsActive() && style.clipChildren) {
            style.clipChildren = false;
        }
        ApplyMagnification();
    }

    void UltraCanvasToolbar::ApplyMagnification() {
        const bool active = magnification.IsActive() && CanMagnify();
        if (!active && !magnified) return;
        if (!magnified) KeepRestBounds();   // at rest now: what it grows from
        magnified = active;

        const bool vertical = toolbarOrientation == ToolbarOrientation::Vertical;
        // Which side of an item stays where it is: the one towards the edge
        // of the window the bar lies on.
        const bool keepFarSide = vertical ? toolbarPosition == ToolbarPosition::Right
                                          : toolbarPosition == ToolbarPosition::Bottom;
        const float origin = active && magnificationFollowed ? magnification.Place(0.0f) : 0.0f;
        const auto grown = [&](const Rect2Df& rest) {
            if (!active) return rest;
            const float from = vertical ? rest.y : rest.x;
            const float length = vertical ? rest.height : rest.width;
            const float across = vertical ? rest.width : rest.height;
            const float place = magnification.Place(from) - origin;
            const float scale = magnification.ItemScale(from, from + length);
            Rect2Df now = rest;
            (vertical ? now.y : now.x) = place;
            (vertical ? now.height : now.width) = length * scale;
            (vertical ? now.width : now.height) = across * scale;
            if (keepFarSide) (vertical ? now.x : now.y) -= across * (scale - 1.0f);
            return now;
        };
        for (auto& c : Children()) {
            auto* child = static_cast<UltraCanvasUIElement*>(c.get());
            if (!IsItem(c.get())) continue;
            const auto rest = restBounds.find(child);
            if (rest == restBounds.end()) continue;   // added since: placed by the layout to come
            const Rect2Df now = grown(rest->second);
            child->SetBounds(now);
            if (auto* button = dynamic_cast<UltraCanvasButton*>(child)) {
                const float length = vertical ? rest->second.height : rest->second.width;
                button->SetIconScale(length > 0.0f ? (vertical ? now.height : now.width) / length : 1.0f,
                                     active ? magnification.scale : 1.0f);
            }
        }
        // A badge keeps its size and its place at the item's corner.
        for (const auto& [id, badge] : badgeMap) {
            const auto rest = restBounds.find(badge.get());
            const auto item = widgetMap.find(id);
            if (rest == restBounds.end() || item == widgetMap.end()) continue;
            const auto itemRest = restBounds.find(item->second.get());
            if (itemRest == restBounds.end()) continue;
            const Rect2Df was = itemRest->second, now = grown(was);
            Rect2Df place = rest->second;
            const bool right = badgeCorner == BadgeCorner::TopRight || badgeCorner == BadgeCorner::BottomRight;
            const bool bottom = badgeCorner == BadgeCorner::BottomLeft || badgeCorner == BadgeCorner::BottomRight;
            place.x += right ? now.Right() - was.Right() : now.x - was.x;
            place.y += bottom ? now.Bottom() - was.Bottom() : now.y - was.y;
            badge->SetBounds(place);
        }
        RequestRedraw();
    }

    bool UltraCanvasToolbar::CanMagnify() const {
        // Items out of view would grow into it, and the pointer's place in
        // a scrolled bar is not its place along the items.
        const auto& bar = toolbarOrientation == ToolbarOrientation::Vertical ? verticalScrollbar : horizontalScrollbar;
        return overflowMode != ToolbarOverflowMode::Scroll || !bar || bar->GetMaxScrollPosition() <= 0;
    }

    bool UltraCanvasToolbar::HandleMagnificationEvent(const UCEvent& event) {
        if (!toolbarAppearance.enableMagnification) return false;
        if (event.type == UCEventType::MouseLeave) {
            // The pointer out of the window - or off one element onto the
            // next, whose move follows in the same turn and takes this back.
            SetPointerNear(false);
            return false;
        }
        if (event.type != UCEventType::MouseMove || !IsVisible()) return false;
        const Point2Df local = MapToLocal(Point2Df(static_cast<float>(event.pointerWindow.x),
                                                   static_cast<float>(event.pointerWindow.y)));
        const bool vertical = toolbarOrientation == ToolbarOrientation::Vertical;
        const float along = vertical ? local.y : local.x;
        const float across = vertical ? local.x : local.y;
        const float length = vertical ? GetHeight() : GetWidth();
        const float thickness = vertical ? GetWidth() : GetHeight();
        // Over the bar, or over an item where it has grown past it.
        const float grow = magnified ? thickness * (toolbarAppearance.magnificationScale - 1.0f) : 0.0f;
        const float spread = magnified ? magnification.LengthAdded() / 2.0f : 0.0f;
        const bool farSide = vertical ? toolbarPosition == ToolbarPosition::Right
                                      : toolbarPosition == ToolbarPosition::Bottom;
        const bool isNear = CanMagnify() && along >= -spread && along < length + spread &&
                          across >= (farSide ? -grow : 0.0f) && across < thickness + (farSide ? 0.0f : grow);
        if (isNear) {
            magnification.scale = toolbarAppearance.magnificationScale;
            magnification.radius = toolbarAppearance.magnificationRadius;
            magnification.pointer = along;
        }
        SetPointerNear(isNear);
        if (isNear && magnification.amount > 0.0f) Magnify(magnification);
        return false;   // the item under the pointer has it as well
    }

    void UltraCanvasToolbar::SetPointerNear(bool isNear) {
        pointerNear = isNear;
        const float target = isNear ? 1.0f : 0.0f;
        if (magnification.amount == target && magnified == isNear) return;
        if (!isNear && !magnified) return;
        if (!magnified && magnification.amount != 0.0f) magnification.amount = 0.0f;
        if (magnificationTimer != 0) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) {
            magnification.amount = target;
            Magnify(magnification);
            return;
        }
        magnificationStep = std::chrono::steady_clock::now();
        magnificationTimer = app->StartTimer(16, true, [this](TimerId) { StepMagnification(); });
    }

    void UltraCanvasToolbar::StepMagnification() {
        const auto now = std::chrono::steady_clock::now();
        const float passed = std::chrono::duration<float>(now - magnificationStep).count();
        magnificationStep = now;
        auto* app = UltraCanvasApplication::GetInstance();
        const bool still = !toolbarAppearance.enableAnimations || toolbarAppearance.animationDuration <= 0.0f ||
                           (app && app->GetHostAppearance().reduceMotion);
        const float step = still ? 1.0f : passed / toolbarAppearance.animationDuration;
        magnification.amount = std::clamp(magnification.amount + (pointerNear ? step : -step), 0.0f, 1.0f);
        if (magnification.amount == (pointerNear ? 1.0f : 0.0f)) StopMagnificationTimer();
        Magnify(magnification);
    }

    void UltraCanvasToolbar::StopMagnificationTimer() {
        if (magnificationTimer == 0) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(magnificationTimer);
        magnificationTimer = 0;
    }

    void UltraCanvasToolbar::RenderShadow(IRenderContext* ctx) {
        // Element-local space — ctx already translated to element origin
        Rect2Di bounds = GetLocalBounds();

        // Draw shadow
        ctx->SetFillPaint(toolbarAppearance.shadowColor);
        ctx->FillRoundedRectangle(Rect2Dd(
                                          toolbarAppearance.shadowOffset.x,
                                          toolbarAppearance.shadowOffset.y,
                                          finalBounds.width,
                                          finalBounds.height
                                  ),
                GetBorderTopWidth()
        );
    }

// ===== TOOLBAR BUILDER IMPLEMENTATION =====

    UltraCanvasToolbarBuilder::UltraCanvasToolbarBuilder(const std::string& identifier) {
        toolbar = std::make_shared<UltraCanvasToolbar>(identifier, 0, 0, 800, 48);
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::SetOrientation(ToolbarOrientation orient) {
        toolbar->SetOrientation(orient);
        ApplyThickness();
        return *this;
    }

    void UltraCanvasToolbarBuilder::ApplyThickness() {
        // The builder makes every toolbar 800 x 48 before it knows the shape.
        // Turned vertical, that 800 px width would stay behind as the floor
        // (which gave Texter's side toolbar half the window). SetBounds in
        // SetDimensions sets no size either, so the floor would never be
        // replaced. Either call sets the thickness again from the numbers the
        // host passed, or the default 48 when it passed none.
        const bool vertical = toolbar->GetOrientation() == ToolbarOrientation::Vertical;
        int thickness = 48;
        if (dimensionsSet) {
            thickness = vertical ? requestedWidth : requestedHeight;
        }
        toolbar->SetThickness(static_cast<float>(thickness));
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::SetToolbarPosition(ToolbarPosition pos) {
        toolbar->SetToolbarPosition(pos);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::SetAppearance(const ToolbarAppearance& app) {
        toolbar->SetAppearance(app);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::SetOverflowMode(ToolbarOverflowMode mode) {
        toolbar->SetOverflowMode(mode);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::SetDimensions(int x, int y, int width, int height) {
        if (x > 0 || y > 0) {
            // Non-zero origin: place the toolbar OUT OF FLOW at (x,y), sized w x h — the
            // runtime equivalent of the (id,x,y,w,h) UltraCanvasUIElement constructor. Without
            // this the toolbar stays an in-flow Static child and the parent's CSS layout stacks
            // it at the top-left, ignoring (x,y) (SetBounds only sets finalBounds, which Arrange
            // overwrites). AbsoluteUI (not plain Absolute) so it also grows an auto-sized parent.
            toolbar->SetElementSize({static_cast<float>(width), static_cast<float>(height)});
            toolbar->layoutItem.SetPositionInsets({ CSSLayout::Dimension::Px(static_cast<float>(y)),
                                                    CSSLayout::Dimension::Auto(),
                                                    CSSLayout::Dimension::Auto(),
                                                    CSSLayout::Dimension::Px(static_cast<float>(x)) });
            toolbar->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
            toolbar->InvalidateLayout();
        } else {
            // Zero origin: in-flow size hint; the parent/HBox controls placement (Texter, presets).
            toolbar->SetBounds(Rect2Di(x, y, width, height));
        }
        dimensionsSet = true;
        requestedWidth = width;
        requestedHeight = height;
        ApplyThickness();
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddButton(const std::string& id,
                                                                    const std::string& text,
                                                                    const std::string& icon,
                                                                    std::function<void()> onClick) {
        toolbar->AddButton(id, text, icon, onClick);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddToggleButton(const std::string& id,
                                                                          const std::string& text,
                                                                          const std::string& icon,
                                                                          std::function<void(bool)> onToggle) {
        toolbar->AddToggleButton(id, text, icon, onToggle);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddToolGroup(const std::string& id,
                                                                       const std::vector<ToolGroupItem>& items,
                                                                       std::function<void(const std::string&)> onSelect) {
        toolbar->AddToolGroup(id, items, std::move(onSelect));
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddDropdownButton(const std::string& id,
                                                                            const std::string& text,
                                                                            const std::vector<std::string>& items,
                                                                            std::function<void(const std::string&)> onSelect) {
        toolbar->AddDropdownButton(id, text, items, onSelect);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddSeparator(const std::string& id) {
        toolbar->AddSeparator(id);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddSpacer(int size) {
        toolbar->AddSpacer(size);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddStretch(float stretch) {
        toolbar->AddStretch(stretch);
        return *this;
    }

    UltraCanvasToolbarBuilder& UltraCanvasToolbarBuilder::AddLabel(const std::string& id,
                                                                   const std::string& text) {
        toolbar->AddLabel(id, text);
        return *this;
    }

    std::shared_ptr<UltraCanvasToolbar> UltraCanvasToolbarBuilder::Build() {
        return toolbar;
    }

// ===== PRESET TOOLBAR FACTORIES =====

    namespace ToolbarPresets {

        std::shared_ptr<UltraCanvasToolbar> CreateStandardToolbar(const std::string& identifier) {
            return UltraCanvasToolbarBuilder(identifier)
                    .SetOrientation(ToolbarOrientation::Horizontal)
                    .SetAppearance(ToolbarAppearance::Default())
                    .SetDimensions(0, 0, 800, 36)
                    .Build();
        }

        std::shared_ptr<UltraCanvasToolbar> CreateDockStyleToolbar(const std::string& identifier) {
            return UltraCanvasToolbarBuilder(identifier)
                    .SetOrientation(ToolbarOrientation::Horizontal)
                    .SetAppearance(ToolbarAppearance::MacOSDock())
                    .SetToolbarPosition(ToolbarPosition::Bottom)
                    .SetDimensions(0, 0, 600, 64)
                    .Build();
        }

        std::shared_ptr<UltraCanvasToolbar> CreateRibbonToolbar(const std::string& identifier) {
            return UltraCanvasToolbarBuilder(identifier)
                    .SetOrientation(ToolbarOrientation::Horizontal)
                    .SetAppearance(ToolbarAppearance::Ribbon())
                    .SetDimensions(0, 0, 1024, 100)
                    .Build();
        }

        std::shared_ptr<UltraCanvasToolbar> CreateSidebarToolbar(const std::string& identifier) {
            return UltraCanvasToolbarBuilder(identifier)
                    .SetOrientation(ToolbarOrientation::Vertical)
                    .SetAppearance(ToolbarAppearance::Sidebar())
                    .SetDimensions(0, 0, 48, 600)
                    .Build();
        }

        std::shared_ptr<UltraCanvasToolbar> CreateStatusBar(const std::string& identifier) {
            return UltraCanvasToolbarBuilder(identifier)
                    .SetOrientation(ToolbarOrientation::Horizontal)
                    .SetAppearance(ToolbarAppearance::StatusBar())
                    .SetToolbarPosition(ToolbarPosition::Bottom)
                    .SetDimensions(0, 0, 1024, 24)
                    .Build();
        }

    } // namespace ToolbarPresets


    ToolbarAppearance ToolbarAppearance::FromTheme(const UltraCanvasTheme& theme, const ToolbarAppearance& base) {
        ToolbarAppearance a = base;
        const ThemeRoles& r = theme.roles;
        a.foregroundColor = r.ink;
        a.backgroundColor = r.panel;
        a.separatorColor = r.line;
        a.hoverBackgroundColor = r.hover;
        a.activeBackgroundColor = r.pressed;
        a.disabledBackgroundColor = r.panel;
        a.disabledForegroundColor = r.inkFaint;
        return a;
    }
} // namespace UltraCanvas

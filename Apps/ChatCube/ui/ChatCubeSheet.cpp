// Apps/ChatCube/ui/ChatCubeSheet.cpp
// A menu as a phone shows one: the sheet over the window's bottom edge
// (ChatCubeSheet.h).
// Version: 0.1.1 - an icon with a colour of its own (what deletes: red) keeps it
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#include "ChatCubeSheet.h"
#include "ChatCubeControls.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasWindow.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int   kRowHeight = 48;        // a finger's row
constexpr int   kTileWidth = 84;
constexpr int   kTileHeight = 76;
constexpr float kSheetRadius = 16.0f;

// What a tap on the sheet itself (not on a row) does: nothing - it must not
// reach the dimmed window under it, which closes the sheet.
bool SwallowPointer(const UCEvent& event) {
    switch (event.type) {
        case UCEventType::MouseDown:
        case UCEventType::MouseUp:
        case UCEventType::MouseDoubleClick:
            return true;
        default:
            return false;
    }
}

std::shared_ptr<UltraCanvasButton> SheetRow(const std::string& id, const std::string& label, const std::string& icon) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, 200, kRowHeight, label);
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    StyleButton(b, false, true);
    ButtonStyle& st = b->GetStyle();
    st.fontSize = 11.5f;
    st.cornerRadius = 10.0f;
    b->SetTextAlign(TextAlignment::Left);
    if (!icon.empty()) {
        b->SetIcon(icon);
        b->SetIconSize(20, 20);
        b->SetUseIconAsMask(!IconKeepsColour(icon));
        b->SetIconSpacing(14);
    }
    b->SetPadding(0, 14, 0, 14);
    return b;
}

std::shared_ptr<UltraCanvasButton> SheetTile(const std::string& id, const std::string& label, const std::string& icon) {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, kTileWidth, kTileHeight, label);
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    StyleButton(b, false, true);
    ButtonStyle& st = b->GetStyle();
    st.fontSize = 9.0f;
    st.cornerRadius = 12.0f;
    if (!icon.empty()) {
        b->SetIcon(icon);
        b->SetIconSize(26, 26);
        b->SetUseIconAsMask(!IconKeepsColour(icon));
        b->SetIconSpacing(6);
        b->SetIconPosition(ButtonIconPosition::Top);
    }
    return b;
}

} // namespace

MenuSheet::~MenuSheet() {
    *alive_ = false;
    Close();
}

void MenuSheet::Open(UltraCanvasWindowBase& window, const std::vector<MenuItemData>& items, const std::string& title,
                     Style style) {
    Close();
    std::vector<MenuItemData> shown;
    for (const MenuItemData& item : items) {
        if (item.visible) shown.push_back(item);
    }
    // Only separators: nothing to choose.
    const bool any = std::any_of(shown.begin(), shown.end(),
                                 [](const MenuItemData& i) { return i.type != MenuItemType::Separator; });
    if (!any) return;
    window_ = &window;
    items_ = shown;
    title_ = title;
    style_ = style;

    // The window dimmed, the sheet at its foot.
    overlay_ = std::make_shared<UltraCanvasContainer>("cc-sheet-overlay");
    overlay_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
    if (!overlay_->layoutItem.position) overlay_->layoutItem.position = CSSLayout::Position();
    overlay_->layoutItem.position->left = CSSLayout::Dimension::Px(0);
    overlay_->layoutItem.position->top = CSSLayout::Dimension::Px(0);
    overlay_->layoutItem.position->right = CSSLayout::Dimension::Px(0);
    overlay_->layoutItem.position->bottom = CSSLayout::Dimension::Px(0);
    overlay_->layout.SetFlexColumn()
        .SetFlexJustifyContent(CSSLayout::JustifyContent::End)
        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    overlay_->SetBackgroundColor(Color(0, 0, 0, 110));
    // A tap beside the sheet closes it - pressed and released there: the
    // release of the right click that opened the sheet is not one. Nothing
    // under it is reached.
    std::weak_ptr<bool> alive = alive_;
    pressedBeside_ = false;
    overlay_->eventCallback = [this, alive](const UCEvent& event) {
        if (event.type == UCEventType::MouseDown) {
            pressedBeside_ = true;
            return true;
        }
        if (event.type == UCEventType::MouseUp) {
            if (pressedBeside_)
                if (auto a = alive.lock(); a && *a) CloseThen(nullptr);
            pressedBeside_ = false;
            return true;
        }
        return SwallowPointer(event);
    };

    sheet_ = std::make_shared<UltraCanvasContainer>("cc-sheet");
    sheet_->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    sheet_->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    sheet_->SetMargin(0, 8, 8, 8);
    sheet_->SetPadding(8, 10, 12, 10);
    OnLook(sheet_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, kSheetRadius);
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
    });
    sheet_->eventCallback = SwallowPointer;
    overlay_->AddChild(sheet_);
    Fill(items_, title_, false);
    window.AddChild(overlay_);
    window.InvalidateLayout();
    window.RequestRedraw();
}

void MenuSheet::Fill(const std::vector<MenuItemData>& items, const std::string& title, bool sub) {
    if (!sheet_) return;
    sheet_->ClearChildren();
    // The grip: a sheet, not a dialog.
    auto grip = std::make_shared<UltraCanvasContainer>("cc-sheet-grip");
    grip->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    grip->size.width = CSSLayout::Dimension::Px(36);
    grip->size.height = CSSLayout::Dimension::Px(4);
    grip->SetMargin(0, 0, 6, 0);
    OnLook(grip, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().lineStrong);
        c.SetBorderRadius(2.0f);
    });
    sheet_->AddChild(grip);
    std::weak_ptr<bool> alive = alive_;
    if (sub) {
        auto back = SheetRow("cc-sheet-back", title_.empty() ? Tr("Back") : title_, IconPath("back"));
        back->SetOnClick([this, alive]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, alive]() {
                    if (auto a = alive.lock(); a && *a) Fill(items_, title_, false);
                });
            }
        });
        sheet_->AddChild(back);
    }
    if (!title.empty() && !sub) {
        auto heading = MakeLabel("cc-sheet-title", title, 10.0f, &Look::inkMuted);
        heading->SetMargin(2, 14, 6, 14);
        sheet_->AddChild(heading);
    }
    std::shared_ptr<UltraCanvasContainer> tiles;
    if (style_ == Style::Tiles && !sub) {
        tiles = std::make_shared<UltraCanvasContainer>("cc-sheet-tiles");
        tiles->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(6)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::Start);
        tiles->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        tiles->SetPadding(4, 4, 8, 4);
        sheet_->AddChild(tiles);
    }
    // Words in line: rows without an icon are indented as far as those with one, when there are such.
    const bool anyIcon = std::any_of(items.begin(), items.end(), [](const MenuItemData& i) {
        return i.visible && (!i.iconPath.empty() || i.type == MenuItemType::Checkbox || i.type == MenuItemType::Radio);
    });
    int n = 0;
    for (const MenuItemData& item : items) {
        if (!item.visible) continue;
        const std::string id = "cc-sheet-item-" + std::to_string(n++);
        if (item.type == MenuItemType::Separator) {
            if (tiles) continue;
            auto line = std::make_shared<UltraCanvasContainer>(id);
            line->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            line->size.height = CSSLayout::Dimension::Px(1);
            line->SetMargin(4, 8, 4, 8);
            OnLook(line, [](UltraCanvasContainer& c) { c.SetBackgroundColor(L().line); });
            sheet_->AddChild(line);
            continue;
        }
        if (item.type == MenuItemType::Header) {
            auto heading = MakeLabel(id, item.label, 10.0f, &Look::inkMuted);
            heading->SetMargin(6, 14, 2, 14);
            sheet_->AddChild(heading);
            continue;
        }
        const bool tick = item.type == MenuItemType::Checkbox || item.type == MenuItemType::Radio;
        const bool opens = item.type == MenuItemType::Submenu && !item.onClick;
        const std::string icon = tick ? (item.checked ? IconPath("check") : std::string()) : item.iconPath;
        // A submenu's row ends in an arrow: its items come next.
        const std::string label = opens && !tiles ? item.label + "  \xE2\x80\xBA" : item.label;
        auto b = tiles ? SheetTile(id, label, icon) : SheetRow(id, label, icon);
        // A row without an icon keeps its words in line with the others'.
        if (!tiles && icon.empty() && anyIcon) b->SetPadding(0, 14, 0, 14 + 20 + 14);
        b->SetDisabled(!item.enabled);
        if (opens) {
            const MenuItemData sub = item;
            b->SetOnClick([this, alive, sub]() {
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                    app->PostToUIThread([this, alive, sub]() {
                        if (auto a = alive.lock(); !a || !*a) return;
                        Fill(sub.subItemsProvider ? sub.subItemsProvider() : sub.subItems, sub.label, true);
                    });
                }
            });
        } else if (tick) {
            const std::function<void(bool)> toggle = item.onToggle;
            const bool now = !item.checked;
            b->SetOnClick([this, toggle, now]() { CloseThen([toggle, now]() { if (toggle) toggle(now); }); });
        } else {
            const std::function<void()> run = item.onClick;
            b->SetOnClick([this, run]() { CloseThen(run); });
        }
        if (tiles) tiles->AddChild(b);
        else sheet_->AddChild(b);
    }
    // Cancel: as a tap beside the sheet.
    auto cancel = MakeButton("cc-sheet-cancel", Tr("Cancel"), 200);
    cancel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    cancel->size.height = CSSLayout::Dimension::Px(44);
    cancel->GetStyle().fontSize = 11.5f;
    cancel->GetStyle().cornerRadius = 10.0f;
    cancel->SetMargin(8, 0, 0, 0);
    cancel->SetOnClick([this]() { CloseThen(nullptr); });
    sheet_->AddChild(cancel);
    sheet_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

void MenuSheet::CloseThen(std::function<void()> then) {
    // The sheet holds the button whose click this is: it goes once the click is over.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) {
        Close();
        if (then) then();
        return;
    }
    std::weak_ptr<bool> alive = alive_;
    app->PostToUIThread([this, alive, then]() {
        if (auto a = alive.lock(); a && *a) Close();
        if (then) then();
    });
}

void MenuSheet::Close() {
    if (!overlay_) return;
    if (window_) {
        window_->RemoveChild(overlay_);
        window_->InvalidateLayout();
        window_->RequestRedraw();
    }
    overlay_.reset();
    sheet_.reset();
    items_.clear();
    window_ = nullptr;
}

} // namespace ChatCube

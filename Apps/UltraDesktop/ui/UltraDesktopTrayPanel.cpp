// Apps/UltraDesktop/ui/UltraDesktopTrayPanel.cpp
// The other programs' tray icons, behind the info bar's "Other" button.
// See the header.
// Version: 0.1.1 - the corners are the theme's
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopTrayPanel.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 340;
constexpr int kPanelHeight = 320;
constexpr int kInnerWidth = kPanelWidth - 28;
constexpr int kRowHeight = 40;
constexpr int kRowIcon = 20;
} // namespace

UltraDesktopTrayPanel::UltraDesktopTrayPanel(TrayPanelHooks hooks)
    : UltraDesktopPopupPanel(Tr("Other programs' tray icons"), kPanelWidth, kPanelHeight), hooks_(std::move(hooks)) {}

void UltraDesktopTrayPanel::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
}

void UltraDesktopTrayPanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    auto title = CreateLabel("tray.title", 0, 0, kInnerWidth, 22, Tr("Other programs' tray icons"));
    title->SetFontSize(11.5f);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(PanelColors().text);
    title->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(title);

    list_ = CreateScrollableContainer("tray.list", 0, 0, kInnerWidth, 200, true, false);
    list_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window.AddChild(list_);

    shown_.clear();
    Refresh();
}

void UltraDesktopTrayPanel::Unbuild() {
    list_.reset();
}

void UltraDesktopTrayPanel::Refresh() {
    if (!list_ || !hooks_.list) return;
    const std::vector<TrayPanelEntry> entries = hooks_.list();
    if (entries.empty()) {
        // Nothing left to show: the button that opened the panel has gone too.
        Later([this]() { Close(); });
        return;
    }
    // The rows are buttons the person may be about to click: built again
    // only when the icons changed. (Whether an icon is on the bar changes
    // only by the row's own switch, which already shows it.)
    std::string signature;
    for (const TrayPanelEntry& entry : entries) {
        signature += entry.id + '\t' + entry.name + '\t' + entry.detail + '\t' + entry.iconFile + '\n';
    }
    if (signature == shown_) return;
    shown_ = signature;

    list_->ClearChildren();
    int index = 0;
    for (const TrayPanelEntry& entry : entries) {
        const std::string id = "tray.row" + std::to_string(index++);
        auto row = CreateContainer(id, 0, 0, 0, kRowHeight);
        row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowHeight));
        row->layoutItem.SetFlexShrink(0.0f);
        row->SetBackgroundColor(PanelColors().row);
        row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
        row->SetPadding(3, 8, 3, 3);

        // The icon and the program's name: the row's click, as the icon's
        // own would be. A program without a picture shows its initial.
        std::string caption = entry.name;
        if (entry.iconFile.empty() && !caption.empty()) {
            std::string initial = caption.substr(0, 1);
            std::transform(initial.begin(), initial.end(), initial.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            caption = "[" + initial + "]  " + caption;
        }
        auto open = CreateButton(id + ".open", 0, 0, 120, kRowHeight - 6, caption);
        if (!entry.iconFile.empty()) {
            open->SetIcon(entry.iconFile);
            open->SetIconSize(kRowIcon, kRowIcon);
        }
        ButtonStyle style = open->GetStyle();
        style.normalColor = Colors::Transparent;
        style.hoverColor = PanelColors().raisedHover;
        style.pressedColor = PanelColors().raisedHover;
        style.normalTextColor = PanelColors().text;
        style.hoverTextColor = PanelColors().text;
        style.pressedTextColor = PanelColors().text;
        style.borderWidth = 0;
        style.cornerRadius = ThemeRadius::Control;
        style.fontSize = 10;
        style.textAlign = TextAlignment::Left;
        style.iconSpacing = 8;
        style.useIconAsMask = false;   // in its own colours: a tray icon's colour often is its state
        open->SetStyle(style);
        open->SetGrowToFitText(false);
        open->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        open->SetTooltip(entry.detail.empty() ? entry.name : entry.detail);
        const std::string iconId = entry.id;
        // After this click's handler: closing destroys the button.
        open->onClick = [this, iconId]() {
            Later([this, iconId]() {
                Close();
                if (hooks_.click) hooks_.click(iconId);
            });
        };
        open->onContextMenu = [this, iconId](int, int) {
            Later([this, iconId]() {
                Close();
                if (hooks_.menu) hooks_.menu(iconId);
            });
        };
        row->AddChild(open);

        auto onBar = UltraCanvasSwitch::Create(id + ".bar", 0, 0, Tr("On the bar"));
        onBar->layoutItem.SetFlexShrink(0.0f);
        onBar->SetChecked(entry.onBar);
        const std::string program = entry.program;
        onBar->onStateChanged = [this, program](CheckedState, CheckedState now) {
            const bool on = now == CheckedState::Checked;
            Later([this, program, on]() {
                if (hooks_.setOnBar) hooks_.setOnBar(program, on);
            });
        };
        row->AddChild(onBar);
        list_->AddChild(row);
    }
    list_->InvalidateLayout();
    list_->RequestRedraw();
}

} // namespace UltraDesktop

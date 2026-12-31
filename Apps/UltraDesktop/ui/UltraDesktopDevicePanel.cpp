// Apps/UltraDesktop/ui/UltraDesktopDevicePanel.cpp
// The device panel. See the header.
// Version: 0.4.1 - the corners are the theme's
// Version: 0.4.0 - a row with a button keeps its detail on a line of its own,
//   under the name and the button (beside the button it was cut off where
//   the button began); the status line grows with its text; an entry's
//   action that failed says so in a warning dialog, also after the panel
//   has closed
// Version: 0.3.1 - the buttons grow to their text (the width guessed from bytes was too wide)
// Version: 0.3.0 - SetLiveRefresh
// Version: 0.2.0 - an entry's own button, headings, the message line
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopDevicePanel.h"
#include "UltraDesktopPanelRow.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 340;
constexpr int kPanelHeight = 380;
constexpr int kInnerWidth = kPanelWidth - 28;
// The least a button is wide; it grows to its text (SetGrowToFitText).
constexpr int kButtonMinWidth = 60;
} // namespace

UltraDesktopDevicePanel::UltraDesktopDevicePanel(std::string title, std::function<DevicePanelContent()> read,
                                                 std::vector<DevicePanelAction> actions)
    : UltraDesktopPopupPanel(title, kPanelWidth, kPanelHeight),
      title_(std::move(title)),
      read_(std::move(read)),
      actions_(std::move(actions)) {}

UltraDesktopDevicePanel::~UltraDesktopDevicePanel() {
    StopLiveRefresh();
}

void UltraDesktopDevicePanel::SetLiveRefresh(unsigned intervalMs, bool watchVolumes) {
    refreshMs_ = intervalMs;
    watchVolumes_ = watchVolumes;
    if (IsOpen()) {
        StopLiveRefresh();
        StartLiveRefresh();
    }
}

void UltraDesktopDevicePanel::StartLiveRefresh() {
    if (refreshMs_ == 0 && !watchVolumes_) return;
    if (watchVolumes_) {
        volumesChanged_->store(false);
        volumes_ = std::make_unique<UltraCanvasVolumeMonitor>();
        // On the monitor's thread: only hand the news over.
        volumes_->Start([changed = volumesChanged_]() { changed->store(true); });
    }
    nextRead_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(refreshMs_);
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    timer_ = app->StartTimer(250, true, [this](TimerId) {
        if (!IsOpen() || busy_ || reading_) return;
        const auto now = std::chrono::steady_clock::now();
        bool due = volumesChanged_->exchange(false);
        if (refreshMs_ > 0 && now >= nextRead_) due = true;
        if (!due) return;
        nextRead_ = now + std::chrono::milliseconds(refreshMs_);
        Read();
    });
}

void UltraDesktopDevicePanel::StopLiveRefresh() {
    if (timer_) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
        timer_ = 0;
    }
    if (volumes_) {
        volumes_->Stop();
        volumes_.reset();
    }
}

std::string UltraDesktopDevicePanel::Signature(const DevicePanelContent& content) {
    std::string signature = content.summary + '\n' + content.empty + '\n';
    for (const DevicePanelEntry& entry : content.entries) {
        signature += entry.title + '\t' + entry.detail + '\t' + (entry.highlighted ? "1" : "0") +
                     (entry.heading ? "h" : "") + entry.actionLabel + '\n';
    }
    return signature;
}

void UltraDesktopDevicePanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    auto title = CreateLabel("dev.title", 0, 0, kInnerWidth, 22, title_);
    title->SetFontSize(11.5f);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(PanelColors().text);
    title->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(title);

    summary_ = CreateLabel("dev.summary", 0, 0, kInnerWidth, 34, Tr("Reading..."));
    summary_->SetFontSize(9.5f);
    summary_->SetTextColor(PanelColors().muted);
    summary_->SetWrap(TextWrap::WrapWord);
    summary_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(summary_);

    list_ = CreateScrollableContainer("dev.list", 0, 0, kInnerWidth, 200, true, false);
    list_->layout.SetFlexColumn().SetFlexGap(kPanelRowGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window.AddChild(list_);

    message_ = MakePanelMessage("dev.message", kInnerWidth);
    window.AddChild(message_);

    if (!actions_.empty()) {
        auto footer = std::make_shared<UltraCanvasContainer>("dev.footer");
        footer->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        footer->layoutItem.SetFlexShrink(0.0f);
        int index = 0;
        for (const DevicePanelAction& action : actions_) {
            // A small least width: the button grows to its text (a guess from
            // the label's length in bytes made a Cyrillic, Thai or Hindi
            // button two or three times too wide, past the panel's edge).
            auto button = CreateButton("dev.action" + std::to_string(index++), 0, 0, kButtonMinWidth, 26,
                                       action.label);
            button->layoutItem.SetFlexShrink(0.0f);
            if (!action.tooltip.empty()) button->SetTooltip(action.tooltip);
            const std::function<void()> run = action.run;
            button->onClick = [this, run]() {
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                    app->PostToUIThread([this, run]() {
                        if (run) run();
                        Close();
                    });
                }
            };
            footer->AddChild(button);
        }
        window.AddChild(footer);
    }

    busy_ = false;
    reading_ = false;
    shown_.clear();
    Read();
    StartLiveRefresh();
}

void UltraDesktopDevicePanel::Unbuild() {
    StopLiveRefresh();
    summary_.reset();
    list_.reset();
    message_.reset();
}

void UltraDesktopDevicePanel::Read() {
    if (!read_ || reading_) return;
    reading_ = true;
    work_.Run<DevicePanelContent>(read_, [this](DevicePanelContent content) {
        reading_ = false;
        // A run that started meanwhile applies its own reading.
        if (IsOpen() && !busy_) Apply(content);
    });
}

void UltraDesktopDevicePanel::SetMessage(const std::string& text, bool error) {
    if (!message_) return;
    SetPanelMessage(*message_, text, error);
}

void UltraDesktopDevicePanel::RunEntryAction(const DevicePanelEntry& entry) {
    if (busy_ || !entry.action) return;
    busy_ = true;
    SetMessage(entry.busyText, false);
    // No second action while this one runs: the rows' buttons go grey.
    shown_.clear();
    Apply(content_);
    std::function<std::string()> action = entry.action;
    std::function<DevicePanelContent()> read = read_;
    const std::string doneText = entry.doneText;
    work_.Run<std::pair<std::string, DevicePanelContent>>(
        [action, read]() {
            std::string error = action();
            return std::make_pair(error, read ? read() : DevicePanelContent{});
        },
        [this, doneText](std::pair<std::string, DevicePanelContent> result) {
            busy_ = false;
            const std::string& error = result.first;
            if (IsOpen()) {
                // The buttons were built disabled for the run: rebuild them.
                shown_.clear();
                Apply(result.second);
                SetMessage(error.empty() ? doneText : error, !error.empty());
            }
            // What failed, in a warning dialog - also when the panel has
            // closed meanwhile: a drive that could not be unmounted must
            // not be pulled out, and the status line is gone with the panel.
            if (!error.empty()) Warn(error);
        });
}

void UltraDesktopDevicePanel::Apply(const DevicePanelContent& content) {
    if (!summary_ || !list_) return;
    // The rows are buttons the person may be about to click: rebuilt only
    // when something shown changed.
    const std::string signature = Signature(content) + (busy_ ? "busy" : "");
    if (signature == shown_) return;
    shown_ = signature;
    content_ = content;
    summary_->SetText(content.summary);
    list_->ClearChildren();
    int index = 0;
    for (const DevicePanelEntry& entry : content.entries) {
        const std::string id = "dev.entry" + std::to_string(index++);
        if (entry.heading) {
            auto heading = CreateLabel(id, 0, 0, kInnerWidth - 20, 18, entry.title);
            heading->SetTextColor(PanelColors().muted);
            heading->SetFontSize(9.0f);
            heading->SetFontWeight(FontWeight::Bold);
            heading->layoutItem.SetFlexShrink(0.0f);
            list_->AddChild(heading);
            continue;
        }
        const bool twoLines = !entry.detail.empty();
        const bool hasButton = entry.action && !entry.actionLabel.empty();
        std::shared_ptr<UltraCanvasContainer> row;
        // Where the button goes: the row itself, or the name's line of a
        // row whose detail has a line of its own under name and button.
        std::shared_ptr<UltraCanvasContainer> buttonHost;
        if (twoLines && hasButton) {
            const PanelRow made = MakePanelRow(id, entry.title, entry.detail, entry.highlighted);
            row = made.row;
            buttonHost = made.line;
        } else {
            const int height = twoLines ? 42 : 28;
            row = CreateContainer(id, 0, 0, 0, height);
            row->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
            row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(height));
            row->layoutItem.SetFlexShrink(0.0f);
            row->SetBackgroundColor(entry.highlighted ? PanelColors().rowHighlighted : PanelColors().row);
            row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
            row->SetPadding(4, 8);
            auto texts = std::make_shared<UltraCanvasContainer>(id + ".texts");
            texts->layout.SetFlexColumn().SetFlexGap(1).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            texts->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
            auto name = CreateLabel(id + ".title", 0, 0, kInnerWidth - 36, 18, entry.title);
            name->SetTextColor(PanelColors().text);
            name->SetFontSize(10.0f);
            texts->AddChild(name);
            if (twoLines) {
                auto detail = CreateLabel(id + ".detail", 0, 0, kInnerWidth - 36, 16, entry.detail);
                detail->SetTextColor(PanelColors().muted);
                detail->SetFontSize(8.5f);
                texts->AddChild(detail);
            }
            row->AddChild(texts);
            buttonHost = row;
        }
        if (hasButton) {
            auto button = CreateButton(id + ".action", 0, 0, kButtonMinWidth, 26, entry.actionLabel);
            button->layoutItem.SetFlexShrink(0.0f);
            button->SetDisabled(busy_);
            const DevicePanelEntry copy = entry;
            button->onClick = [this, copy]() {
                // After this click's handler: the run rebuilds the rows.
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                    app->PostToUIThread([this, copy]() { RunEntryAction(copy); });
                }
            };
            buttonHost->AddChild(button);
        }
        list_->AddChild(row);
    }
    if (content.entries.empty() && !content.empty.empty()) {
        auto none = CreateLabel("dev.none", 0, 0, kInnerWidth - 20, 40, content.empty);
        none->SetTextColor(PanelColors().muted);
        none->SetFontSize(9.5f);
        none->SetWrap(TextWrap::WrapWord);
        list_->AddChild(none);
    }
    list_->InvalidateLayout();
    list_->RequestRedraw();
}

} // namespace UltraDesktop

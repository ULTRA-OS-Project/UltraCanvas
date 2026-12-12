// Apps/UltraDesktop/ui/UltraDesktopWifiPanel.cpp
// The Wi-Fi panel. See the header.
// Version: 0.3.0 - A network's signal and state on a line of its own, under its name and buttons; "connecting..." in the row
// Version: 0.2.0 - The password field under the network's name; a failure in a warning dialog
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWifiPanel.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <sstream>
#include <thread>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 360;
constexpr int kPanelHeight = 470;
constexpr int kInnerWidth = kPanelWidth - 28;
constexpr unsigned kRefreshMs = 5000;
// A network's row: its name with the buttons, and under them, at the row's
// whole width, its signal, security and state - beside the buttons that
// line was cut off ("82% signal · WPA2 · co...").
constexpr int kRowLine = 26;     // the name and the buttons
constexpr int kRowDetail = 16;   // signal, security, state
constexpr int kRowHeight = 4 + kRowLine + 2 + kRowDetail + 4;
constexpr int kRowGap = 4;
constexpr int kEntryHeight = 28;
constexpr int kEntryBelow = 8;   // under the password field, inside its network's card

std::string Detail(const WirelessNetwork& network, bool joining) {
    std::string text = TrF("{0}% signal", network.signalPercent);
    text += network.secured ? " · " + network.security : " · " + TrC("Wi-Fi network", "open");
    if (network.connected) text += " · " + TrC("Wi-Fi network", "connected");
    else if (joining) text += " · " + TrC("Wi-Fi network", "connecting...");
    else if (network.known) text += " · " + TrC("Wi-Fi network", "saved");
    return text;
}

std::shared_ptr<UltraCanvasButton> SmallButton(const std::string& id, const std::string& text, int width) {
    auto button = CreateButton(id, 0, 0, width, 26, text);
    button->layoutItem.SetFlexShrink(0.0f);
    return button;
}
} // namespace

UltraDesktopWifiPanel::UltraDesktopWifiPanel(std::function<void()> onChanged, std::function<void()> openMonitor)
    : UltraDesktopPopupPanel("Wi-Fi", kPanelWidth, kPanelHeight),
      onChanged_(std::move(onChanged)),
      openMonitor_(std::move(openMonitor)) {}

UltraDesktopWifiPanel::~UltraDesktopWifiPanel() {
    *alive_ = false;
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        if (timer_) app->StopTimer(timer_);
        if (scrollTimer_) app->StopTimer(scrollTimer_);
    }
}

void UltraDesktopWifiPanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    auto header = std::make_shared<UltraCanvasContainer>("wifi.header");
    header->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->layoutItem.SetFlexShrink(0.0f);
    auto title = CreateLabel("wifi.title", 0, 0, 200, 22, "Wi-Fi");
    title->SetFontSize(11.5f);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(PanelColors().text);
    title->layoutItem.SetFlexGrow(1.0f);
    header->AddChild(title);
    power_ = UltraCanvasSwitch::Create("wifi.power", 0, 0, Tr("On")); // content-sized for long translations
    power_->layoutItem.SetFlexShrink(0.0f);
    power_->onStateChanged = [this](CheckedState, CheckedState now) {
        if (loading_) return;
        const bool on = now == CheckedState::Checked;
        Act(on ? Tr("Switching Wi-Fi on...") : Tr("Switching Wi-Fi off..."), [on]() {
            std::string error;
            UltraCanvasWireless::SetWifiEnabled(on, &error);
            if (on && error.empty()) {
                // The adapter needs a moment before it can scan.
                std::this_thread::sleep_for(std::chrono::seconds(2));
                UltraCanvasWireless::RequestWifiScan();
            }
            return error;
        });
    };
    header->AddChild(power_);
    window.AddChild(header);

    state_ = CreateLabel("wifi.state", 0, 0, kInnerWidth, 18, Tr("Reading..."));
    state_->SetFontSize(9.5f);
    state_->SetTextColor(PanelColors().muted);
    state_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(state_);

    list_ = CreateScrollableContainer("wifi.list", 0, 0, kInnerWidth, 200, true, false);
    list_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window.AddChild(list_);

    message_ = CreateLabel("wifi.message", 0, 0, kInnerWidth, 34, "");
    message_->SetFontSize(9.0f);
    message_->SetTextColor(PanelColors().muted);
    message_->SetWrap(TextWrap::WrapWord);
    message_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(message_);

    auto footer = std::make_shared<UltraCanvasContainer>("wifi.footer");
    footer->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    footer->layoutItem.SetFlexShrink(0.0f);
    scan_ = SmallButton("wifi.scan", Tr("Scan"), 64);
    scan_->onClick = [this]() { Refresh(true); };
    footer->AddChild(scan_);
    if (openMonitor_) {
        auto monitor = SmallButton("wifi.monitor", Tr("Traffic"), 70);
        monitor->SetTooltip(Tr("UltraNetMonitor: what goes over the network"));
        monitor->onClick = [this]() {
            Later([this]() {
                if (openMonitor_) openMonitor_();
                Close();
            });
        };
        footer->AddChild(monitor);
    }
    if (UltraCanvasWireless::HasSystemSettings(WirelessRadio::WiFi)) {
        auto settings = SmallButton("wifi.settings", Tr("System settings"), 120);
        settings->onClick = [this]() {
            std::string error;
            if (!UltraCanvasWireless::OpenSystemSettings(WirelessRadio::WiFi, &error)) SetMessage(error, true);
            else Later([this]() { Close(); });
        };
        footer->AddChild(settings);
    }
    window.AddChild(footer);

    listSignature_.clear();
    passwordFor_.clear();
    password_.reset();
    if (haveStatus_) Apply(status_);
    Refresh(true);
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        if (timer_) app->StopTimer(timer_);
        timer_ = app->StartTimer(kRefreshMs, true, [this](TimerId) {
            if (IsOpen() && !busy_) Refresh(false);
        });
    }
}

void UltraDesktopWifiPanel::Unbuild() {
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        if (timer_) app->StopTimer(timer_);
        if (scrollTimer_) app->StopTimer(scrollTimer_);
    }
    timer_ = 0;
    scrollTimer_ = 0;
    passwordFor_.clear();
    power_.reset();
    state_.reset();
    list_.reset();
    password_.reset();
    message_.reset();
    scan_.reset();
}

void UltraDesktopWifiPanel::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
}

void UltraDesktopWifiPanel::SetMessage(const std::string& text, bool error) {
    if (!message_) return;
    message_->SetText(text);
    message_->SetTextColor(error ? PanelColors().error : PanelColors().muted);
}

void UltraDesktopWifiPanel::Refresh(bool scan) {
    if (reading_) return;
    reading_ = true;
    if (scan && scan_) scan_->SetDisabled(true);
    work_.Run<WirelessWifiStatus>(
        [scan]() {
            if (scan && UltraCanvasWireless::RequestWifiScan()) {
                // The networks a scan finds show a few seconds later.
                std::this_thread::sleep_for(std::chrono::seconds(3));
            }
            return UltraCanvasWireless::ReadWifi();
        },
        [this, scan](WirelessWifiStatus status) {
            reading_ = false;
            if (scan && scan_) scan_->SetDisabled(false);
            status_ = std::move(status);
            haveStatus_ = true;
            if (IsOpen()) Apply(status_);
        });
}

void UltraDesktopWifiPanel::Apply(const WirelessWifiStatus& status) {
    if (!state_ || !power_) return;
    loading_ = true;
    power_->SetChecked(status.enabled);
    power_->SetDisabled(busy_ || !status.adapterPresent || status.hardwareBlocked);
    loading_ = false;

    std::string state;
    if (!status.available || !status.adapterPresent) {
        // The reason can be long; the state line stays one line and the
        // message line, which wraps, says why.
        state = status.available ? Tr("No Wi-Fi adapter.") : Tr("Wi-Fi cannot be reached.");
        if (!busy_ && !status.error.empty()) SetMessage(status.error, !status.available);
    } else if (status.hardwareBlocked) {
        state = Tr("Wi-Fi is off: the computer's wireless switch or key has it off.");
    } else if (!status.enabled) {
        state = Tr("Wi-Fi is off.");
    } else if (!status.connectedSsid.empty()) {
        state = TrF("Connected to {0}", status.connectedSsid);
    } else {
        state = Tr("Not connected");
    }
    if (!status.adapterName.empty() && status.adapterPresent) state += "  (" + status.adapterName + ")";
    state_->SetText(state);
    if (!busy_ && status.available && !status.error.empty() && status.adapterPresent) SetMessage(status.error, true);
    if (scan_) scan_->SetDisabled(busy_ || reading_ || !status.enabled);
    RebuildList();
}

void UltraDesktopWifiPanel::RebuildList() {
    if (!list_) return;
    // While a password is typed the list stands still: a rebuild would take
    // the field, and what is in it, from under the person's hands. (Wi-Fi
    // switched off meanwhile leaves no network to type one for.)
    if (password_ && status_.enabled) return;
    password_.reset();
    if (!status_.enabled) passwordFor_.clear();
    // Rebuilt only when something shown changed: the rows are buttons the
    // person may be about to click.
    std::ostringstream signature;
    signature << busy_ << '|' << status_.enabled << '|' << status_.connectedSsid << '|' << passwordFor_ << '|'
              << joining_ << '\n';
    for (const WirelessNetwork& n : status_.networks) {
        signature << n.ssid << '|' << n.signalPercent / 10 << '|' << n.known << '|' << n.connected << '\n';
    }
    if (signature.str() == listSignature_) return;
    listSignature_ = signature.str();

    list_->ClearChildren();
    if (!status_.enabled || status_.networks.empty()) {
        auto none = CreateLabel("wifi.none", 0, 0, kInnerWidth - 20, 40,
                                !status_.enabled ? "" : reading_ ? Tr("Looking for networks...") : Tr("No networks in reach."));
        none->SetTextColor(PanelColors().muted);
        none->SetFontSize(9.5f);
        list_->AddChild(none);
    }
    int index = 0;
    int askingIndex = -1;
    if (status_.enabled) {
        for (const WirelessNetwork& network : status_.networks) {
            const int position = index;
            const std::string id = "wifi.net" + std::to_string(index++);
            // The network whose password is asked for: its row and the
            // password field under it are one card.
            const bool asking = askingIndex < 0 && !passwordFor_.empty() && !network.connected &&
                                network.ssid == passwordFor_;
            // The network being joined says so in its own row.
            const bool joining = busy_ && !joining_.empty() && !network.connected && network.ssid == joining_;
            auto row = CreateContainer(id, 0, 0, 0, kRowHeight);
            row->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowHeight));
            row->layoutItem.SetFlexShrink(0.0f);
            row->SetBackgroundColor(asking ? Colors::Transparent
                                           : network.connected ? PanelColors().rowHighlighted : PanelColors().row);
            row->SetBorders(0, Colors::Transparent, 6);
            row->SetPadding(4, 8);

            // The name, which gives way to the buttons beside it...
            auto line = CreateContainer(id + ".line", 0, 0, 0, kRowLine);
            line->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
            line->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowLine));
            line->layoutItem.SetFlexShrink(0.0f);
            auto name = CreateLabel(id + ".name", 0, 0, 150, 18, network.ssid);
            name->SetTextColor(PanelColors().text);
            name->SetFontSize(10.0f);
            if (network.connected) name->SetFontWeight(FontWeight::Bold);
            name->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
            line->AddChild(name);
            // ...and under both, at the row's whole width, what there is to
            // say about the network.
            auto detail = CreateLabel(id + ".detail", 0, 0, 150, kRowDetail, Detail(network, joining));
            detail->SetTextColor(joining ? PanelColors().text : PanelColors().muted);
            detail->SetFontSize(8.5f);
            detail->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowDetail));
            detail->layoutItem.SetFlexShrink(0.0f);

            const WirelessNetwork copy = network;
            if (network.connected) {
                auto leave = SmallButton(id + ".leave", Tr("Disconnect"), 84);
                leave->onClick = [this]() {
                    Later([this]() {
                        Act(Tr("Leaving the network..."), []() {
                            std::string error;
                            UltraCanvasWireless::DisconnectWifi(&error);
                            return error;
                        });
                    });
                };
                leave->SetDisabled(busy_);
                line->AddChild(leave);
            } else if (!asking) {
                // (Asked for its password, the network has Join beside the
                // password field instead.)
                auto join = SmallButton(id + ".join", Tr("Connect"), 72);
                join->onClick = [this, copy]() { Later([this, copy]() { Connect(copy); }); };
                join->SetDisabled(busy_);
                line->AddChild(join);
            }
            if (network.known) {
                auto forget = SmallButton(id + ".forget", Tr("Forget"), 60);
                forget->SetTooltip(Tr("Delete the saved password: the next Connect asks for it again"));
                const std::string ssid = network.ssid;
                forget->onClick = [this, ssid]() {
                    Later([this, ssid]() {
                        Act(TrF("Forgetting {0}...", ssid), [ssid]() {
                            std::string error;
                            UltraCanvasWireless::ForgetWifi(ssid, &error);
                            return error;
                        });
                    });
                };
                forget->SetDisabled(busy_);
                line->AddChild(forget);
            }
            row->AddChild(line);
            row->AddChild(detail);
            if (asking) {
                askingIndex = position;
                auto card = std::make_shared<UltraCanvasContainer>(id + ".card");
                card->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
                card->layoutItem.SetFlexShrink(0.0f);
                // A row's ground inside a frame: the highlighted ground
                // already says "joined".
                card->SetBackgroundColor(PanelColors().row);
                card->SetBorders(1, PanelColors().active, 6);
                card->AddChild(row);
                card->AddChild(BuildPasswordEntry(id, network.ssid));
                list_->AddChild(card);
            } else {
                list_->AddChild(row);
            }
        }
    }
    // The network has left the list: nothing to type a password for.
    if (askingIndex < 0) passwordFor_.clear();
    list_->InvalidateLayout();
    list_->RequestRedraw();
    if (askingIndex >= 0) ShowPasswordRow(askingIndex);
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWifiPanel::BuildPasswordEntry(const std::string& id,
                                                                                const std::string& ssid) {
    auto entry = std::make_shared<UltraCanvasContainer>(id + ".passwordEntry");
    entry->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    entry->layoutItem.SetFlexShrink(0.0f);
    entry->SetPadding(0, 8, kEntryBelow, 8);
    password_ = CreatePasswordInput("wifi.password", 0, 0, 120, kEntryHeight);
    password_->SetPlaceholder(Tr("Password"));
    password_->SetTooltip(TrF("Password for {0}", ssid));
    password_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    password_->onEnterPressed = [this](const std::string&) {
        Later([this]() { SubmitPassword(); });
        return true;
    };
    entry->AddChild(password_);
    auto join = SmallButton("wifi.join", Tr("Join"), 56);
    join->onClick = [this]() { Later([this]() { SubmitPassword(); }); };
    entry->AddChild(join);
    auto cancel = SmallButton("wifi.cancel", Tr("Cancel"), 64);
    cancel->onClick = [this]() { Later([this]() { HidePassword(); }); };
    entry->AddChild(cancel);
    return entry;
}

void UltraDesktopWifiPanel::ShowPasswordRow(int index) {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (scrollTimer_) app->StopTimer(scrollTimer_);
    // Once the list has laid the new row out: it scrolls only as far as
    // its rows reach.
    scrollTimer_ = app->StartTimer(30, false, [this, index](TimerId) {
        scrollTimer_ = 0;
        if (!list_ || !password_) return;
        const int top = index * (kRowHeight + kRowGap);
        const int bottom = top + kRowHeight + kEntryHeight + kEntryBelow + 2;   // and the card's frame
        const int shown = list_->GetContentArea().height;
        const int scrolled = list_->GetVerticalScrollPosition();
        if (top < scrolled) list_->ScrollToVertical(top);
        else if (bottom > scrolled + shown) list_->ScrollToVertical(bottom - shown);
    });
}

void UltraDesktopWifiPanel::Act(const std::string& busyText, std::function<std::string()> action,
                                const std::string& passwordFor) {
    if (busy_) return;
    busy_ = true;
    HidePassword();
    SetMessage(busyText, false);
    Apply(status_);
    work_.Run<std::pair<std::string, WirelessWifiStatus>>(
        [action = std::move(action)]() {
            std::string error = action();
            return std::make_pair(error, UltraCanvasWireless::ReadWifi());
        },
        [this, passwordFor](std::pair<std::string, WirelessWifiStatus> result) {
            busy_ = false;
            joining_.clear();
            status_ = std::move(result.second);
            haveStatus_ = true;
            const std::string& error = result.first;
            if (!error.empty()) debugOutput << "UltraDesktop: Wi-Fi: " << error << std::endl;
            if (IsOpen()) {
                SetMessage(error, !error.empty());
                listSignature_.clear();
                Apply(status_);
                // The password was not taken: its field is back under the
                // network, ready for another try once the warning is read.
                if (!error.empty() && !passwordFor.empty()) AskPassword(passwordFor);
            }
            if (onChanged_) onChanged_();
            // Also when the panel has closed meanwhile: joining takes its
            // time, and a failure must not pass unseen.
            if (!error.empty()) Warn(error);
        });
}

void UltraDesktopWifiPanel::Warn(const std::string& text) {
    // The dialog takes the focus, which would close the panel under it.
    HoldOpen(true);
    std::shared_ptr<bool> alive = alive_;
    UltraCanvasDialogManager::ShowMessage(
        text, "Wi-Fi", DialogType::Warning, DialogButtons::OK,
        [this, alive](DialogResult) {
            if (!*alive) return;
            // Once the dialog has gone: the focus is the panel's again, and
            // the password field's when one is open.
            Later([this, alive]() {
                if (!*alive) return;
                HoldOpen(false);
                if (IsOpen() && password_) password_->SetFocus(true);
            });
        },
        IsOpen() ? Window() : ParentWindow());
}

void UltraDesktopWifiPanel::Connect(const WirelessNetwork& network) {
    if (network.secured && !network.known) {
        SetMessage("", false);
        AskPassword(network.ssid);
        return;
    }
    const std::string ssid = network.ssid;
    if (!busy_) joining_ = ssid;
    Act(TrF("Joining {0}...", ssid), [ssid]() {
        std::string error;
        UltraCanvasWireless::ConnectWifi(ssid, "", &error);
        return error;
    });
}

void UltraDesktopWifiPanel::AskPassword(const std::string& ssid) {
    if (!list_ || busy_) return;
    // The list is built again with the password field under `ssid`'s row -
    // or without one, when the network is no longer in it.
    password_.reset();
    passwordFor_ = ssid;
    listSignature_.clear();
    RebuildList();
    if (password_) password_->SetFocus(true);
}

void UltraDesktopWifiPanel::HidePassword() {
    if (passwordFor_.empty() && !password_) return;
    passwordFor_.clear();
    password_.reset();
    listSignature_.clear();
    RebuildList();
}

void UltraDesktopWifiPanel::SubmitPassword() {
    if (!password_ || passwordFor_.empty()) return;
    const std::string ssid = passwordFor_;
    const std::string passphrase = password_->GetText();
    if (passphrase.empty()) {
        SetMessage(TrF("{0} needs its password.", ssid), true);
        return;
    }
    if (!busy_) joining_ = ssid;
    Act(TrF("Joining {0}...", ssid),
        [ssid, passphrase]() {
            std::string error;
            UltraCanvasWireless::ConnectWifi(ssid, passphrase, &error);
            return error;
        },
        ssid);
}

} // namespace UltraDesktop

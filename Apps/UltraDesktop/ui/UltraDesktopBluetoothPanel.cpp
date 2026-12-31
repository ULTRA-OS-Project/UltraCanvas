// Apps/UltraDesktop/ui/UltraDesktopBluetoothPanel.cpp
// The Bluetooth panel. See the header.
// Version: 0.6.1 - the corners are the theme's
// Version: 0.6.0 - a device's signal as the bar of five sections under its
//   first button, where the backend reports one (rssiDbm)
// Version: 0.5.0 - the row of the device being paired, connected,
//   disconnected or removed says so in its info line, as the Wi-Fi row of
//   the network being joined does
// Version: 0.4.0 - a device's kind and battery on a line of their own, under
//                  its name and buttons; what failed in a warning dialog;
//                  the status line grows with its text
// Version: 0.3.0 - pairings and connections a device starts: the panel
//                  opens itself for them (requestOpen)
// Version: 0.2.0 - the pairing prompt
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopBluetoothPanel.h"
#include "UltraDesktopPanelRow.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <future>
#include <mutex>
#include <sstream>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 360;
constexpr int kPanelHeight = 470;
constexpr int kInnerWidth = kPanelWidth - 28;
constexpr unsigned kRefreshMs = 5000;
constexpr unsigned kDiscoveringRefreshMs = 2000;

// `acting`: what is being done to the device right now ("connecting..."),
// "" when nothing is - said in the row itself, as the Wi-Fi panel's row of
// the network being joined does, not only in the status line at the foot.
std::string Detail(const WirelessBluetoothDevice& device, const std::string& acting) {
    std::string text = device.kind.empty() ? Tr("Device") : device.kind;
    if (!acting.empty()) return text + " · " + acting;
    // Connected or not is the row's colour and its button.
    if (device.batteryPercent) text += " · " + TrF("battery {0}%", *device.batteryPercent);
    if (!device.paired && device.rssiDbm) text += " · " + std::to_string(*device.rssiDbm) + " dBm";
    return text;
}

// A device's signal as the 0..100 the rows' bar takes: -40 dBm (beside the
// computer) and better is all of it, -100 dBm none - but a device that is
// seen at all has some.
int SignalPercent(int rssiDbm) {
    return std::clamp((rssiDbm + 100) * 100 / 60, 1, 100);
}

std::shared_ptr<UltraCanvasButton> SmallButton(const std::string& id, const std::string& text, int width) {
    auto button = CreateButton(id, 0, 0, width, 26, text);
    button->layoutItem.SetFlexShrink(0.0f);
    return button;
}
} // namespace

// What the pairing handler's thread and the panel share: the answer the
// thread waits for, and whether the panel is still there to give it.
struct UltraDesktopBluetoothPanel::PairingPrompt {
    std::mutex mutex;
    std::shared_ptr<std::promise<WirelessPairingAnswer>> pending;
    bool alive = true;

    // The waiting request, taken out so it is answered exactly once.
    std::shared_ptr<std::promise<WirelessPairingAnswer>> Take() {
        std::lock_guard<std::mutex> lock(mutex);
        auto taken = std::move(pending);
        pending.reset();
        return taken;
    }
};

namespace {
bool Waits(WirelessPairingStep step) {
    return step == WirelessPairingStep::ConfirmCode || step == WirelessPairingStep::EnterCode ||
           step == WirelessPairingStep::EnterPin || step == WirelessPairingStep::Authorize ||
           step == WirelessPairingStep::AllowConnection;
}
} // namespace

UltraDesktopBluetoothPanel::UltraDesktopBluetoothPanel(std::function<void()> onChanged,
                                                       std::function<void()> requestOpen)
    : UltraDesktopPopupPanel("Bluetooth", kPanelWidth, kPanelHeight),
      onChanged_(std::move(onChanged)),
      requestOpen_(std::move(requestOpen)),
      pairing_(std::make_shared<PairingPrompt>()) {
    UltraCanvasWireless::SetPairingHandler([prompt = pairing_, panel = this](const WirelessPairingRequest& request) {
        return HandlePairing(prompt, panel, request);
    });
}

UltraDesktopBluetoothPanel::~UltraDesktopBluetoothPanel() {
    UltraCanvasWireless::SetPairingHandler(nullptr);
    {
        std::lock_guard<std::mutex> lock(pairing_->mutex);
        pairing_->alive = false;
    }
    if (auto pending = pairing_->Take()) pending->set_value({});
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        if (timer_) app->StopTimer(timer_);
        if (codeTimer_) app->StopTimer(codeTimer_);
    }
}

// On the backend's thread. `panel` is touched only on the UI thread, and
// only while the shared state says it is alive - the destructor, also on
// the UI thread, says otherwise first.
WirelessPairingAnswer UltraDesktopBluetoothPanel::HandlePairing(const std::shared_ptr<PairingPrompt>& prompt,
                                                                UltraDesktopBluetoothPanel* panel,
                                                                const WirelessPairingRequest& request) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return {};
    std::shared_ptr<std::promise<WirelessPairingAnswer>> promise;
    std::future<WirelessPairingAnswer> answer;
    {
        std::lock_guard<std::mutex> lock(prompt->mutex);
        if (!prompt->alive) return {};
        if (Waits(request.step)) {
            if (prompt->pending) prompt->pending->set_value({});   // a request BlueZ gave up on
            promise = std::make_shared<std::promise<WirelessPairingAnswer>>();
            answer = promise->get_future();
            prompt->pending = promise;
        }
    }
    app->PostToUIThread([panel, prompt, request]() {
        bool alive = false;
        {
            std::lock_guard<std::mutex> lock(prompt->mutex);
            alive = prompt->alive;
        }
        if (alive) panel->ShowPrompt(request);
    });
    if (!promise) return {};
    if (answer.wait_for(std::chrono::seconds(90)) != std::future_status::ready) {
        std::lock_guard<std::mutex> lock(prompt->mutex);
        if (prompt->pending == promise) prompt->pending.reset();
        return {};
    }
    return answer.get();
}

void UltraDesktopBluetoothPanel::ShowPrompt(const WirelessPairingRequest& request) {
    if (request.step == WirelessPairingStep::Finished) {
        HidePrompt();
        return;
    }
    // A pairing the device started (or a connection it asks for) finds the
    // panel closed: it opens beside its icon.
    if (!IsOpen() && requestOpen_) requestOpen_();
    if (!promptRow_ || !IsOpen()) {
        AnswerPrompt(false);
        return;
    }
    promptStep_ = request.step;
    const std::string name = !request.name.empty() ? request.name : !request.address.empty() ? request.address
                                                                                                : Tr("the device");
    std::string text;
    bool input = false;
    std::string yes = Tr("OK"), no = Tr("Cancel");
    switch (request.step) {
        case WirelessPairingStep::ShowCode:
            text = TrF("Type this code on {0}, then press Enter:", name);
            break;
        case WirelessPairingStep::ConfirmCode:
            text = TrF("Does {0} show this code?", name);
            yes = Tr("Yes, pair");
            no = Tr("No");
            break;
        case WirelessPairingStep::Authorize:
            text = TrF("{0} asks to pair with this computer. Pair?", name);
            yes = Tr("Pair");
            no = Tr("Refuse");
            break;
        case WirelessPairingStep::AllowConnection:
            text = TrF("{0} asks to connect, and is not one of your trusted devices. Let it?", name);
            yes = Tr("Allow");
            no = Tr("Refuse");
            break;
        case WirelessPairingStep::EnterCode:
            text = TrF("Type the six-digit code {0} shows:", name);
            input = true;
            break;
        case WirelessPairingStep::EnterPin:
            text = TrF("The PIN of {0} (often 0000 or 1234 - see its manual):", name);
            input = true;
            break;
        case WirelessPairingStep::Finished:
            break;
    }
    promptText_->SetText(text);
    promptCode_->SetText(request.code);
    promptCode_->SetVisible(!request.code.empty());
    promptInput_->SetText("");
    promptInput_->SetVisible(input);
    const bool answers = Waits(request.step);
    promptYes_->SetText(yes);
    promptNo_->SetText(no);
    promptYes_->SetVisible(answers);
    promptNo_->SetVisible(answers);
    promptRow_->SetVisible(true);
    if (auto* window = Window()) window->InvalidateLayout();
    if (input) promptInput_->SetFocus(true);
    if (Window()) Window()->RaiseAndFocus();
    // A pairing the device started has no Pair call to say it ended: a
    // shown code goes after a minute.
    if (request.step == WirelessPairingStep::ShowCode) {
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            if (codeTimer_) app->StopTimer(codeTimer_);
            codeTimer_ = app->StartTimer(60000, false, [this](TimerId) {
                codeTimer_ = 0;
                if (promptStep_ == WirelessPairingStep::ShowCode) HidePrompt();
            });
        }
    }
}

void UltraDesktopBluetoothPanel::HidePrompt() {
    promptStep_ = WirelessPairingStep::Finished;
    if (promptRow_) promptRow_->SetVisible(false);
    if (auto* window = Window()) window->InvalidateLayout();
}

void UltraDesktopBluetoothPanel::AnswerPrompt(bool accept) {
    WirelessPairingAnswer answer;
    answer.accept = accept;
    if (accept && promptInput_ && promptInput_->IsVisible()) {
        answer.code = promptInput_->GetText();
        if (answer.code.empty()) {
            SetMessage(Tr("Type the code first."), true);
            return;
        }
    }
    if (auto pending = pairing_->Take()) pending->set_value(answer);
    // A shown code stays until the pairing ends; an answered question goes.
    if (promptStep_ != WirelessPairingStep::ShowCode) HidePrompt();
}

void UltraDesktopBluetoothPanel::Build(UltraCanvasWindow& window) {
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    auto header = std::make_shared<UltraCanvasContainer>("bt.header");
    header->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->layoutItem.SetFlexShrink(0.0f);
    auto title = CreateLabel("bt.title", 0, 0, 200, 22, "Bluetooth");
    title->SetFontSize(11.5f);
    title->SetFontWeight(FontWeight::Bold);
    title->SetTextColor(PanelColors().text);
    title->layoutItem.SetFlexGrow(1.0f);
    header->AddChild(title);
    power_ = UltraCanvasSwitch::Create("bt.power", 0, 0, Tr("On")); // content-sized for long translations
    power_->layoutItem.SetFlexShrink(0.0f);
    power_->onStateChanged = [this](CheckedState, CheckedState now) {
        if (loading_) return;
        const bool on = now == CheckedState::Checked;
        Act(on ? Tr("Switching Bluetooth on...") : Tr("Switching Bluetooth off..."), [on]() {
            std::string error;
            UltraCanvasWireless::SetBluetoothPowered(on, &error);
            return error;
        });
    };
    if (!UltraCanvasWireless::CanSetBluetoothPower()) {
        power_->SetTooltip(Tr("This system switches Bluetooth in its own settings"));
    }
    header->AddChild(power_);
    window.AddChild(header);

    state_ = CreateLabel("bt.state", 0, 0, kInnerWidth, 18, Tr("Reading..."));
    state_->SetFontSize(9.5f);
    state_->SetTextColor(PanelColors().muted);
    state_->layoutItem.SetFlexShrink(0.0f);
    window.AddChild(state_);

    list_ = CreateScrollableContainer("bt.list", 0, 0, kInnerWidth, 200, true, false);
    list_->layout.SetFlexColumn().SetFlexGap(kPanelRowGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    list_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window.AddChild(list_);

    promptRow_ = std::make_shared<UltraCanvasContainer>("bt.prompt");
    promptRow_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    promptRow_->layoutItem.SetFlexShrink(0.0f);
    promptRow_->SetBackgroundColor(PanelColors().row);
    promptRow_->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
    promptRow_->SetPadding(8, 10);
    promptText_ = CreateLabel("bt.promptText", 0, 0, kInnerWidth - 20, 32, "");
    promptText_->SetTextColor(PanelColors().text);
    promptText_->SetFontSize(9.5f);
    promptText_->SetWrap(TextWrap::WrapWord);
    promptRow_->AddChild(promptText_);
    promptCode_ = CreateLabel("bt.promptCode", 0, 0, kInnerWidth - 20, 34, "");
    promptCode_->SetTextColor(PanelColors().text);
    promptCode_->SetFontSize(20.0f);
    promptCode_->SetFontWeight(FontWeight::Bold);
    promptCode_->SetAlignment(TextAlignment::Center);
    promptRow_->AddChild(promptCode_);
    auto answers = std::make_shared<UltraCanvasContainer>("bt.promptAnswers");
    answers->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    promptInput_ = CreateTextInput("bt.promptInput", 0, 0, 120, 28);
    promptInput_->SetPlaceholder(Tr("Code"));
    promptInput_->layoutItem.SetFlexGrow(1.0f);
    promptInput_->onEnterPressed = [this](const std::string&) {
        Later([this]() { AnswerPrompt(true); });
        return true;
    };
    answers->AddChild(promptInput_);
    promptYes_ = SmallButton("bt.promptYes", Tr("OK"), 76);
    promptYes_->onClick = [this]() { Later([this]() { AnswerPrompt(true); }); };
    answers->AddChild(promptYes_);
    promptNo_ = SmallButton("bt.promptNo", Tr("Cancel"), 64);
    promptNo_->onClick = [this]() {
        Later([this]() {
            // The person's own "no": the pairing it ends is not a failure
            // to warn about.
            declined_ = true;
            AnswerPrompt(false);
        });
    };
    answers->AddChild(promptNo_);
    promptRow_->AddChild(answers);
    promptRow_->SetVisible(false);
    window.AddChild(promptRow_);

    message_ = MakePanelMessage("bt.message", kInnerWidth);
    window.AddChild(message_);

    auto footer = std::make_shared<UltraCanvasContainer>("bt.footer");
    footer->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    footer->layoutItem.SetFlexShrink(0.0f);
    discover_ = SmallButton("bt.discover", Tr("Add device"), 96);
    discover_->SetTooltip(Tr("Look for devices in pairing mode"));
    discover_->onClick = [this]() {
        const bool stop = status_.discovering;
        Later([this, stop]() {
            Act(stop ? Tr("Stopping the search...") : Tr("Looking for devices in pairing mode..."), [stop]() {
                std::string error;
                if (stop) UltraCanvasWireless::StopBluetoothDiscovery(&error);
                else UltraCanvasWireless::StartBluetoothDiscovery(&error);
                return error;
            });
        });
    };
    footer->AddChild(discover_);
    if (UltraCanvasWireless::HasSystemSettings(WirelessRadio::Bluetooth)) {
        auto settings = SmallButton("bt.settings", Tr("System settings"), 120);
        settings->onClick = [this]() {
            std::string error;
            if (!UltraCanvasWireless::OpenSystemSettings(WirelessRadio::Bluetooth, &error)) {
                SetMessage(error, true);
                Later([this, error]() { Warn(error); });
            } else {
                Later([this]() { Close(); });
            }
        };
        footer->AddChild(settings);
    }
    window.AddChild(footer);

    listSignature_.clear();
    if (haveStatus_) Apply(status_);
    Refresh();
    RestartTimer(kRefreshMs);
}

void UltraDesktopBluetoothPanel::Unbuild() {
    if (timer_) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
        timer_ = 0;
        timerInterval_ = 0;
    }
    // Nobody is watching the search any more.
    if (status_.discovering) {
        work_.Run<bool>([]() { return UltraCanvasWireless::StopBluetoothDiscovery(); }, [](bool) {});
    }
    // A question still open has no one to answer it now.
    if (auto pending = pairing_->Take()) pending->set_value({});
    promptStep_ = WirelessPairingStep::Finished;
    power_.reset();
    state_.reset();
    list_.reset();
    message_.reset();
    discover_.reset();
    promptRow_.reset();
    promptText_.reset();
    promptCode_.reset();
    promptInput_.reset();
    promptYes_.reset();
    promptNo_.reset();
}

void UltraDesktopBluetoothPanel::RestartTimer(unsigned intervalMs) {
    if (timer_ && timerInterval_ == intervalMs) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    if (timer_) app->StopTimer(timer_);
    timerInterval_ = intervalMs;
    timer_ = app->StartTimer(intervalMs, true, [this](TimerId) {
        if (IsOpen() && !busy_) Refresh();
    });
}

void UltraDesktopBluetoothPanel::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
}

void UltraDesktopBluetoothPanel::SetMessage(const std::string& text, bool error) {
    if (!message_) return;
    SetPanelMessage(*message_, text, error);
    if (auto* window = Window()) window->InvalidateLayout();
}

void UltraDesktopBluetoothPanel::Refresh() {
    if (reading_) return;
    reading_ = true;
    work_.Run<WirelessBluetoothStatus>([]() { return UltraCanvasWireless::ReadBluetooth(); },
                                       [this](WirelessBluetoothStatus status) {
                                           reading_ = false;
                                           status_ = std::move(status);
                                           haveStatus_ = true;
                                           if (IsOpen()) Apply(status_);
                                       });
}

void UltraDesktopBluetoothPanel::Apply(const WirelessBluetoothStatus& status) {
    if (!state_ || !power_) return;
    loading_ = true;
    power_->SetChecked(status.powered);
    power_->SetDisabled(busy_ || !status.adapterPresent || !UltraCanvasWireless::CanSetBluetoothPower());
    loading_ = false;

    std::string state;
    if (!status.available || !status.adapterPresent) {
        // The reason can be long; the state line stays one line and the
        // message line, which wraps, says why.
        state = status.available ? Tr("No Bluetooth adapter.") : Tr("Bluetooth cannot be reached.");
        if (!busy_ && !status.error.empty()) SetMessage(status.error, !status.available);
    } else if (!status.powered) {
        state = Tr("Bluetooth is off.");
    } else if (status.discovering) {
        state = Tr("Looking for devices in pairing mode...");
    } else {
        int connected = 0;
        for (const WirelessBluetoothDevice& d : status.devices) connected += d.connected ? 1 : 0;
        state = connected == 0 ? Tr("On, nothing connected")
                               : TrN("On, {n} device connected", "On, {n} devices connected", connected);
    }
    if (!status.adapterName.empty() && status.adapterPresent) state += "  (" + status.adapterName + ")";
    state_->SetText(state);
    if (discover_) {
        discover_->SetText(status.discovering ? Tr("Stop search") : Tr("Add device"));
        discover_->SetDisabled(busy_ || !status.powered);
    }
    RestartTimer(status.discovering ? kDiscoveringRefreshMs : kRefreshMs);
    RebuildList();
}

void UltraDesktopBluetoothPanel::AddSectionLabel(const std::string& id, const std::string& text) {
    auto label = CreateLabel(id, 0, 0, kInnerWidth - 20, 18, text);
    label->SetTextColor(PanelColors().muted);
    label->SetFontSize(9.0f);
    label->SetFontWeight(FontWeight::Bold);
    label->layoutItem.SetFlexShrink(0.0f);
    list_->AddChild(label);
}

void UltraDesktopBluetoothPanel::AddDeviceRow(const WirelessBluetoothDevice& device, int index, bool signals) {
    const std::string id = "bt.dev" + std::to_string(index);
    const std::string acting = device.address == acting_ ? actingText_ : std::string();
    const PanelRow made = MakePanelRow(id, device.name, Detail(device, acting), device.connected);
    const auto& row = made.row;
    const auto& line = made.line;
    made.name->SetTooltip(device.address);
    // The device's first button, with its signal under it where the
    // backend reports one (BlueZ while it looks for devices). While any
    // row has the bar every row is as tall, so the list stays even.
    if (signals) MakeRoomForSignal(made);
    const auto addFirst = [&](const std::shared_ptr<UltraCanvasButton>& button) {
        if (device.rssiDbm) AddButtonOverSignal(made, id + ".signal", button, SignalPercent(*device.rssiDbm));
        else line->AddChild(button);
    };

    const std::string address = device.address;
    const std::string label = device.name;
    if (!device.paired) {
        auto pair = SmallButton(id + ".pair", Tr("Pair"), 56);
        pair->onClick = [this, address, label]() {
            Later([this, address, label]() {
                Act(TrF("Pairing with {0}... Keep the device in pairing mode.", label), [address]() {
                    std::string error;
                    UltraCanvasWireless::PairBluetoothDevice(address, &error);
                    return error;
                }, address, TrC("Bluetooth device", "pairing..."));
            });
        };
        pair->SetDisabled(busy_ || !status_.powered);
        addFirst(pair);
    } else {
        const bool connected = device.connected;
        auto toggle = SmallButton(id + ".link", connected ? Tr("Disconnect") : Tr("Connect"), connected ? 84 : 72);
        toggle->onClick = [this, address, label, connected]() {
            Later([this, address, label, connected]() {
                Act(connected ? TrF("Disconnecting {0}...", label) : TrF("Connecting {0}...", label), [address, connected]() {
                    std::string error;
                    if (connected) UltraCanvasWireless::DisconnectBluetoothDevice(address, &error);
                    else UltraCanvasWireless::ConnectBluetoothDevice(address, &error);
                    return error;
                }, address, connected ? TrC("Bluetooth device", "disconnecting...")
                                      : TrC("Bluetooth device", "connecting..."));
            });
        };
        toggle->SetDisabled(busy_ || !status_.powered);
        addFirst(toggle);
        auto remove = SmallButton(id + ".remove", Tr("Remove"), 64);
        remove->SetTooltip(Tr("Unpair: the device has to be paired again to be used"));
        remove->onClick = [this, address, label]() {
            Later([this, address, label]() {
                Act(TrF("Removing {0}...", label), [address]() {
                    std::string error;
                    UltraCanvasWireless::RemoveBluetoothDevice(address, &error);
                    return error;
                }, address, TrC("Bluetooth device", "removing..."));
            });
        };
        remove->SetDisabled(busy_);
        line->AddChild(remove);
    }
    list_->AddChild(row);
}

void UltraDesktopBluetoothPanel::RebuildList() {
    if (!list_) return;
    std::ostringstream signature;
    signature << busy_ << '|' << status_.powered << '|' << status_.discovering << '|' << acting_ << '|' << actingText_
              << '\n';
    bool signals = false;   // a device reports its signal's strength
    for (const WirelessBluetoothDevice& d : status_.devices) {
        signature << d.address << '|' << d.name << '|' << d.paired << '|' << d.connected << '|'
                  << d.batteryPercent.value_or(-1) << '|'
                  << (d.rssiDbm ? SignalSections(SignalPercent(*d.rssiDbm)) : -1) << '\n';
        signals = signals || d.rssiDbm.has_value();
    }
    if (signature.str() == listSignature_) return;
    listSignature_ = signature.str();

    list_->ClearChildren();
    int index = 0;
    bool anyPaired = false, anyFound = false;
    for (const WirelessBluetoothDevice& device : status_.devices) {
        if (!device.paired) continue;
        if (!anyPaired) AddSectionLabel("bt.paired", Tr("My devices"));
        anyPaired = true;
        AddDeviceRow(device, index++, signals);
    }
    for (const WirelessBluetoothDevice& device : status_.devices) {
        if (device.paired) continue;
        if (!anyFound) AddSectionLabel("bt.found", Tr("Found nearby - put a device in pairing mode, then Pair"));
        anyFound = true;
        AddDeviceRow(device, index++, signals);
    }
    if (!anyPaired && !anyFound && status_.adapterPresent) {
        auto none = CreateLabel("bt.none", 0, 0, kInnerWidth - 20, 40,
                                !status_.powered ? "" : Tr("No devices paired yet. Add device looks for new ones."));
        none->SetTextColor(PanelColors().muted);
        none->SetFontSize(9.5f);
        none->SetWrap(TextWrap::WrapWord);
        list_->AddChild(none);
    } else if (status_.discovering && !anyFound) {
        AddSectionLabel("bt.searching", Tr("Looking for devices in pairing mode..."));
    }
    list_->InvalidateLayout();
    list_->RequestRedraw();
}

void UltraDesktopBluetoothPanel::Act(const std::string& busyText, std::function<std::string()> action,
                                     const std::string& device, const std::string& deviceText) {
    if (busy_) return;
    busy_ = true;
    declined_ = false;
    acting_ = device;
    actingText_ = deviceText;
    SetMessage(busyText, false);
    Apply(status_);
    work_.Run<std::pair<std::string, WirelessBluetoothStatus>>(
        [action = std::move(action)]() {
            std::string error = action();
            return std::make_pair(error, UltraCanvasWireless::ReadBluetooth());
        },
        [this](std::pair<std::string, WirelessBluetoothStatus> result) {
            busy_ = false;
            acting_.clear();
            actingText_.clear();
            status_ = std::move(result.second);
            haveStatus_ = true;
            const std::string& error = result.first;
            if (!error.empty()) debugOutput << "UltraDesktop: Bluetooth: " << error << std::endl;
            if (IsOpen()) {
                SetMessage(error, !error.empty());
                listSignature_.clear();
                Apply(status_);
            }
            if (onChanged_) onChanged_();
            // What failed, in a warning dialog - also when the panel has
            // closed meanwhile, since pairing takes its time. Not a pairing
            // the person refused in the prompt: that one they ended themselves.
            const bool declined = declined_;
            declined_ = false;
            if (!error.empty() && !declined) Warn(error);
        });
}

} // namespace UltraDesktop

// Apps/UltraDesktop/ui/UltraDesktopWifiPanel.h
// The Wi-Fi panel: what a click on the info panel's Wi-Fi icon opens. The
// radio on a switch, the network joined, and the networks in reach - each
// with Connect, Disconnect and Forget, and under its name and buttons a line
// of its own for its signal, security and state ("connecting..." while it
// is being joined) - through UltraCanvasWireless
// (NetworkManager on Linux, the Native Wifi API on Windows, CoreWLAN on
// macOS). Connect on a network that needs a password and has none saved
// opens the password field in the list, directly under that network's name;
// the list stands still while it is open. A change that fails - a wrong
// password, a network out of reach, a switch that does not move - says why
// in a warning dialog over the panel (or over the desktop, when the panel
// has closed meanwhile), and a failed password is asked for again. Every
// call runs off the UI thread (UltraDesktopPanelWork); the list is read
// again every few seconds while the panel is open.
// Version: 0.3.0 - A network's signal and state on a line of its own, under its name and buttons; "connecting..." in the row
// Version: 0.2.0 - The password field under the network's name; a failure in a warning dialog
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPanelWork.h"
#include "UltraDesktopPopupPanel.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasWireless.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasSwitch;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

class UltraDesktopWifiPanel : public UltraDesktopPopupPanel {
public:
    // `onChanged` runs after the panel joined or left a network, so the bar
    // can refresh its icon; `openMonitor` opens the traffic monitor.
    UltraDesktopWifiPanel(std::function<void()> onChanged, std::function<void()> openMonitor);
    ~UltraDesktopWifiPanel() override;

protected:
    void Build(UltraCanvas::UltraCanvasWindow& window) override;
    void Unbuild() override;

private:
    // Read the state again; with `scan`, ask the adapter to scan first.
    void Refresh(bool scan);
    void Apply(const UltraCanvas::WirelessWifiStatus& status);
    void RebuildList();
    // A change: `busyText` while it runs, then a fresh read and, when it
    // failed, its error in a warning dialog. `passwordFor`: the network
    // whose typed password the change used - asked for again after a failure.
    void Act(const std::string& busyText, std::function<std::string()> action,
             const std::string& passwordFor = std::string());
    void Connect(const UltraCanvas::WirelessNetwork& network);
    // Open the password field under `ssid`'s row (nothing when the network
    // has left the list).
    void AskPassword(const std::string& ssid);
    void HidePassword();
    void SubmitPassword();
    // The password field with Join and Cancel, for `ssid`'s row `id`.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildPasswordEntry(const std::string& id,
                                                                          const std::string& ssid);
    // Bring the password field, the `index`th row's, into the list's view.
    void ShowPasswordRow(int index);
    // A warning dialog over the panel, which stays open under it.
    void Warn(const std::string& text);
    void SetMessage(const std::string& text, bool error);
    // After the click that asked for it has finished: a row's own button
    // must not be destroyed while its handler runs.
    void Later(std::function<void()> task);

    std::function<void()> onChanged_;
    std::function<void()> openMonitor_;
    UltraDesktopPanelWork work_;
    UltraCanvas::WirelessWifiStatus status_;
    bool haveStatus_ = false;
    bool busy_ = false;
    bool reading_ = false;
    bool loading_ = false;
    std::string passwordFor_;
    // The network being joined, while it is: its row says "connecting...".
    std::string joining_;
    std::string listSignature_;
    UltraCanvas::TimerId timer_ = 0;
    UltraCanvas::TimerId scrollTimer_ = 0;
    // False once the panel is gone: a dialog's answer can come after it.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> power_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> state_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> list_;
    // The password field: in the list, while a password is asked for.
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> password_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> message_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> scan_;
};

} // namespace UltraDesktop

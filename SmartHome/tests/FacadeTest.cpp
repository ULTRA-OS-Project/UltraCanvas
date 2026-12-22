// SmartHome/tests/FacadeTest.cpp
// Proves the public facade is sufficient on its own: an application that
// includes only UltraCanvasSmartHome.h can start the module, supply a protocol
// backend and enable it, without ever reaching into core/.
//
// That was impossible before: SmartHomeAPI had no way to register a backend,
// which is why the call is commented out in examples/DevicePairing.cpp with
// the note "In real code, this would be done through SmartHomeManager".
//
// Build (no protocol backends needed — the stub below stands in for one):
//   g++ -std=gnu++20 -I SmartHome/include -I SmartHome/core \
//       SmartHome/tests/FacadeTest.cpp SmartHome/core/*.cpp -lpthread
//
// Author: UltraCanvas Framework
#include "UltraCanvasSmartHome.h"
#include "ISmartHomeProtocol.h"
#include "SmartHomeProtocolBase.h"

#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace UltraCanvas::SmartHome;

// A stand-in backend: no hardware, just enough to be registered and enabled.
class FakeProtocol : public SmartHomeProtocolBase {
public:
    FakeProtocol() : SmartHomeProtocolBase(SmartHomeProtocolType::Zigbee, "Fake") {}
    bool Initialize() override { SetState(ProtocolState::Ready); return true; }
    void Shutdown() override {}
    std::vector<SmartHomeDeviceCategory> GetSupportedDeviceCategories() const override {
        return {SmartHomeDeviceCategory::Light};
    }
    bool IsHardwareAvailable() const override { return true; }
    std::string GetHardwareInfo() const override { return "fake"; }
    std::vector<std::string> GetAvailableAdapters() const override { return {"fake0"}; }
    bool SelectAdapter(const std::string&) override { return true; }
    bool FormNetwork(const std::string&) override { return true; }
    bool JoinNetwork(const std::string&) override { return true; }
    bool LeaveNetwork() override { return true; }
    NetworkTopology GetTopology() const override { return {}; }
    bool StartDiscovery(int) override { return true; }
    void StopDiscovery() override {}
    bool StartPairing(int) override { return true; }
    void StopPairing() override {}
    std::vector<std::shared_ptr<ISmartHomeDevice>> GetDevices() const override { return {}; }
    std::shared_ptr<ISmartHomeDevice> GetDevice(const std::string&) const override { return nullptr; }
    bool RemoveDevice(const std::string&) override { return true; }
    bool InterviewDevice(const std::string&) override { return true; }
    std::vector<SmartHomeDeviceInfo> GetPairedDevices() override { return {}; }
    bool PairDevice(const std::string&, const std::map<std::string,std::string>&) override { return true; }
    bool UnpairDevice(const std::string&) override { return true; }
    bool GetDeviceState(const std::string&, std::map<std::string,std::string>&) override { return true; }
    bool SendCommand(const std::string&, const std::string&,
                     const std::map<std::string,std::string>&) override { return true; }
    bool LoadConfig(const std::string&) override { return true; }
    bool SaveConfig(const std::string&) override { return true; }
    SmartHomeSecurityLevel GetSecurityLevel() const override {
        return SmartHomeSecurityLevel::Encrypted;
    }

    // A question while a device is added (a Z-Wave PIN): Ask puts one, and
    // the answer the module passes back is kept.
    void SetOnPairingInput(OnProtocolPairingInput callback) override { onInput = std::move(callback); }
    bool ProvidePairingInput(const std::string& value) override {
        if (!waiting) return false;
        waiting = false;
        answered = true;
        answer = value;
        return true;
    }
    void Ask() {
        waiting = true;
        answered = false;
        answer = "unset";
        SmartHomePairingInput request;
        request.Kind = "zwave-s2-pin";
        request.DeviceId = "fake-1";
        request.Detail = "12345-67890";
        if (onInput) onInput(request);
    }
    // Bindings and a device's other apps: what reached the backend.
    bool BindDevices(const std::string& source, const std::string& target) override {
        bound[source].push_back(target);
        return true;
    }
    bool UnbindDevices(const std::string& source, const std::string& target) override {
        auto& list = bound[source];
        const auto it = std::find(list.begin(), list.end(), target);
        if (it == list.end()) return false;
        list.erase(it);
        return true;
    }
    std::vector<std::string> GetBindings(const std::string& deviceId) const override {
        auto it = bound.find(deviceId);
        return it == bound.end() ? std::vector<std::string>{} : it->second;
    }
    std::vector<SmartHomeDeviceController> GetDeviceControllers(const std::string&) override {
        SmartHomeDeviceController mine, other;
        mine.Index = 1;
        mine.IsThisApp = true;
        other.Index = 2;
        other.Name = "Other hub";
        return {mine, other};
    }
    bool RemoveDeviceController(const std::string&, int index) override { removedController = index; return index == 2; }
    std::vector<SmartHomeDeviceParameter> GetDeviceParameters(const std::string& deviceId) const override {
        if (deviceId != "fake-light") return {};
        SmartHomeDeviceParameter p;
        p.Number = 3;
        p.Name = "LED brightness";
        p.HasValue = true;
        p.Value = parameterValue;
        return {p};
    }
    bool RefreshDeviceParameters(const std::string&, int number) override { refreshedParameter = number; return true; }
    bool SetDeviceParameter(const std::string&, int number, int64_t value) override {
        if (number != 3) return false;
        parameterValue = value;
        return true;
    }
    bool IsReadingDeviceParameters(const std::string&) const override { return refreshedParameter == 0; }
    bool IsDeviceFailed(const std::string& deviceId) const override { return deviceId == "fake-switch"; }
    bool ReplaceFailedDevice(const std::string& deviceId) override { replaced = deviceId; return IsDeviceFailed(deviceId); }
    int64_t parameterValue = 50;
    int refreshedParameter = -1;
    std::string replaced;
    void Announce(const std::string& id) {
        SmartHomeDeviceInfo info;
        info.DeviceId = id;
        info.Name = id;
        info.Protocol = SmartHomeProtocolType::Zigbee;
        info.Category = SmartHomeDeviceCategory::Light;
        AddPairedDevice(info);
    }
    std::map<std::string, std::vector<std::string>> bound;
    int removedController = 0;

    OnProtocolPairingInput onInput;
    bool waiting = false;
    bool answered = false;
    std::string answer;
};

int main() {
    // 1. Start the module through the facade only.
    if (!SMARTHOME_API.Initialize()) { std::puts("FAIL: Initialize"); return 1; }
    std::puts("ok  Initialize()");

    // 2. No backend compiled in, so Zigbee starts unbacked.
    if (SMARTHOME_API.HasProtocolBackend(SmartHomeProtocolType::Zigbee)) {
        std::puts("FAIL: expected no Zigbee backend"); return 1;
    }
    std::puts("ok  HasProtocolBackend(Zigbee) == false");

    // 3. Enabling an unbacked protocol must fail rather than pretend.
    if (SMARTHOME_API.EnableProtocol(SmartHomeProtocolType::Zigbee)) {
        std::puts("FAIL: enabled a protocol with no backend"); return 1;
    }
    std::puts("ok  EnableProtocol without a backend fails");

    // 4. Supply our own backend through the public API. This is the call that
    //    was impossible before, and commented out in DevicePairing.cpp.
    auto fake = std::make_shared<FakeProtocol>();
    if (!SMARTHOME_API.RegisterProtocol(SmartHomeProtocolType::Zigbee, fake)) {
        std::puts("FAIL: RegisterProtocol"); return 1;
    }
    std::puts("ok  RegisterProtocol()");

    if (!SMARTHOME_API.HasProtocolBackend(SmartHomeProtocolType::Zigbee)) {
        std::puts("FAIL: backend not visible"); return 1;
    }
    std::puts("ok  HasProtocolBackend(Zigbee) == true");

    // 5. And now it enables.
    if (!SMARTHOME_API.EnableProtocol(SmartHomeProtocolType::Zigbee)) {
        std::puts("FAIL: EnableProtocol"); return 1;
    }
    std::puts("ok  EnableProtocol()");

    // 5a. A backend's question while it adds a device. With nobody listening
    //     for one it is answered no at once, not left to wait.
    fake->Ask();
    if (!fake->answered || !fake->answer.empty()) {
        std::puts("FAIL: a question nobody listens for was not refused at once"); return 1;
    }
    std::puts("ok  PairingInput with no listener is refused at once");

    //     With a listener, the question reaches it (marked with its radio),
    //     and ProvidePairingInput carries the answer back - once.
    SmartHomePairingInput seen;
    SmartHomeListener listener;
    listener.PairingInput = [&seen](const SmartHomePairingInput& request) { seen = request; };
    const SmartHomeListenerId listenerId = SMARTHOME_API.AddListener(listener);
    fake->Ask();
    if (fake->answered || seen.Kind != "zwave-s2-pin" || seen.Detail != "12345-67890" ||
        seen.Protocol != SmartHomeProtocolType::Zigbee) {
        std::puts("FAIL: the question did not reach the listener"); return 1;
    }
    if (!SMARTHOME_API.ProvidePairingInput("54321") || !fake->answered || fake->answer != "54321") {
        std::puts("FAIL: the answer did not reach the backend"); return 1;
    }
    if (SMARTHOME_API.ProvidePairingInput("11111")) {
        std::puts("FAIL: a second answer was taken"); return 1;
    }
    SMARTHOME_API.RemoveListener(listenerId);
    std::puts("ok  PairingInput reaches a listener and its answer the backend");

    // 5b. Bindings and a device's other apps go to the device's backend.
    fake->Announce("fake-switch");
    fake->Announce("fake-light");
    if (!SMARTHOME_API.BindDevices("fake-switch", "fake-light") ||
        SMARTHOME_API.GetBindings("fake-switch") != std::vector<std::string>{"fake-light"}) {
        std::puts("FAIL: BindDevices / GetBindings did not reach the backend"); return 1;
    }
    if (SMARTHOME_API.BindDevices("fake-switch", "no-such-device") || SMARTHOME_API.BindDevices("nope", "fake-light")) {
        std::puts("FAIL: a binding to a device the home does not have was accepted"); return 1;
    }
    if (!SMARTHOME_API.UnbindDevices("fake-switch", "fake-light") || !SMARTHOME_API.GetBindings("fake-switch").empty()) {
        std::puts("FAIL: UnbindDevices"); return 1;
    }
    const auto controllers = SMARTHOME_API.GetDeviceControllers("fake-light");
    if (controllers.size() != 2 || !controllers[0].IsThisApp || controllers[1].Name != "Other hub" ||
        !SMARTHOME_API.RemoveDeviceController("fake-light", 2) || fake->removedController != 2 ||
        !SMARTHOME_API.GetDeviceControllers("no-such-device").empty()) {
        std::puts("FAIL: GetDeviceControllers / RemoveDeviceController"); return 1;
    }
    std::puts("ok  bindings and a device's other apps reach its backend");

    // Device settings and a failed device, likewise.
    {
        auto params = SMARTHOME_API.GetDeviceParameters("fake-light");
        const bool listed = params.size() == 1 && params[0].Number == 3 && params[0].Value == 50;
        const bool set = SMARTHOME_API.SetDeviceParameter("fake-light", 3, 20) &&
                         SMARTHOME_API.GetDeviceParameters("fake-light")[0].Value == 20;
        const bool refused = !SMARTHOME_API.SetDeviceParameter("fake-light", 0, 1) &&
                             !SMARTHOME_API.SetDeviceParameter("no-such-device", 3, 1) &&
                             !SMARTHOME_API.RefreshDeviceParameters("fake-light", -1);
        const bool refreshed = SMARTHOME_API.RefreshDeviceParameters("fake-light") && fake->refreshedParameter == 0 &&
                               SMARTHOME_API.IsReadingDeviceParameters("fake-light") &&
                               SMARTHOME_API.RefreshDeviceParameters("fake-light", 7) && fake->refreshedParameter == 7 &&
                               !SMARTHOME_API.IsReadingDeviceParameters("fake-light");
        const bool failed = SMARTHOME_API.IsDeviceFailed("fake-switch") && !SMARTHOME_API.IsDeviceFailed("fake-light") &&
                            !SMARTHOME_API.IsDeviceFailed("no-such-device");
        const bool replaced = !SMARTHOME_API.ReplaceFailedDevice("fake-light") &&
                              SMARTHOME_API.ReplaceFailedDevice("fake-switch") && fake->replaced == "fake-switch" &&
                              !SMARTHOME_API.ReplaceFailedDevice("no-such-device");
        if (!listed || !set || !refused || !refreshed || !failed || !replaced) {
            std::printf("FAIL: device settings / failed devices (listed %d set %d refused %d refreshed %d failed %d replaced %d)\n",
                        listed, set, refused, refreshed, failed, replaced);
            return 1;
        }
    }
    std::puts("ok  device settings and failed devices reach their backend");

    // 6. The factory path: enable a type with no backend, via a factory.
    RegisterProtocolFactory(SmartHomeProtocolType::Thread,
                            []{ return std::make_shared<FakeProtocol>(); });
    if (!SMARTHOME_API.EnableProtocol(SmartHomeProtocolType::Thread)) {
        std::puts("FAIL: factory path"); return 1;
    }
    std::puts("ok  EnableProtocol() built a backend from its factory");

    SMARTHOME_API.Shutdown();
    std::puts("ok  Shutdown()");
    std::puts("\nPASS - the facade is sufficient on its own");
    return 0;
}

// OS/Linux/UltraCanvasLinuxWireless.cpp
// The Linux backend of UltraCanvasWireless: NetworkManager for Wi-Fi and
// BlueZ for Bluetooth, both on the system bus through GDBus - the services
// every desktop's own network and Bluetooth menus talk to. polkit decides
// what this user may change; on a desktop seat an active local session may
// do everything here without a password.
//
//   - Wi-Fi: the first device of type Wi-Fi (DeviceType 2). Its access
//     points give the networks, the saved connections (Settings) which of
//     them are known. Joining a known network activates its connection;
//     joining a new one is AddAndActivateConnection with the passphrase,
//     and a connection that then fails to activate is deleted again, so a
//     mistyped passphrase is not saved.
//   - Bluetooth: the first adapter of BlueZ's object tree and the devices
//     under it. Discovery belongs to the D-Bus connection that started it,
//     so the shared system-bus connection is held for the life of the
//     process; a discovery stops by itself after a minute.
//
// Pairing codes: as soon as a pairing handler is set (SetPairingHandler), an
// org.bluez.Agent1 ("KeyboardDisplay") is registered - as BlueZ's default
// agent, so pairings a device starts come here as well, and again whenever
// BlueZ reappears on the bus - on a GLib loop of its own, and BlueZ's requests - show a code, confirm one, type one, let
// an untrusted device connect - go to the handler. Without a handler no agent is
// registered and a device that needs a code does not pair; the error says
// so.
// Version: 1.4.0 - the reasons a call fails with and a device's kind are
//   translated (Tr); what NetworkManager or BlueZ said stays as they said it
// Version: 1.3.0 - the agent is registered again whenever BlueZ appears on
//                  the bus (bluetoothd restarted or started late)
// Version: 1.2.0 - the default agent: registered when the handler is set,
//                  retried while BlueZ is away; AuthorizeService asks for
//                  untrusted devices
// Version: 1.1.0 - the pairing agent
// Version: 1.0.0
// Last Modified: 2026-10-31
// Author: UltraCanvas Framework

#include "UltraCanvasWirelessBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#if defined(__linux__) && !defined(__ANDROID__)

#include "UltraCanvasLinuxSystemBus.h"

#include <gio/gio.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
namespace WirelessBackend {

namespace {

    using namespace LinuxSystemBus;

    constexpr int kPairTimeoutMs = 60000;
    constexpr int kConnectTimeoutMs = 30000;
    constexpr auto kJoinDeadline = std::chrono::seconds(30);
    constexpr auto kDiscoveryLength = std::chrono::seconds(60);

    const char* kNM = "org.freedesktop.NetworkManager";
    const char* kNMPath = "/org/freedesktop/NetworkManager";
    const char* kNMSettingsPath = "/org/freedesktop/NetworkManager/Settings";
    const char* kNMDevice = "org.freedesktop.NetworkManager.Device";
    const char* kNMWireless = "org.freedesktop.NetworkManager.Device.Wireless";
    const char* kNMAccessPoint = "org.freedesktop.NetworkManager.AccessPoint";
    const char* kNMSettings = "org.freedesktop.NetworkManager.Settings";
    const char* kNMConnection = "org.freedesktop.NetworkManager.Settings.Connection";
    const char* kNMActive = "org.freedesktop.NetworkManager.Connection.Active";

    const char* kBlueZ = "org.bluez";
    const char* kAdapter = "org.bluez.Adapter1";
    const char* kDevice = "org.bluez.Device1";
    const char* kBattery = "org.bluez.Battery1";

    constexpr uint32_t kDeviceTypeWifi = 2;
    constexpr uint32_t kDeviceStateActivated = 100;
    constexpr uint32_t kActiveActivated = 2;
    constexpr uint32_t kActiveDeactivated = 4;

    // NM_802_11_AP_FLAGS_PRIVACY and the NM_802_11_AP_SEC_KEY_MGMT_* bits.
    constexpr uint32_t kApPrivacy = 0x1;
    constexpr uint32_t kKeyMgmtPsk = 0x100;
    constexpr uint32_t kKeyMgmt8021x = 0x200;
    constexpr uint32_t kKeyMgmtSae = 0x400;
    constexpr uint32_t kKeyMgmtOwe = 0x800;

    // The bus helpers (SystemBus, Call, GetProperty, ...) are in
    // UltraCanvasLinuxSystemBus.h, shared with the removable drives.

    // ===== NETWORKMANAGER =====

    struct WifiDevice {
        std::string path;
        std::string name;
    };

    // `noAdapter`: set when NetworkManager answered and has no Wi-Fi
    // device - an answer, where a NetworkManager that is silent is none.
    bool FindWifiDevice(WifiDevice& device, std::string& error, bool* noAdapter = nullptr) {
        if (noAdapter) *noAdapter = false;
        GVariant* reply = Call(kNM, kNMPath, kNM, "GetDevices", nullptr, G_VARIANT_TYPE("(ao)"), error);
        if (!reply) {
            error = TrF("NetworkManager does not answer ({0}).", error);
            return false;
        }
        for (const std::string& path : PathList(reply)) {
            if (GetUint(kNM, path, kNMDevice, "DeviceType") != kDeviceTypeWifi) continue;
            device.path = path;
            device.name = GetString(kNM, path, kNMDevice, "Interface");
            return true;
        }
        error = Tr("There is no Wi-Fi adapter.");
        if (noAdapter) *noAdapter = true;
        return false;
    }

    struct AccessPoint {
        std::string path;
        std::string ssid;
        int strength = 0;
        uint32_t flags = 0, wpaFlags = 0, rsnFlags = 0;
    };

    AccessPoint ReadAccessPoint(const std::string& path) {
        AccessPoint ap;
        ap.path = path;
        std::string ignored;
        GVariant* reply = Call(kNM, path, kProperties, "GetAll", g_variant_new("(s)", kNMAccessPoint),
                               G_VARIANT_TYPE("(a{sv})"), ignored);
        if (!reply) return ap;
        GVariant* dict = g_variant_get_child_value(reply, 0);
        GVariant* value = nullptr;
        if ((value = g_variant_lookup_value(dict, "Ssid", G_VARIANT_TYPE_BYTESTRING))) {
            ap.ssid = BytesToString(value);
            g_variant_unref(value);
        }
        if ((value = g_variant_lookup_value(dict, "Strength", G_VARIANT_TYPE_BYTE))) {
            ap.strength = g_variant_get_byte(value);
            g_variant_unref(value);
        }
        if ((value = g_variant_lookup_value(dict, "Flags", G_VARIANT_TYPE_UINT32))) {
            ap.flags = g_variant_get_uint32(value);
            g_variant_unref(value);
        }
        if ((value = g_variant_lookup_value(dict, "WpaFlags", G_VARIANT_TYPE_UINT32))) {
            ap.wpaFlags = g_variant_get_uint32(value);
            g_variant_unref(value);
        }
        if ((value = g_variant_lookup_value(dict, "RsnFlags", G_VARIANT_TYPE_UINT32))) {
            ap.rsnFlags = g_variant_get_uint32(value);
            g_variant_unref(value);
        }
        g_variant_unref(dict);
        g_variant_unref(reply);
        return ap;
    }

    std::string SecurityOf(const AccessPoint& ap) {
        const uint32_t all = ap.wpaFlags | ap.rsnFlags;
        if (all & kKeyMgmt8021x) return "Enterprise";
        if (ap.rsnFlags & kKeyMgmtSae) return "WPA3";
        if (ap.rsnFlags & kKeyMgmtPsk) return "WPA2";
        if (ap.wpaFlags & kKeyMgmtPsk) return "WPA";
        if (all & kKeyMgmtOwe) return "Open";      // Enhanced Open: encrypted, no password
        if (ap.flags & kApPrivacy) return "WEP";
        return "Open";
    }

    std::vector<AccessPoint> ReadAccessPoints(const WifiDevice& device) {
        std::vector<AccessPoint> points;
        std::string ignored;
        GVariant* reply = Call(kNM, device.path, kNMWireless, "GetAllAccessPoints", nullptr,
                               G_VARIANT_TYPE("(ao)"), ignored);
        for (const std::string& path : PathList(reply)) points.push_back(ReadAccessPoint(path));
        return points;
    }

    // The saved Wi-Fi connections: path -> SSID.
    std::map<std::string, std::string> ReadSavedWifi() {
        std::map<std::string, std::string> saved;
        std::string ignored;
        GVariant* reply = Call(kNM, kNMSettingsPath, kNMSettings, "ListConnections", nullptr,
                               G_VARIANT_TYPE("(ao)"), ignored);
        for (const std::string& path : PathList(reply)) {
            GVariant* settings = Call(kNM, path, kNMConnection, "GetSettings", nullptr,
                                      G_VARIANT_TYPE("(a{sa{sv}})"), ignored);
            if (!settings) continue;
            GVariant* dict = g_variant_get_child_value(settings, 0);
            GVariant* wireless = g_variant_lookup_value(dict, "802-11-wireless", G_VARIANT_TYPE("a{sv}"));
            if (wireless) {
                GVariant* ssid = g_variant_lookup_value(wireless, "ssid", G_VARIANT_TYPE_BYTESTRING);
                if (ssid) {
                    saved[path] = BytesToString(ssid);
                    g_variant_unref(ssid);
                }
                g_variant_unref(wireless);
            }
            g_variant_unref(dict);
            g_variant_unref(settings);
        }
        return saved;
    }

    std::string ConnectedSsid(const WifiDevice& device) {
        if (GetUint(kNM, device.path, kNMDevice, "State") != kDeviceStateActivated) return "";
        const std::string ap = GetString(kNM, device.path, kNMWireless, "ActiveAccessPoint");
        if (ap.empty() || ap == "/") return "";
        return ReadAccessPoint(ap).ssid;
    }

    // Wait for an active connection to come up; false when it went down
    // instead or the deadline passed.
    bool WaitForActivation(const std::string& active) {
        const auto deadline = std::chrono::steady_clock::now() + kJoinDeadline;
        while (std::chrono::steady_clock::now() < deadline) {
            GVariant* value = GetProperty(kNM, active, kNMActive, "State");
            if (!value) return false;                       // the object is gone: it failed
            const uint32_t state = g_variant_get_uint32(value);
            g_variant_unref(value);
            if (state == kActiveActivated) return true;
            if (state == kActiveDeactivated) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        return false;
    }

    // ===== BLUEZ =====

    struct BlueZTree {
        std::string adapterPath;
        std::map<std::string, std::string> adapterStrings;
        bool powered = false;
        bool discovering = false;
        std::vector<WirelessBluetoothDevice> devices;
        std::map<std::string, std::string> devicePaths;   // address -> object path
    };

    // What a device is, in the person's language, from the icon name BlueZ
    // gives it; "" for one it has no name for.
    std::string KindOfIcon(const std::string& icon) {
        if (icon == "audio-headphones") return TrC("device kind", "Headphones");
        if (icon == "audio-headset") return TrC("device kind", "Headset");
        if (icon == "audio-card" || icon == "audio-speakers") return TrC("device kind", "Speaker");
        if (icon == "input-keyboard") return TrC("device kind", "Keyboard");
        if (icon == "input-mouse") return TrC("device kind", "Mouse");
        if (icon == "input-tablet") return TrC("device kind", "Tablet");
        if (icon == "input-gaming") return TrC("device kind", "Game controller");
        if (icon == "phone") return TrC("device kind", "Phone");
        if (icon == "computer") return TrC("device kind", "Computer");
        if (icon == "camera-video" || icon == "camera-photo") return TrC("device kind", "Camera");
        if (icon == "printer") return TrC("device kind", "Printer");
        if (icon == "multimedia-player") return TrC("device kind", "Media player");
        if (icon == "network-wireless") return TrC("device kind", "Network");
        if (icon == "scanner") return TrC("device kind", "Scanner");
        return "";
    }

    // `noAdapter`: as FindWifiDevice's.
    bool ReadTree(BlueZTree& tree, std::string& error, bool* noAdapter = nullptr) {
        if (noAdapter) *noAdapter = false;
        GVariant* reply = Call(kBlueZ, "/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", nullptr,
                               G_VARIANT_TYPE("(a{oa{sa{sv}}})"), error);
        if (!reply) {
            error = TrF("BlueZ does not answer ({0}).", error);
            return false;
        }
        GVariant* objects = g_variant_get_child_value(reply, 0);
        GVariantIter iter;
        g_variant_iter_init(&iter, objects);
        const gchar* path = nullptr;
        GVariant* interfaces = nullptr;
        struct Found {
            std::string path;
            std::string adapter;
            WirelessBluetoothDevice device;
        };
        std::vector<Found> found;
        std::vector<std::string> adapters;
        while (g_variant_iter_loop(&iter, "{&o@a{sa{sv}}}", &path, &interfaces)) {
            GVariant* adapter = g_variant_lookup_value(interfaces, kAdapter, G_VARIANT_TYPE("a{sv}"));
            if (adapter) {
                adapters.emplace_back(path);
                if (tree.adapterPath.empty() || std::string(path) < tree.adapterPath) {
                    tree.adapterPath = path;
                    gboolean flag = FALSE;
                    tree.powered = g_variant_lookup(adapter, "Powered", "b", &flag) && flag;
                    flag = FALSE;
                    tree.discovering = g_variant_lookup(adapter, "Discovering", "b", &flag) && flag;
                    const gchar* text = nullptr;
                    tree.adapterStrings.clear();
                    if (g_variant_lookup(adapter, "Alias", "&s", &text)) tree.adapterStrings["Alias"] = text;
                    if (g_variant_lookup(adapter, "Name", "&s", &text)) tree.adapterStrings["Name"] = text;
                }
                g_variant_unref(adapter);
            }
            GVariant* device = g_variant_lookup_value(interfaces, kDevice, G_VARIANT_TYPE("a{sv}"));
            if (device) {
                Found entry;
                entry.path = path;
                const gchar* text = nullptr;
                if (g_variant_lookup(device, "Address", "&s", &text)) entry.device.address = text;
                if (g_variant_lookup(device, "Alias", "&s", &text)) entry.device.name = text;
                else if (g_variant_lookup(device, "Name", "&s", &text)) entry.device.name = text;
                if (g_variant_lookup(device, "Icon", "&s", &text)) entry.device.kind = KindOfIcon(text);
                if (g_variant_lookup(device, "Adapter", "&o", &text)) entry.adapter = text;
                gboolean flag = FALSE;
                entry.device.paired = g_variant_lookup(device, "Paired", "b", &flag) && flag;
                flag = FALSE;
                entry.device.connected = g_variant_lookup(device, "Connected", "b", &flag) && flag;
                flag = FALSE;
                entry.device.trusted = g_variant_lookup(device, "Trusted", "b", &flag) && flag;
                gint16 rssi = 0;
                if (g_variant_lookup(device, "RSSI", "n", &rssi)) entry.device.rssiDbm = rssi;
                g_variant_unref(device);
                GVariant* battery = g_variant_lookup_value(interfaces, kBattery, G_VARIANT_TYPE("a{sv}"));
                if (battery) {
                    guchar percent = 0;
                    if (g_variant_lookup(battery, "Percentage", "y", &percent)) entry.device.batteryPercent = percent;
                    g_variant_unref(battery);
                }
                found.push_back(std::move(entry));
            }
        }
        g_variant_unref(objects);
        g_variant_unref(reply);
        for (Found& entry : found) {
            if (!entry.adapter.empty() && entry.adapter != tree.adapterPath) continue;
            tree.devicePaths[entry.device.address] = entry.path;
            tree.devices.push_back(std::move(entry.device));
        }
        if (tree.adapterPath.empty()) {
            error = Tr("There is no Bluetooth adapter.");
            if (noAdapter) *noAdapter = true;
            return false;
        }
        return true;
    }

    // The device's object path, by address; "" with `error` set.
    std::string DevicePath(const std::string& address, BlueZTree& tree, std::string& error) {
        if (!ReadTree(tree, error)) return "";
        for (const auto& [known, path] : tree.devicePaths) {
            if (g_ascii_strcasecmp(known.c_str(), address.c_str()) == 0) return path;
        }
        error = TrF("The device {0} is not known to Bluetooth; look for devices first.", address);
        return "";
    }

    std::atomic<int> discoveryGeneration{0};

    // ===== THE PAIRING AGENT =====
    // BlueZ asks the agent registered by the connection that called Pair for
    // the codes. The agent is an org.bluez.Agent1 object on the shared
    // system-bus connection, whose calls GDBus delivers to the main context
    // that was the thread default when it was registered - a thread of its
    // own here, as the desktop's UI loop is not a GLib loop. A request that
    // waits for the person is answered from a further thread, so that the
    // agent's loop stays free for BlueZ's Cancel.

    const char* kAgentPath = "/org/ultracanvas/BluetoothAgent";
    const char* kAgentXml =
        "<node><interface name='org.bluez.Agent1'>"
        "<method name='Release'/>"
        "<method name='RequestPinCode'><arg type='o' direction='in'/><arg type='s' direction='out'/></method>"
        "<method name='DisplayPinCode'><arg type='o' direction='in'/><arg type='s' direction='in'/></method>"
        "<method name='RequestPasskey'><arg type='o' direction='in'/><arg type='u' direction='out'/></method>"
        "<method name='DisplayPasskey'><arg type='o' direction='in'/><arg type='u' direction='in'/>"
        "<arg type='q' direction='in'/></method>"
        "<method name='RequestConfirmation'><arg type='o' direction='in'/><arg type='u' direction='in'/></method>"
        "<method name='RequestAuthorization'><arg type='o' direction='in'/></method>"
        "<method name='AuthorizeService'><arg type='o' direction='in'/><arg type='s' direction='in'/></method>"
        "<method name='Cancel'/>"
        "</interface></node>";

    std::string SixDigits(uint32_t passkey) {
        char text[8];
        std::snprintf(text, sizeof(text), "%06u", static_cast<unsigned>(passkey % 1000000U));
        return text;
    }

    WirelessPairingRequest RequestFor(WirelessPairingStep step, const std::string& devicePath,
                                      const std::string& code = "") {
        WirelessPairingRequest request;
        request.step = step;
        request.code = code;
        if (!devicePath.empty()) {
            request.address = GetString(kBlueZ, devicePath, kDevice, "Address");
            request.name = GetString(kBlueZ, devicePath, kDevice, "Alias");
        }
        if (!devicePath.empty() && (request.name.empty() || request.address.empty())) {
            // From the object tree, where a property read is refused.
            BlueZTree tree;
            std::string ignored;
            ReadTree(tree, ignored);
            for (const WirelessBluetoothDevice& device : tree.devices) {
                auto found = tree.devicePaths.find(device.address);
                if (found == tree.devicePaths.end() || found->second != devicePath) continue;
                if (request.address.empty()) request.address = device.address;
                if (request.name.empty()) request.name = device.name;
            }
        }
        return request;
    }

    void Reject(GDBusMethodInvocation* invocation) {
        g_dbus_method_invocation_return_dbus_error(invocation, "org.bluez.Error.Rejected", "Rejected");
    }

    // The device PairBluetoothDevice is pairing now ("" when none): its
    // service requests are the person's own doing and need no question.
    std::mutex pairingPathMutex;
    std::string pairingPath;

    void SetPairingPath(const std::string& path) {
        std::lock_guard<std::mutex> lock(pairingPathMutex);
        pairingPath = path;
    }

    bool IsPairingPath(const std::string& path) {
        std::lock_guard<std::mutex> lock(pairingPathMutex);
        return !path.empty() && path == pairingPath;
    }

    void AgentMethod(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* methodName,
                     GVariant* parameters, GDBusMethodInvocation* invocation, gpointer) {
        const std::string method = methodName;
        if (method == "Release") {
            // BlueZ is done with the agent.
            g_dbus_method_invocation_return_value(invocation, nullptr);
            return;
        }
        if (method == "AuthorizeService") {
            // A service of a device being paired here, or of a trusted one:
            // yes. Anything else is a device nobody here vouched for, and the
            // person is asked (below).
            const gchar* device = nullptr;
            const gchar* uuid = nullptr;
            g_variant_get(parameters, "(&o&s)", &device, &uuid);
            const std::string devicePath = device ? device : "";
            if (IsPairingPath(devicePath) || GetBool(kBlueZ, devicePath, kDevice, "Trusted")) {
                g_dbus_method_invocation_return_value(invocation, nullptr);
                return;
            }
        }
        if (method == "Cancel") {
            AskPairing(RequestFor(WirelessPairingStep::Finished, ""));
            g_dbus_method_invocation_return_value(invocation, nullptr);
            return;
        }
        if (method == "DisplayPinCode") {
            const gchar* device = nullptr;
            const gchar* pin = nullptr;
            g_variant_get(parameters, "(&o&s)", &device, &pin);
            AskPairing(RequestFor(WirelessPairingStep::ShowCode, device, pin ? pin : ""));
            g_dbus_method_invocation_return_value(invocation, nullptr);
            return;
        }
        if (method == "DisplayPasskey") {
            const gchar* device = nullptr;
            guint32 passkey = 0;
            guint16 entered = 0;
            g_variant_get(parameters, "(&ouq)", &device, &passkey, &entered);
            // Called again for every key typed on the device; the first
            // call is the one that shows the code.
            if (entered == 0) AskPairing(RequestFor(WirelessPairingStep::ShowCode, device, SixDigits(passkey)));
            g_dbus_method_invocation_return_value(invocation, nullptr);
            return;
        }

        // The rest wait for the person.
        const gchar* device = nullptr;
        guint32 passkey = 0;
        if (method == "RequestConfirmation") g_variant_get(parameters, "(&ou)", &device, &passkey);
        else if (method == "AuthorizeService") g_variant_get(parameters, "(&o&s)", &device, nullptr);
        else g_variant_get(parameters, "(&o)", &device);
        const std::string devicePath = device ? device : "";
        std::thread([method, devicePath, passkey, invocation]() {
            if (method == "RequestConfirmation") {
                const WirelessPairingAnswer answer =
                    AskPairing(RequestFor(WirelessPairingStep::ConfirmCode, devicePath, SixDigits(passkey)));
                if (answer.accept) g_dbus_method_invocation_return_value(invocation, nullptr);
                else Reject(invocation);
            } else if (method == "AuthorizeService") {
                const WirelessPairingAnswer answer =
                    AskPairing(RequestFor(WirelessPairingStep::AllowConnection, devicePath));
                if (answer.accept) g_dbus_method_invocation_return_value(invocation, nullptr);
                else Reject(invocation);
            } else if (method == "RequestAuthorization") {
                const WirelessPairingAnswer answer = AskPairing(RequestFor(WirelessPairingStep::Authorize, devicePath));
                if (answer.accept) g_dbus_method_invocation_return_value(invocation, nullptr);
                else Reject(invocation);
            } else if (method == "RequestPinCode") {
                const WirelessPairingAnswer answer = AskPairing(RequestFor(WirelessPairingStep::EnterPin, devicePath));
                if (answer.accept && !answer.code.empty() && answer.code.size() <= 16) {
                    g_dbus_method_invocation_return_value(invocation, g_variant_new("(s)", answer.code.c_str()));
                } else {
                    Reject(invocation);
                }
            } else if (method == "RequestPasskey") {
                const WirelessPairingAnswer answer = AskPairing(RequestFor(WirelessPairingStep::EnterCode, devicePath));
                char* end = nullptr;
                const unsigned long value = std::strtoul(answer.code.c_str(), &end, 10);
                if (answer.accept && !answer.code.empty() && end && *end == '\0' && value <= 999999UL) {
                    g_dbus_method_invocation_return_value(invocation,
                                                          g_variant_new("(u)", static_cast<guint32>(value)));
                } else {
                    Reject(invocation);
                }
            } else {
                g_dbus_method_invocation_return_dbus_error(invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                                                           "Unknown method");
            }
        }).detach();
    }

    // Register the agent once, on its own thread; false with the reason
    // when BlueZ or the bus refused it (the next pairing tries again).
    // The agent's state, shared by its thread and the callers. The thread
    // runs for the life of the process once the agent object is on the bus;
    // BlueZ coming and going is followed on it (a name watch), and the
    // agent is registered again each time BlueZ appears - at start, after
    // bluetoothd restarts, after a late start.
    std::mutex agentMutex;
    std::condition_variable agentChanged;
    bool agentThread = false;       // the thread runs
    bool agentRegistered = false;   // BlueZ has the agent now
    int agentAnswers = 0;           // counts every registration outcome
    std::string agentError;

    void AgentOutcome(bool registered, const std::string& error) {
        {
            std::lock_guard<std::mutex> lock(agentMutex);
            agentRegistered = registered;
            agentError = error;
            ++agentAnswers;
        }
        agentChanged.notify_all();
    }

    // On the agent's thread, when BlueZ is (back) on the bus.
    void RegisterWithBlueZ() {
        std::string reason;
        const bool registered =
            CallVoid(kBlueZ, "/org/bluez", "org.bluez.AgentManager1", "RegisterAgent",
                     g_variant_new("(os)", kAgentPath, "KeyboardDisplay"), reason) ||
            reason.find("AlreadyExists") != std::string::npos || reason.find("Already Exists") != std::string::npos;
        if (registered) {
            // The default agent: a pairing a device starts (a phone pairing
            // with the computer) comes here too. Another desktop's agent may
            // hold the place; ours then serves only the pairings started
            // from here.
            std::string ignored;
            CallVoid(kBlueZ, "/org/bluez", "org.bluez.AgentManager1", "RequestDefaultAgent",
                     g_variant_new("(o)", kAgentPath), ignored);
        }
        AgentOutcome(registered, registered ? "" : reason);
    }

    void BlueZAppeared(GDBusConnection*, const gchar*, const gchar*, gpointer) {
        RegisterWithBlueZ();
    }

    void BlueZVanished(GDBusConnection*, const gchar*, gpointer) {
        // bluetoothd stopped: it forgot the agent. It is registered again
        // when BlueZ is back.
        AgentOutcome(false, "BlueZ is not running");
    }

    // Start the agent's thread once; wait (up to five seconds) for BlueZ's
    // answer. False with the reason while BlueZ has not taken the agent -
    // which it still will when it appears.
    bool EnsureAgent(std::string& error) {
        std::unique_lock<std::mutex> lock(agentMutex);
        if (agentRegistered) return true;
        const int answersBefore = agentAnswers;
        if (!agentThread) {
            agentThread = true;
            std::thread([]() {
                GMainContext* context = g_main_context_new();
                g_main_context_push_thread_default(context);
                std::string reason;
                GDBusConnection* bus = SystemBus(reason);
                GDBusNodeInfo* node = bus ? g_dbus_node_info_new_for_xml(kAgentXml, nullptr) : nullptr;
                static const GDBusInterfaceVTable vtable = {AgentMethod, nullptr, nullptr, {nullptr}};
                guint id = 0;
                if (node) {
                    GError* gerror = nullptr;
                    id = g_dbus_connection_register_object(bus, kAgentPath, node->interfaces[0], &vtable, nullptr,
                                                           nullptr, &gerror);
                    if (!id) reason = Message(gerror);
                    g_dbus_node_info_unref(node);
                }
                if (!id) {
                    {
                        std::lock_guard<std::mutex> stop(agentMutex);
                        agentThread = false;   // the next pairing tries again
                    }
                    AgentOutcome(false, reason.empty() ? "no agent" : reason);
                    g_main_context_pop_thread_default(context);
                    g_main_context_unref(context);
                    return;
                }
                // Calls BlueZAppeared at once when BlueZ runs, BlueZVanished
                // when it does not, and again on every change after.
                g_bus_watch_name_on_connection(bus, kBlueZ, G_BUS_NAME_WATCHER_FLAGS_NONE, BlueZAppeared,
                                               BlueZVanished, nullptr, nullptr);
                // For the life of the process: the agent answers BlueZ here.
                GMainLoop* loop = g_main_loop_new(context, FALSE);
                g_main_loop_run(loop);
            }).detach();
        }
        agentChanged.wait_for(lock, std::chrono::seconds(5),
                              [answersBefore]() { return agentRegistered || agentAnswers != answersBefore; });
        if (agentRegistered) return true;
        error = agentAnswers == answersBefore ? "the pairing agent did not start" : agentError;
        return false;
    }

} // namespace

std::string BackendName() { return "networkmanager+bluez"; }

// ===== WI-FI =====

WirelessWifiStatus ReadWifi() {
    WirelessWifiStatus status;
    WifiDevice device;
    bool noAdapter = false;
    if (!FindWifiDevice(device, status.error, &noAdapter)) {
        // No adapter is an answer; no NetworkManager is not.
        status.available = noAdapter;
        return status;
    }
    status.available = true;
    status.adapterPresent = true;
    status.adapterName = device.name;
    status.enabled = GetBool(kNM, kNMPath, kNM, "WirelessEnabled");
    status.hardwareBlocked = !GetBool(kNM, kNMPath, kNM, "WirelessHardwareEnabled", true);
    if (!status.enabled || status.hardwareBlocked) return status;

    status.connectedSsid = ConnectedSsid(device);
    std::set<std::string> known;
    for (const auto& [path, ssid] : ReadSavedWifi()) known.insert(ssid);
    for (const AccessPoint& ap : ReadAccessPoints(device)) {
        if (ap.ssid.empty()) continue;
        WirelessNetwork network;
        network.ssid = ap.ssid;
        network.signalPercent = ap.strength;
        network.security = SecurityOf(ap);
        network.secured = network.security != "Open";
        network.known = known.count(ap.ssid) > 0;
        network.connected = !status.connectedSsid.empty() && ap.ssid == status.connectedSsid;
        status.networks.push_back(network);
    }
    return status;
}

bool RequestWifiScan(std::string& error) {
    WifiDevice device;
    if (!FindWifiDevice(device, error)) return false;
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    if (CallVoid(kNM, device.path, kNMWireless, "RequestScan", g_variant_new("(a{sv})", &options), error)) {
        return true;
    }
    // NetworkManager refuses a scan while one runs or one ran a moment ago;
    // the list it has is then as new as a scan would make it.
    if (error.find("not allowed") != std::string::npos || error.find("Scanning") != std::string::npos) {
        error.clear();
        return true;
    }
    return false;
}

bool SetWifiEnabled(bool enabled, std::string& error) {
    if (!SetProperty(kNM, kNMPath, kNM, "WirelessEnabled", g_variant_new_boolean(enabled), error)) {
        error = enabled ? TrF("Wi-Fi could not be switched on: {0}", error)
                        : TrF("Wi-Fi could not be switched off: {0}", error);
        return false;
    }
    return true;
}

bool ConnectWifi(const std::string& ssid, const std::string& passphrase, std::string& error) {
    WifiDevice device;
    if (!FindWifiDevice(device, error)) return false;

    // A saved connection: activate it (the passphrase, if one was given,
    // is ignored - forget the network first to change it).
    for (const auto& [path, saved] : ReadSavedWifi()) {
        if (saved != ssid || !passphrase.empty()) continue;
        GVariant* reply = Call(kNM, kNMPath, kNM, "ActivateConnection",
                               g_variant_new("(ooo)", path.c_str(), device.path.c_str(), "/"),
                               G_VARIANT_TYPE("(o)"), error);
        if (!reply) {
            error = TrF("Could not join the network {0}: {1}", ssid, error);
            return false;
        }
        const gchar* active = nullptr;
        g_variant_get(reply, "(&o)", &active);
        const std::string activePath = active;
        g_variant_unref(reply);
        if (WaitForActivation(activePath)) return true;
        error = TrF("Could not join {0}. If its password changed, forget the network and join it again.", ssid);
        return false;
    }

    // A new network: the strongest access point that carries the name.
    AccessPoint best;
    for (const AccessPoint& ap : ReadAccessPoints(device)) {
        if (ap.ssid == ssid && (best.path.empty() || ap.strength > best.strength)) best = ap;
    }
    if (best.path.empty()) {
        error = TrF("{0} is not in reach. Scan again, or move closer to it.", ssid);
        return false;
    }
    const std::string security = SecurityOf(best);
    if (security == "Enterprise") {
        error = TrF("{0} asks for a user name and certificate (WPA Enterprise), which this panel cannot set up yet.",
                    ssid);
        return false;
    }
    if (security != "Open" && passphrase.empty()) {
        error = TrF("{0} needs its password.", ssid);
        return false;
    }

    GVariantBuilder settings;
    g_variant_builder_init(&settings, G_VARIANT_TYPE("a{sa{sv}}"));
    GVariantBuilder wireless;
    g_variant_builder_init(&wireless, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&wireless, "{sv}", "ssid", StringToBytes(ssid));
    g_variant_builder_add(&settings, "{sa{sv}}", "802-11-wireless", &wireless);
    if (security != "Open") {
        GVariantBuilder secrets;
        g_variant_builder_init(&secrets, G_VARIANT_TYPE("a{sv}"));
        if (security == "WEP") {
            g_variant_builder_add(&secrets, "{sv}", "key-mgmt", g_variant_new_string("none"));
            g_variant_builder_add(&secrets, "{sv}", "wep-key0", g_variant_new_string(passphrase.c_str()));
            g_variant_builder_add(&secrets, "{sv}", "wep-key-type", g_variant_new_uint32(1));
        } else {
            g_variant_builder_add(&secrets, "{sv}", "key-mgmt",
                                  g_variant_new_string(security == "WPA3" && !(best.rsnFlags & kKeyMgmtPsk)
                                                           ? "sae" : "wpa-psk"));
            g_variant_builder_add(&secrets, "{sv}", "psk", g_variant_new_string(passphrase.c_str()));
        }
        g_variant_builder_add(&settings, "{sa{sv}}", "802-11-wireless-security", &secrets);
    }
    GVariant* reply = Call(kNM, kNMPath, kNM, "AddAndActivateConnection",
                           g_variant_new("(a{sa{sv}}oo)", &settings, device.path.c_str(), best.path.c_str()),
                           G_VARIANT_TYPE("(oo)"), error);
    if (!reply) {
        error = TrF("Could not join the network {0}: {1}", ssid, error);
        return false;
    }
    const gchar* connection = nullptr;
    const gchar* active = nullptr;
    g_variant_get(reply, "(&o&o)", &connection, &active);
    const std::string connectionPath = connection;
    const std::string activePath = active;
    g_variant_unref(reply);
    if (WaitForActivation(activePath)) return true;

    std::string ignored;
    CallVoid(kNM, connectionPath, kNMConnection, "Delete", nullptr, ignored);
    error = security == "Open" ? TrF("Could not join {0}.", ssid)
                               : TrF("Could not join {0} - is the password right?", ssid);
    return false;
}

bool DisconnectWifi(std::string& error) {
    WifiDevice device;
    if (!FindWifiDevice(device, error)) return false;
    if (!CallVoid(kNM, device.path, kNMDevice, "Disconnect", nullptr, error)) {
        error = TrF("Could not leave the network: {0}", error);
        return false;
    }
    return true;
}

bool ForgetWifi(const std::string& ssid, std::string& error) {
    bool any = false;
    for (const auto& [path, saved] : ReadSavedWifi()) {
        if (saved != ssid) continue;
        if (!CallVoid(kNM, path, kNMConnection, "Delete", nullptr, error)) {
            error = TrF("Could not forget {0}: {1}", ssid, error);
            return false;
        }
        any = true;
    }
    if (!any) error = TrF("{0} is not saved.", ssid);
    return any;
}

// ===== BLUETOOTH =====

WirelessBluetoothStatus ReadBluetooth() {
    WirelessBluetoothStatus status;
    BlueZTree tree;
    bool noAdapter = false;
    if (!ReadTree(tree, status.error, &noAdapter)) {
        status.available = noAdapter;
        return status;
    }
    status.available = true;
    status.adapterPresent = true;
    status.powered = tree.powered;
    status.discovering = tree.discovering;
    status.adapterName = !tree.adapterStrings["Alias"].empty() ? tree.adapterStrings["Alias"]
                                                               : tree.adapterStrings["Name"];
    status.devices = std::move(tree.devices);
    return status;
}

bool CanSetBluetoothPower() { return true; }

bool SetBluetoothPowered(bool powered, std::string& error) {
    BlueZTree tree;
    if (!ReadTree(tree, error)) return false;
    if (!SetProperty(kBlueZ, tree.adapterPath, kAdapter, "Powered", g_variant_new_boolean(powered), error)) {
        if (error.find("Blocked") != std::string::npos || error.find("rfkill") != std::string::npos) {
            error = Tr("Bluetooth is switched off by the computer's wireless switch or key (rfkill).");
        } else {
            error = powered ? TrF("Bluetooth could not be switched on: {0}", error)
                            : TrF("Bluetooth could not be switched off: {0}", error);
        }
        return false;
    }
    return true;
}

bool StartBluetoothDiscovery(std::string& error) {
    BlueZTree tree;
    if (!ReadTree(tree, error)) return false;
    if (!tree.powered) {
        error = Tr("Switch Bluetooth on first.");
        return false;
    }
    if (!CallVoid(kBlueZ, tree.adapterPath, kAdapter, "StartDiscovery", nullptr, error) &&
        error.find("InProgress") == std::string::npos && error.find("in progress") == std::string::npos) {
        error = TrF("Could not look for devices: {0}", error);
        return false;
    }
    error.clear();
    // Stop by itself after a minute, unless a newer discovery started.
    const int generation = ++discoveryGeneration;
    const std::string adapter = tree.adapterPath;
    std::thread([generation, adapter]() {
        std::this_thread::sleep_for(kDiscoveryLength);
        if (discoveryGeneration.load() != generation) return;
        std::string ignored;
        CallVoid(kBlueZ, adapter, kAdapter, "StopDiscovery", nullptr, ignored);
    }).detach();
    return true;
}

bool StopBluetoothDiscovery(std::string& error) {
    ++discoveryGeneration;
    BlueZTree tree;
    if (!ReadTree(tree, error)) return false;
    if (!tree.discovering) return true;
    if (!CallVoid(kBlueZ, tree.adapterPath, kAdapter, "StopDiscovery", nullptr, error)) {
        // Another program's discovery: not ours to stop, and not an error.
        if (error.find("NotAuthorized") != std::string::npos || error.find("Not authorized") != std::string::npos) {
            error.clear();
            return true;
        }
        return false;
    }
    return true;
}

bool ConnectBluetoothDevice(const std::string& address, std::string& error) {
    BlueZTree tree;
    const std::string path = DevicePath(address, tree, error);
    if (path.empty()) return false;
    if (!CallVoid(kBlueZ, path, kDevice, "Connect", nullptr, error, kConnectTimeoutMs)) {
        error = TrF("Could not connect: {0}. Is the device switched on and in reach?", error);
        return false;
    }
    return true;
}

bool PairBluetoothDevice(const std::string& address, std::string& error) {
    BlueZTree tree;
    const std::string path = DevicePath(address, tree, error);
    if (path.empty()) return false;
    // Pairing works better without a discovery running beside it.
    std::string ignored;
    if (tree.discovering) CallVoid(kBlueZ, tree.adapterPath, kAdapter, "StopDiscovery", nullptr, ignored);
    // Someone to show the codes to: BlueZ asks this connection's agent.
    bool agent = false;
    if (HasPairingHandler()) {
        std::string why;
        agent = EnsureAgent(why);
        if (!agent) error = why;
    }
    SetPairingPath(path);
    const bool paired = CallVoid(kBlueZ, path, kDevice, "Pair", nullptr, error, kPairTimeoutMs);
    if (agent) AskPairing(RequestFor(WirelessPairingStep::Finished, path));
    if (!paired && error.find("AlreadyExists") == std::string::npos &&
        error.find("Already Exists") == std::string::npos) {
        SetPairingPath("");
        if (error.find("Authentication") != std::string::npos) {
            // Two sentences, two texts: the extractor reads one literal a call.
            error = agent ? Tr("The code was not confirmed, or was typed wrongly. Try again.")
                          : Tr("The device wants a code confirmed or typed, which nothing here can show.") + " " +
                                Tr("Pair it with bluetoothctl, then connect it here.");
        } else {
            error = TrF("Could not pair: {0}. Is the device in pairing mode?", error);
        }
        return false;
    }
    error.clear();
    SetProperty(kBlueZ, path, kDevice, "Trusted", g_variant_new_boolean(TRUE), ignored);
    const bool connected = CallVoid(kBlueZ, path, kDevice, "Connect", nullptr, error, kConnectTimeoutMs);
    SetPairingPath("");
    if (!connected) {
        error = TrF("Paired, but could not connect: {0}", error);
        return false;
    }
    return true;
}

bool DisconnectBluetoothDevice(const std::string& address, std::string& error) {
    BlueZTree tree;
    const std::string path = DevicePath(address, tree, error);
    if (path.empty()) return false;
    if (!CallVoid(kBlueZ, path, kDevice, "Disconnect", nullptr, error, kConnectTimeoutMs)) {
        error = TrF("Could not disconnect: {0}", error);
        return false;
    }
    return true;
}

bool RemoveBluetoothDevice(const std::string& address, std::string& error) {
    BlueZTree tree;
    const std::string path = DevicePath(address, tree, error);
    if (path.empty()) return false;
    if (!CallVoid(kBlueZ, tree.adapterPath, kAdapter, "RemoveDevice", g_variant_new("(o)", path.c_str()), error)) {
        error = TrF("Could not remove the device: {0}", error);
        return false;
    }
    return true;
}

// ===== THE PAIRING HANDLER =====

void PairingHandlerChanged(bool present) {
    if (!present) return;   // the agent stays; with no handler it refuses
    // Off the caller's thread: registering waits for BlueZ.
    std::thread([]() {
        std::string ignored;
        EnsureAgent(ignored);
    }).detach();
}

// ===== THE SYSTEM'S OWN SETTINGS =====

bool HasSystemSettings(WirelessRadio) { return false; }

bool OpenSystemSettings(WirelessRadio, std::string& error) {
    error = Tr("On Linux the desktop's own panels are the settings.");
    return false;
}

} // namespace WirelessBackend
} // namespace UltraCanvas

#endif // __linux__ && !__ANDROID__

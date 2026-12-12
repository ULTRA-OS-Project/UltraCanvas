// OS/MacOS/UltraCanvasMacOSWireless.mm
// The macOS backend of UltraCanvasWireless: CoreWLAN for Wi-Fi and
// IOBluetooth for Bluetooth.
//
//   - Wi-Fi: CWWiFiClient's default interface. ReadWifi lists the cached
//     scan results; RequestWifiScan scans (a few seconds, synchronous - the
//     caller is on a worker thread). Since macOS 14 the network names are
//     shown only to an application Location Services allows, so the first
//     read asks for that (CLLocationManager) and, while it is refused, says
//     why the list is empty. A known network joins with the password the
//     system keychain holds for it; forgetting a network needs an
//     administrator's authorization, so that is left to System Settings.
//   - Bluetooth: the default host controller and IOBluetoothDevice. Device
//     inquiries and pairing deliver their answers to a run loop, so they
//     run on the main queue and a worker thread waits for them. A code to
//     show, compare or type goes to the pairing handler (SetPairingHandler);
//     without one a comparison is accepted unseen. Switching
//     the radio and removing a pairing have no public API; the private
//     calls every Bluetooth utility uses (IOBluetoothPreferenceSet-
//     ControllerPowerState, -[IOBluetoothDevice remove]) are looked up at
//     run time and the call fails saying so where they are gone.
//
// The application's Info.plist needs NSBluetoothAlwaysUsageDescription (TCC
// ends an application that touches Bluetooth without it) and
// NSLocationWhenInUseUsageDescription; package-macos.sh writes both for
// UltraDesktop.
// Version: 1.2.0 - the reasons a call fails with and a device's kind are
//   translated (Tr); what macOS said (Describe) stays as macOS said it
// Version: 1.1.1 - while macOS asks for Location Services the Wi-Fi panel says so,
//                  instead of pointing to System Settings
// Version: 1.1.0 - pairing codes: IOBluetoothDevicePair's passkey, comparison
//                  and PIN requests go to the pairing handler
// Version: 1.0.0
// Last Modified: 2026-11-01
// Author: UltraCanvas Framework

#include "UltraCanvasWirelessBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#if __has_include(<CoreWLAN/CoreWLAN.h>)
    #import <CoreWLAN/CoreWLAN.h>
    #define ULTRACANVAS_WIRELESS_HAS_COREWLAN 1
#endif
#if __has_include(<IOBluetooth/IOBluetooth.h>)
    #import <IOBluetooth/IOBluetooth.h>
    #define ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH 1
#endif
#if __has_include(<CoreLocation/CoreLocation.h>)
    #import <CoreLocation/CoreLocation.h>
    #define ULTRACANVAS_WIRELESS_HAS_CORELOCATION 1
#endif

#include <objc/message.h>
#include <dlfcn.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <chrono>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH

// Collects what an inquiry finds; restarts it until a minute has passed.
@interface UCWirelessInquiryDelegate : NSObject <IOBluetoothDeviceInquiryDelegate>
@property (nonatomic, strong) IOBluetoothDeviceInquiry* inquiry;
@property (nonatomic, strong) NSDate* until;
@property (atomic, assign) BOOL running;
@end

// Waits for one pairing to finish; accepts a numeric comparison the user
// started by asking to pair.
@interface UCWirelessPairDelegate : NSObject
@property (nonatomic, copy) NSString* address;
@property (nonatomic, copy) NSString* name;
@property (atomic, assign) IOReturn result;
@property (nonatomic, strong) dispatch_semaphore_t done;
@end

#endif

namespace UltraCanvas {
namespace WirelessBackend {

namespace {

    std::string ToUtf8(NSString* text) {
        return text ? std::string([text UTF8String] ?: "") : std::string();
    }

    std::string Describe(NSError* error) {
        return error ? ToUtf8(error.localizedDescription) : std::string("no answer");
    }

    // Run `work` on the main thread and wait for it - at once when this is
    // the main thread, where a dispatch_sync would wait for itself.
    void OnMain(void (^work)(void)) {
        if ([NSThread isMainThread]) work();
        else dispatch_sync(dispatch_get_main_queue(), work);
    }

    bool OpenUrl(NSString* url) {
        __block BOOL opened = NO;
        OnMain(^{
            NSURL* target = [NSURL URLWithString:url];
            opened = target && [[NSWorkspace sharedWorkspace] openURL:target];
        });
        return opened;
    }

    // Where Location Services stands for this application: macOS 14 shows
    // the network names only once it is allowed.
    enum class LocationState { Allowed, Asking, Refused };

#ifdef ULTRACANVAS_WIRELESS_HAS_CORELOCATION
    // Asks once for Location Services. The manager must live on the main
    // thread and stay alive while macOS's question is open.
    LocationState LocationStatus() {
        static CLLocationManager* manager = nil;
        static std::once_flag asked;
        std::call_once(asked, [] {
            dispatch_async(dispatch_get_main_queue(), ^{
                manager = [[CLLocationManager alloc] init];
                if (@available(macOS 10.15, *)) [manager requestWhenInUseAuthorization];
            });
        });
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        const CLAuthorizationStatus status = [CLLocationManager authorizationStatus];
#pragma clang diagnostic pop
        if (status == kCLAuthorizationStatusDenied || status == kCLAuthorizationStatusRestricted) {
            return LocationState::Refused;
        }
        return status == kCLAuthorizationStatusNotDetermined ? LocationState::Asking : LocationState::Allowed;
    }
#else
    LocationState LocationStatus() { return LocationState::Allowed; }
#endif

#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    CWInterface* WifiInterface(std::string& error) {
        CWInterface* interface = [[CWWiFiClient sharedWiFiClient] interface];
        if (!interface) error = Tr("There is no Wi-Fi adapter.");
        return interface;
    }

    std::string SecurityOf(CWNetwork* network) {
        if ([network supportsSecurity:kCWSecurityWPA2Enterprise] || [network supportsSecurity:kCWSecurityWPAEnterprise] ||
            [network supportsSecurity:kCWSecurityEnterprise]) {
            return "Enterprise";
        }
        if (@available(macOS 10.15, *)) {
            if ([network supportsSecurity:kCWSecurityWPA3Enterprise]) return "Enterprise";
            if ([network supportsSecurity:kCWSecurityWPA3Personal] ||
                [network supportsSecurity:kCWSecurityWPA3Transition]) {
                return [network supportsSecurity:kCWSecurityWPA2Personal] ? "WPA2" : "WPA3";
            }
            if ([network supportsSecurity:kCWSecurityOWE] || [network supportsSecurity:kCWSecurityOWETransition]) {
                return "Open";
            }
        }
        if ([network supportsSecurity:kCWSecurityWPA2Personal] || [network supportsSecurity:kCWSecurityPersonal]) {
            return "WPA2";
        }
        if ([network supportsSecurity:kCWSecurityWPAPersonal] ||
            [network supportsSecurity:kCWSecurityWPAPersonalMixed]) {
            return "WPA";
        }
        if ([network supportsSecurity:kCWSecurityWEP] || [network supportsSecurity:kCWSecurityDynamicWEP]) return "WEP";
        return "Open";
    }

    // -90 dBm and below is nothing, -40 and above is full.
    int PercentOfRssi(NSInteger rssi) {
        return std::clamp(static_cast<int>((rssi + 90) * 2), 0, 100);
    }

    std::set<std::string> KnownSsids(CWInterface* interface) {
        std::set<std::string> known;
        for (CWNetworkProfile* profile in interface.configuration.networkProfiles) {
            if (profile.ssid) known.insert(ToUtf8(profile.ssid));
        }
        return known;
    }

    CWNetwork* FindNetwork(CWInterface* interface, const std::string& ssid, bool scan) {
        NSSet<CWNetwork*>* networks = interface.cachedScanResults;
        if (scan || networks.count == 0) {
            NSError* error = nil;
            NSSet<CWNetwork*>* scanned = [interface scanForNetworksWithName:nil error:&error];
            if (scanned) networks = scanned;
        }
        CWNetwork* best = nil;
        for (CWNetwork* network in networks) {
            if (ToUtf8(network.ssid) != ssid) continue;
            if (!best || network.rssiValue > best.rssiValue) best = network;
        }
        return best;
    }
#endif

#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    constexpr auto kDiscoveryLength = std::chrono::seconds(60);

    UCWirelessInquiryDelegate* TheInquiry() {
        static UCWirelessInquiryDelegate* delegate = [[UCWirelessInquiryDelegate alloc] init];
        return delegate;
    }

    // What a device is, in the person's language, from its class of device;
    // "" for one the class says nothing usable about.
    std::string KindOfClass(BluetoothClassOfDevice cod) {
        const unsigned major = (cod >> 8) & 0x1F;
        const unsigned minor = (cod >> 2) & 0x3F;
        switch (major) {
            case 1: return TrC("device kind", "Computer");
            case 2: return TrC("device kind", "Phone");
            case 4:
                if (minor == 1 || minor == 2) return TrC("device kind", "Headset");
                if (minor == 6) return TrC("device kind", "Headphones");
                return TrC("device kind", "Speaker");
            case 5: {
                const unsigned pointer = (cod >> 6) & 0x3;
                const unsigned sub = (cod >> 2) & 0xF;
                if (pointer == 1 || pointer == 3) return TrC("device kind", "Keyboard");
                if (pointer == 2) return TrC("device kind", "Mouse");
                if (sub == 1 || sub == 2) return TrC("device kind", "Game controller");
                return "";
            }
            case 6: return TrC("device kind", "Printer");
            case 7: return TrC("device kind", "Watch");
            default: return "";
        }
    }

    WirelessBluetoothDevice DeviceOf(IOBluetoothDevice* device) {
        WirelessBluetoothDevice out;
        out.address = ToUtf8(device.addressString);
        out.name = ToUtf8(device.name);
        out.kind = KindOfClass(device.classOfDevice);
        out.paired = device.isPaired;
        out.connected = device.isConnected;
        out.trusted = out.paired;
        return out;
    }

    // "AA:BB:..." (the core's form) -> the "aa-bb-..." IOBluetooth takes.
    IOBluetoothDevice* DeviceFor(const std::string& address, std::string& error) {
        std::string dashed = address;
        std::replace(dashed.begin(), dashed.end(), ':', '-');
        std::transform(dashed.begin(), dashed.end(), dashed.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        IOBluetoothDevice* device = [IOBluetoothDevice deviceWithAddressString:@(dashed.c_str())];
        if (!device) error = TrF("The device {0} is not known to Bluetooth; look for devices first.", address);
        return device;
    }

    using PowerSetter = int (*)(int);
    using PowerGetter = int (*)();

    PowerSetter PowerSetterFunction() {
        return reinterpret_cast<PowerSetter>(dlsym(RTLD_DEFAULT, "IOBluetoothPreferenceSetControllerPowerState"));
    }
#endif

} // namespace

std::string BackendName() { return "corewlan+iobluetooth"; }

// ===== WI-FI =====

WirelessWifiStatus ReadWifi() {
    WirelessWifiStatus status;
#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    @autoreleasepool {
        CWInterface* interface = WifiInterface(status.error);
        status.available = true;
        if (!interface) return status;
        status.adapterPresent = true;
        status.adapterName = ToUtf8(interface.interfaceName);
        status.enabled = interface.powerOn;
        if (!status.enabled) return status;
        const LocationState location = LocationStatus();
        status.connectedSsid = ToUtf8(interface.ssid);
        const std::set<std::string> known = KnownSsids(interface);
        size_t nameless = 0;
        for (CWNetwork* found in interface.cachedScanResults) {
            WirelessNetwork network;
            network.ssid = ToUtf8(found.ssid);
            if (network.ssid.empty()) {
                ++nameless;
                continue;
            }
            network.signalPercent = PercentOfRssi(found.rssiValue);
            network.security = SecurityOf(found);
            network.secured = network.security != "Open";
            network.known = known.count(network.ssid) > 0;
            network.connected = !status.connectedSsid.empty() && network.ssid == status.connectedSsid;
            status.networks.push_back(network);
        }
        if (status.networks.empty() && (nameless > 0 || location != LocationState::Allowed)) {
            // Two sentences, two texts: the extractor reads one literal a call.
            status.error =
                Tr("macOS shows the names of Wi-Fi networks only to applications allowed to use Location Services.") +
                " " +
                (location == LocationState::Asking
                     ? Tr("Allow it when macOS asks, and the networks show.")
                     : Tr("Allow this one in System Settings > Privacy & Security > Location Services."));
        }
    }
#else
    status.error = Tr("This build has no Wi-Fi support.");
#endif
    return status;
}

bool RequestWifiScan(std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    @autoreleasepool {
        CWInterface* interface = WifiInterface(error);
        if (!interface) return false;
        NSError* failure = nil;
        if (![interface scanForNetworksWithName:nil error:&failure]) {
            error = TrF("The Wi-Fi adapter could not scan: {0}", Describe(failure));
            return false;
        }
        return true;
    }
#else
    error = Tr("This build has no Wi-Fi support.");
    return false;
#endif
}

bool SetWifiEnabled(bool enabled, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    @autoreleasepool {
        CWInterface* interface = WifiInterface(error);
        if (!interface) return false;
        NSError* failure = nil;
        if (![interface setPower:enabled error:&failure]) {
            error = enabled ? TrF("Wi-Fi could not be switched on: {0}", Describe(failure))
                            : TrF("Wi-Fi could not be switched off: {0}", Describe(failure));
            return false;
        }
        return true;
    }
#else
    (void)enabled;
    error = Tr("This build has no Wi-Fi support.");
    return false;
#endif
}

bool ConnectWifi(const std::string& ssid, const std::string& passphrase, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    @autoreleasepool {
        CWInterface* interface = WifiInterface(error);
        if (!interface) return false;
        CWNetwork* network = FindNetwork(interface, ssid, false);
        if (!network) network = FindNetwork(interface, ssid, true);
        if (!network) {
            error = TrF("{0} is not in reach. Scan again, or move closer to it.", ssid);
            return false;
        }
        const std::string security = SecurityOf(network);
        if (security == "Enterprise") {
            error = TrF("{0} asks for a user name and certificate (WPA Enterprise); join it from System Settings.",
                        ssid);
            return false;
        }
        NSString* password = passphrase.empty() ? nil : @(passphrase.c_str());
        if (!password && security != "Open") {
            // A known network: the password the system keychain keeps.
            NSString* stored = nil;
            NSData* ssidData = [NSData dataWithBytes:ssid.data() length:ssid.size()];
            // CoreWLAN's header declares the C function without extern "C",
            // so Objective-C++ would link a C++-mangled name: look it up.
            using FindPassword = OSStatus (*)(CWKeychainDomain, NSData*, NSString**);
            static const FindPassword findPassword =
                reinterpret_cast<FindPassword>(dlsym(RTLD_DEFAULT, "CWKeychainFindWiFiPassword"));
            if (findPassword && findPassword(kCWKeychainDomainSystem, ssidData, &stored) == noErr && stored) {
                password = stored;
            } else {
                error = TrF("{0} needs its password.", ssid);
                return false;
            }
        }
        NSError* failure = nil;
        if (![interface associateToNetwork:network password:password error:&failure]) {
            error = security == "Open"
                        ? TrF("Could not join the network {0}: {1}", ssid, Describe(failure))
                        : TrF("Could not join {0} - is the password right? ({1})", ssid, Describe(failure));
            return false;
        }
        return true;
    }
#else
    (void)ssid;
    (void)passphrase;
    error = Tr("This build has no Wi-Fi support.");
    return false;
#endif
}

bool DisconnectWifi(std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_COREWLAN
    @autoreleasepool {
        CWInterface* interface = WifiInterface(error);
        if (!interface) return false;
        [interface disassociate];
        return true;
    }
#else
    error = Tr("This build has no Wi-Fi support.");
    return false;
#endif
}

bool ForgetWifi(const std::string& ssid, std::string& error) {
    error = TrF("macOS forgets {0} only with an administrator's permission: use System Settings > Wi-Fi.", ssid);
    return false;
}

// ===== BLUETOOTH =====

WirelessBluetoothStatus ReadBluetooth() {
    WirelessBluetoothStatus status;
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    @autoreleasepool {
        status.available = true;
        IOBluetoothHostController* controller = [IOBluetoothHostController defaultController];
        if (!controller) {
            status.error = Tr("There is no Bluetooth adapter.");
            return status;
        }
        status.adapterPresent = true;
        status.adapterName = ToUtf8(controller.nameAsString);
        status.powered = controller.powerState == kBluetoothHCIPowerStateON;
        UCWirelessInquiryDelegate* inquiry = TheInquiry();
        status.discovering = inquiry.running;
        std::set<std::string> listed;
        for (IOBluetoothDevice* device in [IOBluetoothDevice pairedDevices]) {
            WirelessBluetoothDevice entry = DeviceOf(device);
            if (listed.insert(entry.address).second) status.devices.push_back(entry);
        }
        __block NSArray* found = nil;
        OnMain(^{
            found = [inquiry.inquiry.foundDevices copy];
        });
        for (IOBluetoothDevice* device in found) {
            WirelessBluetoothDevice entry = DeviceOf(device);
            if (listed.insert(entry.address).second) status.devices.push_back(entry);
        }
    }
#else
    status.error = Tr("This build has no Bluetooth support.");
#endif
    return status;
}

bool CanSetBluetoothPower() {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    return PowerSetterFunction() != nullptr;
#else
    return false;
#endif
}

bool SetBluetoothPowered(bool powered, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    PowerSetter setter = PowerSetterFunction();
    if (!setter) {
        error = Tr("This macOS switches Bluetooth only in System Settings.");
        return false;
    }
    setter(powered ? 1 : 0);
    // The controller takes a moment; give it up to three seconds.
    for (int i = 0; i < 30; ++i) {
        @autoreleasepool {
            IOBluetoothHostController* controller = [IOBluetoothHostController defaultController];
            if (controller && (controller.powerState == kBluetoothHCIPowerStateON) == powered) return true;
        }
        [NSThread sleepForTimeInterval:0.1];
    }
    error = powered ? Tr("Bluetooth could not be switched on.") : Tr("Bluetooth could not be switched off.");
    return false;
#else
    (void)powered;
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool StartBluetoothDiscovery(std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    UCWirelessInquiryDelegate* inquiry = TheInquiry();
    __block IOReturn result = kIOReturnSuccess;
    void (^start)(void) = ^{
        if (inquiry.running) return;
        inquiry.until = [NSDate dateWithTimeIntervalSinceNow:std::chrono::duration<double>(kDiscoveryLength).count()];
        inquiry.inquiry = [IOBluetoothDeviceInquiry inquiryWithDelegate:inquiry];
        [inquiry.inquiry setInquiryLength:10];
        [inquiry.inquiry setUpdateNewDeviceNames:YES];
        result = [inquiry.inquiry start];
        inquiry.running = result == kIOReturnSuccess;
    };
    OnMain(start);
    if (result != kIOReturnSuccess) {
        error = Tr("Could not look for devices - is Bluetooth on?");
        return false;
    }
    return true;
#else
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool StopBluetoothDiscovery(std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    (void)error;
    UCWirelessInquiryDelegate* inquiry = TheInquiry();
    void (^stop)(void) = ^{
        inquiry.until = [NSDate date];
        [inquiry.inquiry stop];
        inquiry.running = NO;
    };
    OnMain(stop);
    return true;
#else
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool ConnectBluetoothDevice(const std::string& address, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    @autoreleasepool {
        IOBluetoothDevice* device = DeviceFor(address, error);
        if (!device) return false;
        const IOReturn result = [device openConnection];
        if (result != kIOReturnSuccess) {
            error = Tr("Could not connect. Is the device switched on and in reach?");
            return false;
        }
        return true;
    }
#else
    (void)address;
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool PairBluetoothDevice(const std::string& address, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    if ([NSThread isMainThread]) {
        error = "Pairing waits for the device: call it from a worker thread."; // the programmer's, not the person's
        return false;
    }
    std::string ignored;
    StopBluetoothDiscovery(ignored);
    @autoreleasepool {
        IOBluetoothDevice* device = DeviceFor(address, error);
        if (!device) return false;
        if (!device.isPaired) {
            UCWirelessPairDelegate* delegate = [[UCWirelessPairDelegate alloc] init];
            delegate.address = @(address.c_str());
            delegate.name = device.name;
            delegate.done = dispatch_semaphore_create(0);
            delegate.result = kIOReturnError;
            __block IOBluetoothDevicePair* pair = nil;
            __block IOReturn started = kIOReturnSuccess;
            dispatch_sync(dispatch_get_main_queue(), ^{
                pair = [IOBluetoothDevicePair pairWithDevice:device];
                pair.delegate = delegate;
                started = [pair start];
            });
            if (started != kIOReturnSuccess) {
                error = Tr("Could not pair. Is the device in pairing mode?");
                return false;
            }
            const long waited = dispatch_semaphore_wait(delegate.done, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC));
            dispatch_sync(dispatch_get_main_queue(), ^{
                [pair stop];
                pair.delegate = nil;
            });
            WirelessPairingRequest finished;
            finished.step = WirelessPairingStep::Finished;
            finished.address = address;
            AskPairing(finished);
            if (waited != 0 || delegate.result != kIOReturnSuccess) {
                error = waited != 0 ? Tr("The device did not answer. Is it in pairing mode?")
                                    : Tr("Could not pair. Is the device in pairing mode?");
                return false;
            }
        }
        if ([device openConnection] != kIOReturnSuccess) {
            error = Tr("Paired, but could not connect.");
            return false;
        }
        return true;
    }
#else
    (void)address;
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool DisconnectBluetoothDevice(const std::string& address, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    @autoreleasepool {
        IOBluetoothDevice* device = DeviceFor(address, error);
        if (!device) return false;
        if (!device.isConnected) return true;
        if ([device closeConnection] != kIOReturnSuccess) {
            error = Tr("Could not disconnect the device.");
            return false;
        }
        return true;
    }
#else
    (void)address;
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

bool RemoveBluetoothDevice(const std::string& address, std::string& error) {
#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH
    @autoreleasepool {
        IOBluetoothDevice* device = DeviceFor(address, error);
        if (!device) return false;
        SEL remove = NSSelectorFromString(@"remove");
        if (![device respondsToSelector:remove]) {
            error = Tr("This macOS removes a device only in System Settings > Bluetooth.");
            return false;
        }
        if (device.isConnected) [device closeConnection];
        reinterpret_cast<void (*)(id, SEL)>(objc_msgSend)(device, remove);
        return true;
    }
#else
    (void)address;
    error = Tr("This build has no Bluetooth support.");
    return false;
#endif
}

// ===== THE SYSTEM'S OWN SETTINGS =====

// macOS pairs a device that starts pairing through its own prompt.
void PairingHandlerChanged(bool) {}

bool HasSystemSettings(WirelessRadio) { return true; }

bool OpenSystemSettings(WirelessRadio radio, std::string& error) {
    NSString* page = radio == WirelessRadio::WiFi ? @"x-apple.systempreferences:com.apple.wifi-settings-extension"
                                                  : @"x-apple.systempreferences:com.apple.BluetoothSettings";
    if (OpenUrl(page)) return true;
    // macOS 12 and older name the panes differently.
    NSString* legacy = radio == WirelessRadio::WiFi ? @"x-apple.systempreferences:com.apple.preference.network"
                                                    : @"x-apple.systempreferences:com.apple.preferences.Bluetooth";
    if (OpenUrl(legacy)) return true;
    error = Tr("System Settings did not open.");
    return false;
}

} // namespace WirelessBackend
} // namespace UltraCanvas

#ifdef ULTRACANVAS_WIRELESS_HAS_IOBLUETOOTH

@implementation UCWirelessInquiryDelegate

- (void)deviceInquiryComplete:(IOBluetoothDeviceInquiry*)sender error:(IOReturn)error aborted:(BOOL)aborted {
    (void)error;
    // An inquiry lasts ten seconds; run another until the minute is up.
    if (!aborted && self.until && [self.until timeIntervalSinceNow] > 0 && sender == self.inquiry) {
        [sender clearFoundDevices];
        if ([sender start] == kIOReturnSuccess) return;
    }
    self.running = NO;
}

@end

@implementation UCWirelessPairDelegate

- (void)devicePairingFinished:(id)sender error:(IOReturn)error {
    (void)sender;
    self.result = error;
    dispatch_semaphore_signal(self.done);
}

// These arrive on the main thread, which is the application's UI thread:
// a handler that waits for the person is asked from another queue, and the
// answer goes back to the pairing on the main queue.

- (UltraCanvas::WirelessPairingRequest)requestFor:(UltraCanvas::WirelessPairingStep)step code:(std::string)code {
    UltraCanvas::WirelessPairingRequest request;
    request.step = step;
    request.code = code;
    request.address = self.address ? std::string([self.address UTF8String] ?: "") : std::string();
    request.name = self.name ? std::string([self.name UTF8String] ?: "") : std::string();
    return request;
}

- (void)devicePairingUserPasskeyNotification:(id)sender passkey:(BluetoothPasskey)passkey {
    (void)sender;
    char digits[8];
    snprintf(digits, sizeof(digits), "%06u", static_cast<unsigned>(passkey % 1000000U));
    UltraCanvas::WirelessBackend::AskPairing([self requestFor:UltraCanvas::WirelessPairingStep::ShowCode code:digits]);
}

- (void)devicePairingUserConfirmationRequest:(id)sender numericValue:(BluetoothNumericValue)numericValue {
    if (!UltraCanvas::WirelessBackend::HasPairingHandler()) {
        // Nobody to show the code to; the person asked to pair this device.
        [sender replyUserConfirmation:YES];
        return;
    }
    char digits[8];
    snprintf(digits, sizeof(digits), "%06u", static_cast<unsigned>(numericValue % 1000000U));
    const UltraCanvas::WirelessPairingRequest request =
        [self requestFor:UltraCanvas::WirelessPairingStep::ConfirmCode code:digits];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        const bool accept = UltraCanvas::WirelessBackend::AskPairing(request).accept;
        dispatch_async(dispatch_get_main_queue(), ^{
            [sender replyUserConfirmation:accept];
        });
    });
}

- (void)devicePairingPINCodeRequest:(id)sender {
    const UltraCanvas::WirelessPairingRequest request =
        [self requestFor:UltraCanvas::WirelessPairingStep::EnterPin code:""];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        const UltraCanvas::WirelessPairingAnswer answer = UltraCanvas::WirelessBackend::AskPairing(request);
        dispatch_async(dispatch_get_main_queue(), ^{
            BluetoothPINCode pin;
            memset(&pin, 0, sizeof(pin));
            const size_t length = std::min<size_t>(answer.code.size(), sizeof(pin.data));
            memcpy(pin.data, answer.code.data(), length);
            // An empty or refused PIN fails the pairing, which then reports it.
            [sender replyPINCode:(answer.accept ? length : 0) PINCode:&pin];
        });
    });
}

@end

#endif

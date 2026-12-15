// core/UltraCanvasSmartHomeManager.h
// Smart Home Manager - Central Singleton for Device and Protocol Management
// Version: 1.0.0
// Last Modified: 2025-12-08
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSmartHome.h"
#include "SmartHomeAutomationEngine.h"
#include "SmartHomeStore.h"
#include "SmartHomePresenceHook.h"
#include <deque>
#include <memory>
#include <set>
#include <mutex>
#include <thread>
#include <atomic>
#include <queue>
#include <condition_variable>
#include <functional>
#include <optional>

namespace UltraCanvas {
namespace SmartHome {

// ===== FORWARD DECLARATIONS =====
class ISmartHomeProtocol;
class ISmartHomeDevice;

// ===== INTERNAL STRUCTURES =====

struct ProtocolRegistration {
    SmartHomeProtocolType Type;
    std::shared_ptr<ISmartHomeProtocol> Protocol;
    bool Enabled = false;
    bool Available = false;
};

struct DeviceRegistration {
    std::string DeviceId;
    std::shared_ptr<ISmartHomeDevice> Device;
    SmartHomeDeviceInfo Info;
    SmartHomeProtocolType Protocol;
};

struct PendingCommand {
    SmartHomeCommand Command;
    std::function<void(bool success)> Callback;
    uint64_t Timestamp;
};

// ===== SMART HOME MANAGER =====

class SmartHomeManager {
public:
    // Singleton access
    static SmartHomeManager& Instance();
    
    // ===== LIFECYCLE =====
    bool Initialize();
    void Shutdown();
    bool IsInitialized() const { return initialized; }
    
    // ===== PROTOCOL REGISTRATION =====
    bool RegisterProtocol(SmartHomeProtocolType type, std::shared_ptr<ISmartHomeProtocol> protocol);
    bool UnregisterProtocol(SmartHomeProtocolType type);
    std::shared_ptr<ISmartHomeProtocol> GetProtocol(SmartHomeProtocolType type) const;
    bool EnableProtocol(SmartHomeProtocolType type);
    bool DisableProtocol(SmartHomeProtocolType type);
    bool IsProtocolEnabled(SmartHomeProtocolType type) const;
    bool IsProtocolAvailable(SmartHomeProtocolType type) const;
    std::vector<SmartHomeProtocolType> GetEnabledProtocols() const;
    std::vector<SmartHomeProtocolType> GetAvailableProtocols() const;
    // A protocol's adapters and the one to use; the backend is started when
    // it was not (SmartHomeAPI::SelectProtocolAdapter).
    std::vector<std::string> GetProtocolAdapters(SmartHomeProtocolType type) const;
    bool SelectProtocolAdapter(SmartHomeProtocolType type, const std::string& adapter);
    // An installation's setup read from a file (SmartHomeAPI::ImportProtocolSetup).
    bool ImportProtocolSetup(SmartHomeProtocolType type, const std::string& path, std::string* error);
    
    // ===== DEVICE REGISTRATION =====
    bool RegisterDevice(const std::string& deviceId, std::shared_ptr<ISmartHomeDevice> device,
                       const SmartHomeDeviceInfo& info, SmartHomeProtocolType protocol);
    bool UnregisterDevice(const std::string& deviceId);
    std::shared_ptr<ISmartHomeDevice> GetDevice(const std::string& deviceId) const;
    SmartHomeDeviceInfo GetDeviceInfo(const std::string& deviceId) const;
    std::vector<SmartHomeDeviceInfo> GetAllDevices() const;
    std::vector<SmartHomeDeviceInfo> GetDevicesByCategory(SmartHomeDeviceCategory category) const;
    std::vector<SmartHomeDeviceInfo> GetDevicesByProtocol(SmartHomeProtocolType protocol) const;
    bool UpdateDeviceInfo(const std::string& deviceId, const SmartHomeDeviceInfo& info);
    bool UpdateDeviceState(const std::string& deviceId, SmartHomeDeviceState state);
    // Re-reads a device's info from its object and dispatches the update.
    void RefreshDeviceInfo(const std::string& deviceId);
    
    // ===== DISCOVERY =====
    bool StartDiscovery(SmartHomeProtocolType protocol = SmartHomeProtocolType::Unknown);
    void StopDiscovery();
    bool IsDiscovering() const { return discovering; }
    std::vector<SmartHomeDeviceInfo> GetDiscoveredDevices() const;
    void ClearDiscoveredDevices();
    
    // ===== PAIRING =====
    bool StartPairing(SmartHomeProtocolType protocol, int timeoutSeconds);
    void StopPairing();
    bool IsPairing() const { return pairing; }
    bool CommissionDevice(const std::string& setupCode);
    bool ProvidePairingInput(const std::string& value);
    
    // ===== COMMAND PROCESSING =====
    bool QueueCommand(const SmartHomeCommand& command, 
                      std::function<void(bool success)> callback = nullptr);
    void ProcessCommandQueue();
    bool WaitForCommands(int timeoutMs);
    int GetPendingCommandCount() const;
    
    // ===== SCENE MANAGEMENT =====
    bool AddScene(const SmartHomeScene& scene);
    bool UpdateScene(const SmartHomeScene& scene);
    bool RemoveScene(const std::string& sceneId);
    bool ActivateScene(const std::string& sceneId);
    SmartHomeScene GetScene(const std::string& sceneId) const;
    std::vector<SmartHomeScene> GetAllScenes() const;
    
    // ===== AUTOMATION MANAGEMENT =====
    bool AddAutomation(const SmartHomeAutomation& automation);
    bool UpdateAutomation(const SmartHomeAutomation& automation);
    bool RemoveAutomation(const std::string& automationId);
    bool SetAutomationEnabled(const std::string& automationId, bool enabled);
    SmartHomeAutomation GetAutomation(const std::string& automationId) const;
    std::vector<SmartHomeAutomation> GetAllAutomations() const;
    void EvaluateAutomations();
    
    // ===== NETWORK INFO =====
    std::vector<SmartHomeNetworkInfo> GetNetworks() const;
    SmartHomeNetworkInfo GetNetwork(SmartHomeProtocolType protocol) const;
    
    // ===== EVENT CALLBACKS =====
    // The SetOn* slot of each notification (under callbackMutex: they are
    // set on the UI thread and read on the backends').
    void SetOnDeviceDiscover(OnDeviceDiscover callback) { SetPrimary(&SmartHomeListener::DeviceDiscover, std::move(callback)); }
    void SetOnDeviceStateChange(OnDeviceStateChange callback) { SetPrimary(&SmartHomeListener::DeviceStateChange, std::move(callback)); }
    void SetOnDeviceUpdate(OnDeviceUpdate callback) { SetPrimary(&SmartHomeListener::DeviceUpdate, std::move(callback)); }
    void SetOnNetworkChange(OnNetworkChange callback) { SetPrimary(&SmartHomeListener::NetworkChange, std::move(callback)); }
    void SetOnPairingProgress(OnPairingProgress callback) { SetPrimary(&SmartHomeListener::PairingProgress, std::move(callback)); }
    void SetOnPairingComplete(OnPairingComplete callback) { SetPrimary(&SmartHomeListener::PairingComplete, std::move(callback)); }
    void SetOnSensorRead(OnSensorRead callback) { SetPrimary(&SmartHomeListener::SensorRead, std::move(callback)); }
    void SetOnAutomationTrigger(OnAutomationTrigger callback) { SetPrimary(&SmartHomeListener::AutomationTrigger, std::move(callback)); }
    void SetOnSmartHomeError(OnSmartHomeError callback) { SetPrimary(&SmartHomeListener::Error, std::move(callback)); }
    void SetOnPairingInput(OnPairingInput callback) { SetPrimary(&SmartHomeListener::PairingInput, std::move(callback)); }

    SmartHomeListenerId AddListener(SmartHomeListener listener);
    void RemoveListener(SmartHomeListenerId id);
    
    // ===== EVENT DISPATCHING (called by protocols/devices) =====
    void DispatchDeviceDiscover(const SmartHomeDeviceInfo& info);
    void DispatchDeviceStateChange(const std::string& deviceId, SmartHomeDeviceState state);
    void DispatchDeviceUpdate(const std::string& deviceId);
    void DispatchNetworkChange(const SmartHomeNetworkInfo& info);
    void DispatchPairingProgress(int progress, const std::string& status);
    void DispatchPairingComplete(bool success, const SmartHomeDeviceInfo& device);
    bool DispatchPairingInput(const SmartHomePairingInput& request);   // false: nobody listens for one
    void DispatchSensorRead(const std::string& deviceId, const SmartHomeSensorReading& reading);
    void DispatchAutomationTrigger(const std::string& automationId);
    void DispatchError(int code, const std::string& message);
    
    // ===== PERSISTENCE =====
    // A copy of the open store at `path` / open the store at `path`.
    bool SaveConfiguration(const std::string& path);
    bool LoadConfiguration(const std::string& path);

    // ===== THE STORE (SmartHomeAPI::OpenStore and friends) =====
    bool OpenStore(const std::string& path);
    void CloseStore();
    bool IsStoreOpen() const;
    std::string GetStoreError() const;
    bool ExportStore(const std::string& path) const;
    std::vector<SmartHomeSensorReading> GetSensorHistory(const std::string& deviceId,
                                                         uint64_t startMs, uint64_t endMs) const;

    // ===== THE HOME =====
    bool SetDeviceName(const std::string& deviceId, const std::string& name);
    bool SetDeviceRoom(const std::string& deviceId, const std::string& room);
    std::vector<SmartHomeRoom> GetRooms() const;
    SmartHomeRoom GetRoom(const std::string& roomId) const;
    bool CreateRoom(const SmartHomeRoom& room, std::string* createdId);
    bool UpdateRoom(const SmartHomeRoom& room);
    bool DeleteRoom(const std::string& roomId);
    bool AssignDeviceToRoom(const std::string& deviceId, const std::string& roomId);
    std::string GetDeviceRoom(const std::string& deviceId) const;
    void SetOnHomeChange(OnHomeChange callback);
    bool SetHomeLocation(double latitude, double longitude);
    bool GetHomeLocation(double& latitude, double& longitude) const;
    bool GetSunTimes(int64_t& sunrise, int64_t& sunset) const;
    // Bindings and shared devices, through the devices' backend.
    bool BindDevices(const std::string& sourceId, const std::string& targetId);
    bool UnbindDevices(const std::string& sourceId, const std::string& targetId);
    std::vector<std::string> GetBindings(const std::string& deviceId) const;
    std::vector<SmartHomeDeviceController> GetDeviceControllers(const std::string& deviceId);
    bool RemoveDeviceController(const std::string& deviceId, int index);
    // A device's own settings, and a failed device's replacement, likewise.
    std::vector<SmartHomeDeviceParameter> GetDeviceParameters(const std::string& deviceId) const;
    bool RefreshDeviceParameters(const std::string& deviceId, int number);
    bool SetDeviceParameter(const std::string& deviceId, int number, int64_t value);
    bool IsReadingDeviceParameters(const std::string& deviceId) const;
    bool IsDeviceFailed(const std::string& deviceId) const;
    bool ReplaceFailedDevice(const std::string& deviceId);
    // Every enabled backend's radio links, and asking them again.
    std::vector<SmartHomeRadioLink> GetRadioLinks() const;
    bool RefreshRadioLinks();
    // The backend a device belongs to, or null.
    std::shared_ptr<ISmartHomeProtocol> BackendOf(const std::string& deviceId) const;
    // Who is home (SmartHomeAPI's PRESENCE section).
    bool SetPersonPresence(const std::string& person, bool atHome);
    bool SetPersonLocation(const std::string& person, double latitude, double longitude);
    bool RemovePerson(const std::string& person);
    std::vector<SmartHomePresence> GetPresence() const;
    // Whether `person` is home; "" whether anyone is. nullopt when unknown.
    std::optional<bool> IsHome(const std::string& person) const;
    bool SetHomeRadius(double meters);
    double GetHomeRadius() const;
    // The presence hook (SmartHomeAPI's PRESENCE section).
    bool StartPresenceHook(int port, const std::string& token, std::string* error);
    void StopPresenceHook();
    SmartHomePresenceHookStatus GetPresenceHookStatus() const;
    bool GetPresenceHookSettings(int& port, std::string& token, bool& on) const;
    // A device attribute as the automation engine reads it (see
    // SmartHomeAutomation in UltraCanvasSmartHome.h for the names).
    std::optional<std::string> ReadDeviceAttribute(const std::string& deviceId,
                                                   const std::string& attribute) const;

    // ===== AUTOMATION RUNS AND THE EVENT LOG =====
    bool RunAutomation(const std::string& automationId);
    void RecordEvent(const SmartHomeEvent& event);
    std::vector<SmartHomeEvent> GetEventLog(int64_t since, size_t limit) const;
    void SetOnAutomationNotify(OnAutomationNotify callback);
    void SetOnEvent(OnSmartHomeEvent callback);

    // The clock automations run by, in seconds since the epoch. Tests set
    // one of their own; nullptr goes back to the system clock.
    void SetTimeSource(std::function<int64_t()> source);
    int64_t Now() const;
    
    // ===== STATISTICS =====
    int GetTotalDeviceCount() const;
    int GetOnlineDeviceCount() const;
    int GetOfflineDeviceCount() const;
    
private:
    bool StartConfiguredProtocol(SmartHomeProtocolType type);
    SmartHomeManager();
    ~SmartHomeManager();
    SmartHomeManager(const SmartHomeManager&) = delete;
    SmartHomeManager& operator=(const SmartHomeManager&) = delete;
    
    // Worker thread
    void WorkerThread();
    void DiscoveryThread();
    void AutomationThread();
    
    // Internal helpers
    bool ExecuteCommand(const SmartHomeCommand& command);
    void NotifyDeviceAdded(const SmartHomeDeviceInfo& info);
    void NotifyDeviceRemoved(const std::string& deviceId);
    // Registers a device a backend reports, with the backend's device
    // object when it keeps one.
    void AdoptDevice(ISmartHomeProtocol* protocol, const SmartHomeDeviceInfo& info);
    // On an update: a device the backend made its object for only now (a
    // Zigbee device once its interview says what it is) gets it, and one
    // the backend has in its paired list but never announced as joining
    // (devices it brings back from its own saved list) is adopted.
    void AttachDevice(ISmartHomeProtocol* protocol, const std::string& deviceId);
    // The person's name and room over the backend's, and the room resolved
    // to one of the home's (a room name seen for the first time becomes a
    // room). Called with no lock held.
    void ApplyOverrides(SmartHomeDeviceInfo& info);
    // Reads a device back from its backend, applies the overrides and
    // stores the result (after its room or a room changed).
    void ReapplyDevice(const std::string& deviceId);
    // Under homeMutex: the room with this name (not minding case), made and
    // saved when there is none; a new id unlike every other.
    std::string RoomForNameLocked(const std::string& name);
    std::string NewRoomIdLocked(const std::string& name) const;
    // Calls OnHomeChange when the rooms changed since the last call.
    void NotifyHomeChange();
    // Sensor history: what a device reads now, when it moved past its
    // deadband or 15 minutes have passed (store open only).
    void RecordReadings(const std::string& deviceId);
    void EnsureAutomationEngine();
    void WakeAutomations();
    // A presence report: explicit (`atHome`) or from a position. Logs and
    // fires the location automations when it is a change.
    bool ReportPresence(const std::string& person, std::optional<bool> atHome,
                        bool hasPosition, double latitude, double longitude);
    void SavePresence();
    
    // State
    std::atomic<bool> initialized{false};
    std::atomic<bool> discovering{false};
    std::atomic<bool> pairing{false};
    std::atomic<bool> running{false};
    
    // Protocol registry
    std::map<SmartHomeProtocolType, ProtocolRegistration> protocols;
    mutable std::mutex protocolMutex;
    
    // Device registry
    std::map<std::string, DeviceRegistration> devices;
    std::vector<SmartHomeDeviceInfo> discoveredDevices;
    mutable std::mutex deviceMutex;
    
    // Command queue
    std::queue<PendingCommand> commandQueue;
    mutable std::mutex commandMutex;
    std::condition_variable commandCondition;
    std::condition_variable commandsIdle;      // the queue ran dry
    int commandsRunning = 0;                    // under commandMutex
    
    // Scenes and automations
    std::map<std::string, SmartHomeScene> scenes;
    std::map<std::string, SmartHomeAutomation> automations;
    mutable std::mutex sceneMutex;
    mutable std::mutex automationMutex;
    
    // Worker threads
    std::thread workerThread;
    std::thread discoveryThread;
    std::thread automationThread;
    
    
    // Pairing state
    std::atomic<SmartHomeProtocolType> pairingProtocol;  // read on backend threads
    std::atomic<SmartHomeProtocolType> inputProtocol{SmartHomeProtocolType::Unknown};   // who asked last
    int pairingTimeout;

    // The store, and what of it lives in memory
    std::unique_ptr<SmartHomeStore> store;
    std::map<std::string, SmartHomeDeviceOverride> overrides;   // under deviceMutex
    // The home's rooms. Lock order: deviceMutex, then homeMutex - never the
    // other way round.
    std::vector<SmartHomeRoom> rooms;                           // under homeMutex
    // Rooms the person made or changed while no store was open; the others
    // came from backend names and are made again from them when it opens.
    std::set<std::string> roomsChosen;                          // under homeMutex
    mutable std::mutex homeMutex;
    std::atomic<bool> homeChanged{false};
    mutable std::mutex locationMutex;
    bool hasLocation = false;
    double homeLatitude = 0.0, homeLongitude = 0.0;
    struct PersonState {
        std::string name;                // as first reported
        bool atHome = false;
        int64_t since = 0;
        bool hasPosition = false;
        double latitude = 0.0, longitude = 0.0;
    };
    std::map<std::string, PersonState> people;                  // by lower-case name, under presenceMutex
    double homeRadius = 100.0;                                  // under presenceMutex
    mutable std::mutex presenceMutex;                           // after locationMutex, never before
    std::unique_ptr<SmartHomePresenceHook> presenceHook;        // made at the first StartPresenceHook
    mutable std::mutex hookMutex;                               // guards presenceHook (not what it reports)
    struct RecordedReading { float value = 0; bool triggered = false; uint64_t timeMs = 0; };
    std::map<std::string, RecordedReading> lastRecorded;        // under readingMutex
    std::mutex readingMutex;

    // Automations
    std::unique_ptr<SmartHomeAutomationEngine> engine;
    std::mutex automationWakeMutex;
    std::condition_variable automationWake;
    bool automationWakePending = false;                         // under automationWakeMutex
    mutable std::mutex clockMutex;
    std::function<int64_t()> timeSource;                        // under clockMutex

    // The event log in memory (the store keeps the rest)
    std::deque<SmartHomeEvent> recentEvents;                    // newest first
    mutable std::mutex eventMutex;
    // Who hears the notifications: the SetOn* slots, and the listeners.
    // A listener's calls are counted while they run, so RemoveListener can
    // wait for one in flight on another thread before it returns.
    struct ListenerEntry {
        SmartHomeListener fns;
        std::atomic<int> active{0};
        std::atomic<bool> removed{false};
    };
    mutable std::mutex callbackMutex;                           // the three below
    SmartHomeListener primary;
    std::vector<std::pair<SmartHomeListenerId, std::shared_ptr<ListenerEntry>>> listeners;
    SmartHomeListenerId nextListenerId = 1;

    template <typename Fn>
    void SetPrimary(Fn SmartHomeListener::* member, Fn callback) {
        std::lock_guard<std::mutex> lock(callbackMutex);
        primary.*member = std::move(callback);
    }

    // Calls `member` of the slot and of every listener that has it, outside
    // any lock: a copy of the slot and of the listener list is taken first.
    template <typename Fn, typename... Args>
    void Notify(Fn SmartHomeListener::* member, const Args&... args);
};

} // namespace SmartHome
} // namespace UltraCanvas

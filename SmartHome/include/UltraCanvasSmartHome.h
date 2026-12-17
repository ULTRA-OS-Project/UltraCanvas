// include/UltraCanvasSmartHome.h
// Smart Home Integration Module - Main Public API
// Version: 1.7.0 - HasReading and the Has* flags: a reading not reported yet is not 0; radio links
//                 (GetRadioLinks / RefreshRadioLinks): who hears whom in a mesh, and how well;
//                 the presence hook (StartPresenceHook): a phone says who is home over HTTP
// Version: 1.6.0 - device parameters (GetDeviceParameters / SetDeviceParameter), IsDeviceFailed /
//                 ReplaceFailedDevice
// Version: 1.5.0 - presence (SetPersonPresence / SetPersonLocation, location triggers), bindings,
//                 GetDeviceControllers / RemoveDeviceController, SetThermostatFanMode
// Version: 1.4.0 - PairingInput: a backend's question while it adds a device (a Z-Wave S2 PIN)
// Version: 1.3.0 - HasProtocolFactory: whether this build carries a backend, before one is built
// Version: 1.2.0 - several listeners per notification (SmartHomeListener, AddListener)
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <map>

namespace UltraCanvas {
namespace SmartHome {

// ===== FORWARD DECLARATIONS =====
class ISmartHomeDevice;
class ISmartHomeProtocol;
class SmartHomeManager;

// ===== ENUMERATIONS =====

enum class SmartHomeProtocolType {
    Matter,
    Thread,
    Zigbee,
    ZWave,
    KNX,
    WiFi,
    Bluetooth,
    // No radio: the demo home in protocols/Simulated, for development,
    // tests and a showcase without hardware. Never mixed with a real home.
    Simulated,
    Unknown
};

enum class SmartHomeDeviceCategory {
    Light,
    Switch,
    Thermostat,
    Lock,
    Sensor,
    Camera,
    Speaker,
    Plug,
    Blind,
    Fan,
    Appliance,
    Gateway,
    Unknown
};

enum class SmartHomeDeviceState {
    Online,
    Offline,
    Pairing,
    Updating,
    Error,
    Unknown
};

enum class SmartHomeSensorType {
    Temperature,
    Humidity,
    Motion,
    Contact,
    Smoke,
    CarbonMonoxide,
    Water,
    Light,
    Pressure,
    AirQuality,
    Occupancy,
    Vibration,
    Power,          // watts, from a metered plug (history only)
    Unknown
};

enum class SmartHomeLightCapability : uint32_t {
    OnOff       = 1 << 0,
    Brightness  = 1 << 1,
    ColorTemp   = 1 << 2,
    ColorRGB    = 1 << 3,
    ColorHSV    = 1 << 4,
    Effect      = 1 << 5
};

enum class SmartHomeSecurityLevel {
    NoSecurity,
    Basic,
    Encrypted,
    Certified
};

// ===== DATA STRUCTURES =====

struct SmartHomeDeviceInfo {
    std::string DeviceId;
    std::string Name;
    std::string Manufacturer;
    std::string Model;
    std::string FirmwareVersion;
    std::string SerialNumber;
    SmartHomeDeviceCategory Category = SmartHomeDeviceCategory::Unknown;
    SmartHomeProtocolType Protocol = SmartHomeProtocolType::Unknown;
    SmartHomeDeviceState State = SmartHomeDeviceState::Unknown;
    SmartHomeSecurityLevel Security = SmartHomeSecurityLevel::NoSecurity;
    bool Reachable = false;
    uint64_t LastSeen = 0;
    // What the device can actually do, as lower-case tags: "switch", "dimmer",
    // "colour", "thermostat", "lock", "binarySensor"… A backend fills these from
    // whatever its protocol advertises (Z-Wave command classes, Zigbee clusters),
    // so a caller can choose a control from what the device supports rather than
    // guessing from Category alone.
    std::vector<std::string> Capabilities;
    // The name of the device's room, empty when it is in none. A backend
    // fills it when it knows one (a KNX project names it, a Matter device
    // may carry a location label, the simulated home assigns one); the
    // registry answers with the room of the home model the device is in -
    // the person's choice over the backend's (SmartHomeAPI::GetRooms).
    std::string Room;
    // That room's SmartHomeRoom::RoomId; empty when in none. Filled by the
    // registry only.
    std::string RoomId;
};

// A room of the home. A room name a backend reports becomes a room the
// first time a device brings it; the person adds, renames and removes rooms
// and moves devices between them, and all of it is kept in the store.
struct SmartHomeRoom {
    std::string RoomId;         // stable; made from the name when empty at CreateRoom
    std::string Name;
    std::string Icon;           // a name the application maps to a picture; "" for its default
    std::string Floor;          // "Ground floor", "" when the home has one
    int SortOrder = 0;          // ascending; rooms that tie keep the order they came in
};

struct SmartHomeNetworkInfo {
    std::string NetworkId;
    std::string NetworkName;
    SmartHomeProtocolType Protocol = SmartHomeProtocolType::Unknown;
    int DeviceCount = 0;
    bool Active = false;
    std::string PanId;          // For Zigbee/Thread
    std::string Channel;
    std::string ExtendedPanId;  // For Thread
};

struct SmartHomeLightState {
    bool On = false;
    uint8_t Brightness = 0;     // 0-255
    uint16_t ColorTemp = 0;     // Kelvin (2700-6500)
    uint8_t Red = 0;
    uint8_t Green = 0;
    uint8_t Blue = 0;
    uint16_t Hue = 0;           // 0-360
    uint8_t Saturation = 0;     // 0-100
    uint32_t Capabilities = 0;  // SmartHomeLightCapability flags
};

struct SmartHomeThermostatState {
    float CurrentTemperature = 0.0f;
    float TargetTemperature = 0.0f;
    float Humidity = 0.0f;
    // False while the device has not reported that reading yet: the 0 above
    // is then no temperature, and is shown as "-". A state built by hand
    // counts as reported.
    bool HasCurrentTemperature = true;
    bool HasTargetTemperature = true;
    bool HasHumidity = true;
    std::string Mode;           // "heat", "cool", "auto", "off"
    std::string FanMode;        // "auto", "low", "medium", "high", "on", "off", or a backend's own
    bool Running = false;
};

struct SmartHomeLockState {
    bool Locked = false;
    bool Jammed = false;
    uint8_t BatteryLevel = 0;   // 0-100
    std::string LastUser;
    uint64_t LastActivity = 0;
};

struct SmartHomeSensorReading {
    SmartHomeSensorType Type = SmartHomeSensorType::Unknown;
    float Value = 0.0f;
    std::string Unit;
    uint64_t Timestamp = 0;
    bool Triggered = false;     // For binary sensors
    bool HasValue = true;       // false while the sensor has not reported Value yet
};

struct SmartHomeCommand {
    std::string DeviceId;
    std::string Command;
    std::map<std::string, std::string> Parameters;
};

struct SmartHomeScene {
    std::string SceneId;
    std::string Name;
    std::string Icon;
    std::vector<SmartHomeCommand> Actions;
    bool Active = false;
};

// An automation: when its trigger fires and every condition holds, its
// actions run, in order. The forms are the ones SmartHomeAutomationEditor
// writes, and the engine reads exactly these:
//
// TriggerConfig, JSON, by "type" (TriggerType repeats it):
//   {"type":"device","deviceId":"…","attribute":"triggered","value":"true"}
//       fires when the attribute comes to match - once per match, not every
//       second it stays matched. Optional "operator" (=, !=, <, >, <=, >=;
//       default =) and "forMinutes": fire only once it has matched that long
//       ("door open for 10 minutes").
//   {"type":"time","time":"07:30"}            local time; optional "days":[1,…,5]
//   {"type":"sunrise","offsetMinutes":-15}    and "sunset"; needs SetHomeLocation
//   {"type":"location","event":"arrive","person":"Anna"}
//       fires when someone's presence changes (SetPersonPresence,
//       SetPersonLocation). "event": "arrive", "leave", "firstArrive" (into
//       an empty home), "lastLeave" (the home is empty now); without one,
//       arriving or leaving. "person" is optional: without it, anyone.
//   {"type":"manual"}                         only RunAutomation runs it
// Attributes a device trigger or condition can name: on, brightness (percent),
//   colorTemp, power, energy, temperature, target, humidity, mode, running,
//   locked, jammed, position, tilt, moving, value, triggered (also motion,
//   open, contact, water, leak, smoke), battery, state, online.
//
// Conditions, one per string:
//   "time between 22:00 and 06:30"            may wrap past midnight
//   "on Mon,Tue,Wed,Thu,Fri"                  Sun Mon Tue Wed Thu Fri Sat
//   "<deviceId> <attribute> <op> <value>"     e.g. "sim-22 locked = true"
//   "someone home", "nobody home"             presence; "anyone home" too
//   "<person> is home", "<person> is away"    e.g. "Anna is away"
//   A presence condition fails while the home knows nobody's presence (or,
//   for one person, that person's).
//   A condition the engine cannot read fails, so the automation does not run.
//
// Actions are commands, plus three that are not sent to a device:
//   {"", "notify", {{"message","Water under the sink"}}}  -> OnAutomationNotify
//   {"", "delay", {{"seconds","300"}}}         the following actions wait
//   {"", "activateScene", {{"sceneId","…"}}}
// An automation that runs more than three times in ten seconds (it keeps
// triggering itself) is switched off and the event log says why.
struct SmartHomeAutomation {
    std::string AutomationId;
    std::string Name;
    bool Enabled = true;
    std::string TriggerType;    // "time", "device", "sunrise", "sunset", "manual", "location"
    std::string TriggerConfig;  // JSON configuration, as above
    std::vector<SmartHomeCommand> Actions;
    std::vector<std::string> Conditions;
};

// Another app or hub that controls a device too: on Matter, one of the
// fabrics the device is on (the person shared it from or to Apple Home,
// Google Home, Alexa, another hub).
struct SmartHomeDeviceController {
    int Index = 0;              // the device's own number for it
    std::string Name;           // the label that app gave itself; may be empty
    uint16_t VendorId = 0;      // that app's maker (Matter vendor id)
    uint64_t FabricId = 0;
    bool IsThisApp = false;     // this home's own
};

// A setting a device keeps itself: on Z-Wave a configuration parameter
// (an LED's colour, a sensor's sensitivity, what a switch does after a power
// cut). Devices of Configuration version 3 and later name and describe
// theirs; older ones give only numbers and values, which the device's manual
// explains.
// A radio link in a mesh network, as the devices' own tables give it - on
// Zigbee, one entry of a router's neighbour table: FromDeviceId hears
// ToDeviceId this well. An empty id stands for this computer's own adapter
// (the Zigbee coordinator).
// What ToDeviceId is to FromDeviceId: its child (the child's traffic goes
// through From), its parent, or just a neighbour it hears.
enum class SmartHomeLinkRelation { Neighbour, Child, Parent };

struct SmartHomeRadioLink {
    SmartHomeProtocolType Protocol = SmartHomeProtocolType::Unknown;
    std::string FromDeviceId;
    std::string ToDeviceId;
    int LinkQuality = -1;       // 0-255 (Zigbee LQI: over 170 strong, under 85 weak); -1 none given
    SmartHomeLinkRelation Relation = SmartHomeLinkRelation::Neighbour;
};

struct SmartHomeDeviceParameter {
    int Number = 0;
    std::string Name;           // the device's own name for it; may be empty
    std::string Info;           // its help text; may be empty
    bool HasValue = false;      // the device said what it is set to
    int64_t Value = 0;
    bool HasRange = false;      // the device said its range and default
    int64_t Min = 0, Max = 0, Default = 0;
    bool ReadOnly = false;
};

// The presence hook (SmartHomeAPI::StartPresenceHook) as it stands.
struct SmartHomePresenceHookStatus {
    bool Running = false;
    int Port = 0;                        // listening on; 0 when not
    std::vector<std::string> Addresses;  // this computer's IPv4 addresses, for the phone's URL
    int64_t LastRequestAt = 0;           // seconds since the epoch; 0 none since it started
    int LastStatus = 0;                  // the HTTP status it got: 200, 401 ...
    std::string LastResult;              // what came of it: "Anna: home", "the token is missing or wrong"
    int64_t Requests = 0;                // since it started
};

// Whether one person is home, as SetPersonPresence or SetPersonLocation
// last reported it.
struct SmartHomePresence {
    std::string Person;
    bool AtHome = false;
    int64_t Since = 0;          // seconds since the epoch: when it last changed
    bool HasPosition = false;   // a position was reported (kept in memory only)
    double Latitude = 0.0, Longitude = 0.0;
    double DistanceMeters = -1; // from the home; -1 without a position or a home location
};

// One line of the home's event log: an automation ran, a scene was
// activated, a device joined, left, went offline or came back, someone
// arrived or left.
struct SmartHomeEvent {
    int64_t Time = 0;           // seconds since the epoch
    std::string Kind;           // "automation", "scene", "device", "presence", "error"
    std::string DeviceId;       // empty when it is about the home
    std::string SubjectId;      // the automation or scene, or the person
    std::string Text;
};

// ===== CALLBACK TYPES =====

using OnDeviceDiscover = std::function<void(const SmartHomeDeviceInfo&)>;
using OnDeviceStateChange = std::function<void(const std::string& deviceId, SmartHomeDeviceState state)>;
using OnDeviceUpdate = std::function<void(const std::string& deviceId)>;
using OnNetworkChange = std::function<void(const SmartHomeNetworkInfo&)>;
using OnPairingProgress = std::function<void(int progress, const std::string& status)>;
using OnPairingComplete = std::function<void(bool success, const SmartHomeDeviceInfo& device)>;
using OnSensorRead = std::function<void(const std::string& deviceId, const SmartHomeSensorReading&)>;
using OnAutomationTrigger = std::function<void(const std::string& automationId)>;
using OnSmartHomeError = std::function<void(int code, const std::string& message)>;
using OnAutomationNotify = std::function<void(const std::string& automationId, const std::string& message)>;
using OnSmartHomeEvent = std::function<void(const SmartHomeEvent& event)>;
using OnHomeChange = std::function<void()>;   // the rooms changed

// A question a backend asks while it adds a device, answered with
// SmartHomeAPI::ProvidePairingInput. One kind so far: "zwave-s2-pin", the
// five-digit PIN of a Z-Wave device joining with S2 Authenticated or Access
// Control security (a lock, an alarm keypad) - the first group of the key
// printed on the device or its box. Detail is the rest of that key, for the
// person to check against the label. While no listener takes PairingInput the
// backend is answered no at once: the device joins without that security.
struct SmartHomePairingInput {
    SmartHomeProtocolType Protocol = SmartHomeProtocolType::Unknown;
    std::string Kind;
    std::string DeviceId;
    std::string Detail;
    int TimeoutSeconds = 0;   // how long the backend waits for the answer
};
using OnPairingInput = std::function<void(const SmartHomePairingInput& request)>;

// Several parts of a program can listen to the module at once - the
// application's window, a dashboard widget, a pairing wizard - each with a
// listener of its own: fill in the notifications it wants, leave the rest
// empty. AddListener returns the id RemoveListener takes. The SetOn*
// setters below are one more slot of their own, as before.
struct SmartHomeListener {
    OnDeviceDiscover DeviceDiscover;
    OnDeviceStateChange DeviceStateChange;
    OnDeviceUpdate DeviceUpdate;
    OnNetworkChange NetworkChange;
    OnPairingProgress PairingProgress;
    OnPairingComplete PairingComplete;
    OnSensorRead SensorRead;
    OnAutomationTrigger AutomationTrigger;
    OnSmartHomeError Error;
    OnAutomationNotify AutomationNotify;
    OnSmartHomeEvent Event;
    OnHomeChange HomeChange;
    OnPairingInput PairingInput;
};
using SmartHomeListenerId = uint64_t;

// ===== MAIN API CLASS =====

class SmartHomeAPI {
public:
    // Singleton access
    static SmartHomeAPI& Instance();
    
    // ===== INITIALIZATION =====
    bool Initialize();
    void Shutdown();
    bool IsInitialized() const;
    
    // ===== PROTOCOL BACKENDS =====
    // A protocol type is only usable once a backend is registered for it.
    // Initialize() registers every backend compiled into this build, so the
    // common case needs none of these; they are for supplying a backend of
    // your own, or replacing a built-in one. The backend is taken by
    // shared_ptr to an incomplete type on purpose: applications that only
    // drive devices never need to see ISmartHomeProtocol.
    bool RegisterProtocol(SmartHomeProtocolType protocol,
                          std::shared_ptr<ISmartHomeProtocol> backend);
    bool UnregisterProtocol(SmartHomeProtocolType protocol);
    bool HasProtocolBackend(SmartHomeProtocolType protocol) const;

    // ===== PROTOCOL MANAGEMENT =====
    bool EnableProtocol(SmartHomeProtocolType protocol);
    bool DisableProtocol(SmartHomeProtocolType protocol);
    bool IsProtocolEnabled(SmartHomeProtocolType protocol) const;
    bool IsProtocolAvailable(SmartHomeProtocolType protocol) const;
    std::vector<SmartHomeProtocolType> GetEnabledProtocols() const;
    std::vector<SmartHomeProtocolType> GetAvailableProtocols() const;
    // The adapters a protocol can use (the gateways a KNX search found, and
    // the one in use) and the one to use: for KNX an IP gateway a search
    // does not find, as "192.168.1.20" or "192.168.1.20:3671", kept for the
    // next start. The protocol is started when it was not.
    std::vector<std::string> GetProtocolAdapters(SmartHomeProtocolType protocol) const;
    bool SelectProtocolAdapter(SmartHomeProtocolType protocol, const std::string& adapter);
    // Reads an installation's setup from a file the protocol knows - for
    // KNX the group addresses ETS exports (.csv, .xml) or a project without
    // a password (.knxproj) - and starts the protocol when it was not. The
    // devices it makes join the home. False, with the reason in error (in
    // English: it comes from the protocol), when nothing could be read.
    bool ImportProtocolSetup(SmartHomeProtocolType protocol, const std::string& path,
                             std::string* error = nullptr);
    
    // ===== DEVICE DISCOVERY =====
    bool StartDiscovery(SmartHomeProtocolType protocol = SmartHomeProtocolType::Unknown);
    void StopDiscovery();
    bool IsDiscovering() const;
    std::vector<SmartHomeDeviceInfo> GetDiscoveredDevices() const;
    
    // ===== DEVICE MANAGEMENT =====
    std::vector<SmartHomeDeviceInfo> GetDevices() const;
    std::vector<SmartHomeDeviceInfo> GetDevicesByCategory(SmartHomeDeviceCategory category) const;
    std::vector<SmartHomeDeviceInfo> GetDevicesByProtocol(SmartHomeProtocolType protocol) const;
    SmartHomeDeviceInfo GetDevice(const std::string& deviceId) const;
    bool RemoveDevice(const std::string& deviceId);
    bool RenameDevice(const std::string& deviceId, const std::string& newName);
    
    // ===== PAIRING =====
    bool StartPairing(SmartHomeProtocolType protocol, int timeoutSeconds = 60);
    void StopPairing();
    bool IsPairing() const;
    bool CommissionDevice(const std::string& setupCode);  // Matter QR/numeric code
    // The answer to the last PairingInput request; empty refuses it, which
    // adds the device without the security that needed it, or not at all.
    bool ProvidePairingInput(const std::string& value);
    
    // ===== DEVICE CONTROL =====
    // Commands are queued and sent in order on the module's worker thread;
    // these return once queued.
    bool SendCommand(const SmartHomeCommand& command);
    // Waits until every command queued so far has been sent (true), or
    // `timeoutMs` passes (false). For a command-line tool that exits after
    // a command, and for tests.
    bool WaitForCommands(int timeoutMs = 5000);
    bool SetLightState(const std::string& deviceId, const SmartHomeLightState& state);
    bool SetThermostatTarget(const std::string& deviceId, float temperature);
    bool SetThermostatMode(const std::string& deviceId, const std::string& mode);
    // "auto", "low", "medium", "high", "on" or "off"; a backend may know more
    // (Z-Wave "circulation", Zigbee "smart"). Sent as "setFanMode".
    bool SetThermostatFanMode(const std::string& deviceId, const std::string& mode);
    bool SetLockState(const std::string& deviceId, bool locked);
    bool SetSwitchState(const std::string& deviceId, bool on);
    bool SetBlindPosition(const std::string& deviceId, uint8_t position);  // 0-100
    
    // ===== STATE QUERIES =====
    SmartHomeLightState GetLightState(const std::string& deviceId) const;
    SmartHomeThermostatState GetThermostatState(const std::string& deviceId) const;
    SmartHomeLockState GetLockState(const std::string& deviceId) const;
    bool GetSwitchState(const std::string& deviceId) const;
    SmartHomeSensorReading GetSensorReading(const std::string& deviceId) const;
    uint8_t GetBlindPosition(const std::string& deviceId) const;   // 0 closed - 100 open
    // Whether the device has reported this reading yet ("temperature",
    // "target", "humidity", "position", "tilt", "value"): until it has, the
    // getters above answer 0, which is no reading - show "-" instead. False
    // for a device the home does not have.
    bool HasReading(const std::string& deviceId, const std::string& attribute) const;
    int GetBatteryLevel(const std::string& deviceId) const;        // 0-100, -1 on mains
    float GetPowerUsage(const std::string& deviceId) const;        // watts now, 0 if unmetered
    float GetEnergyUsage(const std::string& deviceId) const;       // kWh since metering began
    // Recorded readings, oldest first; times in milliseconds since the
    // epoch, as SmartHomeSensorReading::Timestamp. Recorded while a store is
    // open, when a value moves past its deadband (a tenth of a degree, a
    // percent of humidity, a watt) and at least every 15 minutes; a
    // thermostat records its room temperature, a metered plug its power.
    std::vector<SmartHomeSensorReading> GetSensorHistory(const std::string& deviceId, 
                                                          uint64_t startTime, 
                                                          uint64_t endTime) const;
    
    // ===== SCENES =====
    bool CreateScene(const SmartHomeScene& scene);
    bool UpdateScene(const SmartHomeScene& scene);
    bool DeleteScene(const std::string& sceneId);
    bool ActivateScene(const std::string& sceneId);
    std::vector<SmartHomeScene> GetScenes() const;
    SmartHomeScene GetScene(const std::string& sceneId) const;
    
    // ===== AUTOMATIONS =====
    bool CreateAutomation(const SmartHomeAutomation& automation);
    bool UpdateAutomation(const SmartHomeAutomation& automation);
    bool DeleteAutomation(const std::string& automationId);
    bool EnableAutomation(const std::string& automationId, bool enable);
    std::vector<SmartHomeAutomation> GetAutomations() const;
    SmartHomeAutomation GetAutomation(const std::string& automationId) const;
    
    // Runs an automation's actions now, whatever its trigger and conditions.
    bool RunAutomation(const std::string& automationId);

    // ===== THE STORE (smarthome.db) =====
    // The home's own database: scenes, automations, the names and rooms the
    // person gave devices, the event log, sensor history and settings. Open
    // it once after Initialize(); what it holds replaces the scenes and
    // automations in memory, and every change afterwards is written through.
    // ":memory:" opens one that lasts until CloseStore (tests). Without a
    // store everything works but nothing survives a restart and
    // GetSensorHistory has nothing to answer with.
    bool OpenStore(const std::string& path);
    void CloseStore();
    bool IsStoreOpen() const;
    std::string GetStoreError() const;           // why the last store call failed
    // A consistent copy of the open store at `path` (a backup); the file
    // must not exist yet.
    bool ExportStore(const std::string& path) const;

    // ===== THE HOME =====
    // The rooms, by SortOrder. A room's devices are the ones whose
    // SmartHomeDeviceInfo::RoomId is its id.
    std::vector<SmartHomeRoom> GetRooms() const;
    SmartHomeRoom GetRoom(const std::string& roomId) const;   // RoomId empty when there is none
    // A new room; false when its name is empty or another room has it (not
    // minding case). `createdId`, when given, receives the id it got.
    bool CreateRoom(const SmartHomeRoom& room, std::string* createdId = nullptr);
    // Renames, re-icons or reorders a room; its devices follow a new name.
    bool UpdateRoom(const SmartHomeRoom& room);
    // Removes a room. Its devices are then in no room - the backend's room
    // for them no longer applies either - until they are put in another.
    bool DeleteRoom(const std::string& roomId);
    // Puts a device in a room; "" takes it out of every room.
    bool AssignDeviceToRoom(const std::string& deviceId, const std::string& roomId);
    std::string GetDeviceRoom(const std::string& deviceId) const;   // its RoomId
    // The same by name, for callers that have one: the room with that name,
    // made when there is none yet. Empty puts the device back where the
    // backend has it.
    bool SetDeviceRoom(const std::string& deviceId, const std::string& room);
    // Where the home is, for sunrise and sunset triggers (degrees, east and
    // north positive). Kept in the store.
    bool SetHomeLocation(double latitude, double longitude);
    bool GetHomeLocation(double& latitude, double& longitude) const;
    // Today's sunrise and sunset at the home's location, in seconds since
    // the epoch; false without a location, or in a polar day or night.
    bool GetSunTimes(int64_t& sunrise, int64_t& sunset) const;

    // ===== PRESENCE =====
    // Who is home, for location triggers and presence conditions. A phone
    // app, a geofence service or a button by the door says that someone
    // arrived or left, or reports where they are. A person's first report
    // only says where they are; arriving and leaving are the changes after
    // it. The store keeps who is home, never a position.
    bool SetPersonPresence(const std::string& person, bool atHome);
    // From a position (degrees): home within the home radius of
    // SetHomeLocation; someone home already is away only past the radius
    // plus 50 m, so a position wavering at the edge does not flap. False
    // without a home location.
    bool SetPersonLocation(const std::string& person, double latitude, double longitude);
    bool RemovePerson(const std::string& person);   // stops following them; not a departure
    std::vector<SmartHomePresence> GetPresence() const;   // by name
    bool IsAnyoneHome() const;
    // The geofence around the home, in metres (default 100; 10 to 100000).
    // Kept in the store.
    bool SetHomeRadius(double meters);
    // Where a phone reports: a small HTTP listener on every interface of
    // this computer. A shortcut opens
    //   http://<address>:<port>/presence?person=Anna&state=home&token=<token>
    // (state=away, or lat= and lon= for a position); OwnTracks, in HTTP mode,
    // posts to http://<address>:<port>/owntracks with the person as the user
    // name and the token as the password. The token - at least 16
    // characters, NewPresenceToken makes one - is required on every request.
    // Plain HTTP: for the home network, not the open internet. Port 0 lets
    // the system pick one. The port, the token and that it is on are kept in
    // the store (GetPresenceHookSettings), for the application to start it
    // again next time; the module never starts it by itself.
    bool StartPresenceHook(int port, const std::string& token, std::string* error = nullptr);
    void StopPresenceHook();
    SmartHomePresenceHookStatus GetPresenceHookStatus() const;
    // As kept in the store; false when nothing is kept.
    bool GetPresenceHookSettings(int& port, std::string& token, bool& on) const;
    // 32 hexadecimal characters from the system's random source.
    static std::string NewPresenceToken();
    double GetHomeRadius() const;

    // ===== BINDINGS =====
    // Lets one device control another directly, with no hub between them: a
    // switch then switches the light even while this program is not
    // running. Both on one backend that can (Matter, Zigbee). On Matter the
    // light's access list gets an entry for the switch first, then the
    // switch's binding list the light; the clusters bound are the ones the
    // source sends that the target has (On/Off, level, colour, covering,
    // lock, thermostat, fan, scenes). These talk to the devices: call them
    // off the UI thread.
    bool BindDevices(const std::string& sourceId, const std::string& targetId);
    bool UnbindDevices(const std::string& sourceId, const std::string& targetId);
    std::vector<std::string> GetBindings(const std::string& deviceId) const;   // the targets

    // ===== SHARED DEVICES =====
    // The apps and hubs a device is shared with, this one included (Matter:
    // its fabrics; for a device behind a bridge, the bridge's). Reads the
    // device: off the UI thread.
    std::vector<SmartHomeDeviceController> GetDeviceControllers(const std::string& deviceId);
    // Takes a device away from another app: that app loses it. This app's
    // own is refused - that is RemoveDevice.
    bool RemoveDeviceController(const std::string& deviceId, int index);

    // ===== DEVICE SETTINGS =====
    // A device's own settings, for one whose SmartHomeDeviceInfo::Capabilities
    // has "settings" (Z-Wave configuration parameters). Get answers with what
    // is known so far, by number. Refresh asks the device - for every
    // setting it lists itself, or with `number` for that one (an older
    // device lists none: its manual does) - and the answers arrive as
    // device updates; a sleeping device is asked at its next wake-up. Set
    // writes one and reads it back. Values are whole numbers in the
    // device's own units.
    std::vector<SmartHomeDeviceParameter> GetDeviceParameters(const std::string& deviceId) const;
    bool RefreshDeviceParameters(const std::string& deviceId, int number = 0);
    bool SetDeviceParameter(const std::string& deviceId, int number, int64_t value);
    // A Refresh of every setting is under way, or waits for the device to
    // wake up.
    bool IsReadingDeviceParameters(const std::string& deviceId) const;

    // ===== FAILED DEVICES =====
    // A device its network has given up on (Z-Wave: a failed node - it
    // stopped answering, its battery died, it broke).
    bool IsDeviceFailed(const std::string& deviceId) const;
    // Puts a new device in a failed one's place: it takes the failed one's
    // id, so its name, room, scenes and automations carry over. True once
    // the backend waits for the new device (press its inclusion button);
    // it then joins as a paired device does (OnPairingComplete). Talks to
    // the controller: off the UI thread.
    bool ReplaceFailedDevice(const std::string& deviceId);

    // ===== RADIO LINKS =====
    // The mesh as its routers last told it (RefreshRadioLinks): who hears
    // whom, and how well. Empty until read, and for a radio that keeps no
    // such tables (Z-Wave, KNX, Matter over Wi-Fi).
    std::vector<SmartHomeRadioLink> GetRadioLinks() const;
    // Asks the routers of every mesh radio for their tables again. Talks to
    // each router and waits for its answer (seconds on a big network): off
    // the UI thread. False when no radio could read any.
    bool RefreshRadioLinks();

    // ===== EVENT LOG =====
    // Newest first; `since` in seconds since the epoch. From the store when
    // one is open, else from the last thousand events in memory.
    std::vector<SmartHomeEvent> GetEventLog(int64_t since = 0, size_t limit = 200) const;

    // ===== NETWORK INFO =====
    std::vector<SmartHomeNetworkInfo> GetNetworks() const;
    SmartHomeNetworkInfo GetNetwork(SmartHomeProtocolType protocol) const;
    
    // ===== CALLBACKS =====
    void SetOnDeviceDiscover(OnDeviceDiscover callback);
    void SetOnDeviceStateChange(OnDeviceStateChange callback);
    void SetOnDeviceUpdate(OnDeviceUpdate callback);
    void SetOnNetworkChange(OnNetworkChange callback);
    void SetOnPairingProgress(OnPairingProgress callback);
    void SetOnPairingComplete(OnPairingComplete callback);
    void SetOnSensorRead(OnSensorRead callback);
    void SetOnAutomationTrigger(OnAutomationTrigger callback);
    void SetOnSmartHomeError(OnSmartHomeError callback);
    void SetOnPairingInput(OnPairingInput callback);
    void SetOnAutomationNotify(OnAutomationNotify callback);
    void SetOnEvent(OnSmartHomeEvent callback);
    // The rooms changed: one added, renamed, reordered or removed. Called on
    // whichever thread made the change, with no lock held.
    void SetOnHomeChange(OnHomeChange callback);

    // Listeners, alongside the SetOn* slot: every notification goes to the
    // slot and then to each listener that fills it in, on the thread that
    // caused it, with no module lock held. RemoveListener returns once no
    // call of that listener is still running on another thread - so a
    // widget can remove itself in its destructor - except when called from
    // inside a notification, where it only stops later calls.
    SmartHomeListenerId AddListener(SmartHomeListener listener);
    void RemoveListener(SmartHomeListenerId id);
    
private:
    SmartHomeAPI();
    ~SmartHomeAPI();
    SmartHomeAPI(const SmartHomeAPI&) = delete;
    SmartHomeAPI& operator=(const SmartHomeAPI&) = delete;
    
    class Impl;
    std::unique_ptr<Impl> pImpl;
};

// ===== PROTOCOL BACKEND REGISTRATION =====

// Registers a factory for a protocol backend. EnableProtocol() uses it to
// build a backend on demand for any type that has no backend registered yet.
using SmartHomeProtocolFactory =
    std::function<std::shared_ptr<ISmartHomeProtocol>()>;
void RegisterProtocolFactory(SmartHomeProtocolType type,
                             SmartHomeProtocolFactory factory);
void UnregisterProtocolFactory(SmartHomeProtocolType type);
// Whether a factory is registered for the type: the build carries that
// backend, whether or not EnableProtocol has built one yet (an application
// started on its demo home never does). HasProtocolBackend says the latter.
bool HasProtocolFactory(SmartHomeProtocolType type);

// Registers a factory for every backend compiled into this build. Called by
// SmartHomeAPI::Initialize(); safe to call again. Returns how many were
// registered — zero is normal in a build with no protocol backends enabled.
int RegisterBuiltinProtocols();

// ===== UTILITY FUNCTIONS =====

std::string ProtocolTypeToString(SmartHomeProtocolType type);
SmartHomeProtocolType StringToProtocolType(const std::string& str);
std::string DeviceCategoryToString(SmartHomeDeviceCategory category);
SmartHomeDeviceCategory StringToDeviceCategory(const std::string& str);
std::string DeviceStateToString(SmartHomeDeviceState state);
std::string SensorTypeToString(SmartHomeSensorType type);

// ===== CONVENIENCE MACROS =====

#define SMARTHOME_API UltraCanvas::SmartHome::SmartHomeAPI::Instance()

} // namespace SmartHome
} // namespace UltraCanvas

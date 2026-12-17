// UltraCanvasSmartHomeAdvancedWidgets.h
// Smart Home Advanced UI Widgets
// Version: 2.1.0 - the topology draws the links the routers measured
//                  (GetRadioLinks) with their link quality, and this
//                  computer's adapter; its words can be translated (SetWords)
//          2.0.0 - containers of framework elements: the topology is a node
//                  diagram, the energy history a line chart, the editors,
//                  scheduler list and group control inputs and list views
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasSmartHome.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include <memory>
#include <functional>
#include <vector>
#include <map>

namespace UltraCanvas {
class UltraCanvasNodeDiagram;
class UltraCanvasLineChartElement;
class ChartDataVector;

namespace SmartHome {

namespace Kit { class RowsModel; }

// ============================================================================
// SCENE EDITOR
// ============================================================================

/**
 * @brief Scene editor widget
 *
 * A name, the scene's actions in a list (remove the selected one), a device
 * dropdown and "Add" to add one, Save and Cancel. Save creates the scene or
 * updates it through SmartHomeAPI and reports through onSave.
 */
class SmartHomeSceneEditor : public UltraCanvasContainer {
public:
    SmartHomeSceneEditor(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeSceneEditor(const std::string& identifier, float w, float h)
        : SmartHomeSceneEditor(identifier, -1, -1, w, h) {}
    explicit SmartHomeSceneEditor(const std::string& identifier)
        : SmartHomeSceneEditor(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeSceneEditor();

    /**
     * @brief Create new scene
     */
    void NewScene();

    /**
     * @brief Edit existing scene
     * @param sceneId Scene ID
     */
    void EditScene(const std::string& sceneId);

    /**
     * @brief Get edited scene (with the name as typed)
     */
    SmartHomeScene GetScene() const;

    void SetSceneName(const std::string& name);

    /**
     * @brief Add device action to scene
     */
    void AddAction(const std::string& deviceId, const std::string& action,
                   const std::map<std::string, std::string>& params);

    /**
     * @brief Remove action from scene; an index past the end does nothing
     */
    void RemoveAction(size_t index);

    void SetIcon(const std::string& icon);

    void SetOnSave(std::function<void(const SmartHomeScene&)> callback) { onSave = callback; }
    void SetOnCancel(std::function<void()> callback) { onCancel = callback; }

    UltraCanvasTextInput* GetNameInput() const { return nameInput.get(); }
    UltraCanvasListView* GetActionsList() const { return actionsList.get(); }
    UltraCanvasDropdown* GetDeviceChoice() const { return deviceChoice.get(); }
    UltraCanvasButton* GetAddButton() const { return addButton.get(); }
    UltraCanvasButton* GetRemoveButton() const { return removeButton.get(); }
    UltraCanvasButton* GetSaveButton() const { return saveButton.get(); }
    UltraCanvasButton* GetCancelButton() const { return cancelButton.get(); }

private:
    void Refresh();          // the scene into the elements
    void FillDevices();
    void AddChosenDevice();
    void SaveScene();

    SmartHomeScene scene;
    std::vector<SmartHomeDeviceInfo> availableDevices;

    std::shared_ptr<UltraCanvasLabel> title;
    std::shared_ptr<UltraCanvasTextInput> nameInput;
    std::shared_ptr<Kit::RowsModel> actionsModel;
    std::shared_ptr<UltraCanvasListView> actionsList;
    std::shared_ptr<UltraCanvasDropdown> deviceChoice;
    std::shared_ptr<UltraCanvasButton> addButton;
    std::shared_ptr<UltraCanvasButton> removeButton;
    std::shared_ptr<UltraCanvasButton> saveButton;
    std::shared_ptr<UltraCanvasButton> cancelButton;

    std::function<void(const SmartHomeScene&)> onSave;
    std::function<void()> onCancel;
};

// ============================================================================
// AUTOMATION EDITOR
// ============================================================================

/**
 * @brief Trigger type for automations
 */
enum class AutomationTriggerType {
    DeviceState,    ///< Device state change
    Time,           ///< Scheduled time
    Sunrise,        ///< At sunrise
    Sunset,         ///< At sunset
    Location,       ///< Location-based (geofence)
    Manual          ///< Manual trigger only
};

/**
 * @brief Condition type for automations
 */
enum class AutomationConditionType {
    DeviceState,    ///< Device in specific state
    TimeRange,      ///< Within time range
    DayOfWeek,      ///< Specific days
    SensorValue,    ///< Sensor threshold
    WeatherCondition, ///< Weather-based
    Presence        ///< Someone (Person) or anyone is home or away (Value "home" / "away")
};

/**
 * @brief Automation trigger definition
 */
struct AutomationTrigger {
    AutomationTriggerType Type;
    std::string DeviceId;           ///< For DeviceState trigger
    std::string Attribute;          ///< Attribute to watch
    std::string Value;              ///< Trigger value
    std::string Time;               ///< For Time trigger (HH:MM)
    int SunOffset = 0;              ///< Minutes offset from sun event
    std::string LocationEvent;      ///< For Location: arrive, leave, firstArrive, lastLeave; "" either
    std::string Person;             ///< For Location: whose; "" anyone's
};

/**
 * @brief Automation condition definition
 */
struct AutomationCondition {
    AutomationConditionType Type;
    std::string DeviceId;
    std::string Attribute;
    std::string Operator;           ///< =, !=, <, >, <=, >=
    std::string Value;
    std::string StartTime;          ///< For TimeRange
    std::string EndTime;
    std::vector<int> Days;          ///< For DayOfWeek (0-6)
    std::string Person;             ///< For Presence; "" anyone
};

/**
 * @brief Automation editor widget
 *
 * A name, what starts the automation (WHEN), what must hold (AND IF), what
 * it does (THEN) - each a list - a switch for whether it is enabled, Save
 * and Cancel. The trigger is kept as SmartHomeAutomation's type and JSON
 * config, written with the JSON writer so any value survives.
 */
class SmartHomeAutomationEditor : public UltraCanvasContainer {
public:
    SmartHomeAutomationEditor(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeAutomationEditor(const std::string& identifier, float w, float h)
        : SmartHomeAutomationEditor(identifier, -1, -1, w, h) {}
    explicit SmartHomeAutomationEditor(const std::string& identifier)
        : SmartHomeAutomationEditor(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeAutomationEditor();

    void NewAutomation();
    void EditAutomation(const std::string& automationId);

    /**
     * @brief Get edited automation (with the name as typed)
     */
    SmartHomeAutomation GetAutomation() const;

    void SetName(const std::string& name);
    void AddTrigger(const AutomationTrigger& trigger);
    void AddCondition(const AutomationCondition& condition);
    void AddAction(const SmartHomeCommand& action);

    void SetOnSave(std::function<void(const SmartHomeAutomation&)> callback) { onSave = callback; }
    void SetOnCancel(std::function<void()> callback) { onCancel = callback; }

    UltraCanvasTextInput* GetNameInput() const { return nameInput.get(); }
    UltraCanvasSwitch* GetEnabledSwitch() const { return enabledSwitch.get(); }
    UltraCanvasListView* GetTriggerList() const { return triggerList.get(); }
    UltraCanvasListView* GetConditionList() const { return conditionList.get(); }
    UltraCanvasListView* GetActionList() const { return actionList.get(); }
    UltraCanvasButton* GetSaveButton() const { return saveButton.get(); }
    UltraCanvasButton* GetCancelButton() const { return cancelButton.get(); }

private:
    void Refresh();
    void Save();

    SmartHomeAutomation automation;
    std::vector<AutomationTrigger> triggers;
    std::vector<AutomationCondition> conditions;
    bool syncing = false;

    std::shared_ptr<UltraCanvasLabel> title;
    std::shared_ptr<UltraCanvasTextInput> nameInput;
    std::shared_ptr<Kit::RowsModel> triggerModel;
    std::shared_ptr<UltraCanvasListView> triggerList;
    std::shared_ptr<Kit::RowsModel> conditionModel;
    std::shared_ptr<UltraCanvasListView> conditionList;
    std::shared_ptr<Kit::RowsModel> actionModel;
    std::shared_ptr<UltraCanvasListView> actionList;
    std::shared_ptr<UltraCanvasSwitch> enabledSwitch;
    std::shared_ptr<UltraCanvasButton> saveButton;
    std::shared_ptr<UltraCanvasButton> cancelButton;

    std::function<void(const SmartHomeAutomation&)> onSave;
    std::function<void()> onCancel;
};

// ============================================================================
// NETWORK TOPOLOGY VIEW
// ============================================================================

/**
 * @brief Network node for topology visualization
 *
 * Deliberately NOT called NetworkNode: ISmartHomeProtocol.h already declares a
 * NetworkNode in this same namespace, describing the network rather than the
 * view of it. Two structs of one name in one namespace is a redefinition error
 * the moment a translation unit includes both headers — which is exactly what
 * wiring this widget to a protocol backend does. This one carries view state
 * (position, selection), so it is the one that got renamed.
 */
struct TopologyViewNode {
    std::string DeviceId;
    std::string Name;
    SmartHomeProtocolType Protocol = SmartHomeProtocolType::Unknown;
    SmartHomeDeviceState State = SmartHomeDeviceState::Unknown;
    int SignalStrength = 0;     ///< RSSI or LQI of its link to its parent; 0 none
    float X = 0, Y = 0;         ///< Position in view
    bool IsRouter = false;      ///< Router/coordinator role
    bool IsSelected = false;
    bool IsAdapter = false;     ///< This computer's own radio (the coordinator), "adapter:<radio>"
};

/**
 * @brief Network link for topology visualization
 *
 * Measured links are the routers' own neighbour tables
 * (SmartHomeAPI::GetRadioLinks); the others are a guess - each device tied
 * to a router of its radio - for a radio that keeps no tables.
 */
struct NetworkLink {
    std::string SourceId;       ///< the parent, for a parent link
    std::string TargetId;
    int LinkQuality = -1;       ///< LQI 0-255 when measured (the weaker way of the two); -1 none
    bool IsActive = true;
    bool Measured = false;      ///< from a router's table, not guessed
    bool Parent = true;         ///< Source is Target's parent (the layouts follow these); false: two routers that hear each other
};

/**
 * @brief The words the topology shows, in the host's language
 *
 * English by default. A host with its own translations fills them in and
 * hands them to SmartHomeNetworkTopology::SetWords.
 */
struct SmartHomeNetworkTopologyWords {
    std::string force = "Force", radial = "Radial", tree = "Tree";
    std::string allRadios = "All radios";
    std::string router = "Router";
    std::string noRoom = "No room";
    std::string thisComputer = "This computer";
    std::string adapter = "{0} adapter";            ///< {0}: the radio, "Zigbee"
    std::string strongLink = "Strong link", fairLink = "Fair link", weakLink = "Weak link";
    std::string notMeasured = "Not measured";
    std::string noDevices = "No devices to map";
    /// "Link quality {0} of 255"
    std::string linkQuality = "Link quality {0} of 255";
    /// The line under the map: devices shown, links drawn, of them measured.
    std::function<std::string(int devices, int links, int measured)> summary;
    /// A device's state ("Offline") when it is not online; DeviceStateToString when unset.
    std::function<std::string(SmartHomeDeviceState)> state;
};

/**
 * @brief Network topology visualization widget
 * 
 * Displays smart home network as interactive graph showing
 * devices, connections, and signal quality.
 */
class SmartHomeNetworkTopology : public UltraCanvasContainer {
public:
    SmartHomeNetworkTopology(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeNetworkTopology(const std::string& identifier, float w, float h)
        : SmartHomeNetworkTopology(identifier, -1, -1, w, h) {}
    explicit SmartHomeNetworkTopology(const std::string& identifier)
        : SmartHomeNetworkTopology(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeNetworkTopology();

    /**
     * @brief Reload the devices and draw the network again
     */
    void RefreshTopology();

    /**
     * @brief Show one protocol's devices only (Unknown = all)
     */
    void SetProtocolFilter(SmartHomeProtocolType protocol);

    /**
     * @brief "force", "radial" (routers in the middle) or "tree" (routers on top)
     */
    void SetLayout(const std::string& algorithm);

    /**
     * @brief Reload on an application timer every intervalMs (at least 250)
     */
    void SetAutoRefresh(bool enable, int intervalMs = 5000);

    /**
     * @brief The words shown, in the host's language (English by default)
     */
    void SetWords(const SmartHomeNetworkTopologyWords& words);

    /**
     * @brief Whether the map shows any link a router measured
     */
    bool HasMeasuredLinks() const;

    /**
     * @brief Whether a node is this computer's own radio adapter, not a device
     */
    static bool IsAdapterNode(const std::string& nodeId) { return nodeId.rfind("adapter:", 0) == 0; }

    std::string GetSelectedNode() const { return selectedNodeId; }

    void SetOnNodeSelected(std::function<void(const std::string&)> callback) {
        onNodeSelected = callback;
    }
    // A double-click on a device: the host opens it.
    void SetOnNodeActivated(std::function<void(const std::string&)> callback) {
        onNodeActivated = callback;
    }

    const std::vector<TopologyViewNode>& GetNodes() const { return nodes; }
    const std::vector<NetworkLink>& GetLinks() const { return links; }
    UltraCanvasNodeDiagram* GetDiagram() const { return diagram.get(); }
    UltraCanvasSegmentedControl* GetLayoutSelector() const { return layoutSelector.get(); }
    UltraCanvasDropdown* GetProtocolChoice() const { return protocolChoice.get(); }

    // Fits the diagram to its size the first time it is drawn after a
    // refresh: laid out while hidden, it had no size to fit.
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

private:
    void LoadNetworkData();
    void FillDiagram();
    void FillProtocolChoice();
    void ShowSelection();

    Color GetProtocolColor(SmartHomeProtocolType protocol) const;
    Color GetSignalColor(int signal) const;

    void LoadGuessedLinks(const std::vector<SmartHomeDeviceInfo>& devices,
                          const std::vector<SmartHomeProtocolType>& measured);
    void PlaceTree(double kLeafW, double kLeafH, double kHubW, double kHubH, double kGapX, double kGapY);
    std::string Words(const std::string& pattern, const std::string& arg) const;

    std::vector<TopologyViewNode> nodes;
    std::vector<NetworkLink> links;
    SmartHomeNetworkTopologyWords words;

    SmartHomeProtocolType protocolFilter = SmartHomeProtocolType::Unknown;
    std::vector<SmartHomeProtocolType> protocolChoices;   // by dropdown index; [0] = all
    std::string layoutAlgorithm = "force";
    std::string selectedNodeId;
    bool syncing = false;
    bool needsFit = false;
    uint32_t refreshTimer = 0;

    std::shared_ptr<UltraCanvasSegmentedControl> layoutSelector;
    std::shared_ptr<UltraCanvasDropdown> protocolChoice;
    std::shared_ptr<UltraCanvasNodeDiagram> diagram;
    std::shared_ptr<UltraCanvasLabel> summary;

    std::function<void(const std::string&)> onNodeSelected;
    std::function<void(const std::string&)> onNodeActivated;
};

// ============================================================================
// ENERGY MONITOR
// ============================================================================

/**
 * @brief Energy reading data point
 */
struct EnergyReading {
    uint64_t Timestamp;
    float Power;            ///< Watts
    float Voltage;          ///< Volts
    float Current;          ///< Amps
    float Energy;           ///< kWh cumulative
};

/**
 * @brief Energy statistics
 */
struct EnergyStats {
    float TotalEnergyToday;     ///< kWh today
    float TotalEnergyMonth;     ///< kWh this month
    float AveragePower;         ///< Average watts
    float PeakPower;            ///< Peak watts
    float EstimatedCost;        ///< Estimated cost
};

/**
 * @brief Energy monitoring widget
 * 
 * Displays power consumption and energy usage with charts
 * and statistics.
 */
class SmartHomeEnergyMonitor : public UltraCanvasContainer {
public:
    SmartHomeEnergyMonitor(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeEnergyMonitor(const std::string& identifier, float w, float h)
        : SmartHomeEnergyMonitor(identifier, -1, -1, w, h) {}
    explicit SmartHomeEnergyMonitor(const std::string& identifier)
        : SmartHomeEnergyMonitor(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeEnergyMonitor();

    /**
     * @brief The meter shown (empty = the whole home); clears the readings
     */
    void SetDevice(const std::string& deviceId);

    /**
     * @brief Hours of readings the chart shows (at least 1)
     */
    void SetTimeRange(int hours);

    void SetCostRate(float costPerKwh, const std::string& currency = "$");

    void AddReading(const EnergyReading& reading);

    EnergyStats GetStats() const { return stats; }

    UltraCanvasSegmentedControl* GetModeSelector() const { return modeSelector.get(); }
    UltraCanvasLineChartElement* GetChart() const { return chart.get(); }

private:
    void CalculateStats();
    void Refresh();

    std::string deviceId;
    std::vector<EnergyReading> readings;
    EnergyStats stats{};

    int timeRangeHours = 24;
    float costPerKwh = 0.12f;
    std::string currency = "$";

    int chartMode = 0;  // 0=power, 1=energy, 2=cost

    std::shared_ptr<UltraCanvasLabel> powerLabel;
    std::shared_ptr<UltraCanvasLabel> sourceLabel;
    std::shared_ptr<UltraCanvasSegmentedControl> modeSelector;
    std::shared_ptr<ChartDataVector> chartData;
    std::shared_ptr<UltraCanvasLineChartElement> chart;
    std::vector<std::shared_ptr<UltraCanvasLabel>> statValues;   // today, average, peak, cost
};

// ============================================================================
// SCHEDULER
// ============================================================================

/**
 * @brief Scheduled event
 */
struct ScheduledEvent {
    std::string EventId;
    std::string Name;
    std::string DeviceId;           ///< Device or scene ID
    bool IsScene;                   ///< True if scene, false if device
    std::string Action;
    std::map<std::string, std::string> Params;
    std::string Time;               ///< HH:MM
    std::vector<int> Days;          ///< Days of week (0=Sun, 6=Sat)
    bool Enabled;
    uint64_t NextRun;               ///< Next scheduled run timestamp
};

/**
 * @brief Schedule editor/viewer widget
 * 
 * Calendar-style view for managing scheduled events.
 */
class SmartHomeSchedulerGrid;

class SmartHomeScheduler : public UltraCanvasContainer {
public:
    SmartHomeScheduler(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeScheduler(const std::string& identifier, float w, float h)
        : SmartHomeScheduler(identifier, -1, -1, w, h) {}
    explicit SmartHomeScheduler(const std::string& identifier)
        : SmartHomeScheduler(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeScheduler();

    void RefreshSchedule();

    /**
     * @brief Add an event; the same EventId again is an edit
     */
    void AddEvent(const ScheduledEvent& event);

    void RemoveEvent(const std::string& eventId);

    void ToggleEvent(const std::string& eventId);

    /**
     * @brief "day", "week" or "list"; anything else is ignored
     */
    void SetViewMode(const std::string& mode);
    const std::string& GetViewMode() const { return viewMode; }

    const std::vector<ScheduledEvent>& GetEvents() const { return events; }
    const std::string& GetSelectedEvent() const { return selectedEventId; }

    void SetOnEventSelected(std::function<void(const std::string&)> callback) {
        onEventSelected = callback;
    }
    // A press on an empty slot of the day or week grid: "HH:00" and the day (0 = Sunday).
    void SetOnEventCreate(std::function<void(const std::string&, int)> callback) {
        onEventCreate = callback;
    }

    UltraCanvasSegmentedControl* GetViewSelector() const { return viewSelector.get(); }
    UltraCanvasSegmentedControl* GetDaySelector() const { return daySelector.get(); }
    UltraCanvasListView* GetEventList() const { return eventList.get(); }
    UltraCanvasButton* GetToggleButton() const { return toggleButton.get(); }
    UltraCanvasButton* GetRemoveButton() const { return removeButton.get(); }

private:
    friend class SmartHomeSchedulerGrid;
    void Refresh();
    void Select(const std::string& eventId);

    std::vector<ScheduledEvent> events;
    std::string viewMode = "week";

    int selectedDay = 0;        ///< 0-6, the day the day view shows
    std::string selectedEventId;
    bool syncing = false;

    std::shared_ptr<UltraCanvasSegmentedControl> viewSelector;
    std::shared_ptr<UltraCanvasSegmentedControl> daySelector;
    std::shared_ptr<SmartHomeSchedulerGrid> grid;
    std::shared_ptr<Kit::RowsModel> eventModel;
    std::shared_ptr<UltraCanvasListView> eventList;
    std::shared_ptr<UltraCanvasButton> toggleButton;
    std::shared_ptr<UltraCanvasButton> removeButton;

    std::function<void(const std::string&)> onEventSelected;
    std::function<void(const std::string&, int)> onEventCreate;
};

// ============================================================================
// GROUP CONTROL
// ============================================================================

/**
 * @brief Device group for batch control
 */
struct DeviceGroup {
    std::string GroupId;
    std::string Name;
    std::string Icon;
    std::vector<std::string> DeviceIds;
    SmartHomeDeviceCategory PrimaryCategory;
};

/**
 * @brief Group control widget
 * 
 * Controls multiple devices simultaneously as a group.
 */
class SmartHomeGroupControl : public UltraCanvasContainer {
public:
    SmartHomeGroupControl(const std::string& identifier, float x, float y, float w, float h);
    SmartHomeGroupControl(const std::string& identifier, float w, float h)
        : SmartHomeGroupControl(identifier, -1, -1, w, h) {}
    explicit SmartHomeGroupControl(const std::string& identifier)
        : SmartHomeGroupControl(identifier, -1, -1, -1, -1) {}
    virtual ~SmartHomeGroupControl();

    void SetGroup(const std::string& groupId);

    void CreateGroup(const std::string& name, const std::vector<std::string>& deviceIds);

    /**
     * @brief Add a device; one already in the group is not added twice
     */
    void AddDevice(const std::string& deviceId);

    void RemoveDevice(const std::string& deviceId);

    void AllOn();

    void AllOff();

    /**
     * @brief Brightness 0-100 for every device in the group
     */
    void SetGroupBrightness(uint8_t brightness);

    void SetGroupColorTemp(uint16_t colorTemp);

    const DeviceGroup& GetGroup() const { return group; }

    void SetOnGroupChanged(std::function<void(const DeviceGroup&)> callback) {
        onGroupChanged = callback;
    }

    UltraCanvasButton* GetAllOnButton() const { return allOnButton.get(); }
    UltraCanvasButton* GetAllOffButton() const { return allOffButton.get(); }
    UltraCanvasSlider* GetBrightnessSlider() const { return brightness.get(); }
    UltraCanvasSlider* GetColorTempSlider() const { return colorTemp.get(); }
    UltraCanvasListView* GetDeviceList() const { return deviceList.get(); }
    UltraCanvasDropdown* GetDeviceChoice() const { return deviceChoice.get(); }
    UltraCanvasButton* GetAddButton() const { return addButton.get(); }
    UltraCanvasButton* GetRemoveButton() const { return removeButton.get(); }

private:
    void UpdateGroupState();
    void FillDeviceChoice();
    void SendGroupCommand(const std::string& command,
                         const std::map<std::string, std::string>& params);

    DeviceGroup group;
    std::vector<SmartHomeDeviceInfo> devices;
    std::vector<SmartHomeDeviceInfo> candidates;   // the dropdown's devices, by index

    uint8_t masterBrightness = 100;
    uint16_t masterColorTemp = 4000;
    bool masterOn = false;
    bool syncing = false;

    std::shared_ptr<UltraCanvasLabel> title;
    std::shared_ptr<UltraCanvasLabel> countLabel;
    std::shared_ptr<UltraCanvasButton> allOnButton;
    std::shared_ptr<UltraCanvasButton> allOffButton;
    std::shared_ptr<UltraCanvasLabel> brightnessValue;
    std::shared_ptr<UltraCanvasSlider> brightness;
    std::shared_ptr<UltraCanvasLabel> colorTempValue;
    std::shared_ptr<UltraCanvasSlider> colorTemp;
    std::shared_ptr<Kit::RowsModel> deviceModel;
    std::shared_ptr<UltraCanvasListView> deviceList;
    std::shared_ptr<UltraCanvasDropdown> deviceChoice;
    std::shared_ptr<UltraCanvasButton> addButton;
    std::shared_ptr<UltraCanvasButton> removeButton;

    std::function<void(const DeviceGroup&)> onGroupChanged;
};

// ============================================================================
// FACTORY FUNCTIONS
// ============================================================================

std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeSceneEditorElement();
std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeAutomationEditorElement();
std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeNetworkTopologyElement();
std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeEnergyMonitorElement();
std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeSchedulerElement();
std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeGroupControlElement();

} // namespace SmartHome
} // namespace UltraCanvas

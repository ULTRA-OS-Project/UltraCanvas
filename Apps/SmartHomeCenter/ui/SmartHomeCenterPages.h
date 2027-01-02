// Apps/SmartHomeCenter/ui/SmartHomeCenterPages.h
// SmartHome Center's pages beyond Home, Devices, Energy and Activity (which
// the window builds itself): Rooms, a device's own page, Scenes, Settings and
// the first-run guide. Each is a class that builds its container once and
// refreshes it from SmartHomeAPI; the window owns them, shows one at a time
// and tells them when the home changed. What a page needs from the window -
// to open a device, change page, the window for dialogs, the devices as
// described - it asks through PageHost.
//
// Built from framework elements only: containers, labels, buttons, text
// inputs, dropdowns, checkboxes, list views, a line chart.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "SmartHomeCenterModel.h"

#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasStepper.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasLineChartElement;
class ChartDataVector;
}

namespace SmartHomeCenter {

class DeviceControls;
class DeviceSettingsModel;
class RoomDevicesModel;
class SceneActionsModel;

enum class Page { Home, Rooms, Devices, Scenes, Energy, Network, Activity, Settings, Device, FirstRun };

class PageHost {
public:
    virtual ~PageHost() = default;
    virtual void ShowPage(Page page) = 0;
    virtual void OpenDevice(const std::string& deviceId) = 0;
    virtual void GoBack() = 0;                       // to the page before the device's
    virtual void AddDevice() = 0;
    virtual void Note(const std::string& text) = 0;  // a line in Activity
    virtual UltraCanvas::UltraCanvasWindow* DialogParent() = 0;
    virtual const std::vector<DeviceView>& Devices() const = 0;
    virtual const std::string& IconsDir() const = 0;
    virtual bool IsDemoHome() const = 0;
};

// The radios this build carries and what each is doing, one row each:
// on, built in but not started (no adapter), or not in this build.
void FillRadioList(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& list, const std::string& idPrefix);

// ===== ROOMS =====
// The rooms down the left, with how many devices each has; the chosen
// room's devices on the right. Add, rename and delete rooms; move a device to
// another room; double-click one to open it.
class RoomsPage {
public:
    explicit RoomsPage(PageHost& host);
    ~RoomsPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Refresh();        // the rooms or the devices in them changed
    void UpdateStates();   // states changed: the table's words
    std::string Subtitle() const;

private:
    void RebuildRoomList();
    void SelectRoom(const std::string& roomId);
    void AddRoom();
    void RenameRoom();
    void DeleteRoom();
    void MoveSelected();
    std::vector<DeviceView> Members() const;

    PageHost& host;
    std::string selectedRoom;   // a RoomId, or kNoRoomKey
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> roomList;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> roomTitle;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> roomDetail;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> renameButton;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> deleteButton;
    std::shared_ptr<RoomDevicesModel> model;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> list;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> moveTo;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> moveButton;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> openButton;
    std::string listSignature;   // the rooms and counts the list was built for
    // Expires with the page: the answer of a question can come after it.
    std::shared_ptr<bool> lifeToken = std::make_shared<bool>(true);
};

// ===== ONE DEVICE =====
// Everything about one device: its controls, every detail the backend gives,
// its name, room and removal, and beside them tabs: its recorded history as
// a chart, and where the device can, the devices it switches directly (or
// that switch it), the other apps and hubs it is shared with, and the
// settings it keeps itself. A device that stopped answering offers a new one
// in its place. What talks to a device runs on a thread of the page's own,
// one thing after another; its outcome comes back through Poll().
class DevicePage {
public:
    explicit DevicePage(PageHost& host);
    ~DevicePage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Show(const std::string& deviceId);
    void UpdateStates();   // the device's state changed
    void Tick();           // once a second while shown
    void Poll();           // four times a second while shown: work the devices finished
    void RoomsChanged();
    const std::string& DeviceId() const { return deviceId; }

private:
    const DeviceView* View() const;
    const DeviceView* ViewOf(const std::string& id) const;
    void LoadHistory();
    void FillRooms();
    void SaveName();
    void Remove();

    // ===== THE TABS (SmartHomeCenterDevicePanels.cpp) =====
    enum class Panel { History, Links, Shared, Settings };
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildReplaceBanner();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildLinksPanel();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSharedPanel();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSettingsPanel();
    void ShowPanels();                    // the tabs this device has
    void SelectPanel(Panel which);
    // Linked devices: from what the backend keeps, so on this thread.
    std::vector<std::string> ControlledBy() const;   // the devices that switch this one
    void RefreshLinks(bool force);
    void Link();
    void Unlink(const std::string& source, const std::string& target);
    // Shared with: read from the device.
    void LoadControllers();
    void FillControllers();
    void RemoveController(const UltraCanvas::SmartHome::SmartHomeDeviceController& controller);
    // Device settings.
    void FillSettings(bool force);
    void UpdateSettingsStatus();
    void SelectSetting(int row);
    void ReadSettings(int number);
    void SaveSetting();
    // A failed device.
    void UpdateReplaceBanner();
    void Replace();
    // Runs `job` on the page's thread; what it returns runs on the UI
    // thread at the next Poll().
    void Run(std::function<std::function<void()>()> job);
    std::string Shown(const std::string& text) const;   // a simulated device's words in the reader's language

    PageHost& host;
    std::string deviceId;
    std::unique_ptr<DeviceControls> controls;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> badge;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> icon;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> name;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> type;
    std::shared_ptr<UltraCanvas::UltraCanvasBadge> status;
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasLabel>>> facts;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> historyTitle;
    std::shared_ptr<UltraCanvas::UltraCanvasLineChartElement> chart;
    std::shared_ptr<UltraCanvas::ChartDataVector> chartData;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> nameInput;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> roomChoice;
    std::vector<std::string> roomChoiceIds;   // by dropdown index; "" = no room
    bool fillingRooms = false;
    int ticks = 0;

    // ===== THE TABS =====
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> tabs;
    std::vector<Panel> tabOrder;              // the tabs shown, by index
    Panel panel = Panel::History;
    std::map<Panel, std::shared_ptr<UltraCanvas::UltraCanvasContainer>> panels;
    // Linked devices
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> linksIntro;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> linksList;   // a row per link, rebuilt
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> linkRow;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> linkChoice;
    std::vector<std::string> linkChoiceIds;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> linkButton;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> linksStatus;
    std::string linksSignature;
    // Shared with
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> sharedStatus;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> sharedList;   // a row per app, rebuilt
    std::shared_ptr<UltraCanvas::UltraCanvasButton> sharedReload;
    std::vector<UltraCanvas::SmartHome::SmartHomeDeviceController> controllers;
    bool controllersRead = false;            // for this device, since it was shown
    // Device settings
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> settingsStatus;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingsRead;
    std::shared_ptr<DeviceSettingsModel> settingsModel;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> settingsList;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> settingEditor;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> settingTitle;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> settingInfo;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> settingValue;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> settingSave;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> settingError;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> byNumber;   // shown when the device lists none
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> settingNumber;
    int selectedSetting = 0;                  // its number; 0 none
    std::string settingsSignature;
    bool settingsAsked = false;               // a read was asked for this device
    // A failed device
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> replaceBanner;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> replaceText;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> replaceButton;
    std::string replacing;                    // the device a new one is awaited for
    int64_t replaceSince = 0;                 // since when, in seconds
    // The page's thread
    std::thread worker;
    std::mutex workMutex;
    std::condition_variable workWake;
    std::deque<std::function<std::function<void()>()>> jobs;   // guarded by workMutex
    std::vector<std::function<void()>> finished;               // guarded by workMutex
    bool stopping = false;                                     // guarded by workMutex
    int pending = 0;                          // jobs asked for and not yet back (UI thread)
    // Expires with the page: the answer of a question can come after it.
    std::shared_ptr<bool> lifeToken = std::make_shared<bool>(true);
};

// ===== SCENES =====
// A card per scene - run, edit, delete - and an editor beside them: a name,
// the actions as a list, and a row to add one (a device, what to do, a
// value). "Capture current state" starts a scene from the devices as they
// are now.
class ScenesPage {
public:
    explicit ScenesPage(PageHost& host);
    ~ScenesPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Refresh();
    std::string Subtitle() const;

    // The commands that put `devices` back in their present state.
    static std::vector<UltraCanvas::SmartHome::SmartHomeCommand> CaptureState(const std::vector<DeviceView>& devices);
    // "Turn on", "Brightness 40 %", "Lock", "Target 21.5 °C" ...
    static std::string DescribeAction(const UltraCanvas::SmartHome::SmartHomeCommand& action);

private:
    void RebuildCards();
    void Edit(const UltraCanvas::SmartHome::SmartHomeScene& scene, bool isNew);
    void CloseEditor();
    void Save();
    void FillWhatChoices();
    void AddAction();
    void RemoveAction();

    PageHost& host;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cards;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> editor;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> editorTitle;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> nameInput;
    std::shared_ptr<SceneActionsModel> actionsModel;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> actionsList;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> deviceChoice;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> whatChoice;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> valueInput;
    std::vector<std::string> deviceChoiceIds;
    UltraCanvas::SmartHome::SmartHomeScene editing;
    bool editingNew = false;
    std::string cardsSignature;
    // Expires with the page: the answer of a question can come after it.
    std::shared_ptr<bool> lifeToken = std::make_shared<bool>(true);
};

// ===== SETTINGS =====
// Where the home is (for sunrise and sunset), who is home (a switch per
// person, and phones that report it over the home network), the home's data
// file and a backup of it, and which radios this build carries.
class SettingsPage {
public:
    explicit SettingsPage(PageHost& host);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Refresh();
    void PresenceChanged();   // someone came or went: the switches follow
    void Tick();              // once a second while shown: the phones' last request

    // At start: the phones' listener again, when it was on when the window
    // last closed. Empty, or why it could not start.
    static std::string RestorePhones();

private:
    void SaveLocation();
    void ExportBackup();
    void UseKnxGateway();
    void ImportKnxGroupAddresses();
    void RebuildPeople();
    void AddPerson();
    void SetPhones(bool on, int port, const std::string& token);
    void UpdatePhones();
    void Copy(const std::string& text, bool secret);

    PageHost& host;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> latitude;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> longitude;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> sunText;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> storeText;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> radios;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> knxBlock;   // hidden in the demo home
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> knxGateway;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> knxText;

    // Who is home: a row per person, and the phones' listener.
    struct PersonRow {
        std::shared_ptr<UltraCanvas::UltraCanvasSwitch> home;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> since;
    };
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> peopleList;
    std::map<std::string, PersonRow> personRows;   // by name
    std::string peopleSignature;                    // the names the rows were built for
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> personName;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> phonesSwitch;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> phonesBlock;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> phonesShortcut;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> phonesOwnTracks;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> phonesPort;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> phonesToken;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> phonesStatus;
    std::string phonesError;   // why the listener did not start, until it does
    bool syncing = false;      // setting the switches, not the person
    // Expires with the page: the answer of a question can come after it.
    std::shared_ptr<bool> lifeToken = std::make_shared<bool>(true);
};

// ===== FIRST RUN =====
// Four steps the first time the window opens: welcome, where the home is,
// the rooms to start with (ticked from a suggested list), and the radios -
// three in the demo home, which has its rooms.
// Finish goes to Home; "Add a device" starts pairing.
class FirstRunPage {
public:
    explicit FirstRunPage(PageHost& host);
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Start();

private:
    void ShowStep(int step);
    void Next();
    void Back();
    void Finish();

    PageHost& host;
    int step = 0;                 // which of the four is shown
    int position = 0;             // its place among those shown
    std::vector<int> order;       // the steps shown, in order
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasContainer>> steps;
    std::shared_ptr<UltraCanvas::UltraCanvasStepper> stepper;   // the steps shown, this one marked
    std::shared_ptr<UltraCanvas::UltraCanvasButton> backButton;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> nextButton;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> latitude;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> longitude;
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>>> roomBoxes;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> roomsHolder;
};

} // namespace SmartHomeCenter

// Apps/SmartHomeCenter/ui/SmartHomeCenterDemo.cpp
// Version: 0.3.0 - the demo home in the reader's language: its devices, rooms, scenes and automations
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterDemo.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSmartHome.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas::SmartHome;
using UltraCanvas::LocalisationCatalogue;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::TrC;
using UltraCanvas::UltraLocalisation;

namespace SmartHomeCenter {

const char* const kSceneMorning = "center.morning";
const char* const kSceneEvening = "center.evening";
const char* const kSceneAway = "center.away";
const char* const kSceneNight = "center.night";

namespace {

// ===== THE DEMO HOME'S NAMES =====
// Written in English, which is what the simulated home and the store start
// with; shown in the reader's language. Each table pairs the English with
// its translation by a literal TrC, so the catalogue extraction finds them.

struct DemoName {
    const char* english;
    std::string local;
};

constexpr const char* kDeviceContext = "demo device";
constexpr const char* kRoomContext = "room";   // the getting-started guide's rooms, the same words
constexpr const char* kSceneContext = "demo scene";
constexpr const char* kAutomationContext = "demo automation";

std::vector<DemoName> DeviceNames() {
    return {
        {"Ceiling light", TrC("demo device", "Ceiling light")},
        {"Floor lamp", TrC("demo device", "Floor lamp")},
        {"TV", TrC("demo device", "TV")},
        {"Patio blinds", TrC("demo device", "Patio blinds")},
        {"Living room heating", TrC("demo device", "Living room heating")},
        {"Living room motion", TrC("demo device", "Living room motion")},
        {"Patio door", TrC("demo device", "Patio door")},
        {"Kitchen spots", TrC("demo device", "Kitchen spots")},
        {"Kettle", TrC("demo device", "Kettle")},
        {"Fridge", TrC("demo device", "Fridge")},
        {"Under-sink leak sensor", TrC("demo device", "Under-sink leak sensor")},
        {"Kitchen smoke alarm", TrC("demo device", "Kitchen smoke alarm")},
        {"Bedside lamp", TrC("demo device", "Bedside lamp")},
        {"Bedroom blinds", TrC("demo device", "Bedroom blinds")},
        {"Bedroom heating", TrC("demo device", "Bedroom heating")},
        {"Bedroom humidity", TrC("demo device", "Bedroom humidity")},
        {"Night light", TrC("demo device", "Night light")},
        {"Kids' room temperature", TrC("demo device", "Kids' room temperature")},
        {"Mirror light", TrC("demo device", "Mirror light")},
        {"Towel rail", TrC("demo device", "Towel rail")},
        {"Bathroom humidity", TrC("demo device", "Bathroom humidity")},
        {"Front door", TrC("demo device", "Front door")},
        {"Hall light", TrC("demo device", "Hall light")},
        {"Hallway motion", TrC("demo device", "Hallway motion")},
        {"Desk lamp", TrC("demo device", "Desk lamp")},
        {"Workstation", TrC("demo device", "Workstation")},
        {"Office heating", TrC("demo device", "Office heating")},
        {"Path lights", TrC("demo device", "Path lights")},
        {"Garden gate", TrC("demo device", "Garden gate")},
        {"Outdoor temperature", TrC("demo device", "Outdoor temperature")},
        {"Colour bulb", TrC("demo device", "Colour bulb")},
    };
}

std::vector<DemoName> RoomNames() {
    return {
        {"Living room", TrC("room", "Living room")}, {"Kitchen", TrC("room", "Kitchen")},
        {"Bedroom", TrC("room", "Bedroom")},         {"Kids' room", TrC("room", "Kids' room")},
        {"Bathroom", TrC("room", "Bathroom")},       {"Hallway", TrC("room", "Hallway")},
        {"Office", TrC("room", "Office")},           {"Garden", TrC("room", "Garden")},
    };
}

std::vector<DemoName> SceneNames() {
    return {
        {"Good morning", TrC("demo scene", "Good morning")},
        {"Evening", TrC("demo scene", "Evening")},
        {"Away", TrC("demo scene", "Away")},
        {"Good night", TrC("demo scene", "Good night")},
    };
}

// The automations' names and the messages they send.
std::vector<DemoName> AutomationTexts() {
    return {
        {"Water leak", TrC("demo automation", "Water leak")},
        {"Smoke alarm", TrC("demo automation", "Smoke alarm")},
        {"Hall light on motion", TrC("demo automation", "Hall light on motion")},
        {"Patio door left open", TrC("demo automation", "Patio door left open")},
        {"Evening at sunset", TrC("demo automation", "Evening at sunset")},
        {"Water under the kitchen sink - the kettle and towel rail are switched off",
         TrC("demo automation", "Water under the kitchen sink - the kettle and towel rail are switched off")},
        {"Smoke in the kitchen", TrC("demo automation", "Smoke in the kitchen")},
        {"The patio door has been open for 10 minutes",
         TrC("demo automation", "The patio door has been open for 10 minutes")},
    };
}

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// Every name the demo gives `english` in some language: the English, and
// its translation in each catalogue of this program - shipped or a
// translator's draft. A name in this set is still the demo's; any other is
// one the person chose. Read once for each pair of catalogue folders.
std::set<std::string> KnownNames(const char* context, const char* english) {
    static std::mutex mutex;
    static std::map<std::string, std::set<std::string>> known;
    static std::string loadedFrom;
    static bool loaded = false;
    std::lock_guard<std::mutex> lock(mutex);
    const std::string from = UltraLocalisation::ShippedFolder() + "\n" + UltraLocalisation::SettingsFolder();
    if (!loaded || from != loadedFrom) {
        loaded = true;
        loadedFrom = from;
        known.clear();
        std::string application = UltraLocalisation::CurrentApplication();
        if (application.empty()) application = "SmartHomeCenter";
        std::vector<std::string> folders;
        if (!UltraLocalisation::ShippedFolder().empty()) folders.push_back(UltraLocalisation::ShippedFolder());
        if (!UltraLocalisation::SettingsFolder().empty())
            folders.push_back(UltraCanvas::PathToUtf8(PathFromUtf8(UltraLocalisation::SettingsFolder()) / "locale"));
        for (const std::string& language : UltraLocalisation::AvailableLanguages()) {
            for (const std::string& folder : folders) {
                std::ifstream in(PathFromUtf8(folder) / PathFromUtf8(language) / PathFromUtf8(application + ".json"),
                                 std::ios::binary);
                if (!in) continue;
                std::ostringstream text;
                text << in.rdbuf();
                LocalisationCatalogue catalogue;
                std::string error;
                if (!LocalisationCatalogue::Parse(text.str(), catalogue, error)) continue;
                for (const auto& [key, translation] : catalogue.entries) {
                    if (!translation.empty()) known[key].insert(translation);
                }
            }
        }
    }
    std::set<std::string> names = known[std::string(context) + "|" + english];
    names.insert(english);
    names.insert(TrC(context, english));   // the current language's, whichever folder it came from
    return names;
}

bool IsDemoName(const char* context, const char* english, const std::string& name) {
    return KnownNames(context, english).count(name) > 0;
}

// The same, not minding case: for a name typed on the command line.
bool IsDemoNameTyped(const char* context, const char* english, const std::string& typed) {
    const std::string key = Lower(typed);
    for (const std::string& name : KnownNames(context, english))
        if (Lower(name) == key) return true;
    return false;
}

std::string DeviceIdByDemoName(const std::vector<SmartHomeDeviceInfo>& devices, const char* english) {
    for (const auto& d : devices)
        if (d.Protocol == SmartHomeProtocolType::Simulated && IsDemoName(kDeviceContext, english, d.Name))
            return d.DeviceId;
    return std::string();
}

void SeedScenes(SmartHomeAPI& api, const std::vector<SmartHomeDeviceInfo>& devices) {
    // Once: a home that has scenes keeps the ones the person left it with.
    if (!api.GetScenes().empty()) return;
    auto idOf = [&](const char* name) { return DeviceIdByDemoName(devices, name); };
    auto cmd = [&](const char* name, const char* command, std::map<std::string, std::string> params = {}) {
        return SmartHomeCommand{idOf(name), command, std::move(params)};
    };
    const std::vector<SmartHomeScene> scenes = {
        {kSceneMorning, "Good morning", "sunrise", {
            cmd("Patio blinds", "setPosition", {{"position", "100"}}),
            cmd("Bedroom blinds", "setPosition", {{"position", "100"}}),
            cmd("Kitchen spots", "turnOn"), cmd("Kettle", "turnOn"),
            cmd("Living room heating", "setTargetTemp", {{"temperature", "21"}}),
            cmd("Office heating", "setTargetTemp", {{"temperature", "21"}})}, false},
        {kSceneEvening, "Evening", "sunset", {
            cmd("Ceiling light", "setLight", {{"on", "true"}, {"brightness", "120"}, {"colorTemp", "2600"}}),
            cmd("Floor lamp", "setLight", {{"on", "true"}, {"brightness", "150"}, {"colorTemp", "2300"}}),
            cmd("Patio blinds", "setPosition", {{"position", "0"}}),
            cmd("Path lights", "turnOn"), cmd("Desk lamp", "turnOff"), cmd("Workstation", "turnOff")}, false},
        {kSceneAway, "Away", "away", {
            cmd("Ceiling light", "turnOff"), cmd("Floor lamp", "turnOff"), cmd("Kitchen spots", "turnOff"),
            cmd("Desk lamp", "turnOff"), cmd("Bedside lamp", "turnOff"), cmd("Mirror light", "turnOff"),
            cmd("Hall light", "turnOff"), cmd("TV", "turnOff"), cmd("Kettle", "turnOff"), cmd("Towel rail", "turnOff"),
            cmd("Front door", "lock"), cmd("Garden gate", "lock")}, false},
        {kSceneNight, "Good night", "moon", {
            cmd("Ceiling light", "turnOff"), cmd("Floor lamp", "turnOff"), cmd("Kitchen spots", "turnOff"),
            cmd("TV", "turnOff"), cmd("Path lights", "turnOff"), cmd("Bedroom blinds", "setPosition", {{"position", "0"}}),
            cmd("Front door", "lock"), cmd("Garden gate", "lock"),
            cmd("Bedroom heating", "setTargetTemp", {{"temperature", "18"}})}, false},
    };
    for (const SmartHomeScene& scene : scenes) api.CreateScene(scene);
}

void SeedAutomations(SmartHomeAPI& api, const std::vector<SmartHomeDeviceInfo>& devices) {
    // What a home would set up first: they run in the module's automation
    // engine and show in Activity when they do. Created once; after that the
    // store has them, with whatever the person changed.
    if (!api.GetAutomations().empty()) return;
    auto idOf = [&](const char* name) { return DeviceIdByDemoName(devices, name); };
    const std::string leak = idOf("Under-sink leak sensor");
    const std::string smoke = idOf("Kitchen smoke alarm");
    const std::string motion = idOf("Hallway motion");
    const std::string patio = idOf("Patio door");
    const std::string hall = idOf("Hall light");
    const std::string kettle = idOf("Kettle");
    const std::string rail = idOf("Towel rail");
    auto device = [](const std::string& id, const char* attribute, const char* value, int forMinutes = 0) {
        std::string config = std::string(R"({"type":"device","deviceId":")") + id + R"(","attribute":")" +
                             attribute + R"(","value":")" + value + "\"";
        if (forMinutes > 0) config += ",\"forMinutes\":" + std::to_string(forMinutes);
        return config + "}";
    };
    auto notify = [](const std::string& message) { return SmartHomeCommand{"", "notify", {{"message", message}}}; };

    api.CreateAutomation({"center.leak", "Water leak", true, "device", device(leak, "triggered", "true"),
                          {notify("Water under the kitchen sink - the kettle and towel rail are switched off"),
                           {kettle, "turnOff", {}}, {rail, "turnOff", {}}}, {}});
    api.CreateAutomation({"center.smoke", "Smoke alarm", true, "device", device(smoke, "triggered", "true"),
                          {notify("Smoke in the kitchen"), {hall, "turnOn", {}}}, {}});
    api.CreateAutomation({"center.hall", "Hall light on motion", true, "device", device(motion, "triggered", "true"),
                          {{hall, "turnOn", {}}, {"", "delay", {{"seconds", "120"}}}, {hall, "turnOff", {}}}, {}});
    api.CreateAutomation({"center.patio", "Patio door left open", true, "device", device(patio, "open", "true", 10),
                          {notify("The patio door has been open for 10 minutes")}, {}});
    api.CreateAutomation({"center.sunset", "Evening at sunset", true, "sunset", R"({"type":"sunset","offsetMinutes":-15})",
                          {{"", "activateScene", {{"sceneId", kSceneEvening}}}}, {}});
}

// What the simulated home's devices say of themselves - their settings and
// the other app two of them are shared with - in English, as the backend
// gives it; shown in the reader's language.
std::vector<DemoName> DeviceTexts() {
    return {
        {"LED indicator", TrC("demo device setting", "LED indicator")},
        {"0 off, 1 lit while the plug is on, 2 lit while it is off.",
         TrC("demo device setting", "0 off, 1 lit while the plug is on, 2 lit while it is off.")},
        {"After a power cut", TrC("demo device setting", "After a power cut")},
        {"0 stays off, 1 turns on, 2 as it was before.",
         TrC("demo device setting", "0 stays off, 1 turns on, 2 as it was before.")},
        {"Power report threshold", TrC("demo device setting", "Power report threshold")},
        {"Watts the power must change by before the plug reports it.",
         TrC("demo device setting", "Watts the power must change by before the plug reports it.")},
        {"Overload limit", TrC("demo device setting", "Overload limit")},
        {"Watts; the plug turns itself off above this.",
         TrC("demo device setting", "Watts; the plug turns itself off above this.")},
        {"Open-window detection", TrC("demo device setting", "Open-window detection")},
        {"Closes the valve for 15 minutes when the room cools suddenly: 0 off, 1 on.",
         TrC("demo device setting", "Closes the valve for 15 minutes when the room cools suddenly: 0 off, 1 on.")},
        {"Temperature offset", TrC("demo device setting", "Temperature offset")},
        {"Added to what the valve measures, in tenths of a degree.",
         TrC("demo device setting", "Added to what the valve measures, in tenths of a degree.")},
        {"Display brightness", TrC("demo device setting", "Display brightness")},
        {"Percent; 0 turns the display off.", TrC("demo device setting", "Percent; 0 turns the display off.")},
        {"Phone home app", TrC("demo app", "Phone home app")},
        {"Voice assistant", TrC("demo app", "Voice assistant")},
    };
}

// The demo's name for `name` in the reader's language when it is one of the
// demo's names in some language; empty when it is the person's own.
std::string LocalName(const std::vector<DemoName>& table, const char* context, const std::string& name) {
    for (const DemoName& n : table)
        if (IsDemoName(context, n.english, name)) return n.local;
    return std::string();
}

} // namespace

void LocaliseDemoHome() {
    auto& api = SmartHomeAPI::Instance();
    const std::vector<DemoName> devices = DeviceNames();
    for (const SmartHomeDeviceInfo& d : api.GetDevices()) {
        if (d.Protocol != SmartHomeProtocolType::Simulated) continue;
        const std::string local = LocalName(devices, kDeviceContext, d.Name);
        if (!local.empty() && local != d.Name) api.RenameDevice(d.DeviceId, local);
    }
    const std::vector<DemoName> rooms = RoomNames();
    for (SmartHomeRoom room : api.GetRooms()) {
        const std::string local = LocalName(rooms, kRoomContext, room.Name);
        if (local.empty() || local == room.Name) continue;
        room.Name = local;
        api.UpdateRoom(room);   // refused when another room has the name already
    }
    const std::vector<DemoName> scenes = SceneNames();
    for (SmartHomeScene scene : api.GetScenes()) {
        const std::string local = LocalName(scenes, kSceneContext, scene.Name);
        if (local.empty() || local == scene.Name) continue;
        scene.Name = local;
        api.UpdateScene(scene);
    }
    const std::vector<DemoName> texts = AutomationTexts();
    for (SmartHomeAutomation automation : api.GetAutomations()) {
        bool changed = false;
        const std::string local = LocalName(texts, kAutomationContext, automation.Name);
        if (!local.empty() && local != automation.Name) {
            automation.Name = local;
            changed = true;
        }
        for (SmartHomeCommand& action : automation.Actions) {
            if (action.Command != "notify") continue;
            auto message = action.Parameters.find("message");
            if (message == action.Parameters.end()) continue;
            const std::string said = LocalName(texts, kAutomationContext, message->second);
            if (!said.empty() && said != message->second) {
                message->second = said;
                changed = true;
            }
        }
        if (changed) api.UpdateAutomation(automation);
    }
}

std::string FindDemoDevice(const std::string& typed) {
    const auto all = SmartHomeAPI::Instance().GetDevices();
    for (const DemoName& n : DeviceNames()) {
        if (!IsDemoNameTyped(kDeviceContext, n.english, typed)) continue;
        if (const std::string id = DeviceIdByDemoName(all, n.english); !id.empty()) return id;
    }
    return std::string();
}

std::string FindDemoScene(const std::string& typed) {
    const auto scenes = SmartHomeAPI::Instance().GetScenes();
    for (const DemoName& n : SceneNames()) {
        if (!IsDemoNameTyped(kSceneContext, n.english, typed)) continue;
        for (const SmartHomeScene& scene : scenes)
            if (IsDemoName(kSceneContext, n.english, scene.Name)) return scene.SceneId;
    }
    return std::string();
}

std::string DemoDeviceText(const std::string& text) {
    for (const DemoName& n : DeviceTexts())
        if (text == n.english) return n.local;
    return text;
}

void SeedDemoHome() {
    auto& api = SmartHomeAPI::Instance();
    // Sunset needs a place, before the automation that waits for it: the
    // demo home stands in Berlin.
    double latitude = 0, longitude = 0;
    if (!api.GetHomeLocation(latitude, longitude)) api.SetHomeLocation(52.52, 13.405);
    const auto devices = api.GetDevices();
    SeedScenes(api, devices);
    SeedAutomations(api, devices);
    LocaliseDemoHome();
}

} // namespace SmartHomeCenter

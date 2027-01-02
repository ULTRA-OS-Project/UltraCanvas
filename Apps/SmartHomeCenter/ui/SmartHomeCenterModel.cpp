// Apps/SmartHomeCenter/ui/SmartHomeCenterModel.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterModel.h"
// The module's icon choice, so a device looks the same here as in its widgets.
#include "UltraCanvasSmartHomeIcons.h"
#include "UltraCanvasTextUtils.h"   // ParseFloatClassic
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>

using namespace UltraCanvas::SmartHome;
using UltraCanvas::Tr;
using UltraCanvas::TrC;
using UltraCanvas::TrF;

namespace SmartHomeCenter {

const char* const kNoRoom = "Not in a room";

namespace {

bool HasTag(const SmartHomeDeviceInfo& info, const char* tag) {
    return std::find(info.Capabilities.begin(), info.Capabilities.end(), tag) != info.Capabilities.end();
}

// "sim-2" before "sim-10": ids carry numbers, and the order a backend
// numbered its devices in is the order its rooms were furnished in.
bool NaturalLess(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (std::isdigit(static_cast<unsigned char>(a[i])) && std::isdigit(static_cast<unsigned char>(b[j]))) {
            size_t ie = i, je = j;
            while (ie < a.size() && std::isdigit(static_cast<unsigned char>(a[ie]))) ++ie;
            while (je < b.size() && std::isdigit(static_cast<unsigned char>(b[je]))) ++je;
            const std::string na = a.substr(i, ie - i), nb = b.substr(j, je - j);
            if (na.size() != nb.size()) return na.size() < nb.size();
            if (na != nb) return na < nb;
            i = ie;
            j = je;
            continue;
        }
        if (a[i] != b[j]) return a[i] < b[j];
        ++i;
        ++j;
    }
    return a.size() - i < b.size() - j;
}

std::string SensorTypeName(SmartHomeSensorType type) {
    switch (type) {
        case SmartHomeSensorType::Temperature: return Tr("Temperature sensor");
        case SmartHomeSensorType::Humidity: return Tr("Humidity sensor");
        case SmartHomeSensorType::Motion: return Tr("Motion sensor");
        case SmartHomeSensorType::Occupancy: return Tr("Presence sensor");
        case SmartHomeSensorType::Contact: return Tr("Door / window sensor");
        case SmartHomeSensorType::Water: return Tr("Leak sensor");
        case SmartHomeSensorType::Smoke: return Tr("Smoke alarm");
        case SmartHomeSensorType::CarbonMonoxide: return Tr("CO alarm");
        default: return Tr("Sensor");
    }
}

// What a binary sensor says, raised and at rest.
void BinaryWords(SmartHomeSensorType type, std::string& raised, std::string& rest) {
    switch (type) {
        case SmartHomeSensorType::Motion: raised = Tr("Motion detected"); rest = Tr("No motion"); break;
        case SmartHomeSensorType::Occupancy: raised = Tr("Occupied"); rest = Tr("Empty"); break;
        case SmartHomeSensorType::Contact: raised = TrC("sensor", "Open"); rest = TrC("sensor", "Closed"); break;
        case SmartHomeSensorType::Water: raised = Tr("Leak detected"); rest = Tr("Dry"); break;
        case SmartHomeSensorType::Smoke: raised = Tr("Smoke detected"); rest = TrC("sensor", "Clear"); break;
        case SmartHomeSensorType::CarbonMonoxide: raised = Tr("CO detected"); rest = TrC("sensor", "Clear"); break;
        default: raised = Tr("Triggered"); rest = Tr("Idle"); break;
    }
}

// A leak or smoke is an alarm; motion and an open door are just news.
bool IsAlarm(SmartHomeSensorType type) {
    return type == SmartHomeSensorType::Water || type == SmartHomeSensorType::Smoke ||
           type == SmartHomeSensorType::CarbonMonoxide;
}

std::string ModeWords(const std::string& mode) {
    if (mode == "heat") return Tr("Heat");
    if (mode == "cool") return Tr("Cool");
    if (mode == "auto") return Tr("Auto");
    if (mode == "off") return Tr("Off");
    return mode;
}

} // namespace

// ===== FORMATTING =====
// These are read by a person, so they follow the person's locale on
// purpose: a German desktop shows "21,4 °C".

const char* const kNoValue = "\u2014";

std::string FormatTemperature(float celsius) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f °C", celsius);   // locale-ok: shown to the person
    return text;
}

std::string FormatPower(float watts) {
    char text[32];
    if (watts >= 1000.0f) std::snprintf(text, sizeof text, "%.2f kW", watts / 1000.0f);   // locale-ok: shown to the person
    else std::snprintf(text, sizeof text, "%.0f W", watts);                              // locale-ok: shown to the person
    return text;
}

std::string FormatEnergy(float kWh) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f kWh", kWh);   // locale-ok: shown to the person
    return text;
}

std::string FormatPercent(int percent) {
    return std::to_string(percent) + " %";
}

bool ReadTypedNumber(const std::string& text, double& out) {
    std::string typed = text;
    std::replace(typed.begin(), typed.end(), ',', '.');
    const size_t first = typed.find_first_not_of(" \t");
    if (first == std::string::npos) return false;
    const size_t last = typed.find_last_not_of(" \t");
    const char* begin = typed.data() + first;
    const char* end = typed.data() + last + 1;
    if (*begin == '+') {
        ++begin;
        if (begin == end || *begin == '+' || *begin == '-') return false;   // "+", "++5", "+-5"
    }
    // The whole of it a number, or no number: the parser stops at the first
    // character that is not part of one. A number too large for a double is
    // consumed but not stored, so the value starts as NaN and stays NaN.
    double value = std::numeric_limits<double>::quiet_NaN();
    if (UltraCanvas::ParseFloatClassic(begin, end, value) != end || !std::isfinite(value)) return false;
    out = value;
    return true;
}

std::string KindName(DeviceKind kind) {
    switch (kind) {
        case DeviceKind::Light: return Tr("Light");
        case DeviceKind::Switch: return Tr("Switch");
        case DeviceKind::Thermostat: return Tr("Thermostat");
        case DeviceKind::Lock: return Tr("Door lock");
        case DeviceKind::Blind: return Tr("Blind");
        case DeviceKind::ClimateSensor: return Tr("Climate sensor");
        case DeviceKind::BinarySensor: return Tr("Sensor");
        default: return Tr("Device");
    }
}

// ===== ONE DEVICE =====

DeviceView DescribeDevice(const SmartHomeDeviceInfo& info) {
    auto& api = SmartHomeAPI::Instance();
    DeviceView view;
    view.info = info;
    view.online = info.Reachable && info.State != SmartHomeDeviceState::Offline;
    view.battery = api.GetBatteryLevel(info.DeviceId);
    const std::string& id = info.DeviceId;
    SmartHomeSensorType sensorKind = SmartHomeSensorType::Unknown;

    switch (info.Category) {
        case SmartHomeDeviceCategory::Light: {
            view.kind = DeviceKind::Light;
            view.typeName = HasTag(info, "colour") ? Tr("Colour light")
                          : HasTag(info, "colourTemperature") ? Tr("Tunable white light")
                          : HasTag(info, "dimmer") ? Tr("Dimmable light") : Tr("Light");
            const SmartHomeLightState light = api.GetLightState(id);
            view.canToggle = true;
            view.on = light.On;
            view.active = light.On;
            if (!light.On) view.state = Tr("Off");
            else if (HasTag(info, "dimmer")) view.state = TrF("On · {0}", FormatPercent((light.Brightness * 100 + 127) / 255));
            else view.state = Tr("On");
            view.eventKey = light.On ? "on" : "off";
            break;
        }
        case SmartHomeDeviceCategory::Switch:
        case SmartHomeDeviceCategory::Plug: {
            view.kind = DeviceKind::Switch;
            view.typeName = info.Category == SmartHomeDeviceCategory::Plug ? Tr("Smart plug") : Tr("Switch");
            view.canToggle = true;
            view.on = api.GetSwitchState(id);
            view.active = view.on;
            view.metered = HasTag(info, "power");
            view.power = api.GetPowerUsage(id);
            view.energy = api.GetEnergyUsage(id);
            view.state = view.on ? Tr("On") : Tr("Off");
            if (view.metered && view.on) view.state = TrF("On · {0}", FormatPower(view.power));
            view.eventKey = view.on ? "on" : "off";
            break;
        }
        case SmartHomeDeviceCategory::Thermostat: {
            view.kind = DeviceKind::Thermostat;
            view.typeName = Tr("Thermostat");
            const SmartHomeThermostatState t = api.GetThermostatState(id);
            // A thermostat that has not reported yet has no temperature: "—",
            // not 0.0 °C.
            view.value = t.HasCurrentTemperature ? FormatTemperature(t.CurrentTemperature) : kNoValue;
            const std::string target = t.HasTargetTemperature ? FormatTemperature(t.TargetTemperature) : kNoValue;
            view.active = t.Running;
            if (t.Mode == "off") view.state = Tr("Off");
            else if (t.Running) view.state = t.Mode == "cool" ? TrF("Cooling to {0}", target)
                                                         : TrF("Heating to {0}", target);
            else view.state = TrF("{0} · set to {1}", ModeWords(t.Mode), target);
            view.eventKey = t.Mode + (t.Running ? ":running" : ":idle");
            break;
        }
        case SmartHomeDeviceCategory::Lock: {
            view.kind = DeviceKind::Lock;
            const SmartHomeLockState lock = api.GetLockState(id);
            view.icon = lock.Locked ? "" : "unlock";   // an open lock shows open
            view.typeName = Tr("Door lock");
            view.state = lock.Jammed ? Tr("Jammed") : lock.Locked ? TrC("lock", "Locked") : Tr("Unlocked");
            view.active = !lock.Locked;
            view.alert = lock.Jammed;
            view.eventKey = lock.Jammed ? "Jammed" : lock.Locked ? "Locked" : "Unlocked";
            break;
        }
        case SmartHomeDeviceCategory::Blind: {
            view.kind = DeviceKind::Blind;
            view.typeName = Tr("Blind");
            if (!api.HasReading(id, "position")) {
                // Where it is, it has not said: not "Closed · 0 %".
                view.state = kNoValue;
                view.value = kNoValue;
                view.eventKey = "unknown";
                break;
            }
            const int position = api.GetBlindPosition(id);
            view.state = position >= 99 ? TrC("blind", "Open") : position <= 1 ? TrC("blind", "Closed") : Tr("Partly open");
            view.value = FormatPercent(position);
            view.active = position > 1;
            view.eventKey = position >= 99 ? "open" : position <= 1 ? "closed" : "partly";
            break;
        }
        case SmartHomeDeviceCategory::Sensor: {
            const SmartHomeSensorReading reading = api.GetSensorReading(id);
            sensorKind = reading.Type;
            view.typeName = SensorTypeName(reading.Type);
            if (reading.Type == SmartHomeSensorType::Temperature || reading.Type == SmartHomeSensorType::Humidity) {
                view.kind = DeviceKind::ClimateSensor;
                view.value = !reading.HasValue ? std::string(kNoValue)
                           : reading.Type == SmartHomeSensorType::Temperature
                           ? FormatTemperature(reading.Value)
                           : FormatPercent(static_cast<int>(std::lround(reading.Value)));
                view.state = reading.Type == SmartHomeSensorType::Temperature ? Tr("Temperature") : Tr("Humidity");
                view.eventKey = "value";
            } else {
                view.kind = DeviceKind::BinarySensor;
                std::string raised, rest;
                BinaryWords(reading.Type, raised, rest);
                view.state = reading.Triggered ? raised : rest;
                view.active = reading.Triggered;
                view.alert = reading.Triggered && IsAlarm(reading.Type);
                view.eventKey = reading.Triggered ? "raised" : "rest";
            }
            break;
        }
        default:
            view.typeName = DeviceCategoryToString(info.Category);
            view.state = view.online ? Tr("Online") : Tr("Offline");
            view.eventKey = view.online ? "Online" : "Offline";
            break;
    }

    // The module's icon (a plug called "Kettle" gets the kettle), except an
    // unlocked door lock, which shows open.
    const std::string moduleIcon = SmartHomeDeviceIconName(info, sensorKind);
    view.icon = view.icon == "unlock" && moduleIcon == "lock" ? "unlock" : moduleIcon;

    if (!view.online) {
        view.state = Tr("Offline");
        view.active = false;
        view.alert = true;
        view.canToggle = false;
        view.eventKey = "offline";
    } else if (view.battery >= 0 && view.battery < 15 && !view.alert) {
        view.alert = true;
        view.state = TrF("{0} · battery low", view.state);
    }
    return view;
}

// ===== THE HOME =====

HomeSummary SummarizeHome(const std::vector<DeviceView>& devices) {
    HomeSummary summary;
    float temperatureSum = 0.0f;
    int temperatures = 0;
    for (const DeviceView& d : devices) {
        ++summary.devices;
        if (d.online) ++summary.online;
        if (d.kind == DeviceKind::Light) {
            ++summary.lights;
            if (d.on) ++summary.lightsOn;
        }
        if (d.kind == DeviceKind::Lock) {
            ++summary.locks;
            if (d.active) {
                if (summary.unlocked++ == 0) summary.firstUnlocked = d.info.Name;
            }
        }
        if (d.kind == DeviceKind::Thermostat && d.online) {
            const SmartHomeThermostatState t = SmartHomeAPI::Instance().GetThermostatState(d.info.DeviceId);
            // One that has not reported would pull the average towards 0.
            if (t.HasCurrentTemperature) {
                temperatureSum += t.CurrentTemperature;
                ++temperatures;
            }
            if (t.Running) ++summary.heating;
        }
        if (d.metered) summary.power += d.power;
        if (d.alert) {
            if (summary.alerts++ == 0) summary.firstAlert = d.state + " - " + d.info.Name;
        }
    }
    if (temperatures > 0) {
        summary.insideTemperature = temperatureSum / static_cast<float>(temperatures);
        summary.hasInsideTemperature = true;
    }
    return summary;
}

std::vector<std::string> RoomsOf(const std::vector<DeviceView>& devices) {
    // The home's own order (SmartHomeAPI::GetRooms), then any name a device
    // carries that the home does not know, then the devices in no room.
    std::vector<std::string> named;
    bool unplaced = false;
    for (const DeviceView& d : devices) {
        if (d.info.Room.empty()) unplaced = true;
        else if (std::find(named.begin(), named.end(), d.info.Room) == named.end()) named.push_back(d.info.Room);
    }
    std::vector<std::string> rooms;
    for (const SmartHomeRoom& room : SmartHomeAPI::Instance().GetRooms()) {
        if (std::find(named.begin(), named.end(), room.Name) != named.end()) rooms.push_back(room.Name);
    }
    for (const std::string& name : named) {
        if (std::find(rooms.begin(), rooms.end(), name) == rooms.end()) rooms.push_back(name);
    }
    if (unplaced) rooms.push_back(kNoRoom);
    return rooms;
}

std::vector<DeviceView> DescribeHome() {
    std::vector<SmartHomeDeviceInfo> infos = SmartHomeAPI::Instance().GetDevices();
    std::sort(infos.begin(), infos.end(), [](const SmartHomeDeviceInfo& a, const SmartHomeDeviceInfo& b) {
        return NaturalLess(a.DeviceId, b.DeviceId);
    });
    std::vector<DeviceView> views;
    views.reserve(infos.size());
    for (const auto& info : infos) views.push_back(DescribeDevice(info));
    return views;
}

// How many columns of a terminal a text takes: a Chinese or Japanese
// character takes two, an accent that sits on a letter none.
static size_t TerminalColumns(const std::string& text) {
    size_t columns = 0;
    for (size_t at = 0; at < text.size(); at = UltraCanvas::utf8_next_boundary(text, at)) {
        const gunichar c = g_utf8_get_char_validated(text.c_str() + at, static_cast<gssize>(text.size() - at));
        if (c >= 0x110000u || !g_unichar_iszerowidth(c)) columns += c < 0x110000u && g_unichar_iswide(c) ? 2 : 1;
    }
    return columns;
}

std::string FormatHomeText(const std::vector<DeviceView>& devices) {
    std::string text;
    size_t nameColumns = 26;   // and two blanks before the state, after the longest name
    for (const DeviceView& d : devices) nameColumns = std::max(nameColumns, TerminalColumns(d.info.Name));
    const HomeSummary summary = SummarizeHome(devices);
    if (summary.hasInsideTemperature)
        text += TrF("{0} devices, {1} online, inside {2}, {3} metered", summary.devices, summary.online,
                    FormatTemperature(summary.insideTemperature), FormatPower(summary.power)) + "\n";
    else
        text += TrF("{0} devices, {1} online, {2} metered", summary.devices, summary.online,
                    FormatPower(summary.power)) + "\n";
    for (const std::string& room : RoomsOf(devices)) {
        // kNoRoom is the key the rooms are grouped by; shown, it is the reader's words.
        text += "\n" + (room == kNoRoom ? Tr("Not in a room") : room) + "\n";
        for (const DeviceView& d : devices) {
            const std::string deviceRoom = d.info.Room.empty() ? kNoRoom : d.info.Room;
            if (deviceRoom != room) continue;
            std::string line = "  " + d.info.Name;
            line.append(nameColumns - TerminalColumns(d.info.Name) + 2, ' ');
            line += d.value.empty() ? d.state : d.value + "  " + d.state;
            if (d.alert) line += "  [!]";
            text += line + "\n";
        }
    }
    return text;
}

} // namespace SmartHomeCenter

// KNXModel.cpp
// Which group addresses make up which device, and what each one does.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "KNXProtocol.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <map>
#include <set>

namespace UltraCanvas {
namespace SmartHome {

namespace {

// Lower case, German letters spelled out (ä ae, ö oe, ü ue, ß ss), split
// at everything that is not a letter or digit. Bytes of other scripts stay
// part of their word.
std::vector<std::string> Words(const std::string& text) {
    std::vector<std::string> words;
    std::string word;
    auto flush = [&]() {
        if (!word.empty()) words.push_back(word);
        word.clear();
    };
    for (size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c == 0xC3 && i + 1 < text.size()) {
            const auto d = static_cast<unsigned char>(text[i + 1]);
            const char* spelled = nullptr;
            switch (d) {
                case 0xA4: case 0x84: spelled = "ae"; break;
                case 0xB6: case 0x96: spelled = "oe"; break;
                case 0xBC: case 0x9C: spelled = "ue"; break;
                case 0x9F: spelled = "ss"; break;
                default: break;
            }
            if (spelled) {
                word += spelled;
                ++i;
                continue;
            }
        }
        if (c >= 0x80) word += static_cast<char>(c);
        else if (std::isalnum(c)) word += static_cast<char>(std::tolower(c));
        else flush();
    }
    flush();
    return words;
}

using WordSet = std::set<std::string>;

bool Any(const std::vector<std::string>& words, const WordSet& set) {
    for (const std::string& w : words)
        if (set.count(w)) return true;
    return false;
}

// A word that starts with one of these (German runs words together:
// "Deckenleuchte", "Fensterkontakt").
bool AnyPrefix(const std::vector<std::string>& words, std::initializer_list<const char*> stems) {
    for (const std::string& w : words)
        for (const char* stem : stems)
            if (w.compare(0, std::char_traits<char>::length(stem), stem) == 0) return true;
    return false;
}

const WordSet kStatus = {"status", "state", "feedback", "rueckmeldung", "rm", "zustand", "stat", "fb", "response"};
const WordSet kSetpoint = {"soll", "sollwert", "setpoint", "target", "solltemperatur", "basissollwert", "set"};
const WordSet kMeasured = {"ist", "istwert", "actual", "current", "measured", "isttemperatur", "aktuell"};
const WordSet kStop = {"stop", "stopp", "step", "schritt", "lamellenverstellung", "kurzzeit", "kurz"};
const WordSet kMove = {"up", "down", "auf", "ab", "fahren", "move", "langzeit", "lang", "updown", "aufab"};

bool BlindWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"jalousie", "rolllad", "rollad", "rollo", "shutter", "blind", "markise", "awning", "behang",
                         "curtain", "vorhang", "raffstore", "screen", "beschattung", "sonnenschutz", "shade"});
}
bool SlatWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"lamelle", "slat", "tilt", "winkel", "angle"});
}
bool PositionWords(const std::vector<std::string>& w) {
    return Any(w, {"position", "pos", "hoehe", "height", "fahrposition", "behanghoehe"});
}
bool ValveWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"stellwert", "ventil", "valve", "stellgroesse", "heizventil", "stellantrieb"});
}
bool TemperatureWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"temperatur", "temperature", "temp", "raumtemp", "isttemp", "solltemp"});
}
bool HumidityWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"feuchte", "luftfeuchte", "humidity", "feuchtigkeit", "rh"});
}
bool ContactWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"fenster", "window", "tuer", "door", "kontakt", "contact", "reed", "tor", "gate"});
}
bool PresenceWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"praesenz", "presence", "anwesenheit", "occupancy", "bewegung", "motion", "pir"});
}
bool AlarmWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"alarm", "rauch", "smoke", "wassermeld", "leck", "leak", "wasseralarm"});
}
bool LightWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"licht", "light", "lampe", "lamp", "leuchte", "spot", "led", "beleuchtung", "downlight",
                         "deckenl", "pendel", "dimmer", "wandl", "stehl", "strahler", "lighting", "lights"});
}
bool SocketWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"steckdose", "socket", "plug", "outlet"});
}
bool FanWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"luefter", "fan", "ventilator", "lueftung"});
}
bool SwitchWords(const std::vector<std::string>& w) {
    return Any(w, {"schalten", "switch", "switching", "ein", "aus", "on", "off", "an", "toggle", "schalt"});
}
bool DimValueWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"dimmwert", "helligkeit", "brightness", "dimwert", "wert", "value", "level"});
}
bool DimmingWords(const std::vector<std::string>& w) {
    return AnyPrefix(w, {"dimmen", "dimming", "relativ", "relative"});
}

KNXRole Stated(KNXRole command, bool status) {
    if (!status) return command;
    switch (command) {
        case KNXRole::Switch: return KNXRole::SwitchState;
        case KNXRole::Brightness: return KNXRole::BrightnessState;
        case KNXRole::Colour: return KNXRole::ColourState;
        case KNXRole::ColourTemp: return KNXRole::ColourTempState;
        case KNXRole::Position: return KNXRole::PositionState;
        case KNXRole::Slat: return KNXRole::SlatState;
        case KNXRole::Setpoint: return KNXRole::SetpointState;
        case KNXRole::HvacMode: return KNXRole::HvacModeState;
        default: return command;
    }
}

// A one-bit address that says nothing more than that it is one bit.
KNXRole BinaryRole(const std::vector<std::string>& w, bool status) {
    if (PresenceWords(w)) return KNXRole::Presence;
    if (AlarmWords(w)) return KNXRole::Alarm;
    if (BlindWords(w) && Any(w, kStop)) return KNXRole::StepStop;
    if (BlindWords(w) && !Any(w, kStatus)) return KNXRole::UpDown;
    if (ContactWords(w) && !SwitchWords(w) && !LightWords(w)) return KNXRole::Contact;
    return Stated(KNXRole::Switch, status);
}

enum class Kind { Light, Blind, Climate, Sensor, Unused };

Kind KindOf(KNXRole role) {
    switch (role) {
        case KNXRole::Switch: case KNXRole::SwitchState: case KNXRole::Brightness: case KNXRole::BrightnessState:
        case KNXRole::Dimming: case KNXRole::Colour: case KNXRole::ColourState: case KNXRole::ColourTemp:
        case KNXRole::ColourTempState:
            return Kind::Light;
        case KNXRole::UpDown: case KNXRole::StepStop: case KNXRole::Position: case KNXRole::PositionState:
        case KNXRole::Slat: case KNXRole::SlatState:
            return Kind::Blind;
        case KNXRole::Setpoint: case KNXRole::SetpointState: case KNXRole::HvacMode: case KNXRole::HvacModeState:
        case KNXRole::Heating:
            return Kind::Climate;
        case KNXRole::Temperature: case KNXRole::Humidity: case KNXRole::Illuminance: case KNXRole::Pressure:
        case KNXRole::AirQuality: case KNXRole::Power: case KNXRole::Energy: case KNXRole::Presence:
        case KNXRole::Contact: case KNXRole::Alarm:
            return Kind::Sensor;
        default:
            return Kind::Unused;
    }
}

// The words that say what an address does rather than which device it is
// for: what is left names the device.
bool RoleWord(const std::string& w) {
    static const WordSet roleWords = {
        "status", "state", "feedback", "rueckmeldung", "rm", "zustand", "stat", "fb", "response",
        "schalten", "switch", "switching", "ein", "aus", "on", "off", "an", "toggle", "schalt",
        "dimmen", "dimming", "relativ", "relative", "dimmwert", "helligkeit", "helligkeitswert", "brightness",
        "dimwert", "wert", "value", "level", "absolut", "absolute",
        "position", "pos", "hoehe", "height", "fahrposition", "behanghoehe", "lamelle", "lamellen", "slat",
        "slats", "tilt", "winkel", "angle", "lamellenposition", "lamellenwinkel",
        "up", "down", "auf", "ab", "fahren", "move", "langzeit", "lang", "updown", "aufab", "stop", "stopp",
        "step", "schritt", "kurzzeit", "kurz", "lamellenverstellung",
        "soll", "sollwert", "setpoint", "target", "solltemperatur", "basissollwert", "set", "ist", "istwert",
        "actual", "current", "measured", "isttemperatur", "aktuell", "temperatur", "temperature", "temp",
        "raumtemperatur", "betriebsart", "betriebsmodus", "mode", "modus", "hvac", "stellwert", "ventil", "valve",
        "stellgroesse", "farbe", "colour", "color", "rgb", "farbtemperatur", "kelvin", "tw", "luftfeuchte",
        "feuchte", "humidity", "feuchtigkeit", "leistung", "power", "wirkleistung", "energie", "energy",
        "zaehler", "zaehlerstand", "meter", "verbrauch", "consumption", "kwh", "wh", "w",
        "objekt", "object", "1bit", "8bit", "byte", "dpt",
    };
    return roleWords.count(w) != 0;
}

std::string Join(const std::vector<std::string>& words) {
    std::string out;
    for (const std::string& w : words) {
        if (!out.empty()) out += ' ';
        out += w;
    }
    return out;
}

// The name with its role words taken out, keeping the person's spelling:
// "Küche Decke Schalten" is "Küche Decke".
std::string DeviceName(const std::string& name) {
    std::vector<std::string> kept;
    std::string piece;
    auto flush = [&]() {
        if (piece.empty()) return;
        const auto lowered = Words(piece);
        bool role = !lowered.empty();
        for (const std::string& w : lowered) role = role && RoleWord(w);
        if (!role) kept.push_back(piece);
        piece.clear();
    };
    for (char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x80 && !std::isalnum(u) && c != '.') flush();
        else piece += c;
    }
    flush();
    return Join(kept);
}

// Which address of a device it is known by: the one a person would call
// the device, so its id stays the same when status addresses come and go.
const KNXRole kPrimaryOrder[] = {
    KNXRole::Switch, KNXRole::Brightness, KNXRole::Colour, KNXRole::ColourTemp, KNXRole::Dimming,
    KNXRole::UpDown, KNXRole::Position, KNXRole::StepStop, KNXRole::Slat, KNXRole::Setpoint,
    KNXRole::HvacMode, KNXRole::Temperature, KNXRole::Humidity, KNXRole::Illuminance, KNXRole::Pressure,
    KNXRole::AirQuality, KNXRole::Power, KNXRole::Energy, KNXRole::Presence, KNXRole::Contact, KNXRole::Alarm,
};

struct Group {
    std::string key;
    Kind kind = Kind::Unused;
    std::map<KNXRole, size_t> roles;   // role -> index into the objects
};

}  // namespace

const char* KNXRoleName(KNXRole role) {
    switch (role) {
        case KNXRole::Switch: return "switch";
        case KNXRole::SwitchState: return "switchState";
        case KNXRole::Brightness: return "brightness";
        case KNXRole::BrightnessState: return "brightnessState";
        case KNXRole::Dimming: return "dimming";
        case KNXRole::Colour: return "colour";
        case KNXRole::ColourState: return "colourState";
        case KNXRole::ColourTemp: return "colourTemp";
        case KNXRole::ColourTempState: return "colourTempState";
        case KNXRole::UpDown: return "upDown";
        case KNXRole::StepStop: return "stepStop";
        case KNXRole::Position: return "position";
        case KNXRole::PositionState: return "positionState";
        case KNXRole::Slat: return "slat";
        case KNXRole::SlatState: return "slatState";
        case KNXRole::Setpoint: return "setpoint";
        case KNXRole::SetpointState: return "setpointState";
        case KNXRole::HvacMode: return "hvacMode";
        case KNXRole::HvacModeState: return "hvacModeState";
        case KNXRole::Heating: return "heating";
        case KNXRole::Temperature: return "temperature";
        case KNXRole::Humidity: return "humidity";
        case KNXRole::Illuminance: return "illuminance";
        case KNXRole::Pressure: return "pressure";
        case KNXRole::AirQuality: return "airQuality";
        case KNXRole::Power: return "power";
        case KNXRole::Energy: return "energy";
        case KNXRole::Presence: return "presence";
        case KNXRole::Contact: return "contact";
        case KNXRole::Alarm: return "alarm";
        case KNXRole::Scene: return "scene";
        default: return "other";
    }
}

KNXRole KNXRoleOf(const KNXGroupObject& object) {
    const std::vector<std::string> w = Words(object.Name + " " + object.Description);
    const bool status = Any(w, kStatus);
    const int sub = object.DptSub;
    switch (object.DptMain) {
        case 1:
            switch (sub) {
                case 5: return KNXRole::Alarm;
                case 7: case 10: return KNXRole::StepStop;
                case 8: return KNXRole::UpDown;
                case 9: return ContactWords(w) ? KNXRole::Contact : KNXRole::UpDown;
                case 18: return KNXRole::Presence;
                case 19: return KNXRole::Contact;
                case 17: return KNXRole::Other;   // a trigger: no state to show
                default:
                    if (ValveWords(w)) return KNXRole::Heating;
                    return BinaryRole(w, status);
            }
        case 3:
            if (sub == 7) return KNXRole::Dimming;
            if (sub == 8) return KNXRole::StepStop;
            return BlindWords(w) ? KNXRole::StepStop : (DimmingWords(w) || LightWords(w)) ? KNXRole::Dimming
                                                                                       : KNXRole::Other;
        case 5:
            if (sub == 3) return Stated(KNXRole::Slat, status);
            if (sub == 1 || sub == 4 || sub < 0) {
                if (SlatWords(w)) return Stated(KNXRole::Slat, status);
                if (BlindWords(w) || PositionWords(w)) return Stated(KNXRole::Position, status);
                if (ValveWords(w)) return KNXRole::Heating;
                return Stated(KNXRole::Brightness, status);
            }
            return KNXRole::Other;
        case 7:
            return sub == 600 ? Stated(KNXRole::ColourTemp, status) : KNXRole::Other;
        case 9:
            switch (sub) {
                case 1:
                    if (Any(w, kSetpoint) && !Any(w, kMeasured)) return Stated(KNXRole::Setpoint, status);
                    return KNXRole::Temperature;
                case 4: return KNXRole::Illuminance;
                case 6: return KNXRole::Pressure;
                case 7: return KNXRole::Humidity;
                case 8: return KNXRole::AirQuality;
                case 24: return KNXRole::Power;
                case -1:
                    if (TemperatureWords(w) || Any(w, kSetpoint))
                        return (Any(w, kSetpoint) && !Any(w, kMeasured)) ? Stated(KNXRole::Setpoint, status)
                                                                         : KNXRole::Temperature;
                    if (HumidityWords(w)) return KNXRole::Humidity;
                    return KNXRole::Other;
                default: return KNXRole::Other;
            }
        case 13:
            return (sub == 10 || sub == 13) ? KNXRole::Energy : KNXRole::Other;
        case 14:
            if (sub == 56) return KNXRole::Power;
            if (sub == 68) return KNXRole::Temperature;
            return KNXRole::Other;
        case 17:
        case 18:
            return KNXRole::Scene;
        case 20:
            return sub == 102 ? Stated(KNXRole::HvacMode, status) : KNXRole::Other;
        case 232:
            return Stated(KNXRole::Colour, status);
        case 0:
            break;   // no type given: the name has to say
        default:
            return KNXRole::Other;
    }
    if (TemperatureWords(w)) {
        return (Any(w, kSetpoint) && !Any(w, kMeasured)) ? Stated(KNXRole::Setpoint, status) : KNXRole::Temperature;
    }
    if (HumidityWords(w)) return KNXRole::Humidity;
    if (SlatWords(w)) return Stated(KNXRole::Slat, status);
    if (BlindWords(w)) {
        if (PositionWords(w)) return Stated(KNXRole::Position, status);
        if (Any(w, kStop)) return KNXRole::StepStop;
        return status ? KNXRole::Other : KNXRole::UpDown;
    }
    if (DimmingWords(w)) return KNXRole::Dimming;
    if (DimValueWords(w) && (LightWords(w) || Any(w, {"dimmwert", "helligkeit", "brightness", "dimwert"})))
        return Stated(KNXRole::Brightness, status);
    if (PresenceWords(w) || AlarmWords(w) || ContactWords(w)) return BinaryRole(w, status);
    if (SwitchWords(w) || LightWords(w) || SocketWords(w) || FanWords(w)) return Stated(KNXRole::Switch, status);
    return KNXRole::Other;
}

void KNXRoleDatapointType(KNXRole role, int& main, int& sub) {
    switch (role) {
        case KNXRole::Switch: case KNXRole::SwitchState: main = 1, sub = 1; break;
        case KNXRole::Brightness: case KNXRole::BrightnessState: case KNXRole::Position:
        case KNXRole::PositionState: case KNXRole::Slat: case KNXRole::SlatState: case KNXRole::Heating:
            main = 5, sub = 1; break;
        case KNXRole::Dimming: main = 3, sub = 7; break;
        case KNXRole::Colour: case KNXRole::ColourState: main = 232, sub = 600; break;
        case KNXRole::ColourTemp: case KNXRole::ColourTempState: main = 7, sub = 600; break;
        case KNXRole::UpDown: main = 1, sub = 8; break;
        case KNXRole::StepStop: main = 1, sub = 7; break;
        case KNXRole::Setpoint: case KNXRole::SetpointState: case KNXRole::Temperature: main = 9, sub = 1; break;
        case KNXRole::HvacMode: case KNXRole::HvacModeState: main = 20, sub = 102; break;
        case KNXRole::Humidity: main = 9, sub = 7; break;
        case KNXRole::Illuminance: main = 9, sub = 4; break;
        case KNXRole::Pressure: main = 9, sub = 6; break;
        case KNXRole::AirQuality: main = 9, sub = 8; break;
        case KNXRole::Power: main = 14, sub = 56; break;
        case KNXRole::Energy: main = 13, sub = 13; break;
        case KNXRole::Presence: main = 1, sub = 18; break;
        case KNXRole::Contact: main = 1, sub = 19; break;
        case KNXRole::Alarm: main = 1, sub = 5; break;
        case KNXRole::Scene: main = 17, sub = 1; break;
        default: main = 0, sub = -1; break;
    }
}

std::vector<KNXDeviceModel> BuildKNXDeviceModels(const std::vector<KNXGroupObject>& objects) {
    std::vector<KNXRole> roles(objects.size());
    std::vector<std::string> baseKeys(objects.size());
    for (size_t i = 0; i < objects.size(); ++i) {
        const KNXGroupObject& o = objects[i];
        roles[i] = KNXRoleOf(o);
        if (!o.FunctionId.empty()) {
            baseKeys[i] = "f:" + o.FunctionId;
        } else {
            std::vector<std::string> kept;
            for (const std::string& w : Words(o.Name))
                if (!RoleWord(w)) kept.push_back(w);
            baseKeys[i] = "n:" + std::to_string(o.Address.Main) + "/" + std::to_string(o.Address.Middle) + ":" +
                          Join(kept);
        }
    }

    // Commands first, so a status joins the device it reports for; then
    // statuses and heating outputs; then measurements, which join a
    // thermostat (temperature, humidity) or a metered switch (power, energy)
    // of the same name, or stand alone as sensors.
    auto pass = [](KNXRole role) {
        switch (role) {
            case KNXRole::Switch: case KNXRole::Brightness: case KNXRole::Dimming: case KNXRole::Colour:
            case KNXRole::ColourTemp: case KNXRole::UpDown: case KNXRole::StepStop: case KNXRole::Position:
            case KNXRole::Slat: case KNXRole::Setpoint: case KNXRole::HvacMode:
                return 0;
            case KNXRole::SwitchState: case KNXRole::BrightnessState: case KNXRole::ColourState:
            case KNXRole::ColourTempState: case KNXRole::PositionState: case KNXRole::SlatState:
            case KNXRole::SetpointState: case KNXRole::HvacModeState: case KNXRole::Heating:
                return 1;
            default:
                return 2;
        }
    };
    std::vector<size_t> order(objects.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (pass(roles[a]) != pass(roles[b])) return pass(roles[a]) < pass(roles[b]);
        return objects[a].Address.Raw < objects[b].Address.Raw;
    });

    std::vector<Group> groups;
    for (size_t i : order) {
        const KNXRole role = roles[i];
        const Kind kind = KindOf(role);
        if (kind == Kind::Unused) continue;
        const std::string& key = baseKeys[i];
        Group* target = nullptr;
        if (kind == Kind::Sensor) {
            // A measurement joins a device of its name that can use it.
            for (Group& g : groups) {
                if (g.key != key || g.roles.count(role)) continue;
                const bool fits =
                    (g.kind == Kind::Climate && (role == KNXRole::Temperature || role == KNXRole::Humidity)) ||
                    (g.kind == Kind::Light && (role == KNXRole::Power || role == KNXRole::Energy)) ||
                    key.compare(0, 2, "f:") == 0;   // a function says what belongs together
                if (fits) {
                    target = &g;
                    break;
                }
            }
        } else {
            for (Group& g : groups) {
                if (g.key == key && (g.kind == kind || key.compare(0, 2, "f:") == 0) && !g.roles.count(role)) {
                    target = &g;
                    break;
                }
            }
        }
        if (!target) {
            groups.push_back(Group{key, kind, {}});
            target = &groups.back();
        }
        target->roles[role] = i;
    }

    std::vector<KNXDeviceModel> models;
    std::set<std::string> ids;
    for (const Group& g : groups) {
        KNXDeviceModel model;
        size_t primary = g.roles.begin()->second;
        for (KNXRole role : kPrimaryOrder) {
            if (auto it = g.roles.find(role); it != g.roles.end()) {
                primary = it->second;
                break;
            }
        }
        const KNXGroupObject& main = objects[primary];
        model.DeviceId = "knx-" + main.Address.ToString();
        if (!ids.insert(model.DeviceId).second) continue;
        for (const auto& [role, index] : g.roles) model.Roles[role] = objects[index].Address;

        // Its kind of device, which a function's roles decide as well as a
        // name's.
        auto has = [&](KNXRole r) { return g.roles.count(r) != 0; };
        std::vector<std::string> words;
        for (const auto& [role, index] : g.roles) {
            for (const std::string& w : Words(objects[index].Name + " " + objects[index].FunctionName + " " +
                                              objects[index].MainGroup + " " + objects[index].MiddleGroup))
                words.push_back(w);
        }
        if (has(KNXRole::Setpoint) || has(KNXRole::SetpointState) || has(KNXRole::HvacMode) ||
            has(KNXRole::HvacModeState)) {
            model.Category = SmartHomeDeviceCategory::Thermostat;
        } else if (has(KNXRole::UpDown) || has(KNXRole::Position) || has(KNXRole::PositionState) ||
                   has(KNXRole::StepStop) || has(KNXRole::Slat)) {
            model.Category = SmartHomeDeviceCategory::Blind;
        } else if (has(KNXRole::Brightness) || has(KNXRole::BrightnessState) || has(KNXRole::Dimming) ||
                   has(KNXRole::Colour) || has(KNXRole::ColourTemp)) {
            model.Category = SmartHomeDeviceCategory::Light;
        } else if (has(KNXRole::Switch) || has(KNXRole::SwitchState)) {
            const auto own = Words(main.Name + " " + main.FunctionName);
            if (SocketWords(own)) model.Category = SmartHomeDeviceCategory::Plug;
            else if (FanWords(own)) model.Category = SmartHomeDeviceCategory::Fan;
            else if (LightWords(own) || LightWords(words)) model.Category = SmartHomeDeviceCategory::Light;
            else if (SocketWords(words)) model.Category = SmartHomeDeviceCategory::Plug;
            else model.Category = SmartHomeDeviceCategory::Switch;
        } else if (has(KNXRole::Heating)) {
            model.Category = SmartHomeDeviceCategory::Thermostat;
        } else {
            model.Category = SmartHomeDeviceCategory::Sensor;
            const KNXRole r = g.roles.begin()->first;
            const auto own = Words(main.Name);
            switch (r) {
                case KNXRole::Temperature: model.SensorType = SmartHomeSensorType::Temperature; break;
                case KNXRole::Humidity: model.SensorType = SmartHomeSensorType::Humidity; break;
                case KNXRole::Illuminance: model.SensorType = SmartHomeSensorType::Light; break;
                case KNXRole::Pressure: model.SensorType = SmartHomeSensorType::Pressure; break;
                case KNXRole::AirQuality: model.SensorType = SmartHomeSensorType::AirQuality; break;
                case KNXRole::Power: case KNXRole::Energy: model.SensorType = SmartHomeSensorType::Power; break;
                case KNXRole::Presence: model.SensorType = SmartHomeSensorType::Motion; break;
                case KNXRole::Contact: model.SensorType = SmartHomeSensorType::Contact; break;
                case KNXRole::Alarm:
                    model.SensorType = AnyPrefix(own, {"rauch", "smoke"})        ? SmartHomeSensorType::Smoke
                                       : AnyPrefix(own, {"wasser", "water", "leck", "leak"}) ? SmartHomeSensorType::Water
                                                                                  : SmartHomeSensorType::Unknown;
                    break;
                default: break;
            }
        }

        // Its name: a function's, or the main address's without the words
        // for what that address does, or its middle group's.
        if (!main.FunctionName.empty()) model.Name = main.FunctionName;
        else if (model.Category == SmartHomeDeviceCategory::Sensor) model.Name = main.Name;
        else model.Name = DeviceName(main.Name);
        if (model.Name.empty()) model.Name = main.MiddleGroup;
        if (model.Name.empty()) model.Name = main.Name;
        if (model.Name.empty()) model.Name = "KNX " + main.Address.ToString();
        for (const auto& [role, index] : g.roles) {
            if (!objects[index].Room.empty()) {
                model.Room = objects[index].Room;
                break;
            }
        }
        models.push_back(std::move(model));
    }
    return models;
}

}  // namespace SmartHome
}  // namespace UltraCanvas

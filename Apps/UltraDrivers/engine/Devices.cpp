// Apps/UltraDrivers/engine/Devices.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "Devices.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <sstream>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDrivers {
namespace {

constexpr uint16_t kHp = 0x03f0;

// What makes a maker's name the same in all the ways it is written.
struct MakerName {
    const char* written;
    const char* key;
};
const MakerName kMakerNames[] = {
    { "hewlett-packard", "hp" }, { "hewlett packard", "hp" }, { "hp", "hp" },
    { "seiko epson", "epson" }, { "epson", "epson" },
    { "samsung electronics", "samsung" }, { "samsung", "samsung" },
    { "konica minolta", "minolta" }, { "konica", "minolta" }, { "minolta", "minolta" },
    { "fuji xerox", "fujixerox" }, { "fujixerox", "fujixerox" }, { "xerox", "xerox" },
    { "oki data corp", "oki" }, { "okidata", "oki" }, { "oki data", "oki" }, { "oki", "oki" },
    { "lexmark international", "lexmark" }, { "lexmark", "lexmark" },
    { "kyocera mita", "kyocera" }, { "kyocera", "kyocera" },
    { "eastman kodak", "kodak" }, { "kodak", "kodak" },
};

std::string ReadLine(const fs::path& file) {
    std::ifstream in(file);
    std::string line;
    std::getline(in, line);
    return std::string(Trim(line));
}

std::string ReadAll(const fs::path& file) {
    std::ifstream in(file);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

int Hex(const std::string& text) {
    try { return std::stoi(text, nullptr, 16); } catch (...) { return 0; }
}

// Cuts the maker off the front of `text` and returns its key.
std::string TakeMaker(std::string& text) {
    const std::string lower = ToLowerCase(text);
    for (const MakerName& name : kMakerNames) {
        const size_t length = std::string(name.written).size();
        if (lower.rfind(name.written, 0) != 0) continue;
        if (lower.size() > length && std::isalnum(static_cast<unsigned char>(lower[length]))) continue;
        text.erase(0, length);
        return name.key;
    }
    const size_t end = std::min(text.size(), text.find(' '));
    text.erase(0, end);
    // "Canon,Inc." and "Canon" are one maker.
    const auto other = [](unsigned char c) { return !std::isalnum(c); };
    return lower.substr(0, std::find_if(lower.begin(), lower.begin() + static_cast<long>(end), other) - lower.begin());
}

// One value of an IEEE 1284 id, under any of its names.
std::string IdValue(const std::string& id, std::initializer_list<const char*> names) {
    std::istringstream fields(id);
    for (std::string field; std::getline(fields, field, ';');) {
        const size_t colon = field.find(':');
        if (colon == std::string::npos) continue;
        const std::string name(Trim(field.substr(0, colon)));
        for (const char* wanted : names)
            if (name == wanted) return std::string(Trim(field.substr(colon + 1)));
    }
    return {};
}

std::string DecodeUri(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            out += static_cast<char>(Hex(text.substr(i + 1, 2)));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

std::string PrinterMaker(const UsbDevice& device) {
    std::string maker = IdValue(device.printerId, { "MFG", "MANUFACTURER" });
    if (maker.empty()) maker = device.maker;
    if (maker.empty())
        if (const Maker* known = FindMaker(device.vendor)) maker = known->name;
    return maker;
}

std::string PrinterName(const UsbDevice& device) {
    const std::string model = IdValue(device.printerId, { "MDL", "MODEL" });
    return model.empty() ? device.name : model;
}

// "Brother HL-2030 series", the maker said once.
std::string FullName(const UsbDevice& device) {
    const std::string maker = PrinterMaker(device), name = PrinterName(device);
    if (name.empty()) return maker;
    std::string rest = name, makerText = maker;
    return maker.empty() || TakeMaker(rest) == TakeMaker(makerText) ? name : maker + " " + name;
}

bool IsQueueOf(const PrintQueue& queue, const UsbDevice& device) {
    // usb://Brother/HL-2030%20series?serial=C7J123456   hp:/usb/LaserJet_1020?serial=JL0VQ5B
    const bool usb = queue.uri.rfind("usb://", 0) == 0, hp = queue.uri.rfind("hp:/usb/", 0) == 0;
    if (!usb && !hp) return false;
    const std::string uri = DecodeUri(queue.uri);
    const size_t query = uri.find('?'), serial = uri.find("serial=");
    if (serial != std::string::npos && !device.serial.empty()) {
        const size_t from = serial + 7;
        return uri.substr(from, uri.find('&', from) - from) == device.serial;
    }
    std::string maker = "HP", model = uri.substr(usb ? 6 : 8, query == std::string::npos ? query : query - (usb ? 6 : 8));
    if (usb) {
        const size_t slash = model.find('/');
        maker = model.substr(0, slash);
        model = slash == std::string::npos ? std::string() : model.substr(slash + 1);
    }
    return ModelKey(maker, model) == ModelKey(PrinterMaker(device), PrinterName(device));
}

// Which of several drivers for one printer: those written for the maker's own
// printers first, then the makers' own files for printers that understand
// PostScript or PDF, then what OpenPrinting recommends. Lower is better.
int DriverRank(const PrinterModel& model) {
    static const char* const kOrder[] = {
        "escpr:", "brlaser", "ptouch:", "dymo:", "splix", "hpcups", "hplip:", "m2300w:", "min12xxw", "sag-gdi",
        "fujixerox:", "c2esp", "cjet", "oki", "foo2zjs:", "openprinting-ppds:"
    };
    int rank = 0;
    for (const char* name : kOrder) {
        if (model.driver.find(name) != std::string::npos) return rank;
        ++rank;
    }
    if (model.text.find("(recommended)") != std::string::npos) return rank;
    return model.driver.rfind("gutenprint", 0) == 0 ? rank + 1 : rank + 2;
}

bool NeedsMakersFile(const PrinterModel& model) {
    return model.text.find("requires proprietary plugin") != std::string::npos;
}

std::string QueueName(const std::string& device, const std::vector<PrintQueue>& queues) {
    std::string base;
    for (const char c : device) {
        const bool keep = std::isalnum(static_cast<unsigned char>(c)) || c == '-';
        if (keep) base += c;
        else if (!base.empty() && base.back() != '_') base += '_';
    }
    while (!base.empty() && base.back() == '_') base.pop_back();
    if (base.empty() || base[0] == '-') base = "Printer" + base;
    std::string name = base;
    for (int n = 2; std::any_of(queues.begin(), queues.end(), [&](const PrintQueue& q) { return q.name == name; }); ++n)
        name = base + "_" + std::to_string(n);
    return name;
}

Device JudgePrinter(const UsbDevice& usb, const Computer& computer, bool speaksIpp) {
    Device device;
    device.name = FullName(usb);
    device.serial = usb.serial;
    const Maker* maker = FindMaker(usb.vendor);
    if (maker) device.website = maker->website;
    // What it understands it says itself; the list knows it where it does not.
    const std::string key = ModelKey(PrinterMaker(usb), PrinterName(usb));
    const auto known = std::find_if(computer.printers.begin(), computer.printers.end(),
                                    [&](const KnownPrinter& printer) { return printer.key == key; });
    const bool listed = known != computer.printers.end();
    std::vector<std::string> languages = ParseCommandSet(IdValue(usb.printerId, { "CMD", "COMMAND SET" }));
    if (languages.empty() && listed) languages = known->languages;
    device.languages = DescribeLanguages(languages, languages.empty() && listed && known->makersLanguage);
    for (const PrintQueue& queue : computer.queues) {
        if (!IsQueueOf(queue, usb)) continue;
        device.queue = queue.name;
        device.state = DeviceState::Ready;
        return device;
    }

    const auto state = [&](const std::string& package) {
        const auto found = computer.packages.find(package);
        return found == computer.packages.end() ? PackageState::NotListed : found->second;
    };
    // Packages not in the lists are asked for all the same: a computer that
    // never read its lists has none, and the helper reads them first.
    const auto want = [&](const std::string& package) {
        if (state(package) != PackageState::Installed) device.packages.push_back(package);
    };
    if (!computer.hasPrinting) {
        want("cups");
        want("cups-client");
    }
    if (speaksIpp) {
        device.driverless = true;
        want("ipp-usb");
        want("sane-airscan");
        device.state = device.packages.empty() ? DeviceState::WorksAlone : DeviceState::NeedsPackages;
        return device;
    }
    if (computer.isPrintingOff) {
        device.state = DeviceState::PrintingOff;
        return device;
    }
    if (const PrinterModel* driver = FindDriver(usb, computer.models)) {
        device.driver = driver->driver;
        device.through = WayOfModel(*driver).through;
        device.queue = QueueName(device.name, computer.queues);
        device.state = NeedsMakersFile(*driver) ? DeviceState::NeedsMakersFile : DeviceState::CanSetUp;
        if (device.state == DeviceState::NeedsMakersFile) want("hplip");
        return device;
    }
    // The list names the one package; without it, all that may have the driver.
    if (listed && !known->way.packages.empty()) {
        for (const std::string& package : known->way.packages) want(package);
        device.through = known->way.through;
    } else {
        if (maker)
            for (const std::string& package : maker->packages) want(package);
        for (const std::string& package : GeneralPrinterPackages()) want(package);
    }
    device.state = device.packages.empty() ? DeviceState::NoDriver : DeviceState::NeedsPackages;
    return device;
}

} // namespace

// ===== READING =====

std::vector<UsbDevice> ReadUsbDevices(const std::string& folder) {
    std::map<std::string, UsbDevice> devices;
    std::error_code error;
    std::vector<fs::path> interfaces;
    for (const auto& entry : fs::directory_iterator(PathFromUtf8(folder), error)) {
        const std::string name = PathToUtf8(entry.path().filename());
        if (name.find(':') != std::string::npos) {   // "1-2:1.0": an interface of the device "1-2"
            interfaces.push_back(entry.path());
            continue;
        }
        if (!fs::exists(entry.path() / "idVendor", error)) continue;
        UsbDevice& device = devices[name];
        device.vendor = static_cast<uint16_t>(Hex(ReadLine(entry.path() / "idVendor")));
        device.product = static_cast<uint16_t>(Hex(ReadLine(entry.path() / "idProduct")));
        device.maker = ReadLine(entry.path() / "manufacturer");
        device.name = ReadLine(entry.path() / "product");
        device.serial = ReadLine(entry.path() / "serial");
    }
    std::sort(interfaces.begin(), interfaces.end());
    for (const fs::path& path : interfaces) {
        const std::string name = PathToUtf8(path.filename());
        const auto device = devices.find(name.substr(0, name.find(':')));
        if (device == devices.end()) continue;
        device->second.interfaces.push_back({ Hex(ReadLine(path / "bInterfaceClass")),
                                              Hex(ReadLine(path / "bInterfaceSubClass")),
                                              Hex(ReadLine(path / "bInterfaceProtocol")) });
        const std::string id = ReadLine(path / "ieee1284_id");
        if (!id.empty()) device->second.printerId = id;
    }
    std::vector<UsbDevice> out;
    for (auto& [name, device] : devices) out.push_back(std::move(device));
    return out;
}

std::vector<PrinterModel> ParsePrinterModels(const std::string& lpinfo) {
    std::vector<PrinterModel> models;
    std::istringstream in(lpinfo);
    for (std::string line; std::getline(in, line);) {
        const size_t space = line.find(' ');
        if (space == std::string::npos) continue;
        PrinterModel model;
        model.driver = line.substr(0, space);
        model.text = line.substr(space + 1);
        if (model.driver == "everywhere" || model.driver == "raw") continue;
        static const std::string kFoomatic = "Foomatic/";
        if (const size_t at = model.text.find(kFoomatic); at != std::string::npos) {
            const size_t from = at + kFoomatic.size();
            if (!IsUsableDriver(model.text.substr(from, model.text.find(' ', from) - from))) continue;
        }
        // What follows the model's name is about the driver.
        std::string name = model.text;
        for (const char* about : { ",", " - CUPS", " Foomatic/", " Postscript", " PostScript", " (recommended)", " hpijs",
                                   " BR-Script", " (KPDL)" })
            name = name.substr(0, name.find(about));
        for (const char* kind : { " PDF", " PXL", " PS", " PPD", " AiO" }) {
            const std::string end = kind;
            if (name.size() > end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0)
                name.erase(name.size() - end.size());
        }
        // HP's files carry a number of their own: "LaserJet 4600 v3010.107".
        if (const size_t at = name.rfind(" v"); at != std::string::npos && at + 2 < name.size() &&
                name.find_first_not_of("0123456789.", at + 2) == std::string::npos)
            name.erase(at);
        name = std::string(Trim(name));
        model.name = name;
        const std::string maker = TakeMaker(name);
        model.key = ModelKey(maker, name);
        models.push_back(std::move(model));
    }
    return models;
}

std::vector<PrintQueue> ParseQueues(const std::string& lpstat) {
    // "device for Brother_HL-2030: usb://Brother/HL-2030%20series?serial=..."
    static const std::string kStart = "device for ";
    std::vector<PrintQueue> queues;
    std::istringstream in(lpstat);
    for (std::string line; std::getline(in, line);) {
        const size_t colon = line.find(": ");
        if (line.rfind(kStart, 0) != 0 || colon == std::string::npos) continue;
        queues.push_back({ line.substr(kStart.size(), colon - kStart.size()), line.substr(colon + 2) });
    }
    return queues;
}

std::set<uint32_t> ParseScannerIds(const std::string& hwdb) {
    // "usb:v04A9p2220*"
    std::set<uint32_t> ids;
    std::istringstream in(hwdb);
    for (std::string line; std::getline(in, line);) {
        if (line.rfind("usb:v", 0) != 0 || line.size() < 14 || line[9] != 'p') continue;
        ids.insert(static_cast<uint32_t>(Hex(line.substr(5, 4))) << 16 | static_cast<uint32_t>(Hex(line.substr(10, 4))));
    }
    return ids;
}

Computer ReadComputer() {
    Computer computer;
    computer.usb = ReadUsbDevices("/sys/bus/usb/devices");
    const auto run = [](const std::string& tool, const char* option) -> std::string {
        const std::string path = FindTool(tool);
        if (path.empty()) return {};
        const ProcessOutput out = RunProcessCaptured({ path, option }, {}, { { "LC_ALL", "C" } });
        return std::string(out.standardOutput.begin(), out.standardOutput.end());
    };
    computer.hasPrinting = !FindTool("lpinfo").empty() && !FindTool("lpadmin").empty();
    computer.queues = ParseQueues(run("lpstat", "-v"));
    std::vector<std::string> packages = { "cups", "cups-client", "hplip", kPrinterListPackage };
    for (const DriverSet& set : DriverSets()) packages.push_back(set.package);
    // Asked side by side: lpinfo and apt take a second or two each.
    std::future<PackageStates> states = std::async(std::launch::async, [&packages]() { return GetPackageStates(packages); });
    // CUPS names at least "everywhere", also without a single driver.
    const std::string models = run("lpinfo", "-m");
    computer.isPrintingOff = computer.hasPrinting && models.empty();
    computer.models = ParsePrinterModels(models);
    computer.printers = ReadPrinterList();
    AddModels(computer.printers, computer.models);
    for (const char* file : { "/usr/lib/udev/hwdb.d/20-sane.hwdb", "/lib/udev/hwdb.d/20-sane.hwdb" }) {
        computer.scanners = ParseScannerIds(ReadAll(file));
        if (!computer.scanners.empty()) break;
    }
    computer.packages = states.get();
    return computer;
}

// ===== JUDGING =====

std::string ModelKey(const std::string& maker, const std::string& model) {
    std::string makerText = maker, name(Trim(model));
    const std::string makerKey = TakeMaker(makerText);
    std::string withoutMaker = name;
    if (TakeMaker(withoutMaker) == makerKey) name = withoutMaker;
    // "LBP6030/6040/6018L" is several models: the first.
    name = name.substr(0, name.find('/'));
    std::string key = makerKey + "|";
    std::istringstream words(ToLowerCase(name));
    for (std::string word; words >> word;) {
        for (size_t at; (at = word.find('_')) != std::string::npos;) word.erase(at, 1);
        if (word == "series" || word == "printer") continue;
        if (word == "professional") word = "pro";
        for (const char c : word)
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '+') key += c;
    }
    return key;
}

std::string ModelKey(const std::string& name) {
    std::string model(Trim(name));
    const std::string maker = TakeMaker(model);
    return ModelKey(maker, model);
}

bool IsUsableDriver(const std::string& driver) {
    static const std::set<std::string> gone = { "Postscript1", "bj10", "cp50", "sipixa6.upp" };
    return driver.rfind("hpijs", 0) != 0 && !gone.count(driver);
}

const PrinterModel* BestModel(const std::vector<const PrinterModel*>& models) {
    const PrinterModel* best = nullptr;
    const PrinterModel* makersFile = nullptr;
    for (const PrinterModel* model : models) {
        if (!best || DriverRank(*model) < DriverRank(*best)) best = model;
        if (!makersFile && NeedsMakersFile(*model)) makersFile = model;
    }
    // A printer that gets its own software from a file of the maker needs it
    // with every driver, also those that do not say so.
    return makersFile && !NeedsMakersFile(*best) ? makersFile : best;
}

const PrinterModel* FindDriver(const UsbDevice& device, const std::vector<PrinterModel>& models) {
    const std::string key = ModelKey(PrinterMaker(device), PrinterName(device));
    if (key.empty() || key.back() == '|') return nullptr;
    std::vector<const PrinterModel*> fitting;
    for (const PrinterModel& model : models)
        if (model.key == key) fitting.push_back(&model);
    return BestModel(fitting);
}

std::vector<Device> JudgeDevices(const Computer& computer) {
    std::vector<Device> devices;
    std::set<std::string> queuesShown;
    for (const UsbDevice& usb : computer.usb) {
        const auto has = [&](int deviceClass, int subClass, int protocol) {
            return std::any_of(usb.interfaces.begin(), usb.interfaces.end(), [&](const UsbInterface& i) {
                return i.deviceClass == deviceClass && (subClass < 0 || i.subClass == subClass) &&
                       (protocol < 0 || i.protocol == protocol);
            });
        };
        const bool printer = has(7, -1, -1);
        const bool speaksIpp = has(7, 1, 4) || (usb.vendor == kHp && has(0xff, 9, 1));
        if (printer) {
            devices.push_back(JudgePrinter(usb, computer, speaksIpp));
            if (!devices.back().queue.empty()) queuesShown.insert(devices.back().queue);
        }

        const bool known = computer.scanners.count(static_cast<uint32_t>(usb.vendor) << 16 | usb.product) != 0;
        const bool hpScanner = usb.vendor == kHp && printer && !speaksIpp && has(0xff, 0xcc, 0);
        const bool callsItselfScanner = ToLowerCase(usb.name).find("scan") != std::string::npos;
        if (!known && !hpScanner && !callsItselfScanner) continue;
        Device device;
        device.scanner = true;
        device.name = FullName(usb);
        device.serial = usb.serial;
        if (const Maker* maker = FindMaker(usb.vendor)) device.website = maker->website;
        const auto hpaio = computer.packages.find("libsane-hpaio");
        if (known || (hpScanner && hpaio != computer.packages.end() && hpaio->second == PackageState::Installed)) {
            device.state = DeviceState::Ready;
        } else if (hpScanner) {
            device.state = DeviceState::NeedsPackages;
            device.packages = { "libsane-hpaio" };
        }
        devices.push_back(std::move(device));
    }
    // Printers on the network, or set up and switched off now.
    for (const PrintQueue& queue : computer.queues) {
        if (queuesShown.count(queue.name)) continue;
        Device device;
        device.name = queue.name;
        for (char& c : device.name) if (c == '_') c = ' ';
        device.state = DeviceState::Ready;
        device.queue = queue.name;
        devices.push_back(std::move(device));
    }
    return devices;
}

std::string DescribeDevice(const Device& device) {
    switch (device.state) {
        case DeviceState::Ready:
            return device.scanner ? Tr("Scanner: ready, programs can scan with it")
                                  : Tr("Printer: set up, programs can print on it");
        case DeviceState::WorksAlone:
            return Tr("Needs no driver: programs find it on their own");
        case DeviceState::CanSetUp:
            return Tr("Printer: its driver is here, but it is not set up yet");
        case DeviceState::NeedsPackages:
            if (device.driverless) return Tr("Needs no driver of its own, only the service that talks to such devices");
            return device.scanner ? Tr("Scanner: its driver is not installed")
                                  : Tr("Printer: a driver is missing");
        case DeviceState::NeedsMakersFile:
            return Tr("Printer: besides the driver it needs a file that only HP gives out. HP's program hp-plugin "
                      "fetches it.");
        case DeviceState::PrintingOff:
            return Tr("Printer: CUPS, the printing system, is not running. Restarting the computer starts it.");
        case DeviceState::NoDriver:
            return device.scanner ? Tr("Scanner: no driver known here. The maker may have one.")
                                  : Tr("Printer: no driver known here. The maker may have one.");
    }
    return {};
}

} // namespace UltraDrivers

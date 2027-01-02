// Apps/UltraDrivers/engine/PrinterList.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "PrinterList.h"

#include "Devices.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <tinyxml2.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDrivers {
namespace {

constexpr const char* kOldList = "foomatic-db-compressed-ppds";
constexpr const char* kMakersFiles = "openprinting-ppds";

// The programs that translate a page for a printer, by what OpenPrinting's and
// CUPS' names of their drivers contain.
struct Translator {
    const char* mark;
    const char* name;
    std::vector<std::string> packages;
};
const std::vector<Translator>& Translators() {
    static const std::vector<Translator> translators = {
        { "gutenprint", "Gutenprint", { "printer-driver-gutenprint" } },
        { "gimp-print", "Gutenprint", { "printer-driver-gutenprint" } },
        { "hplip", "HPLIP", { "printer-driver-hpcups", "printer-driver-postscript-hp" } },
        { "hpcups", "HPLIP", { "printer-driver-hpcups" } },
        { "escpr", "Epson ESC/P-R", { "printer-driver-escpr" } },
        { "brlaser", "brlaser", { "printer-driver-brlaser" } },
        { "splix", "SpliX", { "printer-driver-splix" } },
        { "ptouch", "ptouch", { "printer-driver-ptouch" } },
        { "dymo", "Dymo", { "printer-driver-dymo" } },
        { "c2esp", "c2esp", { "printer-driver-c2esp" } },
        { "sag-gdi", "sag-gdi", { "printer-driver-sag-gdi" } },
        { "fujixerox", "Fuji Xerox", { "printer-driver-fujixerox" } },
        { "okidata", "Oki", { "printer-driver-oki" } },
        { "indexbraille", "Index Braille", { "printer-driver-indexbraille" } },
        { "foo2", "Ghostscript + foo2zjs", { "printer-driver-foo2zjs" } },
        { "m2300w", "Ghostscript + m2300w", { "printer-driver-m2300w" } },
        { "m2400w", "Ghostscript + m2300w", { "printer-driver-m2300w" } },
        { "pxljr", "Ghostscript + pxljr", { "printer-driver-pxljr" } },
        { "min12xxw", "Ghostscript + min12xxw", { "printer-driver-min12xxw", kOldList } },
        { "pnm2ppa", "Ghostscript + pnm2ppa", { "printer-driver-pnm2ppa", kOldList } },
        { "cjet", "Ghostscript + cjet", { "printer-driver-cjet", kOldList } },
        { "c2050", "Ghostscript + c2050", { "printer-driver-c2050", kOldList } },
    };
    return translators;
}

bool StartsWith(const std::string& text, const char* start) { return text.rfind(start, 0) == 0; }
bool EndsWith(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// Only the letters and digits, small: "HL-2030" and "hl 2030" are one.
std::string Plain(const std::string& text) {
    std::string out;
    for (const char c : ToLowerCase(text)) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) || byte >= 0x80 || c == '+') out += c;
    }
    return out;
}

// Whether each word stands at the start of a part of the name: "20" in "HL-2030",
// not in "1020".
bool BeginParts(const std::string& name, const std::vector<std::string>& words) {
    std::string plain;
    std::vector<bool> begins;
    bool part = true;
    for (const char c : name) {
        const std::string one = Plain(std::string(1, c));
        if (one.empty()) {
            part = true;
            continue;
        }
        plain += one;
        begins.push_back(part);
        part = false;
    }
    return std::all_of(words.begin(), words.end(), [&](const std::string& word) {
        for (size_t at = plain.find(word); at != std::string::npos; at = plain.find(word, at + 1))
            if (begins[at]) return true;
        return false;
    });
}

std::string ChildText(const tinyxml2::XMLElement* parent, const char* name) {
    const tinyxml2::XMLElement* child = parent ? parent->FirstChildElement(name) : nullptr;
    const char* text = child ? child->GetText() : nullptr;
    return text ? std::string(Trim(text)) : std::string();
}

void ReadLanguages(const tinyxml2::XMLElement* lang, KnownPrinter& printer) {
    static const std::pair<const char*, const char*> kNames[] = {
        { "postscript", "PostScript" }, { "pdf", "PDF" }, { "pcl", "PCL" }, { "escp", "ESC/P" },
        { "hpgl2", "HP-GL/2" }, { "tiff", "TIFF" },
    };
    if (!lang) return;
    for (const auto& [tag, name] : kNames) {
        const tinyxml2::XMLElement* entry = lang->FirstChildElement(tag);
        if (!entry) continue;
        const char* level = entry->Attribute("level");
        std::string text = level ? std::string(Trim(level)) : std::string();
        text = text.substr(0, text.find_first_of("?(,/"));   // "5e (gray", "3?": what is certain
        text = std::string(Trim(text));
        printer.languages.push_back(text.empty() ? name : std::string(name) + " " + text);
    }
    printer.makersLanguage = lang->FirstChildElement("proprietary") != nullptr;
}

} // namespace

// ===== THE WAY TO THE PRINTER =====

PrintWay WayOfDriver(const std::string& driver) {
    // "Postscript-Kyocera", "pxlmono-Ricoh": files from the makers, and for
    // some a general one as well.
    if (StartsWith(driver, "PDF-")) return { "CUPS (PDF)", { kMakersFiles } };
    if (driver == "Postscript") return { "CUPS (PostScript)", { kOldList } };
    if (StartsWith(driver, "Postscript")) return { "CUPS (PostScript)", { kMakersFiles, kOldList } };
    if (StartsWith(driver, "pxl") && driver.find('-') != std::string::npos)
        return { "CUPS + Ghostscript", { kMakersFiles } };
    // "epson-201113w": one of Epson's own packages. The free one has the same
    // driver for two in five of their printers.
    if (StartsWith(driver, "epson-") && driver != "epson-escpr")
        return { "CUPS + Epson ESC/P-R", { "printer-driver-escpr" }, true };
    for (const Translator& translator : Translators())
        if (driver.find(translator.mark) != std::string::npos)
            return { std::string("CUPS + ") + translator.name, translator.packages };
    return {};
}

PrintWay WayOfModel(const PrinterModel& model) {
    static const std::string kFoomatic = "Foomatic/";
    if (const size_t at = model.text.find(kFoomatic); at != std::string::npos) {
        const size_t from = at + kFoomatic.size();
        const PrintWay way = WayOfDriver(model.text.substr(from, model.text.find(' ', from) - from));
        return way.through.empty() ? PrintWay{ "CUPS + Ghostscript", { kOldList } } : way;
    }
    if (StartsWith(model.driver, "postscript-hp:")) return { "CUPS (PostScript)", { "printer-driver-postscript-hp" } };
    if (StartsWith(model.driver, kMakersFiles)) {
        if (EndsWith(model.text, " PDF")) return { "CUPS (PDF)", { kMakersFiles } };
        if (EndsWith(model.text, " PXL")) return { "CUPS + Ghostscript", { kMakersFiles } };
        return { "CUPS (PostScript)", { kMakersFiles } };
    }
    const PrintWay way = WayOfDriver(model.driver);
    return way.through.empty() ? PrintWay{ "CUPS", {} } : way;
}

// ===== THE LIST =====

std::vector<KnownPrinter> ReadPrinterList(const std::string& folder) {
    const fs::path root = PathFromUtf8(folder);
    std::error_code error;
    // The drivers Ghostscript has in itself: those described in a file of
    // their own, without a program of another package.
    std::unordered_set<std::string> ghostscript;
    for (const auto& entry : fs::directory_iterator(root / "driver", error)) {
        const std::string driver = PathToUtf8(entry.path().stem());
        if (IsUsableDriver(driver)) ghostscript.insert(driver);
    }

    std::vector<KnownPrinter> printers;
    for (const auto& entry : fs::directory_iterator(root / "printer", error)) {
        if (entry.path().extension() != ".xml") continue;
        tinyxml2::XMLDocument document;
        if (document.LoadFile(PathToUtf8(entry.path()).c_str()) != tinyxml2::XML_SUCCESS) continue;
        const tinyxml2::XMLElement* root = document.FirstChildElement("printer");
        const std::string maker = ChildText(root, "make"), model = ChildText(root, "model");
        if (maker.empty() || model.empty()) continue;

        KnownPrinter printer;
        printer.name = maker + " " + model;
        printer.key = ModelKey(maker, model);
        printer.searchText = Plain(printer.name);
        ReadLanguages(root->FirstChildElement("lang"), printer);
        const std::string grade = ChildText(root, "functionality");
        printer.grade = grade == "A" ? Grade::Fully : grade == "B" ? Grade::Mostly : grade == "D" ? Grade::Partly
                      : grade == "F" ? Grade::Not : Grade::Unknown;

        // The one OpenPrinting recommends, then the others in its order.
        std::vector<std::string> drivers = { ChildText(root, "driver") };
        if (const tinyxml2::XMLElement* all = root->FirstChildElement("drivers"))
            for (const tinyxml2::XMLElement* driver = all->FirstChildElement("driver"); driver;
                 driver = driver->NextSiblingElement("driver"))
                drivers.push_back(ChildText(driver, "id"));
        for (const std::string& driver : drivers) {
            if (driver.empty() || !IsUsableDriver(driver)) continue;
            PrintWay way = WayOfDriver(driver);
            if (way.through.empty() && ghostscript.count(driver)) way = { "CUPS + Ghostscript", { kOldList } };
            if (way.through.empty() || (way.perhaps && !printer.way.through.empty())) continue;
            printer.way = std::move(way);
            if (!printer.way.perhaps) break;
        }
        printers.push_back(std::move(printer));
    }
    return printers;
}

void AddModels(std::vector<KnownPrinter>& printers, const std::vector<PrinterModel>& models) {
    std::unordered_map<std::string, std::vector<const PrinterModel*>> byKey;
    for (const PrinterModel& model : models) byKey[model.key].push_back(&model);
    std::unordered_set<std::string> named;
    for (KnownPrinter& printer : printers) {
        named.insert(printer.key);
        const auto found = byKey.find(printer.key);
        if (found == byKey.end()) continue;
        printer.driverHere = true;
        printer.way = WayOfModel(*BestModel(found->second));
    }
    for (const PrinterModel& model : models) {
        if (!named.insert(model.key).second) continue;
        KnownPrinter printer;
        printer.name = model.name;
        printer.key = model.key;
        printer.searchText = Plain(model.name);
        printer.driverHere = true;
        printer.way = WayOfModel(*BestModel(byKey[model.key]));
        printers.push_back(std::move(printer));
    }
}

std::vector<const KnownPrinter*> SearchPrinters(const std::vector<KnownPrinter>& printers, const std::string& query) {
    std::string text = ToLowerCase(query);
    for (const char* written : { "hewlett-packard", "hewlett packard" })
        if (const size_t at = text.find(written); at != std::string::npos) text.replace(at, 15, "hp");
    std::vector<std::string> words;
    std::istringstream in(text);
    for (std::string word; in >> word;)
        if (word = Plain(word); !word.empty()) words.push_back(word);

    std::vector<const KnownPrinter*> found;
    if (words.empty()) return found;
    std::unordered_set<const KnownPrinter*> first;
    for (const KnownPrinter& printer : printers)
        if (std::all_of(words.begin(), words.end(), [&](const std::string& word) {
                return printer.searchText.find(word) != std::string::npos;
            }))
            found.push_back(&printer);
    for (const KnownPrinter* printer : found)
        if (BeginParts(printer->name, words)) first.insert(printer);
    std::sort(found.begin(), found.end(), [&](const KnownPrinter* a, const KnownPrinter* b) {
        if (first.count(a) != first.count(b)) return first.count(a) > first.count(b);
        return UltraLocalisation::CompareNatural(a->name, b->name) < 0;
    });
    return found;
}

// ===== THE LANGUAGES =====

std::vector<std::string> ParseCommandSet(const std::string& commands) {
    std::vector<std::string> languages;
    const auto add = [&](const char* name) {
        if (std::find(languages.begin(), languages.end(), name) == languages.end()) languages.push_back(name);
    };
    std::istringstream in(ToLowerCase(commands));
    for (std::string word; std::getline(in, word, ',');) {
        word = std::string(Trim(word));
        if (StartsWith(word, "postscript") || word == "ps" || word == "ps3" || StartsWith(word, "brscript") || word == "kpdl")
            add("PostScript");
        else if (word == "pclxl" || word == "pcl6" || word == "pxl") add("PCL 6");
        else if (StartsWith(word, "pcl")) add("PCL");
        else if (word == "pdf") add("PDF");
        else if (StartsWith(word, "escp")) add("ESC/P");
        else if (StartsWith(word, "hpgl")) add("HP-GL/2");
        else if (word == "urf") add("AirPrint");
        else if (word == "pwgraster" || word == "pwg") add("PWG Raster");
    }
    return languages;
}

std::string DescribeLanguages(const std::vector<std::string>& languages, bool makersLanguage) {
    std::string text;
    for (const std::string& language : languages) text += (text.empty() ? "" : ", ") + language;
    if (makersLanguage) text += (text.empty() ? "" : ", ") + Tr("a language of its maker");
    return text;
}

std::string DescribeGrade(Grade grade) {
    switch (grade) {
        case Grade::Fully:   return Tr("works fully");
        case Grade::Mostly:  return Tr("works mostly");
        case Grade::Partly:  return Tr("works in part");
        case Grade::Not:     return Tr("does not print");
        case Grade::Unknown: break;
    }
    return {};
}

} // namespace UltraDrivers

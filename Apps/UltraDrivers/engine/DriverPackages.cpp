// Apps/UltraDrivers/engine/DriverPackages.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "DriverPackages.h"

#include "UltraCanvasConfig.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>

#include <grp.h>
#include <unistd.h>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDrivers {
namespace {

std::string Text(const ProcessOutput& out) {
    return std::string(out.standardOutput.begin(), out.standardOutput.end());
}

const std::vector<std::pair<std::string, std::string>> kEnglish = { { "LC_ALL", "C" } };

std::vector<std::string> Lines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

std::string HelperPath() {
    // pkexec compares the path with the one in the polkit action, links resolved.
    std::error_code error;
    const fs::path path = fs::canonical(PathFromUtf8(GetResourcesDir() + "media/UltraDrivers/ultradrivers-helper"), error);
    return error ? std::string() : PathToUtf8(path);
}

// CUPS lets the members of this group change its printers without a password.
bool IsPrinterAdministrator() {
    if (geteuid() == 0) return true;
    const group* lpadmin = getgrnam("lpadmin");
    if (!lpadmin) return false;
    const gid_t wanted = lpadmin->gr_gid;
    std::vector<gid_t> groups(static_cast<size_t>(std::max(0, getgroups(0, nullptr))));
    const int count = getgroups(static_cast<int>(groups.size()), groups.data());
    return std::find(groups.begin(), groups.begin() + std::max(0, count), wanted) != groups.begin() + std::max(0, count);
}

Outcome RunHelper(std::vector<std::string> arguments, bool asAdministrator,
                  const std::function<void(const std::string&)>& onLine = {}) {
    Outcome outcome;
    const std::string helper = HelperPath();
    if (helper.empty()) {
        outcome.error = "media/UltraDrivers/ultradrivers-helper is missing";
        return outcome;
    }
    arguments.insert(arguments.begin(), helper);
    const bool ask = asAdministrator && geteuid() != 0;
    if (ask) {
        const std::string pkexec = FindTool("pkexec");
        if (pkexec.empty()) {
            outcome.error = "pkexec is not installed";
            return outcome;
        }
        arguments.insert(arguments.begin(), pkexec);
    }

    std::string pending;
    const ProcessOutput run = RunProcessCaptured(arguments, {}, {},
        [&](const char* data, size_t size, bool fromStandardError) {
            if (fromStandardError || !onLine) return;
            pending.append(data, size);
            for (size_t end; (end = pending.find('\n')) != std::string::npos; pending.erase(0, end + 1))
                onLine(pending.substr(0, end));
        });
    outcome.ok = run.Succeeded();
    // 126: the person closed the password window; 127: the password was wrong,
    // or pkexec itself failed, which then says why.
    outcome.refused = ask && run.started &&
                      (run.exitCode == 126 ||
                       (run.exitCode == 127 && run.standardError.find("Not authorized") != std::string::npos));
    if (!outcome.ok) outcome.error = run.started ? run.standardError : run.error;
    while (!outcome.error.empty() && outcome.error.back() == '\n') outcome.error.pop_back();
    return outcome;
}

} // namespace

// ===== WHAT THERE IS =====

std::vector<DriverSet> DriverSets() {
    return {
        { "Brother", Tr("Laser printers"), "printer-driver-brlaser" },
        { "Brother", Tr("Label printers") + " (P-touch, QL)", "printer-driver-ptouch" },
        { "Canon", Tr("Laser printers") + " (LBP)", "printer-driver-cjet" },
        { "Canon, Epson", Tr("Inkjet and photo printers, also older ones"), "printer-driver-gutenprint" },
        { "Dymo", Tr("Label printers"), "printer-driver-dymo" },
        { "Epson", Tr("Inkjet printers"), "printer-driver-escpr" },
        { "Fuji Xerox", Tr("Laser printers"), "printer-driver-fujixerox" },
        { "HP", Tr("Inkjet and laser printers"), "printer-driver-hpcups" },
        { "HP", Tr("PostScript printers"), "printer-driver-postscript-hp" },
        { "HP", Tr("Scanners in all-in-one printers"), "libsane-hpaio" },
        { "HP, Konica Minolta", Tr("Small laser printers"), "printer-driver-foo2zjs" },
        { "HP", "DeskJet 710C - 820C, 1000C", "printer-driver-pnm2ppa" },
        { "HP", "Color LaserJet 3500, 3550, 3600", "printer-driver-pxljr" },
        { "Index Braille", Tr("Braille printers"), "printer-driver-indexbraille" },
        { "Kodak", Tr("All-in-one printers") + " (ESP)", "printer-driver-c2esp" },
        { "Konica Minolta", Tr("Laser printers") + " (magicolor 2300W, 2400W)", "printer-driver-m2300w" },
        { "Lexmark", "Color Jetprinter 2050", "printer-driver-c2050" },
        { "Konica Minolta", Tr("Laser printers") + " (PagePro 12xxW - 14xxW)", "printer-driver-min12xxw" },
        { "Oki", Tr("Laser and dot-matrix printers"), "printer-driver-oki" },
        { "Ricoh", Tr("Laser printers") + " (Aficio SP 1000S, SP 1100S)", "printer-driver-sag-gdi" },
        { "Samsung, Xerox", Tr("Laser printers"), "printer-driver-splix" },
        { "", Tr("PostScript and PCL printers of many makers"), "openprinting-ppds" },
        { "", Tr("Older printers of many makers"), "foomatic-db-compressed-ppds" },
        { "", Tr("USB printers and scanners that need no driver"), "ipp-usb" },
        { "", Tr("Network scanners that need no driver"), "sane-airscan" },
    };
}

static const std::vector<Maker>& Makers() {
    static const std::vector<Maker> makers = {
        { 0x04f9, "Brother", { "printer-driver-brlaser", "printer-driver-ptouch" }, "https://www.brother.com" },
        { 0x04a9, "Canon", { "printer-driver-gutenprint", "printer-driver-cjet" }, "https://www.canon.com" },
        { 0x413c, "Dell", { "printer-driver-splix", "printer-driver-foo2zjs", "printer-driver-fujixerox" },
          "https://www.dell.com" },
        { 0x0922, "Dymo", { "printer-driver-dymo" }, "https://www.dymo.com" },
        { 0x04b8, "Epson", { "printer-driver-escpr", "printer-driver-gutenprint" }, "https://www.epson.com" },
        { 0x0550, "Fuji Xerox", { "printer-driver-fujixerox" }, "https://www.fujifilm.com" },
        { 0x03f0, "HP", { "printer-driver-hpcups", "printer-driver-postscript-hp", "printer-driver-foo2zjs" },
          "https://www.hp.com" },
        { 0x040a, "Kodak", { "printer-driver-c2esp", "printer-driver-gutenprint" }, "https://www.kodak.com" },
        { 0x132b, "Konica Minolta", { "printer-driver-m2300w", "printer-driver-foo2zjs", "printer-driver-min12xxw" },
          "https://www.konicaminolta.com" },
        { 0x0686, "Minolta", { "printer-driver-min12xxw", "printer-driver-m2300w", "printer-driver-foo2zjs" },
          "https://www.konicaminolta.com" },
        { 0x0482, "Kyocera", {}, "https://www.kyoceradocumentsolutions.com" },
        { 0x043d, "Lexmark", { "printer-driver-c2050" }, "https://www.lexmark.com" },
        { 0x06bc, "Oki", { "printer-driver-oki" }, "https://www.oki.com" },
        { 0x04da, "Panasonic", {}, "https://www.panasonic.com" },
        { 0x232b, "Pantum", {}, "https://www.pantum.com" },
        { 0x05ca, "Ricoh", { "printer-driver-sag-gdi" }, "https://www.ricoh.com" },
        { 0x04e8, "Samsung", { "printer-driver-splix", "printer-driver-foo2zjs" }, "https://www.samsung.com" },
        { 0x04dd, "Sharp", {}, "https://global.sharp" },
        { 0x0924, "Xerox", { "printer-driver-splix", "printer-driver-foo2zjs" }, "https://www.xerox.com" },
        { 0x0a5f, "Zebra", {}, "https://www.zebra.com" },
    };
    return makers;
}

const Maker* FindMaker(uint16_t usbVendor) {
    for (const Maker& maker : Makers())
        if (maker.usbVendor == usbVendor) return &maker;
    return nullptr;
}

const Maker* FindMaker(const std::string& printer) {
    const std::string name = ToLowerCase(printer);
    for (const Maker& maker : Makers())
        if (name.rfind(ToLowerCase(maker.name) + " ", 0) == 0) return &maker;
    return nullptr;
}

const std::vector<std::string>& GeneralPrinterPackages() {
    static const std::vector<std::string> packages = { "openprinting-ppds", "foomatic-db-compressed-ppds" };
    return packages;
}

// ===== WHAT IS HERE =====

std::string FindTool(const std::string& name) {
    const char* path = std::getenv("PATH");
    std::istringstream folders(std::string(path ? path : "") + ":/usr/sbin:/sbin:/usr/bin:/bin");
    for (std::string folder; std::getline(folders, folder, ':');) {
        if (folder.empty()) continue;
        const std::string candidate = folder + "/" + name;
        if (access(candidate.c_str(), X_OK) == 0) return candidate;
    }
    return {};
}

bool CanInstall() {
    return !FindTool("apt-get").empty() && !FindTool("apt-cache").empty() && !FindTool("dpkg-query").empty();
}

PackageStates GetPackageStates(const std::vector<std::string>& packages) {
    if (packages.empty() || !CanInstall()) return {};
    std::vector<std::string> query = { FindTool("dpkg-query"), "-W", "-f=${Package}\t${db:Status-Status}\n" };
    std::vector<std::string> policy = { FindTool("apt-cache"), "policy" };
    query.insert(query.end(), packages.begin(), packages.end());
    policy.insert(policy.end(), packages.begin(), packages.end());
    return ParsePackageStates(packages, Text(RunProcessCaptured(query, {}, kEnglish)),
                              Text(RunProcessCaptured(policy, {}, kEnglish)));
}

uint64_t MeasureDownload(const std::vector<std::string>& packages) {
    // One name apt does not know would spoil the answer for the others.
    std::vector<std::string> command = { FindTool("apt-get"), "install", "--print-uris", "-qq", "-y",
                                         "-o", "Debug::NoLocking=1" };
    const size_t bare = command.size();
    for (const auto& [name, state] : GetPackageStates(packages))
        if (state == PackageState::Available) command.push_back(name);
    return command.size() == bare ? 0 : ParseDownloadSize(Text(RunProcessCaptured(command, {}, kEnglish)));
}

// ===== DOING IT =====

Outcome InstallPackages(const std::vector<std::string>& packages,
                        const std::function<void(const Progress&)>& onProgress) {
    std::vector<std::string> arguments = { "install" };
    arguments.insert(arguments.end(), packages.begin(), packages.end());
    return RunHelper(std::move(arguments), true, [&](const std::string& line) {
        Progress progress;
        if (onProgress && ParseProgressLine(line, progress)) onProgress(progress);
    });
}

Outcome SetUpPrinter(const std::string& serial, const std::string& queue, const std::string& driver) {
    return RunHelper({ "printer", serial, queue, driver }, !IsPrinterAdministrator());
}

// ===== READING WHAT THE TOOLS PRINT =====

PackageStates ParsePackageStates(const std::vector<std::string>& asked, const std::string& dpkgQuery,
                                 const std::string& aptPolicy) {
    PackageStates states;
    for (const std::string& name : asked) states[name] = PackageState::NotListed;

    std::string name;
    for (const std::string& line : Lines(aptPolicy)) {
        if (!line.empty() && line[0] != ' ') name = line.substr(0, line.find(':'));
        const size_t candidate = line.find("Candidate: ");
        if (candidate != std::string::npos && line.find("(none)", candidate) == std::string::npos && states.count(name))
            states[name] = PackageState::Available;
    }
    for (const std::string& line : Lines(dpkgQuery)) {
        const size_t tab = line.find('\t');
        if (tab != std::string::npos && line.substr(tab + 1) == "installed" && states.count(line.substr(0, tab)))
            states[line.substr(0, tab)] = PackageState::Installed;
    }
    return states;
}

uint64_t ParseDownloadSize(const std::string& printUris) {
    // 'http://deb.debian.org/.../hplip_3.22.10_amd64.deb' hplip_3.22.10_amd64.deb 205996 SHA256:...
    uint64_t sum = 0;
    for (const std::string& line : Lines(printUris)) {
        if (line.empty() || line[0] != '\'') continue;
        std::istringstream words(line.substr(std::min(line.size(), line.find('\'', 1) + 1)));
        std::string file;
        uint64_t size = 0;
        if (words >> file >> size) sum += size;
    }
    return sum;
}

bool ParseProgressLine(const std::string& line, Progress& out) {
    if (line == "step:lists") {
        out = { Progress::Step::Lists, -1 };
        return true;
    }
    if (line == "step:packages") {
        out = { Progress::Step::Download, -1 };
        return true;
    }
    // dlstatus:<number>:<percent>:<text>   pmstatus:<package>:<percent>:<text>
    const bool download = line.rfind("dlstatus:", 0) == 0;
    if (!download && line.rfind("pmstatus:", 0) != 0) return false;
    const size_t second = line.find(':', 9);
    if (second == std::string::npos) return false;
    const std::string percent = line.substr(second + 1, line.find(':', second + 1) - second - 1);
    double value = 0;
    std::istringstream number(percent);
    number.imbue(std::locale::classic());
    if (!(number >> value)) return false;
    out = { download ? Progress::Step::Download : Progress::Step::Install, std::clamp(value / 100.0, 0.0, 1.0) };
    return true;
}

} // namespace UltraDrivers

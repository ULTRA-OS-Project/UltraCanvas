// Apps/UltraDrivers/engine/DriverPackages.h
// The packages UltraDrivers installs, and the system's package manager behind
// it: apt, on Debian and the systems made from it (Ubuntu, Mint, ULTRA OS).
// On any other Linux CanInstall() is false and the program only says what is
// missing.
//
// Everything that needs the administrator is done by one small script,
// media/UltraDrivers/ultradrivers-helper, started through pkexec, which asks
// for the password. The script takes only the packages named here.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace UltraDrivers {

// ===== WHAT THERE IS =====
struct DriverSet {
    std::string maker;                  // "Brother"; empty for the sets of many makers
    std::string what;                   // "Laser printers", for the person
    std::string package;
};
// Every printer and scanner driver UltraDrivers knows, by maker.
std::vector<DriverSet> DriverSets();

struct Maker {
    uint16_t usbVendor;
    const char* name;
    std::vector<std::string> packages;  // its printer drivers
    const char* website;
};
// The maker behind a USB vendor number; null for one not known.
const Maker* FindMaker(uint16_t usbVendor);
// The maker a printer's name begins with: "Brother HL-2030".
const Maker* FindMaker(const std::string& printer);
// PostScript and PCL printers of every maker.
const std::vector<std::string>& GeneralPrinterPackages();

// ===== WHAT IS HERE =====
enum class PackageState { NotListed, Available, Installed };
using PackageStates = std::map<std::string, PackageState>;

// A program's path, looked for in PATH and in the sbin folders, which a
// person's PATH leaves out on Debian. Empty when it is not there.
std::string FindTool(const std::string& name);

bool CanInstall();
PackageStates GetPackageStates(const std::vector<std::string>& packages);
// What installing them downloads, in bytes, with all they need. 0 when the
// system cannot say (no package lists yet).
uint64_t MeasureDownload(const std::vector<std::string>& packages);

// ===== DOING IT =====
struct Progress {
    enum class Step { Lists, Download, Install };
    Step step = Step::Lists;
    double fraction = -1;               // 0..1 of this step; negative = not known
};

struct Outcome {
    bool ok = false;
    bool refused = false;               // the password was not given
    std::string error;                  // what the system said, in English
};

// Both wait until it is done, so never on the UI thread. `onProgress` is
// called on the calling thread.
Outcome InstallPackages(const std::vector<std::string>& packages,
                        const std::function<void(const Progress&)>& onProgress = {});
// The driver is a name of `lpinfo -m`; the serial number may be empty when
// this is the only printer on USB.
Outcome SetUpPrinter(const std::string& serial, const std::string& queue, const std::string& driver);

// ===== READING WHAT THE TOOLS PRINT (tested on their own) =====
// `dpkg-query -W -f='${Package}\t${db:Status-Status}\n'` and `apt-cache policy`.
PackageStates ParsePackageStates(const std::vector<std::string>& asked, const std::string& dpkgQuery,
                                 const std::string& aptPolicy);
// `apt-get install --print-uris`.
uint64_t ParseDownloadSize(const std::string& printUris);
// One line of the helper; false for a line that says nothing of the progress.
bool ParseProgressLine(const std::string& line, Progress& out);

} // namespace UltraDrivers

// Tests/UltraDriversTests.cpp
// UltraDrivers' engine: what the system's tools print, read back; what each
// printer and scanner still needs; and the script that installs, run with
// stand-ins for apt and CUPS, so nothing is installed here.
// Author: UltraCanvas Framework / ULTRA OS

#include "Devices.h"
#include "DriverlessList.h"
#include "DriverPackages.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

using namespace UltraCanvas;
using namespace UltraDrivers;
namespace fs = std::filesystem;

static int failures = 0;

#define CHECK(condition) \
    do { if (!(condition)) { std::printf("  FAIL line %d: %s\n", __LINE__, #condition); ++failures; } } while (0)
#define CHECK_TEXT(got, wanted) \
    do { const std::string g = (got), w = (wanted); \
         if (g != w) { std::printf("  FAIL line %d: \"%s\", wanted \"%s\"\n", __LINE__, g.c_str(), w.c_str()); ++failures; } } while (0)

static void Write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file) << text;
}

// Lines of a real `lpinfo -m`.
static const char* const kModels =
    "foomatic-db-compressed-ppds:0/ppd/foomatic-ppd/Brother-HL-2030-hl1250.ppd Brother HL-2030 Foomatic/hl1250 (recommended)\n"
    "drv:///brlaser.drv/br2030.ppd Brother HL-2030 series, using brlaser v6\n"
    "drv:///splix-samsung.drv/ml1640.ppd Samsung ML-1640, 2.0.0\n"
    "drv:///splix-xerox.drv/ph3117.ppd Xerox Phaser 3117, 2.0.0\n"
    "escpr:0/cups/model/epson-inkjet-printer-escpr/Epson-XP-4100_Series-epson-escpr-en.ppd EPSON XP-4100 Series , Epson Inkjet Printer Driver (ESC/P-R) for Linux\n"
    "gutenprint.5.3://bjc-iP4200-series/expert Canon iP4200 series - CUPS+Gutenprint v5.3.4\n"
    "foo2zjs:0/ppd/foo2zjs/HP-LaserJet_Pro_P1102.ppd HP LaserJet Pro P1102 Foomatic/foo2zjs-z2 (recommended)\n"
    "drv:///hpcups.drv/hp-laserjet_professional_p1102.ppd HP LaserJet Professional p1102, hpcups 3.23.12, requires proprietary plugin\n"
    "drv:///hpcups.drv/hp-deskjet_3050.ppd HP Deskjet 3050 j610 Series, hpcups 3.23.12\n"
    "everywhere IPP Everywhere\n";

static UsbDevice Printer(uint16_t vendor, const std::string& maker, const std::string& name,
                         const std::string& serial = "X1") {
    UsbDevice device;
    device.vendor = vendor;
    device.product = 1;
    device.maker = maker;
    device.name = name;
    device.serial = serial;
    device.interfaces = { { 7, 1, 2 } };
    return device;
}

static void TestPackages() {
    std::printf("Packages\n");
    const PackageStates states = ParsePackageStates({ "hplip", "ipp-usb", "nosuch", "gone" },
        "ipp-usb\tinstalled\ngone\tconfig-files\n",
        "hplip:\n  Installed: (none)\n  Candidate: 3.22.10+dfsg0-8.1\n  Version table:\n"
        "ipp-usb:\n  Installed: 0.9.24-2\n  Candidate: 0.9.24-2\n"
        "gone:\n  Installed: (none)\n  Candidate: (none)\n");
    CHECK(states.at("hplip") == PackageState::Available);
    CHECK(states.at("ipp-usb") == PackageState::Installed);
    CHECK(states.at("nosuch") == PackageState::NotListed);
    CHECK(states.at("gone") == PackageState::NotListed);

    CHECK(ParseDownloadSize("'http://a.b/x/hplip_3.22.10_amd64.deb' hplip_3.22.10_amd64.deb 205996 SHA256:00\n"
                            "'http://a.b/x/hplip-data_3_all.deb' hplip-data_3_all.deb 1000 \nE: nothing\n") == 206996);
    CHECK(ParseDownloadSize("") == 0);

    Progress progress;
    CHECK(ParseProgressLine("step:lists", progress) && progress.step == Progress::Step::Lists && progress.fraction < 0);
    CHECK(ParseProgressLine("dlstatus:1:25.5000:Retrieving file 1 of 3 (2s remaining)", progress) &&
          progress.step == Progress::Step::Download && progress.fraction > 0.254 && progress.fraction < 0.256);
    CHECK(ParseProgressLine("pmstatus:libfoo:60.0000:Installing libfoo:amd64", progress) &&
          progress.step == Progress::Step::Install && progress.fraction == 0.6);
    CHECK(!ParseProgressLine("Reading package lists...", progress));
    CHECK(!ParseProgressLine("pmstatus:", progress));
}

static void TestNames() {
    std::printf("Names of printers\n");
    CHECK_TEXT(ModelKey("Hewlett-Packard", "HP LaserJet Professional P1102"), "hp|laserjetprop1102");
    CHECK_TEXT(ModelKey("HP", "LaserJet Pro P1102"), "hp|laserjetprop1102");
    CHECK_TEXT(ModelKey("Brother", "HL-2030 series"), "brother|hl2030");
    CHECK_TEXT(ModelKey("Samsung Electronics Co., Ltd.", "ML-1640 Series"), "samsung|ml1640");
    CHECK_TEXT(ModelKey("Canon,Inc.", "LBP6030/6040/6018L"), "canon|lbp6030");
    CHECK(ModelKey("HP", "LaserJet 1020") != ModelKey("HP", "LaserJet 1020 Plus"));

    const std::vector<PrinterModel> models = ParsePrinterModels(kModels);
    CHECK(models.size() == 9);
    const auto driver = [&](const UsbDevice& device) {
        const PrinterModel* found = FindDriver(device, models);
        return found ? found->driver : std::string();
    };
    CHECK_TEXT(driver(Printer(0x04f9, "Brother", "HL-2030 series")), "drv:///brlaser.drv/br2030.ppd");
    CHECK_TEXT(driver(Printer(0x04e8, "Samsung Electronics Co., Ltd.", "ML-1640 Series")), "drv:///splix-samsung.drv/ml1640.ppd");
    CHECK_TEXT(driver(Printer(0x04a9, "Canon", "iP4200")), "gutenprint.5.3://bjc-iP4200-series/expert");
    CHECK_TEXT(driver(Printer(0x04f9, "Brother", "HL-9999")), "");
    CHECK_TEXT(driver(Printer(0x04f9, "", "")), "");
    // The names in the printer's own id count, not USB's.
    UsbDevice epson = Printer(0x04b8, "EPSON", "USB2.0 MFP(Hi-Speed)");
    epson.printerId = "MFG:EPSON;CMD:ESCPL2,BDC,D4;MDL:XP-4100 Series;CLS:PRINTER;";
    CHECK(driver(epson).rfind("escpr:", 0) == 0);
    // With any driver this one needs HP's file.
    CHECK(driver(Printer(0x03f0, "Hewlett-Packard", "HP LaserJet Professional P1102")).find("hpcups") != std::string::npos);

    const std::vector<PrintQueue> queues = ParseQueues(
        "device for Office: ipp://printer.local:631/ipp/print\ndevice for HL: usb://Brother/HL-2030%20series?serial=C7J1\nlpstat: x\n");
    CHECK(queues.size() == 2 && queues[1].name == "HL" && queues[1].uri == "usb://Brother/HL-2030%20series?serial=C7J1");

    const std::set<uint32_t> ids = ParseScannerIds("# file\nusb:v04A9p2220*\n libsane_matched=yes\n\nusb:v04F9p2038*\n");
    CHECK(ids.size() == 2 && ids.count(0x04a92220u) && ids.count(0x04f92038u));
}

static void TestDevices(const fs::path& folder) {
    std::printf("What each device needs\n");
    // The USB tree of Linux: a device, its interfaces beside it.
    const fs::path bus = folder / "devices";
    Write(bus / "1-1" / "idVendor", "04f9\n");
    Write(bus / "1-1" / "idProduct", "0027\n");
    Write(bus / "1-1" / "manufacturer", "Brother\n");
    Write(bus / "1-1" / "product", "HL-2030 series\n");
    Write(bus / "1-1" / "serial", "C7J123456\n");
    Write(bus / "1-1:1.0" / "bInterfaceClass", "07\n");
    Write(bus / "1-1:1.0" / "bInterfaceSubClass", "01\n");
    Write(bus / "1-1:1.0" / "bInterfaceProtocol", "02\n");
    Write(bus / "1-1:1.0" / "ieee1284_id", "MFG:Brother;CMD:PJL,HBP;MDL:HL-2030 series;CLS:PRINTER;\n");
    Write(bus / "1-2" / "idVendor", "046d\n");
    Write(bus / "1-2" / "product", "Mouse\n");
    Write(bus / "1-2:1.0" / "bInterfaceClass", "03\n");
    Write(bus / "usb1" / "idVendor", "1d6b\n");
    Computer computer;
    computer.usb = ReadUsbDevices(PathToUtf8(bus));
    CHECK(computer.usb.size() == 3);
    CHECK(ReadUsbDevices(PathToUtf8(folder / "none")).empty());

    // No printing system: everything is missing, the makers' drivers first.
    std::vector<Device> devices = JudgeDevices(computer);
    CHECK(devices.size() == 1);
    CHECK_TEXT(devices[0].name, "Brother HL-2030 series");
    CHECK(devices[0].state == DeviceState::NeedsPackages);
    CHECK(devices[0].packages == (std::vector<std::string>{ "cups", "cups-client", "printer-driver-brlaser",
                                                            "printer-driver-ptouch", "openprinting-ppds",
                                                            "foomatic-db-compressed-ppds" }));

    // CUPS is here but does not answer: that, and not "no driver".
    computer.hasPrinting = computer.isPrintingOff = true;
    CHECK(JudgeDevices(computer)[0].state == DeviceState::PrintingOff);
    computer.isPrintingOff = false;

    // The driver is here: to be set up, under a name that is free.
    computer.hasPrinting = true;
    computer.models = ParsePrinterModels(kModels);
    computer.queues = { { "Brother_HL-2030_series", "ipp://elsewhere/print" } };
    devices = JudgeDevices(computer);
    CHECK(devices.size() == 2);   // the network's printer is listed too
    CHECK(devices[0].state == DeviceState::CanSetUp);
    CHECK_TEXT(devices[0].driver, "drv:///brlaser.drv/br2030.ppd");
    CHECK_TEXT(devices[0].queue, "Brother_HL-2030_series_2");
    CHECK_TEXT(devices[0].serial, "C7J123456");
    CHECK(devices[1].state == DeviceState::Ready);

    // Set up: by its serial number, and not by another one's.
    computer.queues = { { "Desk", "usb://Brother/HL-2030%20series?serial=C7J123456" } };
    devices = JudgeDevices(computer);
    CHECK(devices.size() == 1 && devices[0].state == DeviceState::Ready && devices[0].queue == "Desk");
    computer.queues = { { "Desk", "usb://Brother/HL-2030%20series?serial=OTHER" } };
    CHECK(JudgeDevices(computer)[0].state == DeviceState::CanSetUp);
    computer.queues = { { "Desk", "usb://Brother/HL-2030%20series" } };
    CHECK(JudgeDevices(computer)[0].state == DeviceState::Ready);
    computer.queues.clear();

    // All packages of its maker are here and none has it: the maker's turn.
    computer.usb = { Printer(0x04f9, "Brother", "HL-9999") };
    for (const char* name : { "printer-driver-brlaser", "printer-driver-ptouch", "openprinting-ppds",
                              "foomatic-db-compressed-ppds" })
        computer.packages[name] = PackageState::Installed;
    devices = JudgeDevices(computer);
    CHECK(devices[0].state == DeviceState::NoDriver && devices[0].website == "https://www.brother.com");

    // HP's file.
    computer.usb = { Printer(0x03f0, "Hewlett-Packard", "HP LaserJet Professional P1102") };
    devices = JudgeDevices(computer);
    CHECK(devices[0].state == DeviceState::NeedsMakersFile);
    CHECK(devices[0].packages == std::vector<std::string>{ "hplip" });
    CHECK_TEXT(devices[0].name, "HP LaserJet Professional P1102");

    // IPP over USB: only the service that speaks it.
    UsbDevice modern = Printer(0x04a9, "Canon", "TS5300 series");
    modern.interfaces.push_back({ 7, 1, 4 });
    computer.usb = { modern };
    devices = JudgeDevices(computer);
    CHECK(devices[0].state == DeviceState::NeedsPackages);
    CHECK(devices[0].packages == (std::vector<std::string>{ "ipp-usb", "sane-airscan" }));
    computer.packages["ipp-usb"] = computer.packages["sane-airscan"] = PackageState::Installed;
    CHECK(JudgeDevices(computer)[0].state == DeviceState::WorksAlone);

    // Scanners: one SANE knows, one it does not, HP's all-in-one.
    UsbDevice flat;
    flat.vendor = 0x04a9;
    flat.product = 0x2220;
    flat.maker = "Canon";
    flat.name = "CanoScan";
    flat.interfaces = { { 0xff, 0xff, 0xff } };
    UsbDevice unknown = flat;
    unknown.product = 0x9999;
    UsbDevice camera = flat;
    camera.product = 0x3333;
    camera.name = "EOS 80D";
    computer.usb = { flat, unknown, camera };
    computer.scanners = { 0x04a92220u };
    devices = JudgeDevices(computer);
    CHECK(devices.size() == 2);
    CHECK(devices[0].scanner && devices[0].state == DeviceState::Ready);
    CHECK_TEXT(devices[0].name, "Canon CanoScan");
    CHECK(devices[1].scanner && devices[1].state == DeviceState::NoDriver);

    UsbDevice allInOne = Printer(0x03f0, "HP", "Deskjet 3050 J610 series");
    allInOne.interfaces.push_back({ 0xff, 0xcc, 0 });
    computer.usb = { allInOne };
    devices = JudgeDevices(computer);
    CHECK(devices.size() == 2);
    CHECK(!devices[0].scanner && devices[0].state == DeviceState::CanSetUp);
    CHECK(devices[1].scanner && devices[1].packages == std::vector<std::string>{ "libsane-hpaio" });
    computer.packages["libsane-hpaio"] = PackageState::Installed;
    CHECK(JudgeDevices(computer)[1].state == DeviceState::Ready);
    for (const Device& device : devices) CHECK(!DescribeDevice(device).empty());
}

// A stand-in for a tool of the system: writes what it was called with.
static void StandIn(const fs::path& bin, const std::string& name, const std::string& body) {
    Write(bin / name, "#!/bin/sh\necho \"" + name + " $*\" >> \"$CALLS\"\n" + body + "\n");
    fs::permissions(bin / name, fs::perms::owner_all);
}

static void TestHelper(const fs::path& folder) {
    std::printf("The installing script\n");
    const fs::path bin = folder / "bin", calls = folder / "calls";
    StandIn(bin, "apt-get",
            "case $1 in update) echo lists ;; install)\n"
            "  echo 'dlstatus:1:50.0:Retrieving' >&3; echo 'pmstatus:x:100.0:Installed' >&3; echo unpacking\n"
            "  case $* in *broken*) echo 'E: it is broken'; exit 100 ;; esac ;; esac");
    StandIn(bin, "apt-cache", "case $3 in *nosuch*) exit 100 ;; esac; case $2 in *nosuch*) exit 100 ;; esac");
    StandIn(bin, "lpinfo", "echo 'network ipp'; echo \"$PRINTERS\"");
    StandIn(bin, "lpadmin", "");
    StandIn(bin, "lpstat", "echo 'no system default destination'");
    std::string printers = "direct usb://Brother/HL-2030%20series?serial=C7J1\ndirect usb://Samsung/ML-1640?serial=S2";
    const auto run = [&](std::vector<std::string> arguments) {
        fs::remove(calls);
        arguments.insert(arguments.begin(), ULTRADRIVERS_HELPER);
        return RunProcessCaptured(arguments, {}, { { "PATH", PathToUtf8(bin) + ":/usr/bin:/bin" },
                                                   { "CALLS", PathToUtf8(calls) }, { "PRINTERS", printers } });
    };
    const auto called = [&]() {
        std::ifstream in(calls);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const auto text = [](const ProcessOutput& out) {
        return std::string(out.standardOutput.begin(), out.standardOutput.end());
    };

    ProcessOutput out = run({ "install", "gstreamer1.0-plugins-ugly", "printer-driver-nosuch", "hplip" });
    CHECK(out.Succeeded());
    CHECK_TEXT(text(out), "step:lists\nstep:packages\ndlstatus:1:50.0:Retrieving\npmstatus:x:100.0:Installed\n");
    CHECK(called().find("--force-confold gstreamer1.0-plugins-ugly hplip\n") != std::string::npos);
    CHECK(called().find("--no-remove") != std::string::npos);
    CHECK(out.standardError.find("printer-driver-nosuch") != std::string::npos);

    out = run({ "install", "gstreamer1.0-broken" });
    CHECK(out.exitCode == 100);
    CHECK_TEXT(out.standardError, "E: it is broken\n");
    CHECK(run({ "install", "printer-driver-nosuch" }).exitCode == 4);

    // Only what the program is for, and nothing that could be an option.
    for (const char* name : { "openssh-server", "-o=x", "", "hplip;id", "printer-driver-x y", "../hplip" }) {
        CHECK(run({ "install", "hplip", name }).exitCode == 2);
        CHECK_TEXT(called(), "");
    }
    CHECK(run({ "install" }).exitCode == 2);
    CHECK(run({ "remove", "hplip" }).exitCode == 2);
    CHECK(run({}).exitCode == 2);

    out = run({ "printer", "S2", "Samsung_ML-1640", "drv:///splix-samsung.drv/ml1640.ppd" });
    CHECK(out.Succeeded());
    CHECK(called().find("lpadmin -p Samsung_ML-1640 -E -v usb://Samsung/ML-1640?serial=S2 "
                        "-m drv:///splix-samsung.drv/ml1640.ppd") != std::string::npos);
    CHECK(called().find("lpadmin -d Samsung_ML-1640") != std::string::npos);
    // Two printers and no serial number: not a guess.
    CHECK(run({ "printer", "", "Samsung", "x" }).exitCode == 5);
    CHECK(called().find("lpadmin") == std::string::npos);
    printers = "direct usb://Samsung/ML-1640";
    CHECK(run({ "printer", "", "Samsung", "x" }).Succeeded());
    CHECK(run({ "printer", "", "Sam sung", "x" }).exitCode == 2);
}

static void TestCatalogue() {
    std::printf("The list of drivers\n");
    // The script takes every package the program can ask for.
    for (const DriverSet& set : DriverSets()) {
        CHECK(!set.what.empty());
        const std::string& p = set.package;
        CHECK(p.rfind("printer-driver-", 0) == 0 || p == "libsane-hpaio" || p == "ipp-usb" || p == "sane-airscan" ||
              p == "openprinting-ppds" || p == "foomatic-db-compressed-ppds");
    }
    // A maker's drivers are all in the list.
    for (const uint16_t vendor : { 0x04f9, 0x04a9, 0x413c, 0x0922, 0x04b8, 0x0550, 0x03f0, 0x040a, 0x132b, 0x0686,
                                   0x043d, 0x06bc, 0x05ca, 0x04e8, 0x0924 }) {
        const Maker* maker = FindMaker(vendor);
        CHECK(maker != nullptr);
        if (!maker) continue;
        for (const std::string& package : maker->packages) {
            bool listed = false;
            for (const DriverSet& set : DriverSets()) listed = listed || set.package == package;
            if (!listed) std::printf("  %s is not in the list\n", package.c_str());
            CHECK(listed);
        }
    }
    CHECK(FindMaker(0x1234) == nullptr);
}

static void WritePrinter(const fs::path& list, const std::string& maker, const std::string& model, const std::string& lang,
                         const std::string& grade, const std::vector<std::string>& drivers) {
    std::string text = "<printer id=\"printer/x\"><make>" + maker + "</make><model>" + model + "</model><lang>" + lang +
                       "</lang><functionality>" + grade + "</functionality>";
    if (!drivers.empty()) text += "<driver>" + drivers[0] + "</driver><drivers>";
    for (const std::string& driver : drivers) text += "<driver><id>" + driver + "</id></driver>";
    if (!drivers.empty()) text += "</drivers>";
    Write(list / "printer" / (maker + "-" + model + ".xml"), text + "</printer>");
}

static std::string Joined(const std::vector<std::string>& parts) {
    std::string text;
    for (const std::string& part : parts) text += (text.empty() ? "" : " ") + part;
    return text;
}

static void TestPrinterList(const fs::path& folder) {
    std::printf("The list of printers\n");
    const fs::path list = folder / "list";
    WritePrinter(list, "Brother", "HL-2030", "<pcl level=\"5e\" /><pjl />", "B", { "hl1250", "gutenprint" });
    WritePrinter(list, "Ricoh", "Aficio 3025", "<postscript level=\"3\" /><pcl level=\"6\" />", "A",
                 { "PDF-Ricoh", "pxlmono-Ricoh" });
    WritePrinter(list, "HP", "LaserJet 1010", "<proprietary /><text />", "B", { "hplip", "hpijs-pcl5e" });
    WritePrinter(list, "HP", "LaserJet CP1025", "", "B", { "foo2zjs-z3" });
    WritePrinter(list, "Epson", "XP-800 Series", "", "A", { "epson-201204w" });
    WritePrinter(list, "Epson", "L800", "", "A", { "epson-201204w", "epson-escpr" });
    WritePrinter(list, "HP", "LaserJet P1020", "<pcl level=\"5?\" />", "F", {});
    WritePrinter(list, "HP", "Old", "", "A", { "hpijs-pcl3", "ljet4" });
    Write(list / "printer" / "broken.xml", "<printer><make>");
    Write(list / "driver" / "hl1250.xml", "<driver/>");
    Write(list / "driver" / "ljet4.xml", "<driver/>");
    Write(list / "driver" / "hpijs-pcl3.xml", "<driver/>");

    CHECK(ReadPrinterList(PathToUtf8(folder / "not-there")).empty());
    std::vector<KnownPrinter> printers = ReadPrinterList(PathToUtf8(list));
    CHECK(printers.size() == 8);
    const auto find = [&](const std::string& name) -> KnownPrinter {
        for (const KnownPrinter& printer : printers)
            if (printer.name == name) return printer;
        std::printf("  FAIL: %s is not there\n", name.c_str());
        ++failures;
        return {};
    };
    const auto check = [&](const std::string& name, const std::string& languages, const std::string& through,
                           const std::string& packages) {
        const KnownPrinter printer = find(name);
        CHECK_TEXT(Joined(printer.languages), languages);
        CHECK_TEXT(printer.way.through, through);
        CHECK_TEXT(Joined(printer.way.packages), packages);
    };
    check("Brother HL-2030", "PCL 5e", "CUPS + Ghostscript", "foomatic-db-compressed-ppds");
    check("Ricoh Aficio 3025", "PostScript 3 PCL 6", "CUPS (PDF)", "openprinting-ppds");
    check("HP LaserJet 1010", "", "CUPS + HPLIP", "printer-driver-hpcups printer-driver-postscript-hp");
    CHECK(find("HP LaserJet 1010").makersLanguage);
    CHECK(find("HP LaserJet 1010").grade == Grade::Mostly);
    check("HP LaserJet CP1025", "", "CUPS + Ghostscript + foo2zjs", "printer-driver-foo2zjs");
    // Epson's own package: the free one may have the driver; where the list
    // names the free one too, it has.
    CHECK(find("Epson XP-800 Series").way.perhaps);
    CHECK_TEXT(Joined(find("Epson XP-800 Series").way.packages), "printer-driver-escpr");
    CHECK(!find("Epson L800").way.perhaps);
    check("HP LaserJet P1020", "PCL 5", "", "");
    CHECK(find("HP LaserJet P1020").grade == Grade::Not);
    // hpijs is gone from every system.
    check("HP Old", "", "CUPS + Ghostscript", "foomatic-db-compressed-ppds");

    AddModels(printers, ParsePrinterModels(kModels));
    CHECK(find("Brother HL-2030").driverHere);
    CHECK_TEXT(find("Brother HL-2030").way.through, "CUPS + brlaser");
    CHECK(!find("Ricoh Aficio 3025").driverHere);
    CHECK_TEXT(find("Samsung ML-1640").way.through, "CUPS + SpliX");        // only CUPS names it
    CHECK(find("Samsung ML-1640").grade == Grade::Unknown);

    const auto search = [&](const std::string& query) {
        std::vector<std::string> names;
        for (const KnownPrinter* printer : SearchPrinters(printers, query)) names.push_back(printer->name + ";");
        return Joined(names);
    };
    CHECK_TEXT(search("hl2030"), "Brother HL-2030;");
    CHECK_TEXT(search("  BROTHER hl 2030 "), "Brother HL-2030;");
    CHECK_TEXT(search("laserjet 10"), "HP LaserJet 1010; HP LaserJet CP1025; HP LaserJet P1020; HP LaserJet Pro P1102;");
    CHECK_TEXT(search("Hewlett-Packard 1010"), "HP LaserJet 1010;");
    CHECK_TEXT(search("canon 3025"), "");
    CHECK_TEXT(search(" - "), "");

    // Those that need no driver: the names as the website writes them.
    const std::string kDriverless = R"([{"model": "_dummy_"}, {"model": "Brother HL-2030", "airprt": "1", "ippeve": "0"},
        {"model": "Unknown  RICOH  MP 9002", "airprt": "0", "ippeve": "1"}, {"model": "EPSON XP-4207", "airprt": "1", "ippeve": "0"},
        {"model": "Epson XP-4207 Series", "airprt": "0", "ippeve": "1"}, {"model": "Canon Old", "airprt": "0", "ippeve": "0"},
        {"model": "Hewlett Packard ENVY 4510", "airprt": "1", "ippeve": "1"}, {"model": 7, "airprt": "1"}])";
    const std::vector<DriverlessPrinter> driverless = ParseDriverlessList(kDriverless);
    CHECK(driverless.size() == 4);
    CHECK(ParseDriverlessList("<html>Redirecting</html>").empty());
    CHECK(ParseDriverlessList("{\"model\": 1}").empty());
    const size_t before = printers.size();
    AddDriverless(printers, driverless);
    AddDriverless(printers, driverless);
    CHECK(printers.size() == before + 3);
    CHECK_TEXT(find("Brother HL-2030").driverless, "AirPrint");
    CHECK_TEXT(find("Brother HL-2030").way.through, "CUPS + brlaser");
    CHECK_TEXT(find("RICOH MP 9002").driverless, "IPP Everywhere");
    CHECK_TEXT(find("EPSON XP-4207").driverless, "AirPrint, IPP Everywhere");
    CHECK_TEXT(search("xp4207"), "EPSON XP-4207;");
    CHECK_TEXT(search("hp envy"), "HP ENVY 4510;");

    // Kept for a month; an old one does when the website does not answer, or
    // answers something else.
    const fs::path kept = folder / "kept" / "driverless.json";
    const std::string keptFile = PathToUtf8(kept), nowhere = "http://127.0.0.1:9/driverless.json";
    const auto go = []() { return false; };
    CHECK(LoadDriverlessList(keptFile, go, nowhere).empty());
    CHECK(!fs::exists(kept));
    Write(kept, kDriverless);
    CHECK(LoadDriverlessList(keptFile, go, nowhere).size() == 4);
    fs::last_write_time(kept, fs::file_time_type::clock::now() - std::chrono::hours(24 * 40));
    CHECK(LoadDriverlessList(keptFile, go, nowhere).size() == 4);

    // OpenPrinting's and HP's files say more than the name.
    const std::vector<PrinterModel> models = ParsePrinterModels(
        "openprinting-ppds:0/ppd/openprinting/Ricoh/PDF/Ricoh-Aficio_3025_PDF.ppd Ricoh Aficio 3025 PDF\n"
        "openprinting-ppds:0/ppd/openprinting/Ricoh/PXL/Ricoh-Aficio_3025_PXL.ppd Ricoh Aficio 3025 PXL\n"
        "gutenprint.5.3://ricoh-afc_3025/expert Ricoh Aficio 3025 - CUPS+Gutenprint v5.3.4\n"
        "openprinting-ppds:0/ppd/openprinting/Kyocera/Kyocera_FS-1020D_en.ppd Kyocera FS-1020D (KPDL)\n"
        "postscript-hp:0/ppd/hplip/HP/hp-color_laserjet_4600-ps.ppd HP Color LaserJet 4600 v3010.107 Postscript (recommended)\n"
        "foomatic-db-compressed-ppds:0/ppd/foomatic-ppd/HP-LaserJet_4-hpijs-pcl5e.ppd HP LaserJet 4 Foomatic/hpijs-pcl5e (recommended)\n");
    CHECK(models.size() == 5);      // without hpijs
    CHECK_TEXT(models[0].name, "Ricoh Aficio 3025");
    CHECK_TEXT(models[3].name, "Kyocera FS-1020D");
    CHECK_TEXT(models[4].name, "HP Color LaserJet 4600");
    CHECK_TEXT(WayOfModel(models[1]).through, "CUPS + Ghostscript");
    CHECK_TEXT(WayOfModel(models[3]).through, "CUPS (PostScript)");
    CHECK_TEXT(WayOfModel(models[4]).through, "CUPS (PostScript)");
    const PrinterModel* ricoh = FindDriver(Printer(0x05ca, "RICOH", "Aficio 3025"), models);
    CHECK(ricoh == &models[0]);

    CHECK_TEXT(Joined(ParseCommandSet("PJL,PCL,PCLXL,POSTSCRIPT,PDF")), "PCL PCL 6 PostScript PDF");
    CHECK_TEXT(Joined(ParseCommandSet("ESCPL2,BDC,D4,ESCPR7,URF")), "ESC/P AirPrint");
    CHECK_TEXT(Joined(ParseCommandSet("PJL,HBP")), "");

    // A printer without its driver gets the one package the list names, not
    // every package that might have it.
    Computer computer;
    computer.hasPrinting = true;
    computer.usb = { Printer(0x05ca, "RICOH", "Aficio 3025") };
    computer.printers = ReadPrinterList(PathToUtf8(list));
    const std::vector<Device> devices = JudgeDevices(computer);
    CHECK(devices.size() == 1 && devices[0].state == DeviceState::NeedsPackages);
    CHECK_TEXT(Joined(devices.at(0).packages), "openprinting-ppds");
    CHECK_TEXT(devices.at(0).languages, "PostScript 3, PCL 6");
    CHECK_TEXT(devices.at(0).through, "CUPS (PDF)");

    CHECK(FindMaker("Brother HL-2030") == FindMaker(0x04f9));
    CHECK(FindMaker("KONICA MINOLTA bizhub") == FindMaker(0x132b));
    CHECK(FindMaker("Nobody 1") == nullptr);
}

int main() {
    const fs::path folder = fs::temp_directory_path() / ("ultradrivers-test-" + std::to_string(getpid()));
    fs::create_directories(folder);
    TestPackages();
    TestNames();
    TestDevices(folder);
    TestHelper(folder);
    TestCatalogue();
    TestPrinterList(folder);
    fs::remove_all(folder);
    std::printf(failures ? "%d check(s) failed\n" : "All checks passed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

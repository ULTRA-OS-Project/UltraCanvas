// Apps/UltraDrivers/engine/Devices.h
// The printers and scanners of this computer, and what each still needs: read
// from the system (USB, CUPS, SANE), then judged by JudgeDevices, which only
// looks at what was read, so a test hands it any computer it likes.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "DriverPackages.h"
#include "PrinterList.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace UltraDrivers {

// ===== WHAT WAS READ =====
struct UsbInterface {
    int deviceClass = 0;
    int subClass = 0;
    int protocol = 0;
};

struct UsbDevice {
    uint16_t vendor = 0;
    uint16_t product = 0;
    std::string maker;                  // as the device names itself
    std::string name;
    std::string serial;
    std::string printerId;              // a printer's IEEE 1284 id: "MFG:Brother;MDL:HL-2030 series;..."
    std::vector<UsbInterface> interfaces;
};

// A driver the printing system (CUPS) has: one line of `lpinfo -m`.
struct PrinterModel {
    std::string driver;                 // what lpadmin -m takes
    std::string text;                   // "Brother HL-2030 series, using brlaser v6"
    std::string name;                   // "Brother HL-2030 series"
    std::string key;                    // ModelKey of it
};

struct PrintQueue {
    std::string name;
    std::string uri;
};

struct Computer {
    std::vector<UsbDevice> usb;
    bool hasPrinting = false;           // CUPS is here
    bool isPrintingOff = false;         // but does not answer: what it has is not known
    std::vector<PrinterModel> models;
    std::vector<KnownPrinter> printers; // OpenPrinting's list and the models
    std::vector<PrintQueue> queues;
    std::set<uint32_t> scanners;        // vendor << 16 | product: what SANE has a driver for
    PackageStates packages;             // empty where packages cannot be asked
};

Computer ReadComputer();

// ===== WHAT IT MEANS =====
enum class DeviceState {
    Ready,              // set up, or SANE has its driver
    WorksAlone,         // needs no driver
    CanSetUp,           // the driver is here: SetUpPrinter with `driver`
    NeedsPackages,      // installing `packages` may bring its driver
    NeedsMakersFile,    // HP: the driver is here, a file only HP gives out is missing
    PrintingOff,        // CUPS is not running, so nobody knows
    NoDriver            // none known here
};

struct Device {
    bool scanner = false;
    std::string name;                   // "Brother HL-2030 series"
    DeviceState state = DeviceState::NoDriver;
    bool driverless = false;            // speaks IPP over USB: `packages` are what speaks with it
    std::vector<std::string> packages;
    std::string driver;
    std::string queue;                  // its print queue; for CanSetUp the name it will get
    std::string serial;
    std::string website;                // the maker's, or empty
    std::string languages;              // a printer's: "PCL, PostScript"
    std::string through;                // how a page gets to it (PrintWay)
};

std::vector<Device> JudgeDevices(const Computer& computer);
// The state in a sentence, in the language of the program.
std::string DescribeDevice(const Device& device);

// ===== THE PARTS (tested on their own) =====
// `folder` is /sys/bus/usb/devices.
std::vector<UsbDevice> ReadUsbDevices(const std::string& folder);
std::vector<PrinterModel> ParsePrinterModels(const std::string& lpinfo);
std::vector<PrintQueue> ParseQueues(const std::string& lpstat);
std::set<uint32_t> ParseScannerIds(const std::string& hwdb);
// Maker and model without what differs between two ways to write them: "HP
// LaserJet Professional P1102" and "Hewlett-Packard LaserJet Pro P1102" are
// both "hp|laserjetprop1102".
std::string ModelKey(const std::string& maker, const std::string& model);
// The same for a name that begins with the maker: "Brother HL-2030".
std::string ModelKey(const std::string& name);
// Several drivers of the package source need a program or a part of Ghostscript
// that no system has any more: HP's hpijs, above all. `driver` is OpenPrinting's
// name of one.
bool IsUsableDriver(const std::string& driver);
// The best of several drivers for one printer.
const PrinterModel* BestModel(const std::vector<const PrinterModel*>& models);
// The best driver for the printer, or null.
const PrinterModel* FindDriver(const UsbDevice& device, const std::vector<PrinterModel>& models);

} // namespace UltraDrivers

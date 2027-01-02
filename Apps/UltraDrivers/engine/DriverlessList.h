// Apps/UltraDrivers/engine/DriverlessList.h
// OpenPrinting's list of the printers that need no driver: some 13,000 that
// know AirPrint or IPP Everywhere, the newest among them - the ones the package
// foomatic-db (PrinterList.h) has not got.
//
// No package has this list, so it is fetched from OpenPrinting's website, once
// a month at most, and kept in the cache folder. The request names no printer
// and nothing about the person.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "PrinterList.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraDrivers {

inline constexpr const char* kDriverlessListAddress = "https://openprinting.github.io/assets/json/driverless.json";

struct DriverlessPrinter {
    std::string name;           // "Epson XP-4100"
    std::string key;            // ModelKey of it
    std::string standards;      // "AirPrint, IPP Everywhere"
};

// What the website sends; empty when it is something else. A printer named
// more than once is one.
std::vector<DriverlessPrinter> ParseDriverlessList(const std::string& json);

// The list from `cacheFile` when that is younger than a month, else from
// `address`, which is then kept there. Without a network the old file does;
// without either the list is empty. Waits for the network: not for the UI
// thread. `isStopped` ends the waiting.
std::vector<DriverlessPrinter> LoadDriverlessList(const std::string& cacheFile, const std::function<bool()>& isStopped,
                                                  const std::string& address = kDriverlessListAddress);
// Where the program keeps it; empty when there is no cache folder.
std::string DriverlessListFile();

// Marks the printers that need no driver, and adds those not listed yet. A
// second call with the same list changes nothing.
void AddDriverless(std::vector<KnownPrinter>& printers, const std::vector<DriverlessPrinter>& driverless);

} // namespace UltraDrivers

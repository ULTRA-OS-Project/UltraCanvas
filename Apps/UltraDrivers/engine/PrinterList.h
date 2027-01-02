// Apps/UltraDrivers/engine/PrinterList.h
// The printers the search knows: OpenPrinting's list (the package foomatic-db,
// some 6000 printers with the languages each understands, the drivers that
// print on it and how well), joined with the drivers CUPS has on this computer.
//
// The list is read from the package, not carried along: it is under the GPL,
// and the system keeps it up to date.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraDrivers {

struct PrinterModel;

inline constexpr const char* kPrinterListPackage = "foomatic-db";
inline constexpr const char* kPrinterListFolder = "/usr/share/foomatic/db/source";

// How a page gets to the printer, for the person: "CUPS (PostScript)" where it
// understands what CUPS sends, else with what translates the page - "CUPS +
// Ghostscript", "CUPS + Gutenprint" - and the packages that bring it.
struct PrintWay {
    std::string through;                // empty: a driver not known here
    std::vector<std::string> packages;
    bool perhaps = false;               // the package has many of these printers, not all
};
// `driver` is OpenPrinting's name of one: "gutenprint", "pxlmono".
PrintWay WayOfDriver(const std::string& driver);
PrintWay WayOfModel(const PrinterModel& model);

// OpenPrinting's four grades; Unknown for a printer only CUPS names.
enum class Grade { Unknown, Fully, Mostly, Partly, Not };

struct KnownPrinter {
    std::string name;                   // "Brother HL-2030"
    std::string key;                    // ModelKey of it
    std::string searchText;             // what SearchPrinters compares
    std::vector<std::string> languages; // "PostScript 3", "PCL 6"
    bool makersLanguage = false;        // also, or only, one the maker keeps to itself
    Grade grade = Grade::Unknown;
    bool driverHere = false;            // CUPS offers a driver for it
    PrintWay way;                       // with the driver here, else the one to install
    std::string driverless;             // "AirPrint": prints without one (DriverlessList.h)
};
// The letters and digits of a name, small: what SearchPrinters compares.
std::string SearchTextOf(const std::string& name);

// Empty when the package is not installed.
std::vector<KnownPrinter> ReadPrinterList(const std::string& folder = kPrinterListFolder);
// Marks the printers CUPS has a driver for and adds those the list leaves out.
void AddModels(std::vector<KnownPrinter>& printers, const std::vector<PrinterModel>& models);

// Every word of `query` has to be in the name, however it is written: "hl2030"
// finds "Brother HL-2030". Those where the words begin a part of the name come
// first ("laserjet 10": the LaserJet 1010 before the CP1025), each half sorted
// by name. None for an empty query.
std::vector<const KnownPrinter*> SearchPrinters(const std::vector<KnownPrinter>& printers, const std::string& query);

// The languages in what a connected printer says of itself, the CMD of its IEEE
// 1284 id: "PJL,PCL,PCLXL,POSTSCRIPT" is PCL, PCL 6 and PostScript.
std::vector<std::string> ParseCommandSet(const std::string& commands);

// "PostScript 3, PCL 6, a language of its maker"; empty when nothing is known.
std::string DescribeLanguages(const std::vector<std::string>& languages, bool makersLanguage);
std::string DescribeGrade(Grade grade);

} // namespace UltraDrivers

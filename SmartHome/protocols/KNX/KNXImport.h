// KNXImport.h
// Reading a KNX installation's group addresses from what ETS exports: the
// group-address CSV (either layout, any separator; UTF-8, UTF-16 or
// Windows-1252), the group-address XML, and a .knxproj project that has no
// password - whose functions and rooms, where ETS has them, say which
// addresses make up one device and where it is.
//
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once

#include "KNXProtocol.h"

#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

struct KNXImportResult {
    std::vector<KNXGroupObject> Addresses;   // full addresses only, ranges folded into their names
    std::string Format;                      // "csv", "xml" or "knxproj"
    std::string Error;                       // why nothing was read; empty when something was
};

// A datapoint type in any of the ways ETS writes one: "1.001", "DPT-1.001",
// "DPST-1-1", "DPT-9", "9.xxx", "DPT 5.001", "5.001 percentage (0..100%)".
// False when the text names none; sub is -1 when only the main type is given.
bool ParseKNXDatapointType(const std::string& text, int& main, int& sub);
// The enum value for main.sub where KNXDatapointType has room for it.
KNXDatapointType KNXDatapointTypeFrom(int main, int sub);
// "1.001", or "9" when there is no subtype; "" for none.
std::string KNXDatapointTypeText(int main, int sub);

// Bytes as UTF-8: a UTF-8 or UTF-16 byte-order mark is honoured, UTF-8
// passes through, anything else is read as Windows-1252 (what ETS writes
// when told "Western European").
std::string KNXTextToUtf8(const std::string& bytes);

KNXImportResult ParseKNXGroupAddressCsv(const std::string& bytes);
// A group-address export or a project's 0.xml (whose addresses are numbers,
// and whose Locations carry functions and rooms).
KNXImportResult ParseKNXGroupAddressXml(const std::string& bytes);
// A file by what is in it: a ZIP is a project, '<' an XML export, anything
// else CSV. path is UTF-8.
KNXImportResult ImportKNXGroupAddresses(const std::string& path);

}  // namespace SmartHome
}  // namespace UltraCanvas

// include/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.h
// What SANE's free-form names mean: colour modes, paper sources, ranges, and
// which network scanner a SANE device is.
//
// SANE standardises the *names of the options* - "mode", "source" - and leaves
// what may be put into them to each driver. Four mode names are suggested,
// and many drivers use others: Brother's says "24bit Color", "True Gray" and
// "Black & White", Samsung's "Black & White: Line Art". A driver refuses a
// name that is not its own and keeps the mode it had, so a name it never said
// must not be sent: the one to use is picked out of its own list, by what the
// words mean.
//
// Pure functions over strings, apart from the backend that calls them
// (OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp), so they are tested on every
// platform and without a scanner.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasIODeviceScannerTypes.h"
#include "UltraCanvasIODeviceTypes.h"

#include <string>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// COLOUR MODES AND SOURCES
// ============================================================================

// The mode a driver's name for it means; Unknown for one this module has no
// word for, such as the 1-bit colour of "Color Lineart". `outBitsPerSample`,
// when given, is the depth the name states ("48 bits color" is 16 a sample,
// "24bit Color" is 8), or 0 when it states none.
ScanColorMode SaneColorModeFromName(const std::string& name, int* outBitsPerSample = nullptr);

// Out of the names a driver offers, the one to set for `mode`; empty when it
// offers none. Where several fit, SANE's own name wins, then the one whose
// stated depth is `bitDepth` (8 when that is 0), then the plainest - so "True
// Gray" before "Gray[Error Diffusion]", and "24bit Color" before its "[Fast]"
// variant.
std::string SaneNameForColorMode(const std::vector<std::string>& offered, ScanColorMode mode,
                                 int bitDepth = 0);

// The source a driver's name for it means: "ADF Duplex", "Automatic Document
// Feeder(left aligned)" and "ADF Back" and so on. Auto for one that says
// nothing recognisable.
ScanSource SaneSourceFromName(const std::string& name);

// Out of the names a driver offers, the one to set for `source`; empty when
// it offers none.
std::string SaneNameForSource(const std::vector<std::string>& offered, ScanSource source);

// ============================================================================
// RANGES
// ============================================================================

// A brightness or contrast from -100 to 100 on a driver's own scale, which
// runs from `minimum` to `maximum`. 0 is the driver's zero where its scale
// has one in the middle (-127 to 127) and the middle where it starts at 0.
double SaneAdjustmentValue(int percent, double minimum, double maximum);

// A threshold from 0 to 100 on a driver's own scale.
double SaneThresholdValue(int percent, double minimum, double maximum);

// ============================================================================
// THE SAME SCANNER TWICE
// ============================================================================

// Whether the SANE device `sane` is the network scanner `escl` reached a
// second time: SANE has driverless backends of its own ("airscan", "escl"),
// so on Linux such a scanner is found by them and by ours.
//
// Recognised by address - SANE names it in the device's name or in its type
// ("ip=192.168.1.50") - or by the name the scanner announces itself under.
// Only those driverless backends count. A scanner also reached through a
// driver somebody installed for it (hpaio, brother4, epsonscan2) stays listed
// beside ours: that driver may offer what driverless scanning does not.
bool SaneDeviceIsEsclScanner(const IODeviceInfo& sane, const IODeviceInfo& escl);

}  // namespace UltraCanvas

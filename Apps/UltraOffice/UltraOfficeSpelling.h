// Apps/UltraOffice/UltraOfficeSpelling.h
// What a document tab and a spreadsheet tab share about spelling: the checker
// started as the settings left it, what a menu changed remembered, and the
// two tools of the Review tab. The checking itself is the framework's
// (UltraCanvasSpellChecker, in UltraCanvasRichTextEdit and
// UltraCanvasSpreadsheet).
//
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraOfficeSettings.h"
#include "UltraOfficeTools.h"

#include <functional>
#include <string>

namespace UltraOffice {

// Starts the checker with the dictionary, the automatic detection and the
// correcting of the settings. False when this system has no dictionary.
// Starting it tells its language, on which the window brings every tab into
// step: a host keeps out of its own way while this runs.
bool StartSpelling(const OfficeSettings& settings);

// Automatic detection and correcting as the checker has them now, into the
// settings; the caller saves them. (The dictionary is the window's to keep.)
void RememberSpelling(OfficeSettings& settings);

// "Check spelling" (`prefix`-spelling) and the list of dictionaries
// (`prefix`-dictionary), which is filled while the spelling is checked: until
// then no dictionary is looked for.
void AddSpellingTools(ToolWriter& writer, const std::string& prefix, ToolPanel panel, bool labelOnBar,
                      std::function<bool()> isChecking, std::function<void(bool on)> check,
                      std::function<void()> focus);

} // namespace UltraOffice

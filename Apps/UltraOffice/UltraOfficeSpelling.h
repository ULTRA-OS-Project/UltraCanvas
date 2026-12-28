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

// The dictionary, the automatic detection and the correcting of the settings,
// for the checker to start with. It is not started, and no dictionary looked
// for: said while spelling is off too, so that whatever turns it on - the
// tool, a menu - finds them.
void PrepareSpelling(const OfficeSettings& settings);

// Automatic detection and correcting as the checker has them now, into the
// settings; the caller saves them. (The dictionary is the window's to keep.)
void RememberSpelling(OfficeSettings& settings);

// "Check spelling" (`prefix`-spelling).
ToolEntry& AddSpellingSwitch(ToolWriter& writer, const std::string& prefix, ToolPanel panel,
                             std::function<bool()> isChecking, std::function<void(bool on)> check);

// The list of dictionaries (`prefix`-dictionary), filled while the spelling is
// checked: until then no dictionary is looked for.
ToolEntry& AddDictionaryList(ToolWriter& writer, const std::string& prefix, ToolPanel panel,
                             std::function<bool()> isChecking, std::function<void()> focus);

} // namespace UltraOffice

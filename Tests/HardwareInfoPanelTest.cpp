// Tests/HardwareInfoPanelTest.cpp
// UltraCanvasHardwareInfoPanel in the interface's language: its titles and rows
// follow a change of the language, with the column widths and the opened
// sections as the user left them, and a refresh writes into the rows that are
// there. Uses the shipped German catalogue; no window, no display.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraCanvasHardwareInfoPanel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0, failCount = 0;
static void Check(bool ok, const std::string& what) {
    ++testCount;
    if (!ok) { ++failCount; std::printf("FAIL: %s\n", what.c_str()); }
}

int main() {
    UltraLocalisation::SetFolders(HARDWAREINFO_LOCALE_DIR, std::string());
    UltraLocalisation::SetFormatSource(UltraLocalisation::FormatSource::Language);
    UltraLocalisation::Load("en", "HardwareInfoPanelTest");

    HardwareSnapshot machine;
    machine.captured = HardwareQuery::Memory;
    machine.memory.installedBytes = 12ull << 30;
    machine.memory.totalBytes = 10ull << 30;
    machine.memory.modules.resize(1);
    machine.memory.modules[0].sizeBytes = 12ull << 30;
    machine.memory.modules[0].locator = "DIMM A";

    auto panel = std::make_shared<UltraCanvasHardwareInfoPanel>("hardware", 0, 0, 500, 400);
    panel->SetQuery(HardwareQuery::Memory);
    panel->SetSnapshot(machine);
    const auto name = [&panel](const std::string& id) {
        TreeNode* node = panel->FindNode(id);
        return node ? node->data.text : std::string("(none)");
    };
    const auto value = [&panel](const std::string& id) {
        TreeNode* node = panel->FindNode(id);
        const auto* cell = node ? node->data.GetCell("value") : nullptr;
        return cell ? cell->text : std::string("(none)");
    };
    Check(name("memory") == "Memory" && name("memory#installed") == "Installed" &&
              value("memory#installed") == "12.0 GB", "English without a catalogue");
    Check(panel->GetColumns().at(0).title == "Component" && panel->GetColumns().at(1).title == "Value",
          "... and the titles");

    // As a user leaves it: a column dragged wider, a module opened.
    std::vector<TreeViewColumn> columns = panel->GetColumns();
    columns[0].width = 222;
    panel->SetColumns(columns);
    TreeNode* module = panel->FindNode("memory.module.0");
    Check(module != nullptr, "the module has a row");
    if (module) panel->ExpandNode(module);

    Check(UltraLocalisation::SetLanguage("de"), "the shipped German catalogue");
    Check(name("memory") == "Arbeitsspeicher" && name("memory#installed") == TrC("hardware", "Installed") &&
              name("memory#installed") != "Installed", "the rows follow the language");
    Check(value("memory#installed") == "12,0 GB", "... and their numbers");
    Check(panel->GetColumns().at(0).title == TrC("hardware", "Component") && panel->GetColumns().at(1).title == "Wert",
          "... and the titles");
    Check(panel->GetColumns().at(0).width == 222, "the width of a column stays");
    module = panel->FindNode("memory.module.0");
    Check(module && module->IsExpanded(), "an opened row stays open");
    Check(panel->ToJSON().find("Installed") == std::string::npos &&
              panel->ToText().find("Arbeitsspeicher") != std::string::npos, "the text export is in the language");

    // A panel that is gone is not asked again.
    panel.reset();
    Check(UltraLocalisation::SetLanguage("en"), "the language changes without a panel");

    std::printf("HardwareInfoPanelTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}

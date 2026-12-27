// Apps/UltraDesktop/ui/UltraDesktopApplicationMemory.h
// What the Task Manager's Memory page shows, with no UI: every application
// with the memory its processes hold (UltraCanvasHardwareInfo's
// GroupProcessMemory), its name and icon, and how much memory the machine has
// in use altogether.
//
// A reader keeps what is slow to find out - a program's icon, the list of the
// installed applications - between readings. Read blocks (it opens every
// process, and extracts icons the first time): for a worker thread, one Read
// at a time.
// Version: 0.2.0 - SortApplicationMemory: the rows by name, by processes or by memory
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopSystemReading.h"

#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasDesktopShell.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace UltraDesktop {

struct ApplicationMemoryRow {
    std::string id;            // the program, else the name: the same from reading to reading
    std::string name;
    std::string program;       // "" where the system does not tell
    std::string iconFile;      // "" where none is found
    int processes = 0;
    uint64_t memoryBytes = 0;
};

struct ApplicationMemoryReading {
    std::vector<ApplicationMemoryRow> rows;   // the largest first
    uint64_t memoryUsed = 0;                  // of the whole machine, as the memory widget counts it
    uint64_t memoryTotal = 0;
    int unreadableProcesses = 0;              // the system does not tell their memory
};

// What the rows are sorted by. The share of the memory is the memory's order.
enum class ApplicationMemoryOrder { Name, Processes, Memory };

// Rows equal in `order` - most applications have one process - come the
// largest first and then by name, in either direction.
void SortApplicationMemory(std::vector<ApplicationMemoryRow>& rows, ApplicationMemoryOrder order, bool ascending);

class ApplicationMemoryReader {
public:
    // `windows`: UltraCanvasDesktopShell::ListWindows, read on the UI thread;
    // an application with a window open has its icon and name from there.
    ApplicationMemoryReading Read(const std::vector<UltraCanvas::DesktopWindowInfo>& windows);

private:
    std::string IconOf(const std::string& program);
    const std::vector<UltraCanvas::UCDesktopEntry>& Applications();

    SystemSampler sampler_;
    std::map<std::string, std::string> icons_;   // program -> icon file, "" for none
    std::vector<UltraCanvas::UCDesktopEntry> applications_;
    bool applicationsRead_ = false;
};

} // namespace UltraDesktop

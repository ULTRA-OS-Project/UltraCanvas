// Apps/UltraDesktop/ui/UltraDesktopApplicationMemory.cpp
// The memory of the applications. See the header.
// Version: 0.2.0 - SortApplicationMemory
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopApplicationMemory.h"

#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasListSortFilterProxy.h"

#include <algorithm>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {
namespace {

constexpr int kRowIcon = 32;   // px; drawn smaller, sharp on a high-DPI display too

} // namespace

void SortApplicationMemory(std::vector<ApplicationMemoryRow>& rows, ApplicationMemoryOrder order, bool ascending) {
    const auto byNumber = [](auto a, auto b) { return a < b ? -1 : a > b ? 1 : 0; };
    const auto byName = [](const ApplicationMemoryRow& a, const ApplicationMemoryRow& b) {
        return UltraCanvasListSortFilterProxy::CompareNatural(a.name, b.name);   // "App 2" before "App 10"
    };
    std::sort(rows.begin(), rows.end(), [&](const ApplicationMemoryRow& a, const ApplicationMemoryRow& b) {
        int c = order == ApplicationMemoryOrder::Name        ? byName(a, b)
                : order == ApplicationMemoryOrder::Processes ? byNumber(a.processes, b.processes)
                                                             : byNumber(a.memoryBytes, b.memoryBytes);
        if (!ascending) c = -c;
        if (c == 0) c = byNumber(b.memoryBytes, a.memoryBytes);
        if (c == 0) c = byName(a, b);
        // Two of one name and size keep their places from reading to reading.
        return c != 0 ? c < 0 : a.id < b.id;
    });
}

// The icon a program file carries - a Windows program does; none elsewhere.
std::string ApplicationMemoryReader::IconOf(const std::string& program) {
    if (program.empty()) return std::string();
    auto [found, isNew] = icons_.try_emplace(program);
    if (isNew) {
        UCDesktopEntry entry;
        if (UltraCanvasDesktopShell::ApplicationEntryFromFile(program, entry, kRowIcon)) found->second = entry.iconFile;
    }
    return found->second;
}

const std::vector<UCDesktopEntry>& ApplicationMemoryReader::Applications() {
    if (!applicationsRead_) {
        applications_ = UltraCanvasDesktopShell::ListApplications(kRowIcon);
        applicationsRead_ = true;
    }
    return applications_;
}

ApplicationMemoryReading ApplicationMemoryReader::Read(const std::vector<DesktopWindowInfo>& windows) {
    ApplicationMemoryReading reading;
    const std::vector<ProcessMemory> processes = UltraCanvasHardwareInfo::ListProcessMemory();
    std::map<int, const ProcessMemory*> processOf;
    for (const ProcessMemory& process : processes) {
        processOf[process.processId] = &process;
        if (!process.memoryBytes) ++reading.unreadableProcesses;
    }
    std::map<int, const DesktopWindowInfo*> windowOf;   // the process's window with an icon, if any
    for (const DesktopWindowInfo& window : windows) {
        if (window.processId <= 0) continue;
        const DesktopWindowInfo*& kept = windowOf[window.processId];
        if (!kept || (kept->iconFile.empty() && !window.iconFile.empty())) kept = &window;
    }

    for (ApplicationMemory& application : UltraCanvasHardwareInfo::GroupProcessMemory(processes)) {
        ApplicationMemoryRow row;
        const DesktopWindowInfo* window = nullptr;
        bool namedByFile = true;   // no program of it says what it is called
        for (const int id : application.processIds) {
            if (const auto found = windowOf.find(id); !window && found != windowOf.end()) window = found->second;
            if (const auto found = processOf.find(id); found != processOf.end() && application.name != found->second->name)
                namedByFile = false;
        }
        if (window) row.iconFile = window->iconFile;
        // "soffice.bin" is LibreOffice: its window leads to its entry in the
        // applications menu, which has the name in the person's language.
        if (window && (namedByFile || row.iconFile.empty())) {
            if (const UCDesktopEntry* entry = UltraCanvasDesktopShell::MatchApplication(*window, Applications())) {
                if (namedByFile && !entry->name.empty()) application.name = entry->name;
                if (row.iconFile.empty()) row.iconFile = entry->iconFile;
            }
        }
        if (row.iconFile.empty()) row.iconFile = IconOf(application.program);
        row.id = application.program.empty() ? application.name : application.program;
        row.name = std::move(application.name);
        row.program = std::move(application.program);
        row.processes = static_cast<int>(application.processIds.size());
        row.memoryBytes = application.memoryBytes;
        reading.rows.push_back(std::move(row));
    }

    const SystemReading system = sampler_.Read();
    reading.memoryUsed = system.memoryUsed;
    reading.memoryTotal = system.memoryTotal;
    return reading;
}

} // namespace UltraDesktop

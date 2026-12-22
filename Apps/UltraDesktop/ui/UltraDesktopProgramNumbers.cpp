// Apps/UltraDesktop/ui/UltraDesktopProgramNumbers.cpp
// A program's number on its taskbar button. See the header.
// Version: 0.2.0 - NoticeIsProgramNumber by the notice's kind
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDesktopProgramNumbers.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cctype>
#include <cstring>

using namespace UltraCanvas;

namespace UltraDesktop {

std::string BareProgramName(const std::string& raw, bool isPath) {
    std::string name = isPath && !raw.empty() ? PathToUtf8(PathFromUtf8(raw).filename()) : raw;
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* suffix : {".desktop", ".exe"}) {
        const size_t n = std::strlen(suffix);
        if (name.size() > n && name.compare(name.size() - n, n, suffix) == 0) name.resize(name.size() - n);
    }
    return name;
}

std::vector<std::string> ProgramNames(const DesktopWindowInfo* window, const UCDesktopEntry* entry) {
    std::vector<std::string> names;
    const auto add = [&names](const std::string& raw, bool isPath) {
        const std::string name = BareProgramName(raw, isPath);
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    };
    if (window) {
        add(window->appClass, false);
        add(window->appName, false);
    }
    if (entry) {
        add(entry->startupWMClass, false);
        add(entry->entryFile, true);
        add(entry->program, true);
    }
    return names;
}

bool NoticeIsProgramNumber(const DesktopNotice& notice) {
    return notice.kind == DesktopNoticeKind::OwnCount;
}

std::map<std::string, int> ProgramNotices(const std::vector<DesktopNotice>& notices) {
    std::map<std::string, int> numbers;
    for (const DesktopNotice& notice : notices) {
        if (notice.updatedUnixSeconds <= 0 || notice.count <= 0) continue;
        if (!NoticeIsProgramNumber(notice)) continue;
        const std::string name = BareProgramName(notice.application, false);
        if (!name.empty()) numbers[name] = notice.count;
    }
    return numbers;
}

int ProgramNumber(const std::vector<std::string>& names, const std::map<std::string, int>& launcherCounts,
                  int fromWindow, const std::map<std::string, int>& notices) {
    int number = std::max(0, fromWindow);
    for (const auto& [id, count] : launcherCounts) {
        const std::string stem = BareProgramName(id, false);
        if (std::find(names.begin(), names.end(), stem) != names.end()) number = std::max(number, count);
    }
    for (const std::string& name : names) {
        auto notice = notices.find(name);
        if (notice != notices.end()) number = std::max(number, notice->second);
    }
    return number;
}

} // namespace UltraDesktop

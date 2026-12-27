// Tests/LaunchAtLoginTest.cpp
// The startup entry a program writes on Linux and the BSDs
// (UltraCanvasLaunchAtLogin), in a config folder of the test's own.
//
// A program that was updated while it runs has no file any more, and /proc
// names it "<path> (deleted)". That went into the entry as it was, so the
// desktop found nothing to start at the next sign-in, while the choice in the
// settings read as on. Here a copy of this program replaces its own file and
// then writes its entry: it has to name the path, where the update is.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasLaunchAtLogin.h"
#include "UltraCanvasPathUtf8.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>

#include <unistd.h>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

const char* const kId = "org.ultraos.LaunchAtLoginTest";

int testCount = 0;
int failCount = 0;

void Test(const std::string& name, bool passed) {
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
    ++testCount;
    if (!passed) ++failCount;
}

std::string ReadAll(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string ExecOf(const fs::path& entry) {
    std::istringstream lines(ReadAll(entry));
    for (std::string line; std::getline(lines, line);)
        if (line.compare(0, 5, "Exec=") == 0) return line.substr(5);
    return {};
}

LaunchAtLoginEntry Entry() {
    LaunchAtLoginEntry entry;
    entry.id = kId;
    entry.displayName = "Launch at login test";
    entry.arguments = {"--background"};
    return entry;
}

// The copy: with "replaced" its own file gives way to a new one, as an update
// does it, before it writes the entry.
int RunAsCopy(const fs::path& self, bool replaced) {
    std::error_code ec;
    if (replaced) {
        const fs::path update = self.parent_path() / "update";
        fs::copy_file(self, update, ec);
        if (!ec) fs::rename(update, self, ec);
        if (ec) return 2;
    }
    std::string error;
    return SetLaunchAtLogin(Entry(), true, error) ? 0 : 3;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3) return RunAsCopy(PathFromUtf8(argv[1]), std::string(argv[2]) == "replaced");

    std::cerr << "=== Starting with the computer ===" << std::endl;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("ultracanvas-launch-" + std::to_string(::getpid()));
    fs::create_directories(root, ec);
    setenv("XDG_CONFIG_HOME", PathToUtf8(root / "config").c_str(), 1);
    setenv("XDG_CONFIG_DIRS", PathToUtf8(root / "system").c_str(), 1);
    unsetenv("APPIMAGE");
    if (!LaunchAtLoginAvailable()) {
        std::cerr << "SKIP: no startup list here" << std::endl;
        fs::remove_all(root, ec);
        return 0;
    }

    const fs::path entry = root / "config" / "autostart" / (std::string(kId) + ".desktop");
    const fs::path copy = root / "Program";
    fs::copy_file("/proc/self/exe", copy, ec);
    Test("a copy of this program", !ec);

    Test("off to begin with", !IsLaunchAtLoginEnabled(kId));
    const std::string program = PathToUtf8(copy);
    const std::string wanted = program + " --background";
    for (const std::string state : {"untouched", "replaced"}) {
        fs::remove(entry, ec);
        const int code = std::system(("'" + program + "' '" + program + "' " + state).c_str());
        Test("the program, " + state + ", writes its entry", code == 0);
        Test("...which starts it: " + ExecOf(entry), ExecOf(entry) == wanted);
        Test("...and reads as on", IsLaunchAtLoginEnabled(kId));
    }

    // An entry of the version that wrote the name as /proc has it.
    { std::ofstream out(entry); out << "[Desktop Entry]\nType=Application\nName=T\nExec=\"" << program << " (deleted)\" --background\n"; }
    Test("an entry that starts nothing reads as off", !IsLaunchAtLoginEnabled(kId));
    std::string error;
    Test("switched on again: " + error, SetLaunchAtLogin(Entry(), true, error) && IsLaunchAtLoginEnabled(kId));
    Test("switched off", SetLaunchAtLogin(Entry(), false, error) && !IsLaunchAtLoginEnabled(kId));

    // A program whose own name ends that way keeps it.
    const fs::path odd = root / "Program (deleted)";
    fs::copy_file(copy, odd, ec);
    fs::remove(entry, ec);
    const std::string oddName = PathToUtf8(odd);
    const int code = std::system(("'" + oddName + "' '" + oddName + "' untouched").c_str());
    Test("a program really named so is started by its name: " + ExecOf(entry),
         code == 0 && ExecOf(entry) == "\"" + oddName + "\" --background");
    // Such an entry does start its program.
    Test("...and reads as on", IsLaunchAtLoginEnabled(kId));

    fs::remove_all(root, ec);
    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

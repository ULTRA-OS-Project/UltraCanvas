// Tests/LaunchAtLoginTest.cpp
// The startup entry a program writes on Linux and the BSDs
// (UltraCanvasLaunchAtLogin), in a config folder of the test's own.
//
// A program that was updated while it runs has no file any more, and /proc
// names it "<path> (deleted)". That went into the entry as it was, so the
// desktop found nothing to start at the next sign-in, while the choice in the
// settings read as on. Here a copy of this program replaces its own file and
// then writes its entry: it has to name the path, where the update is.
//
// And in a package whose programs a script starts (package-linux.sh,
// UltraStore) the entry has to start the script, or the program does not find
// its libraries at sign-in.
// Version: 1.1.0 - a package's launcher script, a runtime of UltraStore's
// Version: 1.0.0
// Last Modified: 2026-12-26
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
#include <vector>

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
    unsetenv("ULTRACANVAS_RUNTIME_DIR");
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

    // A package: bin/<name>, and the script <name> that starts it.
    const fs::path package = root / "The package";
    fs::create_directories(package / "bin", ec);
    const std::string inside = PathToUtf8(package / "bin" / "Program");
    const std::string launcher = PathToUtf8(package / "Program");
    fs::copy_file(copy, package / "bin" / "Program", ec);
    const auto writeEntry = [&](const std::string& with) {
        fs::remove(entry, ec);
        return std::system((with + "'" + inside + "' '" + inside + "' untouched").c_str()) == 0;
    };
    Test("no script, no detour: " + ExecOf(entry),
         writeEntry("") && ExecOf(entry) == "\"" + inside + "\" --background");
    { std::ofstream out(PathFromUtf8(launcher)); out << "#!/bin/sh\nexec true\n"; }
    Test("a file that cannot be started is no launcher", writeEntry("") && ExecOf(entry) == "\"" + inside + "\" --background");
    fs::permissions(PathFromUtf8(launcher), fs::perms::owner_all, ec);
    const bool written = writeEntry("");
    Test("a package's script is what starts: " + ExecOf(entry),
         written && ExecOf(entry) == "\"" + launcher + "\" --background" && IsLaunchAtLoginEnabled(kId));
    const std::string libraries = std::getenv("LD_LIBRARY_PATH") ? std::getenv("LD_LIBRARY_PATH") : "";
    const bool onRuntime = writeEntry("ULTRACANVAS_RUNTIME_DIR=/r/1 LD_LIBRARY_PATH='/r/1/lib:" + libraries + "' ");
    Test("on a runtime of the store's, with it: " + ExecOf(entry),
         onRuntime && ExecOf(entry).rfind("/usr/bin/env ULTRACANVAS_RUNTIME_DIR=/r/1 LD_LIBRARY_PATH=/r/1/lib:", 0) == 0 &&
             ExecOf(entry).find("\"" + launcher + "\" --background") != std::string::npos);
    fs::remove(entry, ec);

    // What to start now is what the entry starts.
    LaunchAtLoginEntry other = Entry();
    other.executable = "/opt/Some Program";
    other.background = true;
    const std::vector<std::string> starts = LaunchAtLoginArguments(other);
    Test("as arguments", LaunchAtLoginAvailable(other) && starts.size() == 2 && starts[0] == "/opt/Some Program" &&
                             starts[1] == "--background");

    fs::remove_all(root, ec);
    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

// Tests/LaunchScreenTest.cpp
// The monitor a program is started from (UltraCanvasLaunchScreen.h): what
// travels to the program started, and that it does not reach one started much
// later, or by this program's own children.
//
// POSIX-only: it starts real programs (/bin/sh). Without a display: where the
// window then opens is the windowing backends'.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasLaunchScreen.h"
#include "UltraCanvasUtils.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <unistd.h>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

long long Now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
}

// What a program started now finds in its environment: "[value]".
std::string SeenByStarted(const std::string& file) {
    ::unlink(file.c_str());
    std::string error;
    const std::string script = "printf '[%s]' \"$ULTRACANVAS_LAUNCH_SCREEN\" > \"$0.part\"; mv \"$0.part\" \"$0\"";
    if (!LaunchDetachedProcess({"/bin/sh", "-c", script, file}, "", error)) return "not started: " + error;
    for (int i = 0; i < 500; ++i) {
        std::ifstream in(file);
        std::string text;
        if (in && std::getline(in, text)) return text;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return "nothing written";
}

// GetStartScreen reads once per process, so each case is a process.
int Started(const std::string& expected) {
    LaunchScreen screen;
    const std::string got = GetStartScreen(screen) ? LaunchScreenToText(screen) : "none";
    if (std::getenv("ULTRACANVAS_LAUNCH_SCREEN")) return 2;   // the next child would inherit it
    if (got != expected) return 1;
    ForgetStartScreen();
    return GetStartScreen(screen) ? 3 : 0;
}

int RunStarted(const char* self, const std::string& value, const std::string& expected) {
    ::setenv("ULTRACANVAS_LAUNCH_SCREEN", value.c_str(), 1);
    const std::string command = "'" + std::string(self) + "' --started '" + expected + "'";
    const int result = std::system(command.c_str());
    ::unsetenv("ULTRACANVAS_LAUNCH_SCREEN");
    return result;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--started") return Started(argv[2]);

    std::cout << "=== LaunchScreenTest ===\n";
    LaunchScreen screen{-1920, 40, 1920, 1080, true};
    LaunchScreen read;
    Check(LaunchScreenFromText(LaunchScreenToText(screen), read) && read.x == -1920 && read.y == 40 &&
              read.width == 1920 && read.height == 1080 && read.moveOpenWindow,
          "a monitor left of the primary one survives the text");
    for (const char* bad : {"", "1,2,3,4", "0,0,0,0,1", "0,0,10,10,1x", "a,b,c,d,e"}) {
        Check(!LaunchScreenFromText(bad, read), std::string("refused: \"") + bad + "\"");
    }

    const std::string file = "/tmp/uc-launch-screen-" + std::to_string(::getpid());
    Check(SeenByStarted(file) == "[]", "no provider: the program started is told nothing");
    SetLaunchScreenProvider([&screen](LaunchScreen& s) {
        s = screen;
        return true;
    });
    const std::string seen = SeenByStarted(file);
    Check(seen.rfind("[-1920,40,1920,1080,1@", 0) == 0, "the program started is told the monitor: " + seen);
    std::string elsewhere;
    std::thread([&]() { elsewhere = SeenByStarted(file); }).join();
    Check(elsewhere == "[]", "not asked on another thread");
    SetLaunchScreenProvider(nullptr);
    Check(!HasLaunchScreenProvider() && SeenByStarted(file) == "[]", "taken away again");
    ::unlink(file.c_str());

    Check(RunStarted(argv[0], "1920,0,1920,1080,1@" + std::to_string(Now()), "1920,0,1920,1080,1") == 0,
          "read once, and out of the environment");
    Check(RunStarted(argv[0], "1920,0,1920,1080,1@" + std::to_string(Now() - 600), "none") == 0,
          "one of ten minutes ago is not followed");
    Check(RunStarted(argv[0], "rubbish", "none") == 0, "rubbish is not followed");

    std::cout << (g_failures == 0 ? "All passed\n" : "FAILED\n");
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

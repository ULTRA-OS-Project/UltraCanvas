// Tests/OpenUrlTest.cpp
// OpenURL hands an address to the system's opener as that program's own
// argument, never through a shell.
//
// An address is often someone else's text: ChatCube opens the links in the
// messages it receives. OpenURL used to run system("xdg-open \"<url>\""), so
// a link with a quote and a "$(...)" in it ran the command inside. Here a
// stand-in xdg-open, first on PATH, writes down the arguments it was given:
//   - an address with quotes, "$(...)", backticks, ';' and spaces arrives as
//     one argument, byte for byte, and nothing in it runs;
//   - an address that starts with '-' (an option to the opener) and one with
//     a line break in it start no opener at all.
//
// Linux and the BSDs only (the platforms whose opener is xdg-open); elsewhere
// it passes with nothing to check. Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasUtils.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#if !defined(__linux__) && !defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
int main() {
    std::cerr << "OpenUrlTest: nothing to check here (xdg-open is Linux's and the BSDs')" << std::endl;
    return 0;
}
#else

#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// What the stand-in wrote: one line per argument it got. Empty when it did
// not run within `seconds` (the opener is started detached, so a moment).
static std::string WaitForArguments(const fs::path& file, double seconds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        std::error_code ec;
        if (fs::exists(fs::path(file.string() + ".done"), ec)) {
            std::ifstream in(file, std::ios::binary);
            std::ostringstream all;
            all << in.rdbuf();
            return all.str();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return {};
}

int main() {
    std::string pattern = (fs::temp_directory_path() / "openurltest-XXXXXX").string();
    const char* made = mkdtemp(pattern.data());
    if (!made) {
        std::cerr << "FAIL: no temporary folder" << std::endl;
        return 1;
    }
    const fs::path dir(made);
    const fs::path args = dir / "arguments";
    const fs::path marker = dir / "ran";
    {
        // Each argument on its own line, then a ".done" file once all are
        // written, so the test never reads a half-written list.
        std::ofstream opener(dir / "xdg-open");
        opener << "#!/bin/sh\n"
               << "for a in \"$@\"; do printf '%s\\n' \"$a\"; done > '" << args.string() << "'\n"
               << ": > '" << args.string() << ".done'\n";
    }
    chmod((dir / "xdg-open").c_str(), 0755);
    const char* oldPath = std::getenv("PATH");
    const std::string path = dir.string() + ":" + (oldPath ? oldPath : "/usr/bin:/bin");
    setenv("PATH", path.c_str(), 1);

    // Every way a shell would have run something: quotes, $(...), backticks,
    // a ';', a space.
    const std::string hostile = "https://example.org/a\"b'c?q=$(touch " + marker.string() + ")&r=`touch " +
                                marker.string() + "`;touch " + marker.string() + " x";
    UltraCanvas::OpenURL(hostile);
    const std::string got = WaitForArguments(args, 10.0);
    TEST("the opener ran", !got.empty());
    TEST("the address is one argument, byte for byte", got == hostile + "\n");
    std::error_code ec;
    TEST("nothing in the address ran", !fs::exists(marker, ec));

    // Refused: no opener starts.
    fs::remove(args, ec);
    fs::remove(fs::path(args.string() + ".done"), ec);
    UltraCanvas::OpenURL("--help");
    UltraCanvas::OpenURL("https://example.org/\nsecond line");
    UltraCanvas::OpenURL("");
    TEST("an option, a line break and an empty address start no opener", WaitForArguments(args, 1.5).empty());

    // A plain address still opens.
    UltraCanvas::OpenURL("https://example.org/path?q=1#top");
    TEST("a plain address opens", WaitForArguments(args, 10.0) == "https://example.org/path?q=1#top\n");

    fs::remove_all(dir, ec);
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}
#endif

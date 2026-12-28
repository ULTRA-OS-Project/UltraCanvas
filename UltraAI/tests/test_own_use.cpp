// UltraAI/tests/test_own_use.cpp
// Whether this computer's user uses AI (UltraAIOwnUse.h): within a program,
// from one program to another, after a program that ended without letting
// go, and what a LentScope keeps out of it. This program starts itself as
// the other one.

#include "UltraAIOwnUse.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

using UltraAI::OwnUse;
namespace fs = std::filesystem;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

template <typename Check>
bool Within(double seconds, Check check) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
    while (std::chrono::steady_clock::now() < end) {
        if (check()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return check();
}

void Sleep(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// As if the last use had been so long ago.
void Age(const fs::path& folder, int seconds) {
    fs::last_write_time(folder / "in-use", fs::file_time_type::clock::now() - std::chrono::seconds(seconds));
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--use") {     // the other program
        OwnUse::SetFolder(argv[2]);
        static const auto use = OwnUse::Begin();
        Sleep(std::atoi(argv[3]));
        std::_Exit(0);                                      // as a crash: nothing is let go
    }
    const fs::path folder = fs::temp_directory_path() /
        ("ultraai-own-use-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    OwnUse::SetFolder(UltraCanvas::PathToUtf8(folder));
    EXPECT_TRUE(!OwnUse::Look().now && OwnUse::Look().secondsAgo < 0 && !OwnUse::Blocks());
    EXPECT_TRUE(!fs::exists(folder));                       // looking leaves nothing behind

    // Another program asks, for a second.
    std::string command = "\"" + std::string(argv[0]) + "\" --use \"" + UltraCanvas::PathToUtf8(folder) + "\" 1000";
#if defined(_WIN32)
    command = "\"" + command + "\"";
#endif
    std::thread other([&] { if (std::system(command.c_str()) != 0) std::abort(); });
    EXPECT_TRUE(Within(10, [] { return OwnUse::Look().now; }));
    // A long answer: the date of its beginning is no measure.
    Age(folder, 3600);
    EXPECT_TRUE(OwnUse::Look().now && OwnUse::Blocks());
    other.join();
    EXPECT_TRUE(Within(2, [] { return !OwnUse::Look().now; }));
    Age(folder, 60);
    EXPECT_TRUE(OwnUse::Blocks() && OwnUse::Look().secondsAgo > 55 && OwnUse::Look().secondsAgo < 90);
    Age(folder, 400);
    EXPECT_TRUE(!OwnUse::Blocks());
    Age(folder, -86400);                                    // a clock that was set back
    EXPECT_TRUE(!OwnUse::Blocks());

    // For others: not marked, on this thread only.
    {
        const OwnUse::LentScope lent;
        const OwnUse::LentScope twice;
        EXPECT_TRUE(OwnUse::Lent() && !OwnUse::Begin());
        std::thread([] { EXPECT_TRUE(!OwnUse::Lent()); }).join();
    }
    EXPECT_TRUE(!OwnUse::Lent() && !OwnUse::Blocks());

    // Two at a time here; in use until the last has ended, which is dated.
    auto one = OwnUse::Begin();
    auto two = OwnUse::Begin();
    EXPECT_TRUE(one && two && OwnUse::Look().now);
    one.reset();
    EXPECT_TRUE(OwnUse::Look().now);
    two.reset();
    EXPECT_TRUE(!OwnUse::Look().now && OwnUse::Blocks());
    Age(folder, 3600);
    EXPECT_TRUE(OwnUse::Look().secondsAgo < 60);            // this process knows better

    // Many threads begin, end and look: nobody waits long, nothing is left.
    std::thread workers[8];
    for (std::thread& w : workers) {
        w = std::thread([] { for (int i = 0; i < 200; ++i) { const auto use = OwnUse::Begin(); (void)OwnUse::Look(); } });
    }
    for (std::thread& w : workers) w.join();
    EXPECT_TRUE(!OwnUse::Look().now);

    // Where the file cannot be written, this process still knows.
    std::error_code ec;
    fs::remove_all(folder, ec);
    { std::FILE* f = UltraCanvas::OpenFileUtf8(UltraCanvas::PathToUtf8(folder), "wb"); EXPECT_TRUE(f); std::fclose(f); }
    {
        const auto use = OwnUse::Begin();
        EXPECT_TRUE(use && OwnUse::Look().now);
    }
    EXPECT_TRUE(!OwnUse::Look().now && OwnUse::Blocks());
    fs::remove(folder, ec);
    std::cout << "test_own_use: OK" << std::endl;
    return 0;
}

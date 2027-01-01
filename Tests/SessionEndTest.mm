// Tests/SessionEndTest.mm
// macOS: a program is asked before its session ends
// (UltraCanvasApplicationBase::onApplicationExitRequest), in time to write down
// what must not be lost: AppKit ends the process without returning to the main
// loop. Windows has a test of its own, SessionEndTest.cpp.
//
// A logout reaches a program as the Apple event "quit" with a reason. This
// program starts itself once per case and sends the event to itself:
//
//     logout   the application is asked, and the process ends
//     menu     the same for Quit in the application menu, which has no event
//     refused  the application refuses the first time: it goes on, and the
//              logout is called off; the second time it ends
//     plain    an application with nothing to say ends, as before
//
// Opens a window.
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"

#import <Cocoa/Cocoa.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

using namespace UltraCanvas;

namespace {

int testCount = 0;
int failCount = 0;

void Test(const std::string& name, bool passed) {
    std::cout << (passed ? "PASS: " : "FAIL: ") << name << std::endl;
    ++testCount;
    if (!passed) ++failCount;
}

// ===== THE PROGRAM THAT IS TOLD TO QUIT =====

void Say(const char* word) {
    const std::string line = std::string("said ") + word + "\n";
    [[maybe_unused]] const ssize_t written = ::write(STDOUT_FILENO, line.data(), line.size());
}

// The quit event's reason and a logout's, as Carbon's AERegistry.h has them;
// its headers would bring Rect and Point along.
constexpr AEKeyword kQuitReason = 'why?';
constexpr OSType kReallyLogOut = 'rlgo';

// What loginwindow sends at a logout.
void SendQuitForLogout() {
    @autoreleasepool {
        NSError* error = nil;
        for (NSAppleEventDescriptor* target in @[ [NSAppleEventDescriptor descriptorWithProcessIdentifier:getpid()],
                                                  [NSAppleEventDescriptor currentProcessDescriptor] ]) {
            NSAppleEventDescriptor* quit =
                [NSAppleEventDescriptor appleEventWithEventClass:kCoreEventClass
                                                         eventID:kAEQuitApplication
                                                targetDescriptor:target
                                                        returnID:kAutoGenerateReturnID
                                                   transactionID:kAnyTransactionID];
            [quit setAttributeDescriptor:[NSAppleEventDescriptor descriptorWithEnumCode:kReallyLogOut]
                              forKeyword:kQuitReason];
            error = nil;
            [quit sendEventWithOptions:NSAppleEventSendNoReply timeout:5.0 error:&error];
            if (!error) { Say("sent"); return; }
        }
        Say([[error localizedDescription] UTF8String]);
    }
}

int RunCase(const std::string& name) {
    // Nothing here may outlive the test.
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        Say("stuck");
        ::_exit(99);
    }).detach();

    UltraCanvasApplication app;
    if (!app.Initialize("SessionEndTest")) return 98;
    WindowConfig config;
    config.title = "SessionEndTest " + name;
    config.width = 320;
    config.height = 200;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) return 97;
    window->Show();

    int asked = 0;
    if (name != "plain") {
        app.onApplicationExitRequest = [&asked, &name] {
            Say("asked");
            return ++asked > 1 || name != "refused";
        };
    }
    app.StartTimer(500, false, [&name](TimerId) {
        if (name == "menu") [NSApp terminate:nil];
        else SendQuitForLogout();
    });
    if (name == "refused") {
        app.StartTimer(2500, false, [](TimerId) {
            Say("still here");
            SendQuitForLogout();
        });
    }
    app.Run();
    return 96;   // AppKit ends the process before this
}

// ===== THE ONE THAT READS WHAT IT SAYS =====

struct Ending {
    int code = -1;
    std::string said;
    int Times(const std::string& word) const {
        int times = 0;
        const std::string line = "said " + word + "\n";
        for (size_t at = said.find(line); at != std::string::npos; at = said.find(line, at + line.size())) ++times;
        return times;
    }
};

Ending Start(const std::string& program, const std::string& name) {
    Ending ending;
    FILE* out = ::popen(("'" + program + "' " + name).c_str(), "r");
    if (!out) return ending;
    char buffer[256];
    while (std::fgets(buffer, sizeof(buffer), out)) ending.said += buffer;
    const int status = ::pclose(out);
    if (WIFEXITED(status)) ending.code = WEXITSTATUS(status);
    std::cout << "--- " << name << ": exit code " << ending.code << "\n" << ending.said;
    return ending;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1) return RunCase(argv[1]);
    std::cout << "=== macOS: the end of the session ===" << std::endl;

    const Ending logout = Start(argv[0], "logout");
    Test("a logout asks the application, once", logout.Times("asked") == 1);
    Test("and the process ends", logout.code == 0);

    const Ending menu = Start(argv[0], "menu");
    Test("so does Quit in the application menu", menu.Times("asked") == 1 && menu.code == 0);

    const Ending refused = Start(argv[0], "refused");
    Test("an application that refuses goes on", refused.Times("still here") == 1);
    Test("and is asked again the next time", refused.Times("asked") == 2 && refused.code == 0);

    const Ending plain = Start(argv[0], "plain");
    Test("one with nothing to say ends", plain.Times("asked") == 0 && plain.code == 0);

    std::cout << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

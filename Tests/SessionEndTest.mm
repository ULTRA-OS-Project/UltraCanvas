// Tests/SessionEndTest.mm
// macOS: a program is asked before its session ends
// (UltraCanvasApplicationBase::onApplicationExitRequest), in time to write down
// what must not be lost: the process ends right after, by AppKit's hand or
// because its main loop returns first. Quit asks its windows about unsaved work instead
// (UltraCanvasApplicationBase::RequestQuit). Windows has a test of its own,
// SessionEndTest.cpp.
//
// A logout reaches a program as the Apple event "quit" with a reason, Quit in
// the Dock as the same event without one. This program starts itself once per
// case, sends the event to itself and says what it is asked:
//
//     logout   the application is asked, no window is, and the process ends
//     dock     the window is asked, and refuses: the program goes on; the
//              second time it agrees, and the main loop returns
//     menu     the same for Quit in the application menu, which sends no event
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

// What loginwindow sends at a logout, and the Dock for Quit.
void SendQuit(bool forLogout) {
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
            if (forLogout) {
                [quit setAttributeDescriptor:[NSAppleEventDescriptor descriptorWithEnumCode:kReallyLogOut]
                                  forKeyword:kQuitReason];
            }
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
    int windowAsked = 0;
    window->onWindowClosing = [&windowAsked] {
        Say("window asked");
        return ++windowAsked > 1;
    };
    window.reset();
    const auto quit = [&name] {
        if (name == "menu") [NSApp terminate:nil];
        else SendQuit(name != "dock");
    };
    const bool twice = name == "menu" || name == "dock" || name == "refused";
    // Counted from the running loop, with the window on the screen.
    app.PostToUIThread([&app, quit, twice] {
        app.StartTimer(500, false, [&app, quit, twice](TimerId) {
            quit();
            if (!twice) return;
            app.StartTimer(2000, false, [quit](TimerId) {
                Say("still here");
                quit();
            });
        });
    });
    app.Run();
    Say("returned");
    return 0;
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
    Test("and no window of it, which could only ask a question", logout.Times("window asked") == 0);
    Test("and the process ends", logout.code == 0);

    for (const char* from : { "dock", "menu" }) {
        const Ending quit = Start(argv[0], from);
        const std::string where = std::string(" (") + from + ")";
        Test("Quit asks the window, which keeps the program running" + where, quit.Times("still here") == 1);
        Test("and asks it again the next time" + where, quit.Times("window asked") == 2);
        Test("then the program ends through its main loop" + where,
             quit.Times("asked") == 1 && quit.Times("returned") == 1 && quit.code == 0);
    }

    const Ending refused = Start(argv[0], "refused");
    Test("an application that refuses goes on", refused.Times("still here") == 1);
    Test("and is asked again the next time", refused.Times("asked") == 2 && refused.code == 0);

    const Ending plain = Start(argv[0], "plain");
    Test("one with nothing to say ends", plain.Times("asked") == 0 && plain.code == 0);

    std::cout << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

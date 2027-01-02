// Tests/SessionEndTest.cpp
// Windows: a program is asked before its session ends
// (UltraCanvasApplicationBase::onApplicationExitRequest), in time to write down
// what must not be lost: Windows ends the process once its windows have
// answered WM_ENDSESSION. macOS has a test of its own, SessionEndTest.mm.
//
// Windows sends the two messages to every window of the program from a process
// of its own; here another thread does, while the main loop runs:
//
//   - a question (WM_QUERYENDSESSION) is agreed to, and a logout called off
//     asks nothing of the application
//   - the end of the session asks it once, however many windows it has, and
//     Windows can tell the user meanwhile what it is waiting for
//   - an installer that wants the program closed (ENDSESSION_CLOSEAPP) closes
//     it, unless the application refuses; one that has nothing to say to a
//     request to quit stays open, as before
//
// Opens two windows.
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
using std::chrono::milliseconds;

namespace {

int testCount = 0;
int failCount = 0;

void Test(const std::string& name, bool passed) {
    std::cout << (passed ? "PASS: " : "FAIL: ") << name << std::endl;
    ++testCount;
    if (!passed) ++failCount;
}

// To each window, as Windows does; true when every one answered TRUE.
bool TellAll(const std::vector<HWND>& windows, UINT message, WPARAM wParam, LPARAM lParam) {
    bool all = true;
    for (HWND hwnd : windows) {
        DWORD_PTR answer = 0;
        if (!SendMessageTimeoutW(hwnd, message, wParam, lParam, SMTO_NORMAL, 10000, &answer)) {
            std::cout << "window did not answer, error " << GetLastError() << std::endl;
            return false;
        }
        all = all && answer != 0;
    }
    return all;
}

} // namespace

int main() {
    std::cout << "=== Windows: the end of the session ===" << std::endl;
    UltraCanvasApplication app;
    if (!app.Initialize("SessionEndTest")) {
        std::cout << "FAIL: the application does not start" << std::endl;
        return EXIT_FAILURE;
    }
    std::vector<std::shared_ptr<UltraCanvasWindow>> windows;
    std::vector<HWND> handles;
    for (const char* title : { "SessionEndTest 1", "SessionEndTest 2" }) {
        WindowConfig config;
        config.title = title;
        config.width = 320;
        config.height = 200;
        auto window = CreateWindow(config);
        if (!window || !window->IsCreated()) {
            std::cout << "FAIL: no window" << std::endl;
            return EXIT_FAILURE;
        }
        window->Show();
        handles.push_back(window->GetNativeHandle());
        windows.push_back(std::move(window));
    }

    std::atomic<int> asked{0};
    std::atomic<bool> agree{true};
    std::atomic<bool> reasonShown{false};
    std::atomic<bool> returned{false};
    const auto reasonAt = [&handles] {
        DWORD length = 0;
        return ShutdownBlockReasonQuery(handles[0], nullptr, &length) && length > 1;
    };
    const auto answer = [&] {
        ++asked;
        reasonShown = reasonAt();
        return agree.load();
    };

    std::thread system([&] {
        const auto onMain = [&app](std::function<void()> task) {
            auto done = std::make_shared<std::promise<void>>();
            app.PostToUIThread([task, done] { task(); done->set_value(); });
            return done->get_future().wait_for(milliseconds(10000)) == std::future_status::ready;
        };
        const auto sessionEnds = [&handles](LPARAM why) {
            const bool agreed = TellAll(handles, WM_QUERYENDSESSION, 0, why);
            TellAll(handles, WM_ENDSESSION, TRUE, why);
            return agreed;
        };
        constexpr LPARAM logout = static_cast<LPARAM>(ENDSESSION_LOGOFF);
        constexpr LPARAM installer = ENDSESSION_CLOSEAPP;
        Test("the main loop runs", onMain([] {}));

        sessionEnds(installer);
        Test("a program with nothing to say stays open for an installer", onMain([] {}) && app.IsRunning());

        onMain([&] { app.onApplicationExitRequest = answer; });
        Test("a logout is agreed to", TellAll(handles, WM_QUERYENDSESSION, 0, logout));
        TellAll(handles, WM_ENDSESSION, FALSE, logout);
        Test("called off, it asks nothing", asked == 0 && app.IsRunning());

        Test("another one is agreed to", sessionEnds(logout));
        Test("its end asks the application, once for its two windows", asked == 1);
        Test("meanwhile Windows can say what it waits for", reasonShown);
        bool reasonLeft = true;
        onMain([&] { reasonLeft = reasonAt(); });
        Test("and not after that", !reasonLeft);
        Test("nothing is closed: the process ends here on its own", app.IsRunning());
        sessionEnds(0);
        Test("a shutdown after it asks again", asked == 2);

        agree = false;
        sessionEnds(installer);
        Test("an installer asks too, and can be refused", asked == 3 && onMain([] {}) && app.IsRunning());
        agree = true;
        sessionEnds(installer);
        Test("agreed to, it has asked", asked == 4);
        // The loop was about to wait for the next event, without an end.
        for (int i = 0; i < 100 && !returned; ++i) std::this_thread::sleep_for(milliseconds(100));
        Test("and the program has closed", returned);
        if (!returned) {
            std::cout << "Tests: " << testCount << ", failed: " << failCount << std::endl;
            std::_Exit(EXIT_FAILURE);
        }
    });
    app.Run();
    returned = true;
    system.join();
    std::cout << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

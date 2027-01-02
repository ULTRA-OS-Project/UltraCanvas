// Tests/OwnerGoesBeforeAnswerTest.cpp
// What left a callback behind goes before the callback runs: a filter on a
// window that is still up, a timer about to run out, work posted to the UI
// thread. The callback must be for nobody then.
//
//  - a window's event filters: one that takes itself off while it runs - its
//    owner goes with the key that closes it - leaves the others' turn as it
//    was;
//  - the screen area picker (UltraCanvasScreenAreaPicker) destroyed while it
//    is open: its window closes, and a key that still arrives there reaches
//    nobody;
//  - the splash screen (UltraCanvasSplashScreen) destroyed while it shows: its
//    window closes and its timeout does not come back;
//  - a panel of the desktop (UltraDesktopPopupPanel): what Later posted, and
//    the close that Escape put off, are dropped with the panel.
//
// What is checked here is what is left; that nothing freed is read is for
// valgrind and AddressSanitizer to say.
//
// Opens real windows, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasScreenAreaPicker.h"
#include "UltraCanvasSplashScreen.h"
#include "UltraCanvasWindow.h"
#include "UltraDesktopPopupPanel.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

using WindowPtr = std::shared_ptr<UltraCanvasWindow>;
using AnyWindow = std::shared_ptr<UltraCanvasWindowBase>;

// The event loop's two queues, run by hand.
struct TestApplication : UltraCanvasApplication {
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;

    void RunFor(int milliseconds) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
        do {
            ProcessTimers();
            ProcessPostedTasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } while (std::chrono::steady_clock::now() < end);
    }
};

bool Open(const AnyWindow& window) {
    return window && window->GetState() != WindowState::Closed && window->GetState() != WindowState::Closing;
}

// The window `act` opened, null when it opened none.
AnyWindow OpenedBy(UltraCanvasApplication& app, const std::function<void()>& act) {
    const std::vector<AnyWindow> before = app.GetWindows();
    act();
    for (const auto& window : app.GetWindows())
        if (Open(window) && std::find(before.begin(), before.end(), window) == before.end()) return window;
    return nullptr;
}

void SendKey(UltraCanvasApplication& app, const AnyWindow& window, UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(e);
}

class Panel : public UltraDesktop::UltraDesktopPopupPanel {
public:
    Panel() : UltraDesktopPopupPanel("Panel", 200, 120) {}
    void Ask(std::function<void()> task) { Later(std::move(task)); }

protected:
    void Build(UltraCanvasWindow&) override {}
    void Unbuild() override {}
};

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Owner Goes Before Answer Suite"        << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("OwnerGoesBeforeAnswerTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "OwnerGoesBeforeAnswerTest";
    cfg.width = 400;
    cfg.height = 300;
    const WindowPtr window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window would not open");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    std::cerr << "\n-- a window's event filters --\n";
    {
        std::string ran;
        // What the filters hold is long enough to be kept apart from the
        // filter itself, so a filter freed while it runs is seen to be.
        const std::string name(64, 'x');
        auto install = [&](const std::string& id, std::function<void()> also) {
            window->InstallEventFilter(id, [&ran, id, name, also](const UCEvent&) {
                if (also) also();
                ran += id + (name.size() == 64 ? " " : "? ");
                return false;
            }, {UCEventType::KeyDown});
        };
        install("first", nullptr);
        install("leaving", [&]() { window->UnInstallWindowEventFilter("leaving"); });
        install("next", nullptr);
        install("last", [&]() { window->UnInstallWindowEventFilter("first"); });
        SendKey(app, window, UCKeys::A);
        TEST("a filter that takes itself off leaves the next its turn: " + ran, ran == "first leaving next last ");
        ran.clear();
        SendKey(app, window, UCKeys::A);
        TEST("those taken off are not asked again: " + ran, ran == "next last ");
        for (const char* id : {"next", "last"}) window->UnInstallWindowEventFilter(id);
        ran.clear();
        SendKey(app, window, UCKeys::A);
        TEST("and none is left at the end", ran.empty());
    }

    std::cerr << "\n-- the screen area picker --\n";
    {
        DesktopScreenImage shot;
        shot.width = 320;
        shot.height = 200;
        shot.stride = shot.width * 4;
        shot.pixels.assign(static_cast<size_t>(shot.stride) * shot.height, 0x80);
        auto picker = std::make_unique<UltraCanvasScreenAreaPicker>();
        int heard = 0;
        picker->onCancelled = [&heard]() { ++heard; };
        const AnyWindow shown = OpenedBy(app, [&]() { picker->Open(shot, ScreenAreaMode::Rectangle, {}); });
        TEST("the picker opens", shown != nullptr);
        picker.reset();
        if (shown) {
            TEST("the picker gone, its window is closed", !Open(shown));
            SendKey(app, shown, UCKeys::Escape);
            TEST("and Escape there reaches nobody", heard == 0);
        }
    }

    std::cerr << "\n-- the splash screen --\n";
    {
        auto splash = std::make_unique<UltraCanvasSplashScreen>();
        int closed = 0;
        splash->onSplashClosed = [&closed]() { ++closed; };
        SplashScreenConfig config;
        config.title = "Splash";
        config.showTimeout = 30;
        const AnyWindow shown = OpenedBy(app, [&]() { splash->Show(config, window.get()); });
        TEST("the splash shows", shown != nullptr);
        splash.reset();
        TEST("the splash gone, its window is closed", !Open(shown));
        app.RunFor(80);
        TEST("its timeout does not come back", closed == 1);
    }

    std::cerr << "\n-- a panel of the desktop --\n";
    {
        auto panel = std::make_unique<Panel>();
        const AnyWindow shown = OpenedBy(app, [&]() { panel->Open(300, 20); });
        TEST("the panel opens", shown != nullptr);
        int done = 0;
        panel->Ask([&done]() { ++done; });
        app.RunFor(10);
        TEST("what it puts off is done after the event", done == 1);
        panel->Ask([&done]() { ++done; });
        if (shown) SendKey(app, shown, UCKeys::Escape);   // closes it, a moment later
        panel.reset();
        TEST("the panel gone, its window is closed", !Open(shown));
        app.RunFor(20);
        TEST("and what it had put off is dropped", done == 1);
    }

    window->Close();
    std::cerr << "\n" << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

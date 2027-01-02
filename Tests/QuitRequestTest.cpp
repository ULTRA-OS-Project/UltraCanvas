// Tests/QuitRequestTest.cpp
// Quit asks about unsaved work before the program ends
// (UltraCanvasApplicationBase::RequestQuit). On macOS, Quit in the application
// menu and the Dock ended every program at once.
//
// This program starts itself once per case, all at the same time. Two windows or three, "a" opened
// first; a window that is asked to close says "<name>?", one that closed says
// "<name> closed", and the test says what it does meanwhile. What is said has
// to come in exactly the expected order:
//
//     agree    nobody has anything to ask: the last opened closes first
//     yes      "b" asks, and "a" is left alone until the answer closes "b"
//     no       the answer keeps "b": "a" is not asked and the program goes on;
//              the next Quit asks again
//     open     a dialog is open: Quit changes nothing until it is answered
//     hides    "b" only hides when it is closed: Quit ends the program
//     busy     "b" refuses without a question: the program goes on
//     child    a window that belongs to "a" asks, and "a" does not close over it
//     native   the question is answered before Close() returns, as with the
//              system's own dialogs
//     own      the application answers Quit itself (onQuitRequest), then not
//
// Needs a display; skips without one.
// Author: UltraCanvas Framework

#include "DisplayRequired.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasWindow.h"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <memory>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace {

constexpr int kNoDisplay = 77;
constexpr int kStuck = 99;

// ===== THE PROGRAM THAT IS TOLD TO QUIT =====

void Say(const std::string& what) {
    const std::string line = "said " + what + "\n";
    [[maybe_unused]] const ssize_t written = ::write(STDOUT_FILENO, line.data(), line.size());
}

using Window = std::shared_ptr<UltraCanvasWindow>;

Window Open(const std::string& name, UltraCanvasWindowBase* parent = nullptr) {
    WindowConfig config;
    config.title = "QuitRequestTest " + name;
    config.width = 320;
    config.height = 200;
    config.parentWindow = parent;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) std::_Exit(kNoDisplay);
    window->onWindowClosing = [name] { Say(name + "?"); return true; };
    window->onWindowClosed = [name] { Say(name + " closed"); };
    window->Show();
    return window;
}

// The window asks whether to close, as one with unsaved work does.
void Asks(const Window& window, const std::string& name) {
    UltraCanvasWindow* raw = window.get();
    window->onWindowClosing = [raw, name] {
        Say(name + "?");
        UltraCanvasDialogManager::ShowConfirmation("Unsaved. Close anyway?", "QuitRequestTest",
                                                   [raw](bool yes) { if (yes) raw->PerformClose(); }, raw);
        return false;
    };
}

void Answer(DialogResult result) {
    const auto dialogs = UltraCanvasDialogManager::GetActiveDialogs();
    if (dialogs.empty()) { Say("no question"); return; }
    Say(result == DialogResult::Yes ? "yes" : "no");
    dialogs.back()->CloseDialog(result);
}

int RunCase(const std::string& name) {
    // Nothing here may outlive the test.
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        Say("stuck");
        std::_Exit(kStuck);
    }).detach();

    UltraCanvasApplication app;
    if (!app.Initialize("QuitRequestTest")) return kNoDisplay;
    UltraCanvasDialogManager::SetUseNativeDialogs(false);
    app.onApplicationExitRequest = [] { Say("exit"); return true; };

    Window a = Open("a"), b;
    std::vector<std::function<void()>> steps;
    const auto quit = [&app] { Say("quit"); app.RequestQuit(); };
    const auto yes = [] { Answer(DialogResult::Yes); };
    const auto no = [] { Answer(DialogResult::No); };

    if (name == "child") {
        b = Open("b", a.get());
        Asks(b, "b");
        steps = { quit, no, quit, yes };
    } else {
        b = Open("b");
        if (name == "agree") steps = { quit };
        if (name == "yes") { Asks(b, "b"); steps = { quit, yes }; }
        if (name == "no") { Asks(b, "b"); steps = { quit, no, quit, yes }; }
        if (name == "open") {
            steps = { [b] { UltraCanvasDialogManager::ShowConfirmation("Anything.", "QuitRequestTest", nullptr, b.get()); },
                      quit, quit, no, quit };
        }
        if (name == "hides") {
            UltraCanvasWindow* raw = b.get();
            b->onWindowClosing = [raw] { Say("b?"); raw->Hide(); return false; };
            steps = { quit };
        }
        if (name == "busy") {
            auto busy = std::make_shared<bool>(true);
            b->onWindowClosing = [busy] { Say("b?"); return !std::exchange(*busy, false); };
            steps = { quit, quit };
        }
        if (name == "native") {
            UltraCanvasWindow* raw = b.get();
            b->onWindowClosing = [raw] { Say("b?"); raw->PerformClose(); return false; };
            steps = { quit };
        }
        if (name == "own") {
            auto own = std::make_shared<bool>(true);
            app.onQuitRequest = [own] { Say("own"); return std::exchange(*own, false); };
            steps = { quit, quit };
        }
    }
    // Each half a second after the one before, counted from the running loop:
    // the windows, and a question before it is answered, are on the screen.
    // Timers set in advance all fire at once in a program that starts slowly.
    size_t step = 0;
    std::function<void()> next = [&] {
        if (step == steps.size()) return;
        app.StartTimer(500, false, [&](TimerId) {
            steps[step++]();
            next();
        });
    };
    app.PostToUIThread(next);
    a.reset();
    b.reset();
    app.Run();
    Say("returned");
    return EXIT_SUCCESS;
}

// ===== THE ONE THAT READS WHAT IT SAYS =====

struct Ending {
    int code = -1;
    std::string said;
};

Ending Start(const std::string& program, const std::string& name) {
    FILE* out = ::popen(("'" + program + "' " + name + " 2>/dev/null").c_str(), "r");
    std::string said;
    char buffer[256];
    while (out && std::fgets(buffer, sizeof(buffer), out)) {
        const std::string line = buffer;
        if (line.rfind("said ", 0) == 0) said += (said.empty() ? "" : ", ") + line.substr(5, line.size() - 6);
    }
    const int status = out ? ::pclose(out) : -1;
    return { WIFEXITED(status) ? WEXITSTATUS(status) : -1, said };
}

struct Case {
    const char* name;
    const char* expected;
    const char* what;
};

} // namespace

int main(int argc, char** argv) {
    if (argc > 1) return RunCase(argv[1]);

    std::cerr << "=== Quit asks about unsaved work ===" << std::endl;
    const bool required = DisplayTest::DisplayRequired();
    const std::vector<Case> cases = {
        { "agree", "quit, b?, b closed, a?, a closed, exit, returned", "with nothing unsaved the program ends" },
        { "yes", "quit, b?, yes, b closed, a?, a closed, exit, returned", "one question at a time, and then it ends" },
        { "no", "quit, b?, no, quit, b?, yes, b closed, a?, a closed, exit, returned",
          "a question answered with No keeps every window" },
        { "open", "quit, quit, no, quit, b?, b closed, a?, a closed, exit, returned",
          "a dialog that is open is answered first" },
        { "hides", "quit, b?, a?, a closed, exit, b closed, returned", "a program that stays in the background ends" },
        { "busy", "quit, b?, quit, b?, b closed, a?, a closed, exit, returned",
          "a window that refuses without a question keeps the program running" },
        { "child", "quit, b?, no, quit, b?, yes, b closed, a?, a closed, exit, returned",
          "a window does not close over the question of one that belongs to it" },
        { "native", "quit, b?, b closed, a?, a closed, exit, returned", "so it ends after the system's own dialogs" },
        { "own", "quit, own, quit, own, b?, b closed, a?, a closed, exit, returned", "an application may answer Quit itself" },
    };
    std::vector<std::future<Ending>> endings;
    for (const Case& c : cases) endings.push_back(std::async(std::launch::async, Start, std::string(argv[0]), std::string(c.name)));

    int failures = 0;
    bool noDisplay = false;
    for (size_t i = 0; i < cases.size(); ++i) {
        const Ending ending = endings[i].get();
        if (ending.code == kNoDisplay) { noDisplay = true; continue; }
        const bool ok = ending.code == 0 && ending.said == cases[i].expected;
        std::cerr << (ok ? "  PASS: " : "  FAIL: ") << cases[i].what << std::endl;
        if (ok) continue;
        ++failures;
        std::cerr << "        exit code " << ending.code << "\n        said:     " << ending.said
                  << "\n        expected: " << cases[i].expected << std::endl;
    }
    if (noDisplay) {
        std::cerr << (required ? "FAIL: a display was required, and no window opened" : "SKIP: no window opened") << std::endl;
        return required ? 1 : 0;
    }
    std::cerr << (failures ? "FAILED" : "All passed") << std::endl;
    return failures ? 1 : 0;
}

// Tests/ExitFromSignalTest.cpp
// A program told to quit by a signal ends by itself, by way of its main loop
// (UltraCanvasApplicationBase::RequestExitFromSignal).
//
// UltraFiler, UltraPaint, UltraViewer and UltraWin Manager called std::exit
// inside the handler: the program crashed in some runs and hung in others,
// and the copy left behind made the next start say "already running". The
// call the other applications used only set a flag, and a loop that waited
// for an event was not woken when the signal arrived on another thread.
//
// This program starts itself once per case, all at the same time, sends the
// signals and reads what each copy says:
//
//     idle     the main thread waits for events
//     thread   the same, and the signal goes to a worker thread
//     early    the signal comes before Run()
//     dialog   a native dialog is open (GTK's loop, not ours)
//     refused  the application refuses the first request, grants the second
//     stuck    the main thread never comes back: a second signal at once
//              changes nothing, one after SignalPatience ends the process
//     lost     no signal at all: the display server closes the connection, as
//              it does at the end of a session; the application is told once
//              (onDisplayLost) before the process ends
//
// Needs a display; skips without one.
// Version: 1.1.0 - the display server closes the connection (onDisplayLost)
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "DisplayRequired.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasWindow.h"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <future>
#include <iostream>
#include <poll.h>
#include <sys/socket.h>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace UltraCanvas;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

namespace {

constexpr int kNoDisplay = 77;

// ===== THE PROGRAM THAT IS TOLD TO QUIT =====

void OnSignal(int) { UltraCanvasApplicationBase::RequestExitFromSignal(); }

void Say(const char* word) {
    const std::string line = std::string(word) + "\n";
    [[maybe_unused]] const ssize_t written = ::write(STDOUT_FILENO, line.data(), line.size());
}

void BlockSignals(int how) {
    sigset_t quit;
    sigemptyset(&quit);
    sigaddset(&quit, SIGTERM);
    pthread_sigmask(how, &quit, nullptr);
}

int RunCase(const std::string& name) {
    std::signal(SIGTERM, OnSignal);
    if (name == "thread") {
        BlockSignals(SIG_BLOCK);   // in this thread, and in those the application starts
        std::thread([] {
            BlockSignals(SIG_UNBLOCK);
            for (;;) ::pause();
        }).detach();
    }

    UltraCanvasApplication app;
    if (!app.Initialize("ExitFromSignalTest")) return kNoDisplay;
    WindowConfig config;
    config.title = "ExitFromSignalTest " + name;
    config.width = 320;
    config.height = 200;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) return kNoDisplay;
    window->onWindowClosed = [] { Say("closed"); };
    window->Show();

    int asked = 0;
    if (name == "refused") app.onApplicationExitRequest = [&asked] { Say("asked"); return ++asked > 1; };
    if (name == "early") std::raise(SIGTERM);

    app.onDisplayLost = [] { Say("lost"); };

    app.PostToUIThread([&name, &app] {
        Say("ready");
        // What the server's end looks like from here, without ending the server.
        if (name == "lost") ::shutdown(ConnectionNumber(app.GetDisplay()), SHUT_RDWR);
        if (name == "stuck") for (;;) ::pause();
        if (name == "dialog") UltraCanvasNativeDialogs::ShowInfo("This window closes by itself.", "ExitFromSignalTest");
    });
    app.Run();
    Say("returned");
    return EXIT_SUCCESS;
}

// ===== THE ONE THAT TELLS IT =====

struct Ending {
    bool ended = false;     // by itself, in time
    int code = -1;          // its exit code, or minus the signal that killed it
    std::string said;
    bool aliveAfterSecond = false;
    long long took = 0;     // ms from the last signal to the end

    bool Said(const char* word) const { return said.find(std::string(word) + "\n") != std::string::npos; }
};

// `signals`: when each is sent, in ms after the program is ready.
Ending Tell(const std::string& program, const std::string& name, const std::vector<int>& signals) {
    Ending ending;
    int out[2];
    if (::pipe(out) != 0) return ending;
    const char* arguments[] = { program.c_str(), name.c_str(), nullptr };
    const pid_t child = ::fork();
    if (child < 0) return ending;
    if (child == 0) {
        ::dup2(out[1], STDOUT_FILENO);
        ::close(out[0]);
        ::close(out[1]);
        ::execv(arguments[0], const_cast<char* const*>(arguments));
        ::_exit(126);
    }
    ::close(out[1]);

    int status = 0;
    bool gone = false;
    const auto read = [&](int ms) {
        pollfd waiting{ out[0], POLLIN, 0 };
        if (::poll(&waiting, 1, ms) <= 0) return;
        char buffer[256];
        const ssize_t got = ::read(out[0], buffer, sizeof(buffer));
        if (got > 0) ending.said.append(buffer, static_cast<size_t>(got));
        else std::this_thread::sleep_for(milliseconds(5));   // closed: the end is near
    };
    const auto wait = [&](Clock::time_point until, const char* word) {
        while (!gone && Clock::now() < until && !(word && ending.Said(word))) {
            read(20);
            gone = ::waitpid(child, &status, WNOHANG) == child;
        }
    };

    wait(Clock::now() + std::chrono::seconds(60), signals.empty() ? "returned" : "ready");
    auto last = Clock::now();
    if (!signals.empty()) {
        // Into the wait: the loop has nothing left to do by then.
        wait(Clock::now() + milliseconds(700), nullptr);
        const auto start = Clock::now();
        for (size_t i = 0; i < signals.size() && !gone; ++i) {
            wait(start + milliseconds(signals[i]), nullptr);
            if (gone) break;
            if (i == 2) ending.aliveAfterSecond = true;
            ::kill(child, SIGTERM);
            last = Clock::now();
        }
    }
    wait(Clock::now() + std::chrono::seconds(20), nullptr);
    ending.ended = gone;
    ending.took = std::chrono::duration_cast<milliseconds>(Clock::now() - last).count();
    if (!gone) {
        ::kill(child, SIGKILL);
        ::waitpid(child, &status, 0);
    }
    for (int i = 0; i < 8; ++i) read(0);
    ::close(out[0]);
    ending.code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
    return ending;
}

int g_failures = 0;

void Check(bool ok, const std::string& what, const Ending& ending) {
    std::cerr << (ok ? "  PASS: " : "  FAIL: ") << what;
    if (!ok) {
        ++g_failures;
        std::cerr << " (" << (ending.ended ? "ended" : "had to be killed") << ", code " << ending.code << ", "
                  << ending.took << " ms, said: " << ending.said << ")";
    }
    std::cerr << std::endl;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1) return RunCase(argv[1]);

    std::cerr << "=== A signal to quit ends the program ===" << std::endl;
    const bool required = DisplayTest::DisplayRequired();
    if (!std::getenv("DISPLAY")) {
        std::cerr << (required ? "FAIL: a display was required, and there is no DISPLAY" : "SKIP: no DISPLAY") << std::endl;
        return required ? 1 : 0;
    }

    const int patience = static_cast<int>(UltraCanvasApplicationBase::SignalPatience.count()) + 300;
    const std::string program = "/proc/self/exe";
    const auto start = [&program](const char* name, std::vector<int> signals) {
        return std::async(std::launch::async, Tell, program, std::string(name), std::move(signals));
    };
    auto idle = start("idle", { 0 });
    auto thread = start("thread", { 0 });
    auto early = start("early", {});
    auto dialog = start("dialog", { 0 });
    auto refused = start("refused", { 0, patience });
    auto stuck = start("stuck", { 0, 200, patience });
    auto lost = start("lost", {});

    const Ending plain = idle.get();
    if (plain.code == kNoDisplay) {
        std::cerr << (required ? "FAIL: a display was required, and the application would not start"
                               : "SKIP: the application would not start") << std::endl;
        return required ? 1 : 0;
    }
    const auto clean = [](const Ending& e) { return e.ended && e.code == 0 && e.Said("closed") && e.Said("returned"); };
    Check(clean(plain), "a waiting program ends, its window closed and main returned", plain);
    const Ending onThread = thread.get();
    Check(clean(onThread), "so it does when the signal arrives on another thread", onThread);
    const Ending before = early.get();
    Check(clean(before), "a signal before the main loop is not lost", before);
    const Ending inDialog = dialog.get();
    Check(clean(inDialog), "an open native dialog does not hold it up", inDialog);
    const Ending twice = refused.get();
    Check(clean(twice) && twice.said.find("asked\nasked\n") != std::string::npos,
          "a refused request leaves it running, and the next signal asks again", twice);
    const Ending hung = stuck.get();
    Check(hung.aliveAfterSecond, "two signals in a row do not cut a slow program off", hung);
    Check(hung.ended && hung.code == EXIT_FAILURE && !hung.Said("returned"),
          "a later one ends a program that no longer reacts", hung);
    const Ending gone = lost.get();
    Check(gone.ended && gone.said == "ready\nlost\n",
          "a program whose display is gone is told once, and ends", gone);
    Check(!plain.Said("lost") && !inDialog.Said("lost"), "one that quits otherwise is not", plain);

    std::cerr << (g_failures ? "FAILED" : "All passed") << std::endl;
    return g_failures ? 1 : 0;
}

// Tests/ScriptWindowTest.cpp
// UltraCanvasScriptWindow with an application of its own around it: a script
// that answers at once and one that goes on after onRun has returned, its
// lines while it runs, Stop, a file opened from outside, the draft, and the
// syntax chosen. ArtCreatorScriptTest has it with a real application's
// scripts. Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DisplayRequired.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasScriptWindow.h"
#include "UltraScript/UltraScriptExecutor.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <system_error>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    std::cerr << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (!ok) ++failures;
}

std::string ReadAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

UltraScriptResult Succeeded() {
    UltraScriptResult r;
    r.success = true;
    return r;
}

} // namespace

int main(int argc, char** argv) {
#if defined(__linux__)
    if (!std::getenv("DISPLAY")) {
        std::cerr << "SKIP: no display" << std::endl;
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
#endif
    (void)argc;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / ("script-window-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root, ec);

    UltraCanvasApplication app;
    if (!app.Initialize(argv[0] ? argv[0] : "ScriptWindowTest")) {
        std::cerr << "SKIP: application initialize failed" << std::endl;
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }

    // The application's own window, which stays while the editor comes and goes.
    WindowConfig config;
    config.width = 300;
    config.height = 200;
    auto host = CreateWindow(config);
    host->Show();

    const UltraScriptEnvironment names;             // the standard library
    UltraScriptSyntax kept = UltraScriptSyntax::Modern;
    const auto options = [&]() {
        UltraCanvasScriptWindowOptions o;
        o.translate = [&names](const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to) { return UltraScriptWriter::Translate(script, from, to, names); };
        o.reference = [&names](UltraScriptSyntax s) { return names.DictionaryText(s); };
        o.firstScript = "log(\"hello\");\n";
        o.draftFile = root / "kept" / "draft.ultrascript";
        o.syntax = kept;
        o.onSyntaxChosen = [&kept](UltraScriptSyntax s) { kept = s; };
        return o;
    };
    // A turn of the event loop waits for something to do; it lets go of closed windows.
    const auto settle = [&]() {
        for (int i = 0; i < 5; ++i) {
            app.PostToUIThread([]() {});
            app.RunOnce();
        }
    };
    const auto open = [&]() {
        auto w = std::make_shared<UltraCanvasScriptWindow>(options());
        w->Create();
        w->Show();
        settle();
        return w;
    };
    auto window = open();
    const auto runLabel = [&]() {
        const auto* b = dynamic_cast<UltraCanvasButton*>(window->FindChildById("script-run"));
        return b ? b->GetText() : std::string("(none)");
    };

    std::cerr << "-- a script that ends at once --" << std::endl;
    window->onRun = [&names](const std::string& script, const auto& log, const auto&, const auto& done) {
        UltraScriptExecutor executor(names);
        executor.onLog = log;
        done(executor.Execute(script, UltraScriptParser::SyntaxOf(script)));
    };
    Check(window->GetScript() == "log(\"hello\");\n", "the first script is there");
    window->Run();
    Check(window->GetOutput().rfind("hello", 0) == 0 && !window->IsRunning(), "and runs: " + window->GetOutput());
    Check(ReadAll(root / "kept" / "draft.ultrascript") == "log(\"hello\");\n", "it was kept before");

    std::cerr << "-- one that goes on --" << std::endl;
    UltraCanvasScriptWindow::Say log;
    std::function<void(const UltraScriptResult&)> done;
    int runs = 0, stops = 0;
    window->onRun = [&](const std::string&, const auto& say, const auto& progress, const auto& end) {
        ++runs;
        log = say;
        done = end;
        progress("Waiting for the kettle");
    };
    const std::string idle = runLabel();
    window->Run();
    Check(window->IsRunning() && window->GetOutput().rfind("Waiting for the kettle", 0) == 0, "what is waited for is said: " + window->GetOutput());
    Check(runLabel() == idle, "without onStop the button stays Run: " + runLabel());
    log("one");
    Check(window->GetOutput().rfind("one", 0) == 0, "a line shows as it comes: " + window->GetOutput());
    done(Succeeded());
    Check(!window->IsRunning() && window->GetOutput().rfind("one", 0) == 0, "the end keeps it: " + window->GetOutput());

    window->onStop = [&]() { ++stops; };
    window->Run();
    Check(runs == 2 && runLabel() != idle, "with onStop the button is Stop while it runs: " + runLabel());
    window->Run();
    Check(runs == 2 && stops == 1 && window->IsRunning(), "which asks the script to end, and waits for its answer");
    UltraScriptResult stopped;
    stopped.errorType = "Stopped";
    stopped.errorMessage = "Stopped";
    done(stopped);
    Check(!window->IsRunning() && runLabel() == idle && window->GetOutput().find("Stopped") != std::string::npos, "then it is Run again: " + window->GetOutput());

    std::cerr << "-- files --" << std::endl;
    const fs::path file = root / PathFromUtf8("gr\xC3\xB6\xC3\x9F" "e.ultrascript"), picture = root / "picture.ultrascript";
    std::ofstream(file, std::ios::binary) << "\xEF\xBB\xBF" "set x to 5\nlog x\n";
    std::ofstream(picture, std::ios::binary) << std::string("\x89PNG\0\0", 6);
    std::string text, error;
    Check(UltraCanvasScriptWindow::ReadScript(PathToUtf8(file), text, error) && text == "set x to 5\nlog x\n", "a script file is read, without its byte order mark");
    Check(!UltraCanvasScriptWindow::ReadScript(PathToUtf8(picture), text, error), "a file that is no text is not");
    Check(!UltraCanvasScriptWindow::ReadScript(PathToUtf8(root / "none.ultrascript"), text, error) && !error.empty(), "nor one that is not there: " + error);
    window->OpenFile(PathToUtf8(file));
    Check(window->GetScript() == "set x to 5\nlog x\n" && window->GetSyntax() == UltraScriptSyntax::Natural, "OpenFile shows it, in its syntax");
    Check(window->GetWindowTitle().find("gr\xC3\xB6\xC3\x9F" "e.ultrascript") == 0, "with its name in the title: " + window->GetWindowTitle());

    std::cerr << "-- the syntax and the draft --" << std::endl;
    window->ChooseSyntax(UltraScriptSyntax::Modern);
    Check(window->GetScript().find("x = 5") != std::string::npos && kept == UltraScriptSyntax::Modern, "written in Modern: " + window->GetScript());
    window->ChooseSyntax(UltraScriptSyntax::Natural);
    Check(kept == UltraScriptSyntax::Natural, "the choice is handed over to be kept");
    window->SetScript("");
    window->TakeRecorded("log(\"rec\");\n");
    Check(window->GetScript() == "log \"rec\"\n", "what is recorded comes in it: " + window->GetScript());
    window->SaveDraft();

    // Closed while a script is at work: its answer finds nobody, and nothing breaks.
    window->Run();
    window->Close();
    window.reset();
    settle();
    log("late");
    done(Succeeded());
    window = open();
    Check(window->GetScript() == "log \"rec\"\n" && window->GetSyntax() == UltraScriptSyntax::Natural, "opened again, what was in it is there: " + window->GetScript());

    window->Close();
    window.reset();
    settle();
    host->Close();
    fs::remove_all(root, ec);
    std::cerr << failures << " failure(s)" << std::endl;
    return failures == 0 ? 0 : 1;
}

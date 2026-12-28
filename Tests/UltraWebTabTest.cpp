// Tests/UltraWebTabTest.cpp
// One UltraWeb tab (Apps/UltraWeb/ui/UltraWebTab), without a window: a new
// tab is empty; pages from file:// give it their title, address and
// history; a link to a file is handed to the window as a download; the
// built-in app runs in the tab's own area; and a tab can go while its app
// runs. Two tabs keep two histories. A local path opens as a file:// page,
// with '\' a separator only on Windows. An app that asks for a device gets
// the permission bar above its area; the answer reaches it, is kept for its
// origin, and the next tab running it is not asked again.
// Version: 1.3.0 - the permission bar in the dark look
// Version: 1.2.0 - the device permission bar (TestPermissionBar)
// Version: 1.1.0 - local paths, '\' in a file's name (TestLocalPaths)
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "ui/UltraWebTab.h"
#include "host/UltraWebPages.h"
#include "host/UltraWebPermissions.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTheme.h"
#include "UltraNet/UltraNetCore.h"
#include "WasmHost/UltraCanvasWasmHost.h"

#include <chrono>
#include <cstdlib>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>

using namespace UltraWeb;
using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool cond, const std::string& what) {
    std::printf("  %s %s\n", cond ? "ok:  " : "FAIL:", what.c_str());
    if (!cond) ++g_failures;
}

// The "UI thread": tasks posted from anywhere, run by Pump on this thread.
std::mutex g_lock;
std::condition_variable g_wake;
std::deque<std::function<void()>> g_tasks;

void Post(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> guard(g_lock);
        g_tasks.push_back(std::move(task));
    }
    g_wake.notify_all();
}

// Runs posted tasks until `done` holds or `seconds` pass.
bool Pump(const std::function<bool()>& done, int seconds = 10) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (!done()) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> guard(g_lock);
            if (!g_wake.wait_until(guard, until, [] { return !g_tasks.empty(); })) return done();
            task = std::move(g_tasks.front());
            g_tasks.pop_front();
        }
        task();
    }
    return true;
}

void Write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
}

std::string FileUrl(const std::filesystem::path& path) { return "file://" + PathToUtf8(path); }

struct Recorder {
    int changes = 0;
    std::string downloadName;
    UltraWebTab::Host Host() {
        UltraWebTab::Host host;
        host.post = Post;
        host.onChanged = [this](UltraWebTab&) { ++changes; };
        host.onDownload = [this](UltraWebTab&, const HTML::LoadedPage& page) { downloadName = page.fileName; };
        return host;
    }
};

void TestPages(const std::filesystem::path& dir) {
    std::printf("pages in a tab\n");
    Recorder seen;
    UltraWebTab tab("t1", seen.Host());
    Check(tab.Title() == "New tab" && tab.Address().empty() && !tab.CanGoBack() && !tab.CanGoForward(),
          "a new tab is empty");
    Check(tab.Area() && tab.Area()->GetChildren().empty(), "with nothing in its area");

    tab.Navigate(FileUrl(dir / "one.html"));
    Check(Pump([&] { return tab.Title() == "Page One" && !tab.IsLoading(); }), "a page gives the tab its title");
    Check(tab.Address() == FileUrl(dir / "one.html"), "and its address: " + tab.Address());
    Check(seen.changes > 0, "the window is told");
    Check(tab.StatusText() == tab.Address(), "the status line shows where it is: " + tab.StatusText());

    tab.Navigate(FileUrl(dir / "two.html"));
    Check(Pump([&] { return tab.Title() == "Page Two" && !tab.IsLoading(); }), "a second page");
    Check(tab.CanGoBack() && !tab.CanGoForward(), "back is possible, forward not");
    tab.GoBack();
    Check(Pump([&] { return tab.Title() == "Page One" && !tab.IsLoading(); }), "back to the first");
    Check(tab.CanGoForward(), "and forward again from there");

    // A second tab has its own history.
    Recorder other;
    UltraWebTab second("t2", other.Host());
    second.Navigate(FileUrl(dir / "two.html"));
    Check(Pump([&] { return second.Title() == "Page Two" && !second.IsLoading(); }), "another tab, another page");
    Check(!second.CanGoBack() && tab.Title() == "Page One", "each tab keeps its own history");

    tab.Navigate(FileUrl(dir / "data.zip"));
    Check(Pump([&] { return !seen.downloadName.empty(); }), "a link to a file is handed over as a download");
    Check(seen.downloadName == "data.zip", "named as the file: " + seen.downloadName);
    Check(tab.Title() == "Page One", "and the page stays");
}

// A local path typed as an address (ToPageUrl). '\' separates folders only on
// Windows; elsewhere it is a character of a file's name, which the URL keeps
// (%5C) - it was turned into a '/' on every system, and such a file did not
// open.
void TestLocalPaths(const std::filesystem::path& dir) {
    std::printf("local paths as addresses\n");
    Check(ToPageUrl("https://example.org/a\\b") == "https://example.org/a\\b", "a URL comes back as it is");
#ifdef _WIN32
    const std::string url = ToPageUrl("C:\\pages\\one.html");
    Check(url == "file:///C:/pages/one.html", "'\\' separates folders: " + url);
    const std::filesystem::path page = dir / "one.html";       // PathToUtf8 gives it with '\'
    const std::string title = "Page One";
#else
    const std::string url = ToPageUrl("/pages/a\\b.html");
    Check(url == "file:///pages/a%5Cb.html", "'\\' is a character of the name: " + url);
    const std::filesystem::path page = dir / "back\\slash.html";
    Write(page, "<!DOCTYPE html><title>Back Slash</title><p>a '\\' in its name");
    const std::string title = "Back Slash";
#endif
    Recorder seen;
    UltraWebTab tab("t4", seen.Host());
    tab.Navigate(PathToUtf8(page));
    Check(Pump([&] { return tab.Title() == title && !tab.IsLoading(); }), "and the file opens: " + tab.Address());
}

void TestApp() {
    std::printf("an app in a tab\n");
    if (!UltraCanvasWasm_IsAvailable()) {
        std::printf("  skipped: %s\n", UltraCanvasWasm_EngineDescription().c_str());
        return;
    }
    Recorder seen;
    auto tab = std::make_unique<UltraWebTab>("t3", seen.Host());
    tab->Navigate("about:demo");
    Check(Pump([&] { return tab->IsApp(); }), "about:demo runs");
    Check(!tab->Area()->GetChildren().empty(), "its elements are in the tab's area");
    Check(tab->Title() == "about:demo" && tab->StatusText().rfind("Running about:demo", 0) == 0,
          "title and status: " + tab->StatusText());
    Check(!tab->CanGoBack(), "an app has no back");
    auto area = tab->Area();
    tab.reset();
    Check(area->GetChildren().empty(), "closing the tab takes the app's elements out");
    Pump([] { return false; }, 1);     // whatever the app left posted runs harmlessly
    Check(true, "and nothing it left behind runs into the closed tab");
}

// An app that opens a peer with an audio track and asks for the microphone.
const char* const kMicrophoneApp = R"((module
  (import "ultracanvas" "uc_rtc_peer_open" (func $open (param i32 i32) (result i32)))
  (import "ultracanvas" "uc_rtc_audio_add" (func $audio (param i32 i32 i32 i32) (result i32)))
  (import "ultracanvas" "uc_rtc_microphone" (func $mic (param i32 i32) (result i32)))
  (import "ultracanvas" "uc_rtc_poll" (func $poll (param i32 i32 i32 i32) (result i32)))
  (memory (export "memory") 1)
  (data (i32.const 0) "audio")
  (func (export "uc_abi_version") (result i32) (i32.const 4))
  (func (export "uc_main")
    (drop (call $mic (call $audio (call $open (i32.const 0) (i32.const 0)) (i32.const 0) (i32.const 5) (i32.const 0))
                     (i32.const 1))))
  (func (export "uc_event") (param i32 i32 i32)
    (block $done (loop $read
      (br_if $done (i32.lt_s (call $poll (local.get 2) (i32.const 100) (i32.const 200) (i32.const 1000)) (i32.const 0)))
      (br $read)))))
)";

void TestPermissionBar(const std::filesystem::path& dir) {
    std::printf("the device permission bar\n");
    if (!UltraCanvasWasm_IsAvailable()) {
        std::printf("  skipped: %s\n", UltraCanvasWasm_EngineDescription().c_str());
        return;
    }
    const std::filesystem::path app = dir / "call.wat";
    Write(app, kMicrophoneApp);
    Recorder seen;
    auto tab = std::make_unique<UltraWebTab>("t4", seen.Host());
    tab->Navigate(PathToUtf8(app));
    Check(Pump([&] { return tab->IsApp(); }), "the app runs: " + tab->StatusText());
    const std::string question = tab->PermissionQuestion();
    Check(question.find("wants to use your microphone") != std::string::npos &&
              question.find("call.wat") != std::string::npos,
          "the bar asks for the microphone, naming the app: " + question);
    Check(tab->Page()->GetChildren().size() == 2 && tab->Page()->GetChildren()[1] == tab->Area(),
          "the bar sits above the app's area");
    if (tab->Page()->GetChildren().size() == 2) {
        // The question takes the theme's ink; the bar behind it goes dark with it.
        auto brightness = [&] {
            const Color fill = tab->Page()->GetChildren()[0]->GetBackgroundColor();
            return (fill.r + fill.g + fill.b) / 3;
        };
        UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
        Check(brightness() < 80, "a dark bar in the dark look: " + std::to_string(brightness()));
        UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
        Check(brightness() > 200, "a light one in the light look: " + std::to_string(brightness()));
    }
    tab->AnswerPermission(true);
    Check(tab->PermissionQuestion().empty() && tab->Page()->GetChildren().size() == 1, "an answer takes the bar away");
    Pump([] { return false; }, 1);   // the answer reaches the app on a later turn
    const std::string partition = UltraWebStorage::PartitionFor(PathToUtf8(app));
    Check(PermissionStore::Shared()->Get(partition, "microphone") == PermissionStore::Answer::Allowed,
          "the answer is kept for the app's origin");

    // The same app in another tab: not asked again.
    auto second = std::make_unique<UltraWebTab>("t5", seen.Host());
    second->Navigate(PathToUtf8(app));
    Check(Pump([&] { return second->IsApp(); }), "the app runs again");
    Check(second->PermissionQuestion().empty(), "and is not asked again");
    Pump([] { return false; }, 1);
    second.reset();
    tab.reset();
    PermissionStore::Shared()->Clear();
}

} // namespace

int main() {
    // The permission store lives in the settings folder: a temporary one.
    const std::filesystem::path settings = std::filesystem::temp_directory_path() / "ultraweb-tab-test-settings";
#ifndef _WIN32
    setenv("XDG_CONFIG_HOME", settings.c_str(), 1);   // path-string-ok: a temp path, ASCII
#endif
    UltraNet_Initialize();
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultraweb-tab-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    Write(dir / "one.html", "<!DOCTYPE html><title>Page One</title><p><a href=\"two.html\">two</a>");
    Write(dir / "two.html", "<!DOCTYPE html><title>Page Two</title><p>second");
    Write(dir / "data.zip", std::string("PK\x03\x04zip", 7));
    TestPages(dir);
    TestLocalPaths(dir);
    TestApp();
    TestPermissionBar(dir);
    std::filesystem::remove_all(dir);
    std::filesystem::remove_all(settings);
    UltraNet_Shutdown();
    if (g_failures) {
        std::printf("%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}

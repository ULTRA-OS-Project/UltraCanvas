// Tests/MediaViewerFullScreenTest.cpp
// The media viewer's full screen (SetFullScreen, the toolbar's full-screen
// button, F11) and the slideshow button that shows pause while it plays.
// Full screen puts the bars aside and Escape brings them back; the release of
// that Escape is the viewer's too, so a window that closes on Escape
// (UltraCanvasMediaViewerWindow) stays open. A host that hides the viewer's
// toolbar keeps F11 for itself.
//
// Runs headless: no window, so only the viewer's own side of full screen is
// seen (the bars, the state, the callback); the keys go in through OnEvent,
// where they bubble from a focused toolbar control.
// Version: 1.0.0
// Last Modified: 2026-12-09
// Author: UltraCanvas Framework

#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

void WriteFile(const fs::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    out << content;
}

std::shared_ptr<UltraCanvasButton> FindButton(UltraCanvasUIElement* root, const std::string& id) {
    if (!root) return nullptr;
    if (root->GetIdentifier() == id) {
        auto b = std::dynamic_pointer_cast<UltraCanvasButton>(root->shared_from_this());
        if (b) return b;
    }
    if (auto* c = dynamic_cast<UltraCanvasContainer*>(root)) {
        for (const auto& child : c->GetChildren())
            if (auto b = FindButton(child.get(), id)) return b;
    }
    return nullptr;
}

UCEvent Key(UCEventType type, UCKeys key) {
    UCEvent e;
    e.type = type;
    e.virtualKey = key;
    return e;
}

} // namespace

int main() {
    std::cout << "MediaViewerFullScreenTest\n";
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8(
        "uc-mediaviewer-fullscreen-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    std::vector<std::string> files;
    for (const char* name : { "one.txt", "two.txt" }) {
        WriteFile(dir / name, std::string(name) + "\n");
        files.push_back(PathToUtf8(dir / name));
    }

    auto viewer = CreateMediaViewer("Viewer", 0, 0, 900, 600);
    viewer->SetFiles(files, 0);
    int changes = 0;
    bool lastChange = false;
    viewer->onFullScreenChanged = [&](bool on) { ++changes; lastChange = on; };

    std::cout << "\nThe toolbar\n";
    Check(FindButton(viewer.get(), "mv_fullscreen") != nullptr, "a full-screen button on the toolbar");

    std::cout << "\nSetFullScreen\n";
    Check(!viewer->IsFullScreen(), "not full screen to begin with");
    viewer->SetFullScreen(true);
    Check(viewer->IsFullScreen(), "full screen");
    Check(!viewer->GetTopBarsVisible() && !viewer->GetInfoBarVisible(), "the bars are put aside");
    Check(changes == 1 && lastChange, "onFullScreenChanged heard it once");
    viewer->SetFullScreen(true);
    Check(changes == 1, "asked again, nothing changes");

    std::cout << "\nEscape\n";
    Check(viewer->OnEvent(Key(UCEventType::KeyDown, UCKeys::Escape)), "Escape is taken");
    Check(!viewer->IsFullScreen(), "and ends full screen");
    Check(viewer->GetTopBarsVisible() && viewer->GetInfoBarVisible(), "the bars are back");
    Check(changes == 2 && !lastChange, "onFullScreenChanged heard the end");
    Check(viewer->OnEvent(Key(UCEventType::KeyUp, UCKeys::Escape)),
          "its release is swallowed (a window closing on Escape stays open)");
    Check(!viewer->OnEvent(Key(UCEventType::KeyDown, UCKeys::Escape)),
          "Escape out of full screen is not the viewer's");
    Check(!viewer->OnEvent(Key(UCEventType::KeyUp, UCKeys::Escape)),
          "and its release goes on to the host");

    std::cout << "\nF11\n";
    Check(viewer->OnEvent(Key(UCEventType::KeyDown, UCKeys::F11)) && viewer->IsFullScreen(),
          "F11 goes full screen");
    Check(viewer->OnEvent(Key(UCEventType::KeyDown, UCKeys::F11)) && !viewer->IsFullScreen(),
          "F11 again comes back");
    viewer->SetTopBarsVisible(false);
    Check(!viewer->OnEvent(Key(UCEventType::KeyDown, UCKeys::F11)) && !viewer->IsFullScreen(),
          "a host that hides the toolbar keeps F11");
    viewer->SetFullScreen(true);
    viewer->SetFullScreen(false);
    Check(!viewer->GetTopBarsVisible() && viewer->GetInfoBarVisible(),
          "full screen puts back what the host had chosen");
    viewer->SetTopBarsVisible(true);

    std::cout << "\nThe slideshow button\n";
    auto play = FindButton(viewer.get(), "mv_play");
    Check(play != nullptr, "the slideshow button is there");
    if (play) {
        Check(!play->IsPressed() && play->GetTooltip() == "Start the slideshow (Space)", "at rest: play");
        viewer->PlaySlideshow();
        Check(play->IsPressed() && play->GetTooltip() == "Pause the slideshow (Space)",
              "playing: pressed, and says pause");
        viewer->PauseSlideshow();
        Check(!play->IsPressed() && play->GetTooltip() == "Start the slideshow (Space)", "paused: play again");
    }

    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << "\n" << (g_failures ? "FAILED: " + std::to_string(g_failures) : std::string("All passed")) << "\n";
    return g_failures ? 1 : 0;
}

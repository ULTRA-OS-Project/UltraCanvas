// Tests/MediaViewerAutoReplayTest.cpp
// The media viewer's Auto-replay (SetAutoReplay, the repeat toggle on its
// toolbar): with it on, an entry that has finished - a clip or a sound that
// ended, or the slideshow interval passing - moves the list on, and the entry
// after the last is the first again. With it off, a clip that ends stays on
// show unless the slideshow plays, and the slideshow stops on the last entry.
// The toggle follows SetAutoReplay, and onAutoReplayChanged hears each change
// once.
//
// Runs headless: the end of a clip and the slideshow interval are played by
// calling AdvanceAfterEntryFinished, as the players and the timer do; the
// entries are text files, which load without any media backend.
// Version: 1.0.0
// Last Modified: 2026-12-02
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

} // namespace

int main() {
    std::cout << "MediaViewerAutoReplayTest\n";
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8(
        "uc-mediaviewer-replay-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    std::vector<std::string> files;
    for (const char* name : { "one.txt", "two.txt", "three.txt" }) {
        WriteFile(dir / name, std::string(name) + "\n");
        files.push_back(PathToUtf8(dir / name));
    }

    auto viewer = CreateMediaViewer("Viewer", 0, 0, 900, 600);
    viewer->SetFiles(files, 0);
    Check(viewer->GetCount() == 3, "three entries in the list");

    std::cout << "\nAuto-replay off (the default)\n";
    Check(!viewer->GetAutoReplay(), "off by default");
    Check(!viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 0,
          "a clip that ends without a slideshow stays on show");
    Check(!viewer->AdvanceAfterEntryFinished(false) && viewer->GetCurrentIndex() == 0,
          "no slideshow: the interval moves nothing");
    viewer->PlaySlideshow();
    Check(viewer->AdvanceAfterEntryFinished(false) && viewer->GetCurrentIndex() == 1,
          "the slideshow moves on");
    Check(viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 2,
          "a clip that ends in a slideshow moves on");
    Check(!viewer->AdvanceAfterEntryFinished(false) && viewer->GetCurrentIndex() == 2,
          "the last entry: the slideshow does not go round");
    Check(!viewer->IsSlideshowPlaying(), "... it stops there");
    viewer->ToggleSlideshow();
    Check(viewer->IsSlideshowPlaying() && viewer->GetCurrentIndex() == 0,
          "started again on the last entry, it begins at the first");
    viewer->PauseSlideshow();
    viewer->GoTo(2, false);
    viewer->Next();
    Check(viewer->GetCurrentIndex() == 0, "Next still goes round by hand");

    std::cout << "\nAuto-replay on\n";
    int heard = 0;
    bool lastHeard = false;
    viewer->onAutoReplayChanged = [&](bool on) { ++heard; lastHeard = on; };
    auto toggle = FindButton(viewer.get(), "mv_replay");
    Check(toggle != nullptr, "the toolbar has the repeat toggle");
    viewer->SetAutoReplay(true);
    Check(viewer->GetAutoReplay() && heard == 1 && lastHeard, "on, and heard once");
    Check(!toggle || toggle->IsPressed(), "the toggle shows it");
    viewer->SetAutoReplay(true);
    Check(heard == 1, "setting it again is no change");

    viewer->GoTo(0, false);
    Check(viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 1,
          "a clip that ends moves on without a slideshow");
    Check(viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 2,
          "... and again");
    Check(viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 0,
          "after the last entry the list starts again at the front");
    Check(!viewer->AdvanceAfterEntryFinished(false) && viewer->GetCurrentIndex() == 0,
          "no slideshow: the interval still moves nothing");
    viewer->PlaySlideshow();
    viewer->GoTo(2, false);
    Check(viewer->AdvanceAfterEntryFinished(false) && viewer->GetCurrentIndex() == 0,
          "the slideshow goes round from the last entry");
    Check(viewer->IsSlideshowPlaying(), "... and keeps playing");
    viewer->PauseSlideshow();

    viewer->SetFiles({ files.front() }, 0);
    Check(viewer->AdvanceAfterEntryFinished(true) && viewer->GetCurrentIndex() == 0,
          "a list of one replays its file");

    if (toggle) toggle->DoAccessibleAction();   // as a click on it does
    else        viewer->SetAutoReplay(false);
    Check(!viewer->GetAutoReplay() && heard == 2 && !lastHeard, "the toggle released turns it off, heard once");

    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << (g_failures == 0 ? "All checks passed\n" : "Some checks FAILED\n");
    return g_failures == 0 ? 0 : 1;
}

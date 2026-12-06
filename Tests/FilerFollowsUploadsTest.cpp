// Tests/FilerFollowsUploadsTest.cpp
// A folder display follows files as a host adds them one at a time - the
// uploads to a drive landing - and stops following once the person scrolls
// away (UltraCanvasFilerWidget::RevealWhenListed, IsEntryOnScreen).
//
// The folder is a host's remote folder (isRemotePath / remoteListing), which
// is how UltraFiler shows a drive: the listing grows by one file per step,
// and the host does what UltraFiler's onUploadLanded does - reveal the new
// file while the one revealed before is still on screen, then refresh.
//
//   * each new file is listed and in view right after its refresh, also
//     once the folder is far longer than the view;
//   * scrolled back to the top, the last file is no longer on screen, the
//     host stops following, and the next refresh leaves the view where it
//     is;
//   * while a name is being typed (the inline rename editor), files landing
//     do not close the editor: the refresh is held, and runs once when the
//     rename is cancelled or committed (UltraCanvasFilerWidget::Refresh).
//
// Runs on a display (Xvfb in CI); skips without one.
// Version: 1.1.0 - a rename being typed holds the refresh
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasWindow.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cout << "FAIL: a display was required, and " << why << "\n";
        return 1;
    }
    std::cout << "SKIP: " << why << "\n";
    return 0;
}

const std::string kFolder = "followtest://drive/uploads";

std::string FileName(int i) {
    char name[32];
    std::snprintf(name, sizeof name, "file%03d.txt", i);
    return name;
}

std::string FilePath(int i) { return kFolder + "/" + FileName(i); }

} // namespace

int main() {
    std::cout << "FilerFollowsUploadsTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");
    UltraCanvasApplication app;
    if (!app.Initialize("FilerFollowsUploadsTest")) return Skip("the application would not initialise");
    WindowConfig cfg;
    cfg.title = "FilerFollowsUploadsTest";
    cfg.width = 700;
    cfg.height = 360;
    auto window = CreateWindow(cfg);
    if (!window) return Skip("the window could not be created");
    window->Show();

    // The drive: a listing that grows as the "uploads" land.
    std::vector<FilerEntry> listing;
    auto filer = std::make_shared<UltraCanvasFilerWidget>("filer", 0, 0, 700, 360);
    filer->SetFolderWatchEnabled(false);
    filer->SetHoverIconMenuEnabled(false);
    filer->SetViewType(FilerViewType::Details);
    filer->isRemotePath = [](const std::string& path) {
        return path.rfind("followtest://", 0) == 0;
    };
    filer->remoteListing = [&listing](const std::string& path, std::vector<FilerEntry>& out,
                                      std::string&) {
        out.clear();
        if (path == kFolder) out = listing;
        return true;
    };
    // A drive that can rename: the rename editor opens only then.
    filer->remoteRename = [](const std::string&, const std::string&, std::string&) { return true; };
    window->AddChild(filer);
    filer->SetPath(kFolder);
    window->UpdateAndRender();

    // What the host does for each upload that lands (UltraFiler's
    // onUploadLanded, then the refresh of onOperationFinished).
    std::string followed;
    auto land = [&](int i) {
        FilerEntry e;
        e.name = FileName(i);
        e.path = FilePath(i);
        e.size = 1000 + static_cast<uint64_t>(i);
        listing.push_back(e);
        if (filer->IsRenaming()) {
            // UltraFiler's onUploadLanded stands back too: no reveal.
        } else if (followed.empty() || filer->IsEntryOnScreen(followed)) {
            filer->RevealWhenListed(e.path);
            followed = e.path;
        }
        filer->Refresh();
        window->UpdateAndRender();
    };

    std::cout << "\nFiles landing one by one\n";
    const int count = 60;
    int notShown = -1;
    for (int i = 0; i < count; ++i) {
        land(i);
        if (notShown < 0 && !filer->IsEntryOnScreen(FilePath(i))) notShown = i;
    }
    Check(filer->GetEntries().size() == static_cast<size_t>(count),
          "every file is listed as it lands (" + std::to_string(filer->GetEntries().size()) + ")");
    Check(notShown < 0, notShown < 0 ? "each new file is on screen right after its refresh"
                                     : "file " + std::to_string(notShown) + " was not on screen");
    Check(!filer->IsEntryOnScreen(FilePath(0)),
          "the folder is longer than the view: the first file has scrolled out of it");

    std::cout << "\nScrolled away\n";
    filer->SelectPath(FilePath(0));
    filer->EnsureSelectionVisible();
    window->UpdateAndRender();
    Check(filer->IsEntryOnScreen(FilePath(0)), "back at the top, the first file is on screen");
    Check(!filer->IsEntryOnScreen(FilePath(count - 1)), "and the last one is not");
    land(count);
    Check(filer->GetEntries().size() == static_cast<size_t>(count + 1), "the next file is listed");
    Check(followed == FilePath(count - 1), "the host no longer follows");
    Check(filer->IsEntryOnScreen(FilePath(0)) && !filer->IsEntryOnScreen(FilePath(count)),
          "the view stays where it was put");

    std::cout << "\nNot listed\n";
    filer->RevealWhenListed(kFolder + "/never-there.txt");
    filer->Refresh();
    window->UpdateAndRender();
    Check(filer->IsEntryOnScreen(FilePath(0)), "a file the scan does not list moves nothing");
    Check(!filer->IsEntryOnScreen(kFolder + "/never-there.txt"), "and is not on screen");

    std::cout << "\nA name being typed\n";
    const size_t before = filer->GetEntries().size();
    filer->StartRename(0);
    window->UpdateAndRender();
    Check(filer->IsRenaming(), "the rename editor is open");
    land(count + 1);
    land(count + 2);
    Check(filer->IsRenaming(), "two files landing leave it open (was: closed, the name typed lost)");
    Check(filer->GetEntries().size() == before, "their refresh is held meanwhile");
    filer->FinishRename(false);
    Check(!filer->IsRenaming(), "Escape closes it");
    Check(filer->GetEntries().size() == before + 2, "and the held refresh lists both files then");

    filer->StartRename(0);
    land(count + 3);
    Check(filer->IsRenaming() && filer->GetEntries().size() == before + 2,
          "the same while the next name is typed");
    filer->FinishRename(true);   // the name unchanged: no rename, the editor closes
    Check(!filer->IsRenaming() && filer->GetEntries().size() == before + 3,
          "Enter closes it and the held refresh runs as well");

    filer->StartRename(0);
    land(count + 4);
    filer->StartRename(1);   // another entry: one editor at a time
    Check(filer->IsRenaming() && filer->GetEntries().size() == before + 3,
          "opening the editor on another entry keeps the refresh held");
    filer->FinishRename(false);
    Check(filer->GetEntries().size() == before + 4, "until that rename ends");

    window->Close();
    std::cout << (g_failures ? "\nFAILED: " + std::to_string(g_failures) + "\n" : "\nAll passed\n");
    return g_failures ? 1 : 0;
}

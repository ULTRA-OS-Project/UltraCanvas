// Apps/UltraViewer/UltraViewerWindow.cpp
// UltraViewer main window: hosts a full-window UltraCanvasMediaViewer and
// feeds it the command-line paths. Everything else — browsing, slideshow,
// zoom, image adjustments, the per-kind display views and the audio/video
// player transport controls — lives in the viewer widget.
// Version: 1.5.0 - the settings dialog has a Theme row: System, Light or Dark for UltraViewer alone
// Version: 1.4.0 - the viewer's Auto-replay toggle is kept in the settings
// Version: 1.3.0 - the window shows at once with a loading ring and the file's name, and
//                  opens the file after that; the title names the file on show
// Version: 1.2.0 - the settings dialog behind the viewer's gear: how long before
//                  Unlock's passwords are forgotten (UltraViewerSettings)
// Version: 1.1.0 - ShowPaths / BringForward (what a second start hands over);
//                  a folder is told apart through PathFromUtf8
// Version: 1.0.0
// Last Modified: 2026-12-11
// Author: UltraCanvas Framework

#include "UltraViewerWindow.h"
#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

// ULTRAVIEWER_VERSION comes from the build alone: CMake reads the first line of
// Docs/UltraViewer/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it as a
// compile definition. No fallback, so a build that lost it fails instead of
// showing a wrong number in the window title.
#ifndef ULTRAVIEWER_VERSION
#error "ULTRAVIEWER_VERSION is not defined: build through CMake, which reads it from Docs/UltraViewer/CHANGELOG.md"
#endif

namespace fs = std::filesystem;

namespace UltraCanvas {

bool UltraViewerWindow::Initialize(const std::vector<std::string>& paths) {
    WindowConfig config;
    config.title = "UltraViewer " ULTRAVIEWER_VERSION;
    config.width = 1200;
    config.height = 800;
    config.resizable = true;
    config.type = WindowType::Standard;

    window = CreateWindow(config);
    if (!window || !window->IsCreated()) return false;

    window->layout.SetFlexColumn()
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetBackgroundColor(Color(24, 24, 28, 255));

    viewer = CreateMediaViewer("uvw-viewer", 0, 0, 0, 0);
    viewer->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(viewer);

    settings.Load();
    ApplySettings();
    viewer->SetSettingsAction([this]() { ShowSettings(); });
    // The repeat toggle on the viewer's toolbar is remembered for next time.
    viewer->onAutoReplayChanged = [this](bool on) {
        if (settings.autoReplay == on) return;
        settings.autoReplay = on;
        settings.Save();
    };
    // "<file> - UltraViewer <version>", following the file on show.
    UltraCanvasWindow* titled = window.get();
    viewer->onCurrentFileChanged = [titled](const std::string& path) {
        const std::string name = PathToUtf8(PathFromUtf8(path).filename());
        titled->SetWindowTitle(name.empty() ? std::string("UltraViewer " ULTRAVIEWER_VERSION)
                                            : name + " - UltraViewer " ULTRAVIEWER_VERSION);
    };

    // Open whatever the command line brought - once the window is up: until
    // then it shows a loading ring and the file's name rather than holding
    // the window back while a large folder is read. The viewer handles the
    // rest (drag & drop, the Open dialog, arrow-key browsing).
    ShowPaths(paths);
    return true;
}

void UltraViewerWindow::ShowPaths(const std::vector<std::string>& paths) {
    if (!viewer) return;
    if (paths.size() == 1) {
        std::error_code ec;
        if (fs::is_directory(PathFromUtf8(paths.front()), ec)) viewer->OpenFolderWhenShown(paths.front());
        else                                                   viewer->OpenFileWhenShown(paths.front());
    } else if (paths.size() > 1) {
        viewer->SetFilesWhenShown(paths, 0);
    }
}

void UltraViewerWindow::ApplySettings() {
    if (!viewer) return;
    viewer->SetForgetPasswordsAfterIdle(std::chrono::minutes(settings.forgetPasswordsAfterMinutes));
    viewer->SetAutoReplay(settings.autoReplay);
}

void UltraViewerWindow::ShowSettings() {
    if (!window) return;
    struct Choice { const char* label; int minutes; };
    static const std::vector<Choice> kChoices = {
        {"1 minute", 1}, {"2 minutes", 2}, {"5 minutes", 5}, {"10 minutes", 10}, {"15 minutes", 15},
        {"30 minutes", 30}, {"1 hour", 60}, {"2 hours", 120}, {"Never", 0}};

    DialogConfig config;
    config.title = "UltraViewer settings";
    config.message = "A password-protected PDF or UltraCanvas image is opened with Unlock, and its "
                     "password is kept while the folder is browsed. When UltraViewer has had no key "
                     "press, click or mouse movement for the time below, the passwords are forgotten "
                     "and a file shown unlocked goes back behind Unlock. Locking the screen does the "
                     "same at once, whatever is chosen here.";
    config.dialogType = DialogType::Information;
    config.showIcon = false;
    config.buttons = DialogButtons::NoButtons;
    config.width = 480;
    config.height = 300;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->SetIconVisible(false);

    auto row = std::make_shared<UltraCanvasContainer>("uvw-set-forget.row", 0, 0, 440, 30);
    row->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto label = CreateLabel("uvw-set-forget.label", 0, 0, 200, 24, "Forget passwords after:");
    label->layoutItem.SetFlexShrink(0);
    row->AddChild(label);
    auto dropdown = CreateDropdown("uvw-set-forget", 0, 0, 160, 26);
    // The choice nearest to what is stored - a value written by hand may
    // be none of them - with Never only for Never.
    size_t nearest = 0;
    int bestDistance = -1;
    for (size_t i = 0; i < kChoices.size(); ++i) {
        dropdown->AddItem(kChoices[i].label);
        const int stored = settings.forgetPasswordsAfterMinutes;
        if ((kChoices[i].minutes == 0) != (stored == 0)) continue;
        const int distance = std::abs(kChoices[i].minutes - stored);
        if (bestDistance < 0 || distance < bestDistance) {
            bestDistance = distance;
            nearest = i;
        }
    }
    dropdown->SetSelectedIndex(static_cast<int>(nearest), false);
    dropdown->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (index < 0 || index >= static_cast<int>(kChoices.size())) return;
        settings.forgetPasswordsAfterMinutes = kChoices[static_cast<size_t>(index)].minutes;
        settings.Save();
        ApplySettings();
    };
    row->AddChild(dropdown);
    dialog->AddDialogElement(row);

    // UltraViewer's own look, whatever the desktop shows; applied at once.
    auto lookRow = std::make_shared<UltraCanvasContainer>("uvw-set-theme.row", 0, 0, 440, 30);
    lookRow->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto lookLabel = CreateLabel("uvw-set-theme.label", 0, 0, 200, 24, AppLookCaption() + ":");
    lookLabel->layoutItem.SetFlexShrink(0);
    lookRow->AddChild(lookLabel);
    lookRow->AddChild(CreateAppLookDropdown("uvw-set-theme", 160, 26));
    dialog->AddDialogElement(lookRow);

    dialog->AddCustomButton("Close", DialogResult::OK, DialogButtonRole::Default);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

void UltraViewerWindow::Show() {
    if (window) window->Show();
}

bool UltraViewerWindow::ShownImageSize(const std::string& path, int& width, int& height) const {
    if (!viewer || path.empty() || viewer->IsLoading()) return false;
    const std::string shown = viewer->GetCurrentPath();
    if (shown.empty() || NormalizePath(shown) != NormalizePath(path)) return false;
    const UltraCanvasMediaSurface* surface = viewer->GetSurface();
    const auto image = surface ? surface->GetImage() : nullptr;
    if (!image || image->GetWidth() <= 0 || image->GetHeight() <= 0) return false;
    width = image->GetWidth();
    height = image->GetHeight();
    return true;
}

bool UltraViewerWindow::ShownSoundLength(const std::string& path, double& seconds) const {
    if (!viewer || path.empty() || viewer->IsLoading()) return false;
    const std::string shown = viewer->GetCurrentPath();
    if (shown.empty() || NormalizePath(shown) != NormalizePath(path)) return false;
    seconds = viewer->GetSoundDuration();
    return seconds > 0.0;
}

void UltraViewerWindow::BringForward() {
    if (!window) return;
    if (window->IsMinimized()) window->Restore();
    else if (!window->IsWindowVisible()) window->Show();
    window->RaiseAndFocus();
}

} // namespace UltraCanvas

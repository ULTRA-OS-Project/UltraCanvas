// core/UltraCanvasMediaViewerWindow.cpp
// One file, full size, in its own window.
// Version: 1.3.0 - the phone layout; a window closed by the system lets go of its file
// Version: 1.2.0 - a list of files fetched when reached (requestFile)
// Version: 1.1.0 - the window appears at once with the loading ring and the file's name,
//                  and the file opens after that (OpenFileWhenShown); the title follows
//                  the file shown
// Version: 1.0.0
// Last Modified: 2026-11-03
// Author: UltraCanvas Framework

#include "UltraCanvasMediaViewerWindow.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>

namespace UltraCanvas {

    namespace fs = std::filesystem;

    UltraCanvasMediaViewerWindow::~UltraCanvasMediaViewerWindow() {
        Close();
    }

    void UltraCanvasMediaViewerWindow::Close() {
        // Let go of the file before the window goes: a document engine that
        // still holds it open blocks a rename on Windows, and the viewer's own
        // preview-pane contract says to close it explicitly.
        if (viewer) viewer->CloseFile();
        viewer.reset();
        if (window) {
            window->onWindowClosed = nullptr;
            window->Close();
            window.reset();
        }
    }

    bool UltraCanvasMediaViewerWindow::Show(const std::string& filePath,
                                           UltraCanvasWindowBase* host,
                                           const MediaViewerWindowOptions& options) {
        // One window per instance: a second double-click replaces what is in
        // it rather than opening another one.
        Close();

        WindowConfig cfg;
        cfg.title = options.title.empty()
                            ? PathToUtf8(PathFromUtf8(filePath).filename())
                            : options.title;
        if (cfg.title.empty()) cfg.title = Tr("Media");
        cfg.type = WindowType::Standard;
        cfg.resizable = true;
        cfg.backgroundColor = options.background;
        if (host) {
            // Over the host window, at its size, so it opens where the user is
            // looking rather than at the screen origin.
            // The desktop toolbar needs some room; the phone layout does not.
            cfg.width = std::max(options.phoneLayout ? 320 : 640, static_cast<int>(host->GetWidth()));
            cfg.height = std::max(480, static_cast<int>(host->GetHeight()));
            int hx = 0, hy = 0;
            host->GetWindowPosition(hx, hy);
            cfg.x = hx;
            cfg.y = hy;
            cfg.parentWindow = host;
        } else {
            cfg.width = std::max(320, options.width);
            cfg.height = std::max(240, options.height);
        }

        window = CreateWindow(cfg);
        if (!window) return false;
        window->SetBackgroundColor(options.background);
        window->layout.SetFlexColumn()
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        viewer = CreateMediaViewer("MediaViewerWindowView", 0, 0,
                                   static_cast<float>(cfg.width),
                                   static_cast<float>(cfg.height));
        viewer->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        window->AddChild(viewer);
        if (options.phoneLayout) {
            viewer->SetPhoneLayout(true);
            viewer->SetCaptionProvider(options.caption);
            // Closed once the button is done with its click.
            viewer->SetBackAction([shown = std::weak_ptr<UltraCanvasWindow>(window)] {
                auto* app = UltraCanvasApplication::GetInstance();
                if (!app) return;
                app->PostToUIThread([shown] {
                    if (auto open = shown.lock()) open->Close();
                });
            });
        }
        // Closed by its title bar, the system's back key or Back: nothing goes
        // on playing in it, and the file is let go of.
        window->onWindowClosed = [closed = std::weak_ptr<UltraCanvasMediaViewer>(viewer)] {
            if (auto open = closed.lock()) open->CloseFile();
        };

        // The title is the file on show, browsing included - unless the
        // caller gave one of its own.
        if (options.title.empty()) {
            UltraCanvasWindow* titled = window.get();
            viewer->onCurrentFileChanged = [titled](const std::string& path) {
                const std::string name = PathToUtf8(PathFromUtf8(path).filename());
                titled->SetWindowTitle(name.empty() ? std::string("Media") : name);
            };
        }

        // Escape closes, the way every other viewer window in the framework
        // behaves. The viewer installs its own key filter for the arrow keys,
        // so this only has to claim the one it does not want.
        window->eventCallback = [this](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp &&
                event.virtualKey == UCKeys::Escape) {
                Close();
                return true;
            }
            return false;
        };

        window->Show();
        // Some X11 window managers ignore the create-time coordinates for a
        // top-level window, so put it over the host again now that it exists.
        if (host) window->SetWindowPosition(cfg.x, cfg.y);

        // Opened once the window has drawn a frame: until then it shows a
        // loading ring and the file's name, not "No media" - reading a large
        // folder and decoding a large picture take long enough to see. The
        // viewer also sizes its display to the bounds it has, and it only has
        // them once the window has laid out.
        if (options.requestFile && options.fileCount > 0)
            viewer->SetFilesOnRequestWhenShown(options.fileCount, options.fileIndex, options.requestFile, filePath);
        else if (options.browseFolder) viewer->OpenFileWhenShown(filePath);
        else viewer->SetFilesWhenShown({filePath}, 0);
        return true;
    }

} // namespace UltraCanvas

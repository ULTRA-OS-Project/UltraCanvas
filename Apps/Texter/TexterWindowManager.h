// Apps/Texter/TexterWindowManager.h
// UltraTexter's windows: every editor window of the program, the callbacks
// that tie them together (New Window, a tab dragged out to a window or a new
// one, the last window worked in), and the files a later start hands over.
// Its own header so that a host carrying Texter in its process (MobilePC,
// Apps/MobilePC/MobilePCHostedApps.cpp) keeps the windows as main() does.
// Version: 1.0.2 - a dragged-out tab's drop point is turned into the windows' own screen units
//                  before it is compared with them (at a display scale above 1 the drop missed
//                  the window under it on X11 and Windows), and the window made for a tab
//                  dropped on no window opens at the drop point
// Version: 1.0.1 - FindEditorAtScreenPoint measures from the window's content, not its frame
// Version: 1.0.0 - out of main.cpp, unchanged
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasTextEditor.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class TexterWindowManager {
private:
    UltraCanvasApplication* app;
    std::vector<std::shared_ptr<UltraCanvasTextEditor>> editors;
    TextEditorConfig baseConfig;
    // The window the user worked in last: where handed-over files go.
    std::weak_ptr<UltraCanvasTextEditor> lastActiveEditor;

    void WireEditorCallbacks(std::shared_ptr<UltraCanvasTextEditor> editor) {
        auto* editorPtr = editor.get();
        std::weak_ptr<UltraCanvasTextEditor> weakEditor = editor;

        // Allow auto-close when last document is closed and other windows exist
        editorPtr->canCloseEmptyWindow = [this]() {
            return static_cast<int>(editors.size()) > 1;
        };

        // New Window menu item
        editorPtr->onNewWindowRequest = [this]() {
            CreateNewWindow();
        };

        // Tab dragged out: move to target window or create a new one
        editorPtr->onTabDraggedOut = [this, editorPtr](std::shared_ptr<DocumentTab> doc, int screenX, int screenY) {
            // The event gives the drop point in the dragging window's logical
            // units; the windows are placed and found in the screen's own
            const Point2Di drop = ToNativeScreenPoint(*editorPtr, screenX, screenY);
            auto target = FindEditorAtScreenPoint(drop.x, drop.y, editorPtr);
            if (target) {
                target->AcceptDocument(doc);
            } else {
                CreateWindowWithDocument(doc, drop.x, drop.y);
            }

            if (editorPtr->GetDocumentCount() == 0) {
                editorPtr->PerformClose();
            }
        };

        // View > Theme writes Appearance.conf and the theme follows: every
        // window takes it from the theme itself, so there is nothing to sync.

        // Focus: remember the window the user works in
        editorPtr->onWindowFocus = [this, weakEditor]() {
            lastActiveEditor = weakEditor;
        };

        // File saved
        editorPtr->onFileSaved = [](const std::string& path, int tabIndex) {
            debugOutput << "File saved: " << path << std::endl;
        };

        // Window close: remove from manager
        editorPtr->onWindowClosed = [this, weakEditor]() {
            auto ed = weakEditor.lock();
            if (!ed) return;

            auto it = std::find(editors.begin(), editors.end(), ed);
            if (it != editors.end()) {
                editors.erase(it);
            }
        };
    }

    // A point of the screen an event gave (UCEvent::pointerGlobal: the logical
    // units of the window that got the event) in the units the windows'
    // positions are in - physical pixels on X11 and Windows, points on macOS.
    // The window's native size over its logical one is the step between them.
    static Point2Di ToNativeScreenPoint(const UltraCanvasTextEditor& window, int x, int y) {
        int logicalWidth = 0, logicalHeight = 0, nativeWidth = 0, nativeHeight = 0;
        window.GetWindowSize(logicalWidth, logicalHeight);
        window.GetNativeWindowSize(nativeWidth, nativeHeight);
        if (logicalWidth <= 0 || logicalHeight <= 0 || nativeWidth <= 0 || nativeHeight <= 0) {
            return Point2Di(x, y);
        }
        return Point2Di(
            static_cast<int>(static_cast<long long>(x) * nativeWidth / logicalWidth),
            static_cast<int>(static_cast<long long>(y) * nativeHeight / logicalHeight));
    }

    // Find which editor window (if any) is at the given point of the screen
    // (native units, as ToNativeScreenPoint gives them), excluding the source
    // editor.
    std::shared_ptr<UltraCanvasTextEditor> FindEditorAtScreenPoint(int screenX, int screenY,
                                                                    UltraCanvasTextEditor* exclude) {
        for (auto& ed : editors) {
            if (ed.get() == exclude) continue;

            // The content's corner and the content's size, both in the
            // screen's units: the window's position is its frame's corner
            int wx, wy, ww, wh;
            ed->GetContentScreenOrigin(wx, wy);
            ed->GetNativeWindowSize(ww, wh);

            if (screenX >= wx && screenX < wx + ww &&
                screenY >= wy && screenY < wy + wh) {
                return ed;
            }
        }
        return nullptr;
    }

public:
    TexterWindowManager(UltraCanvasApplication* appPtr, const TextEditorConfig& config)
        : app(appPtr), baseConfig(config) {}

    // A new editor window, where the system puts it - or, with placeAt, with
    // its frame's corner at (screenX, screenY) in the screen's native units.
    std::shared_ptr<UltraCanvasTextEditor> CreateNewWindow(bool placeAt = false,
                                                           int screenX = 0, int screenY = 0) {
        auto editor = CreateTextEditor(baseConfig);

        if (!editor) {
            debugOutput << "Failed to create text editor window" << std::endl;
            return nullptr;
        }

        if (placeAt) editor->SetWindowPosition(screenX, screenY);

        // Wire callbacks
        WireEditorCallbacks(editor);

        editors.push_back(editor);
        return editor;
    }

    std::shared_ptr<UltraCanvasTextEditor> CreateWindowWithDocument(
            std::shared_ptr<DocumentTab> doc, int screenX, int screenY) {
        // At the drop point: the tab stays where it was let go
        auto editor = CreateNewWindow(true, screenX, screenY);
        if (!editor) return nullptr;

        // The constructor created an empty "Untitled" tab — extract it
        // so only the transferred document remains
        auto emptyDoc = editor->ExtractDocument(0);

        // Accept the transferred document
        editor->AcceptDocument(doc);

        return editor;
    }

    int GetWindowCount() const { return static_cast<int>(editors.size()); }

    // Files a later start handed over (UltraCanvasSingleInstance::ListenOpen),
    // absolute and UTF-8: opened as File > Open opens several - each in a tab
    // of the window the user worked in last - except that a file already open
    // in any window is switched to there instead of opened a second time. The
    // window that shows the last of them comes forward.
    void OpenHandedOverFiles(const std::vector<std::string>& paths) {
        std::shared_ptr<UltraCanvasTextEditor> target = lastActiveEditor.lock();
        if (!target || std::find(editors.begin(), editors.end(), target) == editors.end()) {
            target = editors.empty() ? nullptr : editors.front();
        }
        if (!target) target = CreateNewWindow();
        if (!target) return;

        std::shared_ptr<UltraCanvasTextEditor> shown;
        for (const auto& path : paths) {
            std::shared_ptr<UltraCanvasTextEditor> editor = target;
            for (const auto& ed : editors) {
                if (ed->HasOpenFile(path)) {
                    editor = ed;
                    break;
                }
            }
            debugOutput << "Opening handed-over file: " << path << std::endl;
            if (editor->OpenFile(path) >= 0) shown = editor;
        }
        if (!shown) shown = target;
        if (shown->IsMinimized()) shown->Restore();
        shown->RaiseAndFocus();
    }
};


} // namespace UltraCanvas

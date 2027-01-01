// Apps/UltraFiler/UltraFilerExtension.h
// Where another edition of UltraFiler joins in with features of its own
// (UltraCanvasAppExtension.h). UltraFiler itself registers none.
// Version: 1.2.0 - OnFilerCreated, OnViewChosen: a display type of the extension's own
// Version: 1.1.0 - OnWindowBuilt, ExtendExtrasMenu
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAppExtension.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasMenu.h"

#include <vector>

namespace UltraCanvas {

class UltraFilerWindow;

class UltraFilerExtension {
public:
    virtual ~UltraFilerExtension() = default;

    // The window is built and shows its first folder; it is not on the
    // screen yet. What it shows from here on: UltraFilerWindow::VisibleFiler.
    virtual void OnWindowBuilt(UltraFilerWindow& window) { (void)window; }

    // A folder display was made - a tab's, or the split view's second one -
    // and shows no folder yet: a display type the extension draws is handed
    // to it here (UltraCanvasFilerWidget::SetHostView). The View list offers
    // FilerViewType::GourceTree and View3D on every display that has one.
    virtual void OnFilerCreated(UltraFilerWindow& window, UltraCanvasFilerWidget& filer) {
        (void)window;
        (void)filer;
    }

    // The user chose another display type for `filer` - not the program
    // giving a folder back the one it had. Before it is remembered for the
    // folder shown, so a folder opened here is the one that remembers it.
    virtual void OnViewChosen(UltraFilerWindow& window, UltraCanvasFilerWidget& filer, FilerViewType type) {
        (void)window;
        (void)filer;
        (void)type;
    }

    // A context menu is being built on `targets`, the files and folders it
    // acts on - on the disk, inside an archive or on a remote drive
    // (FilerEntry says which) and never empty: `items` go beside "Open with".
    virtual void ExtendFileMenu(UltraFilerWindow& window, const std::vector<FilerEntry>& targets,
                                std::vector<MenuItemData>& items) {
        (void)window;
        (void)targets;
        (void)items;
    }

    // The Extras of a folder display's context menu are being built - of a
    // menu opened on files as of one opened on none: `items` go at the end.
    virtual void ExtendExtrasMenu(UltraFilerWindow& window, std::vector<MenuItemData>& items) {
        (void)window;
        (void)items;
    }
};

} // namespace UltraCanvas

// Apps/UltraFiler/UltraFilerExtension.h
// Where another edition of UltraFiler joins in with features of its own
// (UltraCanvasAppExtension.h). UltraFiler itself registers none.
// Version: 1.0.0
// Last Modified: 2026-12-29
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

    // A context menu is being built on `targets`, the files and folders it
    // acts on - on the disk, inside an archive or on a remote drive
    // (FilerEntry says which) and never empty: `items` go beside "Open with".
    virtual void ExtendFileMenu(UltraFilerWindow& window, const std::vector<FilerEntry>& targets,
                                std::vector<MenuItemData>& items) {
        (void)window;
        (void)targets;
        (void)items;
    }
};

} // namespace UltraCanvas

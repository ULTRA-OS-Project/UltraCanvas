// Apps/UltraPaint/UltraPaintExtension.h
// Where another edition of UltraPaint joins in with features of its own
// (UltraCanvasAppExtension.h). UltraPaint itself registers none.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAppExtension.h"

namespace UltraCanvas {

class UltraPaintWindow;

class UltraPaintExtension {
public:
    virtual ~UltraPaintExtension() = default;

    // An editor window is built and not shown yet, with no image open: the
    // place to add to its menus (UltraPaintWindow::GetMenuBar). Called for
    // every window.
    virtual void OnWindowBuilt(UltraPaintWindow& window) { (void)window; }
};

} // namespace UltraCanvas

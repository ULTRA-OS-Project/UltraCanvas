// Apps/UltraOffice/UltraOfficeExtension.h
// Where another edition of UltraOffice joins in with features of its own
// (UltraCanvasAppExtension.h). UltraOffice itself registers none.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAppExtension.h"
#include "UltraCanvasMenu.h"

#include <vector>

// The name in the window's title; another edition's build sets its own.
#ifndef ULTRAOFFICE_TITLE
#define ULTRAOFFICE_TITLE "UltraOffice"
#endif

namespace UltraOffice {

class UltraOfficeWindow;

class UltraOfficeExtension {
public:
    virtual ~UltraOfficeExtension() = default;

    // The File menu is being built, as it is each time it opens: `items` go
    // above "New files are saved as". What the entry works on is asked for
    // when it is clicked (UltraOfficeWindow::GetActiveHost).
    virtual void ExtendFileMenu(UltraOfficeWindow& window, std::vector<UltraCanvas::MenuItemData>& items) {
        (void)window;
        (void)items;
    }
};

} // namespace UltraOffice

// include/UltraCanvasEditMenu.h
// The menu a text element opens at a right-click, or where a finger rests:
// Cut, Copy, Paste and Select All. A phone has no Ctrl key, so without it the
// text of a field could be neither copied nor pasted into.
//
// The platform's own menu comes first (UltraCanvasApplicationBase::
// ShowEditMenuNative - Apple's edit menu on iOS, whose Paste asks for no
// permission); where there is none, an UltraCanvasMenu opens.
//
// What the menu offers is read from the element (its IAccessibleText), and
// each entry reaches it as the key it stands for, so a host that looks at
// the keys first (UltraCanvasTextArea::onBeforeKeyDown: a picture pasted
// into a chat) sees the menu's Paste as it sees Ctrl+V.
// Version: 1.1.0 - ShowEditMenu with entries above the commands (what a misspelled word was meant to be)
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_EDIT_MENU_H
#define ULTRACANVAS_EDIT_MENU_H

#include "UltraCanvasEvent.h"

#include <memory>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasMenu;
    class UltraCanvasUIElement;
    struct MenuItemData;

    // Which edit commands an element can carry out as it is now.
    struct EditCommands {
        bool cut = false;
        bool copy = false;
        bool paste = false;
        bool selectAll = false;

        // Whether the element holds text at all that a menu could act on.
        bool Any() const { return cut || copy || paste || selectAll; }
    };

    // A password field takes a paste and never gives its text away; an
    // element with no text of its own (no IAccessibleText) offers nothing.
    EditCommands GetEditCommands(UltraCanvasUIElement& element);

    // Carries out a command as its key does: UCKeys::X, C, V or A with Ctrl.
    // Call it on the UI thread. Returns whether the element took the key.
    bool SendEditCommand(UltraCanvasUIElement& element, UCKeys key);

    // Opens the menu for `element` at the event's place. `menu` is the
    // element's own, which it keeps: the popup outlives the press that
    // opened it. False, and nothing opened, when there is nothing to offer.
    bool ShowEditMenu(UltraCanvasUIElement& element, const UCEvent& event,
                      std::shared_ptr<UltraCanvasMenu>& menu);
    // With entries of the element's own above Cut. The platform's menu could
    // not show them, so this is an UltraCanvasMenu everywhere.
    bool ShowEditMenu(UltraCanvasUIElement& element, const UCEvent& event,
                      std::shared_ptr<UltraCanvasMenu>& menu, std::vector<MenuItemData> entriesAbove);

} // namespace UltraCanvas

#endif // ULTRACANVAS_EDIT_MENU_H

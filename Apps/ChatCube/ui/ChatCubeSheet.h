// Apps/ChatCube/ui/ChatCubeSheet.h
// A menu as a phone shows one: a sheet up from the window's bottom edge, over
// the window dimmed. The compact layout (ChatCubeWindow, a phone) opens its
// menus this way. The menus are built as on the desktop (an UltraCanvasMenu),
// and the sheet shows that menu's items:
//
//   +----------------------------------+
//   |        (the window, dimmed)      |   a tap here closes the sheet
//   +----------------------------------+
//   |               ----               |   the grip
//   |  Title                           |   when one is given
//   |  [icon]  Reply                   |   one row per action, 48 px
//   |  [icon]  Copy text               |
//   |  ------------------------------  |   a separator
//   |  [icon]  Delete for everyone     |
//   |  [ok]    Pinned                  |   a checkbox: ticked when on
//   |  [icon]  More                 >  |   a submenu: its items take the sheet's place
//   |  [            Cancel           ] |
//   +----------------------------------+
//
// As tiles (the composer's +): the actions side by side, an icon over its
// name, wrapping to the next line:
//
//   |  [ ]       [ ]       [ ]         |
//   |  File    Location  Video message |
//
// Its rows are UltraCanvas buttons; the sheet is the window's last child,
// laid out over the others (absolutely positioned) and dropped when it closes.
// An item runs after the sheet has gone, as a menu's does.
// Version: 0.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasMenu.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasContainer;
class UltraCanvasWindowBase;
}

namespace ChatCube {

class MenuSheet {
public:
    enum class Style { Rows, Tiles };

    MenuSheet() = default;
    ~MenuSheet();
    MenuSheet(const MenuSheet&) = delete;
    MenuSheet& operator=(const MenuSheet&) = delete;

    // Opens `items` (a menu's GetItems) over `window`, closing a sheet that is
    // open. Hidden items are left out; nothing opens when none is left.
    void Open(UltraCanvas::UltraCanvasWindowBase& window, const std::vector<UltraCanvas::MenuItemData>& items,
              const std::string& title = std::string(), Style style = Style::Rows);
    void Close();
    bool IsOpen() const { return overlay_ != nullptr; }

private:
    // The sheet's rows for `items`; `sub`: a submenu's, with a Back row first.
    void Fill(const std::vector<UltraCanvas::MenuItemData>& items, const std::string& title, bool sub);
    // After the tap's own event: the sheet closes, then `then` runs.
    void CloseThen(std::function<void()> then);

    UltraCanvas::UltraCanvasWindowBase* window_ = nullptr;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> overlay_;   // the dimmed window, holding the sheet
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> sheet_;
    std::vector<UltraCanvas::MenuItemData> items_;                 // the top level: a submenu's Back goes there
    std::string title_;
    Style style_ = Style::Rows;
    bool pressedBeside_ = false;    // a press began on the dimmed window: its release closes the sheet
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);  // a posted tap finds the sheet gone
};

} // namespace ChatCube

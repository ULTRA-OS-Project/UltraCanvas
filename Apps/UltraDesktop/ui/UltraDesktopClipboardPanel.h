// Apps/UltraDesktop/ui/UltraDesktopClipboardPanel.h
// The clipboard quick panel: what the right bar's clipboard button and
// its shortcut (Super+V) open (Docs/Research/UltraClipboard/UltraClipboard-QuickPanel.svg).
// A search field, the pinned entries and the most recent ones (typing
// searches the whole history), Copy / Edit / Delete on the row under the
// pointer or the keyboard, the recording switch and a way into the
// UltraClipboard application.
//
// An undecorated window of its own beside the bar: the desktop's window lies
// under every other, so a popup inside it would be covered by whatever window
// sits there. It closes when it loses the focus, on Escape, and after a copy.
//
// It adapts to the program it is opened over: what that program takes comes
// first - the newest images for a bitmap editor, files for a file manager,
// code and text for an editor - under "For <program>", chosen, so Enter
// copies it. What a program takes comes from its desktop entry's
// Categories= and MimeType= (UltraCanvas::PreferredClipboardKinds).
//
// Keys: typing searches; Up / Down choose; Enter copies; F2 or Ctrl+E edits
// (in UltraClipboard); Delete deletes while the search field is empty
// (Ctrl+Delete always); Escape closes.
// Version: 0.3.0 - SetShortcutText: the shortcut in the header is the one that opens it
// Version: 0.2.2 - Height: opened above a bar
// Version: 0.2.1 - Width
// Version: 0.2.0 - SetParentWindow: the desktop window, which places the panel on Wayland
// Version: 0.1.1 - SetScreenArea: centred on and kept on the desktop's own monitor
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasClipboardHistory.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasWindowBase;
    class UltraCanvasButton;
    class UltraCanvasClipboardHistory;
    class ClipboardHistoryListModel;
    class ClipboardHistoryRowDelegate;
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasListView;
    class UltraCanvasSwitch;
    class UltraCanvasTextInput;
    struct UCEvent;
}

namespace UltraDesktop {

class UltraDesktopClipboardPanel {
public:
    struct Actions {
        // Put the entry back on the clipboard (the desktop marks it used).
        std::function<void(int64_t entryId)> copy;
        // Open the entry in UltraClipboard's edit dialog.
        std::function<void(int64_t entryId)> edit;
        // Open UltraClipboard, searching for `text` when it is not empty.
        std::function<void(const std::string& text)> openApplication;
    };

    // The program the paste is for: its name, for the section header, and
    // the kinds of entry it takes, most wanted first
    // (UltraCanvas::PreferredClipboardKinds). With no kinds the history is
    // shown as it is.
    struct Target {
        std::string name;
        std::vector<UltraCanvas::ClipboardEntryKind> kinds;
    };

    UltraDesktopClipboardPanel(UltraCanvas::UltraCanvasClipboardHistory* history, Actions actions);
    ~UltraDesktopClipboardPanel();

    // `rightX`, `topY`: the panel's top right corner in screen pixels (the
    // bar's left edge beside the button); centred on the screen when both
    // are negative (Super+V). `target`: what is being pasted into - its
    // newest entries of the kinds it takes come first, under "For <name>",
    // the first of them chosen.
    void Open(int rightX, int topY, Target target = {});
    // The monitor the panel is centred on and kept on, in screen pixels:
    // the desktop's own. Unset, the whole screen.
    void SetScreenArea(int x, int y, int width, int height);
    // The desktop window the panel belongs to. On Wayland a window is
    // placed only relative to a parent: the panel becomes a child of the
    // desktop's layer surface, put where Open says beside its bar.
    void SetParentWindow(UltraCanvas::UltraCanvasWindowBase* parent) { parent_ = parent; }
    // The shortcut named beside the title, "Super+V"; "" for none. Shows at
    // the next opening.
    void SetShortcutText(const std::string& shortcut) { shortcut_ = shortcut; }
    void Close();
    bool IsOpen() const;
    // The panel's width in logical pixels (to place its top-right corner).
    static int Width();
    static int Height();
    // The history changed (in this process or another): list it again.
    void Refresh();

private:
    void Build();
    void Reload();
    bool OnKey(const UltraCanvas::UCEvent& event);
    int64_t SelectedEntry() const;
    void SelectRow(int row);
    void Move(int step);
    void CopyEntry(int64_t id);
    void EditEntry(int64_t id);
    void DeleteEntry(int64_t id);
    void Undo();
    void CloseSoon();

    UltraCanvas::UltraCanvasClipboardHistory* history_ = nullptr;
    Actions actions_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasListView> list_;
    std::shared_ptr<UltraCanvas::ClipboardHistoryListModel> model_;
    std::shared_ptr<UltraCanvas::ClipboardHistoryRowDelegate> rows_;
    std::shared_ptr<UltraCanvas::UltraCanvasSwitch> recording_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> undo_;
    Target target_;
    std::string shortcut_;
    int areaX_ = 0, areaY_ = 0, areaW_ = 0, areaH_ = 0;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;
    int64_t removedId_ = 0;
    UltraCanvas::TimerId undoTimer_ = 0;
    bool open_ = false;
    bool closing_ = false;
};

} // namespace UltraDesktop

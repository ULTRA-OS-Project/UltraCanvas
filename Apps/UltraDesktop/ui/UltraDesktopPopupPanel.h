// Apps/UltraDesktop/ui/UltraDesktopPopupPanel.h
// What the bars' small panels share: an undecorated window of its own beside
// the bar (the desktop's window lies under every other, so a popup inside it
// would be covered by whatever window sits there), placed by its top-right
// corner in screen pixels and kept on the screen, closed when it loses the
// focus, on Escape, and on request. The clock panel and the volume panel
// are built on it; the clipboard panel predates it and keeps its own copy
// of the arrangement, since its keyboard handling is the larger part.
// A panel that shows a dialog of its own holds itself open meanwhile
// (HoldOpen): the dialog takes the focus, which would close the panel under it.
// Warn is that dialog for something that failed.
// Version: 0.4.1 - Height: a panel opened above a bar
// Version: 0.4.0 - Warn: what failed, in a warning dialog over the panel
// Version: 0.3.0 - HoldOpen and ParentWindow, for a panel's own dialog
// Version: 0.2.1 - Width
// Version: 0.2.0 - SetParentWindow: the desktop window, which places the panel on Wayland
// Version: 0.1.1 - SetScreenArea: kept on the desktop's own monitor
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasWindowBase;
    struct UCEvent;
}

namespace UltraDesktop {

class UltraDesktopPopupPanel {
public:
    UltraDesktopPopupPanel(std::string title, int width, int height);
    virtual ~UltraDesktopPopupPanel();

    // `rightX`, `topY`: the panel's top-right corner in screen pixels, which
    // the bar hands over from its button; a corner off the screen is moved
    // onto it. An open panel is raised, not opened twice.
    void Open(int rightX, int topY);
    void Close();
    bool IsOpen() const { return open_ && window_; }
    // The panel's width in logical pixels (to place its top-right corner).
    int Width() const { return width_; }
    int Height() const { return height_; }
    // The monitor the panel stays on, in screen pixels: the desktop's own.
    // Unset, the whole screen.
    void SetScreenArea(int x, int y, int width, int height);
    // The desktop window the panel belongs to. On Wayland a window is
    // placed only relative to a parent: the panel becomes a child of the
    // desktop's layer surface, put where Open says beside its bar.
    void SetParentWindow(UltraCanvas::UltraCanvasWindowBase* parent) { parent_ = parent; }

protected:
    // The window is empty and sized; add the elements. Called once per Open.
    virtual void Build(UltraCanvas::UltraCanvasWindow& window) = 0;
    // The window is about to go: drop the shared_ptrs into it.
    virtual void Unbuild() {}
    // Escape closes; a panel may take other keys first.
    virtual bool OnKey(const UltraCanvas::UCEvent& event);
    // Closing from inside the window's own event waits for that event to end.
    void CloseSoon();
    // While held, losing the focus does not close the panel: a dialog the
    // panel shows takes the focus. Letting go gives an open panel the focus
    // back, so that the next click elsewhere closes it as before.
    void HoldOpen(bool hold);
    // Something failed: `text` in a warning dialog with the panel's title,
    // over the panel, which stays open under it - or over the desktop when
    // the panel has closed meanwhile (joining a network takes its time,
    // and a failure must not pass unseen). `after` runs once the dialog is
    // answered and the panel, if open, has the focus again.
    void Warn(const std::string& text, std::function<void()> after = {});
    // The desktop window (SetParentWindow), for a dialog shown once the
    // panel itself has closed.
    UltraCanvas::UltraCanvasWindowBase* ParentWindow() const { return parent_; }

    UltraCanvas::UltraCanvasWindow* Window() const { return window_.get(); }

private:
    std::string title_;
    int width_;
    int height_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    int areaX_ = 0, areaY_ = 0, areaW_ = 0, areaH_ = 0;
    UltraCanvas::UltraCanvasWindowBase* parent_ = nullptr;
    bool open_ = false;
    bool closing_ = false;
    bool held_ = false;
    // False once the panel is gone: a dialog's answer can come after it.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace UltraDesktop

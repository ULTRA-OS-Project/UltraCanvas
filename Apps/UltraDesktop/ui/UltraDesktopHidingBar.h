// Apps/UltraDesktop/ui/UltraDesktopHidingBar.h
// The taskbar of the "bars" layout while it hides (DesktopSettings::
// taskbarShow "dodge" or "hide"): the same bar, on the same edge, in a window
// of its own above the programs' windows, which use the whole screen. It
// slides out over its edge, and back in when the pointer is at the edge - or
// when no window is in its place any more.
//
// It never lies on the toolbar. Where the toolbar is on another edge, it ends
// at the toolbar; on the same edge it comes out from behind it, called by the
// pointer at the screen's edge all the same.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopEdgeBar.h"
#include "UltraDesktopSettings.h"

#include <memory>
#include <string>

namespace UltraDesktop {

class UltraDesktopHidingBar : public UltraDesktopEdgeBar {
public:
    explicit UltraDesktopHidingBar(const std::string& identifier) : UltraDesktopEdgeBar(identifier) {}

    // The bar it shows, in place of what it did. `line`: towards the
    // windows, which may have any colour.
    void Fill(const std::string& show, TaskbarEdge edge, const UltraCanvas::Color& line,
              const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& bar);
    // Opens it on the desktop's window, `width` x `height`, or follows that
    // window's size. `place`: where the bar lies while it is in sight.
    void OpenOn(UltraCanvas::UltraCanvasWindowBase& desktop, const UltraCanvas::Rect2Df& place, int width, int height);

    UltraCanvas::Rect2Df PlaceInSight() const override { return place_; }

protected:
    void Place() override;
    bool PointerOver(const UltraCanvas::Point2Df& point) override;

private:
    // How far the bar's outer side is from the screen's edge: 0, or the
    // toolbar's thickness where that is on the same edge.
    float Inset() const;

    TaskbarEdge edge_ = TaskbarEdge::Left;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bar_, line_;
    UltraCanvas::Rect2Df place_;
    float desktopWidth_ = 0, desktopHeight_ = 0;
};

} // namespace UltraDesktop

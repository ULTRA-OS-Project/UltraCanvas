// Apps/UltraDesktop/ui/UltraDesktopHidingBar.cpp
// The taskbar while it hides. See the header.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopHidingBar.h"

#include "UltraCanvasWindow.h"

#include <algorithm>
#include <cmath>

namespace UltraDesktop {

using namespace UltraCanvas;

void UltraDesktopHidingBar::Fill(const std::string& show, TaskbarEdge edge, const Color& line,
                                 const std::shared_ptr<UltraCanvasContainer>& bar) {
    show_ = show;
    edge_ = edge;
    ClearChildren();
    bar_ = bar;
    if (bar_) AddChild(bar_);
    line_ = CreateContainer("HidingBar.Line", 0, 0, 0, 0);
    line_->SetBackgroundColor(line);
    line_->SetInteractive(false);
    AddChild(line_);
}

void UltraDesktopHidingBar::OpenOn(UltraCanvasWindowBase& desktop, const Rect2Df& place, int width, int height) {
    place_ = place;
    desktopWidth_ = static_cast<float>(width);
    desktopHeight_ = static_cast<float>(height);
    if (bar_) {
        bar_->SetElementAbsolutePosition(Point2Df(0, 0));
        bar_->SetElementSize(Size2Df(std::max(1.0f, place.width), std::max(1.0f, place.height)));
    }
    if (line_) {
        const bool upright = IsVerticalEdge(edge_);
        line_->SetElementAbsolutePosition(Point2Df(edge_ == TaskbarEdge::Left ? place.width - 1 : 0,
                                                   edge_ == TaskbarEdge::Top ? place.height - 1 : 0));
        line_->SetElementSize(upright ? Size2Df(1, std::max(1.0f, place.height))
                                      : Size2Df(std::max(1.0f, place.width), 1));
    }
    OpenAt(desktop, place);
    InvalidateLayout();
    RequestRedraw();
}

float UltraDesktopHidingBar::Inset() const {
    switch (edge_) {
        case TaskbarEdge::Right:  return desktopWidth_ - (place_.x + place_.width);
        case TaskbarEdge::Top:    return place_.y;
        case TaskbarEdge::Bottom: return desktopHeight_ - (place_.y + place_.height);
        case TaskbarEdge::Left:
        default:                  return place_.x;
    }
}

void UltraDesktopHidingBar::Place() {
    const float width = GetWidth(), height = GetHeight();
    if (!bar_ || width <= 0 || height <= 0) return;
    const bool upright = IsVerticalEdge(edge_);
    const bool before = edge_ == TaskbarEdge::Left || edge_ == TaskbarEdge::Top;   // it leaves to the left or upwards
    const float thickness = upright ? width : height;
    const float peek = SeenOnly() && !fullscreen_ ? kPeek : 0.0f;
    const float away = std::round(hidden_.Smooth() * (thickness - peek)) * (before ? -1.0f : 1.0f);
    const float x = upright ? away : 0.0f, y = upright ? 0.0f : away;
    bar_->SetBounds(Rect2Df(x, y, width, height));
    const Rect2Df line = line_->GetBounds();
    line_->SetBounds(Rect2Df(x + (edge_ == TaskbarEdge::Left ? width - 1 : 0),
                             y + (edge_ == TaskbarEdge::Top ? height - 1 : 0), line.width, line.height));

    std::vector<Rect2Di> seen;
    AddSeen(seen, x, y, x + width, y + height);
    if (HasOwnWindow() && !fullscreen_ && IsHidden() && Inset() < 1.0f) {
        switch (edge_) {
            case TaskbarEdge::Right:  AddSeen(seen, width - kEdgeStrip, 0, width, height); break;
            case TaskbarEdge::Top:    AddSeen(seen, 0, 0, width, kEdgeStrip); break;
            case TaskbarEdge::Bottom: AddSeen(seen, 0, height - kEdgeStrip, width, height); break;
            case TaskbarEdge::Left:
            default:                  AddSeen(seen, 0, 0, kEdgeStrip, height); break;
        }
    }
    TakePointerIn(std::move(seen));
}

// Beside the toolbar the screen's edge is the toolbar's, whose pointer comes
// to the desktop's window: there it calls the bar, and on the way from the
// edge to the bar, over the toolbar, it keeps it.
bool UltraDesktopHidingBar::PointerOver(const Point2Df& point) {
    if (Contains(point)) return true;
    const float inset = Inset();
    if (inset < 1.0f || fullscreen_) return false;
    const bool upright = IsVerticalEdge(edge_);
    const float along = upright ? point.y : point.x;
    if (along < 0.0f || along >= (upright ? GetHeight() : GetWidth())) return false;
    float fromEdge = 0.0f;
    switch (edge_) {
        case TaskbarEdge::Right:  fromEdge = GetWidth() + inset - point.x; break;
        case TaskbarEdge::Top:    fromEdge = point.y + inset; break;
        case TaskbarEdge::Bottom: fromEdge = GetHeight() + inset - point.y; break;
        case TaskbarEdge::Left:
        default:                  fromEdge = point.x + inset; break;
    }
    return fromEdge >= 0.0f && fromEdge <= (IsHidden() ? kEdgeStrip : inset);
}

} // namespace UltraDesktop

// Apps/UltraDesktop/ui/UltraDesktopEdgeBar.h
// A bar at an edge of the screen in a window of its own, above the programs'
// windows (a standing popup of the desktop's window), which goes out of sight
// and comes back as a BarShow setting says: UltraDesktopDock, and the taskbar
// when it hides (UltraDesktopHidingBar).
//
// Here is what the two have in common: the window, where the pointer is, when
// to hide and when to come back, and the steps in between. What the bar looks
// like at each step is its own (Place).
//
// A bar without a window of its own (a system without popup windows) is drawn
// on the desktop, below every window: it never hides.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraCanvasTimer.h"

#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace UltraDesktop {

class UltraDesktopEdgeBar : public UltraCanvas::UltraCanvasContainer {
public:
    ~UltraDesktopEdgeBar() override;

    void CloseBar();
    bool IsOpen() const { return desktop_ != nullptr; }
    // Where it is: in a window of its own, above the others.
    bool HasOwnWindow() const;
    bool IsHidden() const { return hidden_.target > 0.5f; }

    // The bar's place while it is in sight, in the desktop window's
    // coordinates: what a window reaches into or not.
    virtual UltraCanvas::Rect2Df PlaceInSight() const = 0;
    // What is in front of it, from the desktop's timer: a window reaches
    // into that place; a program has the whole screen.
    void SetSurroundings(bool covered, bool fullscreenInFront);

    // Whether something opened from the bar is still open beside it: it
    // stays as it is then, until that closes.
    std::function<bool()> staysOpen;

    // ===== ELEMENT =====
    void Arrange(const UltraCanvas::Rect2Df& finalRect, const UltraCanvas::CSSLayout::LayoutContext& ctx) override;
    bool Contains(const UltraCanvas::Point2Df& point) override;
    void SetWindow(UltraCanvas::UltraCanvasWindowBase* window) override;

protected:
    using Clock = std::chrono::steady_clock;
    // A value on its way from 0 to 1 or back
    struct Eased {
        float now = 0.0f;
        float target = 0.0f;
        bool Moving() const { return now != target; }
        void Step(float seconds, float duration);
        float Smooth() const { return now * now * (3.0f - 2.0f * now); }
    };

    explicit UltraDesktopEdgeBar(const std::string& identifier);

    // Opens it on the desktop's window at `place` (its coordinates), or puts
    // the open one there.
    void OpenAt(UltraCanvas::UltraCanvasWindowBase& desktop, const UltraCanvas::Rect2Df& place);

    // Where only what is seen of a window takes the pointer, a hidden bar
    // leaves a line of itself in sight to call it back (kPeek): the pointer
    // at the edge would be beside it.
    bool SeenOnly() const;
    // The parts that take the pointer, in the element's coordinates: a part
    // joins as far as it is inside the element.
    void AddSeen(std::vector<UltraCanvas::Rect2Di>& seen, float left, float top, float right, float bottom) const;
    void TakePointerIn(std::vector<UltraCanvas::Rect2Di> seen);

    // ===== THE BAR'S OWN =====
    // Puts everything where it is now, without a layout pass.
    virtual void Place() = 0;
    // The pointer is over the bar: what keeps it, or calls it.
    virtual bool PointerOver(const UltraCanvas::Point2Df& point) { return Contains(point); }
    // The pointer moved: to `at` in the element's coordinates, null when it
    // left the desktop's windows. True: the bar looks different for it.
    virtual bool FollowPointer(const UltraCanvas::Point2Df* at, bool over) { (void)at; (void)over; return false; }
    // What the bar should look like now, from the pointer and what is in
    // front of it. True: it has to be looked at again soon (a wait runs).
    virtual bool Decide();
    // `still`: the person wants no motion, the steps are one.
    virtual void Animate(float seconds, bool still);
    virtual bool Moving() const { return hidden_.Moving(); }
    // The surroundings were looked at and nothing moves.
    virtual void AtRest() {}

    // The pointer is the menu's that is open, not the bar's.
    bool MenuOpen() const;
    bool Held() const;
    void StartStepping();
    void StopStepping();

    static constexpr float kEdgeStrip = 3;   // what calls a hidden bar, along the screen's edge
    static constexpr float kPeek = 2;        // ... and is seen of it where nothing unseen takes the pointer

    std::string show_ = "always";            // kBarShows
    UltraCanvas::UltraCanvasWindowBase* desktop_ = nullptr;   // the window it is open on
    Eased hidden_;
    bool covered_ = false;
    bool fullscreen_ = false;
    bool pointerInside_ = false;
    std::vector<UltraCanvas::Rect2Di> seen_;   // what takes the pointer

private:
    void OnPointer(const UltraCanvas::UCEvent& event);
    void Step();

    bool pressed_ = false;
    Clock::time_point pointerSince_{};   // entered or left
    UltraCanvas::TimerId timer_ = 0;
    Clock::time_point lastStep_{};
};

} // namespace UltraDesktop

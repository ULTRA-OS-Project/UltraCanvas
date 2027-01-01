// Apps/UltraDesktop/ui/UltraDesktopDock.h
// The dock of the "dock" layout: the Applications button, the running
// applications and the pins, at the foot of the screen in a window of its own
// above the programs' windows (a standing popup of the desktop's window). Its
// icons grow under the pointer, the one pointed at shows its name, and it
// goes out of the windows' way as DockSettings::show says.
//
// The windows leave the dock its own height and no more. It floats a little
// above the screen's edge while nothing is near; a window that comes down to
// it has it lie down on the edge as a bar across the screen, without a gap.
//
// The element is larger than what is seen of it: as wide as the screen, with
// room above for the grown icons and the name. What is not seen takes no
// pointer - the window's input region where the dock has its own window,
// Contains() where it is drawn on the desktop (a system without one).
// Everything lies where Fit() worked it out, at rest; Place() moves it from
// there for the pointer, the gap and the hiding, without a layout pass.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopSettings.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasItemMagnification.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasToolbar.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasLabel;
    class UltraCanvasWaveSeparator;
}

namespace UltraDesktop {

class UltraDesktopDock : public UltraCanvas::UltraCanvasContainer {
public:
    // The bars' colours (BarPalette)
    struct Look {
        UltraCanvas::Color bar;      // the dock's ground, and the name's
        UltraCanvas::Color inset;    // the running applications' band
        UltraCanvas::Color ink;      // the name
        UltraCanvas::Color hover;    // an item's ground under the pointer
        UltraCanvas::Color active;   // ... and the active application's
        UltraCanvas::Color line;     // round the ground: it lies over windows of any colour
    };

    explicit UltraDesktopDock(const std::string& identifier);
    ~UltraDesktopDock() override;

    // What is on it, in place of what was: the groups, with their items, on
    // clear grounds - the dock has the grounds. `spacing`: between two items.
    void Fill(const DockSettings& settings, const Look& look, float spacing,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& apps,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& running,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& pinned);
    // Opens it at the foot of the desktop's window, `width` x `height`, or
    // follows that window's size.
    void OpenOn(UltraCanvas::UltraCanvasWindowBase& desktop, int width, int height);
    void CloseDock();
    bool IsOpen() const { return desktop_ != nullptr; }

    // The places at rest for the items there are now, the whole centred.
    // Called when an item joined or left; cheap when nothing changed. A dock
    // that would be wider than the screen gives its running band what is
    // left, and the band scrolls - its icons keep their size then.
    void Fit();

    // What is in front of it, from the desktop's timer: a window reaches
    // into the dock's place; a program has the whole screen.
    void SetSurroundings(bool covered, bool fullscreenInFront);
    // The dock's place while it floats, in the desktop window's coordinates:
    // what a window reaches into or not.
    UltraCanvas::Rect2Df FloatingPlace() const;

    // Whether something opened from the dock is still open beside it: it
    // stays as it is then, its icons grown, until that closes.
    std::function<bool()> staysOpen;
    // A right click on its ground, beside the items: at the place in the
    // desktop's window, on the release.
    std::function<void(int x, int y)> onMenu;

    // Where it is: in a window of its own, above the others.
    bool HasOwnWindow() const;
    bool IsHidden() const { return hidden_.target > 0.5f; }
    bool IsGrown() const { return grown_.target > 0.0f; }

    // ===== ELEMENT =====
    void Arrange(const UltraCanvas::Rect2Df& finalRect, const UltraCanvas::CSSLayout::LayoutContext& ctx) override;
    bool Contains(const UltraCanvas::Point2Df& point) override;
    bool OnEvent(const UltraCanvas::UCEvent& event) override;
    void SetWindow(UltraCanvas::UltraCanvasWindowBase* window) override;

private:
    using Clock = std::chrono::steady_clock;
    // A value on its way from 0 to 1 or back
    struct Eased {
        float now = 0.0f;
        float target = 0.0f;
        bool Moving() const { return now != target; }
        void Step(float seconds, float duration);
        float Smooth() const { return now * now * (3.0f - 2.0f * now); }
    };
    // From-to along the dock, at rest
    struct Span {
        float from = 0.0f, to = 0.0f;
        float Length() const { return to - from; }
        bool operator==(const Span& o) const { return from == o.from && to == o.to; }
    };

    void OnPointer(const UltraCanvas::UCEvent& event);
    // What the dock should look like now, from the pointer and what is in
    // front of it. True: it has to be looked at again soon (a wait runs).
    bool Decide();
    void Step();
    void Place();
    void StartStepping();
    void StopStepping();
    void ShowName();
    void SetPlates(bool on);
    bool Held() const;
    // The pointer is the menu's that is open, not the dock's.
    bool MenuOpen() const;
    UltraCanvas::ItemMagnification Magnification() const;
    std::vector<UltraCanvas::UltraCanvasToolbar*> Groups() const;
    Span SpanOf(const UltraCanvas::UltraCanvasToolbar* group) const;

    DockSettings settings_;
    DockMeasures size_;
    Look look_;
    float spacing_ = 2.0f;

    UltraCanvas::UltraCanvasWindowBase* desktop_ = nullptr;   // the window it is open on
    int desktopWidth_ = 0, desktopHeight_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> ground_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> band_;
    std::shared_ptr<UltraCanvas::UltraCanvasWaveSeparator> waveIn_, waveOut_;
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> apps_, running_, pinned_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> name_;

    // At rest (Fit)
    Span groundSpan_, appsSpan_, waveInSpan_, runningSpan_, waveOutSpan_, pinnedSpan_;
    float restTop_ = 0.0f;       // of the ground, while it floats
    float fittedTop_ = -1.0f;
    bool capped_ = false;
    bool fitted_ = false;

    // Now
    Eased grown_, settled_, hidden_;
    bool covered_ = false;
    bool fullscreen_ = false;
    bool pointerInside_ = false;    // over what is seen of it
    bool pressed_ = false;
    bool menuPressed_ = false;
    float pointerNear_ = 0.0f;      // 1 over it, less on the wallpaper beside it, 0 away
    float pointerAt_ = 0.0f;        // along the dock
    Clock::time_point pointerSince_{};   // entered or left
    bool plates_ = true;
    std::string nameShown_;
    std::vector<UltraCanvas::Rect2Di> seen_;   // what takes the pointer
    float radiusNow_ = -1.0f;

    UltraCanvas::TimerId timer_ = 0;
    Clock::time_point lastStep_{};
};

} // namespace UltraDesktop

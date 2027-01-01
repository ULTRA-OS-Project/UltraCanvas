// Apps/UltraDesktop/ui/UltraDesktopDock.h
// The dock of the "dock" layout: the Applications button, the running
// applications and the pins, at the foot of the screen in a window of its own
// above the programs' windows (UltraDesktopEdgeBar, which also hides it as
// DockSettings::show says). Its icons grow under the pointer, and the one
// pointed at shows its name.
//
// The windows leave the dock its own height and no more. It floats a little
// above the screen's edge while nothing is near; a window that comes down to
// it has it lie down on the edge as a bar across the screen, without a gap.
//
// It keeps its height however many applications run, so no window changes its
// size for one that starts: where they would make the dock longer than the
// screen, the icons stand closer together first and shrink then (Fit), and
// under the pointer grow to the same size as ever.
//
// The element is larger than what is seen of it: as wide as the screen, with
// room above for the grown icons and the name. What is not seen takes no
// pointer - the window's input region where the dock has its own window,
// Contains() where it is drawn on the desktop (a system without one).
// Everything lies where Fit() worked it out, at rest; Place() moves it from
// there for the pointer, the gap and the hiding, without a layout pass.
// Version: 0.2.0 - the icons shrink where there are too many for the screen; its window and its hiding are
//                  UltraDesktopEdgeBar's
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopEdgeBar.h"
#include "UltraDesktopSettings.h"

#include "UltraCanvasItemMagnification.h"
#include "UltraCanvasToolbar.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasLabel;
    class UltraCanvasWaveSeparator;
}

namespace UltraDesktop {

class UltraDesktopDock : public UltraDesktopEdgeBar {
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

    explicit UltraDesktopDock(const std::string& identifier) : UltraDesktopEdgeBar(identifier) {}

    // What is on it, in place of what was: the groups, with their items, on
    // clear grounds - the dock has the grounds. `spacing`: between two items.
    void Fill(const DockSettings& settings, const Look& look, float spacing,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& apps,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& running,
              const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& pinned);
    // Opens it at the foot of the desktop's window, `width` x `height`, or
    // follows that window's size.
    void OpenOn(UltraCanvas::UltraCanvasWindowBase& desktop, int width, int height);

    // The places at rest for the items there are now, the whole centred, and
    // the items' size (ItemSize) - with room for what the pointer makes them
    // grow. Called when an item joined or left; cheap when nothing changed.
    // Where even the smallest icons are too many for the screen, the running
    // band scrolls, and its icons keep their size under the pointer.
    void Fit();

    // While it floats
    UltraCanvas::Rect2Df PlaceInSight() const override;

    // An item's measures, from the setting's down to what the screen has
    // room for.
    struct ItemSize {
        int icon = 24;
        int button = 36;
        int spacing = 6;    // to the next
        bool operator==(const ItemSize& o) const {
            return icon == o.icon && button == o.button && spacing == o.spacing;
        }
    };
    const ItemSize& Items() const { return item_; }

    // A right click on its ground, beside the items: at the place in the
    // desktop's window, on the release.
    std::function<void(int x, int y)> onMenu;

    bool IsGrown() const { return grown_.target > 0.0f; }

    // ===== ELEMENT =====
    bool OnEvent(const UltraCanvas::UCEvent& event) override;

protected:
    void Place() override;
    bool FollowPointer(const UltraCanvas::Point2Df* at, bool over) override;
    bool Decide() override;
    void Animate(float seconds, bool still) override;
    bool Moving() const override { return UltraDesktopEdgeBar::Moving() || grown_.Moving() || settled_.Moving(); }
    void AtRest() override { ShowName(); }

private:
    // From-to along the dock, at rest
    struct Span {
        float from = 0.0f, to = 0.0f;
        float Length() const { return to - from; }
        bool operator==(const Span& o) const { return from == o.from && to == o.to; }
    };

    void ShowName();
    void SetPlates(bool on);
    // Every item in `item_`'s size. False: they were.
    bool SizeItems();
    UltraCanvas::ItemMagnification Magnification() const;
    // The same of items in another size, grown in full.
    UltraCanvas::ItemMagnification FullMagnification(const ItemSize& item) const;
    std::vector<UltraCanvas::UltraCanvasToolbar*> Groups() const;
    Span SpanOf(const UltraCanvas::UltraCanvasToolbar* group) const;

    DockSettings settings_;
    DockMeasures size_;
    Look look_;
    ItemSize full_;              // as the setting has them
    ItemSize item_;              // as they are (Fit)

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
    Eased grown_, settled_;
    bool menuPressed_ = false;
    float pointerNear_ = 0.0f;      // 1 over it, less on the wallpaper beside it, 0 away
    float pointerAt_ = 0.0f;        // along the dock
    bool plates_ = true;
    std::string nameShown_;
    float radiusNow_ = -1.0f;
};

} // namespace UltraDesktop

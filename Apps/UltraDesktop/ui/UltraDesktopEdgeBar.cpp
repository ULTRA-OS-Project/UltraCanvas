// Apps/UltraDesktop/ui/UltraDesktopEdgeBar.cpp
// A bar at the screen's edge that hides and comes back. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEdgeBar.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace UltraDesktop {

using namespace UltraCanvas;

namespace {

constexpr unsigned kStepMs   = 16;
constexpr float kHideSeconds = 0.20f;
// The pointer at the screen's edge this long calls the bar - not one that
// only brushes it - and the bar stays this long after the pointer left it.
constexpr std::chrono::milliseconds kCallAfter{120};
constexpr std::chrono::milliseconds kHideAfter{450};

// The window as the desktop shell names it: a number on X11, a pointer elsewhere.
template <typename Handle>
uint64_t NativeHandleId(Handle handle) {
    if constexpr (std::is_pointer_v<Handle>) return reinterpret_cast<uintptr_t>(handle);
    else return static_cast<uint64_t>(handle);
}

} // namespace

void UltraDesktopEdgeBar::Eased::Step(float seconds, float duration) {
    if (now == target) return;
    const float step = duration > 0.0f ? seconds / duration : 1.0f;
    now = now < target ? std::min(target, now + step) : std::max(target, now - step);
}

UltraDesktopEdgeBar::UltraDesktopEdgeBar(const std::string& identifier)
    : UltraCanvasContainer(identifier, 0, 0, 0, 0) {
    SetBackgroundColor(Colors::Transparent);
}

UltraDesktopEdgeBar::~UltraDesktopEdgeBar() {
    StopStepping();
    if (auto* window = GetWindow()) window->UnInstallWindowEventFilter("UltraDesktopEdgeBar." + GetIdentifier());
}

// ===== OPEN =====

void UltraDesktopEdgeBar::OpenAt(UltraCanvasWindowBase& desktop, const Rect2Df& place) {
    const Rect2Df at(place.x, place.y, std::max(1.0f, place.width), std::max(1.0f, place.height));
    SetElementSize(Size2Df(at.width, at.height));
    if (desktop_ == &desktop && IsPopupElement()) {
        SetElementAbsolutePosition(Point2Df(at.x, at.y));
        StartStepping();   // its settings may be others: in sight or not
        return;
    }
    desktop_ = &desktop;
    pointerSince_ = Clock::now();   // one that hides is seen for a moment first
    PopupElementSettings opened;
    opened.standing = true;
    // Its size now, ahead of the first layout: its window is made with it.
    SetBounds(at);
    desktop.OpenPopup(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y)), *this, opened);
    StartStepping();
}

void UltraDesktopEdgeBar::CloseBar() {
    StopStepping();
    UltraCanvasWindowBase* desktop = desktop_;
    desktop_ = nullptr;
    if (desktop && IsPopupElement()) desktop->ClosePopup(*this, ClosePopupReason::Manual);
}

bool UltraDesktopEdgeBar::HasOwnWindow() const {
    return desktop_ && desktop_->GetPopupWindow(*this) != nullptr;
}

bool UltraDesktopEdgeBar::SeenOnly() const {
    UltraCanvasWindowBase* own = desktop_ ? desktop_->GetPopupWindow(*this) : nullptr;
    return own && !(own->ShowsTransparency() && own->TakesInputRegion());
}

void UltraDesktopEdgeBar::SetWindow(UltraCanvasWindowBase* window) {
    const std::string filter = "UltraDesktopEdgeBar." + GetIdentifier();
    UltraCanvasWindowBase* before = GetWindow();
    if (window == before) {
        UltraCanvasContainer::SetWindow(window);
        return;
    }
    if (before) before->UnInstallWindowEventFilter(filter);
    // Every event of the desktop's window, and so those over the bar's: the
    // pointer on the wallpaper beside it is coming towards it. Before what it
    // holds has the window: a toolbar's filter keeps a right press to itself.
    if (window) {
        window->InstallEventFilter(filter, [this](const UCEvent& event) {
            OnPointer(event);
            return false;
        }, {UCEventType::MouseEnter, UCEventType::MouseMove, UCEventType::MouseDown, UCEventType::MouseUp,
            UCEventType::MouseLeave});
    }
    UltraCanvasContainer::SetWindow(window);
    if (!window) {
        StopStepping();
        desktop_ = nullptr;
    }
}

void UltraDesktopEdgeBar::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    Place();   // from where the layout put it at rest to where it is now
}

// ===== WHAT TAKES THE POINTER =====

void UltraDesktopEdgeBar::AddSeen(std::vector<Rect2Di>& seen, float left, float top, float right, float bottom) const {
    const int x = static_cast<int>(std::floor(std::max(0.0f, left)));
    const int y = static_cast<int>(std::floor(std::max(0.0f, top)));
    const Rect2Di rect(x, y, static_cast<int>(std::ceil(std::min(GetWidth(), right))) - x,
                       static_cast<int>(std::ceil(std::min(GetHeight(), bottom))) - y);
    if (rect.width > 0 && rect.height > 0) seen.push_back(rect);
}

void UltraDesktopEdgeBar::TakePointerIn(std::vector<Rect2Di> seen) {
    if (seen.empty()) seen.emplace_back(0, 0, 0, 0);   // nothing, not everything
    if (seen == seen_) return;
    seen_ = std::move(seen);
    if (desktop_) desktop_->SetPopupInputRegion(*this, seen_);
}

bool UltraDesktopEdgeBar::Contains(const Point2Df& point) {
    return std::any_of(seen_.begin(), seen_.end(), [&point](const Rect2Di& r) {
        return point.x >= static_cast<float>(r.x) && point.x < static_cast<float>(r.x + r.width) &&
               point.y >= static_cast<float>(r.y) && point.y < static_cast<float>(r.y + r.height);
    });
}

// ===== THE POINTER, THE WINDOWS =====

bool UltraDesktopEdgeBar::MenuOpen() const {
    return desktop_ && desktop_->GetActivePopupElement() != nullptr;
}

bool UltraDesktopEdgeBar::Held() const {
    return pressed_ || MenuOpen() || (staysOpen && staysOpen());
}

void UltraDesktopEdgeBar::OnPointer(const UCEvent& event) {
    if (!desktop_) return;
    bool over = false;
    Point2Df at;
    // (A leave is also the pointer going from one item to the next: the move
    // that follows it says so, before anything is decided.)
    const bool left = event.type == UCEventType::MouseLeave;
    if (!left) {
        const Point2Df origin = GetPositionInWindow();
        at = Point2Df(static_cast<float>(event.pointerWindow.x) - origin.x,
                      static_cast<float>(event.pointerWindow.y) - origin.y);
        over = PointerOver(at);
        if (event.type == UCEventType::MouseDown && over) {
            pressed_ = true;
            // A menu follows, whose keys come to the desktop's window: the
            // bar's own never takes the focus from the program in use. Asked
            // for as a taskbar asks for it: a window that raises itself over
            // the program in use is refused by some window managers (openbox).
            if (event.button == UCMouseButton::Right) {
                desktop_->RaiseAndFocus();
                UltraCanvasDesktopShell::ActivateWindow(NativeHandleId(desktop_->GetNativeHandle()));
            }
        }
        if (event.type == UCEventType::MouseUp) pressed_ = false;
    }
    const bool changed = FollowPointer(left ? nullptr : &at, over) || over != pointerInside_;
    if (over != pointerInside_) {
        pointerInside_ = over;
        pointerSince_ = Clock::now();
    }
    if (changed || event.type == UCEventType::MouseUp) StartStepping();
}

void UltraDesktopEdgeBar::SetSurroundings(bool covered, bool fullscreenInFront) {
    covered_ = covered;
    fullscreen_ = fullscreenInFront;
    // And what was open beside the bar may have closed since.
    if (Decide() || Moving()) StartStepping();
    else AtRest();
}

bool UltraDesktopEdgeBar::Decide() {
    const auto now = Clock::now();
    const bool own = HasOwnWindow();   // else it lies under every window: no getting out of their way
    const bool hides = own && (show_ == "hide" || (show_ == "dodge" && covered_));
    if (own && fullscreen_) {
        hidden_.target = 1.0f;
    } else if (!hides) {
        hidden_.target = 0.0f;
    } else if (pointerInside_) {
        if (hidden_.target > 0.5f) {
            if (now - pointerSince_ < kCallAfter) return true;
            hidden_.target = 0.0f;
        }
    } else if (hidden_.target < 0.5f && !Held()) {
        if (now - pointerSince_ < kHideAfter) return true;
        hidden_.target = 1.0f;
    }
    return false;
}

// ===== FROM STEP TO STEP =====

void UltraDesktopEdgeBar::Animate(float seconds, bool still) {
    hidden_.Step(seconds, still ? 0.0f : kHideSeconds);
}

void UltraDesktopEdgeBar::Step() {
    const auto now = Clock::now();
    const float seconds = std::min(0.1f, std::chrono::duration<float>(now - lastStep_).count());
    lastStep_ = now;
    auto* app = UltraCanvasApplication::GetInstance();
    const bool waits = Decide();
    Animate(seconds, app && app->GetHostAppearance().reduceMotion);
    Place();
    if (!waits && !Moving()) StopStepping();
}

void UltraDesktopEdgeBar::StartStepping() {
    if (timer_ != 0) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    lastStep_ = Clock::now();
    timer_ = app->StartTimer(kStepMs, true, [this](TimerId) { Step(); });
}

void UltraDesktopEdgeBar::StopStepping() {
    if (timer_ == 0) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
    timer_ = 0;
}

} // namespace UltraDesktop

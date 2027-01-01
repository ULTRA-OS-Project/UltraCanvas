// Apps/UltraDesktop/ui/UltraDesktopDock.cpp
// The dock of the "dock" layout. See the header.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopDock.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWaveSeparator.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
#include <cmath>

namespace UltraDesktop {

using namespace UltraCanvas;

namespace {

constexpr float kSideMargin    = 12;     // at least, from a floating dock's ends to the screen's
constexpr float kWaveOfHeight  = 0.5625f;   // a wave's length, of the dock's height
constexpr float kWaveGap       = 4;      // from the icon beside a wave to the wave
constexpr float kNameHeight    = 24;
constexpr float kNameGap       = 6;      // from the icon to its name
constexpr float kEdgeStrip     = 3;      // what calls a hidden dock, along the screen's edge
constexpr float kPeek          = 2;      // ... and is seen of it where nothing unseen takes the pointer
// How far the icons beside the pointer grow with it, and from how far above
// the dock a pointer on the wallpaper has them begin to, in items.
constexpr float kReachItems    = 2.6f;
constexpr float kNearItems     = 1.2f;

constexpr unsigned kStepMs     = 16;
constexpr float kGrowSeconds   = 0.12f;
constexpr float kSettleSeconds = 0.20f;
constexpr float kHideSeconds   = 0.20f;
// The pointer at the screen's edge this long calls the dock - not one that
// only brushes it - and the dock stays this long after the pointer left it.
constexpr std::chrono::milliseconds kCallAfter{120};
constexpr std::chrono::milliseconds kHideAfter{450};

float Between(float from, float to, float part) {
    return from + (to - from) * part;
}

void PutAt(UltraCanvasUIElement& element, float x, float y, float width, float height) {
    element.SetElementAbsolutePosition(Point2Df(x, y));
    element.SetElementSize(Size2Df(width, height));
}

} // namespace

void UltraDesktopDock::Eased::Step(float seconds, float duration) {
    if (now == target) return;
    const float step = duration > 0.0f ? seconds / duration : 1.0f;
    now = now < target ? std::min(target, now + step) : std::max(target, now - step);
}

UltraDesktopDock::UltraDesktopDock(const std::string& identifier)
    : UltraCanvasContainer(identifier, 0, 0, 0, 0) {
    SetBackgroundColor(Colors::Transparent);
}

UltraDesktopDock::~UltraDesktopDock() {
    StopStepping();
    if (auto* window = GetWindow()) window->UnInstallWindowEventFilter("UltraDesktopDock." + GetIdentifier());
}

// ===== WHAT IS ON IT =====

void UltraDesktopDock::Fill(const DockSettings& settings, const Look& look, float spacing,
                            const std::shared_ptr<UltraCanvasToolbar>& apps,
                            const std::shared_ptr<UltraCanvasToolbar>& running,
                            const std::shared_ptr<UltraCanvasToolbar>& pinned) {
    settings_ = settings;
    size_ = settings.Measures();
    look_ = look;
    spacing_ = spacing;
    ClearChildren();
    fitted_ = false;
    plates_ = true;
    radiusNow_ = -1.0f;
    nameShown_.clear();
    grown_ = Eased();
    apps_ = apps;
    running_ = running;
    pinned_ = pinned;

    ground_ = CreateContainer("Dock.Ground", 0, 0, 0, 0);
    ground_->SetBackgroundColor(look.bar);
    ground_->SetBorders(1, look.line, static_cast<float>(size_.radius));
    ground_->SetInteractive(false);   // the dock has its clicks (OnEvent)
    AddChild(ground_);
    band_ = CreateContainer("Dock.Band", 0, 0, 0, 0);
    band_->SetBackgroundColor(look.inset);
    band_->SetInteractive(false);
    AddChild(band_);
    const float wave = std::round(static_cast<float>(size_.Thickness()) * kWaveOfHeight);
    waveIn_ = CreateWaveSeparator("Dock.Wave1", false, look.bar, look.inset, wave);
    waveIn_->SetFlipped(true);
    AddChild(waveIn_);
    waveOut_ = CreateWaveSeparator("Dock.Wave2", false, look.inset, look.bar, wave);
    AddChild(waveOut_);

    for (const auto& group : {apps_, running_, pinned_}) {
        if (!group) continue;
        // The grounds are the dock's own, under the groups: those reach up
        // into the room the icons grow into.
        group->SetBackgroundColor(Colors::Transparent);
        group->SetToolbarPosition(ToolbarPosition::Bottom);
        AddChild(group);
    }

    name_ = CreateLabel("Dock.Name", 0, 0, 0, 0, "");
    name_->SetBackgroundColor(look.bar);
    name_->SetBorders(1, look.line, 7);
    name_->SetTextColor(look.ink);
    name_->SetFontSize(12);
    name_->SetWrap(TextWrap::WrapNone);
    name_->SetAlignment(TextAlignment::Center);
    name_->SetPadding(0, 10);
    name_->SetElementAbsolutePosition(Point2Df(0, 0));
    name_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kNameHeight));
    name_->SetVisible(false);
    AddChild(name_);
    if (desktop_) {
        OpenOn(*desktop_, desktopWidth_, desktopHeight_);   // as high as the new size needs
    }
}

std::vector<UltraCanvasToolbar*> UltraDesktopDock::Groups() const {
    std::vector<UltraCanvasToolbar*> groups;
    for (const auto& group : {apps_, running_, pinned_}) {
        if (group) groups.push_back(group.get());
    }
    return groups;
}

UltraDesktopDock::Span UltraDesktopDock::SpanOf(const UltraCanvasToolbar* group) const {
    return group == apps_.get() ? appsSpan_ : group == running_.get() ? runningSpan_ : pinnedSpan_;
}

// ===== OPEN =====

void UltraDesktopDock::OpenOn(UltraCanvasWindowBase& desktop, int width, int height) {
    desktopWidth_ = width;
    desktopHeight_ = height;
    // The room over the dock's ground: what the icons grow by past it, and
    // the name above the grown ones.
    const float grown = std::max(0.0f, static_cast<float>(size_.button) * (static_cast<float>(settings_.magnify) / 100.0f - 1.0f) -
                                               static_cast<float>(size_.pad));
    const float above = std::ceil(grown) + (settings_.names ? kNameHeight + kNameGap : 0.0f) + 2.0f;
    restTop_ = above;
    const int high = static_cast<int>(above) + size_.Thickness() + size_.gap;
    const Point2Df at(0.0f, static_cast<float>(height - high));
    SetElementSize(Size2Df(static_cast<float>(std::max(1, width)), static_cast<float>(high)));
    if (desktop_ == &desktop && IsPopupElement()) {
        SetElementAbsolutePosition(at);
        Fit();
        return;
    }
    desktop_ = &desktop;
    pointerSince_ = Clock::now();   // one that hides is seen for a moment first
    PopupElementSettings opened;
    opened.standing = true;
    // Its size now, ahead of the first layout: its window is made with it.
    SetBounds(Rect2Df(at.x, at.y, static_cast<float>(std::max(1, width)), static_cast<float>(high)));
    desktop.OpenPopup(Point2Di(0, height - high), *this, opened);
    Fit();
}

void UltraDesktopDock::CloseDock() {
    StopStepping();
    UltraCanvasWindowBase* desktop = desktop_;
    desktop_ = nullptr;
    if (desktop && IsPopupElement()) desktop->ClosePopup(*this, ClosePopupReason::Manual);
}

bool UltraDesktopDock::HasOwnWindow() const {
    return desktop_ && desktop_->GetPopupWindow(*this) != nullptr;
}

void UltraDesktopDock::SetWindow(UltraCanvasWindowBase* window) {
    const std::string filter = "UltraDesktopDock." + GetIdentifier();
    UltraCanvasWindowBase* before = GetWindow();
    if (window == before) {
        UltraCanvasContainer::SetWindow(window);
        return;
    }
    if (before) before->UnInstallWindowEventFilter(filter);
    UltraCanvasContainer::SetWindow(window);
    if (!window) {
        StopStepping();
        desktop_ = nullptr;
        return;
    }
    // Every event of the desktop's window, and so those over the dock's: the
    // pointer on the wallpaper beside it is coming towards it.
    window->InstallEventFilter(filter, [this](const UCEvent& event) {
        OnPointer(event);
        return false;
    }, {UCEventType::MouseEnter, UCEventType::MouseMove, UCEventType::MouseDown, UCEventType::MouseUp,
        UCEventType::MouseLeave});
}

// ===== AT REST =====

void UltraDesktopDock::Fit() {
    if (!desktop_ || !apps_ || !running_ || !pinned_ || desktopWidth_ <= 0) return;
    const float width = static_cast<float>(desktopWidth_);
    const float pad = static_cast<float>(size_.pad);
    const auto items = [this](int count) {
        return count > 0 ? static_cast<float>(count * size_.button) + static_cast<float>(count - 1) * spacing_ : 0.0f;
    };
    // [pad|Applications] wave [pad|running|pad] wave [pins|pad], each wave
    // tucked `reach` over the button beside it, up to its icon.
    const float reach = static_cast<float>(size_.button - size_.icon) / 2.0f - kWaveGap;
    const float wave = waveIn_->GetLength();
    const float apps = pad + items(apps_->GetItemCount());
    const float pinned = items(pinned_->GetItemCount()) + pad;
    float running = 2.0f * pad + items(running_->GetItemCount());
    const float most = width - 2.0f * kSideMargin - apps - pinned - 2.0f * (wave - reach);
    const bool capped = running > most;
    if (capped) running = std::max(most, static_cast<float>(size_.button));

    Span at;
    const auto next = [&at](float length, float back) {
        at.from = at.to - back;
        at.to = at.from + length;
        return at;
    };
    at.to = std::max(0.0f, std::floor((width - apps - pinned - running - 2.0f * (wave - reach)) / 2.0f));
    const float left = at.to;
    const Span appsSpan = next(apps, 0);
    const Span waveIn = next(wave, reach);
    const Span runningSpan = next(running, 0);
    const Span waveOut = next(wave, 0);
    const Span pinnedSpan = next(pinned, reach);
    const Span ground{left, at.to};
    if (fitted_ && capped == capped_ && ground == groundSpan_ && appsSpan == appsSpan_ &&
        runningSpan == runningSpan_ && pinnedSpan == pinnedSpan_ && fittedTop_ == restTop_) {
        return;
    }
    fitted_ = true;
    fittedTop_ = restTop_;
    capped_ = capped;
    groundSpan_ = ground;
    appsSpan_ = appsSpan;
    waveInSpan_ = waveIn;
    runningSpan_ = runningSpan;
    waveOutSpan_ = waveOut;
    pinnedSpan_ = pinnedSpan;

    const float thickness = static_cast<float>(size_.Thickness());
    const auto lie = [&](UltraCanvasUIElement& element, const Span& span) {
        PutAt(element, span.from, restTop_, span.Length(), thickness);
    };
    lie(*ground_, ground);
    lie(*band_, runningSpan);
    lie(*waveIn_, waveIn);
    lie(*waveOut_, waveOut);
    // The groups have the room above as well, for their icons to grow into -
    // one that scrolls does not: it cuts its items off at its box.
    // Scrolling is for a dock that is too long alone: a badge past the last
    // item's corner counts as more to scroll to.
    running_->SetOverflowMode(capped_ ? ToolbarOverflowMode::Scroll : ToolbarOverflowMode::OverflowNone);
    for (UltraCanvasToolbar* group : Groups()) {
        const Span span = SpanOf(group);
        const float before = group == pinned_.get() ? 0.0f : pad;
        const float after = group == apps_.get() ? 0.0f : pad;
        if (capped_) {
            group->SetPadding(pad, after, pad, before);
            lie(*group, span);
        } else {
            group->SetPadding(restTop_ + pad, after, pad, before);
            PutAt(*group, span.from, 0, span.Length(), restTop_ + thickness);
        }
    }
    if (!plates_) SetPlates(false);   // the item that joined
    InvalidateLayout();
    RequestRedraw();
}

Rect2Df UltraDesktopDock::FloatingPlace() const {
    const float thickness = static_cast<float>(size_.Thickness());
    return Rect2Df(groundSpan_.from, static_cast<float>(desktopHeight_ - size_.gap) - thickness,
                   groundSpan_.Length(), thickness);
}

void UltraDesktopDock::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasContainer::Arrange(finalRect, ctx);
    Place();   // from where the layout put it at rest to where it is now
}

// ===== NOW =====

ItemMagnification UltraDesktopDock::Magnification() const {
    ItemMagnification magnification;
    magnification.scale = static_cast<float>(settings_.magnify) / 100.0f;
    magnification.radius = static_cast<float>(size_.button) * kReachItems;
    magnification.amount = capped_ ? 0.0f : grown_.Smooth();
    magnification.pointer = pointerAt_;
    return magnification;
}

void UltraDesktopDock::Place() {
    const float width = GetWidth(), height = GetHeight();
    if (!fitted_ || width <= 0 || height <= 0) return;
    const ItemMagnification magnification = Magnification();
    const float settled = settled_.Smooth(), hidden = hidden_.Smooth();
    const float thickness = static_cast<float>(size_.Thickness());
    UltraCanvasWindowBase* own = desktop_ ? desktop_->GetPopupWindow(*this) : nullptr;
    // Where only what is seen of a window takes the pointer, a dock that
    // hides lies on the edge without a gap, and a line of it stays in sight
    // there to call it back: the pointer at the edge would be beside it.
    const bool seenOnly = own && !(own->ShowsTransparency() && own->TakesInputRegion());
    const float gap = static_cast<float>(size_.gap);
    const float peek = seenOnly && !fullscreen_ ? kPeek : 0.0f;
    const float lying = (seenOnly && settings_.show != "always" ? 1.0f : settled) * gap;
    const float down = lying + hidden * (thickness + gap - lying - peek);
    const float top = restTop_ + down;

    // The ground with its ends pushed out by the icons; lying on the edge it
    // is the whole width, its outline past the screen.
    Rect2Df ground;
    ground.x = Between(magnification.Place(groundSpan_.from), -1.0f, settled);
    ground.width = Between(magnification.Place(groundSpan_.to), width + 1.0f, settled) - ground.x;
    ground.y = std::floor(top);
    ground.height = thickness + settled;
    ground_->SetBounds(ground);
    const float radius = std::round(Between(static_cast<float>(size_.radius), 0.0f, settled));
    if (radius != radiusNow_) {
        radiusNow_ = radius;
        ground_->SetBorderRadius(radius);
    }
    const auto along = [&](UltraCanvasUIElement& element, const Span& span) {
        // Whole pixels, or the ground shows between two that join
        const float from = std::round(magnification.Place(span.from));
        // Inside the ground's outline
        element.SetBounds(Rect2Df(from, std::floor(top) + 1.0f, std::round(magnification.Place(span.to)) - from,
                                  thickness - 2.0f + settled));
    };
    along(*band_, runningSpan_);
    along(*waveIn_, waveInSpan_);
    along(*waveOut_, waveOutSpan_);

    std::vector<Rect2Di> seen;
    const auto see = [&seen, width, height](float x, float y, float right, float bottom) {
        const int left = static_cast<int>(std::floor(std::max(0.0f, x)));
        const int over = static_cast<int>(std::floor(std::max(0.0f, y)));
        const Rect2Di rect(left, over, static_cast<int>(std::ceil(std::min(width, right))) - left,
                           static_cast<int>(std::ceil(std::min(height, bottom))) - over);
        if (rect.width > 0 && rect.height > 0) seen.push_back(rect);
    };
    // With the gap below it: the screen's edge is the easiest place to hit.
    see(ground.x, ground.y, ground.x + ground.width, height);
    for (UltraCanvasToolbar* group : Groups()) {
        const Span span = SpanOf(group);
        const float from = magnification.Place(span.from);
        group->SetBounds(Rect2Df(from, capped_ ? top : down, magnification.Place(span.to) - from,
                                 capped_ ? thickness : restTop_ + thickness));
        ItemMagnification its = magnification;
        its.pointer -= span.from;
        group->Magnify(its, true);
        if (!magnification.IsActive()) continue;
        for (const auto& item : group->GetItems()) {
            const Rect2Df bounds = item->GetBounds();
            if (bounds.y + down < top) see(from + bounds.x, bounds.y + down, from + bounds.x + bounds.width, top);
        }
    }
    if (own && !fullscreen_ && hidden_.target > 0.5f) {
        see(groundSpan_.from, height - kEdgeStrip, groundSpan_.to, height);
    }
    if (seen.empty()) seen.emplace_back(0, 0, 0, 0);   // nothing, not everything
    if (seen != seen_) {
        seen_ = std::move(seen);
        if (desktop_) desktop_->SetPopupInputRegion(*this, seen_);
    }
    ShowName();
}

bool UltraDesktopDock::Contains(const Point2Df& point) {
    return std::any_of(seen_.begin(), seen_.end(), [&point](const Rect2Di& r) {
        return point.x >= static_cast<float>(r.x) && point.x < static_cast<float>(r.x + r.width) &&
               point.y >= static_cast<float>(r.y) && point.y < static_cast<float>(r.y + r.height);
    });
}

bool UltraDesktopDock::OnEvent(const UCEvent& event) {
    if (event.button == UCMouseButton::Right && event.type == UCEventType::MouseDown) {
        menuPressed_ = true;
        return true;
    }
    if (event.button == UCMouseButton::Right && event.type == UCEventType::MouseUp && menuPressed_) {
        menuPressed_ = false;
        if (onMenu) onMenu(event.pointerWindow.x, event.pointerWindow.y);
        return true;
    }
    return UltraCanvasContainer::OnEvent(event);
}

// The name of the item under the pointer, over it.
void UltraDesktopDock::ShowName() {
    if (!name_) return;
    std::string name;
    Rect2Df over;
    if (settings_.names && pointerInside_ && !Held() && hidden_.target < 0.5f) {
        const Point2Df origin = GetPositionInWindow();
        const ItemMagnification magnification = Magnification();
        for (UltraCanvasToolbar* group : Groups()) {
            const Span span = SpanOf(group);
            if (pointerAt_ < magnification.Place(span.from) || pointerAt_ >= magnification.Place(span.to)) continue;
            for (const auto& item : group->GetItems()) {
                const Rect2Df bounds = item->GetBoundsInWindow();
                const float from = bounds.x - origin.x - spacing_ / 2.0f;
                if (pointerAt_ < from || pointerAt_ >= from + bounds.width + spacing_) continue;
                name = item->GetAccessibleName();
                over = Rect2Df(bounds.x - origin.x, bounds.y - origin.y, bounds.width, bounds.height);
            }
        }
    }
    if (name.empty()) {
        if (name_->IsVisible()) name_->SetVisible(false);
        return;
    }
    if (name != nameShown_) {
        nameShown_ = name;
        name_->SetText(name);
    }
    if (!name_->IsVisible()) name_->SetVisible(true);
    const Rect2Df bounds = name_->GetBounds();
    if (bounds.width <= 0) return;   // laid out with the next frame
    const float left = std::clamp(over.x + (over.width - bounds.width) / 2.0f, 2.0f,
                                  std::max(2.0f, GetWidth() - 2.0f - bounds.width));
    name_->SetBounds(Rect2Df(std::round(left), std::round(over.y - kNameGap - bounds.height), bounds.width,
                             bounds.height));
}

// The ground under an item the pointer is on, and under the active
// application's. Not behind grown icons: it would stand out of the dock.
void UltraDesktopDock::SetPlates(bool on) {
    plates_ = on;
    for (UltraCanvasToolbar* group : Groups()) {
        for (const auto& item : group->GetItems()) {
            auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
            if (!button) continue;
            ButtonStyle style = button->GetStyle();
            style.hoverColor = on ? look_.hover : Colors::Transparent;
            style.pressedColor = on ? look_.active : Colors::Transparent;
            button->SetStyle(style);
        }
    }
}

// ===== THE POINTER, THE WINDOWS =====

bool UltraDesktopDock::MenuOpen() const {
    return desktop_ && desktop_->GetActivePopupElement() != nullptr;
}

bool UltraDesktopDock::Held() const {
    return pressed_ || MenuOpen() || (staysOpen && staysOpen());
}

void UltraDesktopDock::OnPointer(const UCEvent& event) {
    if (!desktop_) return;
    bool inside = false;
    float close = 0.0f, at = pointerAt_;
    if (event.type != UCEventType::MouseLeave) {
        // (A leave is also the pointer going from one item to the next: the
        // move that follows it says so, before anything is decided.)
        const Point2Df origin = GetPositionInWindow();
        const float x = static_cast<float>(event.pointerWindow.x) - origin.x;
        const float y = static_cast<float>(event.pointerWindow.y) - origin.y;
        inside = Contains(Point2Df(x, y));
        if (event.type == UCEventType::MouseDown && inside) {
            pressed_ = true;
            // A menu follows, whose keys come to the desktop's window: the
            // dock's own never takes the focus from the program in use.
            if (event.button == UCMouseButton::Right) desktop_->RaiseAndFocus();
        }
        if (event.type == UCEventType::MouseUp) pressed_ = false;
        if (!MenuOpen()) {
            const float beside = std::max({0.0f, groundSpan_.from - x, x - groundSpan_.to});
            const float above = std::max(0.0f, restTop_ - y);
            const float reach = static_cast<float>(size_.button) * kNearItems;
            close = inside ? 1.0f : std::clamp(1.0f - std::hypot(beside, above) / reach, 0.0f, 1.0f);
            if (close > 0.0f) at = std::clamp(x, groundSpan_.from, groundSpan_.to);
        } else {
            close = pointerNear_;
        }
    }
    const bool changed = inside != pointerInside_ || close != pointerNear_ || at != pointerAt_;
    if (inside != pointerInside_) {
        pointerInside_ = inside;
        pointerSince_ = Clock::now();
    }
    pointerNear_ = close;
    pointerAt_ = at;
    if (changed || event.type == UCEventType::MouseUp) StartStepping();
}

void UltraDesktopDock::SetSurroundings(bool covered, bool fullscreenInFront) {
    covered_ = covered;
    fullscreen_ = fullscreenInFront;
    // And what was open beside the dock may have closed since.
    if (Decide() || grown_.Moving() || settled_.Moving() || hidden_.Moving()) StartStepping();
    else ShowName();
}

bool UltraDesktopDock::Decide() {
    const auto now = Clock::now();
    const bool held = Held();
    const bool own = HasOwnWindow();   // else it lies under every window: no getting out of their way
    bool waits = false;

    settled_.target = own && covered_ && settings_.show == "always" ? 1.0f : 0.0f;

    const bool hides = own && (settings_.show == "hide" || (settings_.show == "dodge" && covered_));
    if (own && fullscreen_) {
        hidden_.target = 1.0f;
    } else if (!hides) {
        hidden_.target = 0.0f;
    } else if (pointerInside_) {
        if (hidden_.target > 0.5f) {
            if (now - pointerSince_ >= kCallAfter) hidden_.target = 0.0f;
            else waits = true;
        }
    } else if (hidden_.target < 0.5f && !held) {
        if (now - pointerSince_ >= kHideAfter) hidden_.target = 1.0f;
        else waits = true;
    }

    if (hidden_.target > 0.5f || capped_ || settings_.magnify <= 100) grown_.target = 0.0f;
    else if (pointerInside_ || !held) grown_.target = pointerNear_;   // else as it was when that opened
    return waits;
}

void UltraDesktopDock::Step() {
    const auto now = Clock::now();
    const float seconds = std::min(0.1f, std::chrono::duration<float>(now - lastStep_).count());
    lastStep_ = now;
    auto* app = UltraCanvasApplication::GetInstance();
    const bool still = app && app->GetHostAppearance().reduceMotion;
    const bool waits = Decide();
    grown_.Step(seconds, still ? 0.0f : kGrowSeconds);
    settled_.Step(seconds, still ? 0.0f : kSettleSeconds);
    hidden_.Step(seconds, still ? 0.0f : kHideSeconds);
    const bool plates = grown_.now <= 0.0f && grown_.target <= 0.0f;
    if (plates != plates_) SetPlates(plates);
    Place();
    if (!waits && !grown_.Moving() && !settled_.Moving() && !hidden_.Moving()) StopStepping();
}

void UltraDesktopDock::StartStepping() {
    if (timer_ != 0) return;
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    lastStep_ = Clock::now();
    timer_ = app->StartTimer(kStepMs, true, [this](TimerId) { Step(); });
}

void UltraDesktopDock::StopStepping() {
    if (timer_ == 0) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
    timer_ = 0;
}

} // namespace UltraDesktop

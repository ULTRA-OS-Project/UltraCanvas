// Apps/UltraDesktop/ui/UltraDesktopDock.cpp
// The dock of the "dock" layout. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopDock.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTheme.h"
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
// The least of an item, where there are many (Fit)
constexpr int   kLeastSpacing  = 2;
constexpr int   kLeastFrame    = 4;      // the button beyond its icon
constexpr int   kLeastIcon     = 16;
// How far the icons beside the pointer grow with it, and from how far above
// the dock a pointer on the wallpaper has them begin to, in items.
constexpr float kReachItems    = 2.6f;
constexpr float kNearItems     = 1.2f;

constexpr float kGrowSeconds   = 0.12f;
constexpr float kSettleSeconds = 0.20f;

float Between(float from, float to, float part) {
    return from + (to - from) * part;
}

void PutAt(UltraCanvasUIElement& element, float x, float y, float width, float height) {
    element.SetElementAbsolutePosition(Point2Df(x, y));
    element.SetElementSize(Size2Df(width, height));
}

} // namespace

// ===== WHAT IS ON IT =====

void UltraDesktopDock::Fill(const DockSettings& settings, const Look& look, float spacing,
                            const std::shared_ptr<UltraCanvasToolbar>& apps,
                            const std::shared_ptr<UltraCanvasToolbar>& running,
                            const std::shared_ptr<UltraCanvasToolbar>& pinned) {
    settings_ = settings;
    size_ = settings.Measures();
    look_ = look;
    show_ = settings.show;
    full_ = {size_.icon, size_.button, static_cast<int>(spacing)};
    item_ = full_;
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
    name_->SetBorders(1, look.line, ThemeRadius::Surface);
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
    OpenAt(desktop, Rect2Df(0.0f, static_cast<float>(height - high), static_cast<float>(width), static_cast<float>(high)));
    Fit();
}

// ===== AT REST =====

bool UltraDesktopDock::SizeItems() {
    bool changed = false;
    for (UltraCanvasToolbar* group : Groups()) {
        bool resized = false;
        // Every item, not only on a change: one just added comes in the
        // setting's size.
        for (const auto& item : group->GetItems()) {
            auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
            if (!button) continue;
            const Size2Df size = button->GetOriginalSize();   // as set, not as last laid out
            if (static_cast<int>(size.width) == item_.button && static_cast<int>(size.height) == item_.button) continue;
            button->SetElementSize(Size2Df(static_cast<float>(item_.button), static_cast<float>(item_.button)));
            button->SetIconSize(item_.icon, item_.icon);
            resized = true;
        }
        if (resized) group->InvalidateLayout();
        changed = changed || resized;
    }
    return changed;
}

void UltraDesktopDock::Fit() {
    if (!desktop_ || !apps_ || !running_ || !pinned_ || desktopWidth_ <= 0) return;
    const float width = static_cast<float>(desktopWidth_);
    const float pad = static_cast<float>(size_.pad);
    const auto items = [](const UltraCanvasToolbar& group, const ItemSize& item) {
        const int count = group.GetItemCount();
        return count > 0 ? static_cast<float>(count * item.button + (count - 1) * item.spacing) : 0.0f;
    };
    // [pad|Applications] wave [pad|running|pad] wave [pins|pad], each wave
    // tucked `reach` over the button beside it, up to its icon.
    const auto tuck = [](const ItemSize& item) { return static_cast<float>(item.button - item.icon) / 2.0f - kWaveGap; };
    const float wave = waveIn_->GetLength();
    // All of it but the running applications.
    const auto ends = [&](const ItemSize& item) {
        return items(*apps_, item) + items(*pinned_, item) + 2.0f * pad + 2.0f * (wave - tuck(item));
    };
    const float room = width - 2.0f * kSideMargin;
    // The size of the items: the setting's, or the first that fits on the way
    // down - also while the pointer makes some grow, or the ends would be
    // pushed off the screen. First they stand closer together, then the
    // ground around the icon goes, the icon's own size last.
    ItemSize item = full_;
    const auto fits = [&](const ItemSize& its) {
        return ends(its) + 2.0f * pad + items(*running_, its) + FullMagnification(its).LengthAdded() <= room;
    };
    while (!fits(item)) {
        if (item.spacing > kLeastSpacing) --item.spacing;
        else if (item.button > item.icon + kLeastFrame) --item.button;
        else if (item.icon > kLeastIcon) --item.icon, --item.button;
        else break;
    }
    const bool resized = !(item == item_);
    item_ = item;
    if (resized) {
        for (UltraCanvasToolbar* group : Groups()) group->layout.SetFlexGap(static_cast<float>(item.spacing));
    }
    const bool sized = SizeItems();
    const float reach = tuck(item);
    const float apps = pad + items(*apps_, item);
    const float pinned = items(*pinned_, item) + pad;
    float running = 2.0f * pad + items(*running_, item);
    const float most = room - ends(item);
    const bool capped = running > most;
    if (capped) running = std::max(most, static_cast<float>(item.button));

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
    if (fitted_ && !resized && !sized && capped == capped_ && ground == groundSpan_ && appsSpan == appsSpan_ &&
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
    // Smaller items stand in the middle of the dock's height, which stays.
    const float beside = std::floor((thickness - static_cast<float>(item.button)) / 2.0f);
    for (UltraCanvasToolbar* group : Groups()) {
        const Span span = SpanOf(group);
        const float before = group == pinned_.get() ? 0.0f : pad;
        const float after = group == apps_.get() ? 0.0f : pad;
        if (capped_) {
            group->SetPadding(beside, after, beside, before);
            lie(*group, span);
        } else {
            group->SetPadding(restTop_ + thickness - beside - static_cast<float>(item.button), after, beside, before);
            PutAt(*group, span.from, 0, span.Length(), restTop_ + thickness);
        }
    }
    if (!plates_) SetPlates(false);   // the item that joined
    InvalidateLayout();
    RequestRedraw();
}

Rect2Df UltraDesktopDock::PlaceInSight() const {
    const float thickness = static_cast<float>(size_.Thickness());
    return Rect2Df(groundSpan_.from, static_cast<float>(desktopHeight_ - size_.gap) - thickness,
                   groundSpan_.Length(), thickness);
}

// ===== NOW =====

// Under the pointer an icon is as large as ever, however small it is at
// rest: that is what it grows for.
ItemMagnification UltraDesktopDock::FullMagnification(const ItemSize& item) const {
    ItemMagnification magnification;
    magnification.scale = static_cast<float>(settings_.magnify) / 100.0f;
    if (magnification.scale > 1.0f) {
        magnification.scale *= static_cast<float>(full_.icon) / static_cast<float>(std::max(1, item.icon));
    }
    magnification.radius = static_cast<float>(item.button) * kReachItems;
    return magnification;
}

ItemMagnification UltraDesktopDock::Magnification() const {
    ItemMagnification magnification = FullMagnification(item_);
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
    // A dock that hides lies on the edge without a gap there (SeenOnly).
    const bool seenOnly = SeenOnly();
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
    // With the gap below it: the screen's edge is the easiest place to hit.
    AddSeen(seen, ground.x, ground.y, ground.x + ground.width, height);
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
            if (bounds.y + down < top) AddSeen(seen, from + bounds.x, bounds.y + down, from + bounds.x + bounds.width, top);
        }
    }
    if (HasOwnWindow() && !fullscreen_ && IsHidden()) {
        AddSeen(seen, groundSpan_.from, height - kEdgeStrip, groundSpan_.to, height);
    }
    TakePointerIn(std::move(seen));
    ShowName();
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
                const float gap = static_cast<float>(item_.spacing);
                const float from = bounds.x - origin.x - gap / 2.0f;
                if (pointerAt_ < from || pointerAt_ >= from + bounds.width + gap) continue;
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
        const Color ground = group == running_.get() ? look_.inset : look_.bar;
        for (const auto& item : group->GetItems()) {
            auto button = std::dynamic_pointer_cast<UltraCanvasButton>(item);
            if (!button) continue;
            // What is drawn in the dock's ink - its own symbols, a letter -
            // rises with the dock's ground under it, or it would stand on
            // the wallpaper, which can be as dark.
            ButtonStyle style = button->GetStyle();
            const Color grown = button->HasIcon() && !style.useIconAsMask ? Colors::Transparent : ground;
            style.normalColor = on ? Colors::Transparent : grown;
            style.hoverColor = on ? look_.hover : grown;
            style.pressedColor = on ? look_.active : grown;
            button->SetStyle(style);
        }
    }
}

// ===== THE POINTER, THE WINDOWS =====

bool UltraDesktopDock::FollowPointer(const Point2Df* at, bool over) {
    float close = 0.0f, along = pointerAt_;
    if (at && MenuOpen()) {
        close = pointerNear_;
    } else if (at) {
        const float beside = std::max({0.0f, groundSpan_.from - at->x, at->x - groundSpan_.to});
        const float above = std::max(0.0f, restTop_ - at->y);
        const float reach = static_cast<float>(size_.button) * kNearItems;
        close = over ? 1.0f : std::clamp(1.0f - std::hypot(beside, above) / reach, 0.0f, 1.0f);
        if (close > 0.0f) along = std::clamp(at->x, groundSpan_.from, groundSpan_.to);
    }
    const bool changed = close != pointerNear_ || along != pointerAt_;
    pointerNear_ = close;
    pointerAt_ = along;
    return changed;
}

bool UltraDesktopDock::Decide() {
    const bool waits = UltraDesktopEdgeBar::Decide();
    settled_.target = HasOwnWindow() && covered_ && show_ == "always" ? 1.0f : 0.0f;
    if (IsHidden() || capped_ || settings_.magnify <= 100) grown_.target = 0.0f;
    else if (pointerInside_ || !Held()) grown_.target = pointerNear_;   // else as it was when that opened
    return waits;
}

void UltraDesktopDock::Animate(float seconds, bool still) {
    UltraDesktopEdgeBar::Animate(seconds, still);
    grown_.Step(seconds, still ? 0.0f : kGrowSeconds);
    settled_.Step(seconds, still ? 0.0f : kSettleSeconds);
    const bool plates = grown_.now <= 0.0f && grown_.target <= 0.0f;
    if (plates != plates_) SetPlates(plates);
}

} // namespace UltraDesktop

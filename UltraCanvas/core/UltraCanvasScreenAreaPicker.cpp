// core/UltraCanvasScreenAreaPicker.cpp
// See the header.
// Version: 1.6.1 - Space with Ctrl, Alt or Super is a shortcut (the next keyboard layout), not a choice
// Version: 1.6.0 - the hint centred on the pointer's monitor or under the caller's bar
//                  (SetHintCentre); the glass in a corner of the pointer's monitor
// Version: 1.5.0 - a drag stays on the monitor it began on (the rectangle stops at its edges);
//                  the size label keeps to that monitor and goes over the rectangle near its
//                  bottom - it went by the whole desktop's height, under a shorter monitor's foot
// Version: 1.4.0 - SetScreenMarks: a monitor's number drawn large in its middle
// Version: 1.3.1 - SetCoveredArea; the glass in the very corner, giving way to what covers it
// Version: 1.3.0 - the mouse pointer magnification glass: the capture's pixels around the
//                  pointer four times enlarged in a corner, UltraPaint's glass
// Version: 1.2.2 - X11, Windows: the window is the capture's size at a display scale above 1
//                  too. SetWindowSize takes logical pixels and was handed the capture's
//                  physical ones: at 150 % the frozen screen was shown one and a half times
//                  too large, running off the screen, and a drag chose other pixels than it showed.
//                  The frozen picture is laid out in logical pixels on every platform (the
//                  capture's over the scale; it was given the capture's pixel count)
// Version: 1.2.1 - macOS: placed and scaled from the capture's own scale
//                  (DesktopScreenImage::scale), on the display the capture shows
// Version: 1.2.0 - GetPlacement
// Version: 1.1.0 - the window kept above every other (alwaysOnTop); Escape and Enter held for the
//                  whole desktop while it is open (Windows, X11)
// Version: 1.0.0 - from UltraSnip's overlay 0.4.0 and its capture helpers;
//                  on macOS placed in points, above the menu bar (WindowType::Overlay)
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasScreenAreaPicker.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

// ===== THE ARITHMETIC =====

namespace ScreenArea {

Rect2Di RectBetween(const Point2Di& a, const Point2Di& b) {
    const int left = std::min(a.x, b.x);
    const int top = std::min(a.y, b.y);
    const int right = std::max(a.x, b.x);
    const int bottom = std::max(a.y, b.y);
    return Rect2Di(left, top, right - left + 1, bottom - top + 1);
}

Rect2Di ClipRect(const Rect2Di& rect, const Rect2Di& bounds) {
    const int left = std::max(rect.x, bounds.x);
    const int top = std::max(rect.y, bounds.y);
    const int right = std::min(rect.x + rect.width, bounds.x + bounds.width);
    const int bottom = std::min(rect.y + rect.height, bounds.y + bounds.height);
    if (right <= left || bottom <= top) return Rect2Di(left, top, 0, 0);
    return Rect2Di(left, top, right - left, bottom - top);
}

bool CropToRgba(const DesktopScreenImage& shot, const Rect2Di& area, ClipboardDib::RgbaImage& out, Rect2Di* taken) {
    out = ClipboardDib::RgbaImage();
    if (!shot.IsValid()) return false;
    const Rect2Di inside = ClipRect(area, Rect2Di(shot.x, shot.y, shot.width, shot.height));
    if (inside.width <= 0 || inside.height <= 0) return false;
    out.width = inside.width;
    out.height = inside.height;
    out.pixels.resize(static_cast<size_t>(inside.width) * inside.height * 4);
    for (int row = 0; row < inside.height; ++row) {
        const uint8_t* src = shot.pixels.data() +
                             static_cast<size_t>(inside.y - shot.y + row) * static_cast<size_t>(shot.stride) +
                             static_cast<size_t>(inside.x - shot.x) * 4;
        uint8_t* dst = out.pixels.data() + static_cast<size_t>(row) * inside.width * 4;
        for (int col = 0; col < inside.width; ++col, src += 4, dst += 4) {
            dst[0] = src[2];    // the capture is B G R x
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;
        }
    }
    if (taken) *taken = inside;
    return true;
}

int ScreenIndexAt(const std::vector<Rect2Di>& screens, const Point2Di& point) {
    int nearest = -1;
    long long nearestDistance = 0;
    for (size_t i = 0; i < screens.size(); ++i) {
        const Rect2Di& r = screens[i];
        if (r.width <= 0 || r.height <= 0) continue;
        const long long dx = std::max({r.x - point.x, 0, point.x - (r.x + r.width - 1)});
        const long long dy = std::max({r.y - point.y, 0, point.y - (r.y + r.height - 1)});
        const long long distance = dx * dx + dy * dy;
        if (distance == 0) return static_cast<int>(i);
        if (nearest < 0 || distance < nearestDistance) {
            nearest = static_cast<int>(i);
            nearestDistance = distance;
        }
    }
    return nearest;
}

Point2Di KeepInRect(const Point2Di& point, const Rect2Di& rect) {
    if (rect.width <= 0 || rect.height <= 0) return point;
    return Point2Di(std::clamp(point.x, rect.x, rect.x + rect.width - 1),
                    std::clamp(point.y, rect.y, rect.y + rect.height - 1));
}

Rect2Df PlaceSizeLabel(const Rect2Df& hole, float width, float height, const Rect2Df& screen, float gap) {
    const float screenRight = screen.x + screen.width, screenBottom = screen.y + screen.height;
    float x = hole.x + hole.width / 2 - width / 2;
    x = std::clamp(x, screen.x + gap, std::max(screen.x + gap, screenRight - width - gap));
    float y = hole.y + hole.height + gap;                     // under the rectangle
    if (y + height + gap > screenBottom) {
        y = hole.y - gap - height;                            // over it
        if (y < screen.y + gap) y = hole.y + hole.height - gap - height;   // inside, at its foot
    }
    y = std::clamp(y, screen.y + gap, std::max(screen.y + gap, screenBottom - height - gap));
    return Rect2Df(x, y, width, height);
}

int TopmostWindowAt(const std::vector<ScreenAreaWindow>& windows, const Point2Di& point) {
    for (int i = static_cast<int>(windows.size()) - 1; i >= 0; --i) {
        const Rect2Di& r = windows[static_cast<size_t>(i)].bounds;
        if (r.width <= 0 || r.height <= 0) continue;
        if (point.x >= r.x && point.x < r.x + r.width && point.y >= r.y && point.y < r.y + r.height) return i;
    }
    return -1;
}

std::vector<ScreenAreaWindow> ListPickableWindows() {
    std::vector<ScreenAreaWindow> windows;
    for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
        if (w.minimized || w.skipTaskbar) continue;
        ScreenAreaWindow b;
        if (!UltraCanvasDesktopShell::GetWindowBounds(w.id, b.bounds.x, b.bounds.y, b.bounds.width, b.bounds.height))
            continue;
        b.id = w.id;
        b.title = w.title;
        windows.push_back(b);
    }
    return windows;
}

} // namespace ScreenArea

namespace {
const Color kDim(0, 0, 0, 110);
// Window mode: the desktop darker still, so the window under the pointer -
// in its own colours, untinted - is plainly the one a click takes
const Color kWindowDim(0, 0, 0, 170);
const Color kFrame(255, 255, 255, 255);
const Color kFrameShadow(0, 0, 0, 160);
const Color kCrosshair(255, 255, 255, 150);
const Color kWindowFrame(80, 160, 255, 255);
const Color kPillBackground(20, 20, 20, 210);
const Color kPillText(255, 255, 255, 255);
constexpr float kPillPadX = 10.0f;
constexpr float kPillPadY = 5.0f;
constexpr float kPillRadius = 6.0f;
// Between the size label and the rectangle, and the label and a monitor's edge
constexpr float kSizeLabelGap = 6.0f;
// A screen mark: white on a dark rounded square, its size from the monitor's
const Color kMarkBackground(20, 20, 20, 190);
const Color kMarkText(255, 255, 255, 255);
const Color kMarkBorder(255, 255, 255, 140);

// The magnification glass, as UltraPaint draws its own: a dark square with
// a light hairline around it, a pixel of the dark between the line and the
// picture; how far it keeps from the screen's edges, and how near the
// pointer may come before it moves to another corner
const Color kGlassBackground(40, 40, 44, 255);
const Color kGlassBorder(255, 255, 255, 200);
constexpr float kGlassInset = 2.0f;            // the line and the dark beside it
constexpr float kGlassMargin = 12.0f;
constexpr float kGlassAvoidDistance = 48.0f;
constexpr double kGlassCrosshairGap = 8.0;     // from the pointer's pixel to where a line starts
} // namespace

// ===== THE MARQUEE =====

UltraCanvasScreenAreaSelection::UltraCanvasScreenAreaSelection(const std::string& identifier)
    : UltraCanvasUIElement(identifier, 0, 0, 0, 0) {}

int UltraCanvasScreenAreaSelection::WindowUnder(const Point2Di& point) const {
    for (int i = static_cast<int>(windows_.size()) - 1; i >= 0; --i) {
        const Rect2Df& r = windows_[static_cast<size_t>(i)].bounds;
        if (r.width <= 0 || r.height <= 0) continue;
        if (point.x >= r.x && point.x < r.x + r.width && point.y >= r.y && point.y < r.y + r.height) return i;
    }
    return -1;
}

bool UltraCanvasScreenAreaSelection::Finish(const Rect2Df& rect) {
    if (done_ || rect.width <= 0 || rect.height <= 0) return false;
    done_ = true;
    if (onSelected) onSelected(rect);
    return true;
}

void UltraCanvasScreenAreaSelection::SelectCurrent() {
    if (done_) return;
    if (dragging_) {
        const Rect2Di r = ScreenArea::RectBetween(anchor_, current_);
        Finish(Rect2Df(r));
        return;
    }
    if (mode_ == ScreenAreaMode::Window && hoverWindow_ >= 0) {
        Finish(windows_[static_cast<size_t>(hoverWindow_)].bounds);
        return;
    }
    Finish(Rect2Df(0, 0, GetWidth(), GetHeight()));
}

void UltraCanvasScreenAreaSelection::SetMode(ScreenAreaMode mode) {
    mode_ = mode;
    hoverWindow_ = mode_ == ScreenAreaMode::Window && pointerKnown_ && !dragging_ ? WindowUnder(current_) : -1;
    RequestRedraw();
}

void UltraCanvasScreenAreaSelection::SetPointer(const Point2Di& point) {
    if (done_ || dragging_ || pointerKnown_) return;   // a real movement already said where it is
    pointerKnown_ = true;
    current_ = point;
    if (mode_ == ScreenAreaMode::Window) hoverWindow_ = WindowUnder(current_);
    KeepMagnifierClear();
    RequestRedraw();
}

// ===== THE MAGNIFICATION GLASS =====

void UltraCanvasScreenAreaSelection::SetMagnifier(bool enabled, int factor, int size) {
    magnifierEnabled_ = enabled;
    magnifierFactor_ = std::clamp(factor, ScreenArea::kMinMagnifierFactor, ScreenArea::kMaxMagnifierFactor);
    magnifierSize_ = std::clamp(size, ScreenArea::kMinMagnifierSize, ScreenArea::kMaxMagnifierSize);
    KeepMagnifierClear();
    RequestRedraw();
}

bool UltraCanvasScreenAreaSelection::ShowsMagnifier() const {
    if (!magnifierEnabled_ || !picture_ || done_) return false;
    // Where an area is placed to the pixel: a rectangle, and a drag in
    // Window mode. A window is taken with a click anywhere on it.
    return dragging_ || (pointerKnown_ && mode_ == ScreenAreaMode::Rectangle);
}

void UltraCanvasScreenAreaSelection::SetCoveredArea(const Rect2Df& area) {
    covered_ = area;
    KeepMagnifierClear();
    RequestRedraw();
}

Rect2Df UltraCanvasScreenAreaSelection::MagnifierRectForCorner(int corner) const {
    // A corner of the monitor the pointer (or the drag) is on - not of the
    // whole desktop, whose corner may be on another monitor or on none
    const Rect2Di screen = ActiveScreen();
    const float sx = static_cast<float>(screen.x), sy = static_cast<float>(screen.y);
    const float w = static_cast<float>(screen.width), h = static_cast<float>(screen.height);
    // A screen smaller than the glass and its margins gets a smaller glass
    const float room = std::min(w, h) - 2 * kGlassMargin;
    const float size = std::max(0.0f, std::min(static_cast<float>(magnifierSize_), room));
    const float x = sx + ((corner % 2 == 0) ? kGlassMargin : w - size - kGlassMargin);
    float y = sy + ((corner < 2) ? kGlassMargin : h - size - kGlassMargin);
    // Under what the caller keeps over the picker (a bar), margin and all:
    // below it in a top corner, above it in a bottom one - as far as the
    // screen has room for that
    if (covered_.width > 0 && covered_.height > 0 &&
        x - kGlassMargin < covered_.x + covered_.width && x + size + kGlassMargin > covered_.x &&
        y - kGlassMargin < covered_.y + covered_.height && y + size + kGlassMargin > covered_.y) {
        const float clear = (corner < 2) ? covered_.y + covered_.height + kGlassMargin
                                         : covered_.y - size - kGlassMargin;
        y = std::clamp(clear, sy + kGlassMargin, std::max(sy + kGlassMargin, sy + h - size - kGlassMargin));
    }
    return Rect2Df(x, y, size, size);
}

// Out of the pointer's way: when it comes within reach of the glass, the
// glass moves to the corner farthest from it
void UltraCanvasScreenAreaSelection::KeepMagnifierClear() {
    if (!ShowsMagnifier()) return;
    const Point2Df p(static_cast<float>(current_.x), static_cast<float>(current_.y));
    auto distance = [&p](const Rect2Df& r) {
        const float dx = std::max({r.x - p.x, 0.0f, p.x - (r.x + r.width)});
        const float dy = std::max({r.y - p.y, 0.0f, p.y - (r.y + r.height)});
        return std::sqrt(dx * dx + dy * dy);
    };
    if (distance(MagnifierRectForCorner(magnifierCorner_)) >= kGlassAvoidDistance) return;
    int best = magnifierCorner_;
    float bestDistance = -1.0f;
    for (int c = 0; c < 4; ++c) {
        const float d = distance(MagnifierRectForCorner(c));
        if (d > bestDistance) {
            bestDistance = d;
            best = c;
        }
    }
    magnifierCorner_ = best;
}

void UltraCanvasScreenAreaSelection::DrawMagnifier(IRenderContext* ctx, const Rect2Df& hole) {
    const Rect2Df frame = MagnifierRectForCorner(magnifierCorner_);
    if (frame.width <= 2 * kGlassInset + 8) return;
    const int pictureWidth = picture_->GetWidth(), pictureHeight = picture_->GetHeight();
    if (pictureWidth <= 0 || pictureHeight <= 0 || scale_ <= 0.0f) return;

    ctx->SetFillPaint(kGlassBackground);
    ctx->FillRectangle(Rect2Dd(frame.x, frame.y, frame.width, frame.height));

    const Rect2Dd inner(frame.x + kGlassInset, frame.y + kGlassInset, frame.width - 2 * kGlassInset,
                        frame.height - 2 * kGlassInset);
    const double cx = inner.x + inner.width / 2, cy = inner.y + inner.height / 2;
    // The pointer's own pixel of the capture, by its centre: what lies at
    // the centre of the glass
    const double px = std::clamp(std::floor(current_.x * static_cast<double>(scale_)), 0.0, pictureWidth - 1.0) + 0.5;
    const double py = std::clamp(std::floor(current_.y * static_cast<double>(scale_)), 0.0, pictureHeight - 1.0) + 0.5;
    // Logical pixels a capture pixel takes in the glass: the factor on top
    // of the screen's own size, where a capture pixel is a physical one
    const double zoom = magnifierFactor_ / static_cast<double>(scale_);

    ctx->PushState();
    ctx->ClipRect(inner);
    // The capture at its own pixels - at a display scale of 1 the pixmap
    // the picture beneath is drawn from, no second copy
    if (auto pixmap = picture_->GetPixmap(pictureWidth, pictureHeight, ImageFitMode::Fill, 1.0f)) {
        // The pixels of the capture the glass reaches, whole ones; past the
        // screen's edge the glass stays dark
        const double reachX = inner.width / 2 / zoom, reachY = inner.height / 2 / zoom;
        const double left = std::max(0.0, std::floor(px - reachX));
        const double top = std::max(0.0, std::floor(py - reachY));
        const double right = std::min(static_cast<double>(pixmap->GetWidth()), std::ceil(px + reachX));
        const double bottom = std::min(static_cast<double>(pixmap->GetHeight()), std::ceil(py + reachY));
        if (right > left && bottom > top) {
            // Nearest-neighbour: a pixel reads as a pixel
            const bool smooth = ctx->GetImageSmoothing();
            ctx->SetImageSmoothing(false);
            ctx->DrawPartOfPixmap(*pixmap, Rect2Dd(left, top, right - left, bottom - top),
                                  Rect2Dd(cx + (left - px) * zoom, cy + (top - py) * zoom, (right - left) * zoom,
                                          (bottom - top) * zoom));
            ctx->SetImageSmoothing(smooth);
        }
    }

    // The rectangle being dragged, magnified along with the pixels: its
    // edges lie between the pixels it takes and the ones it leaves
    if (hole.width > 0 && hole.height > 0) {
        const Rect2Dd band(cx + (hole.x * scale_ - px) * zoom, cy + (hole.y * scale_ - py) * zoom,
                           hole.width * scale_ * zoom, hole.height * scale_ * zoom);
        ctx->SetStrokeWidth(3.0);
        ctx->SetStrokePaint(kFrameShadow);
        ctx->DrawRectangle(Rect2Dd(band.x - 1, band.y - 1, band.width + 2, band.height + 2));
        ctx->SetStrokeWidth(1.5);
        ctx->SetStrokePaint(kFrame);
        ctx->DrawRectangle(band);
    }

    // The crosshair on the pointer's pixel: along the diagonals, from a gap
    // around the pixel outwards. A translucent light line under a
    // translucent dark one reads on dark and on light pixels alike.
    const double d = std::sqrt(0.5);
    const double reach = std::max(inner.width, inner.height);
    ctx->SetLineDash(UCDashPattern());
    for (int pass = 0; pass < 2; ++pass) {
        ctx->SetStrokeWidth(pass == 0 ? 3.0 : 1.0);
        ctx->SetStrokePaint(pass == 0 ? Color(255, 255, 255, 96) : Color(0, 0, 0, 128));
        ctx->ClearPath();
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                ctx->MoveTo(cx + sx * kGlassCrosshairGap * d, cy + sy * kGlassCrosshairGap * d);
                ctx->LineTo(cx + sx * reach * d, cy + sy * reach * d);
            }
        }
        ctx->Stroke();
    }
    ctx->PopState();

    ctx->SetStrokeWidth(1.0);
    ctx->SetStrokePaint(kGlassBorder);
    ctx->DrawRectangle(Rect2Dd(frame.x + 0.5, frame.y + 0.5, frame.width - 1, frame.height - 1));
}

bool UltraCanvasScreenAreaSelection::OnEvent(const UCEvent& event) {
    if (done_) return false;
    switch (event.type) {
        case UCEventType::MouseDown:
            if (event.button == UCMouseButton::Right) {
                done_ = true;
                if (onCancelled) onCancelled();
                return true;
            }
            if (event.button != UCMouseButton::Left) return false;
            dragging_ = true;
            anchor_ = current_ = event.pointer;
            // The monitor the drag begins on is the one it stays on
            dragScreen_ = ScreenRectAt(anchor_);
            anchor_ = current_ = ScreenArea::KeepInRect(anchor_, dragScreen_);
            KeepMagnifierClear();
            RequestRedraw();
            return true;
        case UCEventType::MouseEnter:   // the overlay opens under the pointer: light its window at once
        case UCEventType::MouseMove:
            pointerKnown_ = true;
            current_ = dragging_ ? ScreenArea::KeepInRect(event.pointer, dragScreen_) : event.pointer;
            if (mode_ == ScreenAreaMode::Window && !dragging_) hoverWindow_ = WindowUnder(current_);
            KeepMagnifierClear();
            RequestRedraw();
            return true;
        case UCEventType::MouseLeave:
            pointerKnown_ = false;
            if (!dragging_) hoverWindow_ = -1;
            RequestRedraw();
            return true;
        case UCEventType::MouseUp: {
            if (event.button != UCMouseButton::Left || !dragging_) return false;
            dragging_ = false;
            current_ = ScreenArea::KeepInRect(event.pointer, dragScreen_);
            const Rect2Di r = ScreenArea::RectBetween(anchor_, current_);
            // A click (no drag to speak of): the window under it in Window
            // mode, nothing in Rectangle mode
            if (r.width < 4 && r.height < 4) {
                if (mode_ == ScreenAreaMode::Window) {
                    const int under = WindowUnder(current_);
                    if (under >= 0) Finish(windows_[static_cast<size_t>(under)].bounds);
                }
                RequestRedraw();
                return true;
            }
            Finish(Rect2Df(r));
            return true;
        }
        default:
            return false;
    }
}

void UltraCanvasScreenAreaSelection::DrawDim(IRenderContext* ctx, const Rect2Df& hole) {
    const float w = GetWidth(), h = GetHeight();
    ctx->SetFillPaint(mode_ == ScreenAreaMode::Window ? kWindowDim : kDim);
    if (hole.width <= 0 || hole.height <= 0) {
        ctx->FillRectangle(Rect2Dd(0, 0, w, h));
        return;
    }
    const float left = std::max(0.0f, hole.x), top = std::max(0.0f, hole.y);
    const float right = std::min(w, hole.x + hole.width), bottom = std::min(h, hole.y + hole.height);
    if (top > 0) ctx->FillRectangle(Rect2Dd(0, 0, w, top));
    if (bottom < h) ctx->FillRectangle(Rect2Dd(0, bottom, w, h - bottom));
    if (left > 0) ctx->FillRectangle(Rect2Dd(0, top, left, bottom - top));
    if (right < w) ctx->FillRectangle(Rect2Dd(right, top, w - right, bottom - top));
}

void UltraCanvasScreenAreaSelection::DrawPill(IRenderContext* ctx, const std::string& text, float centreX, float y,
                                         bool below, const Rect2Df& area) {
    const Rect2Df within = area.width > 0 && area.height > 0 ? area : Rect2Df(0, 0, GetWidth(), GetHeight());
    ctx->SetFontSize(13.0);
    const Point2Di size = ctx->GetTextDimension(text);
    const float pw = size.x + 2 * kPillPadX, ph = size.y + 2 * kPillPadY;
    float px = centreX - pw / 2;
    px = std::clamp(px, within.x + 4, std::max(within.x + 4, within.x + within.width - pw - 4));
    float py = below ? y : y - ph;
    py = std::clamp(py, within.y + 4, std::max(within.y + 4, within.y + within.height - ph - 4));
    ctx->SetFillPaint(kPillBackground);
    ctx->FillRoundedRectangle(Rect2Dd(px, py, pw, ph), kPillRadius);
    ctx->SetTextPaint(kPillText);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->DrawTextInRect(text, Rect2Dd(px, py, pw, ph));
}

Rect2Di UltraCanvasScreenAreaSelection::ActiveScreen() const {
    return dragging_ ? dragScreen_ : ScreenRectAt(current_);
}

Rect2Di UltraCanvasScreenAreaSelection::ScreenRectAt(const Point2Di& point) const {
    const int index = ScreenArea::ScreenIndexAt(screens_, point);
    if (index >= 0) return screens_[static_cast<size_t>(index)];
    return Rect2Di(0, 0, static_cast<int>(std::ceil(GetWidth())), static_cast<int>(std::ceil(GetHeight())));
}

void UltraCanvasScreenAreaSelection::DrawSizeLabel(IRenderContext* ctx, const std::string& text, const Rect2Df& hole,
                                                   const Rect2Df& screen) {
    ctx->SetFontSize(13.0);
    const Point2Di size = ctx->GetTextDimension(text);
    const float pw = size.x + 2 * kPillPadX, ph = size.y + 2 * kPillPadY;
    // Not wider than the monitor: a long window title is cut by the pill
    const Rect2Df pill = ScreenArea::PlaceSizeLabel(hole, std::min(pw, std::max(1.0f, screen.width - 2 * kSizeLabelGap)),
                                                    ph, screen, kSizeLabelGap);
    ctx->SetFillPaint(kPillBackground);
    ctx->FillRoundedRectangle(Rect2Dd(pill.x, pill.y, pill.width, pill.height), kPillRadius);
    ctx->SetTextPaint(kPillText);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->DrawTextInRect(text, Rect2Dd(pill.x, pill.y, pill.width, pill.height));
}

void UltraCanvasScreenAreaSelection::DrawMarks(IRenderContext* ctx) {
    for (const Mark& mark : marks_) {
        if (mark.text.empty() || mark.bounds.width <= 0 || mark.bounds.height <= 0) continue;
        // A fifth of the monitor's shorter side, as display settings show it
        const float fontSize = std::clamp(std::min(mark.bounds.width, mark.bounds.height) * 0.2f, 32.0f, 160.0f);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetFontSize(fontSize);
        const Point2Di size = ctx->GetTextDimension(mark.text);
        const float side = std::max(static_cast<float>(size.y), static_cast<float>(size.x)) + fontSize * 0.8f;
        const float bw = std::max(side, size.x + fontSize * 0.8f), bh = side;
        const float bx = mark.bounds.x + (mark.bounds.width - bw) / 2;
        const float by = mark.bounds.y + (mark.bounds.height - bh) / 2;
        ctx->SetFillPaint(kMarkBackground);
        ctx->FillRoundedRectangle(Rect2Dd(bx, by, bw, bh), fontSize * 0.2f);
        ctx->SetStrokeWidth(2.0);
        ctx->SetStrokePaint(kMarkBorder);
        ctx->DrawRoundedRectangle(Rect2Dd(bx, by, bw, bh), fontSize * 0.2f);
        ctx->SetTextPaint(kMarkText);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->DrawTextInRect(mark.text, Rect2Dd(bx, by, bw, bh));
    }
    ctx->SetFontWeight(FontWeight::Normal);
}

void UltraCanvasScreenAreaSelection::Render(IRenderContext* ctx, const Rect2Df&) {
    const float w = GetWidth(), h = GetHeight();
    if (w <= 0 || h <= 0) return;
    ctx->PushState();

    Rect2Df hole(0, 0, 0, 0);
    if (dragging_) {
        hole = Rect2Df(ScreenArea::RectBetween(anchor_, current_));
    } else if (mode_ == ScreenAreaMode::Window && hoverWindow_ >= 0) {
        hole = windows_[static_cast<size_t>(hoverWindow_)].bounds;
    }
    DrawDim(ctx, hole);
    DrawMarks(ctx);

    if (hole.width > 0 && hole.height > 0) {
        const bool window = !dragging_;
        ctx->SetStrokeWidth(3.0);
        ctx->SetStrokePaint(kFrameShadow);
        ctx->DrawRectangle(Rect2Dd(hole.x - 1, hole.y - 1, hole.width + 2, hole.height + 2));
        ctx->SetStrokeWidth(1.5);
        ctx->SetStrokePaint(window ? kWindowFrame : kFrame);
        ctx->DrawRectangle(Rect2Dd(hole.x, hole.y, hole.width, hole.height));
        const int pw = static_cast<int>(std::lround(hole.width * scale_));
        const int ph = static_cast<int>(std::lround(hole.height * scale_));
        std::string label = std::to_string(pw) + " \xC3\x97 " + std::to_string(ph);
        if (window) {
            const std::string& title = windows_[static_cast<size_t>(hoverWindow_)].title;
            if (!title.empty()) label = title + "  -  " + label;
        }
        // On the monitor the drag is on; a lit window's, the one its middle is on
        const Rect2Di screen = dragging_ ? dragScreen_
                                         : ScreenRectAt(Point2Di(static_cast<int>(hole.x + hole.width / 2),
                                                                 static_cast<int>(hole.y + hole.height / 2)));
        DrawSizeLabel(ctx, label, hole, Rect2Df(screen));
    } else if (pointerKnown_ && mode_ == ScreenAreaMode::Rectangle) {
        ctx->SetStrokeWidth(1.0);
        ctx->SetStrokePaint(kCrosshair);
        ctx->DrawLine(Point2Dd(current_.x + 0.5, 0), Point2Dd(current_.x + 0.5, h));
        ctx->DrawLine(Point2Dd(0, current_.y + 0.5), Point2Dd(w, current_.y + 0.5));
    }

    const std::string hint = mode_ == ScreenAreaMode::Window
                           ? Tr("Click a window, or drag an area  \xC2\xB7  Enter: the window under the pointer  \xC2\xB7  Esc: cancel")
                           : Tr("Drag an area  \xC2\xB7  Enter: the whole screen  \xC2\xB7  Esc: cancel");
    // On the pointer's monitor - not across the seam of two - or under the
    // caller's bar, which is on its own monitor; kept on that monitor
    const Rect2Df hintScreen(ActiveScreen());
    const float hintCentre = hintCentreX_ >= 0.0f ? hintCentreX_ : hintScreen.x + hintScreen.width / 2;
    const Rect2Df hintArea(hintCentreX_ >= 0.0f
                               ? ScreenRectAt(Point2Di(static_cast<int>(hintCentreX_), static_cast<int>(hintTop_)))
                               : ActiveScreen());
    DrawPill(ctx, hint, hintCentre, hintTop_, true, hintArea);
    // Over everything else of the marquee: the lines, the label, the hint
    if (ShowsMagnifier()) DrawMagnifier(ctx, dragging_ ? hole : Rect2Df(0, 0, 0, 0));
    ctx->PopState();
}

// ===== THE OVERLAY WINDOW =====

#if !defined(__APPLE__)
namespace {

// The logical size a window is given so that it is `pixels` physical pixels
// across at `scale`: the pixels over the scale - at a fractional scale that
// does not divide them, the smallest size that still covers them (a pixel
// more, never one short of the screen's edge)
int LogicalCovering(int pixels, float scale) {
    if (scale <= 0.0f || pixels <= 0) return std::max(1, pixels);
    auto physical = [scale](int logical) { return static_cast<int>(std::lround(logical * scale)); };
    int logical = std::max(1, static_cast<int>(std::lround(pixels / scale)));
    while (logical > 1 && physical(logical - 1) >= pixels) --logical;
    while (physical(logical) < pixels) ++logical;
    return logical;
}

} // namespace
#endif

UltraCanvasScreenAreaPicker::UltraCanvasScreenAreaPicker() = default;

UltraCanvasScreenAreaPicker::~UltraCanvasScreenAreaPicker() {
    alive_.reset();
    ReleaseKeys();
    if (window_) {
        window_->onWindowClosed = nullptr;
        if (open_) window_->Close();
    }
}

bool UltraCanvasScreenAreaPicker::Open(const DesktopScreenImage& shot, ScreenAreaMode mode, const std::vector<ScreenAreaWindow>& windows,
                            std::string* error) {
    Close();
    if (!shot.IsValid()) {
        if (error) *error = Tr("There is no screen picture to choose from.");
        return false;
    }
    // The capture as the picture the image element shows: its B G R x rows
    // taken as they are, no encoding and no decoding on the way
    std::shared_ptr<UCImage> picture =
        UCImage::FromBgra(shot.pixels.data(), shot.width, shot.height, shot.stride, /*opaque=*/true);
    if (!picture) {
        if (error) *error = Tr("The screen picture could not be prepared.");
        return false;
    }

    WindowConfig config;
    config.title = title_;
#if defined(__APPLE__)
    // Cocoa keeps a borderless window under the menu bar and the Dock and
    // never makes it key (no Escape); an Overlay is above both and takes
    // the keyboard
    config.type = WindowType::Overlay;
#else
    config.type = WindowType::Borderless;
    // Above every window, the one in use too. A program that has not had
    // the last input - the Print Screen key came through a hook, the
    // request from another start - is not given the foreground by Windows,
    // nor by an X11 window manager that guards the focus, and its new
    // window is put under the one in use: the picker showed around that
    // window, which stayed bright and kept the mouse and the keyboard.
    config.alwaysOnTop = true;
#endif
    config.width = shot.width;
    config.height = shot.height;
    config.x = shot.x;
    config.y = shot.y;
#if defined(__APPLE__)
    // A window is placed and sized in points there: the capture's pixels
    // over its scale, the backing scale of the display it shows - any of
    // the Mac's displays, and the window is made on that one
    const float pointScale = shot.scale > 0.0f ? shot.scale : 1.0f;
    config.x = static_cast<int>(std::lround(shot.x / pointScale));
    config.y = static_cast<int>(std::lround(shot.y / pointScale));
    config.width = static_cast<int>(std::lround(shot.width / pointScale));
    config.height = static_cast<int>(std::lround(shot.height / pointScale));
#endif
    config.resizable = false;
    config.minimizable = false;
    config.maximizable = false;
    config.minWidth = 1;
    config.minHeight = 1;
    config.backgroundColor = Colors::Black;
    window_ = CreateWindow(config);
    if (!window_) {
        if (error) *error = Tr("The selection window could not be opened.");
        return false;
    }
    shotX_ = shot.x;
    shotY_ = shot.y;
    scale_ = window_->GetDeviceScale() > 0.0f ? window_->GetDeviceScale() : 1.0f;
    // The window covers the capture's pixels: it is placed in physical
    // pixels, as the capture is, and sized in logical ones (SetWindowSize
    // gives the window system the logical size times the device scale)
#if defined(__APPLE__)
    // ...except on macOS, where a window is placed and sized in points. A
    // logical pixel is a point there, so the capture's scale is the
    // picture's too - not the scale of the display the window was made on,
    // which is another one until the window has moved
    scale_ = pointScale;
    window_->SetWindowPosition(config.x, config.y);
    window_->SetWindowSize(config.width, config.height);
#else
    window_->SetWindowPosition(shot.x, shot.y);
    window_->SetWindowSize(LogicalCovering(shot.width, scale_), LogicalCovering(shot.height, scale_));
#endif

    const CSSLayout::Position fill{CSSLayout::Dimension::Px(0), CSSLayout::Dimension::Px(0),
                                               CSSLayout::Dimension::Px(0), CSSLayout::Dimension::Px(0)};
    // The picture one capture pixel to one pixel of the screen: its size in
    // logical pixels is the capture's over the scale
    picture_ = CreateImageElement("screen-area.picture", 0, 0, static_cast<float>(shot.width) / scale_,
                                  static_cast<float>(shot.height) / scale_);
    picture_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(fill);
    picture_->SetFitMode(ImageFitMode::Fill);
    picture_->LoadFromImage(picture);
    window_->AddChild(picture_);

    marquee_ = std::make_shared<UltraCanvasScreenAreaSelection>("screen-area.marquee");
    marquee_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(fill);
    marquee_->SetMode(mode);
    marquee_->SetScale(scale_);
    marquee_->SetPicture(picture);
    marquee_->SetMagnifier(magnifierEnabled_, magnifierFactor_, magnifierSize_);
    std::vector<UltraCanvasScreenAreaSelection::Window> logical;
    for (const ScreenAreaWindow& w : windows) {
        UltraCanvasScreenAreaSelection::Window ow;
        ow.title = w.title;
        ow.bounds = Rect2Df((w.bounds.x - shot.x) / scale_, (w.bounds.y - shot.y) / scale_, w.bounds.width / scale_,
                            w.bounds.height / scale_);
        logical.push_back(ow);
    }
    marquee_->SetWindows(std::move(logical));
    // The monitors, for a drag that keeps to one. macOS captures the one
    // display the picker covers: the whole marquee is that one there.
#if !defined(__APPLE__)
    std::vector<Rect2Di> monitors;
    const Rect2Di shotRect(shot.x, shot.y, shot.width, shot.height);
    for (const DesktopScreenInfo& s : UltraCanvasDesktopShell::ListScreens()) {
        const Rect2Di inside = ScreenArea::ClipRect(Rect2Di(s.x, s.y, s.width, s.height), shotRect);
        if (inside.width <= 0 || inside.height <= 0) continue;
        // To the marquee's logical pixels, covering every physical one
        const int left = static_cast<int>(std::floor((inside.x - shot.x) / scale_));
        const int top = static_cast<int>(std::floor((inside.y - shot.y) / scale_));
        const int right = static_cast<int>(std::ceil((inside.x + inside.width - shot.x) / scale_));
        const int bottom = static_cast<int>(std::ceil((inside.y + inside.height - shot.y) / scale_));
        monitors.emplace_back(left, top, right - left, bottom - top);
    }
    marquee_->SetScreens(std::move(monitors));
#endif
    PassMarks();
    marquee_->onSelected = [this](const Rect2Df& r) {
        const Rect2Di area(static_cast<int>(std::lround(r.x * scale_)) + shotX_,
                           static_cast<int>(std::lround(r.y * scale_)) + shotY_,
                           std::max(1, static_cast<int>(std::lround(r.width * scale_))),
                           std::max(1, static_cast<int>(std::lround(r.height * scale_))));
        Finish(true, area);
    };
    marquee_->onCancelled = [this]() { Finish(false, Rect2Di()); };
    window_->AddChild(marquee_);

    open_ = true;
    window_->onWindowClosed = [this]() {
        const bool wasOpen = open_;
        open_ = false;
        ReleaseKeys();
        window_.reset();
        picture_.reset();
        marquee_.reset();
        if (wasOpen && onCancelled) onCancelled();
    };
    window_->InstallEventFilter("screen-area-keys", [this](const UCEvent& event) {
        if (event.type != UCEventType::KeyDown || !marquee_) return false;
        if (event.virtualKey == UCKeys::Escape) {
            Finish(false, Rect2Di());
            return true;
        }
        // Space with a modifier is somebody's shortcut (Super+Space is the next
        // keyboard layout)
        if (event.virtualKey == UCKeys::Return ||
            (event.virtualKey == UCKeys::Space && !event.ctrl && !event.alt && !event.meta)) {
            marquee_->SelectCurrent();
            return true;
        }
        return false;
    }, {UCEventType::KeyDown});
    // Ahead of the marquee, which then has the release as well
    window_->InstallEventFilter("screen-area-release", [this](const UCEvent&) {
        if (open_ && onReleased) onReleased();
        return false;
    }, {UCEventType::MouseUp});
    // The overlay opens under the pointer, which has not moved: the window
    // is told where it is when it appears (its enter event), and the
    // marquee lights the window under it from that
    window_->InstallEventFilter("screen-area-enter", [this](const UCEvent& event) {
        if (event.type == UCEventType::MouseEnter && marquee_) marquee_->SetPointer(event.pointerWindow);
        return false;
    }, {UCEventType::MouseEnter});
    window_->Show();
    window_->RaiseAndFocus();
    HoldKeys();
    return true;
}

// Escape and Enter reach the picker wherever the keyboard is: the system may
// have left it with the window that was in use (see Open), and Escape then
// went to that window while the picker stayed. Held for the whole desktop
// while the picker is open and given back when it closes; the window's own
// key filter still answers where they cannot be held (Wayland, where asking
// would put a question to the person; macOS, whose overlay has the keyboard).
void UltraCanvasScreenAreaPicker::HoldKeys() {
#if !defined(__APPLE__) && !defined(ULTRACANVAS_DISPLAY_WAYLAND)
    const std::weak_ptr<int> alive = alive_;
    // On the shortcut's thread: handed to the UI thread, where the picker
    // may be gone by then
    const auto press = [this, alive](bool select) {
        UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, select]() {
            if (alive.expired() || !open_) return;
            if (!select) Finish(false, Rect2Di());
            else if (marquee_) marquee_->SelectCurrent();
        });
    };
    escapeKey_.StartExclusive("Escape", [press]() { press(false); });
    enterKey_.StartExclusive("Return", [press]() { press(true); });
#endif
}

void UltraCanvasScreenAreaPicker::ReleaseKeys() {
    escapeKey_.Stop();
    enterKey_.Stop();
}

void UltraCanvasScreenAreaPicker::Finish(bool selected, const Rect2Di& area) {
    if (!open_) return;
    open_ = false;
    ReleaseKeys();
    if (window_) {
        window_->onWindowClosed = nullptr;
        window_->Close();
    }
    window_.reset();
    picture_.reset();
    marquee_.reset();
    if (selected) {
        if (onSelected) onSelected(area);
    } else if (onCancelled) {
        onCancelled();
    }
}

void UltraCanvasScreenAreaPicker::SetMode(ScreenAreaMode mode) {
    if (marquee_) marquee_->SetMode(mode);
}

void UltraCanvasScreenAreaPicker::SetHintTop(float top) {
    if (marquee_) marquee_->SetHintTop(top);
}

void UltraCanvasScreenAreaPicker::SetHintCentre(int x) {
    Rect2Di placement;
    if (!marquee_ || !GetPlacement(placement)) return;
    if (x < placement.x) {
        marquee_->SetHintCentreX(-1.0f);
        return;
    }
#if defined(__APPLE__)
    const float perLogical = 1.0f;
#else
    const float perLogical = scale_ > 0.0f ? scale_ : 1.0f;
#endif
    marquee_->SetHintCentreX((x - placement.x) / perLogical);
}

void UltraCanvasScreenAreaPicker::SetCoveredArea(const Rect2Di& area) {
    Rect2Di placement;
    if (!marquee_ || !GetPlacement(placement)) return;
    if (area.width <= 0 || area.height <= 0) {
        marquee_->SetCoveredArea(Rect2Df(0, 0, 0, 0));
        return;
    }
    // From the units a window is placed in to the marquee's logical pixels:
    // physical pixels over the device scale on X11 and Windows; on macOS a
    // window is placed in points, which are the logical pixels
#if defined(__APPLE__)
    const float perLogical = 1.0f;
#else
    const float perLogical = scale_ > 0.0f ? scale_ : 1.0f;
#endif
    marquee_->SetCoveredArea(Rect2Df((area.x - placement.x) / perLogical, (area.y - placement.y) / perLogical,
                                     area.width / perLogical, area.height / perLogical));
}

void UltraCanvasScreenAreaPicker::SetScreenMarks(const std::vector<ScreenAreaMark>& marks) {
    marks_ = marks;
    PassMarks();
}

void UltraCanvasScreenAreaPicker::PassMarks() {
    if (!marquee_) return;
    // Screen pixels to the marquee's logical ones, as the windows go
    const float scale = scale_ > 0.0f ? scale_ : 1.0f;
    std::vector<UltraCanvasScreenAreaSelection::Mark> logical;
    for (const ScreenAreaMark& m : marks_) {
        UltraCanvasScreenAreaSelection::Mark mark;
        mark.text = m.text;
        mark.bounds = Rect2Df((m.bounds.x - shotX_) / scale, (m.bounds.y - shotY_) / scale, m.bounds.width / scale,
                              m.bounds.height / scale);
        logical.push_back(mark);
    }
    marquee_->SetMarks(std::move(logical));
}

void UltraCanvasScreenAreaPicker::SetMagnifier(bool enabled, int factor, int size) {
    magnifierEnabled_ = enabled;
    magnifierFactor_ = factor;
    magnifierSize_ = size;
    if (marquee_) marquee_->SetMagnifier(enabled, factor, size);
}

bool UltraCanvasScreenAreaPicker::GetPlacement(Rect2Di& area) const {
    if (!IsOpen()) return false;
    int x = 0, y = 0, width = 0, height = 0;
    window_->GetWindowPosition(x, y);
    window_->GetNativeWindowSize(width, height);
    area = Rect2Di(x, y, width, height);
    return width > 0 && height > 0;
}

void UltraCanvasScreenAreaPicker::Close() {
    ReleaseKeys();
    if (!window_) return;
    open_ = false;
    window_->onWindowClosed = nullptr;
    window_->Close();
    window_.reset();
    picture_.reset();
    marquee_.reset();
}

} // namespace UltraCanvas

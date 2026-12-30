// core/UltraCanvasScrollbar.cpp
// Platform-independent scrollbar component implementation
// Version: 1.5.0 - laid out, drawn and hit by ScrollbarPainter (UltraCanvasScrollbarPainter.h)
// Version: 1.4.0 - ScrollByTravel, OnWheelTravel: a wheel event's measured travel
// Version: 1.3.0 - FromTheme: a quieter thumb under a dark theme
// Version: 1.2.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasScrollbar.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasUI.h"
#include <cmath>

namespace UltraCanvas {

    UltraCanvasScrollbar::UltraCanvasScrollbar(const std::string& id, float x, float y, float w, float h,
                         ScrollbarOrientation orient)
            : UltraCanvasUIElement(id, x, y, w, h)
            , orientation(orient) {
        mouseCursor = (orient == ScrollbarOrientation::Vertical)
                  ? UCMouseCursor::SizeNS
                  : UCMouseCursor::SizeWE;
        ApplyThemeIfFollowing();
    }

    UltraCanvasScrollbar::~UltraCanvasScrollbar() {
        // The animation timer callback captures `this`; make sure it can never
        // fire after destruction.
        CancelScrollAnimation();
    }

    void UltraCanvasScrollbar::SetOrientation(ScrollbarOrientation orient) {
        if (orientation != orient) {
            orientation = orient;
            // Sync cursor to new orientation
            mouseCursor = (orient == ScrollbarOrientation::Vertical)
                        ? UCMouseCursor::SizeNS
                        : UCMouseCursor::SizeWE;
            RequestRedraw();
        }
    }

    void UltraCanvasScrollbar::SetStyle(const ScrollbarStyle &newStyle) {
        StyleSetByHand();
        style = newStyle;
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetScrollDimensions(int viewportSize, int contentSize) {
        scrollState.viewportSize = std::max(1, viewportSize);
        scrollState.contentSize = std::max(1, contentSize);
        scrollState.UpdateMaxPosition();
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetViewportSize(int size) {
        scrollState.viewportSize = std::max(1, size);
        scrollState.UpdateMaxPosition();
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetBounds(const Rect2Df& b) {
        if (b != GetBounds()) {
            UltraCanvasUIElement::SetBounds(b);
            RequestRedraw();
        }
    }

    Point2Df UltraCanvasScrollbar::GetPositionInWindow() const {
        // As container chrome we are placed in the parent's CONTENT box and are not
        // moved by the parent's scroll (mirror RenderScrollbars/HandleScrollbarEvents).
        // The generic UIElement walk instead subtracts the parent's scroll and omits
        // the content origin, displacing self-invalidation by (contentOrigin + scroll).
        if (fixedInParentContentBox) {
            if (auto* pc = GetParentContainer()) {
                Point2Df base = pc->GetPositionInWindow();
                auto b = GetBounds();
                base.x += b.x + pc->GetBorderLeftWidth() + pc->GetPaddingLeft();
                base.y += b.y + pc->GetBorderTopWidth()  + pc->GetPaddingTop();
                return base;
            }
        }
        if (view) return view->GetPositionInWindow() + GetBounds().TopLeft();
        return UltraCanvasUIElement::GetPositionInWindow();
    }

    void UltraCanvasScrollbar::SetContentSize(int size) {
        scrollState.contentSize = std::max(1, size);
        scrollState.UpdateMaxPosition();
        RequestRedraw();
    }

    bool UltraCanvasScrollbar::SetScrollPosition(int position) {
        int newPos = std::clamp(position, 0, scrollState.maxPosition);
        if (newPos == scrollState.position) return false;
        // A direct position change (thumb drag, programmatic scroll) overrides
        // any in-flight smooth-scroll animation.
        CancelScrollAnimation();
        return ApplyScrollPosition(newPos);
    }

    bool UltraCanvasScrollbar::ApplyScrollPosition(int position) {
        int newPos = std::clamp(position, 0, scrollState.maxPosition);
        if (newPos != scrollState.position) {
            scrollState.position = newPos;
            RequestRedraw();

            if (onScrollChange) {
                onScrollChange(scrollState.position);
            }
            return true;
        }
        return false;
    }

    void UltraCanvasScrollbar::Render(IRenderContext *ctx, const Rect2Df& dirtyRect) {
        if (!ctx || !ShouldBeVisible()) return;

        LayoutBar();
        // While it is not in use, where the person chose that
        // (ThemeScrollbar::alwaysShown).
        const UltraCanvasUIElement* over = view ? view : dynamic_cast<const UltraCanvasUIElement*>(Parent());
        if (!presence.Shown(style, over ? *over : *this, *this, scrollState.position, IsDragging())) return;

        ctx->PushState();

        const bool onBar = interactionState.trackHovered || interactionState.thumbHovered;
        const ScrollbarLook look = IsDragging() ? ScrollbarLook::Held : onBar ? ScrollbarLook::PointedAt : ScrollbarLook::Rest;
        ScrollbarPainter::DrawTrack(ctx, bar, style, look);

        // Render arrow buttons if enabled
        if (style.arrowButtonSize > 0) {
            RenderArrowButton(ctx, true);   // Up/Left
            RenderArrowButton(ctx, false);  // Down/Right
        }

        ScrollbarPainter::DrawThumb(ctx, bar, style, look);

        ctx->PopState();
    }

    bool UltraCanvasScrollbar::ScrollByWheel(int delta) {
        // delta is a signed notch count (±1 per notch from the platform layer).
        int scrollAmount = delta * style.scrollSpeed * std::max(1, style.wheelScrollLines);
        return SmoothScrollBy(-scrollAmount);  // Invert for natural scrolling
    }

    bool UltraCanvasScrollbar::ScrollByTravel(float notches) {
        if (notches == 0.0f) return false;
        const bool wholeNotch = std::fabs(notches) >= 1.0f;
        // The distance ScrollByWheel gives a notch, and this share of it;
        // what is less than a pixel waits for the next call.
        if (wholeNotch) travelResidual = 0.0f;
        const float distance = -notches * static_cast<float>(style.scrollSpeed * std::max(1, style.wheelScrollLines))
                               + travelResidual;
        const int pixels = static_cast<int>(distance);
        travelResidual = distance - static_cast<float>(pixels);
        if (pixels == 0) return false;
        // A notch glides; a touchpad's stream is smooth already and lands at
        // once - unless a glide is in flight, which it extends.
        if (wholeNotch || interactionState.isAnimating) return SmoothScrollBy(pixels);
        return SetScrollPosition(scrollState.position + pixels);
    }

    bool UltraCanvasScrollbar::OnWheelTravel(const UCEvent& event) {
        // As OnEvent takes the wheel (HandleMouseWheel): a vertical bar
        // always, a horizontal one with Shift.
        if (IsDisabled() || !ShouldBeVisible()) return false;
        if (!IsVertical() && !event.shift) return false;
        ScrollByTravel(event.WheelTravel());
        return true;
    }

    bool UltraCanvasScrollbar::SmoothScrollBy(int delta) {
        // Accumulate onto the pending target so rapid wheel notches chain into
        // one continuous glide instead of restarting from the current position.
        int base = interactionState.isAnimating ? interactionState.animationTargetPos
                                                : scrollState.position;
        return SmoothScrollTo(base + delta);
    }

    bool UltraCanvasScrollbar::SmoothScrollTo(int targetPosition) {
        int target = std::clamp(targetPosition, 0, scrollState.maxPosition);

        auto* app = UltraCanvasApplication::GetInstance();
        if (!style.smoothScrolling || style.smoothScrollDuration <= 0 || !app) {
            return SetScrollPosition(target);
        }

        int from = interactionState.isAnimating ? interactionState.animationTargetPos
                                                : scrollState.position;
        if (target == from && target == scrollState.position) return false;

        interactionState.isAnimating = true;
        interactionState.animationStartPos = scrollState.position;
        interactionState.animationTargetPos = target;
        interactionState.animationProgress = 0.0f;
        animationStartTime = std::chrono::steady_clock::now();

        if (animationTimerId == InvalidTimerId) {
            // ~60 fps animation tick; fires on the main thread.
            animationTimerId = app->StartTimer(16, true, [this](TimerId) {
                TickScrollAnimation();
            });
        }
        return true;
    }

    void UltraCanvasScrollbar::TickScrollAnimation() {
        if (!interactionState.isAnimating) {
            CancelScrollAnimation();
            return;
        }

        auto now = std::chrono::steady_clock::now();
        float elapsedMs = std::chrono::duration<float, std::milli>(now - animationStartTime).count();
        float t = std::min(1.0f, elapsedMs / static_cast<float>(std::max(1, style.smoothScrollDuration)));
        // Ease-out cubic: fast start, gentle landing on the target line.
        float eased = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        interactionState.animationProgress = t;

        int from = interactionState.animationStartPos;
        int target = std::clamp(interactionState.animationTargetPos, 0, scrollState.maxPosition);
        int pos = from + static_cast<int>(std::lround((target - from) * eased));
        ApplyScrollPosition(pos);

        if (t >= 1.0f) {
            ApplyScrollPosition(target);
            CancelScrollAnimation();
        }
    }

    void UltraCanvasScrollbar::CancelScrollAnimation() {
        interactionState.isAnimating = false;
        interactionState.animationProgress = 0.0f;
        if (animationTimerId != InvalidTimerId) {
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                app->StopTimer(animationTimerId);
            }
            animationTimerId = InvalidTimerId;
        }
    }

    bool UltraCanvasScrollbar::OnEvent(const UCEvent &event) {
        if (IsDisabled() || !ShouldBeVisible()) return false;

        switch (event.type) {
            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the arrow buttons and track paging must react to
            // every click.
            case UCEventType::MouseDoubleClick:
                return HandleMouseDown(event);

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::MouseMove:
                return HandleMouseMove(event);

            case UCEventType::MouseWheel:
                return HandleMouseWheel(event);

            case UCEventType::MouseLeave:
                return HandleMouseLeave(event);

            default:
                return false;
        }
    }

    bool UltraCanvasScrollbar::TakeFromView(const UCEvent& event) {
        const bool leaves = event.type == UCEventType::MouseLeave;
        if (!IsVisible() || (!event.IsMouseEvent() && !leaves)) return false;
        const Rect2Df at = GetBounds();
        UCEvent own = event;
        own.pointer = event.pointer - at.TopLeft();
        if (!leaves && (IsDragging() || at.Contains(event.pointer))) return OnEvent(own);
        if (IsPointedAt()) {
            own.type = UCEventType::MouseLeave;
            OnEvent(own);
        }
        return false;
    }

    const ScrollbarGeometry& UltraCanvasScrollbar::LayoutBar() {
        // In the element's own coordinates, as it is drawn and hit. The
        // arrow buttons take the two ends, the bar what is between them.
        const Rect2Df b = GetLocalBounds();
        Rect2Dd strip(b.x, b.y, b.width, b.height);
        const int arrow = std::max(0, style.arrowButtonSize);
        upArrowRect = downArrowRect = Rect2Di(0, 0, 0, 0);
        if (arrow > 0 && IsVertical()) {
            upArrowRect = Rect2Di(b.x, b.y, b.width, arrow);
            downArrowRect = Rect2Di(b.x, b.y + b.height - arrow, b.width, arrow);
            strip.y += arrow;
            strip.height = std::max(0.0, strip.height - 2.0 * arrow);
        } else if (arrow > 0) {
            upArrowRect = Rect2Di(b.x, b.y, arrow, b.height);
            downArrowRect = Rect2Di(b.x + b.width - arrow, b.y, arrow, b.height);
            strip.x += arrow;
            strip.width = std::max(0.0, strip.width - 2.0 * arrow);
        }
        bar = ScrollbarPainter::Layout(style, strip, IsHorizontal(), scrollState.viewportSize, scrollState.contentSize,
                                       scrollState.position);
        return bar;
    }

    void UltraCanvasScrollbar::RenderArrowButton(IRenderContext *ctx, bool isUpOrLeft) {
        Rect2Di& arrowRect = isUpOrLeft ? upArrowRect : downArrowRect;
        bool hovered = isUpOrLeft ? interactionState.upArrowHovered : interactionState.downArrowHovered;
        bool pressed = isUpOrLeft ? interactionState.upArrowPressed : interactionState.downArrowPressed;

        if (arrowRect.width <= 0 || arrowRect.height <= 0) return;

        // Background
        Color bgColor = pressed ? style.arrowBackgroundHoverColor :
                        (hovered ? style.arrowBackgroundHoverColor : style.arrowBackgroundColor);
        ctx->DrawFilledRectangle(arrowRect, bgColor);

        // Arrow icon
        Color arrowColor = pressed ? style.arrowPressedColor :
                           (hovered ? style.arrowHoverColor : style.arrowColor);
        ctx->SetStrokePaint(arrowColor);
        ctx->SetStrokeWidth(2.0f);

        int cx = arrowRect.x + arrowRect.width / 2;
        int cy = arrowRect.y + arrowRect.height / 2;
        int arrowSize = std::min(arrowRect.width, arrowRect.height) / 3;

        if (IsVertical()) {
            if (isUpOrLeft) {
                // Up arrow
                ctx->DrawLine(Point2Dd(cx - arrowSize, cy + arrowSize / 2),
                              Point2Dd(cx, cy - arrowSize / 2));
                ctx->DrawLine(Point2Dd(cx, cy - arrowSize / 2),
                              Point2Dd(cx + arrowSize, cy + arrowSize / 2));
            } else {
                // Down arrow
                ctx->DrawLine(Point2Dd(cx - arrowSize, cy - arrowSize / 2),
                              Point2Dd(cx, cy + arrowSize / 2));
                ctx->DrawLine(Point2Dd(cx, cy + arrowSize / 2),
                              Point2Dd(cx + arrowSize, cy - arrowSize / 2));
            }
        } else {
            if (isUpOrLeft) {
                // Left arrow
                ctx->DrawLine(Point2Dd(cx + arrowSize / 2, cy - arrowSize),
                              Point2Dd(cx - arrowSize / 2, cy));
                ctx->DrawLine(Point2Dd(cx - arrowSize / 2, cy),
                              Point2Dd(cx + arrowSize / 2, cy + arrowSize));
            } else {
                // Right arrow
                ctx->DrawLine(Point2Dd(cx - arrowSize / 2, cy - arrowSize),
                              Point2Dd(cx + arrowSize / 2, cy));
                ctx->DrawLine(Point2Dd(cx + arrowSize / 2, cy),
                              Point2Dd(cx - arrowSize / 2, cy + arrowSize));
            }
        }
    }

    bool UltraCanvasScrollbar::HandleMouseDown(const UCEvent &event) {
        Point2Di mousePos(event.pointer.x, event.pointer.y);

        LayoutBar();
        const ScrollbarPart part = ScrollbarPainter::PartAt(bar, Point2Dd(event.pointer.x, event.pointer.y));

        // Check thumb first
        if (part == ScrollbarPart::Thumb) {
            interactionState.thumbPressed = true;
            interactionState.isDragging = true;
            interactionState.dragStartMousePos = IsVertical() ? event.pointerGlobal.y : event.pointerGlobal.x;
            interactionState.dragStartThumb = IsVertical() ? bar.thumb.y : bar.thumb.x;

            // Capture mouse
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                app->CaptureMouse(this);
            }
            RequestRedraw();
            return true;
        }

        // Check arrow buttons
        if (style.arrowButtonSize > 0) {
            if (upArrowRect.Contains(mousePos)) {
                interactionState.upArrowPressed = true;
                ScrollLineUp();
                RequestRedraw();
                return true;
            }

            if (downArrowRect.Contains(mousePos)) {
                interactionState.downArrowPressed = true;
                ScrollLineDown();
                RequestRedraw();
                return true;
            }
        }

        // Check track (page scroll)
        if (part != ScrollbarPart::Outside) {
            interactionState.trackPressed = true;
            if (part == ScrollbarPart::TrackBefore) ScrollPageUp();
            else ScrollPageDown();
            RequestRedraw();
            return true;
        }

        // A bar with nothing to scroll is still not what lies under it
        return bar.strip.Contains(Point2Dd(event.pointer.x, event.pointer.y));
    }

    bool UltraCanvasScrollbar::HandleMouseUp(const UCEvent &event) {
        bool wasInteracting = interactionState.isDragging ||
                              interactionState.thumbPressed ||
                              interactionState.upArrowPressed ||
                              interactionState.downArrowPressed ||
                              interactionState.trackPressed;

        interactionState.isDragging = false;
        interactionState.thumbPressed = false;
        interactionState.upArrowPressed = false;
        interactionState.downArrowPressed = false;
        interactionState.trackPressed = false;

        if (wasInteracting) {
            RequestRedraw();
        }

        return wasInteracting;
    }

    bool UltraCanvasScrollbar::HandleMouseMove(const UCEvent &event) {
        Point2Di mousePos(event.pointer.x, event.pointer.y);

        // Handle dragging
        if (interactionState.isDragging) {
            int currentPos = IsVertical() ? event.pointerGlobal.y : event.pointerGlobal.x;
            int delta = currentPos - interactionState.dragStartMousePos;

            if (LayoutBar().travel > 0.0) SetScrollPosition(static_cast<int>(std::lround(
                    ScrollbarPainter::OffsetForThumb(bar, interactionState.dragStartThumb + delta))));
            return true;
        }

        // Update hover states
        bool needsRedraw = false;
        const ScrollbarPart part = ScrollbarPainter::PartAt(LayoutBar(), Point2Dd(event.pointer.x, event.pointer.y));
        bool newThumbHovered = part == ScrollbarPart::Thumb;
        bool newTrackHovered = part != ScrollbarPart::Outside && !newThumbHovered;
        bool newUpArrowHovered = (style.arrowButtonSize > 0) && upArrowRect.Contains(mousePos);
        bool newDownArrowHovered = (style.arrowButtonSize > 0) && downArrowRect.Contains(mousePos);

        if (newThumbHovered != interactionState.thumbHovered ||
            newTrackHovered != interactionState.trackHovered ||
            newUpArrowHovered != interactionState.upArrowHovered ||
            newDownArrowHovered != interactionState.downArrowHovered) {
            needsRedraw = true;
        }

        interactionState.thumbHovered = newThumbHovered;
        interactionState.trackHovered = newTrackHovered;
        interactionState.upArrowHovered = newUpArrowHovered;
        interactionState.downArrowHovered = newDownArrowHovered;

        if (needsRedraw) {
            RequestRedraw();
        }

        return false;  // Don't consume move events unless dragging
    }

    bool UltraCanvasScrollbar::HandleMouseWheel(const UCEvent &event) {
        //if (!Contains(event.pointer)) return false;
        if (IsVertical()) {
            ScrollByWheel(event.wheelDelta);
            return true;
        } else {
            if (event.shift) {
                ScrollByWheel(event.wheelDelta);
                return true;
            }
        }
        return false;
    }

    bool UltraCanvasScrollbar::HandleMouseLeave(const UCEvent &event) {
        if (interactionState.thumbHovered || interactionState.trackHovered ||
            interactionState.upArrowHovered || interactionState.downArrowHovered) {
            interactionState.thumbHovered = false;
            interactionState.trackHovered = false;
            interactionState.upArrowHovered = false;
            interactionState.downArrowHovered = false;
            RequestRedraw();
        }
        return false;
    }

    void ScrollbarScrollState::UpdateMaxPosition() {
        maxPosition = std::max(0, contentSize - viewportSize);
        position = std::clamp(position, 0, maxPosition);
    }

} // namespace UltraCanvas

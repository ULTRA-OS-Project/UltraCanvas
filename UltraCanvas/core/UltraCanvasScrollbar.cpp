// core/UltraCanvasScrollbar.cpp
// Platform-independent scrollbar component implementation
// Version: 1.4.0 - ScrollByTravel, OnWheelTravel: a wheel event's measured travel
// Version: 1.3.0 - FromTheme: a quieter thumb under a dark theme
// Version: 1.2.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasScrollbar.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasUI.h"
#include <cmath>

namespace UltraCanvas {

// ===== APPLICATION-WIDE DEFAULT SCROLLBAR STYLE =====
    namespace {
        bool g_hasDefaultScrollbarStyle = false;
        ScrollbarStyle g_defaultScrollbarStyle;
    }

    void SetDefaultScrollbarStyle(const ScrollbarStyle& style) {
        g_defaultScrollbarStyle = style;
        g_hasDefaultScrollbarStyle = true;
    }

    void ClearDefaultScrollbarStyle() {
        g_hasDefaultScrollbarStyle = false;
    }

    bool HasDefaultScrollbarStyle() {
        return g_hasDefaultScrollbarStyle;
    }

    ScrollbarStyle GetDefaultScrollbarStyleOr(const ScrollbarStyle& fallback) {
        return g_hasDefaultScrollbarStyle ? g_defaultScrollbarStyle : fallback;
    }

// This file is intentionally minimal since most implementation
// is in the header file using inline methods for better performance.
// Additional platform-specific optimizations can be added here if needed.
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
            layoutDirty = true;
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
        layoutDirty = true;
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetScrollDimensions(int viewportSize, int contentSize) {
        scrollState.viewportSize = std::max(1, viewportSize);
        scrollState.contentSize = std::max(1, contentSize);
        scrollState.UpdateMaxPosition();
        layoutDirty = true;
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetViewportSize(int size) {
        scrollState.viewportSize = std::max(1, size);
        scrollState.UpdateMaxPosition();
        layoutDirty = true;
        RequestRedraw();
    }

    void UltraCanvasScrollbar::SetBounds(const Rect2Df& b) {
        if (b != GetBounds()) {
            UltraCanvasUIElement::SetBounds(b);
            layoutDirty = true;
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
        return UltraCanvasUIElement::GetPositionInWindow();
    }

    void UltraCanvasScrollbar::SetContentSize(int size) {
        scrollState.contentSize = std::max(1, size);
        scrollState.UpdateMaxPosition();
        layoutDirty = true;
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
            layoutDirty = true;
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

        if (layoutDirty) {
            Rect2Di bounds = GetLocalBounds();

            if (IsVertical()) {
                UpdateVerticalLayout(bounds);
            } else {
                UpdateHorizontalLayout(bounds);
            }

            UpdateThumbRect();
            layoutDirty = false;
        }

        ctx->PushState();

        // Render track
        RenderTrack(ctx);

        // Render arrow buttons if enabled
        if (style.arrowButtonSize > 0) {
            RenderArrowButton(ctx, true);   // Up/Left
            RenderArrowButton(ctx, false);  // Down/Right
        }

        // Render thumb
        RenderThumb(ctx);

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

    void UltraCanvasScrollbar::UpdateVerticalLayout(const Rect2Di &bounds) {
        if (style.arrowButtonSize > 0) {
            // With arrow buttons. Use the passed-in (local) bounds so the track,
            // thumb and arrow rects share the same coordinate space the element is
            // rendered in; using finalBounds here would place them at the element's
            // absolute position and push them off-screen.
            upArrowRect = Rect2Di(bounds.x, bounds.y,
                                  bounds.width, style.arrowButtonSize);
            downArrowRect = Rect2Di(bounds.x, bounds.y + bounds.height - style.arrowButtonSize,
                                    bounds.width, style.arrowButtonSize);
            trackRect = Rect2Di(bounds.x, bounds.y + style.arrowButtonSize,
                                bounds.width, bounds.height - 2 * style.arrowButtonSize);
        } else {
            // No arrow buttons
            trackRect = bounds;
            upArrowRect = Rect2Di(0, 0, 0, 0);
            downArrowRect = Rect2Di(0, 0, 0, 0);
        }
    }

    void UltraCanvasScrollbar::UpdateHorizontalLayout(const Rect2Di &bounds) {
        if (style.arrowButtonSize > 0) {
            // With arrow buttons. Use the passed-in (local) bounds so the track,
            // thumb and arrow rects share the same coordinate space the element is
            // rendered in; using finalBounds here would place them at the element's
            // absolute position and push them off-screen.
            upArrowRect = Rect2Di(bounds.x, bounds.y,
                                  style.arrowButtonSize, bounds.height);
            downArrowRect = Rect2Di(bounds.x + bounds.width - style.arrowButtonSize, bounds.y,
                                    style.arrowButtonSize, bounds.height);
            trackRect = Rect2Di(bounds.x + style.arrowButtonSize, bounds.y,
                                bounds.width - 2 * style.arrowButtonSize, bounds.height);
        } else {
            // No arrow buttons
            trackRect = bounds;
            upArrowRect = Rect2Di(0, 0, 0, 0);
            downArrowRect = Rect2Di(0, 0, 0, 0);
        }
    }

    void UltraCanvasScrollbar::UpdateThumbRect() {
        if (!scrollState.IsScrollable()) {
            // Full track thumb when not scrollable
            thumbRect = trackRect;
            return;
        }

        float thumbRatio = scrollState.GetThumbRatio();
        float scrollRatio = scrollState.GetScrollRatio();

        if (IsVertical()) {
            int thumbHeight = std::max(style.thumbMinSize,
                                       static_cast<int>(trackRect.height * thumbRatio));
            int availableSpace = trackRect.height - thumbHeight;
            int thumbY = trackRect.y + static_cast<int>(availableSpace * scrollRatio);

            thumbRect = Rect2Di(trackRect.x, thumbY, trackRect.width, thumbHeight);
        } else {
            int thumbWidth = std::max(style.thumbMinSize,
                                      static_cast<int>(trackRect.width * thumbRatio));
            int availableSpace = trackRect.width - thumbWidth;
            int thumbX = trackRect.x + static_cast<int>(availableSpace * scrollRatio);

            thumbRect = Rect2Di(thumbX, trackRect.y, thumbWidth, trackRect.height);
        }
    }

    void UltraCanvasScrollbar::RenderTrack(IRenderContext *ctx) {
        Color trackColor = interactionState.trackHovered ? style.trackHoverColor : style.trackColor;
        Color borderColor = style.showTrackBorder ? style.trackBorderColor : style.trackColor;
        ctx->DrawFilledRectangle(trackRect, trackColor, 1, borderColor, style.trackCornerRadius);
    }

    void UltraCanvasScrollbar::RenderThumb(IRenderContext *ctx) {
        if (thumbRect.width <= 0 || thumbRect.height <= 0) return;

        // Custom handle image (SVG/PNG) takes precedence over the solid thumb.
        // Horizontal bars use the orientation-specific image when one is provided,
        // otherwise both orientations share thumbImagePath.
        const std::string& handleImage =
                (IsHorizontal() && !style.thumbImagePathHorizontal.empty())
                        ? style.thumbImagePathHorizontal
                        : style.thumbImagePath;
        if (!handleImage.empty()) {
            // The handle must keep its aspect ratio: Contain scales it to fit the
            // thumb rect and centers it, so a long thumb shows a centered grip
            // instead of a stretched one.
            ctx->DrawImage(handleImage,
                           Rect2Dd(thumbRect.x, thumbRect.y, thumbRect.width, thumbRect.height),
                           ImageFitMode::Contain);
            return;
        }

        // Determine thumb color based on state
        Color thumbColor = style.thumbColor;
        if (interactionState.thumbPressed || interactionState.isDragging) {
            thumbColor = style.thumbPressedColor;
        } else if (interactionState.thumbHovered) {
            thumbColor = style.thumbHoverColor;
        }
        Color borderColor = style.showThumbBorder ? style.thumbBorderColor : thumbColor;

        ctx->DrawFilledRectangle(thumbRect, thumbColor, 1, borderColor, style.thumbCornerRadius);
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

        // Check thumb first
        if (thumbRect.Contains(mousePos)) {
            interactionState.thumbPressed = true;
            interactionState.isDragging = true;
            interactionState.dragStartMousePos = IsVertical() ? event.pointerGlobal.y : event.pointerGlobal.x;
            interactionState.dragStartScrollPos = scrollState.position;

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
        if (trackRect.Contains(mousePos)) {
            interactionState.trackPressed = true;

            // Determine if click is above or below thumb
            if (IsVertical()) {
                if (mousePos.y < thumbRect.y) {
                    ScrollPageUp();
                } else if (mousePos.y > thumbRect.y + thumbRect.height) {
                    ScrollPageDown();
                }
            } else {
                if (mousePos.x < thumbRect.x) {
                    ScrollPageUp();  // Page left
                } else if (mousePos.x > thumbRect.x + thumbRect.width) {
                    ScrollPageDown();  // Page right
                }
            }
            RequestRedraw();
            return true;
        }

        return false;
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

            // Convert pixel delta to scroll delta
            int trackSize = IsVertical() ? trackRect.height : trackRect.width;
            int thumbSize = IsVertical() ? thumbRect.height : thumbRect.width;
            int availableSpace = trackSize - thumbSize;

            if (availableSpace > 0) {
                int scrollDelta = (delta * scrollState.maxPosition) / availableSpace;
                SetScrollPosition(interactionState.dragStartScrollPos + scrollDelta);
            }
            return true;
        }

        // Update hover states
        bool needsRedraw = false;
        bool newThumbHovered = thumbRect.Contains(mousePos);
        bool newTrackHovered = trackRect.Contains(mousePos) && !newThumbHovered;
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

// ===== THE THEME =====
    ScrollbarStyle ScrollbarStyle::FromTheme(const UltraCanvasTheme& theme, const ScrollbarStyle& base) {
        ScrollbarStyle s = base;
        const ThemeRoles& r = theme.roles;
        // the element's own roles, for a design whose bar is not the panel's grey
        s.trackColor = theme.Role("scrollbar.track", r.panel).WithAlpha(base.trackColor.a);
        s.trackHoverColor = r.hover.WithAlpha(base.trackHoverColor.a);
        s.trackBorderColor = r.line;
        s.thumbColor = theme.Role("scrollbar.thumb", r.lineStrong).WithAlpha(base.thumbColor.a);
        s.thumbHoverColor = r.inkFaint.WithAlpha(base.thumbHoverColor.a);
        s.thumbPressedColor = r.inkMuted.WithAlpha(base.thumbPressedColor.a);
        s.thumbBorderColor = r.lineStrong;
        s.arrowColor = r.inkMuted;
        s.arrowHoverColor = r.ink;
        s.arrowPressedColor = r.ink;
        s.arrowBackgroundColor = r.panel;
        s.arrowBackgroundHoverColor = r.hover;
        if (theme.dark && !theme.HasRole("scrollbar.thumb")) {
            // The control border (the light look's thumb) glares on a dark
            // track: a grey mixed from the track toward the ink instead.
            const Color track = theme.Role("scrollbar.track", r.panel);
            s.thumbColor = track.Blend(r.ink, 0.25f).WithAlpha(base.thumbColor.a);
            s.thumbHoverColor = track.Blend(r.ink, 0.35f).WithAlpha(base.thumbHoverColor.a);
            s.thumbPressedColor = track.Blend(r.ink, 0.45f).WithAlpha(base.thumbPressedColor.a);
            s.thumbBorderColor = s.thumbColor;
        }
        return s;
    }
} // namespace UltraCanvas

// include/UltraCanvasScrollbar.h
// Standalone scrollbar UI control with full interaction support
// Version: 2.7.0 - drawn, laid out and hit by ScrollbarPainter, in the theme's shape; ScrollbarStyle moved
//                  to UltraCanvasScrollbarPainter.h; the thumb is stronger wherever on the bar the
//                  pointer is; hidden while not in use where the person chose that
// Version: 2.6.0 - ScrollByTravel / OnWheelTravel: a wheel event's measured travel scrolls its share
//                  of a notch, a touchpad's fraction at once
// Version: 2.5.0 - a finger's drag on a scrollbar is the bar's, never a scroll of the view around it;
//                  CanFollowFinger / FollowFinger for the views that scroll by a finger
// Version: 2.4.0 - FromTheme under a dark theme: a thumb mixed from the track toward the ink (visible, not
//                  the bright control-border grey it was)
// Version: 2.3.0 - ScrollbarStyle::FromTheme, ApplyTheme: a standalone bar follows the theme (an owner's
//                  bar takes the owner's FromTheme); a SetStyle by hand stops the following
// Version: 2.2.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSmoothScroll.h"
#include <functional>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace UltraCanvas {

// ===== SCROLLBAR ORIENTATION =====
    enum class ScrollbarOrientation {
        Vertical,
        Horizontal
    };

// The style (ScrollbarStyle), the application-wide default and the drawing
// are in UltraCanvasScrollbarPainter.h: the elements that paint a bar
// themselves share them with this one.

// ===== SCROLLBAR INTERACTION STATE =====
    struct ScrollbarInteractionState {
        // Hover states
        bool trackHovered = false;
        bool thumbHovered = false;
        bool upArrowHovered = false;
        bool downArrowHovered = false;

        // Press states
        bool thumbPressed = false;
        bool upArrowPressed = false;
        bool downArrowPressed = false;
        bool trackPressed = false;

        // Drag tracking
        bool isDragging = false;
        int dragStartMousePos = 0;
        double dragStartThumb = 0.0;    // where the thumb began

        // Animation state (for smooth scrolling)
        bool isAnimating = false;
        int animationTargetPos = 0;
        int animationStartPos = 0;
        float animationProgress = 0.0f;

        void Reset() {
            trackHovered = thumbHovered = upArrowHovered = downArrowHovered = false;
            thumbPressed = upArrowPressed = downArrowPressed = trackPressed = false;
            isDragging = false;
        }
    };

// ===== SCROLLBAR SCROLL STATE =====
    struct ScrollbarScrollState {
        int position = 0;           // Current scroll position (0 to maxPosition)
        int maxPosition = 0;        // Maximum scroll position
        int viewportSize = 100;     // Size of visible area
        int contentSize = 100;      // Total size of scrollable content

        void UpdateMaxPosition();

        double GetThumbRatio() const {
            if (contentSize <= 0) return 1.0f;
            return std::min(1.0, static_cast<double>(viewportSize) / static_cast<double>(contentSize));
        }

        double GetScrollRatio() const {
            if (maxPosition <= 0) return 0.0f;
            return static_cast<double>(position) / static_cast<double>(maxPosition);
        }

        bool IsScrollable() const {
            return maxPosition > 0;
        }
    };

// ===== MAIN SCROLLBAR CLASS =====
    class UltraCanvasScrollbar : public UltraCanvasUIElement {
    public:
        // ===== CALLBACK =====
        std::function<void(int)> onScrollChange;

    private:
        // Configuration
        ScrollbarOrientation orientation;
        ScrollbarStyle style;

        // State
        ScrollbarScrollState scrollState;
        ScrollbarInteractionState interactionState;

        // Where the bar lies, laid out each time it is drawn or pressed
        // (the theme's shape can change under a bar that exists already)
        ScrollbarGeometry bar;
        ScrollbarPresence presence;
        Rect2Di upArrowRect;
        Rect2Di downArrowRect;

        // Smooth-scroll animation (driven by an application timer)
        TimerId animationTimerId = InvalidTimerId;
        // The part of a pixel ScrollByTravel has not moved yet
        float travelResidual = 0.0f;
        std::chrono::steady_clock::time_point animationStartTime;

        // Set by the owning container: placed as fixed chrome in the parent's
        // content box (see SetFixedInParentContentBox / GetPositionInWindow).
        bool fixedInParentContentBox = false;
        // See SetView
        UltraCanvasUIElement* view = nullptr;

    public:
        // ===== CONSTRUCTORS =====
        UltraCanvasScrollbar(const std::string& id, float x, float y, float w, float h,
                             ScrollbarOrientation orient = ScrollbarOrientation::Vertical);

        UltraCanvasScrollbar(const std::string& id, float w, float h,
                             ScrollbarOrientation orient = ScrollbarOrientation::Vertical)
            : UltraCanvasScrollbar(id, -1, -1, w, h, orient) {}

        UltraCanvasScrollbar(const std::string& id,
                             ScrollbarOrientation orient = ScrollbarOrientation::Vertical)
            : UltraCanvasScrollbar(id, -1, -1, -1, -1, orient) {}

        explicit UltraCanvasScrollbar(ScrollbarOrientation orient = ScrollbarOrientation::Vertical)
            : UltraCanvasScrollbar("", -1, -1, -1, -1, orient) {}

        virtual ~UltraCanvasScrollbar();

        // ===== ORIENTATION =====
        void SetOrientation(ScrollbarOrientation orient);

        ScrollbarOrientation GetOrientation() const { return orientation; }

        bool IsVertical() const { return orientation == ScrollbarOrientation::Vertical; }
        bool IsHorizontal() const { return orientation == ScrollbarOrientation::Horizontal; }

        // ===== STYLE =====
        void SetStyle(const ScrollbarStyle& newStyle);
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(ScrollbarStyle::FromTheme(theme, style)); }

        const ScrollbarStyle& GetStyle() const { return style; }
        ScrollbarStyle& GetStyleRef() { return style; }

        // ===== SCROLL PARAMETERS =====
        void SetScrollDimensions(int viewportSize, int contentSize);
        void SetViewportSize(int size);
        void SetContentSize(int size);

        int GetViewportSize() const { return scrollState.viewportSize; }
        int GetContentSize() const { return scrollState.contentSize; }

        // ===== SCROLL POSITION =====
        bool SetScrollPosition(int position);

        int GetScrollPosition() const { return scrollState.position; }
        // Scroll percentage (0.0 to 1.0)
        int GetScrollPositionPercent() const { return scrollState.maxPosition > 0 ?
                                                                         (float)scrollState.position / (float)scrollState.maxPosition : 0; }
        int GetMaxScrollPosition() const { return scrollState.maxPosition; }

        // ===== SCROLL OPERATIONS =====
        bool ScrollBy(int delta) {
            return SetScrollPosition(scrollState.position + delta);
        }

        // A finger dragging the content this bar scrolls, `finger` points
        // along the bar (positive: down or right). The content follows the
        // finger, so a finger moving up needs room further down. Whether it
        // can, and the move (UltraCanvasUIElement::ScrollByTouch).
        bool CanFollowFinger(int finger) const {
            if (finger < 0) return scrollState.position < scrollState.maxPosition;
            if (finger > 0) return scrollState.position > 0;
            return false;
        }
        bool FollowFinger(int finger) {
            return finger != 0 && ScrollBy(-finger);
        }

        bool ScrollToTop() {
            return SetScrollPosition(0);
        }

        bool ScrollToBottom() {
            return SetScrollPosition(scrollState.maxPosition);
        }

        bool ScrollToStart() {
            return SetScrollPosition(0);
        }

        bool ScrollToEnd() {
            return SetScrollPosition(scrollState.maxPosition);
        }

        bool ScrollLineUp() {
            return SmoothScrollBy(-style.scrollSpeed);
        }

        bool ScrollLineDown() {
            return SmoothScrollBy(style.scrollSpeed);
        }

        bool ScrollPageUp() {
            int pageAmount = (scrollState.viewportSize * style.pageScrollRatio) / 100;
            return SmoothScrollBy(-std::max(1, pageAmount));
        }

        bool ScrollPageDown() {
            int pageAmount = (scrollState.viewportSize * style.pageScrollRatio) / 100;
            return SmoothScrollBy(std::max(1, pageAmount));
        }

        // Scrolls wheelScrollLines line steps per wheel notch (delta = signed
        // notch count, positive = towards start), animated when smoothScrolling
        // is enabled.
        bool ScrollByWheel(int delta);
        // ... and by a wheel event's measured travel (event.WheelTravel()):
        // the same distance for a notch, the same share of it for a
        // fraction. A whole notch or more glides as ScrollByWheel does; a
        // touchpad's fraction is smooth as it comes and lands at once, unless
        // a glide is in flight, which it extends. Parts of a pixel are kept
        // for the next call.
        bool ScrollByTravel(float notches);
        // The scrollbar takes travel for the view it belongs to: the owner's
        // OnWheelTravel hands the event on, as its OnEvent hands on the wheel.
        bool OnWheelTravel(const UCEvent& event) override;

        // Animated scrolling. Successive calls accumulate: the delta is applied
        // to the pending animation target, so fast wheel notches add up instead
        // of restarting from the current position. Falls back to an immediate
        // jump when smoothScrolling is off.
        bool SmoothScrollBy(int delta);
        bool SmoothScrollTo(int targetPosition);
        bool IsScrollAnimating() const { return interactionState.isAnimating; }

        // ===== SCROLLABILITY =====
        bool IsScrollable() const {
            return scrollState.IsScrollable();
        }

        bool ShouldBeVisible() const {
            if (style.autoHide) {
                return IsScrollable() && IsVisible();
            }
            return IsVisible();
        }

        // ===== STATE ACCESS =====
        const ScrollbarScrollState& GetScrollState() const { return scrollState; }
        const ScrollbarInteractionState& GetInteractionState() const { return interactionState; }
        bool IsDragging() const { return interactionState.isDragging; }
        // The pointer is on it: its owner passes on the move that leaves it.
        bool IsPointedAt() const {
            return interactionState.trackHovered || interactionState.thumbHovered
                || interactionState.upArrowHovered || interactionState.downArrowHovered;
        }

        // ===== RECT ACCESS (for external positioning) =====
        // As last drawn, or as laid out by LayoutBar since.
        Rect2Di GetTrackRect() const { return bar.track; }
        Rect2Di GetThumbRect() const { return bar.thumb; }
        const ScrollbarGeometry& GetGeometry() const { return bar; }
        const ScrollbarGeometry& LayoutBar();

        void SetBounds(const Rect2Df& b) override;

        // ===== CONTAINER-CHROME PLACEMENT =====
        // When true, the owning container renders/hit-tests this scrollbar as fixed
        // chrome in its CONTENT box (offset by border+padding, NOT moved by the
        // container's scroll). GetPositionInWindow() mirrors that transform so
        // self-invalidation lands on the actual painted pixels. Left false for
        // scrollbars used as ordinary in-flow children (the generic walk is correct).
        void SetFixedInParentContentBox(bool v) { fixedInParentContentBox = v; }
        bool IsFixedInParentContentBox() const { return fixedInParentContentBox; }
        Point2Df GetPositionInWindow() const override;

        // The element that keeps this bar as part of itself and draws it at
        // the bar's bounds, without being its parent (a list, a tree, a menu):
        // what the pointer has to be over for a bar that shows only while
        // pointed at, and where the bar is in the window. The owner passes
        // itself and outlives the bar's place in a window. A bar in a
        // container needs none: its parent is the view.
        void SetView(UltraCanvasUIElement* owner) { view = owner; }

        // An event of that element, its pointer in the element's coordinates.
        // On the bar, or while its thumb is held, the bar answers it and the
        // result is OnEvent's; a pointer that has moved off a bar it was on
        // (or left the view) only ends the bar's stronger look.
        bool TakeFromView(const UCEvent& event);

        // ===== RENDERING =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // ===== EVENT HANDLING =====
        bool OnEvent(const UCEvent& event) override;
        // A finger's drag on the bar moves its thumb (UltraCanvasUIElement).
        bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override {
            (void)pressInWindow; (void)dx; (void)dy;
            return true;
        }
        bool HandleMouseWheel(const UCEvent& event);

    private:
        // ===== RENDERING HELPERS =====
        void RenderArrowButton(IRenderContext* ctx, bool isUpOrLeft);

        // ===== EVENT HANDLERS =====
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        bool HandleMouseLeave(const UCEvent& event);

        // ===== SMOOTH-SCROLL ANIMATION =====
        // Applies a position without cancelling the running animation (used by
        // the animation tick; SetScrollPosition cancels it first).
        bool ApplyScrollPosition(int position);
        void TickScrollAnimation();
        void CancelScrollAnimation();
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasScrollbar> CreateScrollbar(
            const std::string& id, float x, float y, float w, float h,
            ScrollbarOrientation orientation = ScrollbarOrientation::Vertical) {
        return std::make_shared<UltraCanvasScrollbar>(id, x, y, w, h, orientation);
    }

    inline std::shared_ptr<UltraCanvasScrollbar> CreateVerticalScrollbar(
            const std::string& id, float x, float y, float width, float height) {
        return std::make_shared<UltraCanvasScrollbar>(id, x, y, width, height,
                                                      ScrollbarOrientation::Vertical);
    }

    inline std::shared_ptr<UltraCanvasScrollbar> CreateHorizontalScrollbar(
            const std::string& id, float x, float y, float width, float height) {
        return std::make_shared<UltraCanvasScrollbar>(id, x, y, width, height,
                                                      ScrollbarOrientation::Horizontal);
    }

} // namespace UltraCanvas

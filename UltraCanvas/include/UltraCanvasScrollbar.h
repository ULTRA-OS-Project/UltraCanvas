// include/UltraCanvasScrollbar.h
// Standalone scrollbar UI control with full interaction support
// Version: 2.6.0 - ScrollByTravel / OnWheelTravel: a wheel event's measured travel scrolls its share
//                  of a notch, a touchpad's fraction at once
// Version: 2.5.0 - a finger's drag on a scrollbar is the bar's, never a scroll of the view around it;
//                  CanFollowFinger / FollowFinger for the views that scroll by a finger
// Version: 2.4.0 - FromTheme under a dark theme: a thumb mixed from the track toward the ink (visible, not
//                  the bright control-border grey it was)
// Version: 2.3.0 - ScrollbarStyle::FromTheme, ApplyTheme: a standalone bar follows the theme (an owner's
//                  bar takes the owner's FromTheme); a SetStyle by hand stops the following
// Version: 2.2.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTimer.h"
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

// ===== SCROLLBAR STYLE CONFIGURATION =====
    struct ScrollbarStyle {
        // Dimensions
        int trackSize = 16;
        int thumbMinSize = 20;
        int arrowButtonSize = 0;  // 0 = no arrow buttons

        // Track colors
        Color trackColor = Color(240, 240, 240, 255);
        Color trackHoverColor = Color(235, 235, 235, 255);
        Color trackBorderColor = Color(220, 220, 220, 255);

        // Thumb colors
        Color thumbColor = Color(192, 192, 192, 255);
        Color thumbHoverColor = Color(160, 160, 160, 255);
        Color thumbPressedColor = Color(128, 128, 128, 255);
        Color thumbBorderColor = Color(170, 170, 170, 255);

        // Arrow button colors (if enabled)
        Color arrowColor = Color(96, 96, 96, 255);
        Color arrowHoverColor = Color(64, 64, 64, 255);
        Color arrowPressedColor = Color(32, 32, 32, 255);
        Color arrowBackgroundColor = Color(240, 240, 240, 255);
        Color arrowBackgroundHoverColor = Color(220, 220, 220, 255);

        // Appearance options
        int thumbCornerRadius = 0;
        int trackCornerRadius = 0;
        bool showTrackBorder = false;
        bool showThumbBorder = false;

        // Custom handle (thumb) image. When thumbImagePath is non-empty the thumb is
        // drawn from this image (PNG or SVG) instead of the solid rounded rectangle.
        // The image is never stretched: it is scaled preserving its aspect ratio to
        // fit the thumb rect and centered within it, so the grip keeps its shape on
        // bars of any width and thumbs of any length. Leave empty for the default
        // solid thumb. SVG handles scale crisply.
        std::string thumbImagePath;
        // Optional orientation-specific handle image used for horizontal scrollbars.
        // When set it overrides thumbImagePath for horizontal bars, so a single style
        // can carry a vertical grip (thumbImagePath) and a matching horizontal grip
        // here. If left empty, horizontal bars fall back to thumbImagePath.
        std::string thumbImagePathHorizontal;

        // Behavior
        bool autoHide = false;
        int scrollSpeed = 20;       // Pixels per scroll step (one "line")
        int wheelScrollLines = 3;   // Line steps per wheel notch (Windows-like default)
        int pageScrollRatio = 90;   // Percentage of viewport for page scroll
        // Smooth scrolling: wheel, arrow-button and track-page scrolls animate
        // towards their target instead of jumping. Thumb dragging and
        // programmatic SetScrollPosition() stay immediate. Both follow the
        // app-wide defaults (UltraCanvasSmoothScroll.h) so one switch governs
        // the scrollbar-backed elements and the self-rendered views alike; a
        // style can still override either for a single bar.
        bool smoothScrolling = IsSmoothScrollingEnabled();
        int smoothScrollDuration = GetSmoothScrollDuration();  // milliseconds

        // The theme's roles over a base's own shape (sizes, radii, images,
        // behaviour) and the base's alpha on the track and the thumb: the
        // panel for the track with the hover fill and a hairline, the control
        // border for the thumb, faint and muted ink as it is hovered and
        // pressed, muted ink for the arrows on the panel; "scrollbar.track"
        // and "scrollbar.thumb" where a theme names them. Under a dark theme
        // the thumb is the track mixed a quarter of the way toward the ink
        // (a third, then nearly half, hovered and pressed), its border the
        // thumb itself: it shows without glaring
        static ScrollbarStyle FromTheme(const UltraCanvasTheme& theme, const ScrollbarStyle& base);
        static ScrollbarStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ScrollbarStyle()); }
        static ScrollbarStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }

        // ===== PRESET STYLES =====
        static ScrollbarStyle Default() {
            return ScrollbarStyle();
        }

        static ScrollbarStyle Modern() {
            ScrollbarStyle style;
            style.trackSize = 12;
            style.thumbMinSize = 30;
            style.arrowButtonSize = 0;
            style.trackColor = Color(245, 245, 245, 255);
            style.thumbColor = Color(180, 180, 180, 255);
            style.thumbHoverColor = Color(150, 150, 150, 255);
            style.thumbPressedColor = Color(120, 120, 120, 255);
            style.thumbCornerRadius = 6;
            style.trackCornerRadius = 6;
            style.autoHide = true;
            return style;
        }

        static ScrollbarStyle Minimal() {
            ScrollbarStyle style;
            style.trackSize = 8;
            style.thumbMinSize = 20;
            style.arrowButtonSize = 0;
            style.trackColor = Color(250, 250, 250, 200);
            style.thumbColor = Color(160, 160, 160, 200);
            style.thumbHoverColor = Color(130, 130, 130, 220);
            style.thumbPressedColor = Color(100, 100, 100, 255);
            style.thumbCornerRadius = 4;
            style.trackCornerRadius = 4;
            style.autoHide = true;
            return style;
        }

        static ScrollbarStyle Classic() {
            ScrollbarStyle style;
            style.trackSize = 16;
            style.thumbMinSize = 20;
            style.arrowButtonSize = 17;
            style.showTrackBorder = true;
            style.showThumbBorder = true;
            return style;
        }

        static ScrollbarStyle DropDown() {
            ScrollbarStyle style;
            style.trackSize = 10;
            style.thumbMinSize = 20;
            style.arrowButtonSize = 0;
            style.trackColor = Color(250, 250, 250, 200);
            style.thumbColor = Color(160, 160, 160, 200);
            style.thumbHoverColor = Color(130, 130, 130, 220);
            style.thumbPressedColor = Color(100, 100, 100, 255);
            style.thumbCornerRadius = 5;
            style.trackCornerRadius = 4;
            style.autoHide = false;
            return style;
        }
    };

// ===== APPLICATION-WIDE DEFAULT SCROLLBAR STYLE =====
// An application may set a single default scrollbar style that every element
// owning a scrollbar (containers, tree/list views, menus, dropdowns, ...) adopts
// for a consistent app-wide look. Element style structs initialise their
// scrollbarStyle from GetDefaultScrollbarStyleOr(<their own default>), so the
// default is only applied to elements and never to standalone UltraCanvasScrollbar
// instances created with an explicit style (e.g. the scrollbar showcase page).
// No default is set until an app calls SetDefaultScrollbarStyle, so framework
// behaviour is unchanged for callers that never opt in.
    void SetDefaultScrollbarStyle(const ScrollbarStyle& style);
    void ClearDefaultScrollbarStyle();
    bool HasDefaultScrollbarStyle();
    // Returns the app-wide default style if one has been set, otherwise fallback.
    ScrollbarStyle GetDefaultScrollbarStyleOr(const ScrollbarStyle& fallback);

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
        int dragStartScrollPos = 0;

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

        // Cached rectangles
        Rect2Di trackRect;
        Rect2Di thumbRect;
        Rect2Di upArrowRect;
        Rect2Di downArrowRect;
        bool layoutDirty = true;

        // Smooth-scroll animation (driven by an application timer)
        TimerId animationTimerId = InvalidTimerId;
        // The part of a pixel ScrollByTravel has not moved yet
        float travelResidual = 0.0f;
        std::chrono::steady_clock::time_point animationStartTime;

        // Set by the owning container: placed as fixed chrome in the parent's
        // content box (see SetFixedInParentContentBox / GetPositionInWindow).
        bool fixedInParentContentBox = false;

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

        // ===== RECT ACCESS (for external positioning) =====
        Rect2Di GetTrackRect() const { return trackRect; }
        Rect2Di GetThumbRect() const { return thumbRect; }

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
        // ===== LAYOUT =====
        void UpdateVerticalLayout(const Rect2Di& bounds);
        void UpdateHorizontalLayout(const Rect2Di& bounds);
        void UpdateThumbRect();

        // ===== RENDERING HELPERS =====
        void RenderTrack(IRenderContext* ctx);
        void RenderThumb(IRenderContext* ctx);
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

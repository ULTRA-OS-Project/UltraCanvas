// include/UltraCanvasContainer.h
// Container component with scrollbars and child element management.
// Children storage lives in CSSLayout::Element (inherited via UltraCanvasUIElement);
// this class provides typed UI accessors over that storage.
// Version: 4.13.0 - the scrollbars in the theme's shape (ScrollbarStyle::Gutter); nothing drawn in the
//                  corner between two bars
// Version: 4.12.0 - OnWheelTravel: a wheel event's measured travel scrolls the container, a
//                   touchpad's fraction as it comes (ScrollByWheelTravel for a derived class)
// Version: 4.11.0 - ForgetDestroyedWindow reaches its scrollbars too
// Version: 4.10.0 - a finger's drag scrolls it (CanScrollByTouch / ScrollByTouch); its own
//                   scrollbar keeps a drag that starts on it (ClaimsTouchDrag)
// Version: 4.9.0 - ContainerStyle::FromTheme, ApplyTheme: a container's scrollbars follow the theme; the
//                  constructor tail of a container that follows by default
// Version: 4.8.1 - the wheel scrolls a container whose bar autoShowScrollbars showed, not only a forced one
// Version: 4.8.0 - the corner between two showing scrollbars is painted in the
//                  track's colour, not left to whatever is beneath
// Version: 4.7.0 - children are laid out clear of a showing vertical scrollbar
// Version: 4.6.0 - OnThemeChanged reaches every child
// Version: 4.5.0 - FinishArrange for subclasses that place their own children
// Version: 4.4.0 - ContainerStyle::clipChildren (false: CSS overflow: visible)
// Version: 4.3.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasScrollbar.h"
#include "UltraCanvasSpacer.h"
#include <vector>
#include <memory>
#include <functional>
#include <algorithm>

namespace UltraCanvas {
    class UltraCanvasWindowBase;

// ===== CONTAINER STYLES =====
    struct ContainerStyle {
        // Children are drawn clipped to the content area (the default), or -
        // false, CSS's overflow: visible - wherever they reach, a child that
        // is wider than its box drawing past it (only the clip of the
        // containers around applies). HTML boxes use false.
        bool clipChildren = true;

        // Scrolling behavior.
        //
        // OFF by default: a container arranges its children, and most of them
        // are laid out to fit - a form row, a button bar, a toolbar strip, a
        // card, a pane split by the layout. For those a scrollbar is never the
        // answer to anything. It only ever appeared because the content came
        // out a pixel or two larger than the box, and then it made things
        // worse, because the bar it raises narrows the viewport by its own
        // track size and so fabricates an overflow on the other axis too: a
        // pair of bars, drawn over the very row they were meant to be laying
        // out. That went wrong often enough to be written down three times in
        // this tree - the window's own style, the eBook reader's nested
        // blocks, and the form grid - and a dozen call sites turned it off by
        // hand before it could happen to them.
        //
        // A container that really is a viewport onto taller content says so:
        // CreateScrollableContainer(), or `autoShowScrollbars = true` (plus
        // the per-axis flags below). That is a handful of places, and each of
        // them is a deliberate scroll view rather than an accident of two
        // pixels.
        bool autoShowScrollbars = false;
        // Per-axis refinement, consulted only once autoShowScrollbars is on.
        // Lets a pane whose content reflows to its width (e.g. book text) opt
        // out of the horizontal bar: when the vertical scrollbar appears it
        // narrows the viewport by its track size, which would otherwise
        // fabricate a track-sized horizontal overflow of content that was laid
        // out against the full width.
        // When the vertical bar shows, the children are laid out a track
        // narrower, clear of it (as CSS overflow:auto), not under it.
        bool autoShowVerticalScrollbar = true;
        bool autoShowHorizontalScrollbar = true;
        bool forceShowVerticalScrollbar = false;
        bool forceShowHorizontalScrollbar = false;

        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        // The theme over a base's own behaviour (clipping and scrolling
        // flags): the scrollbars from ScrollbarStyle::FromTheme. A
        // container's own background is the window's or the element's
        // business, not the style's
        static ContainerStyle FromTheme(const UltraCanvasTheme& theme, const ContainerStyle& base);
        static ContainerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ContainerStyle()); }
        static ContainerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };


    class UltraCanvasContainer : public UltraCanvasUIElement {
    private:
        // Content area management
        bool internalLayoutValid = false;

        // Callbacks
        std::function<void(int, int)> onScrollChanged;
        std::function<void(UltraCanvasUIElement *)> onChildAdded;
        std::function<void(UltraCanvasUIElement *)> onChildRemoved;
    protected:
        // Scrollbar components (using new unified scrollbar)
        std::unique_ptr<UltraCanvasScrollbar> verticalScrollbar;
        std::unique_ptr<UltraCanvasScrollbar> horizontalScrollbar;

        ContainerStyle style;

    public:
        // ===== CONSTRUCTOR & DESTRUCTOR =====
        UltraCanvasContainer(const std::string &id, float x, float y, float w, float h)
                : UltraCanvasUIElement(id, x, y, w, h) {
            CreateScrollbars();
            ApplyThemeIfFollowing();
        }

        UltraCanvasContainer(const std::string &id, float w, float h)
                : UltraCanvasContainer(id, -1, -1, w, h) {}

        explicit UltraCanvasContainer(const std::string &id)
                : UltraCanvasContainer(id, -1, -1, -1, -1) {}

//        virtual ~UltraCanvasContainer();

        // ===== CHILD MANAGEMENT =====
        void AddChild(std::shared_ptr<UltraCanvasUIElement> child);
        // Pins a child to an exact rectangle in this container's local space.
        // Use this rather than SetBounds() for a child a self-rendered widget
        // positions itself (an inline editor over a field or a cell): SetBounds
        // only writes finalBounds, which the next layout pass overwrites — and
        // a child that re-clamps on a width change, as UltraCanvasTextInput
        // does with its horizontal scroll, is left showing the wrong slice of
        // its content. This writes the CSS position and size the engine
        // resolves from, so the rectangle survives Arrange.
        void PlaceChildAt(const std::shared_ptr<UltraCanvasUIElement>& child,
                          const Rect2Df& r);
        void RemoveChild(std::shared_ptr<UltraCanvasUIElement> child);
        void ClearChildren();
        bool HasChild(UltraCanvasUIElement* elem);

        // Materializes a typed view over the engine's children vector.
        // One allocation per call; intended for occasional iteration and
        // legacy code. Performance-sensitive code should iterate
        // CSSLayout::Element::Children() directly with static_pointer_cast.
        std::vector<std::shared_ptr<UltraCanvasUIElement>> GetChildren() const {
            const auto& src = Children();
            std::vector<std::shared_ptr<UltraCanvasUIElement>> out;
            out.reserve(src.size());
            for (auto& c : src) {
                out.push_back(std::static_pointer_cast<UltraCanvasUIElement>(c));
            }
            return out;
        }

        size_t GetChildCount() const { return Children().size(); }

        UltraCanvasUIElement *FindChildById(const std::string &id);
        UltraCanvasUIElement *FindElementAtPoint(const Point2Df &pos, bool interactiveElementOnly = false);

        // ===== SPACERS (replace old AddSpacing / AddStretch) =====
        // Fixed-size spacer (use as inline gap between specific children).
        std::shared_ptr<UltraCanvasSpacer> AddSpacer(float size);
        // Zero-size spacer with flex-grow; absorbs slack on the main axis.
        std::shared_ptr<UltraCanvasSpacer> AddStretchSpacer(float grow = 1.0f);

        // ===== ENHANCED SCROLLING FUNCTIONS =====
        bool ScrollByVertical(int delta);
        bool ScrollByHorizontal(int delta);
        bool ScrollToVertical(int position);
        bool ScrollToHorizontal(int position);

        // Enhanced scroll position queries
        const UltraCanvasScrollbar &GetVerticalScrollBar() const { return *verticalScrollbar.get(); }
        const UltraCanvasScrollbar &GetHorizontalScrollBar() const { return *horizontalScrollbar.get(); }

        int GetHorizontalScrollPosition() { return horizontalScrollbar->GetScrollPosition(); }
        int GetVerticalScrollPosition() { return verticalScrollbar->GetScrollPosition(); }

        // ===== ENHANCED SCROLLBAR VISIBILITY =====
        void SetShowVerticalScrollbar(bool show);
        void SetShowHorizontalScrollbar(bool show);

        Rect2Di GetVisibleChildBounds(const Rect2Di &childBounds);
        bool IsChildVisible(UltraCanvasUIElement *child);

        void SetBounds(const Rect2Df &bounds) override;

        Rect2Di GetContentArea(); // zero based rectangle without container offset

        static Rect2Di GetChildRect(UltraCanvasUIElement& elem); // get rect of child element in parent coordinates

        // SetContainerStyle is behaviour (clipping, scrolling), not a look: it
        // does not stop the following, so a derived element that turns its
        // scrollbars off in its constructor still follows the theme
        void SetContainerStyle(const ContainerStyle &newStyle);
        // The theme's scrollbars; a derived element with a look of its own
        // overrides this and themes its own parts
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetContainerStyle(ContainerStyle::FromTheme(theme, style)); }
        const ContainerStyle &GetContainerStyle() const { return style; }

        // ===== ENHANCED EVENT CALLBACKS =====
        void SetScrollChangedCallback(std::function<void(int, int)> callback) {
            onScrollChanged = callback;
        }

        void SetChildAddedCallback(std::function<void(UltraCanvasUIElement *)> callback) {
            onChildAdded = callback;
        }

        void SetChildRemovedCallback(std::function<void(UltraCanvasUIElement *)> callback) {
            onChildRemoved = callback;
        }

        // ===== LAYOUT MANAGEMENT =====
        void InvalidateLayout() override {
            CSSLayout::Element::InvalidateLayout();
            internalLayoutValid = false;
            RequestRedraw();
        }

        // ===== OVERRIDDEN ELEMENT METHODS =====
        void Render(IRenderContext *ctx, const Rect2Df& dirtyRect) override;

        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        bool OnEvent(const UCEvent &event) override;
        // A wheel event's measured travel scrolls the container by its
        // scrollbars, a touchpad's fraction as it comes (ScrollByWheelTravel).
        // Only a container itself answers: a class derived from it may count
        // the wheel in steps in its OnEvent - zoom, turn a page - which
        // travel taken here would never reach. Such a class that scrolls by
        // the container's bars opts in:
        //   bool OnWheelTravel(const UCEvent& e) override { return ScrollByWheelTravel(e); }
        bool OnWheelTravel(const UCEvent &event) override;
        // The theme reaches every child
        void OnThemeChanged(const UltraCanvasTheme& theme) override {
            UltraCanvasUIElement::OnThemeChanged(theme);
            for (auto& child : GetChildren()) if (child) child->OnThemeChanged(theme);
        }

        void SetWindow(UltraCanvasWindowBase *win) override;
        // Its children, and its two scrollbars, which are not among them.
        void ForgetDestroyedWindow() override;
        bool SetFocus(bool on) override;

        // ===== FINGER-DRAG SCROLLING (UltraCanvasUIElement) =====
        // Along the axes the wheel scrolls (a forced bar, or one
        // autoShowScrollbars showed); a drag that starts on a showing
        // scrollbar is the bar's.
        bool CanScrollByTouch(int dx, int dy) const override;
        bool ScrollByTouch(int dx, int dy) override;
        bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;

    protected:
        // Arrange()'s post-layout steps (z-order, scroll ranges) for a subclass
        // that places its children itself after ArrangeOwnBox().
        void FinishArrange();

    private:
        // ===== INTERNAL METHODS =====
        void UpdateScrollability();
        void UpdateContentSize();

        // Event handling helpers
        bool HandleScrollbarEvents(const UCEvent &event);
        bool HandleScrollWheel(const UCEvent &event);
    protected:
        // The travel to the scrollbar that takes the wheel: the vertical
        // one, or the horizontal one with Shift - as HandleScrollbarEvents
        // routes a MouseWheel event.
        bool ScrollByWheelTravel(const UCEvent &event);
    private:
        // Whether the wheel - and a finger - scroll this axis: its bar is
        // forced, or autoShowScrollbars showed it.
        bool ScrollsVertically() const;
        bool ScrollsHorizontally() const;

        // Scrolling helpers
        void OnScrollChanged();

        // ===== SCROLLBAR CREATION =====
        void CreateScrollbars();
        void ApplyStyleToScrollbars();

        // ===== RENDERING HELPERS =====
        void RenderScrollbars(IRenderContext *ctx, const Rect2Df& dirtyRect);
        // The square where the two tracks would meet, when both scrollbars
        // show: painted in the track's colour, so it reads as part of them.

        void SortChildrenByZOrder();
    };

// ===== ENHANCED FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasContainer> CreateContainer(
            const std::string& id, float x = 0, float y = 0, float w = 0, float h = 0) {
        return std::make_shared<UltraCanvasContainer>(id, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasContainer> CreateScrollableContainer(
            const std::string& id, float x, float y, float w, float h,
            bool enableVertical = true, bool enableHorizontal = false) {
        auto container = std::make_shared<UltraCanvasContainer>(id, x, y, w, h);

        ContainerStyle style = container->GetContainerStyle();
        style.forceShowVerticalScrollbar = enableVertical;
        style.forceShowHorizontalScrollbar = enableHorizontal;
        style.autoShowScrollbars = true;
        container->SetContainerStyle(style);

        return container;
    }

} // namespace UltraCanvas

// UltraCanvasContainer.cpp
// Container with scrollbars and child management. Child storage lives on
// CSSLayout::Element (via UltraCanvasUIElement); we iterate it through
// Children() and static_pointer_cast each element to UltraCanvasUIElement.
// Version: 4.12.0 - OnWheelTravel, ScrollByWheelTravel: a wheel event's measured travel scrolls by the
//                   container's scrollbars
// Version: 4.11.2 - a child of an unclipped container (clipChildren = false) is found under the pointer
//                   wherever it is drawn: one in the padding was drawn there and never hovered
// Version: 4.11.1 - FindElementAtPoint asks a child's Contains, not only its rectangle: a layer that
//                   answers in places, a separator or a spacer lets the rest through
// Version: 4.11.0 - ForgetDestroyedWindow: the children and the two scrollbars
// Version: 4.10.0 - a finger's drag scrolls it (CanScrollByTouch / ScrollByTouch), along the
//                   axes the wheel scrolls; a drag that starts on its scrollbar is the bar's
// Version: 4.8.1 - the wheel scrolls a container whose bar autoShowScrollbars showed, not only a forced one
// Version: 4.7.0 - with a vertical scrollbar showing, the children are laid out
//                 a track narrower: they were laid out across the full width
//                 and clipped a track short, so the right edge of every row
//                 (a right-aligned value, a slider's end) sat under the bar
// Version: 4.3.3 - a re-layout keeps the scroll position of a container scrolled to its
//                 end: UpdateScrollability set the ranges for a viewport measured with
//                 the scrollbars hidden too, which clamped the position a track short
// Version: 4.3.2 - AddSpacer's comment: the spacer keeps its size on the cross
//                 axis too (a set size outranks the container's stretch)
// Version: 4.3.1 - a scroll repaints 2px past the container's box, so the fringe of
//                 text at its edge is painted over (a dotted column beside
//                 scrolled text, slivers below it); FinishArrange
// Version: 4.3.0 - clipChildren = false draws children unclipped (overflow: visible)
// Version: 4.2.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasElementDebug.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <typeinfo>

namespace UltraCanvas {
    namespace {
        // How far past its box a scrolled container repaints (see OnScrollChanged).
        constexpr float kScrollRepaintMargin = 2.0f;
    }

    using namespace CSSLayout;

    // Local helper: every child of a Container is actually a UI element.
    static inline UltraCanvasUIElement* asUI(const std::shared_ptr<CSSLayout::Element>& c) {
        return static_cast<UltraCanvasUIElement*>(c.get());
    }

//    UltraCanvasContainer::~UltraCanvasContainer() = default;

    void UltraCanvasContainer::SetWindow(UltraCanvasWindowBase *win) {
        UltraCanvasUIElement::SetWindow(win);
        for (auto& c : Children()) {
            asUI(c)->SetWindow(win);
        }
        horizontalScrollbar->SetWindow(win);
        verticalScrollbar->SetWindow(win);
    }

    void UltraCanvasContainer::ForgetDestroyedWindow() {
        UltraCanvasUIElement::ForgetDestroyedWindow();
        if (horizontalScrollbar) horizontalScrollbar->ForgetDestroyedWindow();
        if (verticalScrollbar) verticalScrollbar->ForgetDestroyedWindow();
    }

    // if container unfocused then child elements also unfocused
    bool UltraCanvasContainer::SetFocus(bool on) {
        if (UltraCanvasUIElement::SetFocus(on)) {
            return true;
        }
        if (!on) {
            if (window) {
                UltraCanvasUIElement* focusedElem = window->GetFocusedElement();
                if (focusedElem) {
                    if (focusedElem->IsDescendantOf(this)) {
                        window->ClearFocus();
                        return true;
                    }
                }
            }
        }
        return false;
    }


    void UltraCanvasContainer::Arrange(const Rect2Df& finalRect, const LayoutContext& ctx) {
        UltraCanvasUIElement::Arrange(finalRect, ctx);
        FinishArrange();

        // Whether a vertical scrollbar shows is known only once the children
        // are placed, and it takes a track's width from the content area
        // (GetContentArea, the clip). Lay them out again with that strip kept
        // free, so nothing sits under the bar: as CSS overflow:auto does.
        // Narrower content is only ever taller, so the bar stays and this
        // second pass is the last.
        if (verticalScrollbar && verticalScrollbar->IsVisible()) {
            const CSSLayout::Dimension savedRight = box.padding.right;
            box.padding.right = CSSLayout::Dimension::Px(GetPaddingRight() + style.scrollbarStyle.trackSize);
            UltraCanvasUIElement::Arrange(finalRect, ctx);
            box.padding.right = savedRight;
            FinishArrange();   // the ranges and the bars, against the real padding
        }
    }

    void UltraCanvasContainer::FinishArrange() {
        // Post-layout housekeeping (z-order sort, scrollbar dimensions).
        SortChildrenByZOrder();
        UpdateScrollability();

        internalLayoutValid = true;
    }

    // ===== RENDERING IMPLEMENTATION =====

    void UltraCanvasContainer::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        UltraCanvasUIElement::Render(ctx, dirtyRect);

        auto ca = GetContentArea();
        auto hsroll = GetHorizontalScrollPosition();
        auto vsroll = GetVerticalScrollPosition();

        for (auto& c : Children()) {
            UltraCanvasUIElement* child = asUI(c);
            if (!child || !child->IsVisible()) continue;
            if (child->isPopup) continue;

            // Child finalBounds are border-box-relative to this container's own
            // origin (the CSS engine places in-flow children at border+padding+pos),
            // so we do NOT re-add the content origin (ca.x/ca.y) here — that would
            // double-count this container's left/top border+padding. The render ctx
            // is already translated to this container's top-left; ca is still used
            // below to clip children to the content area.
            Rect2Di adjustedChildBounds = child->GetBounds();
            adjustedChildBounds.x = adjustedChildBounds.x - hsroll;
            adjustedChildBounds.y = adjustedChildBounds.y - vsroll;

            // overflow: visible - no clip of this container's own; what is
            // outside the clip already in force is still not drawn.
            if (!style.clipChildren) {
                ctx->PushState();
                ctx->Translate(adjustedChildBounds.TopLeft());
                Rect2Di childDirty(dirtyRect.x - adjustedChildBounds.x,
                                   dirtyRect.y - adjustedChildBounds.y,
                                   dirtyRect.width, dirtyRect.height);
                child->Render(ctx, childDirty);
                ctx->PopState();
                continue;
            }

            Rect2Di contentAreaIntersection;
            if (!adjustedChildBounds.Intersects(ca, contentAreaIntersection)) continue;
            // Skip children whose drawn area doesn't touch the dirty region.
            if (!contentAreaIntersection.Intersects(dirtyRect)) continue;

            ctx->PushState();
            ctx->ClipRect(Rect2Di(contentAreaIntersection.x - 1, contentAreaIntersection.y - 1, contentAreaIntersection.width + 2,
                                  contentAreaIntersection.height + 2));
            ctx->Translate(adjustedChildBounds.TopLeft());

            // Translate dirtyRect into the child's local space — must use the
            // same compound offset we just translated ctx by.
            Rect2Di childDirty(dirtyRect.x - adjustedChildBounds.x,
                               dirtyRect.y - adjustedChildBounds.y,
                               dirtyRect.width, dirtyRect.height);
            child->Render(ctx, childDirty);
            ctx->PopState();
        }

        ctx->PushState();
        RenderScrollbars(ctx, dirtyRect);
        ctx->PopState();
    }

    void UltraCanvasContainer::RenderScrollbars(IRenderContext *ctx, const Rect2Df& dirtyRect) {
        int localContentX = GetBorderLeftWidth() + GetPaddingLeft();
        int localContentY = GetBorderTopWidth()  + GetPaddingTop();

        auto renderScrollbar = [&](UltraCanvasScrollbar* sb) {
            auto sbBounds = sb->GetBounds();
            Point2Df compoundOffset(sbBounds.x + localContentX, sbBounds.y + localContentY);
            Rect2Df sbDirty(dirtyRect.x - compoundOffset.x,
                            dirtyRect.y - compoundOffset.y,
                            dirtyRect.width, dirtyRect.height);
            ctx->PushState();
            ctx->Translate(compoundOffset);
            sb->Render(ctx, sbDirty);
            ctx->PopState();
        };

        if (verticalScrollbar->IsVisible()) {
            renderScrollbar(verticalScrollbar.get());
        }

        if (horizontalScrollbar->IsVisible()) {
            renderScrollbar(horizontalScrollbar.get());
        }

        if (verticalScrollbar->IsVisible() && horizontalScrollbar->IsVisible()) {
            RenderCorner(ctx);
        }
    }

// ===== EVENT HANDLING IMPLEMENTATION =====
    bool UltraCanvasContainer::OnEvent(const UCEvent& event) {
        if (UltraCanvasUIElement::OnEvent(event)) {
            return true;
        }
        if (HandleScrollbarEvents(event)) {
            return true;
        }
        if (event.type == UCEventType::MouseMove || event.type == UCEventType::MouseEnter || event.type == UCEventType::MouseLeave) {
            return true;
        }
        return false;
    }

// ===== PRIVATE IMPLEMENTATION METHODS =====

    void UltraCanvasContainer::UpdateScrollability() {
        // Children's finalBounds are in this container's BORDER-BOX frame (the CSS
        // engine places them at border+padding+pos). The viewport compared against
        // below (clientRect = GetContentArea()) is the CONTENT box. Measure each
        // child's extent from the content-box origin so content-size and
        // viewport-size share a frame; otherwise the top/left border+padding
        // inflates content-size and a spurious scrollbar appears (the legend's 1px
        // top border made content 1px taller than the viewport, pushing the bottom
        // row out and triggering a vertical scrollbar).
        const float originX = GetBorderLeftWidth() + GetPaddingLeft();
        const float originY = GetBorderTopWidth()  + GetPaddingTop();

        float maxRight = 0;
        float maxBottom = 0;

        for (auto& c : Children()) {
            UltraCanvasUIElement* child = asUI(c);
            if (!child || !child->IsVisible()) continue;
            if (child->isPopup) continue;

            Rect2Df childBounds = child->GetBounds();
            maxRight  = std::max(maxRight,  (childBounds.x - originX) + childBounds.width);
            maxBottom = std::max(maxBottom, (childBounds.y - originY) + childBounds.height);
        }
        verticalScrollbar->SetVisible(style.forceShowVerticalScrollbar);
        horizontalScrollbar->SetVisible(style.forceShowHorizontalScrollbar);

        // Whether an axis scrolls, against a viewport (what SetScrollDimensions
        // makes of these sizes: IsScrollable once they are set).
        const int contentW = std::max(1, static_cast<int>(maxRight));
        const int contentH = std::max(1, static_cast<int>(maxBottom));
        auto scrollsX = [contentW](const Rect2Di& r) { return contentW > std::max(1, r.width); };
        auto scrollsY = [contentH](const Rect2Di& r) { return contentH > std::max(1, r.height); };

        if (style.autoShowScrollbars) {
            auto clientRect = GetContentArea();
            verticalScrollbar->SetVisible(style.autoShowVerticalScrollbar && scrollsY(clientRect));
            horizontalScrollbar->SetVisible(style.autoShowHorizontalScrollbar && scrollsX(clientRect));

            auto newClientRect = GetContentArea();
            if (newClientRect != clientRect) {
                verticalScrollbar->SetVisible(style.autoShowVerticalScrollbar && scrollsY(newClientRect));
                horizontalScrollbar->SetVisible(style.autoShowHorizontalScrollbar && scrollsX(newClientRect));
            }
        }

        // The scroll ranges are set once, for the FINAL content area (with the
        // final scrollbar visibility applied), so each range matches what
        // GetContentArea() returns at render time: the last trackSize px of
        // content can scroll out from behind the opposite scrollbar instead
        // of staying hidden under it. Setting a range also clamps the scroll
        // position to it, which is why the provisional viewports above are
        // only measured, never set: with the scrollbars hidden the viewport is
        // a track larger, and a container scrolled to its end lost a
        // scrollbar's thickness of scroll at every re-layout (UltraPaint's
        // side panel jumped 16 px when a layer was clicked).
        auto finalRect = GetContentArea();
        horizontalScrollbar->SetScrollDimensions(finalRect.width, maxRight);
        verticalScrollbar->SetScrollDimensions(finalRect.height, maxBottom);

        int trackSize = style.scrollbarStyle.trackSize;
        int contentWidth  = GetWidth()  - GetTotalBorderHorizontal() - GetTotalPaddingHorizontal();
        int contentHeight = GetHeight() - GetTotalBorderVertical()   - GetTotalPaddingVertical();
        int padAreaWidth  = GetWidth()  - GetTotalBorderHorizontal();
        int padAreaHeight = GetHeight() - GetTotalBorderVertical();

        if (verticalScrollbar->IsVisible()) {
            int sbX = contentWidth + GetPaddingRight() - trackSize;
            int sbY = -GetPaddingTop();
            int sbHeight = padAreaHeight;

            if (horizontalScrollbar->IsVisible()) {
                sbHeight -= trackSize;
            }

            verticalScrollbar->SetBounds(Rect2Di(sbX, sbY, trackSize, sbHeight));
        }
        if (horizontalScrollbar->IsVisible()) {
            int sbX = -GetPaddingLeft();
            int sbY = contentHeight + GetPaddingBottom() - trackSize;
            int sbWidth = padAreaWidth;

            if (verticalScrollbar->IsVisible()) {
                sbWidth -= trackSize;
            }

            horizontalScrollbar->SetBounds(Rect2Di(sbX, sbY, sbWidth, trackSize));
        }
    }


    Rect2Di UltraCanvasContainer::GetContentArea() {
        auto rect = GetLocalContentRect();

        if (verticalScrollbar->IsVisible()) {
            rect.width -= style.scrollbarStyle.trackSize;
        }

        if (horizontalScrollbar->IsVisible()) {
            rect.height -= style.scrollbarStyle.trackSize;
        }

        rect.width  = std::max(0.0f, rect.width);
        rect.height = std::max(0.0f, rect.height);
        return rect;
    }

    bool UltraCanvasContainer::HandleScrollWheel(const UCEvent& event) {
        if (event.type != UCEventType::MouseWheel) return false;
        int contentX = GetBorderLeftWidth() + GetPaddingLeft();
        int contentY = GetBorderTopWidth()  + GetPaddingTop();
        int contentW = GetWidth()  - (GetTotalBorderHorizontal() + GetTotalPaddingHorizontal());
        int contentH = GetHeight() - (GetTotalBorderVertical()   + GetTotalPaddingVertical());
        if (!Rect2Di(contentX, contentY, contentW, contentH).Contains(event.pointer)) return false;

        // The wheel moves an axis that has a bar: forced, or shown by
        // autoShowScrollbars because the content is taller than the box.
        // Until 4.8.1 only the forced one answered, so an auto-shown list
        // (the store's pages, a settings form) could be dragged by its bar
        // but not rolled.
        const bool scrollsX = ScrollsHorizontally();
        const bool scrollsY = ScrollsVertically();
        if (event.shift && scrollsX) {
            horizontalScrollbar->ScrollByWheel(event.wheelDelta);
            return true;
        } else if (scrollsY) {
            verticalScrollbar->ScrollByWheel(event.wheelDelta);
            return true;
        }
        return false;
    }

    bool UltraCanvasContainer::OnWheelTravel(const UCEvent& event) {
        if (typeid(*this) != typeid(UltraCanvasContainer)) return false;
        return ScrollByWheelTravel(event);
    }

    bool UltraCanvasContainer::ScrollByWheelTravel(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;
        if (verticalScrollbar->IsVisible() && verticalScrollbar->OnWheelTravel(event)) return true;
        if (horizontalScrollbar->IsVisible() && horizontalScrollbar->OnWheelTravel(event)) return true;
        return false;
    }

    bool UltraCanvasContainer::HandleScrollbarEvents(const UCEvent& event) {
        if (!Contains(event.pointer) && !verticalScrollbar->IsDragging() && !horizontalScrollbar->IsDragging()) {
            return false;
        }
        bool handled = false;

        int localContentX = GetBorderLeftWidth() + GetPaddingLeft();
        int localContentY = GetBorderTopWidth()  + GetPaddingTop();

        auto scrollbarLocalBounds = [&](UltraCanvasScrollbar* sb) {
            auto b = sb->GetBounds();
            return Rect2Di(b.x + localContentX, b.y + localContentY, b.width, b.height);
        };

        auto dispatchToScrollbar = [&](UltraCanvasScrollbar* sb) {
            UCEvent localEvent = event;
            auto sbLocal = scrollbarLocalBounds(sb);
            localEvent.pointer = event.pointer - sbLocal.TopLeft();
            return sb->OnEvent(localEvent);
        };

        if (verticalScrollbar->IsVisible()) {
            if (scrollbarLocalBounds(verticalScrollbar.get()).Contains(event.pointer) ||
                verticalScrollbar->IsDragging() ||
                event.type == UCEventType::MouseWheel || event.type == UCEventType::MouseLeave) {
                if (dispatchToScrollbar(verticalScrollbar.get())) {
                    handled = true;
                }
            }
        }

        if (!handled && horizontalScrollbar->IsVisible()) {
            if (scrollbarLocalBounds(horizontalScrollbar.get()).Contains(event.pointer) ||
                horizontalScrollbar->IsDragging() ||
                event.type == UCEventType::MouseWheel || event.type == UCEventType::MouseLeave) {
                if (dispatchToScrollbar(horizontalScrollbar.get())) {
                    handled = true;
                }
            }
        }

        return handled;
    }

    void UltraCanvasContainer::OnScrollChanged() {
        // Repaint a little past the container's own box. Text drawn at the
        // edge of the view leaves its anti-aliased fringe in the pixel beside
        // it, and a repaint of exactly the box never painted that pixel over
        // again: scrolling built up a dotted column of glyph edges beside the
        // text and slivers of the line scrolled past the bottom edge.
        InvalidateRect(Rect2Df(-kScrollRepaintMargin, -kScrollRepaintMargin,
                               GetWidth() + 2 * kScrollRepaintMargin,
                               GetHeight() + 2 * kScrollRepaintMargin));

        if (onScrollChanged) {
            onScrollChanged(horizontalScrollbar->GetScrollPosition(), verticalScrollbar->GetScrollPosition());
        }
    }

    void UltraCanvasContainer::AddChild(std::shared_ptr<UltraCanvasUIElement> child) {
        if (!child) return;

        auto* prevContainer = child->GetParentContainer();
        if (prevContainer) {
            if (prevContainer == this) {
                // Already a child — move to back to maintain "last added is on top".
                // CSSLayout::Element doesn't expose a reorder primitive, so the
                // cheap path is: remove + re-add.
                CSSLayout::Element::RemoveChild(child.get());
                CSSLayout::Element::AddChild(std::static_pointer_cast<CSSLayout::Element>(child));
                return;
            } else {
                prevContainer->RemoveChild(child);
            }
        }

        // Engine bookkeeping: sets parent, pushes into the inherited children vector,
        // bubbles InvalidateLayout up the engine tree.
        CSSLayout::Element::AddChild(std::static_pointer_cast<CSSLayout::Element>(child));
        child->SetWindow(GetWindow());

        if (onChildAdded) {
            onChildAdded(child.get());
        }
        InvalidateLayout();
    }

    void UltraCanvasContainer::PlaceChildAt(
            const std::shared_ptr<UltraCanvasUIElement>& child, const Rect2Df& r) {
        if (!child || r.width <= 0 || r.height <= 0) return;
        Rect2Df have = child->GetBounds();
        if (have.x == r.x && have.y == r.y &&
            have.width == r.width && have.height == r.height) {
            return;                      // already there: no layout churn
        }
        child->SetElementAbsolutePosition(Point2Df(r.x, r.y));
        child->SetElementSize(Size2Df(r.width, r.height));
    }

    void UltraCanvasContainer::RemoveChild(std::shared_ptr<UltraCanvasUIElement> child) {
        if (!child) return;
        // Check the child is actually ours before tearing it down.
        bool found = false;
        for (auto& c : Children()) {
            if (c.get() == child.get()) { found = true; break; }
        }
        if (!found) return;

        child->SetWindow(nullptr);
        CSSLayout::Element::RemoveChild(child.get());

        InvalidateLayout();

        if (onChildRemoved) {
            onChildRemoved(child.get());
        }
    }

    void UltraCanvasContainer::ClearChildren() {
        for (auto& c : Children()) {
            asUI(c)->SetWindow(nullptr);
        }
        CSSLayout::Element::ClearChildren();
        verticalScrollbar->SetScrollPosition(0);
        horizontalScrollbar->SetScrollPosition(0);
        horizontalScrollbar->SetScrollDimensions(0, 0);
        InvalidateLayout();
    }

    std::shared_ptr<UltraCanvasSpacer> UltraCanvasContainer::AddSpacer(float size) {
        // Fixed-size spacer. Works in both row and column flex containers:
        // for Row, the main-axis (width) is `size`; for Column, the main-axis
        // (height) is `size`. We set both axes so the spacer is `size` square
        // regardless of orientation; a set size is kept even where the
        // container stretches, so in a row it is also `size` tall.
        auto sp = std::make_shared<UltraCanvasSpacer>(size, size, 0.0f);
        AddChild(sp);
        return sp;
    }

    std::shared_ptr<UltraCanvasSpacer> UltraCanvasContainer::AddStretchSpacer(float grow) {
        // Zero-size, flex-grow=grow. Absorbs main-axis slack.
        auto sp = std::make_shared<UltraCanvasSpacer>(0.0f, 0.0f, grow);
        AddChild(sp);
        return sp;
    }

    UltraCanvasUIElement *UltraCanvasContainer::FindChildById(const std::string &id) {
        for (auto& c : Children()) {
            UltraCanvasUIElement* child = asUI(c);
            if (child->GetIdentifier() == id) {
                return child;
            }
            if (auto* childContainer = dynamic_cast<UltraCanvasContainer*>(child)) {
                if (auto* found = childContainer->FindChildById(id)) {
                    return found;
                }
            }
        }
        return nullptr;
    }

    bool UltraCanvasContainer::HasChild(UltraCanvasUIElement* elem) {
        for (auto& c : Children()) {
            UltraCanvasUIElement* child = asUI(c);
            if (child == elem) {
                return true;
            }
            if (auto* childContainer = dynamic_cast<UltraCanvasContainer*>(child)) {
                if (childContainer->HasChild(elem)) {
                    return true;
                }
            }
        }
        return false;
    }


    UltraCanvasUIElement* UltraCanvasContainer::FindElementAtPoint(const Point2Df &pos, bool interactiveElementOnly) {
        if (!GetBounds().Contains(pos)) {
            return nullptr;
        }

        // pos arrives in parent coords; convert once for local-coord comparisons.
        Point2Di localPos(pos.x - (int)finalBounds.x, pos.y - (int)finalBounds.y);

        // If pos lies on this container's own visible scrollbar, claim it for the
        // container so the click reaches HandleScrollbarEvents instead of falling
        // through to a child rendered behind the scrollbar.
        int localContentX = GetBorderLeftWidth() + GetPaddingLeft();
        int localContentY = GetBorderTopWidth()  + GetPaddingTop();
        auto sbLocalBounds = [&](UltraCanvasScrollbar* sb) {
            auto b = sb->GetBounds();
            return Rect2Di(b.x + localContentX, b.y + localContentY, b.width, b.height);
        };
        if (verticalScrollbar->IsVisible() && sbLocalBounds(verticalScrollbar.get()).Contains(localPos)) {
            return this;
        }
        if (horizontalScrollbar->IsVisible() && sbLocalBounds(horizontalScrollbar.get()).Contains(localPos)) {
            return this;
        }

        // Children's finalBounds are border-box-relative to this container's origin
        // (i.e. in localPos's frame). Scroll shifts the children, so test the point
        // in that frame with the scroll offset added back. Do NOT subtract the content
        // origin (border+padding) — that lives in each child's finalBounds already.
        Point2Di contentPoint = Point2Di(
                localPos.x + horizontalScrollbar->GetScrollPosition(),
                localPos.y + verticalScrollbar->GetScrollPosition()
                );

        // Check children in reverse order (topmost first) with proper clipping.
        const auto& src = Children();
        for (auto it = src.rbegin(); it != src.rend(); ++it) {
            UltraCanvasUIElement* child = asUI(*it);
            if (!child || !child->IsVisible() || (interactiveElementOnly && !child->IsInteractive())) continue;

            Rect2Di childBounds = child->GetBounds();

            if (childBounds.Contains(contentPoint)) {
                // An element says with Contains, in its own coordinates, where
                // in its rectangle it answers: a layer over other elements only
                // where it has something, a decoration nowhere. The rest is
                // what lies under it.
                if (!child->Contains(Point2Df(static_cast<float>(contentPoint.x - childBounds.x),
                                              static_cast<float>(contentPoint.y - childBounds.y)))) {
                    continue;
                }

                // The *click point* must fall inside the visible (scrollbar-free)
                // portion of the child — not merely intersect it. Otherwise clicks
                // in the scrollbar-overlapped strip would be claimed by the child.
                // A container that does not clip its children draws them in its
                // padding too, so they answer there as well.
                if (style.clipChildren) {
                    Rect2Di visibleChildBounds = GetVisibleChildBounds(childBounds);
                    if (!visibleChildBounds.IsValid() || !visibleChildBounds.Contains(localPos)) {
                        continue;
                    }
                }

                if (auto* childContainer = dynamic_cast<UltraCanvasContainer*>(child)) {
                    UltraCanvasUIElement* hitElement = childContainer->FindElementAtPoint(contentPoint, interactiveElementOnly);
                    if (hitElement) {
                        return hitElement;
                    }
                }
                return child;
            }
        }

        if (interactiveElementOnly && !IsInteractive()) {
            return nullptr;
        }
        return this;
    }

    // return visible bounds of child in the parent's content area (with scroll position subtracted)
    Rect2Di UltraCanvasContainer::GetVisibleChildBounds(const Rect2Di& childBounds) {
        auto ca = GetContentArea();

        // childBounds is border-box-relative to this container's origin (same frame
        // as ca), so only scroll is applied here — the content origin is NOT re-added.
        Rect2Di adjustedChildBounds(
                childBounds.x - GetHorizontalScrollPosition(),
                childBounds.y - GetVerticalScrollPosition(),
                childBounds.width,
                childBounds.height
        );

        Rect2Di intersection;
        if (adjustedChildBounds.Intersects(ca, intersection)) {
            return intersection;
        }

        return Rect2Di::INVALID;
    }

    bool UltraCanvasContainer::IsChildVisible(UltraCanvasUIElement* child) {
        if (!child || !child->IsVisible()) {
            return false;
        }
        Rect2Di childBounds = child->GetBounds();
        return GetVisibleChildBounds(childBounds).IsValid();
    }

    void UltraCanvasContainer::SetContainerStyle(const ContainerStyle &newStyle) {
        style = newStyle;
        // Propagate the (possibly changed) scrollbarStyle to the live scrollbar
        // objects; otherwise styling set after construction would be ignored.
        ApplyStyleToScrollbars();
        InvalidateLayout();
    }

    void UltraCanvasContainer::SetShowHorizontalScrollbar(bool show) {
        style.autoShowScrollbars = false;
        horizontalScrollbar->SetVisible(show);
        InvalidateLayout();
    }

    void UltraCanvasContainer::SetShowVerticalScrollbar(bool show) {
        style.autoShowScrollbars = false;
        verticalScrollbar->SetVisible(show);
        InvalidateLayout();
    }

    bool UltraCanvasContainer::ScrollToHorizontal(int position) {
        return horizontalScrollbar->SetScrollPosition(position);
    }

    bool UltraCanvasContainer::ScrollToVertical(int position) {
        return verticalScrollbar->SetScrollPosition(position);
    }

    bool UltraCanvasContainer::ScrollByHorizontal(int delta) {
        return horizontalScrollbar->ScrollBy(delta);
    }

    bool UltraCanvasContainer::ScrollsVertically() const {
        return style.forceShowVerticalScrollbar ||
               (style.autoShowScrollbars && verticalScrollbar->IsVisible());
    }

    bool UltraCanvasContainer::ScrollsHorizontally() const {
        return style.forceShowHorizontalScrollbar ||
               (style.autoShowScrollbars && horizontalScrollbar->IsVisible());
    }

    // ===== FINGER-DRAG SCROLLING =====

    bool UltraCanvasContainer::CanScrollByTouch(int dx, int dy) const {
        // Along the axis the finger mostly moves on.
        if (std::abs(dy) >= std::abs(dx)) {
            return ScrollsVertically() && verticalScrollbar->CanFollowFinger(dy);
        }
        return ScrollsHorizontally() && horizontalScrollbar->CanFollowFinger(dx);
    }

    bool UltraCanvasContainer::ScrollByTouch(int dx, int dy) {
        bool moved = false;
        if (ScrollsVertically()) moved = verticalScrollbar->FollowFinger(dy) || moved;
        if (ScrollsHorizontally()) moved = horizontalScrollbar->FollowFinger(dx) || moved;
        return moved;
    }

    bool UltraCanvasContainer::ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const {
        (void)dx;
        (void)dy;
        // The press in the container's own coordinates, against the bars'
        // bounds there (the content box's, as HandleScrollbarEvents has them).
        const Point2Df origin = GetPositionInWindow();
        const Point2Di local(pressInWindow.x - static_cast<int>(std::lround(origin.x)),
                             pressInWindow.y - static_cast<int>(std::lround(origin.y)));
        const int contentX = GetBorderLeftWidth() + GetPaddingLeft();
        const int contentY = GetBorderTopWidth() + GetPaddingTop();
        auto onBar = [&](const UltraCanvasScrollbar& bar) {
            if (!bar.IsVisible()) return false;
            const auto b = bar.GetBounds();
            return Rect2Di(static_cast<int>(b.x) + contentX, static_cast<int>(b.y) + contentY,
                           static_cast<int>(b.width), static_cast<int>(b.height)).Contains(local);
        };
        return onBar(*verticalScrollbar) || onBar(*horizontalScrollbar);
    }

    bool UltraCanvasContainer::ScrollByVertical(int delta) {
        return verticalScrollbar->ScrollBy(delta);
    }

    void UltraCanvasContainer::SetBounds(const Rect2Df& bounds) {
        UltraCanvasUIElement::SetBounds(bounds);
        InvalidateLayout();
    }

    void UltraCanvasContainer::RenderCorner(IRenderContext *ctx) {
        // The scrollbars' bounds are kept in the content box (see
        // RenderScrollbars): the corner is the vertical track's column
        // crossed with the horizontal track's row.
        const int localContentX = GetBorderLeftWidth() + GetPaddingLeft();
        const int localContentY = GetBorderTopWidth()  + GetPaddingTop();
        const Rect2Df v = verticalScrollbar->GetBounds();
        const Rect2Df h = horizontalScrollbar->GetBounds();
        ctx->SetFillPaint(style.scrollbarStyle.trackColor);
        ctx->FillRectangle(Rect2Dd(v.x + localContentX, h.y + localContentY, v.width, h.height));
    }

    void UltraCanvasContainer::CreateScrollbars() {
        verticalScrollbar = std::make_unique<UltraCanvasScrollbar>(
                GetIdentifier() + "_vscroll", 0, 0, style.scrollbarStyle.trackSize, 100,
                ScrollbarOrientation::Vertical);

        verticalScrollbar->onScrollChange = [this](int pos) {
            OnScrollChanged();
        };
        verticalScrollbar->SetVisible(false);
        // Scrollbars are owned via unique_ptr, NOT in the children vector,
        // but they still need the parent link so InvalidateRect /
        // GetPositionInWindow can walk up to compute window-relative coords.
        verticalScrollbar->SetParentNonOwning(this);
        // We render/hit-test them as fixed chrome in our content box (see
        // RenderScrollbars/HandleScrollbarEvents); tell them so their
        // self-invalidation uses the same transform instead of the generic walk.
        verticalScrollbar->SetFixedInParentContentBox(true);

        horizontalScrollbar = std::make_unique<UltraCanvasScrollbar>(
                GetIdentifier() + "_hscroll", 0, 0, 100, style.scrollbarStyle.trackSize,
                ScrollbarOrientation::Horizontal);

        horizontalScrollbar->onScrollChange = [this](int pos) {
            OnScrollChanged();
        };
        horizontalScrollbar->SetVisible(false);
        horizontalScrollbar->SetParentNonOwning(this);
        horizontalScrollbar->SetFixedInParentContentBox(true);

        ApplyStyleToScrollbars();
    }

    void UltraCanvasContainer::ApplyStyleToScrollbars() {
        verticalScrollbar->SetStyle(style.scrollbarStyle);
        horizontalScrollbar->SetStyle(style.scrollbarStyle);
    }

    void UltraCanvasContainer::SortChildrenByZOrder() {
        SortChildren([](const std::shared_ptr<CSSLayout::Element>& a,
                        const std::shared_ptr<CSSLayout::Element>& b) {
            if (!a) return true;
            if (!b) return false;
            return a->zIndex < b->zIndex;
        });
    }

// ===== THE THEME =====
    ContainerStyle ContainerStyle::FromTheme(const UltraCanvasTheme& theme, const ContainerStyle& base) {
        ContainerStyle s = base;
        s.scrollbarStyle = ScrollbarStyle::FromTheme(theme, base.scrollbarStyle);
        return s;
    }
} // namespace UltraCanvas

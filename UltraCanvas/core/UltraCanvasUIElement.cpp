// UltraCanvasUIElement.cpp
// UI base class implementation; geometry and box model live on
// UltraCanvas::CSSLayout::Element (the new base).
// Version: 4.6.0 - IsPointerOver
// Version: 4.5.2 - InvalidateRect asks for every pixel the element is drawn on, also at a
//                 fraction of a pixel
// Version: 4.5.1 - FollowThemeDefault lives here: one for the process, on Windows too
// Version: 4.5.0 - ForgetDestroyedWindow: the pointer only, down the element's children
// Version: 4.4.0 - SetAccessibleName/Description, NotifyAccessibility for screen readers
// Version: 4.6.0 - a border's radius may be the theme's (ThemeRadius); a popup's rounded corners stay transparent
// Version: 4.2.0 - a borderless background is drawn with the element's corner radius
//                 (SetBorderRadius), so a rounded box needs no border.
// Version: 4.1.2 - MapFromLocal/MapToLocal: with an explicit target parent, stop
//                 the ancestor walk BEFORE folding in the target's own placement
//                 offset (it was added one level too many). nullptr/window-frame
//                 callers are byte-for-byte unchanged.
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#include <algorithm>
#include <atomic>
#include <cmath>
#include "UltraCanvasUIElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasDebug.h"

namespace UltraCanvas {

    namespace {
        // The whole pixels a rectangle touches. Rect2Di(rect) cuts its place
        // and its size each on its own, which leaves out its last pixels.
        Rect2Di WholePixelsCovering(const Rect2Df& rect) {
            const float left = std::floor(rect.Left());
            const float top = std::floor(rect.Top());
            return Rect2Di(static_cast<int>(left), static_cast<int>(top),
                           static_cast<int>(std::ceil(rect.Right()) - left),
                           static_cast<int>(std::ceil(rect.Bottom()) - top));
        }
    } // namespace

    // One for the process: see the declaration.
    bool& UltraCanvasUIElement::FollowThemeDefault() {
        static bool follow = false;
        return follow;
    }

    void WarnIfIdentifierReadsAsText(const char* elementClass, const std::string& identifier) {
        // Words, not a name: a space or a line break in it.
        if (identifier.find_first_of(" \t\n") == std::string::npos) return;
        if (!IsDebugOutputEnabled()) return;
        // A list built in a loop says it twenty times, not ten thousand.
        static std::atomic<int> said{0};
        if (said.fetch_add(1) >= 20) return;
        size_t shown = std::min<size_t>(identifier.size(), 48);
        while (shown > 0 && shown < identifier.size() &&
               (static_cast<unsigned char>(identifier[shown]) & 0xC0) == 0x80) {
            --shown;        // not inside a character
        }
        debugOutput << "Warning: " << elementClass << "(\"" << identifier.substr(0, shown)
                    << (shown < identifier.size() ? "..." : "")
                    << "\"): one string is the element's identifier, and this one reads as text, "
                       "so the element shows none. Pass the text second: (\"\", text) or (identifier, text)."
                    << std::endl;
    }

    void UltraCanvasUIElement::SetAccessibleName(const std::string& name) {
        if (accessibleName == name) return;
        accessibleName = name;
        NotifyAccessibility(AccessibilityEventType::NameChanged);
    }

    std::string UltraCanvasUIElement::GetAccessibleDescription() const {
        return accessibleDescription.empty() ? tooltip : accessibleDescription;
    }

    void UltraCanvasUIElement::NotifyAccessibility(AccessibilityEventType type) {
        if (!UltraCanvasAccessibility::HasListeners()) return;
        AccessibilityEvent event;
        event.type = type;
        event.element = this;
        UltraCanvasAccessibility::Notify(event);
    }

    UltraCanvasUIElement::~UltraCanvasUIElement() {
        // delete childs first
        if (!children.empty()) {
            children.clear();
        }
        // A platform accessibility bridge may still hold this element under
        // an id a screen reader can ask about.
        if (UltraCanvasAccessibility::HasListeners()) {
            AccessibilityEvent gone;
            gone.type = AccessibilityEventType::ElementDestroyed;
            gone.element = this;
            UltraCanvasAccessibility::Notify(gone);
        }
        auto app = UltraCanvasApplication::GetInstance();
        if (app) {
            app->CleanupElementReferences(this);
        }
        parent = nullptr;
        window = nullptr;
    }

    bool UltraCanvasUIElement::IsPointerOver() const {
        auto* app = UltraCanvasApplication::GetInstance();
        const CSSLayout::Element* over = app ? app->GetHoveredElement() : nullptr;
        while (over && over != this) over = over->Parent();
        return over != nullptr;
    }

    UltraCanvasContainer* UltraCanvasUIElement::GetParentContainer() const {
        return dynamic_cast<UltraCanvasContainer*>(this->Parent());
    }

    Point2Df UltraCanvasUIElement::MapFromLocal(const Point2Df &localPos, UltraCanvasContainer* mapToParent) {
        Point2Df pos = localPos;
        if (auto* parentCont = GetParentContainer()) {
            auto pc = parentCont;
            while(pc) {
                // Enter this container's scrolled content frame first.
                pos.x -= pc->GetHorizontalScrollPosition();
                pos.y -= pc->GetVerticalScrollPosition();
                // Stop at the requested target: the result is expressed in
                // mapToParent's OWN local frame, so we must NOT fold in its
                // placement offset (doing so mapped one level too high).
                if (pc == mapToParent) break;
                // Otherwise add this container's border-box position within its own
                // parent (GetBounds, NOT the content origin GetContentRect — the
                // latter double-counts border+padding) and ascend.
                Rect2Df parentBounds = pc->GetBounds();
                pos.x += parentBounds.x;
                pos.y += parentBounds.y;
                pc = pc->GetParentContainer();
            }
            pos.x += finalBounds.x;
            pos.y += finalBounds.y;
        }
        return pos;
    }

    Point2Df UltraCanvasUIElement::MapToLocal(const Point2Df &globalPos, UltraCanvasContainer* mapFromParent) {
        Point2Df pos = globalPos;
        if (auto* parentCont = GetParentContainer()) {
            auto pc = parentCont;
            while(pc) {
                // Exact inverse of MapFromLocal (signs flipped, same ordering):
                // undo this container's scroll first, stop at the target BEFORE
                // undoing its own placement offset, then undo its border-box
                // position (GetBounds, not content origin) and ascend.
                pos.x += pc->GetHorizontalScrollPosition();
                pos.y += pc->GetVerticalScrollPosition();
                if (pc == mapFromParent) break;
                Rect2Df parentBounds = pc->GetBounds();
                pos.x -= parentBounds.x;
                pos.y -= parentBounds.y;
                pc = pc->GetParentContainer();
            }
            pos.x -= finalBounds.x;
            pos.y -= finalBounds.y;
        }
        return pos;
    }

    void UltraCanvasUIElement::InvalidateRect(const Rect2Df& localRect) {
        if (!window || localRect.width <= 0 || localRect.height <= 0) return;

        // Walk up looking for a popup ancestor; popups own their own dirty
        // queue so they can be re-rendered into their offscreen surface
        // independently of the main window content.
        // On the way, the fractions of a pixel UltraCanvasContainer::Render
        // drops: it draws each child from a whole pixel of its container, so
        // two boxes at half a pixel each draw their field a whole pixel before
        // the place the layout's sum gives it.
        UltraCanvasUIElement* popupAncestor = nullptr;
        Point2Df dropped(0.0f, 0.0f);
        for (UltraCanvasUIElement* cur = this; cur && cur != window; cur = cur->GetParentContainer()) {
            if (cur->isPopup) { popupAncestor = cur; break; }
            dropped.x += cur->finalBounds.x - std::trunc(cur->finalBounds.x);
            dropped.y += cur->finalBounds.y - std::trunc(cur->finalBounds.y);
        }

        Point2Df pos = GetPositionInWindow();
        if (popupAncestor) {
            Point2Df popupPosInWindow = popupAncestor->GetPositionInWindow();
            pos.x -= popupPosInWindow.x;
            pos.y -= popupPosInWindow.y;
        }

        // Both places: where it is drawn, and the layout's, which a container
        // that draws its children itself may use (a scrollbar is drawn there).
        const Rect2Df placed(localRect.x + pos.x, localRect.y + pos.y, localRect.width, localRect.height);
        const Rect2Df drawn(placed.x - dropped.x, placed.y - dropped.y, placed.width, placed.height);
        const Rect2Di dirty = WholePixelsCovering(placed.Union(drawn));

        if (popupAncestor) {
            window->AddPopupDirtyRect(popupAncestor, dirty);
        } else {
            window->AddDirtyRectangle(dirty);
        }
    }

    void UltraCanvasUIElement::RequestRedraw() {
        InvalidateRect(GetLocalBounds());
    }

    IRenderContext* UltraCanvasUIElement::GetRenderContext() const {
        if (renderContext) {
            return renderContext.get();
        }
        auto pc = GetParentContainer();
        while (pc) {
            if (pc->renderContext) {
                return pc->renderContext.get();
            }
            pc = pc->GetParentContainer();
        }
        return nullptr;
    }

    UltraCanvasContainer* UltraCanvasUIElement::GetRootContainer() {
        UltraCanvasContainer* root = GetParentContainer();
        while (root && root->GetParentContainer()) {
            root = root->GetParentContainer();
        }
        return root;
    }

    bool UltraCanvasUIElement::IsDescendantOf(const UltraCanvasContainer* container) const {
        if (!container) return false;

        UltraCanvasContainer* current = GetParentContainer();
        while (current) {
            if (current == container) return true;
            current = current->GetParentContainer();
        }
        return false;
    }

    void UltraCanvasUIElement::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        auto bnds = GetLocalBounds();
        // A popup has a surface of its own: rounded corners stay transparent
        // on it, and their soft edges do not build up from paint to paint.
        if (IsPopupElement() && bordersVisual) ctx->Clear(Colors::Transparent);
        float leftWidth   = GetBorderLeftWidth();
        float rightWidth  = GetBorderRightWidth();
        float topWidth    = GetBorderTopWidth();
        float bottomWidth = GetBorderBottomWidth();
        if (leftWidth > 0 || rightWidth > 0 || topWidth > 0 || bottomWidth > 0) {
            float leftRadius = 0, rightRadius = 0, topRadius = 0, bottomRadius = 0;
            Color leftColor   = Colors::Transparent;
            Color rightColor  = Colors::Transparent;
            Color topColor    = Colors::Transparent;
            Color bottomColor = Colors::Transparent;
            UCDashPattern leftDash, rightDash, topDash, bottomDash;

            const BordersVisual* bv = bordersVisual ? &(*bordersVisual) : nullptr;
            if (leftWidth > 0 && bv) {
                leftRadius = ThemeCorners(bv->left.radius, bnds.width, bnds.height);
                leftColor  = bv->left.color;
                leftDash   = bv->left.dashPattern;
            }
            if (rightWidth > 0 && bv) {
                rightRadius = ThemeCorners(bv->right.radius, bnds.width, bnds.height);
                rightColor  = bv->right.color;
                rightDash   = bv->right.dashPattern;
            }
            if (topWidth > 0 && bv) {
                topRadius = ThemeCorners(bv->top.radius, bnds.width, bnds.height);
                topColor  = bv->top.color;
                topDash   = bv->top.dashPattern;
            }
            if (bottomWidth > 0 && bv) {
                bottomRadius = ThemeCorners(bv->bottom.radius, bnds.width, bnds.height);
                bottomColor  = bv->bottom.color;
                bottomDash   = bv->bottom.dashPattern;
            }
            if (backgroundColor.a > 0) {
                ctx->SetFillPaint(backgroundColor);
            }
            ctx->DrawRoundedRectangleWidthBorders(bnds, backgroundColor.a > 0,
                                                  leftWidth, rightWidth, topWidth, bottomWidth,
                                                  leftColor, rightColor, topColor, bottomColor,
                                                  leftRadius, rightRadius, topRadius, bottomRadius,
                                                  leftDash, rightDash, topDash, bottomDash);
        } else if (backgroundColor.a > 0) {
            // No border, but maybe rounded corners (SetBorderRadius).
            float radius = 0.f;
            if (bordersVisual) {
                radius = std::max({ ThemeCorners(bordersVisual->left.radius), ThemeCorners(bordersVisual->right.radius),
                                    ThemeCorners(bordersVisual->top.radius), ThemeCorners(bordersVisual->bottom.radius) });
            }
            ctx->SetFillPaint(backgroundColor);
            if (radius > 0.f) {
                radius = std::min(radius, std::min(bnds.width, bnds.height) / 2.f);
                ctx->FillRoundedRectangle(bnds, radius);
            } else {
                ctx->FillRectangle(bnds);
            }
        }
    }

    Point2Df UltraCanvasUIElement::GetPositionInWindow() const {
        Point2Df pos;
        if (auto* parentCont = GetParentContainer()) {
            auto pc = parentCont;
            while(pc) {
                // finalBounds is border-box-relative to each parent's origin, so add the
                // parent's border-box position (GetBounds), not its content origin.
                pos.x += (pc->GetBounds().x - pc->GetHorizontalScrollPosition());
                pos.y += (pc->GetBounds().y - pc->GetVerticalScrollPosition());
                pc = pc->GetParentContainer();
            }
        }
        pos.x += finalBounds.x;
        pos.y += finalBounds.y;
        return pos;
    }

    float UltraCanvasUIElement::GetXInWindow() {
        float pos = 0.0f;
        if (auto* parentCont = GetParentContainer()) {
            auto pc = parentCont;
            while(pc) {
                pos += (pc->GetBounds().x - pc->GetHorizontalScrollPosition());
                pc = pc->GetParentContainer();
            }
        }
        return pos + finalBounds.x;
    }

    float UltraCanvasUIElement::GetYInWindow() {
        float pos = 0.0f;
        if (auto* parentCont = GetParentContainer()) {
            auto pc = parentCont;
            while(pc) {
                pos += (pc->GetBounds().y - pc->GetVerticalScrollPosition());
                pc = pc->GetParentContainer();
            }
        }
        return pos + finalBounds.y;
    }

    bool UltraCanvasUIElement::SetFocus(bool on) {
        if (on) {
            if (!window) {
                debugOutput << "Warning: Element " << GetIdentifier() << " has no window assigned" << std::endl;
                return false;
            }
            return window->RequestElementFocus(this);
        } else {
            if (window && window->GetFocusedElement() == this) {
                window->ClearFocus();
                return true;
            }
        }

        return false;
    }

    bool UltraCanvasUIElement::IsFocused() const {
        if (window && window->IsWindowFocused() && window->GetFocusedElement() == this) {
            return true;
        }
        return false;
    }

    void UltraCanvasUIElement::SetVisible(bool vis) {
        if (vis) {
            if (IsVisible()) return;
            layout.Show();
        } else {
            if (!IsVisible()) return;
            layout.Hide();
        }
        InvalidateLayout();
        if (!vis && window) {
            // A hidden element cannot keep the keyboard focus, and neither can
            // anything inside it: hiding a container used to leave a text
            // field in it focused - typing still went there, and its caret
            // kept blinking where the field had been.
            for (CSSLayout::Element* e = window->GetFocusedElement(); e; e = e->Parent()) {
                if (e == static_cast<CSSLayout::Element*>(this)) {
                    window->ClearFocus();
                    break;
                }
            }
        }
    }

    void UltraCanvasUIElement::SetWindow(UltraCanvasWindowBase *win) {
        // Leaving a window (detached, or moved to another one) gives up its
        // focus there, so that window never points at an element it no
        // longer contains.
        if (window && win != window) {
            SetFocus(false);
        }
        window = win;
    }

    void UltraCanvasUIElement::ForgetDestroyedWindow() {
        window = nullptr;
        for (const auto& child : Children()) {
            if (child) static_cast<UltraCanvasUIElement*>(child.get())->ForgetDestroyedWindow();
        }
    }

    void UltraCanvasUIElement::SetElementSize(const Size2Df & sz) {
        size.width  = CSSLayout::Dimension::Px(sz.width);
        size.height = CSSLayout::Dimension::Px(sz.height);
        finalBounds.width = sz.width;
        finalBounds.height = sz.height;
        InvalidateLayout();
    }

    void UltraCanvasUIElement::SetElementSize(const CSSLayout::Dimension &w, const CSSLayout::Dimension &h) {
        size.width  = w;
        size.height = h;
        InvalidateLayout();
    }

    void UltraCanvasUIElement::SetElementAbsolutePosition(const Point2Df &pos) {
        layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
        layoutItem.SetPositionInsets({CSSLayout::Dimension::Px(pos.y),
                                      CSSLayout::Dimension::Auto(),
                                      CSSLayout::Dimension::Auto(),
                                      CSSLayout::Dimension::Px(pos.x)});
        finalBounds.x = pos.x;
        finalBounds.y = pos.y;
        InvalidateLayout();
    }

    void UltraCanvasUIElement::SetBounds(const Rect2Df &b) {
        Rect2Df oldBounds = GetBounds();
        if (oldBounds == b) return;

        finalBounds = Rect2Df{b.x, b.y, b.width, b.height};
        // Damage is the union of old+new bounds in the PARENT's child-layout frame.
        Rect2Df damage = oldBounds.Union(b);
        if (auto* parentCont = GetParentContainer()) {
            // Re-express damage in OUR own local frame and invalidate via
            // InvalidateRect, whose GetPositionInWindow() already applies the parent's
            // scroll (normal children) or content-origin offset (fixed chrome). Passing
            // parent-frame coords straight to parentCont->InvalidateRect() skipped the
            // parent's scroll, landing the dirty rect scrollOffset px away in scrolled
            // containers.
            InvalidateRect(Rect2Df(damage.x - finalBounds.x, damage.y - finalBounds.y,
                                   damage.width, damage.height));
        } else if (window && this != window) {
            window->AddDirtyRectangle(WholePixelsCovering(damage));
        }
    }

    void UltraCanvasUIElement::Arrange(const Rect2Df& newFinalRect, const CSSLayout::LayoutContext& ctx) {
        Rect2Df oldBounds = finalBounds;
        CSSLayout::Element::Arrange(newFinalRect, ctx);
        InvalidateArrangeDamage(oldBounds);
    }

    void UltraCanvasUIElement::ArrangeOwnBox(const Rect2Df& newFinalRect) {
        Rect2Df oldBounds = finalBounds;
        finalBounds = newFinalRect;
        arrangeValid = true;
        InvalidateArrangeDamage(oldBounds);
    }

    void UltraCanvasUIElement::InvalidateArrangeDamage(const Rect2Df& oldBounds) {
        Rect2Df damage = oldBounds.Union(finalBounds);

        if (auto* parentCont = GetParentContainer()) {
            // See SetBounds: damage is in the parent's child-layout frame; re-express
            // it in our own local frame so InvalidateRect's GetPositionInWindow()
            // applies the parent's scroll (and content-origin for fixed chrome).
            InvalidateRect(Rect2Df(damage.x - finalBounds.x, damage.y - finalBounds.y,
                                   damage.width, damage.height));
        } else if (window && this != window) {
            window->AddDirtyRectangle(WholePixelsCovering(damage));
        }
    }

    void UltraCanvasUIElement::SetEventCallback(std::function<bool(const UCEvent &)> callback) {
        eventCallback = callback;
    }

    bool UltraCanvasUIElement::OnEvent(const UCEvent &event) {
        if (eventCallback) {
            return eventCallback(event);
        }
        return false;
    }
}

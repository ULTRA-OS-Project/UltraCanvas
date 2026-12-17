// include/UltraCanvasCaret.h
// Application-wide text caret: blinking and painting for the focused widget
// Version: 1.2.0 - GetOwner: the Android backend asks for the soft keyboard again on a tap on it
// Version: 1.1.0 - Composite with an offset: the caret of a popup shown in its own window
// Version: 1.0.0
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTimer.h"
#include <functional>
#include <memory>

namespace UltraCanvas {

    class UltraCanvasUIElement;
    class UltraCanvasWindowBase;

    // ===== APPLICATION-WIDE CARET =====
    // A single caret exists per application — the one in the focused text
    // widget — so one shared instance owns the blink timer and the caret
    // pixels for everyone.
    //
    // The caret is painted once into its own small offscreen surface and
    // composited (alpha-blended) over the owning window's native surface
    // during window composition, on top of the layer its owner lives in
    // (the window content, or the popup hosting the focused widget) and
    // below every layer stacked above that one. A blink toggle therefore never
    // re-renders any widget: when nothing else changed, the window only
    // restores the few pixels under the caret from its content surface and
    // blends the caret back on top (see UltraCanvasWindowBase::UpdateAndRender).
    //
    // Widget protocol:
    //  - While focused, call Show() from your Render() pass whenever you know
    //    the caret geometry (it is cheap to call repeatedly; the surface is
    //    only repainted when it actually changed).
    //  - Call Hide() on focus loss and in your destructor.
    //  - Call ResetBlink() on key activity so the caret stays solid while
    //    the user types.
    class UltraCanvasCaret {
    public:
        // Paints the caret's look into its surface. The context is cleared to
        // transparent first; w/h is the caret rect size in logical pixels.
        using PaintFunction = std::function<void(IRenderContext* ctx, int w, int h)>;

        static UltraCanvasCaret& GetInstance();

        // Claim the caret for `newOwner` and (re)position it. rectInWindow is
        // in window coordinates; blinkRate counts full on/off cycles per
        // second (<= 0 shows a solid, non-blinking caret). The default look
        // is a solid rectangle of `color`.
        void Show(UltraCanvasUIElement* newOwner, const Rect2Di& rectInWindow,
                  const Color& color, int blinkRate = 1);

        // Same, but with a custom look (e.g. the hex editor's translucent
        // block cursor). The painter is invoked lazily at composite time.
        void Show(UltraCanvasUIElement* newOwner, const Rect2Di& rectInWindow,
                  PaintFunction painter, int blinkRate = 1);

        // Release the caret. No-op unless `ownerElement` currently owns it,
        // so a widget losing focus can never hide a successor's caret.
        void Hide(UltraCanvasUIElement* ownerElement);

        // Drop the caret's own render context so the next composite rebuilds
        // it against the window's current surface. The window calls this
        // when its device scale changes: the context was made similar to the
        // old surface, and Composite() only rebuilds on a size change, so
        // the caret would otherwise keep painting at the old scale.
        void InvalidateContext();

        // Restart the blink interval with the caret visible (typing activity).
        void ResetBlink(UltraCanvasUIElement* ownerElement);

        // ===== WINDOW COMPOSITOR INTEGRATION =====
        bool IsOnWindow(const UltraCanvasWindowBase* win) const {
            return owner != nullptr && window == win;
        }
        const Rect2Di& GetRect() const { return rect; }
        bool IsPhaseVisible() const { return owner != nullptr && phaseVisible; }
        // The widget that has the caret (the focused text field), or nullptr.
        UltraCanvasUIElement* GetOwner() const { return owner; }

        // The popup the caret's owner lives in, or nullptr when the owner sits
        // in the window's own content. The caret belongs to that layer: the
        // window composites it directly above it, so a menu opened over the
        // caret covers it instead of letting it blink through the menu.
        UltraCanvasUIElement* GetPopupLayer() const;

        // Blend the caret over `toSurface` if it lives on `win` and is in its
        // visible blink phase. Called by UltraCanvasWindowBase while
        // compositing the window, once the caret's own layer has been flushed.
        void Composite(UltraCanvasWindowBase* win, NativeSurfacePtr toSurface);
        // The same, `offset` added to the caret's position in `win`: onto the
        // surface of a popup's own window, whose corner is the popup's
        void Composite(UltraCanvasWindowBase* win, NativeSurfacePtr toSurface, const Point2Di& offset);

        // Drop all references to a window being destroyed.
        void OnWindowClosed(UltraCanvasWindowBase* win);

        // Platform hook, fired on transitions only: true when a widget claims
        // the caret with no previous owner (text editing started), false when
        // the last owner releases it (editing stopped). A caret moving
        // between widgets fires nothing. Used by the Android backend to
        // drive the soft keyboard; stays null on desktop.
        std::function<void(bool active)> onTextEditingChanged;

    private:
        void NotifyTextEditingChanged(bool hadOwner) {
            if (onTextEditingChanged && hadOwner != (owner != nullptr)) {
                onTextEditingChanged(owner != nullptr);
            }
        }

        UltraCanvasCaret() = default;

        void ShowInternal(UltraCanvasUIElement* newOwner, const Rect2Di& rectInWindow,
                          int newBlinkRate);
        void StartBlinkTimer();
        void StopBlinkTimer();
        void RequestComposition(bool caretAreaOnly);

        UltraCanvasUIElement* owner = nullptr;
        UltraCanvasWindowBase* window = nullptr;
        Rect2Di rect;
        Color color;
        PaintFunction painter;         // null => solid `color` rectangle
        int blinkRate = 1;
        bool phaseVisible = false;
        bool surfaceDirty = true;
        TimerId blinkTimerId = InvalidTimerId;
        std::unique_ptr<IRenderContext> caretContext;  // the small caret surface
    };

} // namespace UltraCanvas

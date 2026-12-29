// include/UltraCanvasSmoothScroll.h
// Shared smooth-scroll animator for elements that own their scroll offsets.
//
// UltraCanvasScrollbar animates its own position, so every element that scrolls
// through a real scrollbar child (containers, list and tree views, dropdowns)
// already glides. The self-rendered views — the filer and album pages, the text
// area, the markdown and PDF pages, the diagram and chart viewports — keep their
// scroll position in plain members and used to jump it by a fixed step per wheel
// notch. (Views that scroll by whole rows rather than pixels, such as the
// spreadsheet and the hex dump, need a pixel offset in their paint path before
// this can help them; see Docs/UltraCanvas/UltraCanvasSmoothScroll.md.) This is the piece they were missing: bind it
// to that member once and wheel notches, arrow keys and page steps animate
// towards their target with the same easing and duration the scrollbar uses, so
// scrolling feels the same everywhere in an application.
//
//   // in the element
//   UltraCanvasSmoothScroll scrollAnim;
//   ...
//   scrollAnim.Bind([this] { return double(scrollOffsetY); },
//                   [this](double v) { scrollOffsetY = int(std::lround(v));
//                                      RequestRedraw(); });
//   // wheel / key handler
//   scrollAnim.AnimateBy(-event.wheelDelta * kWheelStep, 0, MaxScrollY());
//
// Anything that must land immediately — dragging the scrollbar thumb, revealing
// an entry, a programmatic SetScrollPosition — calls Jump() (or Cancel() before
// writing the member directly) so the view tracks the pointer exactly instead
// of chasing it.
//
// Wheel-driven zoom eases over the same duration, so a spin reads as one
// continuous move rather than a series of steps. Zoom about a cursor is
// multiplicative, which needs its own treatment: use UltraCanvasSmoothZoom at
// the bottom of this header. The plain animator above is the right one only for
// a zoom that steps *additively* (UltraCanvasVectorElement), where the write
// callback re-solves the pan from an anchor captured at the start of the
// gesture.
//
// A touchpad's scroll arrives as a dense stream of wheel events, each as
// large as a notch: UltraCanvasWheelZoomStep, last in this header, weighs a
// wheel zoom's step by how far the event says the wheel moved
// (UCEvent::wheelNotches) and, where the platform does not say, by the time
// since the event before.
// Version: 1.3.0 - UltraCanvasWheelSteps: the whole steps in a stream of measured travel;
//                  UltraCanvasSmoothScroll::MoveByTravel: a wheel's notch glides, a touchpad's
//                  fraction lands at once; a touch surface's travel zooms by a third
//                  (UCEvent::wheelTouchpad)
// Version: 1.2.0 - UltraCanvasWheelZoomStep takes the event: its wheelNotches where the platform
//                  measures the travel (Windows, macOS), the timing where it does not
// Version: 1.1.0 - UltraCanvasWheelZoomStep: a touchpad's stream of wheel events zooms by a
//                  third of a notch each
// Version: 1.0.0 - the history starts here; earlier changes are in the framework changelog
// Last Modified: 2026-12-27
#pragma once

#include "UltraCanvasEvent.h"
#include "UltraCanvasTimer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>

namespace UltraCanvas {

// ===== APP-WIDE SMOOTH SCROLLING DEFAULTS =====
// Smooth scrolling is on by default framework-wide, so every UltraCanvas
// application gets it without opting in. An application that wants the old
// instant jumps (or a different feel) sets it once at start-up:
//
//   UltraCanvas::SetSmoothScrollingEnabled(false);      // instant everywhere
//   UltraCanvas::SetSmoothScrollDuration(220);          // slower glide
//
// Both are read at the moment a scroll starts, so a change takes effect on the
// next wheel notch — there is nothing to re-apply to existing elements. New
// ScrollbarStyle instances pick the same values up (see UltraCanvasScrollbar.h),
// which is what keeps the scrollbar-backed elements and the self-rendered ones
// in step. They govern UltraCanvasSmoothZoom below just as much.
    void SetSmoothScrollingEnabled(bool enabled);
    bool IsSmoothScrollingEnabled();
    // Duration of one animated scroll step, in milliseconds. <= 0 disables the
    // animation as surely as SetSmoothScrollingEnabled(false).
    void SetSmoothScrollDuration(int milliseconds);
    int  GetSmoothScrollDuration();

// ===== THE ANIMATOR =====
// One animator drives one scalar (a vertical offset, a horizontal offset, a
// zoom level). A view that scrolls both ways owns two.
    class UltraCanvasSmoothScroll {
    public:
        using Reader = std::function<double()>;
        using Writer = std::function<void(double)>;

        UltraCanvasSmoothScroll() = default;
        ~UltraCanvasSmoothScroll();
        // The running timer captures `this`, so the animator stays put.
        UltraCanvasSmoothScroll(const UltraCanvasSmoothScroll&) = delete;
        UltraCanvasSmoothScroll& operator=(const UltraCanvasSmoothScroll&) = delete;

        // `read` returns the scalar's current value, `write` stores an animated
        // one (and normally asks for a redraw). Both are called on the UI thread
        // only. Re-binding an animator that is mid-flight cancels the flight.
        void Bind(Reader read, Writer write);
        bool IsBound() const { return readValue && writeValue; }

        // Animate to `value` / by `delta`, clamped to [lo, hi]. Consecutive
        // calls chain: a second wheel notch extends the pending target instead
        // of restarting from where the first one happens to have reached, so a
        // fast spin is one long glide rather than a stutter. Returns true when
        // the value is going to change (so a caller can report the event as
        // handled).
        bool AnimateTo(double value, double lo, double hi);
        bool AnimateBy(double delta, double lo, double hi);

        // Move by a wheel event's travel: `notches` of `step` each (pass
        // event.WheelTravel() - negated where a notch away from the user
        // scrolls back). A whole notch or more is a wheel and glides as
        // AnimateBy does; less is a touchpad's stream, smooth as it comes,
        // and lands at once - unless a glide is in flight, which it extends.
        // Returns true when the value changes or is going to.
        bool MoveByTravel(double notches, double step, double lo, double hi);

        // Where an in-flight animation is heading (the current value when idle).
        // Callers that need to know the settled position — "is the last row
        // already reached?" — ask this rather than reading the member, which is
        // still mid-glide.
        double PendingValue() const;

        // Land on `value` right now: no animation, any in-flight one dropped.
        // For thumb drags, reveal-this-entry and programmatic positioning.
        void Jump(double value, double lo, double hi);
        // Drop an in-flight animation and leave the value where it got to. Call
        // this before writing the bound member directly.
        void Cancel();
        bool IsAnimating() const { return animating; }

        // Per-instance duration override; < 0 (the default) follows the app-wide
        // GetSmoothScrollDuration(). Views with unusually large steps can slow
        // their glide down without changing the rest of the application.
        void SetDuration(int milliseconds) { durationOverride = milliseconds; }
        int  DurationMs() const;

    private:
        void Tick();
        void StopTimer();

        Reader readValue;
        Writer writeValue;
        bool   animating = false;
        double startValue = 0.0;
        double targetValue = 0.0;
        double rangeLo = 0.0;
        double rangeHi = 0.0;
        int    durationOverride = -1;
        TimerId timerId = InvalidTimerId;
        // When the current flight started, so the eased path follows real time
        // and not the timer's actual (jittery) tick rate.
        std::chrono::steady_clock::time_point startTime;
    };

// ===== WHEEL ZOOM =====
// Zooming about the cursor is multiplicative, and applying two factors in a row
// about the same point is exactly the same as applying their product once — the
// pan solve holds that point fixed after each application. That is what lets a
// zoom be eased without touching an element's transform maths: this animator
// spreads one wheel notch's factor over the smooth-scroll duration and hands the
// element a series of small incremental factors, which it applies with the very
// code it used for the single one.
//
//   // in the element
//   UltraCanvasSmoothZoom zoomAnim;
//   ...
//   zoomAnim.Bind([this](double f) { ApplyZoomFactorAtCursor(f, zoomCursor); },
//                 [this] { RequestRedraw(); });
//   // wheel handler
//   zoomCursor = event.pointer;
//   zoomAnim.ZoomBy(factor, zoomLevel, minZoom, maxZoom);
//
// The element keeps clamping its own zoom; the range passed in only stops
// notches spun against a limit from piling up into a factor that would take a
// visible moment to unwind.
    class UltraCanvasSmoothZoom {
    public:
        // Applies one incremental zoom factor about the gesture's anchor.
        using StepApplier = std::function<void(double incrementalFactor)>;

        void Bind(StepApplier apply, std::function<void()> repaint);
        bool IsBound() const { return applyStep != nullptr; }

        // Eases `factor` in. `currentZoom`, `minZoom` and `maxZoom` bound how
        // far the pending total may run past the element's own limits.
        // Consecutive notches multiply into the pending total, so a fast spin is
        // one continuous zoom.
        bool ZoomBy(double factor, double currentZoom, double minZoom, double maxZoom);
        void Cancel() { anim.Cancel(); }
        bool IsAnimating() const { return anim.IsAnimating(); }

    private:
        // The gesture is eased in log space — where multiplying is adding — so
        // the same chaining and easing the scroll animator does apply unchanged.
        UltraCanvasSmoothScroll anim;
        double appliedLog = 0.0;
        StepApplier applyStep;
        std::function<void()> requestRepaint;
    };

// ===== WHEEL ZOOM STEP =====
// A wheel notch is one zoom step. A touchpad's two-finger scroll is not
// notches, but every platform delivers it as if it were: a dense stream of
// wheel events, dozens a second, each counted as a whole notch (X11 and
// Wayland turn a few pixels of finger travel into one, Win32 and AppKit send
// one per frame of the gesture). A short swipe therefore zoomed several times
// further than the wheel it was mistaken for.
//
// Where the platform measures the travel, the event says how far it was
// (UCEvent::wheelNotches: Windows, macOS) and the step is exactly that share
// of a notch. Where it does not (X11's wheel buttons, the platforms that
// count notches themselves), nothing in the event tells a touchpad from a
// wheel, so this goes by what both have - the time since the wheel event
// before. Events a notch's interval apart or more are notches and count in
// full; closer together they are a stream, and each counts for its share of
// that interval, down to a third of a notch. A zoom keeps one of these and
// raises its notch factor to the weight:
//
//   // wheel handler
//   const double factor = wheelZoomStep.Factor(1.1, event);
//   SetZoom(UltraCanvasWheelZoomStep::ZoomsIn(event) ? zoom * factor : zoom / factor);
    class UltraCanvasWheelZoomStep {
    public:
        // Wheel events this far apart or more are notches of a wheel.
        static constexpr double kNotchIntervalMs = 60.0;
        // What one event of a dense stream counts for, at the least.
        static constexpr double kStreamWeight = 1.0 / 3.0;

        // The share of one notch the wheel event at `when` stands for, by
        // its timing alone: 1 on its own, kStreamWeight in the middle of a
        // touchpad's stream.
        double Weight(std::chrono::steady_clock::time_point when) {
            double weight = 1.0;
            if (hasLast) {
                const double ms =
                        std::chrono::duration<double, std::milli>(when - last).count();
                if (ms >= 0.0 && ms < kNotchIntervalMs)
                    weight = std::max(kStreamWeight, ms / kNotchIntervalMs);
            }
            hasLast = true;
            last = when;
            return weight;
        }

        // What a touch surface's travel counts for in a zoom, where the
        // platform says the travel is one (UCEvent::wheelTouchpad): the same
        // third. Its notches are counted for scrolling, and a swipe covers
        // far more of them than a hand turns a wheel.
        static constexpr double kTouchpadShare = kStreamWeight;

        // The notches the wheel event stands for: what it measured
        // (wheelNotches, a fraction for a touchpad's step and more than one
        // for a wheel spun fast; kTouchpadShare of it from a touch surface),
        // or its timing's share where the platform gave none.
        double Weight(const UCEvent& event) {
            if (event.wheelNotches != 0.0f) {
                // the timing starts afresh after a measured event
                hasLast = true;
                last = event.timestamp;
                const double notches = std::fabs(static_cast<double>(event.wheelNotches));
                return event.wheelTouchpad ? notches * kTouchpadShare : notches;
            }
            return Weight(event.timestamp);
        }

        // A notch's zoom factor (above 1), weighted for the event at `when`.
        double Factor(double notchFactor, std::chrono::steady_clock::time_point when) {
            return std::pow(notchFactor, Weight(when));
        }
        // ... and for the wheel event itself: the one a wheel handler calls.
        double Factor(double notchFactor, const UCEvent& event) {
            return std::pow(notchFactor, Weight(event));
        }

        // Which way the wheel event zooms: away from the user is in. The
        // measured travel decides where there is one - wheelDelta is its
        // rounding and agrees.
        static bool ZoomsIn(const UCEvent& event) {
            return event.wheelNotches != 0.0f ? event.wheelNotches > 0.0f : event.wheelDelta > 0;
        }

    private:
        std::chrono::steady_clock::time_point last;
        bool hasLast = false;
    };

// ===== WHEEL STEPS =====
// The whole steps in a stream of measured wheel travel (UCEvent::wheelNotches):
// each event adds its fraction, and Add answers the steps that have become
// whole with it - 0 for most events of a touchpad's stream, 1 for a wheel's
// detent. What is left over waits for the next event, unless the wheel turns
// round or rests first: half a notch from a swipe a while ago does not make
// the next touch a step.
//
// The application keeps one for each wheel axis and so gives every element
// that counts steps its MouseWheel events (see UCEvent::wheelNotches). An
// element that takes travel (OnWheelTravel) and still has something to count
// in steps - a text view's Ctrl+wheel font size - keeps one of its own:
//
//   bool OnWheelTravel(const UCEvent& event) override {
//       if (!event.ctrl) return ScrollByTravel(event.WheelTravel());
//       if (const int steps = fontSteps.Add(event)) ChangeFontSize(steps);
//       return true;
//   }
    class UltraCanvasWheelSteps {
    public:
        // Travel left over this long is dropped.
        static constexpr double kRestMs = 1000.0;

        // The whole steps `notches` completes, signed as it is.
        int Add(double notches, std::chrono::steady_clock::time_point when) {
            if (notches == 0.0) return 0;
            if (hasLast) {
                const double ms =
                        std::chrono::duration<double, std::milli>(when - last).count();
                if (ms < 0.0 || ms > kRestMs) residual = 0.0;
            }
            if ((notches > 0.0) != (residual > 0.0)) residual = 0.0;   // turned round
            hasLast = true;
            last = when;
            residual += notches;
            const double whole = std::trunc(residual + (residual > 0.0 ? kEpsilon : -kEpsilon));
            residual -= whole;
            return static_cast<int>(whole);
        }
        // ... of a wheel event: its measured travel, or its wheelDelta where
        // the platform measured none.
        int Add(const UCEvent& event) {
            if (event.wheelNotches == 0.0f) return event.wheelDelta;
            return Add(static_cast<double>(event.wheelNotches), event.timestamp);
        }
        void Reset() { residual = 0.0; hasLast = false; }

    private:
        // Ten tenths are a notch, though they do not add up to 1.0 exactly.
        static constexpr double kEpsilon = 1e-6;
        double residual = 0.0;
        std::chrono::steady_clock::time_point last;
        bool hasLast = false;
    };

} // namespace UltraCanvas

# UltraCanvasSmoothScroll — framework-wide smooth scrolling and zoom

`UltraCanvasSmoothScroll.h` / `core/UltraCanvasSmoothScroll.cpp`

Scrolling and wheel zoom **glide to their target instead of jumping**, in every
UltraCanvas application, without the application opting in. A wheel notch, a
page step, an arrow-key reveal or a zoom step is eased over ~150 ms with an
ease-out cubic — quick off the mark so the view answers the input at once,
gentle onto the target so it does not appear to stop dead.

Nothing about the *amount* scrolled changed: only how the view travels there.

---

## Application-wide defaults

Smooth scrolling is **on by default**. An application that wants the old instant
jumps, or a different feel, sets it once at start-up:

```cpp
#include "UltraCanvasSmoothScroll.h"

UltraCanvas::SetSmoothScrollingEnabled(false);   // instant everywhere
UltraCanvas::SetSmoothScrollDuration(220);       // a slower glide (ms)
```

| Function | Meaning |
|---|---|
| `SetSmoothScrollingEnabled(bool)` / `IsSmoothScrollingEnabled()` | Master switch. Off means every animated scroll and zoom lands immediately. |
| `SetSmoothScrollDuration(int ms)` / `GetSmoothScrollDuration()` | Length of one animated step. `<= 0` disables the animation as surely as the switch. |

Both are read **at the moment a scroll starts**, so a change takes effect on the
next wheel notch — there is nothing to re-apply to existing elements.

`ScrollbarStyle::smoothScrolling` and `ScrollbarStyle::smoothScrollDuration`
(see [UltraCanvasScrollbarExamples](UltraCanvasScrollbarExamples.md)) initialise from these same
values, which is what keeps the scrollbar-backed elements and the self-rendered
views in step. A style can still override either for one bar.

---

## What glides

Every element that scrolls through a real `UltraCanvasScrollbar` child —
containers, list and tree views, dropdowns, menus with a scrollbar — was already
animated by the scrollbar itself. The change is that the **self-rendered views**,
which keep their scroll position in plain members, now glide too:

| Element | What glides |
|---|---|
| `UltraCanvasFilerWidget` | Wheel; keyboard navigation revealing an entry (`EnsureVisible`) |
| `UltraCanvasAlbum` | Wheel (vertical, and horizontal in Filmstrip) |
| `UltraCanvasTextArea` | Wheel and the `ScrollUp/Down/Left/Right` API the page keys go through |
| `UltraCanvasTreeView` | Wheel (through the scrollbar where one is up, `ScrollBy` where not) |
| `UltraCanvasMenu` | Wheel over a scrolling item list |
| `UltraCanvasCalendarView` (date picker) | Wheel and the scroll track's page steps, in `Scrolling` nav mode |
| `UltraCanvasMarkdownDisplay` | Wheel (`ScrollBy`) |
| `UltraCanvasPDFView` | Wheel scrolling of the page and of the thumbnail strip |
| `UltraCanvasGanttChartElement` | Wheel (timeline, both axes) |
| `UltraCanvasKanbanBoardElement` | Wheel (board sideways, and each column on its own) |
| `UltraCanvasGitGraph` | Diff pane file list and diff text |

Wheel **zoom** eases in as well — the zoom factor is spread over the same
duration while the point under the cursor stays put:

| Element | |
|---|---|
| `UltraCanvasDiagramViewport` | The shared pan/zoom viewport: MindMap, NodeDiagram, CompositorDiagram |
| Class, ER, Flow, Sequence, Requirement, Pert diagrams; GitGraph; GourceTree; Dendrogram | Each element's own zoom-about-cursor |
| `UltraCanvasZoomPanImage` (image viewer), `UltraCanvasMediaSurface` (media viewer) | |
| `UltraCanvasVectorElement` | |
| `UltraCanvasContourChartElement`, `UltraCanvasTimelineChart` | |
| 3D charts (`ScatterPlot3D`, `ContourSurface3D`, `ContourSurfaceGL`) and `UltraCanvasSTLElement` | The camera dolly |

### What deliberately does not glide

- **Dragging a scrollbar thumb, or panning with the mouse.** The view has to
  track the pointer exactly; a glide chasing the cursor would trail the thing
  being dragged. Pressing a scrollbar also drops the hover state, since the
  pointer is parked on the bar rather than on content.
- **Keeping the text caret on screen.** `UltraCanvasTextArea::EnsureCursorVisible`
  runs on every keystroke and must be true the instant the key is handled, so it
  positions the view directly and cancels any glide the wheel started. Explicit
  scrolling (wheel, page keys) still glides.
- **Positioning, as opposed to scrolling.** Opening a folder, switching view
  type, `ScrollTo(line)`, a Go-to-line, fitting a diagram to its content, putting
  the viewport back on its anchor entry after a resize: these set where the view
  *is* rather than move it, so they land at once.
- **PDF wheel zoom.** Every intermediate scale would invalidate the rasterised
  page cache and re-render the page, so easing it would cost roughly nine full
  page rasterisations per notch. PDF *scrolling* glides; its zoom steps.
- **Value steppers.** The wheel over a spinner, a time picker or a paged
  calendar changes a value or flips a page — it is not scrolling.

### Not converted

Four views scroll by **whole rows or items** rather than by pixels — their scroll
position *is* a row index, and the renderer draws starting from that row. Easing
an index only spreads the same row-by-row steps over 150 ms, which reads worse
than the jump. Making them genuinely smooth means first changing the scroll
position to a pixel offset and teaching the paint and hit-test paths a sub-row
remainder, which is a change to each view rather than an adoption of this
animator:

- `UltraCanvasSpreadsheet` — the scroll position is a cell coordinate on the
  sheet model (`SetScrollPosition(row, col)`), read by the grid painter, the
  header painters, hit-testing and the scrollbar fractions.
- `UltraCanvasTextArea` in Hex editing mode (`hexFirstVisibleRow`).
- The `UltraCanvasNewDocumentDialog` document list (item indices, also used
  for click hit-testing). (`UltraCanvasFileDialog` used to be on this list; its
  folder tree is an `UltraCanvasTreeView` and its listing an
  `UltraCanvasFilerWidget`, both of which scroll smoothly.)

---

## Using it in a new element

An element that keeps its own scroll offset binds one animator per axis. The
writer is the single place the offset is stored, so an eased step goes through
exactly the clamp and repaint an instant scroll would:

```cpp
class MyListView : public UltraCanvasUIElement {
    int scrollOffsetY = 0;
    UltraCanvasSmoothScroll scrollAnimY;          // member
    static constexpr int kWheelStep = 40;

    void ClampScroll();                           // the element's own clamp
    int MaxScrollY() const;

public:
    MyListView(const std::string& id, float x, float y, float w, float h)
        : UltraCanvasUIElement(id, x, y, w, h) {
        // once (constructor)
        scrollAnimY.Bind([this] { return static_cast<double>(scrollOffsetY); },
                         [this](double v) {
                             scrollOffsetY = static_cast<int>(std::lround(v));
                             ClampScroll();
                             RequestRedraw();
                         });
    }

    bool OnEvent(const UCEvent& event) override {
        if (event.type == UCEventType::MouseWheel) {   // wheel / page key
            scrollAnimY.AnimateBy(-event.wheelDelta * kWheelStep, 0, MaxScrollY());
            return true;
        }
        return UltraCanvasUIElement::OnEvent(event);
    }
};
```

| Call | |
|---|---|
| `AnimateBy(delta, lo, hi)` / `AnimateTo(value, lo, hi)` | Glide. Consecutive calls **chain** onto the pending target, so a fast wheel spin is one long glide rather than a stutter. |
| `PendingValue()` | Where an in-flight glide is heading (the current value when idle). Ask this rather than reading the member when deciding "is the target already reached?". |
| `Jump(value, lo, hi)` | Land now, dropping any glide. |
| `Cancel()` | Drop a glide and leave the value where it got to — **call this before writing the bound member directly**, or the animation will overwrite it. |
| `SetDuration(ms)` | Per-instance override; `< 0` (default) follows the application-wide duration. |

The animator holds a repeating ~60 Hz timer only while a glide is running, and
stops it on landing and in its destructor.

## Using it for wheel zoom

Zooming about the cursor is multiplicative, and applying two factors in a row
about the same point is exactly the same as applying their product once — the pan
solve holds that point fixed after each application. `UltraCanvasSmoothZoom` uses
that: it eases in log space and hands the element a run of small **incremental
factors**, which the element applies with the very code it used for the single
one. No transform maths is duplicated or reinterpreted:

```cpp
class MyZoomView : public UltraCanvasUIElement {
    // members
    UltraCanvasSmoothZoom zoomAnim;
    Point2Di zoomCursor;
    double zoomLevel = 1.0, minZoom = 0.1, maxZoom = 10.0;

    // the element's own single-step zoom, which keeps `cursor` fixed
    void ApplyZoomFactorAtCursor(double factor, const Point2Di& cursor);

public:
    using UltraCanvasUIElement::UltraCanvasUIElement;

    bool OnEvent(const UCEvent& event) override {
        if (event.type != UCEventType::MouseWheel) return UltraCanvasUIElement::OnEvent(event);
        // wheel handler
        if (!zoomAnim.IsBound()) {
            zoomAnim.Bind([this](double f) { ApplyZoomFactorAtCursor(f, zoomCursor); },
                          [this] { RequestRedraw(); });
        }
        zoomCursor = event.pointer;
        zoomAnim.ZoomBy(event.wheelDelta > 0 ? 1.1 : 0.9, zoomLevel, minZoom, maxZoom);
        return true;
    }
};
```

The element keeps clamping its own zoom; the range passed to `ZoomBy` only stops
notches spun against a limit from piling up into a factor that would take a
visible moment to unwind.

For a zoom that steps **additively** rather than multiplicatively (as
`UltraCanvasVectorElement` does), use the plain `UltraCanvasSmoothScroll` on the
zoom level and re-solve the pan from a document anchor captured once at the start
of the gesture.

### A touchpad is not a wheel

A wheel notch is one step. A touchpad's two-finger scroll is not notches, but
arrives as a dense stream of wheel events, dozens a second. Counted as a notch
each, a short swipe scrolled a page away and zoomed several times further than
the wheel it was mistaken for.

Where the platform measures how far the wheel or the fingers moved, the event
says so in **`UCEvent::wheelNotches`**: `1.0` for a wheel's detent, `0.125`
for an eighth of one, signed as `wheelDelta`.

| Platform | `wheelNotches` |
|---|---|
| Windows | `WM_MOUSEWHEEL` / `WM_MOUSEHWHEEL`'s delta over `WHEEL_DELTA` |
| macOS | a trackpad's points, 40 to a notch; 0 for a classic wheel, whose accelerated lines are no measure |
| Wayland | a wheel's discrete step is `1.0`; smooth scrolling is the axis value over 10, and `wheelTouchpad` is set when the compositor names fingers as its source |
| the web | the wheel event's delta: 100 pixels or 3 lines to a notch |
| X11, Android, iOS | 0: X11 reports wheel buttons, a whole notch each |

#### Who gets what

The application sorts a measured event out before any element sees it
(`UltraCanvasApplicationBase::DispatchMeasuredWheel`), so that the two kinds of
element under the pointer each get what they understand:

- **An element that counts steps** - a spinner, a date picker, a diagram that
  zooms by the notch, every element written before the travel was measured -
  gets a `MouseWheel` event through `OnEvent` each time the travel adds up to a
  whole step, with the steps in `wheelDelta` and `wheelNotches` 0. `OnEvent`
  never sees a fraction: **code that reads `wheelDelta` there is right as it
  stands**, and no longer takes a touchpad's every small move for a notch.
- **An element that moves by an amount** - a scroll view, a zoom - overrides
  `OnWheelTravel(const UCEvent&)` and takes the travel itself, as smoothly as
  it comes. `event.WheelTravel()` is the notches the event stands for; true
  means taken, and no step event follows for that travel.

Both climb from the element under the pointer to the window, as the wheel
always has, and stop at the first element that takes either. One more rule
keeps a step-counting element and the scroll view around it from both
answering the same swipe: once an element has taken a step event, the elements
around it are no longer offered the travel in between - they get the steps it
leaves, whole. A sideways wheel (`MouseWheelHorizontal`) goes on as whole
steps. A window event filter for `MouseWheel` sees both: the travel as it
comes (`wheelNotches` not 0) and the whole steps (`wheelNotches` 0) - one that
counts steps acts on the latter, one that only notes activity needs neither
told apart.

`UltraCanvasContainer` (through its scrollbars), `UltraCanvasListView`,
`UltraCanvasTreeView`, `UltraCanvasTextArea`, `UltraCanvasFilerWidget`,
`UltraCanvasAlbum`, `UltraCanvasFontViewer`, `UltraCanvasPDFView` and the media
viewer's picture take travel. A class derived from `UltraCanvasContainer` does
not inherit that - it may count the wheel in steps in its own `OnEvent` - and
opts in with one line:

```cpp
class MyScrollPanel : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    bool OnWheelTravel(const UCEvent& event) override { return ScrollByWheelTravel(event); }
};
```

#### Scrolling by travel

An element with a scrollbar child hands the travel to it:
`UltraCanvasScrollbar::ScrollByTravel(event.WheelTravel())` scrolls the
distance `ScrollByWheel` gives a notch, and that share of it for a fraction. A
whole notch or more glides; a touchpad's fraction is smooth already and lands
at once (unless a glide is in flight, which it extends).

An element that owns its offset asks its animator the same way:

```cpp
class MyScrollingView : public UltraCanvasUIElement {
    static constexpr double kWheelStep = 64.0;   // px per notch
    double scrollY = 0.0;
    UltraCanvasSmoothScroll scrollAnim;

    double MaxScrollY() const { return 2000.0; }

public:
    MyScrollingView(const std::string& id, float x, float y, float w, float h)
            : UltraCanvasUIElement(id, x, y, w, h) {
        scrollAnim.Bind([this] { return scrollY; },
                        [this](double v) { scrollY = v; RequestRedraw(); });
    }

    // a measured event: a notch glides, a touchpad's fraction lands at once
    bool OnWheelTravel(const UCEvent& event) override {
        scrollAnim.MoveByTravel(-event.WheelTravel(), kWheelStep, 0, MaxScrollY());
        return true;
    }

    // whole steps: an unmeasured platform
    bool OnEvent(const UCEvent& event) override {
        if (event.type != UCEventType::MouseWheel) return UltraCanvasUIElement::OnEvent(event);
        scrollAnim.AnimateBy(-event.wheelDelta * kWheelStep, 0, MaxScrollY());
        return true;
    }
};
```

An override that counts part of what it does in steps - a text view whose
Ctrl+wheel changes the font size, a page that turns at its edge - keeps an
`UltraCanvasWheelSteps` for that part and still answers true:

```cpp
class MyTextView : public UltraCanvasUIElement {
    UltraCanvasWheelSteps fontSteps;
    int fontSize = 12;
    double scrollY = 0.0;

public:
    using UltraCanvasUIElement::UltraCanvasUIElement;

    bool OnWheelTravel(const UCEvent& event) override {
        if (!event.ctrl) {
            scrollY -= event.WheelTravel() * 48.0;
        } else if (const int steps = fontSteps.Add(event)) {
            fontSize += steps;          // ten tenths of a notch: one size
        }
        RequestRedraw();
        return true;
    }
};
```

`UltraCanvasWheelSteps::Add` answers the whole steps a piece of travel
completes and keeps the rest for the next event - unless the wheel turns round
or rests for a second (`kRestMs`) first: half a notch left over from a swipe a
while ago does not make the next touch a step. The application keeps one for
each wheel axis.

#### Zooming by travel

`UltraCanvasWheelZoomStep` gives each wheel event the share of a notch it
stands for. A zoom keeps one of these and raises its notch factor to that
weight:

```cpp
class MySteppedZoomView : public UltraCanvasUIElement {
    UltraCanvasWheelZoomStep wheelZoomStep;
    double zoomLevel = 1.0;

    bool ZoomByWheel(const UCEvent& event) {
        // 1.1 for a notch, less for a touchpad's small step
        const double factor = wheelZoomStep.Factor(1.1, event);
        zoomLevel = UltraCanvasWheelZoomStep::ZoomsIn(event) ? zoomLevel * factor
                                                             : zoomLevel / factor;
        RequestRedraw();
        return true;
    }

public:
    using UltraCanvasUIElement::UltraCanvasUIElement;

    bool OnWheelTravel(const UCEvent& event) override { return ZoomByWheel(event); }
    bool OnEvent(const UCEvent& event) override {
        if (event.type != UCEventType::MouseWheel) return UltraCanvasUIElement::OnEvent(event);
        return ZoomByWheel(event);
    }
};
```

| The event | Weight |
|---|---|
| measured its travel (`wheelNotches` is not 0) | exactly that travel: `0.125` for an eighth of a notch, `3` for a wheel spun three notches in one event - whatever the timing |
| ... from a touch surface (`wheelTouchpad`) | a third of it (`kTouchpadShare`): the platform counts its notches for scrolling, and a swipe covers far more of them than a hand turns a wheel |
| did not (X11's wheel buttons, Android, iOS, a classic wheel on macOS, an event made by hand) | by the time since the wheel event before (`UCEvent::timestamp`): a notch's interval apart or more (`kNotchIntervalMs`, 60 ms) is a notch and counts in full; closer together the events are a stream, and each counts for its share of that interval, down to a third of a notch (`kStreamWeight`) |

`ZoomsIn(event)` is the direction: the measured travel's sign where there is
one, `wheelDelta`'s otherwise (they agree - `wheelDelta` is the travel rounded
to whole steps, never to 0).

`Weight(event)` alone returns the share, for a zoom that is not a factor;
`Weight(when)` and `Factor(notchFactor, when)` go by the timing only, for a
caller that has no event. The media viewer's image surface and
`UltraCanvasPDFView` zoom through `Factor(notchFactor, event)`.

---

## See also

- [UltraCanvasScrollbarExamples](UltraCanvasScrollbarExamples.md) — the scrollbar
  control, which animates its own position and now takes its defaults from here.
- [UltraCanvasFilerWidget](UltraCanvasFilerWidget.md) — its hover icon menu and
  tooltip re-derive on every eased step, so they follow the file that is under
  the cursor as the folder glides past.

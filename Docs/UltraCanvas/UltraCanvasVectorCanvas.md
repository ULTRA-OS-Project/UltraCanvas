# UltraCanvas Vector Editing: VectorCanvas, VectorEdit, BezierPath

<!-- doc-check: std::vector<VectorEdit::ElementPtr> els; VectorEdit::ElementPtr el; Point2Dd pivot; std::shared_ptr<VectorStorage::VectorGroup> otherGroup; std::shared_ptr<VectorStorage::VectorPath> path; struct EditorTool { void OnPress(const VectorPointerEvent& e); void OnDrag(const VectorPointerEvent& e); void OnRelease(const VectorPointerEvent& e); bool OnKey(const UCEvent& k); void DrawOverlay(IRenderContext* ctx, const VectorViewTransform& v); }; std::shared_ptr<EditorTool> tool; -->

## Contents

- [Overview](#overview)
- [The document and its Ids](#the-document-and-its-ids)
- [Selection](#selection)
- [History](#history)
- [Hit testing](#hit-testing)
- [Operations](#operations)
  - [Pixel alignment](#pixel-alignment)
- [The Bézier node model](#the-bézier-node-model)
- [The canvas element](#the-canvas-element)
- [Tests](#tests)

## Overview

The **vector-editing layer** is what a vector drawing editor needs on top of
the vector document model: a selection, undo / redo, geometric hit testing,
the operations an editor's commands are made of, a node model for editing
paths, and an element that displays the document with rulers, guides, grid,
snapping and selection handles and hands pointer events to the active tool.
It is the vector twin of the raster-editing layer in
[UltraCanvasPaintSurface](UltraCanvasPaintSurface.md) and follows the same
split: the model and its editing companions know nothing about windows,
one element shows them, and an application owns the tools. The
investigation behind it is
[`Docs/Research/ArtCreatorVectorCanvasProposal.md`](../Research/ArtCreatorVectorCanvasProposal.md).

| Class | What it is | Files |
|---|---|---|
| `VectorStorage::VectorDocument` | The drawing: layers → groups → elements with styles, transforms and paths; read and written by every vector format (see [UltraCanvasVectorConverters](UltraCanvasVectorConverters.md)) | `include/DataFormats/UltraCanvasVectorStorage.h` |
| `VectorRenderer` | Draws a document, layer or element into any `IRenderContext`; `BuildVectorElementOutline` puts one element's outline on a context | `include/DataFormats/UltraCanvasVectorRenderer.h` |
| `VectorEdit::VectorSelection` | Ordered selected elements, their document-space bounds, listeners, re-binding by Id after an undo | `include/DataFormats/UltraCanvasVectorEdit.h`, `core/DataFormats/UltraCanvasVectorEdit.cpp` |
| `VectorEdit::VectorHistory` | Labelled undo / redo by document snapshots, coalescing, a memory budget | same |
| `VectorEdit::VectorHitTester` | Geometric fill / stroke hit testing with a tolerance, through every ancestor transform; rectangle queries | same |
| `VectorEdit` operations | Transform about a pivot, bake a transform, z-order, group / ungroup / reparent, delete, duplicate, align, distribute, convert to path, snap to an icon's pixel grid | same |
| `UltraCanvasBezierPath` | Anchors that own their handles: the editing model of a path, with split / node types / hit tests / polyline fitting and a lossless round trip to `PathData` | `include/UltraCanvasBezierPath.h`, `core/UltraCanvasBezierPath.cpp` |
| `UltraCanvasVectorCanvas` | The element: pasteboard, page, grid, rulers, guides, snapping, selection handles, tool hooks in document coordinates | `include/UltraCanvasVectorCanvas.h`, `core/UltraCanvasVectorCanvas.cpp` |
| `UltraCanvasGradientEditor` | The stops of a gradient on a strip | [UltraCanvasGradientEditor](UltraCanvasGradientEditor.md) |

**Version**: 1.1.0 - Pixel alignment: `SnapToPixels`, `SnapToPixel`
**Last Modified**: 2026-10-14
**Author**: UltraCanvas Framework

Everything here is in the core library. The Vector plugin
(`ULTRACANVAS_PLUGIN_VECTOR`) adds the file formats; without it a document
can still be created, edited, drawn and rasterized.

## The document and its Ids

Coordinates are points. An element's `Transform` maps its own space into
its parent's; `GetGlobalTransform()` composes every ancestor. Selection and
history find elements again **by Id** after an undo (the objects are
replaced), so an editor gives every element an Id:

```cpp
#include "DataFormats/UltraCanvasVectorEdit.h"
using namespace UltraCanvas;
using namespace UltraCanvas::VectorEdit;

auto doc = std::make_shared<VectorStorage::VectorDocument>();
doc->Size = {595, 842};                         // A4 in points
auto layer = doc->AddLayer("Layer 1");
auto rect = std::make_shared<VectorStorage::VectorRect>();
rect->Bounds = {100, 100, 200, 120};
rect->Style.Fill = Color(220, 60, 40, 255);
rect->Id = GenerateId();                        // or EnsureIds(*doc) after loading a file
layer->AddChild(rect);
```

`GenerateId` counts from 1 in every run of a program, and `EnsureIds` moves
the count past the Ids a document holds. Call it on every document that is
opened, also one whose elements all have an Id: without it a new shape or a
copy gets the Id of one saved earlier, and an undo selects the wrong one.
`ReserveId(id)` does the same for a single Id the program did not generate,
as a name the user typed.

Tree helpers: `ParentOf`, `IndexInParent`, `LayerOf`, `TopLevelOf` (the
layer's child that contains an element — what a click selects unless the
user goes "inside" a group), `ParentToDocument` (the matrix from an
element's parent space to the document), `DocumentBounds` (an element's
geometry box in document space - a line's box runs down its middle),
`PaintBounds` (the box it paints, its line included: half the width to
each side, miter points within the limit, square and round caps,
arrowheads, a width profile's or brush's widest point; measured through
every transform, so a turned line is not a box around its box),
`OwnPaintBounds` (the same before the element's own transform),
`AllElements`, `Detach`.

## Selection

```cpp
VectorSelection selection;
selection.Set(rect);                // or Set({a, b}), Add, Remove, Toggle, Clear
selection.Bounds();                 // union of PaintBounds (lines included), document units
selection.AddListener([&] { canvas->Refresh(); });
```

`Rebind(doc)` re-resolves the selected Ids against the document — the
history's `onChanged` is the place to call it.

## History

`VectorHistory` snapshots the whole document on `BeginEdit(label)` and again
on `EndEdit()`, keeps the pair, and restores a snapshot into the *live*
document object on `Undo()` / `Redo()` — the `shared_ptr` the canvas holds
stays valid, the elements inside are new. It is the simple, always-correct
choice; a per-subtree scheme can replace it behind the same API when
documents grow large enough to need one.

```cpp
VectorHistory history(doc);
history.onChanged = [&] { selection.Rebind(*doc); canvas->Refresh(); };

history.Record("Move", [&] { TranslateElements(selection.Elements(), 10, 0); });

// A drag: one entry from press to release.
history.BeginEdit("Scale");
// on every drag event:
ScaleElements(selection.Elements(), sx, sy, pivot);
history.EndEdit();

// Repeated nudges collapse into one step.
history.Record("Nudge", [&] { TranslateElements(selection.Elements(), 1, 0); }, /*coalesce*/ true);

// Several edits, one undo step (a script, a macro): BeginEdit / EndEdit and
// Record inside work as always and leave no entries of their own.
history.BeginGroup("Run Script");
history.Record("Move", [&] { TranslateElements(selection.Elements(), 10, 0); });
history.MarkGroupEdited();      // for a change made without BeginEdit
history.EndGroup();             // or CancelGroup(): as it was at BeginGroup

history.Undo();  history.Redo();  history.UndoLabel();
history.SetMemoryLimit(256 * 1024 * 1024);
```

`CancelEdit()` restores the state at `BeginEdit` (Escape during a drag, or a
press that moved nothing). `onChanged` fires for it too, as the document's
content was replaced; `LastChange()` says what the change was - `Edit`,
`Undo`, `Redo`, `Cancel` or `Clear` - so a host that keeps an "unsaved
changes" flag leaves it alone after a `Cancel`:

```cpp
history.onChanged = [&] {
    if (history.LastChange() != VectorHistory::Change::Cancel) modified = true;
    selection.Rebind(*doc);
    canvas->Refresh();
};
```

`BeforeLastStep()` and `AfterLastStep()` are the document before and after
the step Undo would take back - the history's own snapshots, to read only,
null when there is none. Compared, they say what was done.

An edit made with `coalesce` (the same label as the step before) grows that
step instead of adding one; `LastEditJoined()` says so for the `Edit` just
reported. A host that keeps its own list of the steps - a drawing of several
pages, each with its history, undone in the order things were done - adds a
step only when it is `false`:

```cpp
history.onChanged = [&] {
    if (history.LastChange() == VectorHistory::Change::Edit && !history.LastEditJoined())
        steps.push_back(page);   // one step on the drawing's list
};
```

## Hit testing

```cpp
VectorHitTester tester;
auto hit = tester.HitTest(*doc, docPoint, /*tolerance in doc units*/ 2.0);
if (hit) { hit->element; hit->topLevel; hit->layer; hit->onFill; hit->onStroke; }
auto inside = tester.ElementsIn(*doc, marqueeRect, /*fullyInside*/ true);
```

Fills are tested with the element's fill rule, strokes with the element's
width grown by the tolerance (so a hairline is still clickable), text and
images by their boxes; locked and hidden layers are skipped. The tester
keeps a small geometry-only render context, so it works with no window,
and the canvas wraps it with the tolerance given in screen pixels.

## Operations

All edit the model in place; wrap them in the history.

```cpp
TranslateElements(els, dx, dy);
ScaleElements(els, sx, sy, pivot);            // pivot in document units
RotateElements(els, radians, pivot);
SkewElements(els, radX, radY, pivot);
TransformElements(els, Matrix3x3::Scale(2, 2)); // any document-space Matrix3x3
BakeTransform(el);                            // write the transform into the geometry

ReorderElements(els, ZOrderMove::ToFront);    // ToFront / Forward / Backward / ToBack
auto group = GroupElements(els);              // into the topmost member's parent
auto freed = UngroupElements({group});        // placement preserved both ways; clip views, blends and moulds dissolve too
ReparentElement(el, otherGroup, 0);           // child index in the new parent, -1 = the end

DeleteElements(els);
auto copies = DuplicateElements(els, 10, 10); // above the originals, fresh Ids
AlignElements(els, AlignMode::Left);          // to the selection, or a reference rect (the page)
DistributeElements(els, DistributeMode::HorizontalCenters);
auto path = ConvertToPath(el);                // rect / circle / ellipse / line / polygon → path, in place, keeping style and effects
auto made = CombineShapes(selection.Elements(), CombineOp::Subtract); // Xara's Combine Shapes: the front shape
                                              // cuts the others (Add / Intersect: one shape, the back one's style)
```

### Pixel alignment

An icon is drawn for the size it is shown at, and is sharp there only
where its straight edges fall on whole pixels. `SnapToPixels` moves shapes
onto the pixel grid of that size: `pixel` is the width of one icon pixel
in document units (the page's width divided by the icon's size), and the
grid starts at `origin`, the page's corner.

```cpp
const auto result = SnapToPixels(els, 1.0, Point2Dd(0, 0)); // a 24-unit page drawn at 24 px
// result.aligned: shapes moved; result.skipped: text, images, rotated shapes
double x = SnapToPixel(2.3, 1.0, 0.0, true);  // 2.5: a pixel centre
double y = SnapToPixel(2.3, 1.0);              // 2.0: a pixel edge
```

Line widths become whole pixels (at least one). A shape whose line is an
odd number of pixels wide lands on pixel centres - a 1 px line there covers
one row of pixels fully - and one with an even width or no line on pixel
edges. Rectangles keep at least a pixel each way and whole-pixel corner
radii; circles and ellipses snap by the edges of their bounds, so any
diameter stays possible; paths are made absolute and their nodes snapped,
each curve's control points moving with their node, and a curve that fits
inside one pixel becomes a straight line. Groups are aligned through their
children, following any transform that only scales and moves; text,
images and rotated or skewed shapes are left as they are. ArtCreator's icon
mode calls it (Arrange > Snap to Pixels).

A document-space matrix `M` lands on an element as `T' = P⁻¹·M·P·T`, `P`
being its parent-to-document map, so children of transformed groups move
where the user expects.

## The Bézier node model

`VectorStorage::PathData` is a command stream (relative forms, H / V,
smooth shorthands, arcs) — right for files, wrong to edit. A shape editor
converts a path to `UltraCanvasBezierPath` on entry and back on every edit:

```cpp
#include "UltraCanvasBezierPath.h"

auto bezier = UltraCanvasBezierPath::FromPathData(path->Path);   // all command kinds accepted
auto& sp = bezier.subpaths[0];
int n = sp.InsertNodeAt(/*segment*/ 1, /*t*/ 0.5);   // de Casteljau: the shape is unchanged
sp.SetNodeType(n, BezierNodeType::Symmetric);        // Corner / Smooth / Symmetric rules
sp.MoveHandle(n, /*outgoing*/ true, p);              // the other handle follows the rule
sp.DragSegment(1, 0.3, delta);                       // "drag the line" gesture
auto hit = bezier.HitTestOutline(p, tolerance);      // subpath, segment, t, distance
auto node = bezier.HitTestNode(p, tolerance);
path->Path = bezier.ToPathData();                    // absolute M / L / C / Z
path->Path.InvalidateCache();
```

Every segment is a line or a cubic. `FromPolyline(points, closed,
tolerance)` turns a freehand stroke into a smooth path (Douglas-Peucker
simplification, Catmull-Rom tangents); `BuildPath(ctx)` emits the geometry
for a preview; `FromSVGPathData` / `ToSVGPathData` are the string forms.
The design is the one in
[UltraCanvasBezierEditorProposal](UltraCanvasBezierEditorProposal.md).

## The canvas element

```cpp
#include "UltraCanvasVectorCanvas.h"

// Sizeless: the parent's layout sizes the canvas. Give it flex-grow (or a
// grid cell) so it fills the space the rest of the window leaves.
auto canvas = CreateVectorCanvas("canvas");
canvas->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

// Or, on a page that places its widgets at fixed coordinates, build the
// canvas WITH its box:
//   auto canvas = CreateVectorCanvas("canvas", 10, 130, 720, 600);
// `SetBounds()` on a sizeless canvas is not the same thing: it moves
// finalBounds without stamping the CSS width/height or position, so the
// next layout pass re-flows the canvas as a zero-height in-flow child and
// the drawing area disappears.

canvas->SetDocument(doc);
canvas->SetSelection(selectionPtr);            // shared with the tools and panels
canvas->SetShowRulers(true);
canvas->SetRulerUnit(72.0 / 25.4, "mm");
VectorGridSpec grid; grid.visible = true; grid.spacing = 10; grid.subdivisions = 2;
canvas->SetGrid(grid);
VectorSnapOptions snap; snap.toGrid = true; snap.toGuides = true; snap.toObjects = true;
canvas->SetSnapOptions(snap);

canvas->onToolPress   = [&](const VectorPointerEvent& e) { tool->OnPress(e); };
canvas->onToolDrag    = [&](const VectorPointerEvent& e) { tool->OnDrag(e); };
canvas->onToolRelease = [&](const VectorPointerEvent& e) { tool->OnRelease(e); };
canvas->onToolKey     = [&](const UCEvent& k) { return tool->OnKey(k); };
canvas->onDrawOverlay = [&](IRenderContext* ctx, const VectorViewTransform& v) { tool->DrawOverlay(ctx, v); };
canvas->onViewChanged = [&] { statusBar->SetZoom(canvas->GetZoom()); };
```

What the element does by itself:

- **View.** Wheel zooms about the cursor (shift + wheel pans), space or the
  middle button pans, `+` / `-`, Ctrl+0 (page), Ctrl+1 (100 %).
  `SetZoom` / `SetZoomAt` / `ZoomStep` / `ZoomToPage` / `ZoomToPageWidth` /
  `ZoomToDrawing` / `ZoomToSelection` / `ZoomToRect` / `CenterOn` / `PanBy`; `DocToView` / `ViewToDoc` /
  `PixelsToDoc`; `VisibleDocRect`, `CanvasArea`.
- **Scrollbars.** One along the bottom and one down the right
  (`UltraCanvasScrollbar`, in the application's scrollbar style and the
  theme's colours), each shown while the page - the drawing, for a document
  without a page size - is not all in view on its axis: zoomed in past the
  canvas area, or moved partly off it. Once the page is back in view the
  bar goes.
  - A bar scrolls the page with 24 pixels of pasteboard round it from end
    to end. A view moved further out than that by hand (the Push tool, the
    wheel) is part of the bar's range while it lasts.
  - A bar that shows takes its track off `CanvasArea()`. A fit
    (`ZoomToPage`, `ZoomToRect`, `ZoomToPageWidth`) works with the area
    without them: a page that fits needs none.
  - Over a bar the wheel scrolls it, the pointer is an arrow whatever the
    tool's cursor, and nothing reaches the tool. A drag of a tool's own
    that passes over a bar stays the tool's.
  - `SetShowScrollbars(false)` turns them off; `GetHorizontalScrollbar()` /
    `GetVerticalScrollbar()` give the bars (`IsVisible()`, `GetBounds()`
    element-local, the scroll position in view pixels).
- **Page** on a pasteboard with a shadow; **grid** with subdivisions that
  hide when too dense; **rulers** in any unit with the pointer marked;
  **guides** pulled out of the rulers, alt-dragged to move, dropped back
  on a ruler to delete (`SetGuidesDraggable`, `AddGuide`, `SetGuides`,
  `onGuidesChanged`).
- **Snapping** — `Snap(docPoint, &result)` to guides, page edges and
  centre, other objects' box edges and centres, and the grid, within
  `radiusPixels`; guides beat the page, the page beats objects, objects
  beat the grid at equal distance. Every pointer event carries both the
  raw and the snapped point.
- **Selection handles** — eight scale handles, or in `Rotate` mode round
  rotate handles at the corners, skew diamonds at the edges, a movable
  rotation centre and a rotation handle (`SetHandleMode`, `SetRotationCenter`,
  `onHandleModeChanged`, `onRotationCenterChanged`); `HitTestHandle`
  tells a selector tool which one is under the pointer (`Rotation` for the
  rotation handle), `Body` when the pointer is inside the bounds, `NoHandle`
  otherwise.
  - The frame is the box the selection paints - a thick line's width
    included (`VectorEdit::PaintBounds`) - and so are the outlines of
    several selected objects and the edges object snapping finds. It is
    measured once per paint and once per hit test.
  - In `Rotate` mode one selected object shows its own box turned and
    sheared as it is, and the handles sit on that frame; several objects
    show their upright bounds. `SelectionFrame()` returns the frame's four
    corners, `SelectionFramePoint(fx, fy)` a point across it and
    `SelectionFrameFraction(p)` the way back.
  - The rotation handle starts at the rotation centre and points the way
    the selection is turned (`RotationHandleAngle()`, degrees
    counter-clockwise from up): `VectorRotationHandleStyle::Dial` (the
    default) draws a ring of 15° ticks round the centre with a wedge from 0
    to the angle and the knob on the ring, `Stem` a line to a knob just
    beyond the frame (`SetRotationHandleStyle`).
  - A selector tool reports the handle it drags with `SetDraggedHandle`;
    while a turning handle (a rotate corner or the rotation handle) is
    dragged, the frame and the other handles are hidden and the objects
    turn on their own, with the centre and the rotation handle over them.
    `SetRotationHandleAngle` makes the handle follow the drag (several
    objects have no angle of their own); `nullopt` hands it back.
  - A centre set with `SetRotationCenter` stays while the same objects
    stay selected - an edit that selects them again keeps it - and is
    dropped when the selection changes (`HasRotationCenter`).
- **Hit testing** — `HitTest(docPoint, tolerancePixels)` and
  `ElementsIn(rect, fullyInside)` over the document. `ElementsIn` measures
  each object by what it paints, its line included, so a marquee that cuts
  through a thick line does not take it with `fullyInside`.
- **Tool hooks** — `onToolPress / Drag / Release / Hover / DoubleClick`
  with a `VectorPointerEvent` (`doc`, `snapped`, `snap`, `view`, button,
  modifiers, pressure, `insidePage`), `onToolKey`, `onDrawOverlay` in view
  coordinates after the handles and before the rulers, `onViewChanged`,
  `onFilesDropped`, and `onFilesDroppedAt(files, docPoint)` - the same with
  the document point under the drop, called instead when set (a drawing
  program places a dropped picture there); `SetToolCursor`, `SetPanMode`.
- **Theme** — the canvas follows the theme: the pasteboard and the
  rulers take the look (`UltraCanvasTheme::ForThisLook` of their light
  colours, so a dark theme gives a dark surround); the page keeps the
  drawing's colour. `SetPasteboardColor` sets a pasteboard the theme then
  leaves alone.
- **Display quality** — `SetDisplayQuality(VectorDisplayQuality)`:
  `Outline` draws every shape's outline as a one-pixel line and fills
  nothing (no clips, effects or transparency either, so a shape hidden under
  another or clipped away can still be found), `Simple` draws fills and lines
  without antialiasing, `Normal` (the default) draws everything antialiased.
  The same setting is `VectorRenderOptions::DisplayQuality` (with
  `OutlineColor`) on a `VectorRenderer` drawn outside the canvas.
- **Invalidation** — `InvalidateDoc(rect)` after an edit, or `Refresh()`.

The element never edits the document and owns no tool: a selector, a pen,
a shape tool are application classes that receive these events and call
`VectorEdit` inside a `VectorHistory` edit. It is registered in the element
catalogue ([UltraCanvasUIElements](UltraCanvasUIElements.md)) alongside
`UltraCanvasPaintSurface`.

## Tests

`Tests/VectorEditTest.cpp` (CTest `VectorEditTest`) covers the node model,
selection, history, hit testing, every operation, the canvas's view maths,
snapping, handles and scrollbars, and the gradient editor — all without a
window.
`Tests/VectorModelTest.cpp` covers the model and the renderer.
`Tests/VectorPixelSnapTest.cpp` (CTest `VectorPixelSnapTest`) covers
`SnapToPixels` and `SnapToPixel`.

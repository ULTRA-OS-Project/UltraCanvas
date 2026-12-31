// Tests/VectorEditTest.cpp
// The vector editing layer: UltraCanvasBezierPath (storage round trip,
// de Casteljau split, node-type rules, outline and node hit tests, polyline
// fitting), VectorEdit::VectorSelection (bounds, rebinding after undo),
// VectorEdit::VectorHistory (undo / redo / cancel / coalesce / budget),
// VectorEdit::VectorHitTester (fill, stroke, tolerance, transforms,
// locked layers) and the operations (transform about a pivot, z-order,
// group / ungroup with placement preserved, align, distribute, duplicate,
// convert to path, bake transform), and UltraCanvasVectorCanvas's view,
// snapping and handles - rotate mode's turned frame and rotation handle.
//
// Usage: VectorEditTest
// Exit code is the number of failed checks.
// Version: 1.5.1 - VectorHistory::LastEditJoined, for a coalesced edit and an edit in a group
// Version: 1.5.0 - VectorHistory groups: many edits as one undo step, given up as one
// Version: 1.4.1 - VectorHistory::LastChange: edit, undo, redo, and a click's cancelled edit
// Version: 1.4.0 - the canvas's scrollbars: shown while the page is not all in view, scrolled by
//                  position, by the thumb and by the wheel, off the tool's hands
// Version: 1.3.1 - ConvertToPath keeps the effects
// Version: 1.3.0 - PaintBounds: a line's width in the box, caps, joins, transforms
// Version: 1.2.0 - the canvas's turned frame, rotation handle and kept rotation centre
// Version: 1.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasBezierPath.h"
#include "DataFormats/UltraCanvasVectorEdit.h"
#include "DataFormats/UltraCanvasVectorGeometry.h"
#include "UltraCanvasImage.h"
#ifndef UC_TEST_HAS_VECTOR_CANVAS
#define UC_TEST_HAS_VECTOR_CANVAS 1
#endif
#if UC_TEST_HAS_VECTOR_CANVAS
#include "UltraCanvasVectorCanvas.h"
#include "UltraCanvasScrollbar.h"
#include "UltraCanvasRenderContext.h"
#endif
#include "UltraCanvasGradientEditor.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <string>

using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;
using namespace UltraCanvas::VectorEdit;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what.c_str()); }
    else std::printf("  ok: %s\n", what.c_str());
}

bool Near(double a, double b, double tol = 1e-6) { return std::fabs(a - b) <= tol; }
bool NearPt(const Point2Dd& p, double x, double y, double tol = 1e-6) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
bool NearRect(const Rect2Dd& r, double x, double y, double w, double h, double tol = 1e-6) {
    return Near(r.x, x, tol) && Near(r.y, y, tol) && Near(r.width, w, tol) && Near(r.height, h, tol);
}

std::shared_ptr<VectorRect> MakeRect(double x, double y, double w, double h, const std::string& id = "") {
    auto r = std::make_shared<VectorRect>();
    r->Bounds = Rect2Dd{x, y, w, h};
    r->Style.Fill = Color(0, 0, 0, 255);
    r->Id = id;
    return r;
}

} // namespace

int main() {
    UCImage::InitializeImageSubsysterm("VectorEditTest");

    // ===== Bezier path: storage round trip =====
    {
        auto bp = UltraCanvasBezierPath::FromSVGPathData("M 10 10 L 100 10 C 120 10 140 30 140 50 Q 140 90 100 90 Z");
        Check(bp.has_value(), "SVG path data parses into a Bezier path");
        if (bp) {
            Check(bp->subpaths.size() == 1 && bp->subpaths[0].closed, "one closed subpath");
            Check(bp->subpaths[0].nodes.size() == 4, "four nodes (the quadratic became a cubic)");
            Check(bp->subpaths[0].SegmentIsLine(0) && !bp->subpaths[0].SegmentIsLine(1), "line and curve segments are told apart");
            Check(bp->subpaths[0].nodes[2].handleInActive && bp->subpaths[0].nodes[1].handleOutActive, "cubic handles are active");
            PathData back = bp->ToPathData();
            Check(back.commands.size() == 5, "writes back as M L C C Z");
            auto again = UltraCanvasBezierPath::FromPathData(back);
            Check(again.subpaths.size() == 1 && again.subpaths[0].nodes.size() == 4, "round trip keeps the node count");
        }
    }

    // ===== Bezier path: split, node types, hit tests =====
    {
        UltraCanvasBezierSubpath sp;
        BezierNode a; a.anchor = {0, 0}; a.handleOut = {0, 50}; a.handleOutActive = true;
        BezierNode b; b.anchor = {100, 0}; b.handleIn = {100, 50}; b.handleInActive = true;
        sp.nodes = {a, b};
        const Point2Dd mid = sp.EvaluateSegment(0, 0.5);
        Check(NearPt(mid, 50, 37.5), "cubic evaluates (midpoint of a symmetric arch)");
        const int idx = sp.InsertNodeAt(0, 0.5);
        Check(idx == 1 && sp.nodes.size() == 3, "InsertNodeAt adds a node between");
        Check(NearPt(sp.nodes[1].anchor, 50, 37.5), "the new node sits on the curve");
        // Shape preserved: the point at t=0.25 of the original equals t=0.5 of the first half.
        UltraCanvasBezierSubpath orig; orig.nodes = {a, b};
        Check(NearPt(sp.EvaluateSegment(0, 0.5), orig.EvaluateSegment(0, 0.25).x, orig.EvaluateSegment(0, 0.25).y, 1e-6),
              "the split preserves the curve's shape");
        Check(sp.nodes[1].type == BezierNodeType::Smooth, "a split node is smooth");
        sp.SetNodeType(1, BezierNodeType::Symmetric);
        const Point2Dd& n = sp.nodes[1].anchor;
        const double lin = std::hypot(sp.nodes[1].handleIn.x - n.x, sp.nodes[1].handleIn.y - n.y);
        const double lout = std::hypot(sp.nodes[1].handleOut.x - n.x, sp.nodes[1].handleOut.y - n.y);
        Check(Near(lin, lout, 1e-6), "Symmetric makes the handles equal");
        sp.MoveHandle(1, true, Point2Dd(n.x + 30, n.y));
        Check(NearPt(sp.nodes[1].handleIn, n.x - 30, n.y, 1e-6), "moving one handle of a symmetric node mirrors the other");
        sp.SetNodeType(1, BezierNodeType::Corner);
        sp.MoveHandle(1, true, Point2Dd(n.x + 30, n.y + 30));
        Check(NearPt(sp.nodes[1].handleIn, n.x - 30, n.y, 1e-6), "a corner node's handles are independent");
        auto hit = sp.HitTestOutline(Point2Dd(50, 40), 5);
        Check(hit.has_value() && hit->distance < 5, "HitTestOutline finds the curve near a point");
        Check(!sp.HitTestOutline(Point2Dd(50, 200), 5).has_value(), "HitTestOutline misses far away");
        UltraCanvasBezierSubpath square;
        for (auto p : {Point2Dd(0, 0), Point2Dd(10, 0), Point2Dd(10, 10), Point2Dd(0, 10)}) { BezierNode q; q.anchor = p; square.nodes.push_back(q); }
        square.closed = true;
        Check(square.ContainsPoint(Point2Dd(5, 5)) && !square.ContainsPoint(Point2Dd(15, 5)), "ContainsPoint on a closed polygon");
        Check(NearRect(square.Bounds(), 0, 0, 10, 10), "Bounds of a square");
    }

    // ===== Bezier path: polyline fitting =====
    {
        std::vector<Point2Dd> pts;
        for (int i = 0; i <= 100; ++i) pts.emplace_back(i, std::sin(i / 10.0) * 20 + (i % 2) * 0.2);
        auto fitted = UltraCanvasBezierPath::FromPolyline(pts, false, 1.0);
        Check(fitted.subpaths.size() == 1 && fitted.subpaths[0].nodes.size() < 40 && fitted.subpaths[0].nodes.size() > 4,
              "FromPolyline simplifies a noisy stroke to a handful of smooth nodes");
        Check(fitted.subpaths[0].nodes[1].type == BezierNodeType::Smooth, "fitted interior nodes are smooth");
        auto simple = SimplifyPolyline({{0, 0}, {5, 0.1}, {10, 0}}, 0.5);
        Check(simple.size() == 2, "Douglas-Peucker drops a point within tolerance");
    }

    // ===== Document, selection, hit testing =====
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{400, 300};
    doc->ViewBox = Rect2Dd{0, 0, 400, 300};
    auto layer = doc->AddLayer("Layer 1");
    auto r1 = MakeRect(10, 10, 100, 50, "r1");
    auto r2 = MakeRect(50, 30, 100, 50, "r2");
    r2->Style.Fill = Color(255, 0, 0, 255);
    auto circle = std::make_shared<VectorCircle>();
    circle->Center = {300, 150}; circle->Radius = 40; circle->Id = "c1";
    circle->Style.Fill.reset();
    StrokeData st; st.Fill = Color(0, 0, 255, 255); st.Width = 4;
    circle->Style.Stroke = st;
    auto group = std::make_shared<VectorGroup>();
    group->Id = "g1";
    group->Transform = Matrix3x3::Translate(200, 200);
    auto inner = MakeRect(0, 0, 20, 20, "inner");
    group->AddChild(inner);
    layer->AddChild(r1);
    layer->AddChild(r2);
    layer->AddChild(circle);
    layer->AddChild(group);
    EnsureIds(*doc);

    {
        Check(TopLevelOf(inner) == group, "TopLevelOf climbs to the layer's child");
        Check(LayerOf(inner) == layer, "LayerOf finds the layer");
        Check(NearRect(DocumentBounds(inner), 200, 200, 20, 20), "DocumentBounds maps through the group's transform");

        VectorSelection sel;
        int fired = 0;
        sel.AddListener([&]() { ++fired; });
        sel.Set({r1, r2});
        Check(sel.Count() == 2 && fired == 1, "Set selects and notifies once");
        Check(NearRect(sel.Bounds(), 10, 10, 140, 70), "selection bounds are the union");
        sel.Toggle(r2);
        Check(sel.Count() == 1 && !sel.Contains(r2), "Toggle removes");

        VectorHitTester tester;
        auto h = tester.HitTest(*doc, Point2Dd(60, 40), 1.0);
        Check(h && h->element == r2 && h->onFill, "the topmost filled shape wins the hit");
        h = tester.HitTest(*doc, Point2Dd(20, 20), 1.0);
        Check(h && h->element == r1, "a shape below is hit where it is not covered");
        h = tester.HitTest(*doc, Point2Dd(300, 150), 1.0);
        Check(!h.has_value(), "an unfilled circle's interior does not hit");
        h = tester.HitTest(*doc, Point2Dd(340, 150), 1.0);
        Check(h && h->element == circle && h->onStroke, "an unfilled circle's stroke hits");
        h = tester.HitTest(*doc, Point2Dd(344, 150), 1.0);
        Check(!h.has_value(), "outside the stroke plus tolerance misses");
        h = tester.HitTest(*doc, Point2Dd(344, 150), 4.0);
        Check(h && h->element == circle, "tolerance widens the stroke hit zone");
        h = tester.HitTest(*doc, Point2Dd(210, 210), 1.0);
        Check(h && h->element == inner && h->topLevel == group, "hits go through a group's transform and report the top-level group");
        layer->Locked = true;
        Check(!tester.HitTest(*doc, Point2Dd(60, 40), 1.0).has_value(), "a locked layer is skipped");
        Check(tester.HitTest(*doc, Point2Dd(60, 40), 1.0, false).has_value(), "unless asked to include it");
        layer->Locked = false;
        auto in = tester.ElementsIn(*doc, Rect2Dd(0, 0, 160, 100), true);
        Check(in.size() == 2, "ElementsIn(fullyInside) finds the two rectangles");
        in = tester.ElementsIn(*doc, Rect2Dd(0, 0, 60, 40), false);
        Check(in.size() == 2, "ElementsIn(overlap) finds both rectangles touched");
    }

    // ===== Mirror: a scale of -1 on one axis about the selection's centre =====
    {
        auto mdoc = std::make_shared<VectorDocument>();
        mdoc->Size = Size2Dd{100, 50};
        mdoc->ViewBox = Rect2Dd{0, 0, 100, 50};
        auto mlayer = mdoc->AddLayer("Layer 1");
        auto left = MakeRect(0, 0, 10, 10, "left");
        auto right = MakeRect(90, 0, 10, 10, "right");
        auto top = MakeRect(0, 0, 10, 10, "top");
        auto bottom = MakeRect(0, 40, 10, 10, "bottom");
        mlayer->AddChild(left); mlayer->AddChild(right); mlayer->AddChild(top); mlayer->AddChild(bottom);
        VectorSelection msel;
        msel.Set({left, right});
        Rect2Dd b = msel.Bounds();
        ScaleElements(msel.Elements(), -1, 1, {b.x + b.width / 2, b.y + b.height / 2});
        Check(NearRect(DocumentBounds(left), 90, 0, 10, 10) && NearRect(DocumentBounds(right), 0, 0, 10, 10),
              "a horizontal mirror swaps the two ends of the selection");
        Check(NearRect(msel.Bounds(), 0, 0, 100, 10), "and leaves the selection's bounds where they were");
        ScaleElements(msel.Elements(), -1, 1, {b.x + b.width / 2, b.y + b.height / 2});
        Check(NearRect(DocumentBounds(left), 0, 0, 10, 10) && NearRect(DocumentBounds(right), 90, 0, 10, 10),
              "mirroring again restores the original");
        msel.Set({top, bottom});
        b = msel.Bounds();
        ScaleElements(msel.Elements(), 1, -1, {b.x + b.width / 2, b.y + b.height / 2});
        Check(NearRect(DocumentBounds(top), 0, 40, 10, 10) && NearRect(DocumentBounds(bottom), 0, 0, 10, 10),
              "a vertical mirror swaps top and bottom");
        Check(NearRect(msel.Bounds(), 0, 0, 10, 50), "with the bounds unchanged");
    }

    // ===== History =====
    {
        VectorHistory history(doc);
        VectorSelection sel;
        sel.Set(r1);
        int changes = 0;
        history.onChanged = [&]() { ++changes; sel.Rebind(*doc); };
        history.Record("Move", [&]() { TranslateElements({r1}, 30, 0); });
        Check(NearRect(DocumentBounds(r1), 40, 10, 100, 50), "TranslateElements moves the element");
        Check(history.CanUndo() && history.UndoLabel() == "Move" && changes == 1, "history has one labelled entry");
        Check(history.LastChange() == VectorHistory::Change::Edit, "an edit is reported as an edit");
        history.Undo();
        Check(history.LastChange() == VectorHistory::Change::Undo, "an undo as an undo");
        Check(!history.CanUndo() && history.CanRedo(), "Undo empties the undo stack and fills redo");
        auto r1Again = doc->FindElementById("r1");
        Check(r1Again && NearRect(DocumentBounds(r1Again), 10, 10, 100, 50), "the document is back where it was");
        Check(sel.Count() == 1 && sel.First() == r1Again, "the selection rebinds to the restored element by Id");
        history.Redo();
        r1Again = doc->FindElementById("r1");
        Check(NearRect(DocumentBounds(r1Again), 40, 10, 100, 50), "Redo re-applies");
        Check(history.LastChange() == VectorHistory::Change::Redo, "a redo as a redo");
        history.Record("Nudge", [&]() { TranslateElements({doc->FindElementById("r1")}, 1, 0); });
        Check(!history.LastEditJoined(), "an edit of its own is not joined to the one before");
        history.Record("Nudge", [&]() { TranslateElements({doc->FindElementById("r1")}, 1, 0); }, true);
        Check(history.UndoCount() == 2, "coalesced nudges are one entry");
        Check(history.LastChange() == VectorHistory::Change::Edit && history.LastEditJoined(),
              "a coalesced edit is reported as joined to the step before (one step on a drawing's list)");
        history.Undo();
        Check(NearRect(DocumentBounds(doc->FindElementById("r1")), 40, 10, 100, 50), "undoing the coalesced entry removes both nudges");
        history.BeginEdit("Cancelled");
        TranslateElements({doc->FindElementById("r1")}, 500, 500);
        history.CancelEdit();
        Check(NearRect(DocumentBounds(doc->FindElementById("r1")), 40, 10, 100, 50), "CancelEdit restores the start of the edit");
        Check(history.LastChange() == VectorHistory::Change::Cancel,
              "a cancelled edit is reported as one (a click that moved nothing leaves the drawing unchanged)");
        // A click: an edit begun and given up with nothing moved.
        const int before = changes;
        const size_t entries = history.UndoCount();
        history.BeginEdit("Move");
        history.CancelEdit();
        Check(changes == before + 1 && history.LastChange() == VectorHistory::Change::Cancel && history.UndoCount() == entries,
              "a click is a cancel: listeners refresh, nothing is recorded");
        // A group: a script's many edits, undone at once.
        const auto boundsOfR1 = [&]() { return DocumentBounds(doc->FindElementById("r1")); };
        history.BeginGroup("Script");
        Check(history.IsGrouping() && !history.CanUndo() && !history.CanRedo(), "nothing can be undone while a group is open");
        history.Record("Move", [&]() { TranslateElements({doc->FindElementById("r1")}, 5, 0); });
        history.Record("Move", [&]() { TranslateElements({doc->FindElementById("r1")}, 5, 0); });
        Check(history.UndoCount() == entries && history.LastChange() == VectorHistory::Change::Edit, "an edit in a group is reported and leaves no entry");
        Check(history.LastEditJoined(), "and is reported as joined: no step of its own on a list of steps");
        history.Undo();
        Check(NearRect(boundsOfR1(), 50, 10, 100, 50), "Undo does nothing in an open group");
        history.BeginEdit("Drag");
        TranslateElements({doc->FindElementById("r1")}, 100, 0);
        history.CancelEdit();
        Check(NearRect(boundsOfR1(), 50, 10, 100, 50), "an edit given up in a group goes back to where that edit began");
        history.EndGroup();
        Check(!history.IsGrouping() && history.UndoCount() == entries + 1 && history.UndoLabel() == "Script", "the group is one entry under its own name");
        Check(history.LastChange() == VectorHistory::Change::Edit && !history.LastEditJoined(),
              "the group's end is reported as the one step");
        history.Undo();
        Check(NearRect(boundsOfR1(), 40, 10, 100, 50), "undoing it takes back every edit of the group");
        history.Redo();
        Check(NearRect(boundsOfR1(), 50, 10, 100, 50), "and redoing it brings them all back");
        history.Undo();
        history.BeginGroup("Nothing");
        history.EndGroup();
        Check(history.UndoCount() == entries && history.CanRedo(), "a group without an edit leaves no entry and keeps redo");
        history.BeginGroup("Direct");
        TranslateElements({doc->FindElementById("r1")}, 7, 0);
        history.MarkGroupEdited();
        history.CancelGroup();
        Check(NearRect(boundsOfR1(), 40, 10, 100, 50) && history.UndoCount() == entries && history.LastChange() == VectorHistory::Change::Cancel,
              "a group given up puts back what was changed directly too");
        history.BeginGroup("Open edit");
        history.BeginEdit("Drag");
        TranslateElements({doc->FindElementById("r1")}, 9, 0);
        history.CancelGroup();
        Check(NearRect(boundsOfR1(), 40, 10, 100, 50) && !history.IsEditing(), "also when an edit was still open in it");
        history.SetMemoryLimit(1);
        Check(history.UndoCount() == 1, "the memory budget keeps at least one entry");
        // Re-take the live pointers: the snapshots replaced the objects.
        r1 = std::dynamic_pointer_cast<VectorRect>(doc->FindElementById("r1"));
        r2 = std::dynamic_pointer_cast<VectorRect>(doc->FindElementById("r2"));
        circle = std::dynamic_pointer_cast<VectorCircle>(doc->FindElementById("c1"));
        group = std::dynamic_pointer_cast<VectorGroup>(doc->FindElementById("g1"));
        inner = std::dynamic_pointer_cast<VectorRect>(doc->FindElementById("inner"));
        layer = doc->Layers.front();
        Check(r1 && r2 && circle && group && inner && ParentOf(inner) == group, "restored elements keep their tree (parents re-linked)");
    }

    // ===== Operations =====
    {
        // Rotate about a pivot: the box's centre stays put.
        RotateElements({r2}, M_PI / 2, Point2Dd(100, 55));
        Rect2Dd b = DocumentBounds(r2);
        Check(Near(b.x + b.width / 2, 100, 1e-6) && Near(b.y + b.height / 2, 55, 1e-6) && Near(b.width, 50, 1e-6),
              "RotateElements turns about the pivot");
        RotateElements({r2}, -M_PI / 2, Point2Dd(100, 55));
        Check(NearRect(DocumentBounds(r2), 50, 30, 100, 50, 1e-6), "rotating back restores the box");
        ScaleElements({r2}, 2, 2, Point2Dd(50, 30));
        Check(NearRect(DocumentBounds(r2), 50, 30, 200, 100, 1e-6), "ScaleElements about the top-left corner");
        BakeTransform(r2);
        Check(!r2->Transform.has_value() && NearRect(r2->Bounds, 50, 30, 200, 100, 1e-6), "BakeTransform writes a scale into the rectangle");
        ScaleElements({r2}, 0.5, 0.5, Point2Dd(50, 30));
        BakeTransform(r2);

        // Inside a translated group, a document-space move is compensated.
        TranslateElements({inner}, 10, 10);
        Check(NearRect(DocumentBounds(inner), 210, 210, 20, 20, 1e-6), "moving a child of a transformed group lands in document space");

        // Z-order.
        ReorderElements({r1}, ZOrderMove::ToFront);
        Check(layer->Children.back() == r1, "ToFront");
        ReorderElements({r1}, ZOrderMove::Backward);
        Check(layer->Children[2] == r1, "Backward one step");
        ReorderElements({r1}, ZOrderMove::ToBack);
        Check(layer->Children.front() == r1, "ToBack");
        ReorderElements({r1}, ZOrderMove::Forward);
        Check(layer->Children[1] == r1, "Forward one step");

        // Group / ungroup keeps placement.
        const Rect2Dd innerBefore = DocumentBounds(inner);
        auto g2 = GroupElements({r1, inner});
        Check(g2 && ParentOf(r1) == g2 && ParentOf(inner) == g2 && ParentOf(g2) == group, "GroupElements gathers elements from different parents into the topmost member's parent");
        Check(NearRect(DocumentBounds(inner), innerBefore.x, innerBefore.y, innerBefore.width, innerBefore.height, 1e-6),
              "grouping preserves document placement");
        auto freed = UngroupElements({g2});
        Check(freed.size() == 2 && ParentOf(r1) == group && ParentOf(inner) == group, "UngroupElements returns the children to the group's parent (the topmost member's)");
        Check(NearRect(DocumentBounds(inner), innerBefore.x, innerBefore.y, innerBefore.width, innerBefore.height, 1e-6),
              "ungrouping preserves document placement");

        // Align and distribute.
        auto a1 = MakeRect(0, 0, 10, 10), a2 = MakeRect(50, 20, 10, 10), a3 = MakeRect(200, 40, 10, 10);
        layer->AddChild(a1); layer->AddChild(a2); layer->AddChild(a3);
        AlignElements({a1, a2, a3}, AlignMode::Top);
        Check(Near(DocumentBounds(a2).y, 0) && Near(DocumentBounds(a3).y, 0), "AlignElements to the top of the selection");
        AlignElements({a1, a2, a3}, AlignMode::Right, Rect2Dd(0, 0, 400, 300));
        Check(Near(DocumentBounds(a1).x, 390), "AlignElements to a reference (the page)");
        AlignElements({a1}, AlignMode::Left, Rect2Dd(0, 0, 400, 300));
        AlignElements({a2}, AlignMode::HorizontalCenter, Rect2Dd(0, 0, 400, 300));
        DistributeElements({a1, a2, a3}, DistributeMode::HorizontalCenters);
        Check(Near(DocumentBounds(a2).x + 5, (5 + 395) / 2.0), "DistributeElements spaces centres evenly");

        // Duplicate, delete, convert.
        auto dups = DuplicateElements({a1}, 5, 5);
        Check(dups.size() == 1 && dups[0]->Id != a1->Id && NearRect(DocumentBounds(dups[0]), 5, 5, 10, 10), "DuplicateElements clones with an offset and a fresh Id");
        Check(IndexInParent(dups[0]) == IndexInParent(a1) + 1, "the duplicate sits just above the original");
        DeleteElements({dups[0], a2, a3});
        Check(!doc->FindElementById(dups[0]->Id) && ParentOf(a2) == nullptr, "DeleteElements detaches");
        circle->Effects.Shadow = ShadowEffect{};
        circle->Effects.Feather = FeatherEffect{6.0f};
        auto asPath = ConvertToPath(circle);
        Check(asPath && asPath->Type == VectorElementType::Path && ParentOf(asPath) == layer && !doc->FindElementById("c1")->Style.Fill.has_value(),
              "ConvertToPath replaces the circle in place, keeping style and Id");
        Check(asPath && asPath->Effects.Shadow.has_value() && asPath->Effects.Feather && asPath->Effects.Feather->Radius == 6.0f,
              "ConvertToPath keeps the shadow and the feather");
        Check(asPath->Path.commands.size() >= 5, "the circle became four cubics");
        auto outline = OutlineOf(*r1);
        Check(outline && outline->commands.size() == 6 && outline->commands.back().Type == PathCommandType::ClosePath, "OutlineOf a rectangle is M L L L L Z");
    }


    // ===== Paint bounds: the box a line paints, its width included =====
    {
        auto line = [](Point2Dd a, Point2Dd b, float width, StrokeLineCap cap) {
            auto l = std::make_shared<VectorLine>();
            l->Start = a; l->End = b;
            StrokeData st; st.Width = width; st.LineCap = cap;
            l->Style.Stroke = st;
            return l;
        };
        auto butt = line({0, 0}, {100, 0}, 10, StrokeLineCap::Butt);
        Check(NearRect(DocumentBounds(butt), 0, 0, 100, 0), "DocumentBounds is the line's middle alone");
        Check(NearRect(PaintBounds(butt), 0, -5, 100, 10), "a butt-capped line: half its width above and below, nothing past its ends");
        Check(NearRect(PaintBounds(line({0, 0}, {100, 0}, 10, StrokeLineCap::Round)), -5, -5, 110, 10), "round caps reach half the width past the ends");
        Check(NearRect(PaintBounds(line({0, 0}, {100, 0}, 10, StrokeLineCap::Square)), -5, -5, 110, 10), "so do square caps");

        auto box = MakeRect(10, 10, 100, 50);
        StrokeData st; st.Width = 8; st.LineJoin = StrokeLineJoin::Miter; st.MiterLimit = 4;
        box->Style.Stroke = st;
        Check(NearRect(PaintBounds(box), 6, 6, 108, 58), "a stroked rectangle grows by half its line on every side");
        box->Style.Stroke->Fill = std::monostate{};
        Check(NearRect(PaintBounds(box), 10, 10, 100, 50), "a line with no paint adds nothing");

        // A sharp miter reaches past the band; past the limit it is a bevel.
        auto spike = std::make_shared<VectorPolyline>();
        spike->Points = {{0, 100}, {10, 0}, {20, 100}};
        StrokeData sharp; sharp.Width = 4; sharp.LineJoin = StrokeLineJoin::Miter; sharp.MiterLimit = 20;
        spike->Style.Stroke = sharp;
        const Rect2Dd sharpBox = PaintBounds(spike);
        const double ratio = 1.0 / std::sin(std::atan(10.0 / 100.0));   // miter length over width at the tip
        Check(Near(sharpBox.y, -2.0 * ratio, 1e-6), "a miter within the limit reaches its point");
        spike->Style.Stroke->MiterLimit = 4;
        Check(PaintBounds(spike).y > -2.0 * 1.01 && PaintBounds(spike).y < 0, "past the limit it is cut off as a bevel");

        // A turned line measures as drawn, not as a box around its box.
        auto turned = line({-50, 0}, {50, 0}, 10, StrokeLineCap::Butt);
        turned->Transform = Matrix3x3::RotateDegrees(45);
        const double k = std::sqrt(0.5);
        const double half = 50 * k + 5 * k;
        Check(NearRect(PaintBounds(turned), -half, -half, 2 * half, 2 * half, 1e-6), "a line turned 45 degrees: its band's corners, no more");
        Check(NearRect(OwnPaintBounds(turned), -50, -5, 100, 10), "OwnPaintBounds is the box before the turn");

        // A group: its children's lines, through the group's transform.
        auto group = std::make_shared<VectorGroup>();
        group->AddChild(line({0, 0}, {100, 0}, 10, StrokeLineCap::Round));
        group->Transform = Matrix3x3::Translate(20, 30) * Matrix3x3::Scale(2, 2);
        Check(NearRect(PaintBounds(group), 10, 20, 220, 20), "a group's box holds its children's lines, scaled with it");

        // The selection's bounds are the paint bounds.
        auto pdoc = std::make_shared<VectorDocument>();
        auto pl = pdoc->AddLayer("L");
        auto thick = line({0, 0}, {100, 0}, 10, StrokeLineCap::Round);
        pl->AddChild(thick);
        VectorSelection psel;
        psel.Set(thick);
        Check(NearRect(psel.Bounds(), -5, -5, 110, 10), "the selection's bounds include the line's width");
        // A marquee has a line only when it holds all of what is drawn.
        VectorHitTester marquee;
        Check(marquee.ElementsIn(*pdoc, Rect2Dd(-2, -2, 104, 4), true).empty(),
              "a marquee round the line's middle but through its width does not hold it");
        Check(marquee.ElementsIn(*pdoc, Rect2Dd(-6, -6, 112, 12), true).size() == 1,
              "one round all it paints does");
        Check(marquee.ElementsIn(*pdoc, Rect2Dd(40, 3, 10, 10), false).size() == 1,
              "touching the line's edge, past its middle, overlaps it");

        // A long freehand line stays quick to measure.
        auto freehand = std::make_shared<VectorPolyline>();
        for (int i = 0; i < 5000; ++i) freehand->Points.push_back(Point2Dd(i * 0.2, 20 * std::sin(i * 0.05)));
        StrokeData round; round.Width = 6; round.LineJoin = StrokeLineJoin::Round; round.LineCap = StrokeLineCap::Round;
        freehand->Style.Stroke = round;
        const auto t0 = std::chrono::steady_clock::now();
        Rect2Dd fb;
        for (int i = 0; i < 20; ++i) fb = PaintBounds(freehand);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20;
        std::printf("  (PaintBounds of a 5000-point line: %.3f ms)\n", ms);
        Check(Near(fb.y, -23, 1e-3) && Near(fb.height, 46, 1e-3), "a round-joined freehand line: its swing plus half its width");
    }

#if UC_TEST_HAS_VECTOR_CANVAS   // a selectable widget (ULTRACANVAS_WIDGETS), absent from a lean core
    // ===== Canvas: view mapping, snapping, handles, guides (no window) =====
    {
        auto cdoc = std::make_shared<VectorDocument>();
        cdoc->Size = Size2Dd{400, 300};
        auto clayer = cdoc->AddLayer("L");
        auto box = MakeRect(100, 100, 100, 50, "box");
        clayer->AddChild(box);
        auto canvas = CreateVectorCanvas("test");
        canvas->SetBounds(0, 0, 840, 620);          // 20 px rulers -> an 820 x 600 canvas area
        canvas->SetDocument(cdoc);
        canvas->ZoomToPage();
        const auto& v = canvas->GetView();
        Check(Near(v.zoom, (600 - 48) / 300.0, 1e-9), "ZoomToPage fits the page height with a margin");
        Rect2Dd area = canvas->CanvasArea();
        Check(NearRect(area, 20, 20, 820, 600), "CanvasArea excludes the rulers");
        Point2Dd pageCentreView = canvas->DocToView(Point2Dd(200, 150));
        Check(Near(pageCentreView.x, 20 + 410, 1e-6) && Near(pageCentreView.y, 20 + 300, 1e-6), "the page is centred in the canvas area");
        Point2Dd back = canvas->ViewToDoc(Point2Di(static_cast<int>(pageCentreView.x), static_cast<int>(pageCentreView.y)));
        Check(Near(back.x, 200, 1.0) && Near(back.y, 150, 1.0), "ViewToDoc inverts DocToView");
        canvas->SetZoom(2.0);
        Check(Near(canvas->GetZoom(), 2.0, 1e-9), "SetZoom");
        Check(Near(canvas->PixelsToDoc(4), 2.0, 1e-9), "PixelsToDoc divides by the zoom");
        canvas->SetZoomAt(4.0, Point2Di(420, 320));
        Point2Dd under = canvas->ViewToDoc(Point2Di(420, 320));
        canvas->SetZoomAt(8.0, Point2Di(420, 320));
        Point2Dd underAfter = canvas->ViewToDoc(Point2Di(420, 320));
        Check(Near(under.x, underAfter.x, 1e-6) && Near(under.y, underAfter.y, 1e-6), "SetZoomAt keeps the point under the cursor");
        canvas->ZoomToPage();

        VectorGridSpec g; g.visible = true; g.spacing = 10; g.subdivisions = 2;
        canvas->SetGrid(g);
        VectorSnapOptions so; so.toGrid = true; so.toGuides = true; so.toPage = false; so.radiusPixels = 6;
        canvas->SetSnapOptions(so);
        VectorSnapResult sr;
        Point2Dd snapped = canvas->Snap(Point2Dd(13.2, 47.1), &sr);
        Check(Near(snapped.x, 15, 1e-9) && Near(snapped.y, 45, 1e-9) && sr.x == VectorSnapResult::Kind::Grid,
              "Snap to the grid's subdivisions");
        canvas->AddGuide({false, 14.0});
        snapped = canvas->Snap(Point2Dd(13.2, 47.1), &sr);
        Check(Near(snapped.x, 14, 1e-9) && sr.x == VectorSnapResult::Kind::Guide && sr.y == VectorSnapResult::Kind::Grid,
              "a guide beats the grid on its axis");
        canvas->RemoveGuide(0);
        so.toGrid = false; so.toObjects = true; so.toGuides = false;
        canvas->SetSnapOptions(so);
        snapped = canvas->Snap(Point2Dd(101.5, 126.0), &sr);
        Check(Near(snapped.x, 100, 1e-9) && Near(snapped.y, 125, 1e-9) && sr.x == VectorSnapResult::Kind::Object,
              "Snap to an object's edge and centre");
        Point2Dd distant = canvas->Snap(Point2Dd(60, 60), &sr);
        Check(Near(distant.x, 60, 1e-9) && !sr.Snapped(), "nothing within the radius: no snap");

        canvas->GetSelection()->Set(box);
        Check(NearRect(canvas->SelectionBounds(), 100, 100, 100, 50), "SelectionBounds follows the selection");
        Point2Dd tl = canvas->DocToView(Point2Dd(100, 100));
        Check(canvas->HitTestHandle(Point2Di(static_cast<int>(tl.x), static_cast<int>(tl.y))) == VectorHandle::TopLeft, "HitTestHandle finds the top-left handle");
        Point2Dd mid = canvas->DocToView(Point2Dd(150, 125));
        Check(canvas->HitTestHandle(Point2Di(static_cast<int>(mid.x), static_cast<int>(mid.y))) == VectorHandle::Body, "inside the bounds is Body");
        Check(canvas->HitTestHandle(Point2Di(25, 25)) == VectorHandle::NoHandle, "outside is no handle");
        canvas->SetHandleMode(VectorHandleMode::Rotate);
        Check(canvas->HitTestHandle(Point2Di(static_cast<int>(mid.x), static_cast<int>(mid.y))) == VectorHandle::Center, "in rotate mode the centre handle is live");
        Check(NearPt(canvas->GetRotationCenter(), 150, 125), "the rotation centre defaults to the selection's centre");
        auto hit = canvas->HitTest(Point2Dd(150, 125));
        Check(hit && hit->element == box, "the canvas hit-tests the document");

        // Rotate mode: one object's own box, turned as it is.
        RotateElements({box}, -M_PI / 6, Point2Dd(150, 125));   // 30 degrees counter-clockwise on the page
        const auto frame = canvas->SelectionFrame();
        const double top = std::hypot(frame[1].x - frame[0].x, frame[1].y - frame[0].y);
        const double side = std::hypot(frame[3].x - frame[0].x, frame[3].y - frame[0].y);
        Check(Near(top, 100, 1e-6) && Near(side, 50, 1e-6), "the frame is the object's own 100 x 50 box");
        Check(frame[1].y < frame[0].y, "turned counter-clockwise, its top edge rises to the right");
        Check(Near(canvas->RotationHandleAngle(), 30, 1e-6), "the rotation handle points 30 degrees from up");
        Check(NearPt(canvas->GetRotationCenter(), 150, 125, 1e-6), "the centre is the middle of the turned frame");
        const Point2Dd across = canvas->SelectionFrameFraction(canvas->SelectionFramePoint(0.25, 0.75));
        Check(NearPt(across, 0.25, 0.75, 1e-9), "SelectionFrameFraction undoes SelectionFramePoint");
        // The dial's knob: 40 px from the centre, the handle's way.
        const Point2Dd c = canvas->DocToView(canvas->GetRotationCenter());
        const double a = 30 * M_PI / 180;
        const Point2Di dialKnob(static_cast<int>(std::lround(c.x - 40 * std::sin(a))), static_cast<int>(std::lround(c.y - 40 * std::cos(a))));
        Check(canvas->HitTestHandle(dialKnob) == VectorHandle::Rotation, "the dial's knob is the rotation handle");
        // The stem's knob: 24 px beyond the frame's top edge.
        canvas->SetRotationHandleStyle(VectorRotationHandleStyle::Stem);
        const double toTop = 25 * canvas->GetZoom() + 24;
        const Point2Di stemKnob(static_cast<int>(std::lround(c.x - toTop * std::sin(a))), static_cast<int>(std::lround(c.y - toTop * std::cos(a))));
        Check(canvas->HitTestHandle(stemKnob) == VectorHandle::Rotation, "the stem's knob sits just beyond the frame");
        canvas->SetRotationHandleAngle(90.0);
        Check(Near(canvas->RotationHandleAngle(), 90, 1e-9), "a tool can say where the handle points while it turns");
        canvas->SetRotationHandleAngle(std::nullopt);
        Check(Near(canvas->RotationHandleAngle(), 30, 1e-6), "and hand it back to the frame");
        canvas->SetHandleMode(VectorHandleMode::Scale);
        Check(Near(canvas->SelectionFrame()[0].y, canvas->SelectionBounds().y, 1e-9), "scale mode keeps the upright bounds");
        canvas->SetHandleMode(VectorHandleMode::Rotate);
        // A moved centre stays while the same objects are selected again.
        int centreChanges = 0;
        canvas->onRotationCenterChanged = [&]() { ++centreChanges; };
        canvas->SetRotationCenter(Point2Dd(120, 110));
        canvas->GetSelection()->Set(box);
        Check(canvas->HasRotationCenter() && NearPt(canvas->GetRotationCenter(), 120, 110), "selecting the same object again keeps the centre");
        canvas->GetSelection()->Clear();
        Check(!canvas->HasRotationCenter() && centreChanges == 2, "a new selection drops it, and says so");
        canvas->onRotationCenterChanged = nullptr;
        canvas->GetSelection()->Set(box);
        RotateElements({box}, M_PI / 6, Point2Dd(150, 125));
        canvas->GetSelection()->Clear();
        Check(canvas->HitTestHandle(Point2Di(static_cast<int>(mid.x), static_cast<int>(mid.y))) == VectorHandle::NoHandle, "no selection, no handles");
    }

    // ===== Canvas: scrollbars while the page is not all in view =====
    {
        auto sdoc = std::make_shared<VectorDocument>();
        sdoc->Size = Size2Dd{400, 300};
        sdoc->AddLayer("L")->AddChild(MakeRect(100, 100, 100, 50, "box"));
        auto canvas = CreateVectorCanvas("scroll");
        canvas->SetBounds(0, 0, 840, 620);          // 20 px rulers -> an 820 x 600 canvas area
        canvas->SetDocument(sdoc);
        auto hbar = canvas->GetHorizontalScrollbar();
        auto vbar = canvas->GetVerticalScrollbar();
        Check(hbar && vbar, "the canvas has a scrollbar for each axis");
        const float track = static_cast<float>(hbar->GetStyle().Gutter());

        canvas->ZoomToPage();
        Check(!hbar->IsVisible() && !vbar->IsVisible(), "a page that fits shows no scrollbar");
        Check(NearRect(canvas->CanvasArea(), 20, 20, 820, 600), "and the canvas area is whole");

        // 400 x 300 at 4: 1600 x 1200, past the area both ways
        canvas->SetZoom(4.0);
        Check(hbar->IsVisible() && vbar->IsVisible(), "zoomed in past the area, both scrollbars show");
        Check(NearRect(canvas->CanvasArea(), 20, 20, 820 - track, 600 - track), "the canvas area leaves their tracks out");
        Check(NearRect(Rect2Dd(hbar->GetBounds().x, hbar->GetBounds().y, hbar->GetBounds().width, hbar->GetBounds().height),
                       20, 620 - track, 820 - track, track), "the horizontal bar lies along the bottom, right of the ruler");
        Check(NearRect(Rect2Dd(vbar->GetBounds().x, vbar->GetBounds().y, vbar->GetBounds().width, vbar->GetBounds().height),
                       840 - track, 20, track, 600 - track), "the vertical bar stands down the right, below the ruler");
        Check(hbar->GetViewportSize() == static_cast<int>(820 - track) && hbar->GetContentSize() == 1600 + 48,
              "the horizontal bar scrolls the page and a margin either side");
        Check(vbar->GetViewportSize() == static_cast<int>(600 - track) && vbar->GetContentSize() == 1200 + 48,
              "the vertical bar the page and a margin above and below");
        // SetZoom zoomed about the middle of the area as it was, without the
        // bars: the page's middle is half a track right of the middle of the
        // area there is now
        Check(std::abs(hbar->GetScrollPosition() - hbar->GetMaxScrollPosition() / 2) <= static_cast<int>(track) / 2 + 1,
              "the thumb is where the view is");

        int viewChanges = 0;
        canvas->onViewChanged = [&]() { ++viewChanges; };
        hbar->SetScrollPosition(0);
        Check(Near(canvas->DocToView(Point2Dd(0, 0)).x, 20 + 24, 1e-6), "scrolled to the start, the page's left edge is a margin inside the area");
        hbar->ScrollToEnd();
        Check(Near(canvas->DocToView(Point2Dd(400, 0)).x, 840 - track - 24, 1e-6), "scrolled to the end, its right edge is");
        vbar->ScrollToEnd();
        Check(Near(canvas->DocToView(Point2Dd(0, 300)).y, 620 - track - 24, 1e-6), "and down to the end, its bottom edge");
        Check(Near(canvas->GetZoom(), 4.0, 1e-9) && viewChanges == 3, "scrolling keeps the zoom and tells the host each time");
        canvas->onViewChanged = nullptr;

        // The pointer: a press on the thumb drags the view, and the tool hears nothing of it
        int toolEvents = 0;
        canvas->onToolPress = [&](const VectorPointerEvent&) { ++toolEvents; };
        canvas->onToolDrag = [&](const VectorPointerEvent&) { ++toolEvents; };
        canvas->onToolRelease = [&](const VectorPointerEvent&) { ++toolEvents; };
        canvas->onToolHover = [&](const VectorPointerEvent&) { ++toolEvents; };
        std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(840, 620), nullptr);
        Check(ctx != nullptr, "an offscreen context to draw the canvas on");
        if (ctx) {
            hbar->SetScrollPosition(0);
            canvas->Render(ctx.get(), Rect2Df(0, 0, 840, 620));   // lays the bars out
            const Rect2Di thumb = hbar->GetThumbRect();
            Check(thumb.width > 0 && thumb.width < hbar->GetBounds().width, "the thumb is a part of its track");
            auto pointerEvent = [](UCEventType type, int x, int y) {
                UCEvent e;
                e.type = type;
                e.button = UCMouseButton::Left;
                e.pointer = Point2Di(x, y);
                e.pointerGlobal = Point2Di(x, y);
                return e;
            };
            const int tx = static_cast<int>(hbar->GetBounds().x) + thumb.x + thumb.width / 2;
            const int ty = static_cast<int>(hbar->GetBounds().y) + thumb.y + thumb.height / 2;
            const double before = canvas->DocToView(Point2Dd(0, 0)).x;
            Check(canvas->OnEvent(pointerEvent(UCEventType::MouseDown, tx, ty)) && hbar->IsDragging(), "a press on the thumb takes hold of it");
            canvas->OnEvent(pointerEvent(UCEventType::MouseMove, tx + 100, ty - 300));   // off the bar, over the drawing
            const double scrolled = before - canvas->DocToView(Point2Dd(0, 0)).x;
            const double expected = 100.0 * hbar->GetMaxScrollPosition() / (hbar->GetTrackRect().width - thumb.width);
            Check(std::fabs(scrolled - expected) <= 1.0, "dragging it 100 pixels scrolls the page by the track's ratio");
            canvas->OnEvent(pointerEvent(UCEventType::MouseUp, tx + 100, ty - 300));
            Check(!hbar->IsDragging(), "letting go ends the drag");
            // the wheel over the vertical bar scrolls; over the drawing it zooms
            canvas->Render(ctx.get(), Rect2Df(0, 0, 840, 620));
            vbar->SetScrollPosition(100);
            UCEvent wheel = pointerEvent(UCEventType::MouseWheel, static_cast<int>(vbar->GetBounds().x) + 4, 300);
            wheel.wheelDelta = -1;
            canvas->OnEvent(wheel);
            Check(Near(canvas->GetZoom(), 4.0, 1e-9) && vbar->GetScrollPosition() > 100, "the wheel over a scrollbar scrolls it");
            // the square where the tracks meet is nobody's
            canvas->OnEvent(pointerEvent(UCEventType::MouseDown, 840 - 4, 620 - 4));
            canvas->OnEvent(pointerEvent(UCEventType::MouseUp, 840 - 4, 620 - 4));
            Check(toolEvents == 0, "none of it reaches the tool");
            // drawn: the track's veil on the pasteboard along the bottom edge,
            // the bare pasteboard in the corner between the two bars
            const Color pasteboard(226, 228, 232);
            canvas->SetPasteboardColor(pasteboard);
            canvas->Render(ctx.get(), Rect2Df(0, 0, 840, 620));
            const Color veil = hbar->GetStyle().trackColor;
            const Color track = pasteboard.Blend(Color(veil.r, veil.g, veil.b), veil.a / 255.0f);
            UCPixmap shot;
            if (shot.Init(840, 620)) {
                ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
                shot.MarkDirty();
                auto shows = [&](int x, int y, const Color& c) {
                    const uint32_t p = shot.GetPixel(x, y);
                    return std::abs(static_cast<int>((p >> 16) & 0xFF) - c.r) <= 1 && std::abs(static_cast<int>((p >> 8) & 0xFF) - c.g) <= 1 &&
                           std::abs(static_cast<int>(p & 0xFF) - c.b) <= 1;
                };
                const Rect2Di bar = hbar->GetTrackRect(), held = hbar->GetThumbRect();
                const bool before = held.x > bar.width - held.x - held.width;   // the longer free end of the track
                const int free = static_cast<int>(hbar->GetBounds().x) + (before ? held.x / 2 : (held.x + held.width + bar.x + bar.width) / 2);
                const int middle = static_cast<int>(hbar->GetBounds().y + hbar->GetBounds().height / 2);
                Check(shows(free, middle, track), "the bars are drawn");
                Check(shows(840 - 4, 620 - 4, pasteboard), "the corner between them is the pasteboard's");
            }
            canvas->OnEvent(pointerEvent(UCEventType::MouseDown, 400, 300));
            canvas->OnEvent(pointerEvent(UCEventType::MouseUp, 400, 300));
            Check(toolEvents == 2, "a press on the drawing still is the tool's");
        }
        canvas->onToolPress = nullptr; canvas->onToolDrag = nullptr; canvas->onToolRelease = nullptr; canvas->onToolHover = nullptr;

        // One axis only: at 1.5 the page (600 x 450) fits, moved half off to the left it does not
        canvas->SetZoom(1.5);
        Check(!hbar->IsVisible() && !vbar->IsVisible(), "zoomed back out, the scrollbars go");
        canvas->PanBy(-300, 0);
        Check(hbar->IsVisible() && !vbar->IsVisible(), "a page moved off one side shows that axis's scrollbar alone");
        Check(NearRect(canvas->CanvasArea(), 20, 20, 820, 600 - track), "which takes its track off the area's height only");
        Check(hbar->GetScrollPosition() > 0 && hbar->GetScrollPosition() == hbar->GetMaxScrollPosition(),
              "the view, further out than the margin, is the end of the bar's range");
        hbar->SetScrollPosition(0);
        canvas->PanBy(0, 0);   // the next change of the view
        Check(!hbar->IsVisible(), "scrolled back into view, the page needs no scrollbar");

        canvas->SetZoom(4.0);
        canvas->SetShowScrollbars(false);
        Check(!hbar->IsVisible() && !vbar->IsVisible() && NearRect(canvas->CanvasArea(), 20, 20, 820, 600),
              "SetShowScrollbars(false): none, at any zoom");
        canvas->SetShowScrollbars(true);
        Check(hbar->IsVisible() && vbar->IsVisible(), "and back");
        canvas->ZoomToPage();
        Check(!hbar->IsVisible() && !vbar->IsVisible() && Near(canvas->GetZoom(), (600 - 48) / 300.0, 1e-9),
              "ZoomToPage fits the page into the whole area and the scrollbars go");
    }
#endif


    // ===== Gradient editor (no window) =====
    {
        auto ge = CreateGradientEditor("ramp", 0, 0, 240, 44);
        int changes = 0, selections = 0;
        ge->onStopsChanged = [&]() { ++changes; };
        ge->onSelectionChanged = [&](int) { ++selections; };
        ge->SetStops({{1.0, Color(0, 0, 255, 255)}, {0.0, Color(255, 0, 0, 255)}});
        Check(ge->GetStops().size() == 2 && Near(ge->GetStops()[0].position, 0.0), "SetStops sorts by position");
        Color mid = ge->ColorAt(0.5);
        Check(mid.r > 120 && mid.r < 136 && mid.b > 120 && mid.b < 136, "ColorAt interpolates");
        int idx = ge->AddStopAt(0.25);
        Check(idx == 1 && ge->GetStops().size() == 3 && changes == 1 && ge->GetSelectedStop() == 1, "AddStopAt inserts in order, selects and notifies");
        Check(ge->GetStops()[1].color.r > 180 && ge->GetStops()[1].color.b < 80, "the added stop takes the ramp's colour");
        ge->SetStopPosition(1, 0.9);
        Check(Near(ge->GetStops()[1].position, 0.9) && ge->GetSelectedStop() == 1, "SetStopPosition keeps the stops sorted and the selection tracked");
        ge->SetStopPosition(1, 0.5);
        ge->Reverse();
        Check(Near(ge->GetStops()[0].position, 0.0) && ge->GetStops()[0].color.b == 255, "Reverse flips the ramp");
        Check(ge->RemoveStop(1) && ge->GetStops().size() == 2, "a middle stop can be removed");
        Check(!ge->RemoveStop(0) && ge->GetStops().size() == 2, "two stops is the minimum: no stop can be removed");
        Check(selections >= 1, "selection changes notify");
    }

    // ===== Geometry: booleans, offsetting, combine shapes =====
    {
        auto square = [](double x, double y, double s) {
            PolygonSet set;
            set.push_back({Point2Dd(x, y), Point2Dd(x + s, y), Point2Dd(x + s, y + s), Point2Dd(x, y + s)});
            return set;
        };
        auto area = [](const PolygonSet& s) { return std::fabs(PolygonSetArea(s)); };
        const PolygonSet a = square(0, 0, 100), b = square(50, 0, 100);
        const PolygonSet u = PolygonBoolean(a, VectorStorage::FillRule::NonZero, b, VectorStorage::FillRule::NonZero, PathBooleanOp::Union);
        const PolygonSet in = PolygonBoolean(a, VectorStorage::FillRule::NonZero, b, VectorStorage::FillRule::NonZero, PathBooleanOp::Intersect);
        const PolygonSet sub = PolygonBoolean(a, VectorStorage::FillRule::NonZero, b, VectorStorage::FillRule::NonZero, PathBooleanOp::Subtract);
        const PolygonSet ex = PolygonBoolean(a, VectorStorage::FillRule::NonZero, b, VectorStorage::FillRule::NonZero, PathBooleanOp::Exclude);
        Check(u.size() == 1 && Near(area(u), 15000, 1e-6), "union of two overlapping squares: one ring, area 15000");
        Check(in.size() == 1 && Near(area(in), 5000, 1e-6), "intersection: one ring, area 5000");
        Check(sub.size() == 1 && Near(area(sub), 5000, 1e-6), "subtraction: one ring, area 5000");
        Check(ex.size() == 2 && Near(area(ex), 10000, 1e-6), "exclusion: two rings, area 10000");
        Check(PolygonSetContains(u, VectorStorage::FillRule::NonZero, Point2Dd(75, 50)) && !PolygonSetContains(u, VectorStorage::FillRule::NonZero, Point2Dd(-1, 50)),
              "containment follows the union");
        // Disjoint squares: the union keeps both.
        const PolygonSet distant = PolygonBoolean(a, VectorStorage::FillRule::NonZero, square(200, 0, 100), VectorStorage::FillRule::NonZero, PathBooleanOp::Union);
        Check(distant.size() == 2 && Near(area(distant), 20000, 1e-6), "union of disjoint squares keeps both rings");
        // A square with a hole, both rings wound the same way, read even-odd:
        // normalising makes the winding consistent (the hole counts negative).
        PolygonSet holed = square(0, 0, 100);
        holed.push_back(square(25, 25, 50).front());
        const PolygonSet norm = PolygonBoolean(holed, VectorStorage::FillRule::EvenOdd, PolygonSet(), VectorStorage::FillRule::NonZero, PathBooleanOp::Union);
        Check(norm.size() == 2 && Near(std::fabs(PolygonSetArea(norm)), 7500, 1e-6), "a holed square normalises to outer minus hole");
        Check(!PolygonSetContains(norm, VectorStorage::FillRule::NonZero, Point2Dd(50, 50)) && PolygonSetContains(norm, VectorStorage::FillRule::NonZero, Point2Dd(10, 10)),
              "the hole is empty under a non-zero fill after normalising");
        // Offsetting a square: mitre grows it to 120 square, bevel cuts the
        // corners, round adds a quarter disc per corner; inset shrinks it.
        Check(Near(area(OffsetPolygons(a, VectorStorage::FillRule::NonZero, 10, StrokeLineJoin::Miter)), 14400, 1e-3), "mitre offset of a square by 10 is a 120 square");
        Check(Near(area(OffsetPolygons(a, VectorStorage::FillRule::NonZero, 10, StrokeLineJoin::Bevel)), 14200, 1e-3), "bevel offset cuts the four corners");
        const double roundArea = area(OffsetPolygons(a, VectorStorage::FillRule::NonZero, 10, StrokeLineJoin::Round));
        Check(roundArea > 14290 && roundArea < 14320, "round offset adds about a disc's worth at the corners");
        Check(Near(area(OffsetPolygons(a, VectorStorage::FillRule::NonZero, -10)), 6400, 1e-3), "inset by 10 is an 80 square");
        Check(OffsetPolygons(a, VectorStorage::FillRule::NonZero, -60).empty(), "inset past the middle leaves nothing");
        // Over path data: a circle grows to a circle.
        VectorCircle circle;
        circle.Center = Point2Dd(0, 0);
        circle.Radius = 40;
        auto circleOutline = OutlineOf(circle);
        Check(circleOutline.has_value(), "a circle has an outline");
        if (circleOutline) {
            const double grown = std::fabs(PolygonSetArea(FlattenToPolygons(OffsetPath(*circleOutline, 5))));
            Check(std::fabs(grown - M_PI * 45 * 45) < M_PI * 45 * 45 * 0.01, "a circle offset by 5 has the area of the larger circle");
        }
        auto slices = SlicePath(PolygonsToPath(a), PolygonsToPath(b));
        Check(Near(std::fabs(PolygonSetArea(FlattenToPolygons(slices.first))), 5000, 1e-6) &&
              Near(std::fabs(PolygonSetArea(FlattenToPolygons(slices.second))), 5000, 1e-6), "SlicePath splits a square into its inside and outside halves");

        // CombineShapes on a document.
        auto makeDoc = [](std::shared_ptr<VectorDocument>& doc, std::shared_ptr<VectorLayer>& layer) {
            doc = std::make_shared<VectorDocument>();
            doc->Size = Size2Dd(300, 200);
            layer = doc->AddLayer("L");
            auto r1 = std::make_shared<VectorRect>();
            r1->Bounds = Rect2Dd(0, 0, 100, 100);
            r1->Style.Fill = Color(255, 0, 0, 255);
            auto r2 = std::make_shared<VectorRect>();
            r2->Bounds = Rect2Dd(50, 0, 100, 100);
            r2->Style.Fill = Color(0, 0, 255, 255);
            layer->AddChild(r1);
            layer->AddChild(r2);
            EnsureIds(*doc);
        };
        std::shared_ptr<VectorDocument> cdoc;
        std::shared_ptr<VectorLayer> clayer;
        makeDoc(cdoc, clayer);
        auto added = CombineShapes({clayer->Children[1], clayer->Children[0]}, CombineOp::Add);
        Check(added.size() == 1 && clayer->Children.size() == 1 && clayer->Children[0] == added[0], "Add replaces both rects with one path");
        if (!added.empty()) {
            const Rect2Dd bb = added[0]->GetBoundingBox();
            Check(Near(bb.x, 0) && Near(bb.width, 150, 1e-3) && Near(bb.height, 100, 1e-3), "the union spans both rects");
            Check(added[0]->Style.Fill.has_value() && std::get<Color>(*added[0]->Style.Fill).r == 255, "the union takes the back shape's style");
        }
        makeDoc(cdoc, clayer);
        auto cut = CombineShapes({clayer->Children[0], clayer->Children[1]}, CombineOp::Subtract);
        Check(cut.size() == 1 && clayer->Children.size() == 1, "Subtract cuts the front rect out of the back one and removes it");
        if (!cut.empty()) {
            const Rect2Dd bb = cut[0]->GetBoundingBox();
            Check(Near(bb.x, 0) && Near(bb.width, 50, 1e-3), "what is left is the back rect's uncovered half");
        }
        makeDoc(cdoc, clayer);
        auto sliced = CombineShapes({clayer->Children[0], clayer->Children[1]}, CombineOp::Slice);
        Check(sliced.size() == 2 && clayer->Children.size() == 2, "Slice leaves the back rect's outside and inside pieces");
        makeDoc(cdoc, clayer);
        auto common = CombineShapes({clayer->Children[0], clayer->Children[1]}, CombineOp::Intersect);
        Check(common.size() == 1 && clayer->Children.size() == 1 && Near(common[0]->GetBoundingBox().width, 50, 1e-3),
              "Intersect keeps the shared strip");
    }

    // ===== IDS OF A DRAWING OPENED AGAIN =====
    {
        // As a drawing saved by an earlier run: it holds the very Ids that
        // counting comes to next.
        const std::string last = GenerateId();
        const unsigned long long n = std::stoull(last.substr(last.rfind('_') + 1));
        auto id = [n](const char* prefix, int k) { return std::string(prefix) + "_" + std::to_string(n + k); };
        auto opened = std::make_shared<VectorDocument>();
        auto page = opened->AddLayer("Layer 1");
        page->Id = id("layer", 1);
        auto nameless = MakeRect(0, 0, 10, 10, "");
        auto one = MakeRect(0, 0, 10, 10, id("el", 2));
        auto two = MakeRect(0, 0, 10, 10, id("el", 4));
        auto box = std::make_shared<VectorGroup>();
        box->Id = id("group", 5);
        auto inBox = MakeRect(0, 0, 10, 10, id("el", 9));
        box->AddChild(inBox);
        for (const ElementPtr& e : std::vector<ElementPtr>{nameless, one, two, box}) page->AddChild(e);
        opened->Definitions["el_" + std::to_string(n + 12)] = MakeRect(0, 0, 1, 1, id("el", 14));
        EnsureIds(*opened);
        Check(page->Id == id("layer", 1) && one->Id == id("el", 2) && two->Id == id("el", 4) && box->Id == id("group", 5)
              && inBox->Id == id("el", 9), "a drawing keeps the Ids it came with");
        Check(!nameless->Id.empty(), "an element without one gets one");

        for (int i = 0; i < 6; ++i) DuplicateElements({one, box}, 5, 5);
        std::vector<ElementPtr> drawn{MakeRect(0, 0, 10, 10, GenerateId()), MakeRect(0, 0, 10, 10, GenerateId())};
        for (const auto& e : drawn) page->AddChild(e);
        std::set<std::string> ids{"el_" + std::to_string(n + 12), id("el", 14)};
        bool unique = true;
        std::function<void(const ElementPtr&)> walk = [&](const ElementPtr& e) {
            unique = ids.insert(e->Id).second && unique;
            if (auto* g = dynamic_cast<VectorGroup*>(e.get())) for (const auto& c : g->Children) walk(c);
        };
        walk(page);
        Check(unique && ids.size() == 2 + 6 + 6 * 3 + 2, "no copy and no new shape has the Id of another");

        // Names that only look like it, or hold no number to count from.
        const std::string before = GenerateId();
        for (const char* name : {"", "_", "el_", "logo", "el_12x", "el_99999999999999999999999", "el_-7"}) ReserveId(name);
        const std::string after = GenerateId();
        Check(std::stoull(after.substr(3)) == std::stoull(before.substr(3)) + 1, "a name without a number changes nothing");
        ReserveId("star_" + std::to_string(std::stoull(after.substr(3)) + 1));
        Check(std::stoull(GenerateId().substr(3)) == std::stoull(after.substr(3)) + 2, "one with the next number is passed over");
    }

    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}

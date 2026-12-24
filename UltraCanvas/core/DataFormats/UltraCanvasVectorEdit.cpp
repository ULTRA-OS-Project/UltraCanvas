// core/DataFormats/UltraCanvasVectorEdit.cpp
// The editing layer over VectorStorage::VectorDocument: see the header.
// Version: 1.5.0 - EndEdit reports whether the edit was joined to the step before (LastEditJoined) - coalesced, or made in a group
// Version: 1.4.1 - GenerateId keeps clear of the Ids a loaded document holds (EnsureIds, ReserveId)
// Version: 1.4.0 - VectorHistory groups: many edits as one undo step
// Version: 1.3.0 - VectorHistory says what each change it reports was (LastChange): an edit, an undo, a
//                  redo, a cancelled edit or a clear
// Version: 1.2.2 - ConvertToPath keeps the element's effects (shadow, feather, contour, bevel)
// Version: 1.2.1 - ElementsIn measures the elements' lines (PaintBounds)
// Version: 1.2.0 - PaintBounds / OwnPaintBounds
// Version: 1.1.0 - SnapToPixels / SnapToPixel
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DataFormats/UltraCanvasVectorEdit.h"
#include "DataFormats/UltraCanvasVectorGeometry.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"
#include "DataFormats/UltraCanvasVectorRenderer.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string_view>

namespace UltraCanvas {
namespace VectorEdit {

using namespace VectorStorage;

namespace {
    bool EmptyBox(const Rect2Dd& b) { return b.width <= 0 && b.height <= 0 && b.x == 0 && b.y == 0; }

    Rect2Dd UnionRect(const Rect2Dd& a, const Rect2Dd& b) {
        if (EmptyBox(a)) return b;
        if (EmptyBox(b)) return a;
        const double x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
        const double x1 = std::max(a.x + a.width, b.x + b.width);
        const double y1 = std::max(a.y + a.height, b.y + b.height);
        return Rect2Dd(x0, y0, x1 - x0, y1 - y0);
    }

    bool HasFill(const VectorStyle& style) {
        return style.Fill.has_value() && !std::holds_alternative<std::monostate>(style.Fill.value());
    }

    bool HasStroke(const VectorStyle& style) {
        return style.Stroke.has_value() && style.Stroke->Width > 0 &&
               !std::holds_alternative<std::monostate>(style.Stroke->Fill);
    }

    void EraseFromParent(const ElementPtr& element) {
        auto parent = ParentOf(element);
        if (!parent) return;
        auto& kids = parent->Children;
        kids.erase(std::remove(kids.begin(), kids.end(), element), kids.end());
        element->Parent.reset();
    }

    void InsertChild(const std::shared_ptr<VectorGroup>& parent, const ElementPtr& element, int index) {
        if (!parent || !element) return;
        if (index < 0 || index > static_cast<int>(parent->Children.size())) parent->Children.push_back(element);
        else parent->Children.insert(parent->Children.begin() + index, element);
        element->Parent = parent;
    }

    // Composes a document-space matrix into the element: T' = P^-1 M P T.
    void ComposeDocumentMatrix(const ElementPtr& element, const Matrix3x3& M) {
        const Matrix3x3 P = ParentToDocument(element);
        const Matrix3x3 T = element->Transform.value_or(Matrix3x3::Identity());
        Matrix3x3 result = P.Inverse() * M * P * T;
        if (result.IsIdentity()) element->Transform.reset();
        else element->Transform = result;
    }

    void TransformPathData(PathData& data, const Matrix3x3& m) {
        // Normalise first so every coordinate is absolute, then map.
        auto segs = VectorConverter::PathOps::NormalizePath(data);
        for (auto& s : segs)
            for (auto& p : s.p) p = m.Transform(p);
        data = VectorConverter::PathOps::SegsToPathData(segs);
    }
}

// ===========================================================================
// TREE HELPERS
// ===========================================================================

namespace {
    // The number the next Id gets, one count for every prefix.
    std::atomic<unsigned long long> nextIdNumber{1};
}

std::string GenerateId(const std::string& prefix) {
    return prefix + "_" + std::to_string(nextIdNumber++);
}

void ReserveId(const std::string& id) {
    // What GenerateId writes: digits behind the last underscore. The count
    // began at 1 in every run of the program, so a drawing saved and opened
    // again held the next Ids already. A number no run counts up to cannot
    // meet one, and following it could turn the count over.
    const size_t underscore = id.rfind('_');
    if (underscore == std::string::npos) return;
    const std::string_view digits = std::string_view(id).substr(underscore + 1);
    if (digits.empty() || digits.size() > 15) return;
    unsigned long long number = 0;
    for (const char c : digits) {
        if (c < '0' || c > '9') return;
        number = number * 10 + static_cast<unsigned long long>(c - '0');
    }
    unsigned long long next = nextIdNumber.load();
    while (next <= number && !nextIdNumber.compare_exchange_weak(next, number + 1)) {}
}

void EnsureIds(VectorDocument& doc) {
    // All the Ids there are first, so that a new one is none of those further
    // down either: a reference to an element would find the wrong one.
    std::function<void(const ElementPtr&)> reserve = [&](const ElementPtr& e) {
        if (!e) return;
        ReserveId(e->Id);
        if (auto* g = dynamic_cast<VectorGroup*>(e.get()))
            for (const auto& c : g->Children) reserve(c);
    };
    for (const auto& layer : doc.Layers) reserve(layer);
    for (const auto& [name, element] : doc.Definitions) { ReserveId(name); reserve(element); }
    std::set<std::string> seen;
    std::function<void(const ElementPtr&)> visit = [&](const ElementPtr& e) {
        if (!e) return;
        if (e->Id.empty() || seen.count(e->Id)) {
            std::string id;
            do { id = GenerateId(e->Type == VectorElementType::Layer ? "layer" : "el"); } while (seen.count(id));
            e->Id = id;
        }
        seen.insert(e->Id);
        if (auto* g = dynamic_cast<VectorGroup*>(e.get()))
            for (const auto& c : g->Children) visit(c);
    };
    for (const auto& layer : doc.Layers) visit(layer);
}

std::shared_ptr<VectorGroup> ParentOf(const ElementPtr& element) {
    return element ? element->Parent.lock() : nullptr;
}

int IndexInParent(const ElementPtr& element) {
    auto parent = ParentOf(element);
    if (!parent) return -1;
    auto it = std::find(parent->Children.begin(), parent->Children.end(), element);
    return it == parent->Children.end() ? -1 : static_cast<int>(it - parent->Children.begin());
}

std::shared_ptr<VectorLayer> LayerOf(const ElementPtr& element) {
    ElementPtr cur = element;
    while (cur) {
        if (cur->Type == VectorElementType::Layer) return std::dynamic_pointer_cast<VectorLayer>(cur);
        cur = ParentOf(cur);
    }
    return nullptr;
}

ElementPtr TopLevelOf(const ElementPtr& element) {
    ElementPtr cur = element;
    while (cur) {
        auto parent = ParentOf(cur);
        if (!parent || parent->Type == VectorElementType::Layer) return cur;
        cur = parent;
    }
    return nullptr;
}

Matrix3x3 ParentToDocument(const ElementPtr& element) {
    auto parent = ParentOf(element);
    return parent ? parent->GetGlobalTransform() : Matrix3x3::Identity();
}

Rect2Dd DocumentBounds(const ElementPtr& element) {
    if (!element) return Rect2Dd(0, 0, 0, 0);
    const Rect2Dd local = element->GetBoundingBox();    // parent space
    if (EmptyBox(local)) return local;
    return ParentToDocument(element).Transform(local);
}

// ===== PAINT BOUNDS =====

namespace {
    // A box gathered from points in an element's space, each taken through
    // the matrix to the space the box is wanted in.
    struct PaintBox {
        Matrix3x3 m = Matrix3x3::Identity();
        double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool any = false;

        void Extend(double x, double y) {
            if (!std::isfinite(x) || !std::isfinite(y)) return;
            if (!any) { x0 = x1 = x; y0 = y1 = y; any = true; return; }
            x0 = std::min(x0, x); x1 = std::max(x1, x);
            y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
        void Add(const Point2Dd& p) {
            const Point2Dd q = m.Transform(p);
            Extend(q.x, q.y);
        }
        // A disc of radius r round p: under the matrix an ellipse, whose box
        // reaches r times the length of each of the matrix's rows.
        void AddDisc(const Point2Dd& p, double r) {
            const Point2Dd q = m.Transform(p);
            const double ex = r * std::hypot(m.m[0][0], m.m[0][1]);
            const double ey = r * std::hypot(m.m[1][0], m.m[1][1]);
            Extend(q.x - ex, q.y - ey);
            Extend(q.x + ex, q.y + ey);
        }
        Rect2Dd Box() const { return any ? Rect2Dd(x0, y0, x1 - x0, y1 - y0) : Rect2Dd(0, 0, 0, 0); }
    };

    Point2Dd Unit(const Point2Dd& v) {
        const double l = std::hypot(v.x, v.y);
        return l > 1e-12 ? Point2Dd(v.x / l, v.y / l) : Point2Dd(0, 0);
    }

    // A plain line `half` wide to each side along one flattened subpath:
    // each segment's band, the joins and the caps.
    void AddStrokedSubpath(const FlatSubpath& sub, const StrokeData& stroke, double half, PaintBox& box) {
        // The points with the repeats dropped: a join needs two real segments.
        std::vector<Point2Dd> pts;
        for (const auto& p : sub.Points)
            if (pts.empty() || std::hypot(p.x - pts.back().x, p.y - pts.back().y) > 1e-9) pts.push_back(p);
        if (sub.Closed && pts.size() > 2 &&
            std::hypot(pts.front().x - pts.back().x, pts.front().y - pts.back().y) <= 1e-9) pts.pop_back();
        if (pts.empty()) return;
        if (pts.size() == 1) {
            // A dot: only a round or square cap draws one.
            if (stroke.LineCap == StrokeLineCap::Round) box.AddDisc(pts[0], half);
            else if (stroke.LineCap == StrokeLineCap::Square)
                for (double sx : {-half, half}) for (double sy : {-half, half}) box.Add(Point2Dd(pts[0].x + sx, pts[0].y + sy));
            return;
        }
        const bool closed = sub.Closed && pts.size() > 2;
        const size_t n = pts.size();
        const size_t segments = closed ? n : n - 1;
        // The bands.
        for (size_t i = 0; i < segments; ++i) {
            const Point2Dd a = pts[i], b = pts[(i + 1) % n];
            const Point2Dd d = Unit(Point2Dd(b.x - a.x, b.y - a.y));
            const Point2Dd nrm(-d.y * half, d.x * half);
            box.Add(Point2Dd(a.x + nrm.x, a.y + nrm.y)); box.Add(Point2Dd(a.x - nrm.x, a.y - nrm.y));
            box.Add(Point2Dd(b.x + nrm.x, b.y + nrm.y)); box.Add(Point2Dd(b.x - nrm.x, b.y - nrm.y));
        }
        // The joins: round adds a disc; a miter its point while within the
        // limit; a bevel stays inside the bands.
        const size_t firstJoin = closed ? 0 : 1, lastJoin = closed ? n : n - 1;
        for (size_t i = firstJoin; i < lastJoin; ++i) {
            const Point2Dd v = pts[i];
            if (stroke.LineJoin == StrokeLineJoin::Round) { box.AddDisc(v, half); continue; }
            if (stroke.LineJoin != StrokeLineJoin::Miter) continue;
            const Point2Dd before = pts[(i + n - 1) % n], after = pts[(i + 1) % n];
            const Point2Dd d1 = Unit(Point2Dd(v.x - before.x, v.y - before.y));
            const Point2Dd d2 = Unit(Point2Dd(after.x - v.x, after.y - v.y));
            const double c = d1.x * d2.x + d1.y * d2.y;      // 1 straight on, -1 turning back
            if (c > 1.0 - 1e-9 || c < -1.0 + 1e-9) continue;
            const double ratio = 1.0 / std::sqrt((1.0 + c) / 2.0);   // miter length / line width
            if (ratio > stroke.MiterLimit) continue;          // drawn as a bevel
            // The point lies outside the turn, half a miter from the vertex.
            const Point2Dd out = Unit(Point2Dd(d1.x - d2.x, d1.y - d2.y));
            box.Add(Point2Dd(v.x + out.x * half * ratio, v.y + out.y * half * ratio));
        }
        // The caps of an open line.
        if (!closed && stroke.LineCap != StrokeLineCap::Butt) {
            const Point2Dd ends[2][2] = { { pts[0], Unit(Point2Dd(pts[0].x - pts[1].x, pts[0].y - pts[1].y)) },
                                          { pts[n - 1], Unit(Point2Dd(pts[n - 1].x - pts[n - 2].x, pts[n - 1].y - pts[n - 2].y)) } };
            for (const auto& end : ends) {
                const Point2Dd p = end[0], d = end[1];
                if (stroke.LineCap == StrokeLineCap::Round) { box.AddDisc(p, half); continue; }
                const Point2Dd tip(p.x + d.x * half, p.y + d.y * half), nrm(-d.y * half, d.x * half);
                box.Add(Point2Dd(tip.x + nrm.x, tip.y + nrm.y));
                box.Add(Point2Dd(tip.x - nrm.x, tip.y - nrm.y));
            }
        }
    }

    // The element's own box, before its Transform: what it measures by
    // itself is all it paints (text, an image, a clip view - its keyhole -,
    // a mould - its envelope).
    void AddOwnBox(const VectorElement& e, PaintBox& box) {
        // GetBoundingBox() maps the box through the element's Transform: set
        // the transform aside for the moment to read the box before it.
        VectorElement& own = const_cast<VectorElement&>(e);
        const std::optional<Matrix3x3> saved = own.Transform;
        own.Transform.reset();
        const Rect2Dd b = own.GetBoundingBox();
        own.Transform = saved;
        if (EmptyBox(b)) return;
        box.Add(Point2Dd(b.x, b.y)); box.Add(Point2Dd(b.x + b.width, b.y));
        box.Add(Point2Dd(b.x, b.y + b.height)); box.Add(Point2Dd(b.x + b.width, b.y + b.height));
    }

    // One element and its children, in the space `box.m` starts from.
    void AddPaint(const VectorElement& e, PaintBox& box) {
        if (dynamic_cast<const VectorClipView*>(&e) || dynamic_cast<const VectorMould*>(&e)) { AddOwnBox(e, box); return; }
        if (const auto* g = dynamic_cast<const VectorGroup*>(&e)) {
            const Matrix3x3 outer = box.m;
            for (const auto& child : g->Children) {
                if (!child) continue;
                box.m = outer * child->Transform.value_or(Matrix3x3::Identity());
                AddPaint(*child, box);
            }
            box.m = outer;
            return;
        }
        PathData outline;
        if (!BuildOutlinePath(e, outline)) { AddOwnBox(e, box); return; }
        const std::vector<FlatSubpath> subs = FlattenPathData(outline);
        for (const auto& sub : subs) for (const auto& p : sub.Points) box.Add(p);
        if (!e.Style.Stroke || e.Style.Stroke->Width <= 0 ||
            std::holds_alternative<std::monostate>(e.Style.Stroke->Fill)) return;
        const StrokeData& stroke = *e.Style.Stroke;
        if (stroke.HasWidthProfile() || stroke.HasBrush()) {
            // A band of changing width, or stamps: round every point by the
            // widest it gets.
            double factor = 1.0;
            for (const auto& sample : stroke.WidthProfile) factor = std::max(factor, static_cast<double>(sample.Factor));
            double radius = stroke.Width * factor / 2.0;
            if (stroke.HasBrush()) radius = std::max(radius, static_cast<double>(stroke.Width) * stroke.Brush->Scale);
            for (const auto& sub : subs) for (const auto& p : sub.Points) box.AddDisc(p, radius);
        } else {
            for (const auto& sub : subs) AddStrokedSubpath(sub, stroke, stroke.Width / 2.0, box);
        }
        if (stroke.HasArrowheads()) {
            Point2Dd start, startDir, end, endDir;
            if (PathEndpoints(outline, start, startDir, end, endDir)) {
                const std::pair<const ArrowheadData*, std::pair<Point2Dd, Point2Dd>> heads[2] = {
                    { &stroke.StartArrow, { start, startDir } }, { &stroke.EndArrow, { end, endDir } } };
                for (const auto& head : heads) {
                    if (!head.first->IsSet()) continue;
                    bool stroked = false;
                    const PathData arrow = ArrowheadOutline(*head.first, head.second.first, head.second.second, stroke.Width, stroked);
                    for (const auto& sub : FlattenPathData(arrow))
                        for (const auto& p : sub.Points) {
                            if (stroked) box.AddDisc(p, stroke.Width / 2.0);
                            else box.Add(p);
                        }
                }
            }
        }
    }
}

Rect2Dd PaintBounds(const ElementPtr& element) {
    if (!element) return Rect2Dd(0, 0, 0, 0);
    PaintBox box;
    box.m = ParentToDocument(element) * element->Transform.value_or(Matrix3x3::Identity());
    AddPaint(*element, box);
    return box.Box();
}

Rect2Dd OwnPaintBounds(const ElementPtr& element) {
    if (!element) return Rect2Dd(0, 0, 0, 0);
    PaintBox box;
    AddPaint(*element, box);
    return box.Box();
}

std::vector<ElementPtr> AllElements(const VectorDocument& doc, bool includeLayers) {
    std::vector<ElementPtr> out;
    std::function<void(const ElementPtr&)> visit = [&](const ElementPtr& e) {
        if (!e) return;
        if (e->Type != VectorElementType::Layer || includeLayers) out.push_back(e);
        if (auto* g = dynamic_cast<VectorGroup*>(e.get()))
            for (const auto& c : g->Children) visit(c);
    };
    for (const auto& layer : doc.Layers) visit(layer);
    return out;
}

bool Detach(const ElementPtr& element) {
    if (!element || !ParentOf(element)) return false;
    EraseFromParent(element);
    return true;
}

// ===========================================================================
// SELECTION
// ===========================================================================

bool VectorSelection::Contains(const ElementPtr& element) const {
    return std::find(elements.begin(), elements.end(), element) != elements.end();
}

void VectorSelection::Set(const ElementPtr& element) {
    elements.clear();
    if (element) elements.push_back(element);
    Notify();
}

void VectorSelection::Set(const std::vector<ElementPtr>& list) {
    elements.clear();
    for (const auto& e : list) if (e && !Contains(e)) elements.push_back(e);
    Notify();
}

void VectorSelection::Add(const ElementPtr& element) {
    if (!element || Contains(element)) return;
    elements.push_back(element);
    Notify();
}

void VectorSelection::Remove(const ElementPtr& element) {
    auto it = std::find(elements.begin(), elements.end(), element);
    if (it == elements.end()) return;
    elements.erase(it);
    Notify();
}

void VectorSelection::Toggle(const ElementPtr& element) {
    if (Contains(element)) Remove(element); else Add(element);
}

void VectorSelection::Clear() {
    if (elements.empty()) return;
    elements.clear();
    Notify();
}

Rect2Dd VectorSelection::Bounds() const {
    Rect2Dd r(0, 0, 0, 0);
    for (const auto& e : elements) r = UnionRect(r, PaintBounds(e));
    return r;
}

std::vector<std::string> VectorSelection::Ids() const {
    std::vector<std::string> ids;
    for (const auto& e : elements) ids.push_back(e->Id);
    return ids;
}

void VectorSelection::Rebind(const VectorDocument& doc) {
    std::vector<ElementPtr> fresh;
    for (const auto& e : elements) {
        if (!e || e->Id.empty()) continue;
        if (auto found = doc.FindElementById(e->Id)) fresh.push_back(found);
    }
    const bool changed = fresh.size() != elements.size() ||
                         !std::equal(fresh.begin(), fresh.end(), elements.begin());
    elements = fresh;
    if (changed) Notify();
}

int VectorSelection::AddListener(std::function<void()> listener) {
    const int id = nextListener++;
    listeners.emplace_back(id, std::move(listener));
    return id;
}

void VectorSelection::RemoveListener(int id) {
    listeners.erase(std::remove_if(listeners.begin(), listeners.end(),
                                   [id](const auto& l) { return l.first == id; }), listeners.end());
}

void VectorSelection::Notify() {
    auto copy = listeners;   // a listener may change the list
    for (auto& l : copy) if (l.second) l.second();
}

// ===========================================================================
// HISTORY
// ===========================================================================

VectorHistory::VectorHistory(std::shared_ptr<VectorDocument> document) : doc(std::move(document)) {}

void VectorHistory::SetDocument(std::shared_ptr<VectorDocument> document) {
    doc = std::move(document);
    undoStack.clear();
    redoStack.clear();
    pending.reset();
    editing = false;
    groupBefore.reset();
    grouping = groupEdited = false;
    memoryUsed = 0;
}

size_t VectorHistory::EstimateBytes(const VectorDocument& doc) {
    size_t bytes = sizeof(VectorDocument);
    std::function<void(const VectorElement&)> visit = [&](const VectorElement& e) {
        bytes += 256;
        if (auto* p = dynamic_cast<const VectorPath*>(&e))
            for (const auto& c : p->Path.commands) bytes += 16 + c.Parameters.size() * sizeof(float);
        else if (auto* t = dynamic_cast<const VectorText*>(&e))
            for (const auto& s : t->Spans) bytes += 64 + s.Text.size();
        else if (auto* i = dynamic_cast<const VectorImage*>(&e))
            bytes += i->EmbeddedData.size();
        if (auto* g = dynamic_cast<const VectorGroup*>(&e))
            for (const auto& c : g->Children) if (c) visit(*c);
    };
    for (const auto& layer : doc.Layers) if (layer) visit(*layer);
    for (const auto& [id, def] : doc.Definitions) if (def) visit(*def);
    return bytes;
}

void VectorHistory::BeginEdit(const std::string& label) {
    if (!doc || editing) return;
    pending = doc->Clone();
    pendingLabel = label;
    editing = true;
}

void VectorHistory::EndEdit(bool coalesce) {
    if (!doc || !editing) return;
    editing = false;
    if (grouping) {
        pending.reset();
        groupEdited = true;
        Fire(Change::Edit, true);   // no step of its own: EndGroup makes the group's one
        return;
    }
    Entry entry;
    entry.label = pendingLabel;
    entry.before = pending;
    entry.after = doc->Clone();
    pending.reset();
    redoStack.clear();
    const bool joined = coalesce && !undoStack.empty() && undoStack.back().label == entry.label;
    if (joined) {
        Entry& last = undoStack.back();
        memoryUsed -= last.bytes;
        last.after = entry.after;
        last.bytes = EstimateBytes(*last.before) + EstimateBytes(*last.after);
        memoryUsed += last.bytes;
    } else {
        Push(std::move(entry));
    }
    Trim();
    Fire(Change::Edit, joined);
}

void VectorHistory::Push(Entry entry) {
    entry.bytes = EstimateBytes(*entry.before) + EstimateBytes(*entry.after);
    memoryUsed += entry.bytes;
    undoStack.push_back(std::move(entry));
}

void VectorHistory::BeginGroup(const std::string& label) {
    if (!doc || editing || grouping) return;
    groupBefore = doc->Clone();
    groupLabel = label;
    grouping = true;
    groupEdited = false;
}

void VectorHistory::EndGroup() {
    if (!doc || !grouping) return;
    if (editing) { editing = false; pending.reset(); groupEdited = true; }
    grouping = false;
    if (groupEdited) {
        Entry entry;
        entry.label = groupLabel;
        entry.before = groupBefore;
        entry.after = doc->Clone();
        redoStack.clear();
        Push(std::move(entry));
        Trim();
    }
    groupBefore.reset();
    if (groupEdited) Fire(Change::Edit);
}

void VectorHistory::CancelGroup() {
    if (!doc || !grouping) return;
    const bool edited = groupEdited || editing;
    editing = false;
    pending.reset();
    grouping = false;
    if (edited && groupBefore) Apply(*groupBefore);
    groupBefore.reset();
    if (edited) Fire(Change::Cancel);
}

void VectorHistory::CancelEdit() {
    if (!doc || !editing) return;
    editing = false;
    if (pending) Apply(*pending);
    pending.reset();
    Fire(Change::Cancel);
}

void VectorHistory::Record(const std::string& label, const std::function<void()>& edit, bool coalesce) {
    BeginEdit(label);
    if (edit) edit();
    EndEdit(coalesce);
}

void VectorHistory::Apply(const VectorDocument& snapshot) {
    if (!doc) return;
    auto fresh = snapshot.Clone();
    *doc = *fresh;   // the document object keeps its identity; its content is the snapshot's
}

void VectorHistory::Undo() {
    if (!doc || editing || grouping || undoStack.empty()) return;
    Entry entry = std::move(undoStack.back());
    undoStack.pop_back();
    Apply(*entry.before);
    redoStack.push_back(std::move(entry));
    Fire(Change::Undo);
}

void VectorHistory::Redo() {
    if (!doc || editing || grouping || redoStack.empty()) return;
    Entry entry = std::move(redoStack.back());
    redoStack.pop_back();
    Apply(*entry.after);
    undoStack.push_back(std::move(entry));
    Fire(Change::Redo);
}

void VectorHistory::Clear() {
    undoStack.clear();
    redoStack.clear();
    memoryUsed = 0;
    Fire(Change::Clear);
}

void VectorHistory::Trim() {
    while (undoStack.size() > 1 && memoryUsed > memoryLimit) {
        memoryUsed -= undoStack.front().bytes;
        undoStack.pop_front();
    }
}

// ===========================================================================
// HIT TESTING
// ===========================================================================

VectorHitTester::VectorHitTester() : geometry(CreateRenderContext(Size2Di(4, 4), nullptr)) {}
VectorHitTester::~VectorHitTester() = default;

bool VectorHitTester::HitElement(const VectorElement& element, const Point2Dd& p, double tolerance,
                                 bool& onFill, bool& onStroke) const {
    onFill = onStroke = false;
    switch (element.Type) {
        case VectorElementType::Text:
        case VectorElementType::Image: {
            Rect2Dd b = element.GetBoundingBox();
            // GetBoundingBox includes the element's own Transform, but the
            // point is in the element's local space: undo it.
            if (element.Transform.has_value()) b = element.Transform->Inverse().Transform(b);
            onFill = p.x >= b.x - tolerance && p.x <= b.x + b.width + tolerance &&
                     p.y >= b.y - tolerance && p.y <= b.y + b.height + tolerance;
            return onFill;
        }
        default:
            break;
    }
    if (!geometry) return false;
    IRenderContext* ctx = geometry.get();
    ctx->PushState();
    ctx->ResetTransform();
    ctx->ClearPath();
    const bool hasOutline = BuildVectorElementOutline(ctx, element);
    if (!hasOutline) { ctx->ClearPath(); ctx->PopState(); return false; }
    if (HasFill(element.Style)) {
        ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
        onFill = ctx->IsPointInFill(p.x, p.y);
    }
    const double strokeWidth = HasStroke(element.Style) ? element.Style.Stroke->Width : 0.0;
    ctx->SetStrokeWidth(std::max(strokeWidth, 0.0) + 2.0 * tolerance);
    ctx->SetLineDash(UCDashPattern());
    ctx->SetLineCap(LineCap::Round);
    ctx->SetLineJoin(LineJoin::Round);
    onStroke = ctx->IsPointInStroke(p.x, p.y);
    // An unfilled, unstroked outline (a construction shape) still hits on
    // its edge so it can be selected; an unfilled shape's interior does not.
    ctx->ClearPath();
    ctx->PopState();
    return onFill || onStroke;
}

std::optional<VectorHit> VectorHitTester::HitTest(const VectorDocument& doc, const Point2Dd& documentPoint,
                                                  double tolerance, bool skipLocked) const {
    std::optional<VectorHit> result;
    std::function<bool(const ElementPtr&, const Point2Dd&, double)> test =
        [&](const ElementPtr& e, const Point2Dd& parentPoint, double tol) -> bool {
            if (!e || !e->Style.Visible || !e->Style.Display) return false;
            // Into the element's own space.
            Point2Dd local = parentPoint;
            double localTol = tol;
            if (e->Transform.has_value()) {
                const Matrix3x3 inv = e->Transform->Inverse();
                local = inv.Transform(parentPoint);
                // Scale the tolerance by the transform's mean scale.
                const double sx = std::hypot(inv.m[0][0], inv.m[1][0]);
                const double sy = std::hypot(inv.m[0][1], inv.m[1][1]);
                localTol = tol * (sx + sy) / 2.0;
            }
            if (auto* g = dynamic_cast<VectorGroup*>(e.get())) {
                if (e->Type == VectorElementType::Layer) {
                    auto* layer = static_cast<VectorLayer*>(g);
                    if (!layer->Visible || (skipLocked && layer->Locked)) return false;
                }
                for (auto it = g->Children.rbegin(); it != g->Children.rend(); ++it)
                    if (test(*it, local, localTol)) return true;
                return false;
            }
            bool onFill = false, onStroke = false;
            if (!HitElement(*e, local, localTol, onFill, onStroke)) return false;
            VectorHit hit;
            hit.element = e;
            hit.topLevel = TopLevelOf(e);
            hit.layer = LayerOf(e);
            hit.onFill = onFill;
            hit.onStroke = onStroke;
            result = hit;
            return true;
        };
    for (auto it = doc.Layers.rbegin(); it != doc.Layers.rend(); ++it)
        if (test(*it, documentPoint, tolerance)) break;
    return result;
}

std::vector<ElementPtr> VectorHitTester::ElementsIn(const VectorDocument& doc, const Rect2Dd& r,
                                                    bool fullyInside, bool skipLocked) const {
    std::vector<ElementPtr> out;
    const double rx1 = r.x + r.width, ry1 = r.y + r.height;
    for (const auto& layer : doc.Layers) {
        if (!layer || !layer->Visible || (skipLocked && layer->Locked)) continue;
        for (const auto& child : layer->Children) {
            if (!child || !child->Style.Visible) continue;
            // What the element paints, its line included: a marquee that
            // cuts through a thick line has not got all of it.
            const Rect2Dd b = PaintBounds(child);
            if (EmptyBox(b)) continue;
            const double bx1 = b.x + b.width, by1 = b.y + b.height;
            const bool inside = b.x >= r.x && b.y >= r.y && bx1 <= rx1 && by1 <= ry1;
            const bool overlaps = !(bx1 < r.x || b.x > rx1 || by1 < r.y || b.y > ry1);
            if (fullyInside ? inside : overlaps) out.push_back(child);
        }
    }
    return out;
}

// ===========================================================================
// OPERATIONS
// ===========================================================================

void TransformElements(const std::vector<ElementPtr>& elements, const Matrix3x3& M) {
    for (const auto& e : elements) if (e) ComposeDocumentMatrix(e, M);
}

void TranslateElements(const std::vector<ElementPtr>& elements, double dx, double dy) {
    TransformElements(elements, Matrix3x3::Translate(dx, dy));
}

void ScaleElements(const std::vector<ElementPtr>& elements, double sx, double sy, const Point2Dd& pivot) {
    const Matrix3x3 M = Matrix3x3::Translate(pivot.x, pivot.y) * Matrix3x3::Scale(sx, sy) *
                        Matrix3x3::Translate(-pivot.x, -pivot.y);
    TransformElements(elements, M);
}

void RotateElements(const std::vector<ElementPtr>& elements, double radians, const Point2Dd& pivot) {
    const Matrix3x3 M = Matrix3x3::Translate(pivot.x, pivot.y) * Matrix3x3::Rotate(radians) *
                        Matrix3x3::Translate(-pivot.x, -pivot.y);
    TransformElements(elements, M);
}

void SkewElements(const std::vector<ElementPtr>& elements, double radiansX, double radiansY, const Point2Dd& pivot) {
    const Matrix3x3 M = Matrix3x3::Translate(pivot.x, pivot.y) * Matrix3x3::SkewX(radiansX) *
                        Matrix3x3::SkewY(radiansY) * Matrix3x3::Translate(-pivot.x, -pivot.y);
    TransformElements(elements, M);
}

std::optional<PathData> OutlineOf(const VectorElement& element) {
    PathData d;
    if (!BuildOutlinePath(element, d)) return std::nullopt;
    return d;
}

std::shared_ptr<VectorPath> ConvertToPath(const ElementPtr& element) {
    if (!element) return nullptr;
    if (element->Type == VectorElementType::Path) return std::dynamic_pointer_cast<VectorPath>(element);
    auto outline = OutlineOf(*element);
    if (!outline) return nullptr;
    auto path = std::make_shared<VectorPath>();
    path->Path = *outline;
    path->Id = element->Id;
    path->Classes = element->Classes;
    path->Style = element->Style;
    path->Transform = element->Transform;
    // Its shadow, feather, contour and bevel go with it.
    path->Effects = element->Effects;
    auto parent = ParentOf(element);
    const int index = IndexInParent(element);
    if (parent) {
        EraseFromParent(element);
        InsertChild(parent, path, index);
    }
    return path;
}

// ===== COMBINE SHAPES =====

namespace {
    // The element's outline flattened into document space.
    std::optional<PolygonSet> DocumentPolygons(const ElementPtr& e) {
        auto outline = OutlineOf(*e);
        if (!outline) return std::nullopt;
        const Matrix3x3 M = ParentToDocument(e) * (e->Transform.has_value() ? *e->Transform : Matrix3x3::Identity());
        PolygonSet polys = FlattenToPolygons(*outline);
        for (auto& ring : polys)
            for (auto& p : ring) p = M.Transform(p);
        return polys;
    }

    // A path element in `like`'s parent space holding `polys` (document
    // space), styled like it.
    std::shared_ptr<VectorPath> PathLike(const ElementPtr& like, const PolygonSet& polys) {
        const Matrix3x3 inv = ParentToDocument(like).Inverse();
        PolygonSet local = polys;
        for (auto& ring : local)
            for (auto& p : ring) p = inv.Transform(p);
        auto path = std::make_shared<VectorPath>();
        path->Path = PolygonsToPath(local);
        path->Id = GenerateId("path");
        path->Classes = like->Classes;
        path->Style = like->Style;
        path->Effects = like->Effects;
        return path;
    }
}

std::vector<ElementPtr> CombineShapes(const std::vector<ElementPtr>& elements, CombineOp op) {
    std::vector<ElementPtr> shapes;
    std::vector<PolygonSet> polys;
    for (const auto& e : SortByDrawingOrder(elements)) {
        if (!e) continue;
        if (auto p = DocumentPolygons(e)) {
            shapes.push_back(e);
            polys.push_back(std::move(*p));
        }
    }
    std::vector<ElementPtr> made;
    if (shapes.size() < 2) return made;
    const ElementPtr back = shapes.front();
    const ElementPtr front = shapes.back();

    auto replaceWith = [&](const ElementPtr& target, const std::vector<std::shared_ptr<VectorPath>>& paths) {
        auto parent = ParentOf(target);
        int index = IndexInParent(target);
        EraseFromParent(target);
        for (const auto& path : paths) {
            if (parent) InsertChild(parent, path, index++);
            made.push_back(path);
        }
    };

    switch (op) {
        case CombineOp::Add:
        case CombineOp::Intersect: {
            PolygonSet acc = polys.front();
            for (size_t i = 1; i < polys.size(); ++i)
                acc = PolygonBoolean(acc, VectorStorage::FillRule::NonZero, polys[i], VectorStorage::FillRule::NonZero,
                                     op == CombineOp::Add ? PathBooleanOp::Union : PathBooleanOp::Intersect);
            auto path = PathLike(back, acc);
            for (size_t i = 1; i < shapes.size(); ++i) EraseFromParent(shapes[i]);
            replaceWith(back, {path});
            break;
        }
        case CombineOp::Subtract: {
            const PolygonSet& cutter = polys.back();
            for (size_t i = 0; i + 1 < shapes.size(); ++i) {
                const PolygonSet rest = PolygonBoolean(polys[i], VectorStorage::FillRule::NonZero, cutter, VectorStorage::FillRule::NonZero, PathBooleanOp::Subtract);
                std::vector<std::shared_ptr<VectorPath>> out;
                if (!rest.empty()) out.push_back(PathLike(shapes[i], rest));
                replaceWith(shapes[i], out);
            }
            EraseFromParent(front);
            break;
        }
        case CombineOp::Slice: {
            const PolygonSet& cutter = polys.back();
            for (size_t i = 0; i + 1 < shapes.size(); ++i) {
                const PolygonSet inside = PolygonBoolean(polys[i], VectorStorage::FillRule::NonZero, cutter, VectorStorage::FillRule::NonZero, PathBooleanOp::Intersect);
                const PolygonSet outside = PolygonBoolean(polys[i], VectorStorage::FillRule::NonZero, cutter, VectorStorage::FillRule::NonZero, PathBooleanOp::Subtract);
                std::vector<std::shared_ptr<VectorPath>> out;
                if (!outside.empty()) out.push_back(PathLike(shapes[i], outside));
                if (!inside.empty()) out.push_back(PathLike(shapes[i], inside));
                replaceWith(shapes[i], out);
            }
            EraseFromParent(front);
            break;
        }
    }
    return made;
}

ElementPtr BakeTransform(const ElementPtr& element) {
    if (!element || !element->Transform.has_value()) return element;
    const Matrix3x3 T = element->Transform.value();
    const bool axisAligned = std::fabs(T.m[0][1]) < 1e-12 && std::fabs(T.m[1][0]) < 1e-12 &&
                             T.m[0][0] > 0 && T.m[1][1] > 0;
    switch (element->Type) {
        case VectorElementType::Rectangle:
        case VectorElementType::RoundedRectangle:
            if (axisAligned) {
                auto& r = static_cast<VectorRect&>(*element);
                r.Bounds = T.Transform(r.Bounds);
                r.RadiusX *= static_cast<float>(T.m[0][0]);
                r.RadiusY *= static_cast<float>(T.m[1][1]);
                element->Transform.reset();
                return element;
            }
            break;
        case VectorElementType::Circle:
            if (axisAligned && std::fabs(T.m[0][0] - T.m[1][1]) < 1e-9) {
                auto& c = static_cast<VectorCircle&>(*element);
                c.Center = T.Transform(c.Center);
                c.Radius *= static_cast<float>(T.m[0][0]);
                element->Transform.reset();
                return element;
            }
            break;
        case VectorElementType::Ellipse:
            if (axisAligned) {
                auto& e = static_cast<VectorEllipse&>(*element);
                e.Center = T.Transform(e.Center);
                e.RadiusX *= static_cast<float>(T.m[0][0]);
                e.RadiusY *= static_cast<float>(T.m[1][1]);
                element->Transform.reset();
                return element;
            }
            break;
        case VectorElementType::Line: {
            auto& l = static_cast<VectorLine&>(*element);
            l.Start = T.Transform(l.Start);
            l.End = T.Transform(l.End);
            element->Transform.reset();
            return element;
        }
        case VectorElementType::Polyline: {
            auto& p = static_cast<VectorPolyline&>(*element);
            for (auto& pt : p.Points) pt = T.Transform(pt);
            element->Transform.reset();
            return element;
        }
        case VectorElementType::Polygon: {
            auto& p = static_cast<VectorPolygon&>(*element);
            for (auto& pt : p.Points) pt = T.Transform(pt);
            element->Transform.reset();
            return element;
        }
        case VectorElementType::Path: {
            auto& p = static_cast<VectorPath&>(*element);
            TransformPathData(p.Path, T);
            p.Path.InvalidateCache();
            element->Transform.reset();
            return element;
        }
        case VectorElementType::Group:
        case VectorElementType::Layer: {
            // Push the group's transform down into its children.
            auto* g = static_cast<VectorGroup*>(element.get());
            for (auto& c : g->Children) {
                if (!c) continue;
                c->Transform = T * c->Transform.value_or(Matrix3x3::Identity());
            }
            element->Transform.reset();
            return element;
        }
        default:
            return element;   // text, image: keep the transform
    }
    // A shape a transform cannot be written into stays a shape unless it
    // becomes a path.
    auto path = ConvertToPath(element);
    if (!path) return element;
    return BakeTransform(path);
}

std::vector<ElementPtr> SortByDrawingOrder(const std::vector<ElementPtr>& elements) {
    // Drawing order: layer index, then the index path down the tree.
    std::vector<std::pair<std::vector<int>, ElementPtr>> keyed;
    for (const auto& e : elements) {
        if (!e) continue;
        std::vector<int> key;
        ElementPtr cur = e;
        while (cur) {
            auto parent = ParentOf(cur);
            if (!parent) break;
            key.push_back(IndexInParent(cur));
            cur = parent;
        }
        // The layer's own position in the document is unknown here (a
        // layer has no parent); layers are compared by their pointers'
        // order in the caller's document, which drawing order preserves
        // within one layer - the common case for a selection.
        std::reverse(key.begin(), key.end());
        keyed.emplace_back(key, e);
    }
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<ElementPtr> out;
    for (auto& k : keyed) out.push_back(k.second);
    return out;
}

void ReorderElements(const std::vector<ElementPtr>& elements, ZOrderMove move) {
    const auto ordered = SortByDrawingOrder(elements);
    std::set<VectorElement*> moving;
    for (const auto& e : ordered) moving.insert(e.get());
    // Group by parent, keep relative order.
    std::map<VectorGroup*, std::vector<ElementPtr>> byParent;
    std::vector<VectorGroup*> parentsInOrder;
    for (const auto& e : ordered) {
        auto parent = ParentOf(e);
        if (!parent) continue;
        if (!byParent.count(parent.get())) parentsInOrder.push_back(parent.get());
        byParent[parent.get()].push_back(e);
    }
    for (auto* parentRaw : parentsInOrder) {
        auto& kids = parentRaw->Children;
        const auto& group = byParent[parentRaw];
        switch (move) {
            case ZOrderMove::ToFront: {
                for (const auto& e : group) kids.erase(std::remove(kids.begin(), kids.end(), e), kids.end());
                for (const auto& e : group) kids.push_back(e);
                break;
            }
            case ZOrderMove::ToBack: {
                for (const auto& e : group) kids.erase(std::remove(kids.begin(), kids.end(), e), kids.end());
                kids.insert(kids.begin(), group.begin(), group.end());
                break;
            }
            case ZOrderMove::Forward: {
                // From the top down: swap each moving element with the next
                // non-moving one above it.
                for (int i = static_cast<int>(kids.size()) - 2; i >= 0; --i) {
                    if (!moving.count(kids[i].get())) continue;
                    if (moving.count(kids[i + 1].get())) continue;
                    std::swap(kids[i], kids[i + 1]);
                }
                break;
            }
            case ZOrderMove::Backward: {
                for (size_t i = 1; i < kids.size(); ++i) {
                    if (!moving.count(kids[i].get())) continue;
                    if (moving.count(kids[i - 1].get())) continue;
                    std::swap(kids[i], kids[i - 1]);
                }
                break;
            }
        }
    }
}

void ReparentElement(const ElementPtr& element, const std::shared_ptr<VectorGroup>& newParent, int index) {
    if (!element || !newParent) return;
    // Keep the document-space placement: T' = Pnew^-1 * Pold * T.
    const Matrix3x3 Pold = ParentToDocument(element);
    const Matrix3x3 Pnew = newParent->GetGlobalTransform();
    const Matrix3x3 T = element->Transform.value_or(Matrix3x3::Identity());
    EraseFromParent(element);
    Matrix3x3 result = Pnew.Inverse() * Pold * T;
    if (result.IsIdentity()) element->Transform.reset();
    else element->Transform = result;
    InsertChild(newParent, element, index);
}

std::shared_ptr<VectorGroup> GroupElements(const std::vector<ElementPtr>& elements) {
    const auto ordered = SortByDrawingOrder(elements);
    if (ordered.empty()) return nullptr;
    const ElementPtr top = ordered.back();
    auto parent = ParentOf(top);
    if (!parent) return nullptr;
    const int index = IndexInParent(top);
    auto group = std::make_shared<VectorGroup>();
    group->Id = GenerateId("group");
    // Insert the group where the topmost member was, then move members in.
    InsertChild(parent, group, index + 1);
    for (const auto& e : ordered) ReparentElement(e, group, -1);
    return group;
}

std::vector<ElementPtr> UngroupElements(const std::vector<ElementPtr>& elements) {
    std::vector<ElementPtr> out;
    for (const auto& e : elements) {
        if (!e) continue;
        // Any container but a layer: a plain group, a symbol, and the
        // ClipView / Blend / Mould containers, whose children come back as
        // they are.
        if (!IsGroupType(e->Type) || e->Type == VectorElementType::Layer) { out.push_back(e); continue; }
        auto group = std::dynamic_pointer_cast<VectorGroup>(e);
        auto parent = ParentOf(e);
        if (!parent) { out.push_back(e); continue; }
        int index = IndexInParent(e);
        std::vector<ElementPtr> kids = group->Children;
        for (const auto& k : kids) {
            ReparentElement(k, parent, index++);
            out.push_back(k);
        }
        EraseFromParent(e);
    }
    return out;
}

void DeleteElements(const std::vector<ElementPtr>& elements) {
    for (const auto& e : elements) if (e) EraseFromParent(e);
}

std::vector<ElementPtr> DuplicateElements(const std::vector<ElementPtr>& elements, double dx, double dy) {
    std::vector<ElementPtr> clones;
    for (const auto& e : SortByDrawingOrder(elements)) {
        auto parent = ParentOf(e);
        if (!parent) continue;
        auto clone = e->Clone();
        std::function<void(const ElementPtr&)> freshIds = [&](const ElementPtr& x) {
            x->Id = GenerateId(x->Type == VectorElementType::Group ? "group" : "el");
            if (auto* g = dynamic_cast<VectorGroup*>(x.get()))
                for (auto& c : g->Children) if (c) { c->Parent = std::dynamic_pointer_cast<VectorGroup>(x); freshIds(c); }
        };
        freshIds(clone);
        InsertChild(parent, clone, IndexInParent(e) + 1);
        if (dx != 0 || dy != 0) TranslateElements({clone}, dx, dy);
        clones.push_back(clone);
    }
    return clones;
}

void AlignElements(const std::vector<ElementPtr>& elements, AlignMode mode, const std::optional<Rect2Dd>& reference) {
    if (elements.empty()) return;
    Rect2Dd ref;
    if (reference) ref = *reference;
    else {
        ref = Rect2Dd(0, 0, 0, 0);
        for (const auto& e : elements) ref = UnionRect(ref, PaintBounds(e));
    }
    for (const auto& e : elements) {
        const Rect2Dd b = PaintBounds(e);
        if (EmptyBox(b)) continue;
        double dx = 0, dy = 0;
        switch (mode) {
            case AlignMode::Left: dx = ref.x - b.x; break;
            case AlignMode::HorizontalCenter: dx = (ref.x + ref.width / 2) - (b.x + b.width / 2); break;
            case AlignMode::Right: dx = (ref.x + ref.width) - (b.x + b.width); break;
            case AlignMode::Top: dy = ref.y - b.y; break;
            case AlignMode::VerticalCenter: dy = (ref.y + ref.height / 2) - (b.y + b.height / 2); break;
            case AlignMode::Bottom: dy = (ref.y + ref.height) - (b.y + b.height); break;
        }
        if (dx != 0 || dy != 0) TranslateElements({e}, dx, dy);
    }
}

void DistributeElements(const std::vector<ElementPtr>& elements, DistributeMode mode) {
    if (elements.size() < 3) return;
    const bool horizontal = mode == DistributeMode::HorizontalCenters || mode == DistributeMode::HorizontalGaps;
    const bool gaps = mode == DistributeMode::HorizontalGaps || mode == DistributeMode::VerticalGaps;
    std::vector<std::pair<Rect2Dd, ElementPtr>> items;
    for (const auto& e : elements) {
        const Rect2Dd b = PaintBounds(e);
        if (!EmptyBox(b)) items.emplace_back(b, e);
    }
    if (items.size() < 3) return;
    std::sort(items.begin(), items.end(), [&](const auto& a, const auto& b) {
        return horizontal ? a.first.x < b.first.x : a.first.y < b.first.y;
    });
    auto pos = [&](const Rect2Dd& r) { return horizontal ? r.x : r.y; };
    auto size = [&](const Rect2Dd& r) { return horizontal ? r.width : r.height; };
    const Rect2Dd& first = items.front().first;
    const Rect2Dd& last = items.back().first;
    if (gaps) {
        double total = 0;
        for (const auto& it : items) total += size(it.first);
        const double span = (pos(last) + size(last)) - pos(first);
        const double gap = (span - total) / (items.size() - 1);
        double cursor = pos(first);
        for (auto& it : items) {
            const double delta = cursor - pos(it.first);
            if (std::fabs(delta) > 1e-9) TranslateElements({it.second}, horizontal ? delta : 0, horizontal ? 0 : delta);
            cursor += size(it.first) + gap;
        }
    } else {
        const double c0 = pos(first) + size(first) / 2;
        const double c1 = pos(last) + size(last) / 2;
        const double step = (c1 - c0) / (items.size() - 1);
        for (size_t i = 1; i + 1 < items.size(); ++i) {
            const double target = c0 + step * i;
            const double delta = target - (pos(items[i].first) + size(items[i].first) / 2);
            if (std::fabs(delta) > 1e-9) TranslateElements({items[i].second}, horizontal ? delta : 0, horizontal ? 0 : delta);
        }
    }
}

// ===== PIXEL ALIGNMENT =====

double SnapToPixel(double value, double pixel, double origin, bool centre) {
    if (!(pixel > 0)) return value;
    const double offset = centre ? 0.5 : 0.0;
    return origin + (std::round((value - origin) / pixel - offset) + offset) * pixel;
}

namespace {
    // A transform that only scales and moves: document = scale * local + move.
    struct AxisMap { double sx = 1, sy = 1, tx = 0, ty = 0; };

    bool AxisAligned(const Matrix3x3& m, AxisMap& out) {
        if (std::fabs(m.m[0][1]) > 1e-9 || std::fabs(m.m[1][0]) > 1e-9) return false;
        if (std::fabs(m.m[0][0]) < 1e-12 || std::fabs(m.m[1][1]) < 1e-12) return false;
        out = AxisMap{m.m[0][0], m.m[1][1], m.m[0][2], m.m[1][2]};
        return true;
    }

    // The nodes of a path onto the grid. Every command is made absolute on
    // the way (a relative one would carry its predecessor's correction);
    // a curve's control points move with the node they leave or reach. A
    // curve that fits inside one pixel - the round end of a bar a pixel
    // wide - cannot show as a curve at that size, and its two nodes snapped
    // apart would bend it into a hook: it becomes a straight line.
    // `subPixel` says whether points (local) fit inside one pixel.
    void SnapPath(PathData& path, const std::function<Point2Dd(const Point2Dd&)>& snap,
                  const std::function<bool(std::initializer_list<Point2Dd>)>& subPixel) {
        Point2Dd cur(0, 0), start(0, 0);       // where the path was
        Point2Dd curS(0, 0), startS(0, 0);     // ... and where it is now
        auto shift = [](const Point2Dd& p, const Point2Dd& from, const Point2Dd& to) {
            return Point2Dd(p.x + to.x - from.x, p.y + to.y - from.y);
        };
        auto straighten = [](PathCommand& c, const Point2Dd& to) {
            c.Type = PathCommandType::LineTo;
            c.Parameters = {static_cast<float>(to.x), static_cast<float>(to.y)};
        };
        for (auto& c : path.commands) {
            auto& v = c.Parameters;
            const bool rel = c.Relative;
            auto at = [&](size_t i) {
                return rel ? Point2Dd(cur.x + v[i], cur.y + v[i + 1]) : Point2Dd(v[i], v[i + 1]);
            };
            switch (c.Type) {
                case PathCommandType::MoveTo:
                case PathCommandType::LineTo:
                case PathCommandType::SmoothQuadraticTo: {
                    if (v.size() < 2) break;
                    const Point2Dd p = at(0), q = snap(p);
                    v = {static_cast<float>(q.x), static_cast<float>(q.y)};
                    if (c.Type == PathCommandType::MoveTo) { start = p; startS = q; }
                    cur = p; curS = q;
                    break;
                }
                case PathCommandType::HorizontalLineTo: {
                    if (v.empty()) break;
                    const Point2Dd p(rel ? cur.x + v[0] : v[0], cur.y), q = snap(p);
                    v = {static_cast<float>(q.x)};
                    cur = p; curS = Point2Dd(q.x, curS.y);
                    break;
                }
                case PathCommandType::VerticalLineTo: {
                    if (v.empty()) break;
                    const Point2Dd p(cur.x, rel ? cur.y + v[0] : v[0]), q = snap(p);
                    v = {static_cast<float>(q.y)};
                    cur = p; curS = Point2Dd(curS.x, q.y);
                    break;
                }
                case PathCommandType::CurveTo: {
                    if (v.size() < 6) break;
                    const Point2Dd c1 = at(0), c2 = at(2), p = at(4), q = snap(p);
                    if (subPixel({cur, c1, c2, p})) { straighten(c, q); cur = p; curS = q; break; }
                    const Point2Dd n1 = shift(c1, cur, curS), n2 = shift(c2, p, q);
                    v = {static_cast<float>(n1.x), static_cast<float>(n1.y), static_cast<float>(n2.x),
                         static_cast<float>(n2.y), static_cast<float>(q.x), static_cast<float>(q.y)};
                    cur = p; curS = q;
                    break;
                }
                case PathCommandType::SmoothCurveTo: {
                    if (v.size() < 4) break;
                    const Point2Dd c2 = at(0), p = at(2), q = snap(p);
                    if (subPixel({cur, c2, p})) { straighten(c, q); cur = p; curS = q; break; }
                    const Point2Dd n2 = shift(c2, p, q);
                    v = {static_cast<float>(n2.x), static_cast<float>(n2.y), static_cast<float>(q.x), static_cast<float>(q.y)};
                    cur = p; curS = q;
                    break;
                }
                case PathCommandType::QuadraticTo: {
                    if (v.size() < 4) break;
                    const Point2Dd c1 = at(0), p = at(2), q = snap(p);
                    if (subPixel({cur, c1, p})) { straighten(c, q); cur = p; curS = q; break; }
                    // one control point for two nodes: it moves by their mean
                    const Point2Dd n1(c1.x + (curS.x - cur.x + q.x - p.x) / 2, c1.y + (curS.y - cur.y + q.y - p.y) / 2);
                    v = {static_cast<float>(n1.x), static_cast<float>(n1.y), static_cast<float>(q.x), static_cast<float>(q.y)};
                    cur = p; curS = q;
                    break;
                }
                case PathCommandType::ArcTo: {
                    if (v.size() < 7) break;
                    const Point2Dd p = at(5), q = snap(p);
                    // an arc stays within its ellipse: radii under half a pixel fit in one
                    if (subPixel({cur, p}) && subPixel({Point2Dd(0, 0), Point2Dd(2.0 * std::fabs(v[0]), 2.0 * std::fabs(v[1]))})) {
                        straighten(c, q); cur = p; curS = q; break;
                    }
                    v[5] = static_cast<float>(q.x); v[6] = static_cast<float>(q.y);
                    cur = p; curS = q;
                    break;
                }
                case PathCommandType::ClosePath:
                    cur = start; curS = startS;
                    break;
            }
            c.Relative = false;
        }
        path.InvalidateCache();
        path.length.reset();
        path.flattenedPoints.reset();
    }

    void SnapElementToPixels(const ElementPtr& element, double pixel, const Point2Dd& origin, PixelSnapResult& result) {
        if (!element) return;
        if (auto group = std::dynamic_pointer_cast<VectorGroup>(element)) {
            for (const auto& child : group->Children) SnapElementToPixels(child, pixel, origin, result);
            return;
        }
        const VectorElementType type = element->Type;
        const bool shape = type == VectorElementType::Rectangle || type == VectorElementType::Circle ||
                           type == VectorElementType::Ellipse || type == VectorElementType::Line ||
                           type == VectorElementType::Polyline || type == VectorElementType::Polygon ||
                           type == VectorElementType::Path;
        AxisMap map;
        if (!shape || !AxisAligned(element->GetGlobalTransform(), map)) { ++result.skipped; return; }

        // The line width in whole pixels decides where the points go.
        bool centre = false;
        const double scale = (std::fabs(map.sx) + std::fabs(map.sy)) / 2;
        if (HasStroke(element->Style)) {
            const double docWidth = element->Style.Stroke->Width * scale;
            const long pixels = std::max(1L, std::lround(docWidth / pixel));
            element->Style.Stroke->Width = static_cast<float>(pixels * pixel / scale);
            centre = (pixels % 2) == 1;
        }
        auto X = [&](double x) { return (SnapToPixel(map.sx * x + map.tx, pixel, origin.x, centre) - map.tx) / map.sx; };
        auto Y = [&](double y) { return (SnapToPixel(map.sy * y + map.ty, pixel, origin.y, centre) - map.ty) / map.sy; };
        auto P = [&](const Point2Dd& p) { return Point2Dd(X(p.x), Y(p.y)); };
        // A length in whole pixels (at least `minPixels`), in local units.
        auto L = [&](double len, double s, long minPixels) {
            const long n = std::max(minPixels, std::lround(std::fabs(len * s) / pixel));
            return n * pixel / std::fabs(s);
        };
        // An edge pair onto the grid, never collapsing to nothing.
        auto Span = [&](double a, double b, bool horizontal, double& lo, double& hi) {
            const double s = horizontal ? map.sx : map.sy;
            lo = horizontal ? X(std::min(a, b)) : Y(std::min(a, b));
            hi = horizontal ? X(std::max(a, b)) : Y(std::max(a, b));
            if (lo > hi) std::swap(lo, hi);
            if (hi - lo < pixel / std::fabs(s) * 0.5) hi = lo + pixel / std::fabs(s);
        };

        switch (type) {
            case VectorElementType::Rectangle: {
                auto rect = std::static_pointer_cast<VectorRect>(element);
                const Rect2Dd b = rect->Bounds;
                double x0, x1, y0, y1;
                Span(b.x, b.x + b.width, true, x0, x1);
                Span(b.y, b.y + b.height, false, y0, y1);
                rect->Bounds = Rect2Dd(x0, y0, x1 - x0, y1 - y0);
                if (rect->RadiusX > 0) rect->RadiusX = static_cast<float>(L(rect->RadiusX, map.sx, 0));
                if (rect->RadiusY > 0) rect->RadiusY = static_cast<float>(L(rect->RadiusY, map.sy, 0));
                break;
            }
            case VectorElementType::Circle: {
                auto circle = std::static_pointer_cast<VectorCircle>(element);
                double x0, x1, y0, y1;
                Span(circle->Center.x - circle->Radius, circle->Center.x + circle->Radius, true, x0, x1);
                Span(circle->Center.y - circle->Radius, circle->Center.y + circle->Radius, false, y0, y1);
                // a circle keeps one radius: its width decides it, its top its height
                const double r = (x1 - x0) / 2;
                circle->Center = Point2Dd((x0 + x1) / 2, y0 + r * std::fabs(map.sx / map.sy));
                circle->Radius = static_cast<float>(r);
                break;
            }
            case VectorElementType::Ellipse: {
                auto ellipse = std::static_pointer_cast<VectorEllipse>(element);
                double x0, x1, y0, y1;
                Span(ellipse->Center.x - ellipse->RadiusX, ellipse->Center.x + ellipse->RadiusX, true, x0, x1);
                Span(ellipse->Center.y - ellipse->RadiusY, ellipse->Center.y + ellipse->RadiusY, false, y0, y1);
                ellipse->Center = Point2Dd((x0 + x1) / 2, (y0 + y1) / 2);
                ellipse->RadiusX = static_cast<float>((x1 - x0) / 2);
                ellipse->RadiusY = static_cast<float>((y1 - y0) / 2);
                break;
            }
            case VectorElementType::Line: {
                auto line = std::static_pointer_cast<VectorLine>(element);
                line->Start = P(line->Start);
                line->End = P(line->End);
                break;
            }
            case VectorElementType::Polyline:
                for (auto& pt : std::static_pointer_cast<VectorPolyline>(element)->Points) pt = P(pt);
                break;
            case VectorElementType::Polygon:
                for (auto& pt : std::static_pointer_cast<VectorPolygon>(element)->Points) pt = P(pt);
                break;
            case VectorElementType::Path: {
                auto subPixel = [&](std::initializer_list<Point2Dd> points) {
                    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
                    for (const auto& pt : points) {
                        const double x = map.sx * pt.x, y = map.sy * pt.y;
                        x0 = std::min(x0, x); x1 = std::max(x1, x);
                        y0 = std::min(y0, y); y1 = std::max(y1, y);
                    }
                    return x1 - x0 < pixel && y1 - y0 < pixel;
                };
                SnapPath(std::static_pointer_cast<VectorPath>(element)->Path, P, subPixel);
                break;
            }
            default:
                break;
        }
        ++result.aligned;
    }
} // namespace

PixelSnapResult SnapToPixels(const std::vector<ElementPtr>& elements, double pixel, const Point2Dd& origin) {
    PixelSnapResult result;
    if (!(pixel > 0)) return result;
    for (const auto& element : elements) SnapElementToPixels(element, pixel, origin, result);
    return result;
}

} // namespace VectorEdit
} // namespace UltraCanvas

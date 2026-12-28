// Apps/ArtCreator/ArtCreatorScriptRecorder.cpp
// What is done to the drawing, as an UltraScript: see ArtCreatorScriptRecorder.h.
//
// Comparison says how a page got from one state to another. It works on a
// copy of the first: what a statement would do is done to the copy too, so
// each further statement starts from where the script would be, and what is
// still different at the end is what could not be said.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "ArtCreatorScriptRecorder.h"
#include "ArtCreatorLineGallery.h"
#include "ArtCreatorScript.h"
#include "ArtCreatorWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <unordered_map>

namespace UltraCanvas {

using namespace VectorStorage;
using namespace VectorEdit;

namespace {

using Recorder = UltraScriptRecorder;
using Step = UltraScriptRecorder::Step;

constexpr double kDegreesPerRadian = 57.29577951308232;
// Lengths are written with four digits behind the point; what is closer than
// this is the same place.
constexpr double kSamePlace = 1e-4;
// So many shapes are put in order one by one; for more it is not said.
constexpr size_t kMostReordered = 60;
// The notes on what was done before the recording and undone in it: Undo gets
// there only once the recording's own steps are undone.
const char* const kEarlier = "earlier";

std::string N(double v) { return Recorder::Number(v, 4); }
std::string YesNo(bool v) { return v ? "true" : "false"; }
std::string At(double x, double y) { return "point(" + N(x) + ", " + N(y) + ")"; }
bool Near(double a, double b, double by = kSamePlace) { return std::fabs(a - b) <= by; }

// ===========================================================================
// THE SAME?
// ===========================================================================
// Untouched parts of two snapshots are exact copies, so these compare
// exactly; where a statement's result is checked, numbers are compared with
// Near instead.

bool Same(const Point2Dd& a, const Point2Dd& b) { return a.x == b.x && a.y == b.y; }
bool Same(const Rect2Dd& a, const Rect2Dd& b) { return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height; }
bool Same(const Color& a, const Color& b) { return a == b; }
bool Same(double a, double b) { return a == b; }
bool Same(const std::string& a, const std::string& b) { return a == b; }
bool Same(const FractalParameters& a, const FractalParameters& b) { return a == b; }
bool Same(const Matrix3x3& a, const Matrix3x3& b) {
    for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) if (a.m[r][c] != b.m[r][c]) return false;
    return true;
}
bool Same(const GradientStop& a, const GradientStop& b) { return a.position == b.position && a.color == b.color; }
bool Same(const TransparencyStop& a, const TransparencyStop& b) { return a.Position == b.Position && a.Level == b.Level; }
bool Same(const WidthSample& a, const WidthSample& b) { return a.T == b.T && a.Factor == b.Factor; }
bool Same(const PathCommand& a, const PathCommand& b) { return a.Type == b.Type && a.Relative == b.Relative && a.Parameters == b.Parameters; }
bool Same(const MeshPatch& a, const MeshPatch& b) {
    return std::equal(a.Corners.begin(), a.Corners.end(), b.Corners.begin(), [](const Point2Dd& p, const Point2Dd& q) { return Same(p, q); }) &&
           std::equal(a.ControlPoints.begin(), a.ControlPoints.end(), b.ControlPoints.begin(), [](const Point2Dd& p, const Point2Dd& q) { return Same(p, q); }) &&
           a.Colors == b.Colors;
}
bool Same(const PatternData& a, const PatternData& b);
bool Same(const StrokeData& a, const StrokeData& b);
bool Same(const TransparencyData& a, const TransparencyData& b);
bool Same(const ShadowEffect& a, const ShadowEffect& b);
bool Same(const FeatherEffect& a, const FeatherEffect& b);
bool Same(const ContourEffect& a, const ContourEffect& b);
bool Same(const BevelEffect& a, const BevelEffect& b);
template <class T> bool Same(const std::vector<T>& a, const std::vector<T>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const T& x, const T& y) { return Same(x, y); });
}
template <class T> bool Same(const std::optional<T>& a, const std::optional<T>& b) {
    return a.has_value() == b.has_value() && (!a || Same(*a, *b));
}
bool Same(const PathData& a, const PathData& b) { return Same(a.commands, b.commands); }

bool SameWhole(const VectorElement& a, const VectorElement& b);

bool Same(const GradientData& a, const GradientData& b) {
    if (a.index() != b.index()) return false;
    if (const auto* x = std::get_if<LinearGradientData>(&a)) {
        const auto& y = std::get<LinearGradientData>(b);
        return Same(x->Start, y.Start) && Same(x->End, y.End) && Same(x->Stops, y.Stops) && x->Units == y.Units && x->SpreadMethod == y.SpreadMethod && Same(x->Transform, y.Transform);
    }
    if (const auto* x = std::get_if<RadialGradientData>(&a)) {
        const auto& y = std::get<RadialGradientData>(b);
        return Same(x->Center, y.Center) && x->Radius == y.Radius && Same(x->FocalPoint, y.FocalPoint) && x->FocalRadius == y.FocalRadius &&
               Same(x->Stops, y.Stops) && x->Units == y.Units && x->SpreadMethod == y.SpreadMethod && Same(x->Transform, y.Transform);
    }
    if (const auto* x = std::get_if<ConicalGradientData>(&a)) {
        const auto& y = std::get<ConicalGradientData>(b);
        return Same(x->Center, y.Center) && x->StartAngle == y.StartAngle && x->EndAngle == y.EndAngle && Same(x->Stops, y.Stops) && x->Units == y.Units && Same(x->Transform, y.Transform);
    }
    const auto& x = std::get<MeshGradientData>(a);
    const auto& y = std::get<MeshGradientData>(b);
    return Same(x.Patches, y.Patches) && x.Units == y.Units && Same(x.Transform, y.Transform);
}

bool Same(const PatternData& a, const PatternData& b) {
    if (static_cast<bool>(a.Content) != static_cast<bool>(b.Content)) return false;
    return Same(a.ViewBox, b.ViewBox) && Same(a.PatternRect, b.PatternRect) && a.Units == b.Units && Same(a.Transform, b.Transform) &&
           Same(a.Fractal, b.Fractal) && Same(a.Diamond, b.Diamond) && a.Extend == b.Extend && (!a.Content || SameWhole(*a.Content, *b.Content));
}

bool IsNone(const std::optional<FillData>& fill) { return !fill || std::holds_alternative<std::monostate>(*fill); }

bool Same(const FillData& a, const FillData& b) {
    if (a.index() != b.index()) return false;
    if (const auto* x = std::get_if<Color>(&a)) return *x == std::get<Color>(b);
    if (const auto* x = std::get_if<GradientData>(&a)) return Same(*x, std::get<GradientData>(b));
    if (const auto* x = std::get_if<PatternData>(&a)) return Same(*x, std::get<PatternData>(b));
    if (const auto* x = std::get_if<std::string>(&a)) return *x == std::get<std::string>(b);
    return true;
}
bool SameFill(const std::optional<FillData>& a, const std::optional<FillData>& b) {
    return IsNone(a) || IsNone(b) ? IsNone(a) == IsNone(b) : Same(*a, *b);
}

bool Same(const ArrowheadData& a, const ArrowheadData& b) { return a.Kind == b.Kind && (!a.IsSet() || a.Scale == b.Scale); }

bool Same(const StrokeData& a, const StrokeData& b) {
    if (a.HasBrush() != b.HasBrush()) return false;
    if (a.HasBrush() && (a.Brush->Spacing != b.Brush->Spacing || a.Brush->Scale != b.Brush->Scale || a.Brush->Rotate != b.Brush->Rotate || !SameWhole(*a.Brush->Stamp, *b.Brush->Stamp))) return false;
    return Same(a.Fill, b.Fill) && a.Width == b.Width && a.LineCap == b.LineCap && a.LineJoin == b.LineJoin && a.MiterLimit == b.MiterLimit &&
           a.DashArray == b.DashArray && a.DashOffset == b.DashOffset && a.Opacity == b.Opacity && Same(a.StartArrow, b.StartArrow) &&
           Same(a.EndArrow, b.EndArrow) && Same(a.WidthProfile, b.WidthProfile);
}

bool Same(const TransparencyData& a, const TransparencyData& b) {
    return a.Shape == b.Shape && a.Level == b.Level && Same(a.Start, b.Start) && Same(a.End, b.End) && Same(a.Stops, b.Stops) && a.Mix == b.Mix && Same(a.Picture, b.Picture);
}

// What a style holds besides fill, line, opacity, transparency and visibility.
bool SameRest(const VectorStyle& a, const VectorStyle& b) {
    return a.FillOpacity == b.FillOpacity && a.StrokeOpacity == b.StrokeOpacity && a.Blend == b.Blend && a.ClipPath == b.ClipPath && a.Mask == b.Mask &&
           a.ClipRule == b.ClipRule && a.ShapeFillRule == b.ShapeFillRule && a.Filters == b.Filters && a.Display == b.Display;
}

bool Same(const ShadowEffect& a, const ShadowEffect& b) {
    return a.Kind == b.Kind && Same(a.Offset, b.Offset) && a.Blur == b.Blur && a.Colour == b.Colour && a.Darkness == b.Darkness && a.FloorSquash == b.FloorSquash && a.FloorShear == b.FloorShear;
}
bool Same(const FeatherEffect& a, const FeatherEffect& b) { return a.Radius == b.Radius; }
bool Same(const ContourEffect& a, const ContourEffect& b) {
    return a.Steps == b.Steps && a.Width == b.Width && a.Blend == b.Blend && a.Colour == b.Colour && a.InsetPath == b.InsetPath && a.ObjectBias == b.ObjectBias &&
           a.ObjectGain == b.ObjectGain && a.AttributeBias == b.AttributeBias && a.AttributeGain == b.AttributeGain;
}
bool Same(const BevelEffect& a, const BevelEffect& b) {
    return a.Kind == b.Kind && a.Indent == b.Indent && a.LightAngle == b.LightAngle && a.Tilt == b.Tilt && a.Contrast == b.Contrast && a.Outer == b.Outer;
}

// Two texts' styles: `size` and spacings as near as a script writes them.
bool Same(const VectorTextStyle& a, const VectorTextStyle& b) {
    return a.FontFamily == b.FontFamily && Near(a.FontSize, b.FontSize) && a.Weight == b.Weight && a.Slant == b.Slant && a.Anchor == b.Anchor &&
           Near(a.LetterSpacing, b.LetterSpacing) && Near(a.LineHeight, b.LineHeight) && a.Underline == b.Underline && a.StrikeThrough == b.StrikeThrough && a.FillColor == b.FillColor;
}
bool SameWords(const VectorText& a, const VectorText& b) {
    if (!Same(a.BaseStyle, b.BaseStyle) || !Near(a.Position.x, b.Position.x) || !Near(a.Position.y, b.Position.y) || a.Spans.size() != b.Spans.size()) return false;
    for (size_t i = 0; i < a.Spans.size(); ++i) {
        const auto& x = a.Spans[i];
        const auto& y = b.Spans[i];
        if (x.Text != y.Text || !Same(x.Style, y.Style) || x.Position.has_value() != y.Position.has_value()) return false;
        if (x.Position && (!Near(x.Position->x, y.Position->x, 0.01) || !Near(x.Position->y, y.Position->y, 0.01))) return false;
    }
    return true;
}

// The shape itself, whatever its look and place; of a group not its children.
bool SameShape(const VectorElement& a, const VectorElement& b) {
    if (a.Type != b.Type) return false;
    if (const auto* x = dynamic_cast<const VectorRect*>(&a)) {
        const auto& y = static_cast<const VectorRect&>(b);
        return Same(x->Bounds, y.Bounds) && x->RadiusX == y.RadiusX && x->RadiusY == y.RadiusY;
    }
    if (const auto* x = dynamic_cast<const VectorCircle*>(&a)) { const auto& y = static_cast<const VectorCircle&>(b); return Same(x->Center, y.Center) && x->Radius == y.Radius; }
    if (const auto* x = dynamic_cast<const VectorEllipse*>(&a)) { const auto& y = static_cast<const VectorEllipse&>(b); return Same(x->Center, y.Center) && x->RadiusX == y.RadiusX && x->RadiusY == y.RadiusY; }
    if (const auto* x = dynamic_cast<const VectorLine*>(&a)) { const auto& y = static_cast<const VectorLine&>(b); return Same(x->Start, y.Start) && Same(x->End, y.End); }
    if (const auto* x = dynamic_cast<const VectorPolyline*>(&a)) return Same(x->Points, static_cast<const VectorPolyline&>(b).Points);
    if (const auto* x = dynamic_cast<const VectorPolygon*>(&a)) return Same(x->Points, static_cast<const VectorPolygon&>(b).Points);
    if (const auto* x = dynamic_cast<const VectorPath*>(&a)) return Same(x->Path, static_cast<const VectorPath&>(b).Path);
    if (const auto* x = dynamic_cast<const VectorText*>(&a)) return SameWords(*x, static_cast<const VectorText&>(b));
    if (const auto* x = dynamic_cast<const VectorImage*>(&a)) {
        const auto& y = static_cast<const VectorImage&>(b);
        return Same(x->Bounds, y.Bounds) && x->Source == y.Source && x->MimeType == y.MimeType && x->EmbeddedData == y.EmbeddedData;
    }
    if (const auto* x = dynamic_cast<const VectorClipView*>(&a)) return x->Keyholes == static_cast<const VectorClipView&>(b).Keyholes;
    if (const auto* x = dynamic_cast<const VectorBlend*>(&a)) {
        const auto& y = static_cast<const VectorBlend&>(b);
        return x->Steps == y.Steps && x->ColourEffect == y.ColourEffect && x->OneToOne == y.OneToOne && x->Tangential == y.Tangential && x->ObjectBias == y.ObjectBias &&
               x->ObjectGain == y.ObjectGain && x->AttributeBias == y.AttributeBias && x->AttributeGain == y.AttributeGain;
    }
    if (const auto* x = dynamic_cast<const VectorMould*>(&a)) {
        const auto& y = static_cast<const VectorMould&>(b);
        return x->Kind == y.Kind && Same(x->Shape, y.Shape) && Same(x->SourceBounds, y.SourceBounds);
    }
    if (const auto* x = dynamic_cast<const VectorTextPath*>(&a)) {
        const auto& y = static_cast<const VectorTextPath&>(b);
        return x->Data.PathReference == y.Data.PathReference && x->Data.StartOffset == y.Data.StartOffset && x->Data.Spans.size() == y.Data.Spans.size() &&
               std::equal(x->Data.Spans.begin(), x->Data.Spans.end(), y.Data.Spans.begin(), [](const TextSpanData& p, const TextSpanData& q) { return p.Text == q.Text && Same(p.Style, q.Style); });
    }
    if (const auto* x = dynamic_cast<const VectorUse*>(&a)) { const auto& y = static_cast<const VectorUse&>(b); return x->Reference == y.Reference && Same(x->Position, y.Position); }
    return true;
}

// The same but for the Id and where it is; with everything in it, for a group.
bool SameButPlace(const VectorElement& a, const VectorElement& b) {
    if (!SameShape(a, b) || !SameFill(a.Style.Fill, b.Style.Fill) || !Same(a.Style.Stroke, b.Style.Stroke) || a.Style.Opacity != b.Style.Opacity ||
        !Same(a.Style.Transparency, b.Style.Transparency) || a.Style.Visible != b.Style.Visible || !SameRest(a.Style, b.Style) || !Same(a.Effects.Shadow, b.Effects.Shadow) ||
        !Same(a.Effects.Feather, b.Effects.Feather) || !Same(a.Effects.Contour, b.Effects.Contour) || !Same(a.Effects.Bevel, b.Effects.Bevel)) return false;
    const auto* g = dynamic_cast<const VectorGroup*>(&a);
    if (!g) return true;
    const auto& h = static_cast<const VectorGroup&>(b);
    return g->Children.size() == h.Children.size() && std::equal(g->Children.begin(), g->Children.end(), h.Children.begin(), [](const ElementPtr& x, const ElementPtr& y) {
        return static_cast<bool>(x) == static_cast<bool>(y) && (!x || SameWhole(*x, *y));
    });
}
bool SameWhole(const VectorElement& a, const VectorElement& b) { return Same(a.Transform, b.Transform) && SameButPlace(a, b); }

// ===========================================================================
// WHAT CHANGED ON A PAGE
// ===========================================================================

class Comparison {
public:
    Comparison(const std::string& pageKey, std::shared_ptr<const VectorDocument> before, std::shared_ptr<const VectorDocument> after, const std::string& label)
        : step(label), page(pageKey), to(std::move(after)), work(before->Clone()) {}

    Step step;
    std::set<std::string> objects;      // it was done to: changed, deleted, put in a group
    bool onlyEdits = true;              // nothing made, deleted, grouped or put in another order

    void Run() {
        for (const auto& l : work->Layers) if (l) Collect(*l, now);
        for (const auto& l : to->Layers) if (l) Collect(*l, then);
        if (doubled) missed = true;
        else {
            Page();
            Layers();
            for (const auto& l : std::vector<std::shared_ptr<VectorLayer>>(work->Layers)) if (l) Removed(*l);
            Delete();
            for (const auto& l : to->Layers) if (l) Made(*l);
            for (const auto& l : to->Layers) if (l) Placed(*l);
            for (const auto& l : to->Layers) if (l) Ordered(*l);
            CountMoved();
            for (const auto& l : to->Layers) if (l) Looks(*l, false);
            for (auto& e : edits) step.Edit(std::move(e.keys), std::move(e.lines));
        }
        if (missed) step.Note(TrF("Not recorded: {0}", step.label));
    }

private:
    using Elements = std::unordered_map<std::string, ElementPtr>;

    std::string page;
    std::shared_ptr<const VectorDocument> to;
    std::shared_ptr<VectorDocument> work;
    Elements now, then;                 // of `work` and `to`, layers left out
    std::set<std::string> foreign;      // in the drawing in a way no script can say
    std::vector<ElementPtr> gone;
    bool missed = false;
    bool doubled = false;               // an Id twice: nothing can be told apart
    size_t moved = 0;                   // how many shapes went somewhere else

    struct Said { std::vector<std::string> lines; Recorder::Keys keys; };
    std::vector<Said> edits;

    std::string Key(const std::string& id) const { return page + "/" + id; }

    void Collect(const VectorGroup& g, Elements& into) {
        for (const auto& c : g.Children) {
            if (!c) continue;
            if (!into.emplace(c->Id, c).second) doubled = true;
            if (const auto* inner = dynamic_cast<const VectorGroup*>(c.get())) Collect(*inner, into);
        }
    }

    std::shared_ptr<VectorLayer> WorkLayer(const std::string& id) const {
        for (const auto& l : work->Layers) if (l && l->Id == id) return l;
        return nullptr;
    }

    // ----- the page and its layers -----
    void Page() {
        if (to->Size.width != work->Size.width || to->Size.height != work->Size.height) missed = true;     // Document Setup
    }

    void Layers() {
        for (const auto& l : to->Layers) {
            if (!l || WorkLayer(l->Id)) continue;
            step.Make(Key(l->Id), "layer", "document.newLayer(" + Recorder::Text(l->Name) + ")");
            step.Leave("document.activeLayer", Recorder::Object(Key(l->Id)), page);
            onlyEdits = false;
            const auto made = work->AddLayer(l->Name);
            made->Id = l->Id;
        }
        for (size_t i = work->Layers.size(); i-- > 0; ) {
            const auto& l = work->Layers[i];
            if (std::any_of(to->Layers.begin(), to->Layers.end(), [&l](const auto& t) { return t && l && t->Id == l->Id; })) continue;
            missed = true;
            if (l) Forget(*l);
            work->Layers.erase(work->Layers.begin() + static_cast<std::ptrdiff_t>(i));
        }
        for (size_t i = 0; i < to->Layers.size() && i < work->Layers.size(); ++i)
            if (to->Layers[i] && work->Layers[i] && to->Layers[i]->Id != work->Layers[i]->Id) missed = true;
        for (const auto& l : to->Layers) {
            const auto w = l ? WorkLayer(l->Id) : nullptr;
            if (!w) continue;
            std::vector<std::string> lines;
            if (w->Name != l->Name) lines.push_back(".name = " + Recorder::Text(l->Name));
            if (w->Visible != l->Visible) lines.push_back(".visible = " + YesNo(l->Visible));
            if (w->Locked != l->Locked) lines.push_back(".locked = " + YesNo(l->Locked));
            if (w->Opacity != l->Opacity || w->LayerBlendMode != l->LayerBlendMode) missed = true;
            if (lines.empty()) continue;
            objects.insert(Key(l->Id));
            step.Edit({ Key(l->Id) }, std::move(lines));
        }
    }

    void Forget(const VectorGroup& g) {
        for (const auto& c : g.Children) {
            if (!c) continue;
            now.erase(c->Id);
            if (const auto* inner = dynamic_cast<const VectorGroup*>(c.get())) Forget(*inner);
        }
    }

    // ----- what is gone -----
    bool Survives(const VectorElement& e) const {
        if (then.count(e.Id)) return true;
        const auto* g = dynamic_cast<const VectorGroup*>(&e);
        return g && std::any_of(g->Children.begin(), g->Children.end(), [this](const ElementPtr& c) { return c && Survives(*c); });
    }

    void Removed(VectorGroup& container) {
        for (const auto& e : std::vector<ElementPtr>(container.Children)) {
            if (!e) continue;
            auto* group = dynamic_cast<VectorGroup*>(e.get());
            if (then.count(e->Id)) { if (group) Removed(*group); continue; }
            if (!Survives(*e)) { gone.push_back(e); continue; }
            // Its shapes are still there: taken apart.
            step.Edit({ Key(e->Id) }, { ".ungroup()" });
            onlyEdits = false;
            now.erase(e->Id);
            UngroupElements({ e });
            Removed(container);
            return;
        }
    }

    void Delete() {
        if (gone.empty()) return;
        Recorder::Keys keys;
        for (const auto& e : gone) {
            keys.push_back(Key(e->Id));
            objects.insert(keys.back());
            now.erase(e->Id);
            if (const auto* g = dynamic_cast<const VectorGroup*>(e.get())) Forget(*g);
        }
        step.Edit(std::move(keys), { ".delete()" });
        onlyEdits = false;
        DeleteElements(gone);
    }

    // ----- what is new -----
    void Made(const VectorGroup& container) {
        for (const auto& e : container.Children) {
            if (!e) continue;
            if (!now.count(e->Id)) { onlyEdits = false; Make(e); }
            if (const auto* g = dynamic_cast<const VectorGroup*>(e.get()); g && !foreign.count(e->Id)) Made(*g);
        }
    }

    void Make(const ElementPtr& e) {
        if (Copied(e) || Grouped(e) || Drawn(e)) return;
        // No statement makes one: it is there in the copy, so that the rest
        // of the page compares as it should.
        missed = true;
        const auto parent = ParentOf(e);
        const auto it = parent ? now.find(parent->Id) : now.end();
        std::shared_ptr<VectorGroup> into = it != now.end() ? std::dynamic_pointer_cast<VectorGroup>(it->second) : parent ? WorkLayer(parent->Id) : nullptr;
        if (!into) return;
        const auto copy = e->Clone();
        into->AddChild(copy);
        Adopt(copy, *e);
        MarkForeign(*e);
    }

    void MarkForeign(const VectorElement& e) {
        foreign.insert(e.Id);
        if (const auto* g = dynamic_cast<const VectorGroup*>(&e)) for (const auto& c : g->Children) if (c) MarkForeign(*c);
    }

    // The copy under the Ids of the drawing's own, and its children as its.
    void Adopt(const ElementPtr& copy, const VectorElement& e) {
        copy->Id = e.Id;
        now[e.Id] = copy;
        auto* g = dynamic_cast<VectorGroup*>(copy.get());
        const auto* h = dynamic_cast<const VectorGroup*>(&e);
        if (!g || !h) return;
        for (size_t i = 0; i < g->Children.size() && i < h->Children.size(); ++i) {
            if (!g->Children[i] || !h->Children[i]) continue;
            g->Children[i]->Parent = std::static_pointer_cast<VectorGroup>(copy);
            Adopt(g->Children[i], *h->Children[i]);
        }
    }

    // How a script reaches the shapes inside one it has just made.
    void NameInside(const VectorElement& e) {
        const auto* g = dynamic_cast<const VectorGroup*>(&e);
        if (!g) return;
        for (size_t i = 0; i < g->Children.size(); ++i) {
            const auto& c = g->Children[i];
            if (!c) continue;
            step.Name(Key(c->Id), ArtScriptWords::KindOf(*c), Recorder::Object(Key(e.Id)) + ".shapes[" + std::to_string(i) + "]");
            NameInside(*c);
        }
    }

    // A copy of something that was there: pasted, duplicated.
    bool Copied(const ElementPtr& e) {
        const Matrix3x3 place = ParentToDocument(e) * e->Transform.value_or(Matrix3x3::Identity());
        const auto shift = [&](const VectorElement& source) -> std::optional<Point2Dd> {
            const auto it = now.find(source.Id);
            if (it == now.end() || foreign.count(source.Id)) return std::nullopt;
            const Matrix3x3 from = ParentToDocument(it->second) * it->second->Transform.value_or(Matrix3x3::Identity());
            if (std::fabs(from.Determinant()) < 1e-12) return std::nullopt;
            const Matrix3x3 m = place * from.Inverse();
            if (!Near(m.m[0][0], 1, 1e-7) || !Near(m.m[1][1], 1, 1e-7) || !Near(m.m[0][1], 0, 1e-7) || !Near(m.m[1][0], 0, 1e-7)) return std::nullopt;
            return Point2Dd(m.m[0][2], m.m[1][2]);
        };
        ElementPtr source;
        std::optional<Point2Dd> by;
        const auto parent = ParentOf(e);
        const int index = IndexInParent(e);
        const auto tryThis = [&](const ElementPtr& s) {
            if (source || !s || s == e || s->Type != e->Type || !now.count(s->Id) || !SameButPlace(*s, *e)) return;
            by = shift(*s);
            if (by) source = now[s->Id];
        };
        // The one below it first: that is where a duplicate comes from.
        if (parent && index > 0) tryThis(parent->Children[static_cast<size_t>(index) - 1]);
        for (const auto& l : to->Layers) if (l && !source) for (const auto& s : l->Children) tryThis(s);
        if (!source) return false;
        const std::string offset = Near(by->x, 0) && Near(by->y, 0) ? std::string() : N(by->x) + ", " + N(by->y);
        step.Make(Key(e->Id), ArtScriptWords::KindOf(*e), Recorder::Object(Key(source->Id)) + ".duplicate(" + offset + ")");
        const auto copies = DuplicateElements({ source }, by->x, by->y);
        if (copies.empty()) return true;
        Adopt(copies.front(), *e);
        NameInside(*e);
        return true;
    }

    // Shapes made one group.
    bool Grouped(const ElementPtr& e) {
        if (e->Type != VectorElementType::Group) return false;
        const auto* g = dynamic_cast<const VectorGroup*>(e.get());
        if (!g || g->Children.empty()) return false;
        Recorder::Keys keys;
        std::vector<ElementPtr> members;
        for (const auto& c : g->Children) {
            if (!c) return false;
            if (!now.count(c->Id)) Make(c);
            if (foreign.count(c->Id) || !now.count(c->Id)) return false;
            keys.push_back(Key(c->Id));
            objects.insert(keys.back());
            members.push_back(now[c->Id]);
        }
        step.Make(Key(e->Id), "group", "document.group(" + Recorder::Objects(keys, true) + ")");
        const auto made = GroupElements(members);
        if (!made) return false;
        made->Id = e->Id;
        now[e->Id] = made;
        return true;
    }

    static std::string Corners(const std::vector<Point2Dd>& points) {
        std::string list;
        for (const auto& p : points) list += (list.empty() ? "[" : ", [") + N(p.x) + ", " + N(p.y) + "]";
        return "[" + list + "]";
    }

    // A shape drawn: made plain, as a script makes it, on its layer. What
    // else there is to it - its colours, a turn - is a change like any other.
    bool Drawn(const ElementPtr& e) {
        std::string say;
        std::shared_ptr<VectorText> text;
        if (const auto* r = dynamic_cast<const VectorRect*>(e.get())) {
            if (r->Bounds.width <= 0 || r->Bounds.height <= 0 || r->RadiusX != r->RadiusY) return false;
            say = "rectangle(" + N(r->Bounds.x) + ", " + N(r->Bounds.y) + ", " + N(r->Bounds.width) + ", " + N(r->Bounds.height) + (r->RadiusX > 0 ? ", " + N(r->RadiusX) : std::string()) + ")";
        } else if (const auto* c = dynamic_cast<const VectorEllipse*>(e.get())) {
            if (c->RadiusX <= 0 || c->RadiusY <= 0) return false;
            say = c->RadiusX == c->RadiusY ? "circle(" + N(c->Center.x) + ", " + N(c->Center.y) + ", " + N(c->RadiusX) + ")"
                                           : "ellipse(" + N(c->Center.x) + ", " + N(c->Center.y) + ", " + N(c->RadiusX) + ", " + N(c->RadiusY) + ")";
        } else if (const auto* o = dynamic_cast<const VectorCircle*>(e.get())) {
            if (o->Radius <= 0) return false;
            say = "circle(" + N(o->Center.x) + ", " + N(o->Center.y) + ", " + N(o->Radius) + ")";
        } else if (const auto* l = dynamic_cast<const VectorLine*>(e.get())) {
            say = "line(" + N(l->Start.x) + ", " + N(l->Start.y) + ", " + N(l->End.x) + ", " + N(l->End.y) + ")";
        } else if (const auto* s = dynamic_cast<const VectorPolyline*>(e.get())) {
            if (s->Points.size() < 2) return false;
            say = "polyline(" + Corners(s->Points) + ")";
        } else if (const auto* g = dynamic_cast<const VectorPolygon*>(e.get())) {
            if (g->Points.size() < 3) return false;
            say = "polygon(" + Corners(g->Points) + ")";
        } else if (const auto* p = dynamic_cast<const VectorPath*>(e.get())) {
            const auto data = DataFor(p->Path);
            if (!data) return false;
            say = "path(" + Recorder::Text(*data) + ")";
        } else if (e->Type == VectorElementType::Text) {
            const auto& t = static_cast<const VectorText&>(*e);
            const std::string words = ArtScriptWords::TextOf(t);
            if (words.empty() || t.BaseStyle.FontSize < 0.1f) return false;
            say = "text(" + Recorder::Text(words) + ", " + N(t.Position.x) + ", " + N(t.Position.y) + ", " + N(t.BaseStyle.FontSize) + ")";
            text = std::static_pointer_cast<VectorText>(t.Clone());
            const ArtToolOptions plain;
            text->BaseStyle = VectorTextStyle();
            text->BaseStyle.FontFamily = plain.textFont;
            text->BaseStyle.FontSize = t.BaseStyle.FontSize;
            ArtScriptWords::SetText(*text, words);
        } else {
            return false;
        }
        const auto on = LayerOf(e);
        const auto layer = on ? WorkLayer(on->Id) : nullptr;
        if (!layer) return false;
        step.Need("document.activeLayer", Recorder::Object(Key(layer->Id)), page);
        step.Need("document.plainStyle", "true");
        step.Make(Key(e->Id), ArtScriptWords::KindOf(*e), "document." + say);
        const ElementPtr made = text ? std::static_pointer_cast<VectorElement>(text) : e->Clone();
        made->Style = VectorStyle();
        if (text) made->Style.Fill = Color(0, 0, 0, 255);
        else made->Style.Stroke = ArtScriptWords::PlainLine();
        made->Transform.reset();
        made->Effects = VectorEffects();
        made->Id = e->Id;
        layer->AddChild(made);
        now[e->Id] = made;
        return true;
    }

    // Path data a script reads as this very path; nothing when it cannot.
    static std::optional<std::string> DataFor(const PathData& path) {
        if (path.commands.size() < 2) return std::nullopt;
        std::string data = ArtScriptWords::DataOf(path);
        if (!Same(ParsePathString(data).commands, path.commands)) return std::nullopt;
        return data;
    }

    // ----- layers and order -----
    void Placed(const VectorGroup& container) {
        for (const auto& e : container.Children) {
            if (!e) continue;
            const auto it = now.find(e->Id);
            if (it == now.end()) { missed = true; continue; }
            const auto parent = ParentOf(it->second);
            if (!parent || parent->Id != container.Id) {
                onlyEdits = false;
                const auto layer = WorkLayer(container.Id);
                if (layer) {
                    step.Edit({ Key(e->Id) }, { ".moveToLayer(" + Recorder::Object(Key(layer->Id)) + ")" });
                    ReparentElement(it->second, layer, -1);
                } else {
                    missed = true;
                    const auto group = now.find(container.Id);
                    if (group != now.end()) ReparentElement(it->second, std::dynamic_pointer_cast<VectorGroup>(group->second), -1);
                }
            }
            if (const auto* g = dynamic_cast<const VectorGroup*>(e.get())) Placed(*g);
        }
    }

    void Ordered(const VectorGroup& container) {
        for (const auto& e : container.Children) if (const auto* g = dynamic_cast<const VectorGroup*>(e.get())) Ordered(*g);
        const auto layer = WorkLayer(container.Id);
        const auto it = now.find(container.Id);
        VectorGroup* here = layer ? layer.get() : it != now.end() ? dynamic_cast<VectorGroup*>(it->second.get()) : nullptr;
        if (!here) return;
        std::vector<std::string> is, wanted;
        for (const auto& c : here->Children) if (c) is.push_back(c->Id);
        for (const auto& c : container.Children) if (c) wanted.push_back(c->Id);
        if (is == wanted) return;
        if (!std::is_permutation(is.begin(), is.end(), wanted.begin(), wanted.end())) { missed = true; return; }
        onlyEdits = false;
        size_t first = 0, last = is.size() - 1;
        while (is[first] == wanted[first]) ++first;
        while (is[last] == wanted[last]) --last;
        // One shape gone one step or all the way, if that is all.
        for (const std::string& id : { is[first], is[last] }) {
            const size_t from = static_cast<size_t>(std::find(is.begin(), is.end(), id) - is.begin());
            const auto moved = [&](size_t place) {
                std::vector<std::string> list = is;
                list.erase(list.begin() + static_cast<std::ptrdiff_t>(from));
                list.insert(list.begin() + static_cast<std::ptrdiff_t>(place), id);
                return list == wanted;
            };
            const char* how = moved(is.size() - 1) ? ".toFront()" : moved(0) ? ".toBack()"
                            : from + 1 < is.size() && moved(from + 1) ? ".forward()" : from > 0 && moved(from - 1) ? ".backward()" : nullptr;
            if (!how) continue;
            step.Edit({ Key(id) }, { how });
            return;
        }
        // Otherwise those that lie on top of all that keep their order, one
        // on top of the other - or those below them, one under the other.
        size_t below = 0, above = 0;
        for (size_t i = 0; i < is.size() && below < wanted.size(); ++i) if (is[i] == wanted[below]) ++below;
        for (size_t i = is.size(); i-- > 0 && above < wanted.size(); ) if (is[i] == wanted[wanted.size() - 1 - above]) ++above;
        const size_t up = wanted.size() - below, down = wanted.size() - above;
        if (std::min(up, down) > kMostReordered) { missed = true; return; }
        if (up <= down) for (size_t i = below; i < wanted.size(); ++i) step.Edit({ Key(wanted[i]) }, { ".toFront()" });
        else for (size_t i = down; i-- > 0; ) step.Edit({ Key(wanted[i]) }, { ".toBack()" });
    }

    // ----- looks and places -----
    void CountMoved() {
        for (const auto& [id, e] : then) {
            const auto it = now.find(id);
            if (it != now.end() && !SamePlace(it->second->Transform, e->Transform)) ++moved;
        }
    }

    static bool SamePlace(const std::optional<Matrix3x3>& a, const std::optional<Matrix3x3>& b) {
        const Matrix3x3 x = a.value_or(Matrix3x3::Identity()), y = b.value_or(Matrix3x3::Identity());
        for (int r = 0; r < 2; ++r) if (!Near(x.m[r][0], y.m[r][0], 1e-9) || !Near(x.m[r][1], y.m[r][1], 1e-9) || !Near(x.m[r][2], y.m[r][2], 1e-7)) return false;
        return true;
    }

    // `inChanged`: something it is in was changed by this step; the order of
    // the statements then matters.
    void Looks(const VectorGroup& container, bool inChanged) {
        for (const auto& e : container.Children) {
            if (!e || foreign.count(e->Id)) continue;
            const auto it = now.find(e->Id);
            if (it == now.end()) continue;
            std::vector<std::string> lines = LinesFor(it->second, *e);
            const bool changed = !lines.empty();
            if (changed) {
                const std::string key = Key(e->Id);
                objects.insert(key);
                const auto same = inChanged ? edits.end() : std::find_if(edits.begin(), edits.end(), [&lines](const Said& s) { return s.lines == lines; });
                if (same != edits.end()) same->keys.push_back(key);
                else edits.push_back({ std::move(lines), { key } });
            }
            if (const auto* g = dynamic_cast<const VectorGroup*>(e.get())) Looks(*g, inChanged || changed);
        }
    }

    std::vector<std::string> LinesFor(ElementPtr& w, const VectorElement& a) {
        std::vector<std::string> lines;
        if (w->Type != a.Type) {
            const bool circles = a.Type == VectorElementType::Circle && w->Type == VectorElementType::Ellipse;
            if (a.Type != VectorElementType::Path || !OutlineOf(*w)) { if (!circles) missed = true; return lines; }
            lines.push_back(".convertToPath()");
            onlyEdits = false;
            if (auto path = ConvertToPath(w)) w = path;
        }
        if (!SameShape(*w, a)) ShapeLines(*w, a, lines);
        if (!IsGroupType(a.Type) && a.Type != VectorElementType::Image) {
            FillLines(*w, a, lines);
            LineLines(*w, a, lines);
        }
        if (w->Style.Opacity != a.Style.Opacity || (w->Style.Transparency && !a.Style.Transparency)) lines.push_back(".opacity = " + N(a.Style.Opacity));
        if (a.Style.Transparency && !Same(w->Style.Transparency, a.Style.Transparency)) missed = true;
        if (w->Style.Visible != a.Style.Visible) lines.push_back(".visible = " + YesNo(a.Style.Visible));
        if (!SameRest(w->Style, a.Style)) missed = true;
        EffectLines(*w, a, lines);
        PlaceLines(w, a, lines);
        return lines;
    }

    void FillLines(const VectorElement& w, const VectorElement& a, std::vector<std::string>& lines) {
        if (SameFill(w.Style.Fill, a.Style.Fill)) return;
        if (IsNone(a.Style.Fill)) { lines.push_back(".fill = null"); return; }
        if (const auto* c = std::get_if<Color>(&*a.Style.Fill)) {
            if (a.Type == VectorElementType::Line) return;      // nothing to be seen of it
            lines.push_back(".fill = " + Recorder::Colour(*c));
            return;
        }
        const auto gradient = GradientLine(a);
        if (gradient) lines.push_back(*gradient);
        else missed = true;
    }

    static std::string Colours(const std::vector<GradientStop>& stops) {
        bool even = true;
        for (size_t i = 0; i < stops.size(); ++i) even = even && Near(stops[i].position, static_cast<double>(i) / static_cast<double>(stops.size() - 1));
        std::string list;
        for (const auto& s : stops)
            list += (list.empty() ? "" : ", ") + (even ? Recorder::Colour(s.color) : "[" + N(s.position) + ", " + Recorder::Colour(s.color) + "]");
        return "[" + list + "]";
    }

    std::optional<std::string> GradientLine(const VectorElement& a) const {
        const auto* g = a.Style.Fill ? std::get_if<GradientData>(&*a.Style.Fill) : nullptr;
        if (!g) return std::nullopt;
        // A gradient measured in the shape's box: the same between points of
        // the page, unless it runs askew in a box that is not square.
        const Rect2Dd box = a.GetBoundingBox();
        const auto point = [&](const Point2Dd& p, GradientUnits units) {
            return units == GradientUnits::UserSpaceOnUse ? p : Point2Dd(box.x + p.x * box.width, box.y + p.y * box.height);
        };
        const auto say = [&](const char* how, const Point2Dd& from, const Point2Dd& to_, const std::vector<GradientStop>& stops) {
            const Point2Dd p = a.LocalToGlobal(from), q = a.LocalToGlobal(to_);
            return std::string(how) + At(p.x, p.y) + ", " + At(q.x, q.y) + ", " + Colours(stops) + ")";
        };
        if (const auto* l = std::get_if<LinearGradientData>(g)) {
            const bool askew = l->Units != GradientUnits::UserSpaceOnUse && l->Start.x != l->End.x && l->Start.y != l->End.y && !Near(box.width, box.height);
            if (l->Stops.size() < 2 || l->SpreadMethod != GradientSpreadMethod::Pad || l->Transform || askew) return std::nullopt;
            return say(".linearGradient(", point(l->Start, l->Units), point(l->End, l->Units), l->Stops);
        }
        if (const auto* r = std::get_if<RadialGradientData>(g)) {
            if (r->Stops.size() < 2 || r->SpreadMethod != GradientSpreadMethod::Pad || r->Transform || !Same(r->Center, r->FocalPoint) || r->FocalRadius != 0 ||
                (r->Units != GradientUnits::UserSpaceOnUse && !Near(box.width, box.height))) return std::nullopt;
            return say(".radialGradient(", point(r->Center, r->Units), point(Point2Dd(r->Center.x + r->Radius, r->Center.y), r->Units), r->Stops);
        }
        return std::nullopt;
    }

    void LineLines(const VectorElement& w, const VectorElement& a, std::vector<std::string>& lines) {
        if (Same(w.Style.Stroke, a.Style.Stroke)) return;
        if (!a.Style.Stroke) { lines.push_back(".line = null"); return; }
        const StrokeData& wanted = *a.Style.Stroke;
        // A line where there was none: a plain one to begin with.
        StrokeData line = w.Style.Stroke.value_or(ArtScriptWords::PlainLine());
        if (!w.Style.Stroke) step.Need("document.plainStyle", "true");
        const auto* colour = std::get_if<Color>(&wanted.Fill);
        if (!w.Style.Stroke || !Same(line.Fill, wanted.Fill)) {
            if (colour) lines.push_back(".line = " + Recorder::Colour(*colour));
            else missed = true;
        }
        if (line.Width != wanted.Width) {
            lines.push_back(".lineWidth = " + N(wanted.Width));
            ArtLineGallery::SetWidth(line, wanted.Width);
        }
        ArtLineGallery::LineStyle is, style;
        ArtLineGallery::Read(line, is);
        ArtLineGallery::Read(wanted, style);
        const auto part = [&](const char* name, int was, int wantedNow, const std::vector<std::string>& words) {
            if (was == wantedNow) return;
            if (wantedNow >= 0 && wantedNow < static_cast<int>(words.size())) lines.push_back(std::string(".") + name + " = " + Recorder::Text(words[static_cast<size_t>(wantedNow)]));
            else missed = true;
        };
        part("dash", is.dash, style.dash, ArtScriptWords::Dashes());
        part("startArrow", is.startArrow, style.startArrow, ArtScriptWords::Arrowheads());
        part("endArrow", is.endArrow, style.endArrow, ArtScriptWords::Arrowheads());
        const double size = is.startArrow == style.startArrow && is.endArrow == style.endArrow ? is.arrowScale : line.HasArrowheads() ? is.arrowScale : 1.0;
        if (wanted.HasArrowheads() && !Near(size, style.arrowScale)) lines.push_back(".arrowSize = " + N(style.arrowScale));
        part("lineProfile", is.profile, style.profile, ArtScriptWords::Profiles());
        part("brush", is.brush, style.brush, ArtScriptWords::Brushes());
        if (style.dash == ArtLineGallery::kOwnDashes && is.dash == ArtLineGallery::kOwnDashes &&
            !std::equal(line.DashArray.begin(), line.DashArray.end(), wanted.DashArray.begin(), wanted.DashArray.end(), [](double x, double y) { return Near(x, y); })) missed = true;
        const bool capByDash = is.dash != style.dash && style.dash > 0;
        if (wanted.LineJoin != line.LineJoin || (wanted.LineCap != line.LineCap && !capByDash) || wanted.MiterLimit != line.MiterLimit || wanted.Opacity != line.Opacity) missed = true;
    }

    void EffectLines(const VectorElement& w, const VectorElement& a, std::vector<std::string>& lines) {
        if (!Same(w.Effects.Feather, a.Effects.Feather)) lines.push_back(".feather = " + N(a.Effects.Feather ? a.Effects.Feather->Radius : 0.0));
        if (!Same(w.Effects.Shadow, a.Effects.Shadow)) {
            if (!a.Effects.Shadow) lines.push_back(".removeShadow()");
            else {
                const ShadowEffect& s = *a.Effects.Shadow;
                const ShadowEffect was = w.Effects.Shadow.value_or(ShadowEffect());
                std::string say = ".shadow(" + N(s.Offset.x) + ", " + N(s.Offset.y) + ", " + N(s.Blur) + ", " + N(s.Darkness);
                if (s.Colour != was.Colour || s.Kind != was.Kind) say += ", " + Recorder::Colour(s.Colour);
                if (s.Kind != was.Kind) say += ", " + Recorder::Text(ArtScriptWords::Shadows()[static_cast<size_t>(s.Kind)]);
                lines.push_back(say + ")");
                if (s.FloorSquash != was.FloorSquash || s.FloorShear != was.FloorShear) missed = true;
            }
        }
        if (!Same(w.Effects.Contour, a.Effects.Contour) || !Same(w.Effects.Bevel, a.Effects.Bevel)) missed = true;
    }

    void ShapeLines(const VectorElement& w, const VectorElement& a, std::vector<std::string>& lines) {
        if (const auto* r = dynamic_cast<const VectorRect*>(&a)) {
            const auto& was = static_cast<const VectorRect&>(w);
            if (!Same(was.Bounds, r->Bounds) || r->RadiusX != r->RadiusY) missed = true;
            else lines.push_back(".cornerRadius = " + N(r->RadiusX));
            return;
        }
        if (const auto* p = dynamic_cast<const VectorPath*>(&a)) {
            const auto data = DataFor(p->Path);
            if (data) lines.push_back(".data = " + Recorder::Text(*data));
            else missed = true;
            return;
        }
        if (a.Type != VectorElementType::Text) { missed = true; return; }
        const auto& text = static_cast<const VectorText&>(a);
        const auto trial = std::static_pointer_cast<VectorText>(static_cast<const VectorText&>(w).Clone());
        const VectorTextStyle is = trial->BaseStyle, wanted = text.BaseStyle;
        const auto set = [&](bool differs, const std::string& line, const std::function<void(VectorTextStyle&)>& change) {
            if (!differs) return;
            lines.push_back(line);
            ArtScriptWords::Restyle(*trial, change);
        };
        set(is.FontFamily != wanted.FontFamily, ".fontFamily = " + Recorder::Text(wanted.FontFamily), [&](VectorTextStyle& s) { s.FontFamily = wanted.FontFamily; });
        set(!Near(is.FontSize, wanted.FontSize), ".fontSize = " + N(wanted.FontSize), [&](VectorTextStyle& s) { s.FontSize = wanted.FontSize; });
        const bool bold = wanted.Weight == FontWeight::Bold, italic = wanted.Slant == FontSlant::Italic;
        set(is.Weight != wanted.Weight, ".bold = " + YesNo(bold), [&](VectorTextStyle& s) { s.Weight = bold ? FontWeight::Bold : FontWeight::Normal; });
        set(is.Slant != wanted.Slant, ".italic = " + YesNo(italic), [&](VectorTextStyle& s) { s.Slant = italic ? FontSlant::Italic : FontSlant::Normal; });
        set(is.Underline != wanted.Underline, ".underline = " + YesNo(wanted.Underline), [&](VectorTextStyle& s) { s.Underline = wanted.Underline; });
        set(is.Anchor != wanted.Anchor, ".align = " + Recorder::Text(ArtScriptWords::Alignments()[static_cast<size_t>(wanted.Anchor)]), [&](VectorTextStyle& s) { s.Anchor = wanted.Anchor; });
        set(!Near(is.LetterSpacing, wanted.LetterSpacing), ".letterSpacing = " + N(wanted.LetterSpacing), [&](VectorTextStyle& s) { s.LetterSpacing = wanted.LetterSpacing; });
        set(!Near(is.LineHeight, wanted.LineHeight), ".lineSpacing = " + N(wanted.LineHeight), [&](VectorTextStyle& s) { s.LineHeight = wanted.LineHeight; });
        const std::string words = ArtScriptWords::TextOf(text);
        if (words != ArtScriptWords::TextOf(*trial)) {
            lines.push_back(".text = " + Recorder::Text(words));
            ArtScriptWords::SetText(*trial, words);
        }
        // Words in a style of their own, a line through them.
        if (!SameWords(*trial, text)) missed = true;
    }

    // Where the shape went: moved, scaled, turned, slanted - in that many
    // statements as it takes, the last one a move.
    void PlaceLines(const ElementPtr& w, const VectorElement& a, std::vector<std::string>& lines) {
        if (SamePlace(w->Transform, a.Transform)) return;
        const Matrix3x3 parent = ParentToDocument(w);
        const Matrix3x3 wanted = parent * a.Transform.value_or(Matrix3x3::Identity());
        const auto rest = [&]() { return wanted * (parent * w->Transform.value_or(Matrix3x3::Identity())).Inverse(); };
        if (std::fabs((parent * w->Transform.value_or(Matrix3x3::Identity())).Determinant()) < 1e-12) { missed = true; return; }
        const auto box = [&]() { return DocumentBounds(w); };
        const auto middle = [&]() { const Rect2Dd b = box(); return Point2Dd(b.x + b.width / 2, b.y + b.height / 2); };
        const auto factor = [](double v) { return Recorder::Number(v, 6); };

        const Matrix3x3 m = rest();
        const double a11 = m.m[0][0], a12 = m.m[0][1], a21 = m.m[1][0], a22 = m.m[1][1], dx = m.m[0][2], dy = m.m[1][2];
        constexpr double kExact = 1e-7;
        const bool straight = Near(a12, 0, kExact) && Near(a21, 0, kExact);
        const bool turn = Near(a11, a22, kExact) && Near(a12, -a21, kExact) && Near(a11 * a11 + a21 * a21, 1, kExact);
        if (straight && Near(a11, 1, kExact) && Near(a22, 1, kExact)) {
            // Moved, and nothing else.
        } else if (straight) {
            // The point that stayed, where an axis was scaled.
            const bool alongX = !Near(a11, 1, kExact), alongY = !Near(a22, 1, kExact);
            const bool fixed = (alongX || Near(dx, 0, 1e-6)) && (alongY || Near(dy, 0, 1e-6));
            const Point2Dd stays(alongX ? dx / (1 - a11) : 0, alongY ? dy / (1 - a22) : 0);
            const Rect2Dd b = box();
            const Point2Dd c = middle();
            const bool aboutMiddle = (!alongX || Near(stays.x, c.x, 1e-3)) && (!alongY || Near(stays.y, c.y, 1e-3));
            const bool fromCorner = (!alongX || Near(stays.x, b.x, 1e-3)) && (!alongY || Near(stays.y, b.y, 1e-3));
            if (fixed && fromCorner && moved == 1 && a11 > 0 && a22 > 0 && b.width > 1e-6 && b.height > 1e-6) {
                lines.push_back(".resize(" + N(b.width * a11) + ", " + N(b.height * a22) + ")");
                ScaleElements({ w }, a11, a22, Point2Dd(b.x, b.y));
            } else if (!fixed || aboutMiddle) {
                lines.push_back(".scale(" + factor(a11) + (Near(a11, a22, kExact) ? std::string() : ", " + factor(a22)) + ")");
                ScaleElements({ w }, a11, a22, c);
            } else {
                lines.push_back(".scale(" + factor(a11) + ", " + factor(a22) + ", " + At(stays.x, stays.y) + ")");
                ScaleElements({ w }, a11, a22, stays);
            }
        } else if (turn) {
            const double angle = std::atan2(a21, a11);
            const Point2Dd c = middle();
            // The point that stays: (1 - turn) of it is the shift.
            const double k = 2 - 2 * a11;
            const Point2Dd stays(((1 - a11) * dx - a21 * dy) / k, (a21 * dx + (1 - a11) * dy) / k);
            const std::string degrees = Recorder::Number(-angle * kDegreesPerRadian, 5);
            const bool aboutMiddle = Near(stays.x, c.x, 1e-3) && Near(stays.y, c.y, 1e-3);
            const bool faraway = std::fabs(stays.x) > 1e5 || std::fabs(stays.y) > 1e5;
            lines.push_back(".rotate(" + degrees + (aboutMiddle || faraway ? std::string() : ", " + At(stays.x, stays.y)) + ")");
            RotateElements({ w }, angle, aboutMiddle || faraway ? c : stays);
        } else {
            // Anything else is a scale, a slant and a turn, one after the other.
            const double angle = std::atan2(a21, a11), sx = std::hypot(a11, a21);
            const double cs = std::cos(angle), sn = std::sin(angle);
            const double across = cs * a12 + sn * a22, sy = -sn * a12 + cs * a22;
            if (sx < 1e-9 || std::fabs(sy) < 1e-9) { missed = true; return; }
            const double slant = std::atan(across / sy);
            if (std::fabs(slant) * kDegreesPerRadian > 89) { missed = true; return; }
            if (!Near(sx, 1, kExact) || !Near(sy, 1, kExact)) {
                lines.push_back(".scale(" + factor(sx) + (Near(sx, sy, kExact) ? std::string() : ", " + factor(sy)) + ")");
                ScaleElements({ w }, sx, sy, middle());
            }
            if (!Near(slant, 0, kExact)) {
                lines.push_back(".skew(" + Recorder::Number(-slant * kDegreesPerRadian, 5) + ")");
                SkewElements({ w }, slant, 0, middle());
            }
            if (!Near(angle, 0, kExact)) {
                lines.push_back(".rotate(" + Recorder::Number(-angle * kDegreesPerRadian, 5) + ")");
                RotateElements({ w }, angle, middle());
            }
        }
        const Matrix3x3 left = rest();
        // The shift seen at the shape, not at the page's corner, where a
        // rounding in the turn would show as a move.
        const Point2Dd c = middle(), there = left.Transform(c);
        const double mx = there.x - c.x, my = there.y - c.y;
        if (!Near(mx, 0, 5e-3) || !Near(my, 0, 5e-3) || (lines.empty() && (!Near(mx, 0) || !Near(my, 0)))) {
            lines.push_back(".move(" + N(mx) + ", " + N(my) + ")");
            TranslateElements({ w }, mx, my);
        }
    }
};

// ===========================================================================
// COMMANDS OF THE MENUS
// ===========================================================================

// Said as the command itself, not by what it changed: what works on the
// selection as a whole, and what makes shapes in a way of its own.
bool SaidAsCommand(const std::string& id) {
    static const std::set<std::string> others = { "edit.duplicate", "layer.delete", "layer.up", "layer.down",
                                                  "bitmap.trace", "bitmap.trace-mono", "bitmap.crop", "bitmap.convert", "bitmap.convert-300" };
    if (others.count(id)) return true;
    if (id == "arrange.group") return false;        // document.group() gives it a name
    for (const char* group : { "arrange.", "align.", "distribute.", "combine." }) if (id.rfind(group, 0) == 0) return true;
    return false;
}
bool IsLayerCommand(const std::string& id) { return id.rfind("layer.", 0) == 0; }

} // namespace

// ===========================================================================
// THE RECORDER
// ===========================================================================

ArtCreatorScriptRecorder::ArtCreatorScriptRecorder(ArtCreatorWindow& w) : window(w) {
    steps.notRecorded = Tr("Not recorded: {0}");
    steps.onReach = [this](const std::string& key) { return ReachOf(key); };
    drawing = window.drawings[static_cast<size_t>(window.activeDrawing)].get();
    for (const auto& p : window.Pages()) order.push_back(p->document);
    settled = order;
    firstStep = window.lastStepId;
    Page& page = See(Current());
    steps.beginning.Leave("document.pageNumber", PageNumber(page));
    const auto selected = Keys(page, window.selection->Ids());
    if (!selected.empty()) steps.beginning.NameList(selected, "selected", "document.selection");
}

bool ArtCreatorScriptRecorder::Shown() const {
    return window.activeDrawing >= 0 && window.activeDrawing < static_cast<int>(window.drawings.size()) &&
           window.drawings[static_cast<size_t>(window.activeDrawing)].get() == drawing && window.document && window.history;
}

ArtDrawingPage& ArtCreatorScriptRecorder::Current() const { return *window.Pages()[static_cast<size_t>(window.ActivePageIndex())]; }

ArtCreatorScriptRecorder::Page& ArtCreatorScriptRecorder::See(const ArtDrawingPage& shown) {
    const auto it = pages.find(shown.document.get());
    if (it != pages.end()) return it->second;
    Page& page = pages[shown.document.get()];
    page.shown = shown.document;
    page.number = static_cast<int>(pages.size());
    page.now = shown.document->Clone();
    for (const auto& e : AllElements(*page.now)) page.known.insert(e->Id);
    std::map<std::string, int> names;
    for (const auto& l : page.now->Layers) if (l) ++names[l->Name];
    for (size_t i = 0; i < page.now->Layers.size(); ++i) {
        const auto& l = page.now->Layers[i];
        if (!l) continue;
        page.known.insert(l->Id);
        page.layers[l->Id] = names[l->Name] == 1 ? "document.layer(" + UltraScriptRecorder::Text(l->Name) + ")" : "document.layers[" + std::to_string(i) + "]";
    }
    // How the script will find it: as it is now.
    steps.beginning.Leave("document.selection", UltraScriptRecorder::Objects(Keys(page, shown.selection->Ids())), Scope(page));
    steps.beginning.Leave("document.activeLayer", UltraScriptRecorder::Object(ActiveLayerKey(page)), Scope(page));
    return page;
}

std::string ArtCreatorScriptRecorder::PageNumber(const Page& page) const {
    for (size_t i = 0; i < order.size(); ++i) {
        const auto it = pages.find(order[i].get());
        if (it != pages.end() && it->second.number == page.number) return std::to_string(i + 1);
    }
    return "1";
}

UltraScriptRecorder::Keys ArtCreatorScriptRecorder::Keys(const Page& page, const std::vector<std::string>& ids) const {
    UltraScriptRecorder::Keys keys;
    for (const auto& id : ids) keys.push_back(Scope(page) + "/" + id);
    return keys;
}

std::string ArtCreatorScriptRecorder::ActiveLayerKey(const Page& page) const {
    const auto layer = window.ActiveLayer();
    return Scope(page) + "/" + (layer ? layer->Id : std::string());
}

UltraScriptRecorder::Reach ArtCreatorScriptRecorder::ReachOf(const std::string& key) const {
    const size_t slash = key.find('/');
    const std::string number = key.substr(0, slash), id = key.substr(slash + 1);
    for (const auto& [shown, page] : pages) {
        if (Scope(page) != number) continue;
        if (!page.known.count(id)) break;
        const auto layer = page.layers.find(id);
        if (layer != page.layers.end()) return { layer->second, "layer" };
        return { "document.shape(" + UltraScriptRecorder::Text(id) + ")", "shape" };
    }
    return {};
}

int ArtCreatorScriptRecorder::LastStep() const {
    const auto& done = window.drawings[static_cast<size_t>(window.activeDrawing)]->undoSteps;
    return done.empty() ? 0 : done.back().id;
}

void ArtCreatorScriptRecorder::Add(int id, UltraScriptRecorder::Step step, bool replacesLast) {
    steps.Add(std::move(step), std::string(), replacesLast);
    said.insert(id);
    Changed();
}

// The shapes of a Select All that the step works on: said as that, and by one
// name from there on.
void ArtCreatorScriptRecorder::SelectAllFirst(UltraScriptRecorder::Step& step, Page& page) {
    step.Say("document.selectAll()");
    step.NameList(page.all, "shapes", "document.selection");
    step.Leave("document.selection", UltraScriptRecorder::Objects(page.all), Scope(page));
    page.all.clear();
}

// ----- the window tells -----

void ArtCreatorScriptRecorder::PageShown() {
    if (!Shown()) return;
    // A page that came in some other way than by the commands of the menus.
    const auto& all = window.Pages();
    for (size_t i = 0; i < all.size(); ++i) {
        if (std::find(order.begin(), order.end(), all[i]->document) != order.end()) continue;
        const auto after = i > 0 ? std::find(order.begin(), order.end(), all[i - 1]->document) : order.end();
        order.insert(after == order.end() ? order.begin() + static_cast<std::ptrdiff_t>(std::min(i, order.size())) : after + 1, all[i]->document);
    }
    See(Current());
}

void ArtCreatorScriptRecorder::DocumentChanged() {
    if (!Shown() || window.history->IsGrouping()) return;
    Page& page = See(Current());
    // Undo and Redo are told by the step (StepUndone, StepRedone); a cancelled
    // edit left the page as it was.
    if (window.history->LastChange() != VectorHistory::Change::Edit) return;
    if (depth > 0) ++commandEdits;
    else RecordEdit();
}

// The drawing has one undo list for the edits of all its pages and for the
// changes to the pages, and so has the script: what is undone is taken out of
// it, and comes back with Redo.
void ArtCreatorScriptRecorder::StepUndone(const ArtPageStep& step, const std::string& label) {
    if (!Shown()) return;
    if (said.count(step.id)) {
        steps.TakeBack();
    } else if (step.id <= firstStep) {
        // The script begins with it done.
        UltraScriptRecorder::Step note(label);
        if (!label.empty()) note.Note(TrF("Not recorded: {0}", TrF("Undo {0}", label)));
        steps.Add(std::move(note), kEarlier);
        earlier.insert(step.id);
    }   // else one of several of a command, whose last one says it all
    Settle(step.id, true);
}

void ArtCreatorScriptRecorder::StepRedone(const ArtPageStep& step) {
    if (!Shown()) return;
    if (said.count(step.id)) {
        steps.BringBack();
    } else if (earlier.erase(step.id)) {
        steps.TakeBack(kEarlier);
    } else if (step.id <= firstStep) {      // undone before the recording began: done now
        if (step.kind == ArtPageStep::Kind::Edit) RecordEdit();
        else Missed(step.id, step.label);
        return;
    }
    Settle(step.id, false);
}

void ArtCreatorScriptRecorder::Settle(int id, bool undone) {
    const auto known = orders.find(id);
    if (known != orders.end()) order = undone ? known->second.undone : known->second.done;
    else if (order != settled) orders[id] = undone ? Orders{ order, settled } : Orders{ settled, order };
    settled = order;
    for (auto& [p, page] : pages) page.canContinue = false;
    See(Current()).now = window.document->Clone();
    Changed();
}

void ArtCreatorScriptRecorder::RecordEdit() {
    const VectorHistory& history = *window.history;
    Page& page = See(Current());
    const auto after = history.AfterLastStep(), entry = history.BeforeLastStep();
    if (!after || !entry) return;
    const std::string label = history.UndoLabel();
    // The history went on with its last step: so does the recording.
    const bool same = page.canContinue && page.entry == entry;
    if (same) steps.TakeBack();

    const auto compare = [&](const std::shared_ptr<const VectorDocument>& from) {
        Comparison c(Scope(page), from, after, label);
        c.Run();
        return c;
    };
    const auto from = same ? page.from : page.now;
    Comparison change = compare(from);
    // A second step like the last one on the same shapes - moved, and moved
    // again - is said in one.
    bool replaces = false;
    auto start = from;
    if (!same && page.canContinue && page.label == label && change.onlyEdits && !change.objects.empty() && page.objects == change.objects) {
        Comparison both = compare(page.from);
        if (both.onlyEdits && !both.step.IsEmpty()) {
            change = std::move(both);
            replaces = true;
            start = page.from;
        }
    }

    UltraScriptRecorder::Step step(label);
    step.Need("document.pageNumber", PageNumber(page));
    if (!page.all.empty() && change.objects == std::set<std::string>(page.all.begin(), page.all.end())) SelectAllFirst(step, page);
    step.Append(change.step);
    page.canContinue = change.onlyEdits || same;
    page.label = label;
    page.from = start;
    page.entry = entry;
    page.objects = change.objects;
    page.now = after;
    // Only what directly follows the last step can take its place.
    Add(LastStep(), std::move(step), replaces);
    for (auto& [shown, other] : pages) if (&other != &page) other.canContinue = false;
}

void ArtCreatorScriptRecorder::BeginCommand(const std::string& id) {
    if (depth++ > 0) return;
    command = id;
    commandEdits = 0;
    commandPageStep = 0;
    commandPage.reset();
    if (!Shown()) return;
    commandPage = Current().document;
    commandOrder = order;
    commandSelection = window.selection->Ids();
    commandLayer = ActiveLayerKey(See(Current()));
}

void ArtCreatorScriptRecorder::EndCommand() {
    if (depth == 0 || --depth > 0) return;
    if (!commandPage || !Shown()) return;
    if (command.rfind("page.", 0) == 0) {
        if (commandPageStep != 0 && !RecordPageCommand()) Missed(commandPageStep, commandPageLabel);
        return;
    }
    if (commandPage != Current().document) return;
    Page& page = See(Current());
    if (command == "edit.select-all") {
        const auto ids = window.selection->Ids();
        page.all = ids.size() > 1 ? Keys(page, ids) : UltraScriptRecorder::Keys();
        return;
    }
    if (commandEdits == 0) return;
    // Of several undo steps the last one says it all.
    if (SaidAsCommand(command)) RecordCommand();
    else RecordEdit();
}

void ArtCreatorScriptRecorder::RecordCommand() {
    Page& page = See(Current());
    const auto after = window.history->AfterLastStep();
    if (!after) return;
    const std::string scope = Scope(page);
    UltraScriptRecorder::Step step(window.history->UndoLabel());
    step.Need("document.pageNumber", PageNumber(page));
    if (IsLayerCommand(command)) step.Need("document.activeLayer", UltraScriptRecorder::Object(commandLayer), scope);
    else {
        const auto keys = Keys(page, commandSelection);
        if (!page.all.empty() && page.all == keys) SelectAllFirst(step, page);
        else step.Need("document.selection", UltraScriptRecorder::Objects(keys), scope);
    }
    step.Say("app.run(" + UltraScriptRecorder::Text(command) + ")");

    // What it made is reached through the selection it leaves.
    std::set<std::string> before;
    for (const auto& e : AllElements(*page.now)) before.insert(e->Id);
    const auto selected = window.selection->Ids();
    const bool made = std::any_of(selected.begin(), selected.end(), [&before](const std::string& id) { return !before.count(id); });
    if (made) {
        const std::function<void(const VectorElement&)> inside = [&](const VectorElement& e) {
            const auto* g = dynamic_cast<const VectorGroup*>(&e);
            if (!g) return;
            for (size_t i = 0; i < g->Children.size(); ++i) {
                const auto& c = g->Children[i];
                if (!c || before.count(c->Id)) continue;
                step.Name(scope + "/" + c->Id, ArtScriptWords::KindOf(*c), UltraScriptRecorder::Object(scope + "/" + e.Id) + ".shapes[" + std::to_string(i) + "]");
                inside(*c);
            }
        };
        if (selected.size() == 1) {
            if (const auto e = window.document->FindElementById(selected.front())) step.Name(scope + "/" + e->Id, ArtScriptWords::KindOf(*e), "document.selection[0]");
        } else {
            step.NameList(Keys(page, selected), "shapes", "document.selection");
        }
        for (const auto& id : selected) if (const auto e = window.document->FindElementById(id)) inside(*e);
    }
    step.Leave("document.selection", UltraScriptRecorder::Objects(Keys(page, selected)), scope);
    step.Leave("document.activeLayer", UltraScriptRecorder::Object(ActiveLayerKey(page)), scope);
    page.now = after;
    page.canContinue = false;
    Add(LastStep(), std::move(step));
}

void ArtCreatorScriptRecorder::PageStepDone(const ArtPageStep& step) {
    if (!Shown()) return;
    // What a command of the menus did is said as the command, once it is done.
    if (depth > 0 && (command == "page.new" || command == "page.duplicate" || command == "page.move-up" || command == "page.move-down")) {
        commandPageStep = step.id;
        commandPageLabel = step.label;
    } else {
        Missed(step.id, step.label);
    }
}

// False when a script's pages are not such that it can say it.
bool ArtCreatorScriptRecorder::RecordPageCommand() {
    const auto was = pages.find(commandPage.get());
    if (was == pages.end()) return false;
    UltraScriptRecorder::Step step(command);
    step.Need("document.pageNumber", PageNumber(was->second));
    const Document shown = Current().document;
    if (shown != commandPage) {
        PageShown();
        // The shapes this script drew are on the copy under other names.
        if (command == "page.duplicate") {
            Page& copy = pages[shown.get()];
            const Page& original = pages[commandPage.get()];
            for (auto it = copy.known.begin(); it != copy.known.end(); ) it = original.known.count(*it) ? std::next(it) : copy.known.erase(it);
        }
    } else {
        const auto at = std::find(order.begin(), order.end(), shown);
        const std::ptrdiff_t by = command == "page.move-up" ? -1 : 1;
        const auto& all = window.Pages();
        const std::ptrdiff_t place = std::find_if(all.begin(), all.end(), [&shown](const auto& p) { return p->document == shown; }) - all.begin();
        const std::ptrdiff_t neighbour = place - by;        // the page it changed places with
        if (at == order.end() || neighbour < 0 || neighbour >= static_cast<std::ptrdiff_t>(all.size())) return false;
        const auto other = std::find(order.begin(), order.end(), all[static_cast<size_t>(neighbour)]->document);
        if (other == order.end() || other - at != by) return false;     // a page the script cannot delete is between them
        std::iter_swap(at, other);
    }
    if (order == commandOrder) return false;
    step.Say("app.run(" + UltraScriptRecorder::Text(command) + ")");
    step.Leave("document.pageNumber", PageNumber(pages[shown.get()]));
    orders[commandPageStep] = { commandOrder, order };
    settled = order;
    for (auto& [p, page] : pages) page.canContinue = false;
    Add(commandPageStep, std::move(step));
    return true;
}

void ArtCreatorScriptRecorder::Missed(int id, const std::string& label) {
    UltraScriptRecorder::Step step(label);
    step.Note(TrF("Not recorded: {0}", label));
    orders[id] = { settled, order };
    settled = order;
    for (auto& [p, page] : pages) page.canContinue = false;
    Add(id, std::move(step));
}

std::string ArtCreatorScriptRecorder::Script() const {
    std::vector<std::string> heading = { Tr("Recorded in ArtCreator.") };
    // Whether it begins with what was selected: by its name, or as the
    // selection a command of the menus works on.
    const std::string script = steps.Script();
    const auto place = [&script](const char* text) { return std::min(script.find(text), script.size()); };
    bool wantsSelection = place("const selected = ") < script.size();
    for (const char* group : { "arrange.", "align.", "distribute.", "combine.", "bitmap.", "edit.duplicate" })
        wantsSelection = wantsSelection || place(("app.run(\"" + std::string(group)).c_str()) < std::min(place("document.selection = "), place("document.selectAll()"));
    if (wantsSelection) heading.push_back(Tr("Select the shapes it should work on, then run it."));
    return steps.Script(heading);
}

} // namespace UltraCanvas

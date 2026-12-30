// Apps/ArtCreator/ArtCreatorScript.cpp
// UltraScript in ArtCreator: see ArtCreatorScript.h.
//
// The messages here are English like all of UltraScript's: they name the
// words of the script, which are English too.
// Version: 1.2.0 - the Script Editor is the framework's (UltraCanvasScriptWindow)
// Version: 1.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "ArtCreatorScript.h"
#include "ArtCreatorLineGallery.h"
#include "ArtCreatorScriptRecorder.h"
#include "ArtCreatorSettings.h"
#include "ArtCreatorWindow.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasScriptWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace UltraCanvas {

using namespace VectorStorage;
using namespace VectorEdit;

// ===========================================================================
// WORDS
// ===========================================================================

namespace ArtScriptWords {

const std::vector<std::string>& Dashes() {
    static const std::vector<std::string> names = { "solid", "dotted", "dashed", "dash-dot", "long-dashes" };
    return names;
}
const std::vector<std::string>& Profiles() {
    static const std::vector<std::string> names = { "even", "taper-to-end", "taper-from-start", "taper-both", "bulge" };
    return names;
}
const std::vector<std::string>& Brushes() {
    static const std::vector<std::string> names = { "none", "dots", "dashes", "hearts" };
    return names;
}
const std::vector<std::string>& Arrowheads() {
    static const std::vector<std::string> names = { "none", "triangle", "open", "circle", "square", "diamond", "bar", "straight", "angled",
                                                    "rounded", "spot", "solid-diamond", "feather", "feather-2", "hollow-diamond" };
    return names;
}
const std::vector<std::string>& Shadows() {
    static const std::vector<std::string> names = { "wall", "floor", "glow" };
    return names;
}
const std::vector<std::string>& Alignments() {
    static const std::vector<std::string> names = { "left", "center", "right" };
    return names;
}

std::string KindOf(const VectorElement& e) {
    switch (e.Type) {
        case VectorElementType::Rectangle: case VectorElementType::RoundedRectangle: return "rectangle";
        case VectorElementType::Circle: return "circle";
        case VectorElementType::Ellipse: return "ellipse";
        case VectorElementType::Line: return "line";
        case VectorElementType::Polyline: return "polyline";
        case VectorElementType::Polygon: return "polygon";
        case VectorElementType::Path: return "path";
        case VectorElementType::Text: case VectorElementType::TextPath: return "text";
        case VectorElementType::Image: return "picture";
        case VectorElementType::ClipView: return "clipview";
        case VectorElementType::Blend: return "blend";
        case VectorElementType::Mould: return "mould";
        default: return IsGroupType(e.Type) ? "group" : "other";
    }
}

namespace {
    // From one line of a text to the next, as the page's text editor sets it.
    double LineAdvance(const VectorText& text) {
        return std::max(1.0f, text.BaseStyle.FontSize) * (text.BaseStyle.LineHeight > 0.0f ? text.BaseStyle.LineHeight : 1.2f);
    }

    // The number with the fewest digits that is still this very one.
    std::string ShortestText(float value) {
        if (value == 0 || !std::isfinite(value)) return "0";
        const double exact = value;
        const int whole = static_cast<int>(std::floor(std::log10(std::fabs(exact)))) + 1;
        for (int digits = 1; digits < 9; ++digits) {
            const double unit = std::pow(10.0, digits - whole);
            const double rounded = std::round(exact * unit) / unit;
            if (static_cast<float>(rounded) == value) return UltraScriptNumberText(rounded);
        }
        return UltraScriptNumberText(exact);
    }
}

std::string TextOf(const VectorText& text) {
    std::string words;
    double line = text.Position.y;
    for (size_t i = 0; i < text.Spans.size(); ++i) {
        const auto& span = text.Spans[i];
        if (i > 0 && span.Position && std::fabs(span.Position->y - line) > 0.01) words += "\n";
        if (span.Position) line = span.Position->y;
        words += span.Text;
    }
    return words;
}

void SetText(VectorText& text, const std::string& words) {
    text.Spans.clear();
    const double advance = LineAdvance(text);
    size_t from = 0;
    for (int line = 0; ; ++line) {
        const size_t to = std::min(words.find('\n', from), words.size());
        TextSpanData span;
        span.Text = words.substr(from, to - from);
        span.Style = text.BaseStyle;
        if (line > 0) span.Position = Point2Dd(text.Position.x, text.Position.y + line * advance);
        text.Spans.push_back(std::move(span));
        if (to >= words.size()) break;
        from = to + 1;
    }
}

void Restyle(VectorText& text, const std::function<void(VectorTextStyle&)>& change) {
    const double before = LineAdvance(text);
    change(text.BaseStyle);
    for (auto& span : text.Spans) change(span.Style);
    // Each line stays the same number of lines down, at the new spacing.
    const double after = LineAdvance(text);
    if (std::fabs(after - before) < 1e-9) return;
    for (auto& span : text.Spans)
        if (span.Position) span.Position->y = text.Position.y + std::round((span.Position->y - text.Position.y) / before) * after;
}

std::string DataOf(const PathData& path) {
    std::string out;
    for (const auto& c : path.commands) {
        char letter = 0;
        switch (c.Type) {
            case PathCommandType::MoveTo: letter = 'M'; break;
            case PathCommandType::LineTo: letter = 'L'; break;
            case PathCommandType::HorizontalLineTo: letter = 'H'; break;
            case PathCommandType::VerticalLineTo: letter = 'V'; break;
            case PathCommandType::CurveTo: letter = 'C'; break;
            case PathCommandType::SmoothCurveTo: letter = 'S'; break;
            case PathCommandType::QuadraticTo: letter = 'Q'; break;
            case PathCommandType::SmoothQuadraticTo: letter = 'T'; break;
            case PathCommandType::ArcTo: letter = 'A'; break;
            case PathCommandType::ClosePath: letter = 'Z'; break;
        }
        if (!letter) continue;
        if (!out.empty()) out += ' ';
        out += c.Relative ? static_cast<char>(letter - 'A' + 'a') : letter;
        for (const float v : c.Parameters) {
            out += ' ' + ShortestText(v);
        }
    }
    return out;
}

StrokeData PlainLine() {
    StrokeData line;
    line.Fill = Color(0, 0, 0, 255);
    line.Width = 1.0f;
    line.LineJoin = StrokeLineJoin::Round;      // as the tools draw
    line.LineCap = StrokeLineCap::Round;
    return line;
}

} // namespace ArtScriptWords

using ArtScriptWords::KindOf;

namespace {

using Type = UltraScriptType;
using Value = UltraScriptValue;
using Call = UltraScriptCall;
using TypeRef = UltraScriptTypeRef;

// Nothing is placed or grows further out than this, in points (350 metres):
// what draws a line walks along it, and a dashed one a light year long would
// never be done.
constexpr const char* kArtCreator = "ArtCreator";
constexpr double kFarthest = 1'000'000.0;
// As many shapes as one script draws, those in groups counted too: a loop
// without an end would fill the memory before its time is up.
constexpr size_t kMostNewShapes = 200'000;
constexpr double kDegreesPerRadian = 57.29577951308232;

bool WithinReach(Call& call, std::initializer_list<double> values) {
    for (double v : values) {
        if (std::isfinite(v) && std::fabs(v) <= kFarthest) continue;
        call.Fail("This is too far off the page: a drawing ends " + UltraScriptNumberText(kFarthest) + " points from its corner");
        return false;
    }
    return true;
}

bool PointsOf(Call& call, const Value& list, size_t least, std::vector<Point2Dd>& out) {
    for (const auto& item : list.ListValue()->items) {
        Value p;
        if (!UltraScriptConvert(item, Type::Point, p)) {
            call.Fail("The points are a list of point(x, y) or [x, y], not " + item.ToText());
            return false;
        }
        const Point2Dd at = p.PointValue();
        if (!WithinReach(call, { at.x, at.y })) return false;
        out.push_back(at);
    }
    if (out.size() < least) {
        call.Fail("At least " + std::to_string(least) + " points are needed here, not " + std::to_string(out.size()));
        return false;
    }
    return true;
}

std::string FillKindOf(const std::optional<FillData>& fill) {
    if (!fill || std::holds_alternative<std::monostate>(*fill)) return "none";
    if (std::holds_alternative<Color>(*fill)) return "color";
    return std::holds_alternative<GradientData>(*fill) ? "gradient" : "pattern";
}

Value ColourOf(const std::optional<FillData>& fill) {
    if (fill) if (const Color* c = std::get_if<Color>(&*fill)) return Value(*c);
    return Value();
}

// The shapes of a group one by one, a plain shape itself: a group has no
// colour or line of its own.
void ForEachLeaf(const ElementPtr& e, const std::function<void(VectorElement&)>& act) {
    if (!e) return;
    if (auto* g = dynamic_cast<VectorGroup*>(e.get())) { for (const auto& c : g->Children) ForEachLeaf(c, act); return; }
    act(*e);
}

const VectorElement* FirstLeaf(const ElementPtr& e) {
    if (!e) return nullptr;
    const auto* g = dynamic_cast<const VectorGroup*>(e.get());
    if (!g) return e.get();
    for (const auto& c : g->Children) if (const auto* found = FirstLeaf(c)) return found;
    return nullptr;
}

// The angle a shape is turned by, as the option bar shows it: anticlockwise.
double AngleOf(const ElementPtr& e) {
    const Matrix3x3 m = ParentToDocument(e) * e->Transform.value_or(Matrix3x3::Identity());
    const double degrees = -std::atan2(m.m[1][0], m.m[0][0]) * kDegreesPerRadian;
    return std::fabs(degrees) < 1e-9 ? 0.0 : degrees;
}

// Which of the names it is; the script ends with an error for none of them.
int Choice(Call& call, const std::string& name, const std::vector<std::string>& names) {
    const auto it = std::find(names.begin(), names.end(), name);
    if (it != names.end()) return static_cast<int>(it - names.begin());
    std::string all;
    for (const auto& n : names) all += (all.empty() ? "" : ", ") + n;
    const std::string nearest = UltraScriptNearestName(name, names);
    call.Fail("There is no " + (name.empty() ? std::string("such choice") : name) + " here" + (nearest.empty() ? "" : ". Did you mean " + nearest + "?") + " The choices are " + all);
    return -1;
}

std::string OneOf(const std::vector<std::string>& names) {
    std::string all;
    for (size_t i = 0; i < names.size(); ++i) all += (i == 0 ? "" : i + 1 == names.size() ? " or " : ", ") + ("\"" + names[i] + "\"");
    return all;
}

} // namespace

// ===========================================================================
// THE SESSION: ONE RUN ON ONE WINDOW
// ===========================================================================

struct ArtCreatorScriptHost::Session : std::enable_shared_from_this<ArtCreatorScriptHost::Session> {
    // Null once the script has ended, and in the reference: an object a
    // script's result still holds then answers with an error.
    ArtCreatorWindow* window = nullptr;

    // ----- as the drawing was -----
    std::vector<ArtDrawingPage*> startPages;
    int startPage = 0;
    int startLayer = 0;
    bool startModified = false;
    std::vector<std::string> startSelection;
    int startStep = 0;                      // the last step of the undo list
    std::vector<ArtPageStep> startRedo;     // what was undone: put back unless the script changes something

    void Begin(ArtCreatorWindow& w) {
        window = &w;
        w.StoreActivePage();
        for (const auto& p : w.Pages()) startPages.push_back(p.get());
        startPage = w.ActivePageIndex();
        startLayer = w.activeLayerIndex;
        startModified = w.modified;
        startSelection = w.selection->Ids();
        startStep = w.lastStepId;
        startRedo.swap(Tab().redoSteps);
    }

    ArtCreatorWindow::DrawingTab& Tab() const { return *window->drawings[static_cast<size_t>(window->activeDrawing)]; }

    // The page's history, open for this script's edits. Called before the
    // first change to the page, so the group starts with it as it was.
    ArtDrawingPage* OpenPage(const VectorDocument* page) {
        for (const auto& p : window->Pages()) {
            if (p->document.get() != page) continue;
            if (!p->history->IsGrouping()) p->history->BeginGroup(Tr("Run Script"));
            return p.get();
        }
        return nullptr;
    }

    // Say this before changing the page.
    void Edit(const VectorDocument* page) {
        if (auto* p = OpenPage(page)) p->history->MarkGroupEdited();
        window->modified = true;
    }

    void Finish(bool keep) {
        ArtCreatorWindow& w = *window;
        auto& done = Tab().undoSteps;
        if (!keep) {
            done.erase(std::remove_if(done.begin(), done.end(), [this](const ArtPageStep& s) { return s.id > startStep; }), done.end());
            RestorePages();
        }
        for (const auto& p : w.Pages()) {
            if (!p->history->IsGrouping()) continue;
            if (keep) p->history->EndGroup();
            else p->history->CancelGroup();
            p->selection->Rebind(*p->document);
        }
        // Its edits and the pages it added or moved are one step.
        bool changed = false;
        for (auto& s : done) if (s.id > startStep) { s.script = startStep + 1; changed = true; }
        if (!changed) Tab().redoSteps = std::move(startRedo);
        startRedo.clear();
        if (!keep) {
            w.activeLayerIndex = startLayer;
            w.Reselect(startSelection);
            w.modified = startModified;
        }
        w.scriptRunning = false;
        w.pictureSizes.clear();
        w.RefreshDrawing();
        w.OnSelectionChanged();
        for (const auto& thumb : w.thumbnails) if (thumb) thumb->Invalidate();
        window = nullptr;
    }

    // The pages in the order they were in, without those the script added.
    void RestorePages() {
        ArtCreatorWindow& w = *window;
        auto& pages = w.Pages();
        const auto indexOf = [&pages](const ArtDrawingPage* p) {
            for (size_t i = 0; i < pages.size(); ++i) if (pages[i].get() == p) return static_cast<int>(i);
            return -1;
        };
        w.ShowPage(indexOf(startPages[static_cast<size_t>(startPage)]));
        const bool same = pages.size() == startPages.size() &&
                          std::equal(pages.begin(), pages.end(), startPages.begin(), [](const auto& a, const auto* b) { return a.get() == b; });
        if (same) return;
        std::vector<std::unique_ptr<ArtDrawingPage>> kept;
        for (auto* p : startPages) kept.push_back(std::move(pages[static_cast<size_t>(indexOf(p))]));
        for (auto& p : pages) if (p) p->history->onChanged = nullptr;
        pages = std::move(kept);
        w.drawings[static_cast<size_t>(w.activeDrawing)]->activePage = startPage;
        w.RebuildPageManager();
    }

    // ----- names -----
    // The Ids in use on a page: a script names shapes itself, and one that
    // looks a shape up by name must not find two.
    std::map<const VectorDocument*, std::set<std::string>> idsInUse;

    std::set<std::string>& IdsOf(const VectorDocument& page) {
        auto it = idsInUse.find(&page);
        if (it != idsInUse.end()) return it->second;
        auto& ids = idsInUse[&page];
        for (const auto& e : AllElements(page, true)) ids.insert(e->Id);
        return ids;
    }

    // An element just made, and what is in it, under Ids nothing else has.
    void NameNew(const VectorDocument& page, const ElementPtr& e) {
        auto& ids = IdsOf(page);
        while (e->Id.empty() || ids.count(e->Id)) e->Id = GenerateId(IsGroupType(e->Type) ? "group" : "el");
        ids.insert(e->Id);
        ++newShapes;
        if (auto* g = dynamic_cast<VectorGroup*>(e.get())) for (const auto& c : g->Children) if (c) NameNew(page, c);
    }

    // Their Ids free again, once they are out of the drawing.
    void ForgetNames(const VectorDocument& page, const ElementPtr& e) {
        IdsOf(page).erase(e->Id);
        if (auto* g = dynamic_cast<VectorGroup*>(e.get())) for (const auto& c : g->Children) if (c) ForgetNames(page, c);
    }

    size_t newShapes = 0;
    bool RoomForMore(Call& call) const {
        if (newShapes < kMostNewShapes) return true;
        call.Fail("A script draws " + std::to_string(kMostNewShapes) + " shapes at most");
        return false;
    }

    // ----- objects -----
    Value Shape(const ElementPtr& e, const std::shared_ptr<VectorDocument>& page);
    Value Layer(const std::shared_ptr<VectorLayer>& layer, const std::shared_ptr<VectorDocument>& page);
    Value Shapes(const std::vector<ElementPtr>& elements, const std::shared_ptr<VectorDocument>& page) {
        std::vector<Value> items;
        for (const auto& e : elements) if (e) items.push_back(Shape(e, page));
        return Value::List(std::move(items));
    }

    // The elements behind a list of Shapes. All from the page shown.
    bool Elements(Call& call, const Value& list, std::vector<ElementPtr>& out);

    // A new shape on the active layer, in front.
    Value Add(Call& call, const ElementPtr& e) {
        const auto page = window->document;
        const auto layer = window->ActiveLayer();
        if (!page || !layer) return call.Fail("The page has no layer to draw on");
        if (!RoomForMore(call)) return Value();
        NameNew(*page, e);
        Edit(page.get());
        layer->AddChild(e);
        return Shape(e, page);
    }

    // The same, painted as the tools paint a new shape: in the colours and
    // with the line of the panels - or plain, for a script that wants the same
    // drawing whatever they show.
    bool plainStyle = false;
    Value AddDrawn(Call& call, const ElementPtr& e) {
        if (plainStyle) {
            e->Style.Fill.reset();
            e->Style.Stroke = ArtScriptWords::PlainLine();
        } else {
            ArtToolHelpers::ApplyNewShapeStyle(*e, window->toolContext);
        }
        return Add(call, e);
    }
};

// ===========================================================================
// A SHAPE, A LAYER
// ===========================================================================

struct ArtCreatorScriptHost::LayerObject : IUltraScriptable {
    std::shared_ptr<Session> session;
    std::shared_ptr<VectorDocument> page;
    std::shared_ptr<VectorLayer> layer;
    std::string id;

    std::string GetScriptName() const override { return layer ? layer->Name : std::string(); }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }
    bool IsSameScriptObject(const IUltraScriptable& other) const override {
        const auto* o = dynamic_cast<const LayerObject*>(&other);
        return o && o->page == page && o->id == id;
    }

    int Index() const {
        for (size_t i = 0; i < page->Layers.size(); ++i) if (page->Layers[i] == layer) return static_cast<int>(i);
        return -1;
    }
    // Whether the layer is still there; a command that put the drawing's
    // content anew (every one of the menus does) made it a new object.
    bool Here(Call& call) {
        if (!session || !session->window) { call.Fail("The script has ended"); return false; }
        if (Index() >= 0) return true;
        for (const auto& l : page->Layers) if (l && l->Id == id) { layer = l; return true; }
        call.Fail("This layer is no longer in the drawing");
        return false;
    }

    static const UltraScriptClassOf<LayerObject>& Class() {
        static const auto described = [] {
            UltraScriptClassOf<LayerObject> c("Layer", "A layer of the page.");
            c.Property("name", Type::String, "Its name, as the Layers panel shows it.",
                       [](LayerObject& o, Call& call) { return o.Here(call) ? Value(o.layer->Name) : Value(); },
                       [](LayerObject& o, const Value& v, Call& call) { if (o.Here(call)) { o.session->Edit(o.page.get()); o.layer->Name = v.Text(); } });
            c.Property("visible", Type::Boolean, "Whether it is shown.",
                       [](LayerObject& o, Call& call) { return o.Here(call) ? Value(o.layer->Visible) : Value(); },
                       [](LayerObject& o, const Value& v, Call& call) { if (o.Here(call)) { o.session->Edit(o.page.get()); o.layer->Visible = v.Boolean(); } });
            c.Property("locked", Type::Boolean, "Whether it is locked against the mouse. A script can change what is on it all the same.",
                       [](LayerObject& o, Call& call) { return o.Here(call) ? Value(o.layer->Locked) : Value(); },
                       [](LayerObject& o, const Value& v, Call& call) { if (o.Here(call)) { o.session->Edit(o.page.get()); o.layer->Locked = v.Boolean(); } });
            c.Property("shapes", TypeRef::ListOf("Shape"), "Its shapes, the one at the back first. A group is one shape.",
                       [](LayerObject& o, Call& call) { return o.Here(call) ? o.session->Shapes(o.layer->Children, o.page) : Value(); });
            c.Property("shapeCount", Type::Integer, "How many shapes it has.",
                       [](LayerObject& o, Call& call) { return o.Here(call) ? Value(static_cast<int64_t>(o.layer->Children.size())) : Value(); });
            return c;
        }();
        return described;
    }
};

struct ArtCreatorScriptHost::ShapeObject : IUltraScriptable {
    std::shared_ptr<Session> session;
    std::shared_ptr<VectorDocument> page;
    ElementPtr element;
    std::string id;

    std::string GetScriptName() const override { return id; }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }
    bool IsSameScriptObject(const IUltraScriptable& other) const override {
        const auto* o = dynamic_cast<const ShapeObject*>(&other);
        return o && o->page == page && o->id == id;
    }

    bool OnPage() const {
        const auto layer = LayerOf(element);
        return layer && std::find(page->Layers.begin(), page->Layers.end(), layer) != page->Layers.end();
    }
    // Whether the shape is still there (see LayerObject::Here).
    bool Here(Call& call) {
        if (!session || !session->window) { call.Fail("The script has ended"); return false; }
        if (OnPage()) return true;
        const auto found = page->FindElementById(id);
        if (found && found->Type != VectorElementType::Layer) {
            element = found;
            if (OnPage()) return true;
        }
        call.Fail("The shape " + id + " is no longer in the drawing");
        return false;
    }
    void Edit() { session->Edit(page.get()); }

    // ----- place and size -----
    // The box of the shape itself, its line's thickness left out: a
    // rectangle made 100 wide is 100 wide.
    Rect2Dd Box() const { return DocumentBounds(element); }

    void MoveBy(Call& call, double dx, double dy) {
        const Rect2Dd b = Box();
        if (!WithinReach(call, { b.x + dx, b.y + dy, b.x + b.width + dx, b.y + b.height + dy })) return;
        Edit();
        TranslateElements({ element }, dx, dy);
    }

    void ScaleBy(Call& call, double sx, double sy, const Point2Dd& about) {
        const Rect2Dd b = Box();
        if (!WithinReach(call, { about.x + (b.x - about.x) * sx, about.y + (b.y - about.y) * sy,
                                 about.x + (b.x + b.width - about.x) * sx, about.y + (b.y + b.height - about.y) * sy })) return;
        Edit();
        ScaleElements({ element }, sx, sy, about);
    }

    // The width or height set, the top left corner staying where it is.
    void SetSize(Call& call, double width, double height) {
        const Rect2Dd b = Box();
        if (width <= 0 || height <= 0) { call.Fail("A shape must be wider and higher than 0"); return; }
        const auto factor = [&call](double wanted, double now, const char* which) {
            if (std::fabs(wanted - now) < 1e-9) return 1.0;
            if (now < 1e-9) { call.Fail(std::string("This shape has no ") + which + " that could be changed"); return 1.0; }
            return wanted / now;
        };
        const double sx = factor(width, b.width, "width"), sy = factor(height, b.height, "height");
        if (!call.Failed()) ScaleBy(call, sx, sy, Point2Dd(b.x, b.y));
    }

    void TurnBy(Call& call, double degrees, const Point2Dd& about) {
        if (!WithinReach(call, { about.x, about.y })) return;
        Edit();
        RotateElements({ element }, -std::remainder(degrees, 360.0) / kDegreesPerRadian, about);
    }

    Point2Dd Middle() const { const Rect2Dd b = Box(); return Point2Dd(b.x + b.width / 2, b.y + b.height / 2); }

    // ----- paint -----
    void SetFill(const Value& v) {
        Edit();
        ForEachLeaf(element, [&v](VectorElement& e) {
            if (v.IsNull()) e.Style.Fill.reset();
            else e.Style.Fill = v.ColorValue();
            if (auto* t = dynamic_cast<VectorText*>(&e)) for (auto& span : t->Spans) span.Style.FillColor.reset();
        });
    }

    // The line of a shape that had none is the one the panels show, or a
    // plain one (document.plainStyle).
    void GiveLine(VectorElement& e) const {
        if (e.Style.Stroke) return;
        if (session->plainStyle) { e.Style.Stroke = ArtScriptWords::PlainLine(); return; }
        const ArtCreatorWindow& w = *session->window;
        StrokeData line;
        line.Fill = w.lineColour;
        line.Width = w.toolOptions.strokeWidth > 0 ? w.toolOptions.strokeWidth : 1.0f;
        ArtLineGallery::ApplyToStroke(line, w.toolOptions);
        e.Style.Stroke = line;
    }

    void SetLine(const Value& v) {
        Edit();
        ForEachLeaf(element, [&](VectorElement& e) {
            if (v.IsNull()) { e.Style.Stroke.reset(); return; }
            GiveLine(e);
            e.Style.Stroke->Fill = v.ColorValue();
        });
    }

    void SetLineWidth(Call& call, double width) {
        if (width < 0 || width > 10000) { call.Fail("A line is 0 to 10000 points wide"); return; }
        Edit();
        ForEachLeaf(element, [&](VectorElement& e) {
            if (width <= 0) { e.Style.Stroke.reset(); return; }
            GiveLine(e);
            ArtLineGallery::SetWidth(*e.Style.Stroke, static_cast<float>(width));
        });
    }

    // What the line gallery holds: dashes, arrowheads, a line that tapers, a
    // brush. `name` is one of `names`; `set` puts its number into the style.
    void SetLineStyle(Call& call, const std::string& name, const std::vector<std::string>& names, const std::function<void(ArtLineGallery::LineStyle&, int)>& set) {
        const int at = Choice(call, name, names);
        if (at < 0) return;
        ChangeLineStyle([&set, at](ArtLineGallery::LineStyle& style) { set(style, at); });
    }
    void ChangeLineStyle(const std::function<void(ArtLineGallery::LineStyle&)>& change) {
        Edit();
        ForEachLeaf(element, [&](VectorElement& e) {
            GiveLine(e);
            ArtLineGallery::LineStyle style;
            ArtLineGallery::Read(*e.Style.Stroke, style);
            change(style);
            ArtLineGallery::Apply(*e.Style.Stroke, style);
        });
    }
    ArtLineGallery::LineStyle LineStyleHere() const {
        ArtLineGallery::LineStyle style;
        const auto* e = FirstLeaf(element);
        if (e && e->Style.Stroke) ArtLineGallery::Read(*e->Style.Stroke, style);
        return style;
    }
    static std::string WordFor(const std::vector<std::string>& names, int index) {
        return index >= 0 && index < static_cast<int>(names.size()) ? names[static_cast<size_t>(index)] : std::string("own");
    }

    // Colours running across, from one point of the page to another.
    void SetGradient(Call& call, bool radial, const Point2Dd& from, const Point2Dd& to, const Value& colours) {
        if (!WithinReach(call, { from.x, from.y, to.x, to.y })) return;
        std::vector<GradientStop> stops;
        const auto& items = colours.ListValue()->items;
        if (items.size() < 2) { call.Fail("A gradient runs through at least 2 colours"); return; }
        for (size_t i = 0; i < items.size(); ++i) {
            Value colour = items[i], position = Value(static_cast<double>(i) / static_cast<double>(items.size() - 1));
            if (colour.IsList() && colour.ListValue()->items.size() == 2) {
                position = colour.ListValue()->items[0];
                colour = colour.ListValue()->items[1];
            }
            Value c, p;
            if (!UltraScriptConvert(colour, Type::Color, c) || !UltraScriptConvert(position, Type::Real, p) || p.Number() < 0 || p.Number() > 1) {
                call.Fail("The colours of a gradient are a list of colours or of [position, colour], the position from 0 to 1: not " + items[i].ToText());
                return;
            }
            stops.push_back({ p.Number(), c.ColorValue() });
        }
        std::stable_sort(stops.begin(), stops.end(), [](const GradientStop& a, const GradientStop& b) { return a.position < b.position; });
        Edit();
        ForEachLeaf(element, [&](VectorElement& e) { ArtToolHelpers::SetGradient(e, radial, from, to, stops); });
    }

    // ----- text -----
    VectorText* TextHere(Call& call) {
        if (!Here(call)) return nullptr;
        auto* t = dynamic_cast<VectorText*>(element.get());
        if (!t) call.Fail("This is a " + KindOf(*element) + ", not a text");
        return t;
    }

    // Behind the element's own Id, everything that points at it.
    void Rename(const std::string& name) {
        Edit();
        const auto follow = [this, &name](std::string& reference) {
            if (reference == id) reference = name;
            else if (reference == "#" + id) reference = "#" + name;
        };
        for (const auto& e : AllElements(*page)) {
            if (auto* use = dynamic_cast<VectorUse*>(e.get())) follow(use->Reference);
            if (auto* onPath = dynamic_cast<VectorTextPath*>(e.get())) follow(onPath->Data.PathReference);
        }
        auto& ids = session->IdsOf(*page);
        ids.erase(id);
        ids.insert(name);
        ReserveId(name);        // the tools must not come to it by counting
        element->Id = id = name;
    }

    static const UltraScriptClassOf<ShapeObject>& Class() {
        static const auto described = Describe();
        return described;
    }

private:
    using Read = std::function<Value(ShapeObject&)>;
    using Write = std::function<void(ShapeObject&, const Value&, Call&)>;

    static UltraScriptClassOf<ShapeObject> Describe() {
        UltraScriptClassOf<ShapeObject> c("Shape", "Something drawn: a rectangle, a path, a text, a picture, a group.");
        const auto property = [&c](const char* name, TypeRef type, const std::string& text, Read get, Write set = nullptr) {
            std::function<void(ShapeObject&, const Value&, Call&)> write;
            if (set) write = [set](ShapeObject& s, const Value& v, Call& call) { if (s.Here(call)) set(s, v, call); };
            c.Property(name, std::move(type), text, [get](ShapeObject& s, Call& call) { return s.Here(call) ? get(s) : Value(); }, write);
        };
        const auto command = [&c](const char* name, const char* text, std::vector<UltraScriptParameter> parameters, TypeRef result,
                                  std::function<Value(ShapeObject&, Call&)> run) -> UltraScriptClassOf<ShapeObject>& {
            return c.Command(name, text, std::move(parameters), std::move(result), [run](ShapeObject& s, Call& call) { return s.Here(call) ? run(s, call) : Value(); });
        };

        property("name", Type::String, "Its name, one of its kind on the page: document.shape(name) finds it. Saved with the drawing.",
                 [](ShapeObject& s) { return Value(s.id); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     const std::string& name = v.Text();
                     if (name == s.id) return;
                     if (name.empty() || name.find_first_of(" \t\r\n\"'<>&#()") != std::string::npos) { call.Fail("A name has no spaces, quotes, brackets, < > & or #"); return; }
                     if (s.session->IdsOf(*s.page).count(name)) { call.Fail("There is already something called " + name + " on this page"); return; }
                     s.Rename(name);
                 });
        property("kind", Type::String, "\"rectangle\", \"circle\", \"ellipse\", \"line\", \"polyline\", \"polygon\", \"path\", \"text\", \"picture\", \"group\", \"clipview\", \"blend\" or \"mould\".",
                 [](ShapeObject& s) { return Value(KindOf(*s.element)); });
        property("layer", TypeRef::Object("Layer"), "The layer it is on.", [](ShapeObject& s) { return s.session->Layer(LayerOf(s.element), s.page); });

        property("x", Type::Real, "Its left edge, in points from the page's. Without the thickness of its line, as all its measures.",
                 [](ShapeObject& s) { return Value(s.Box().x); }, [](ShapeObject& s, const Value& v, Call& call) { s.MoveBy(call, v.Number() - s.Box().x, 0); });
        property("y", Type::Real, "Its top edge, in points down from the page's.",
                 [](ShapeObject& s) { return Value(s.Box().y); }, [](ShapeObject& s, const Value& v, Call& call) { s.MoveBy(call, 0, v.Number() - s.Box().y); });
        property("width", Type::Real, "Its width in points. Set, it grows to the right.",
                 [](ShapeObject& s) { return Value(s.Box().width); }, [](ShapeObject& s, const Value& v, Call& call) { s.SetSize(call, v.Number(), std::max(s.Box().height, 1e-12)); });
        property("height", Type::Real, "Its height in points. Set, it grows down.",
                 [](ShapeObject& s) { return Value(s.Box().height); }, [](ShapeObject& s, const Value& v, Call& call) { s.SetSize(call, std::max(s.Box().width, 1e-12), v.Number()); });
        property("centerX", Type::Real, "The middle between its left and right edge.",
                 [](ShapeObject& s) { return Value(s.Middle().x); }, [](ShapeObject& s, const Value& v, Call& call) { s.MoveBy(call, v.Number() - s.Middle().x, 0); });
        property("centerY", Type::Real, "The middle between its top and bottom edge.",
                 [](ShapeObject& s) { return Value(s.Middle().y); }, [](ShapeObject& s, const Value& v, Call& call) { s.MoveBy(call, 0, v.Number() - s.Middle().y); });
        property("bounds", Type::Rect, "Its box: x, y, width and height.", [](ShapeObject& s) { return Value(s.Box()); });
        property("paintBounds", Type::Rect, "The box of all it paints, its line included: what the option bar shows and Align uses.",
                 [](ShapeObject& s) { return Value(PaintBounds(s.element)); });
        property("rotation", Type::Real, "The angle it is turned by, in degrees anticlockwise. Set, it turns about its middle.",
                 [](ShapeObject& s) { return Value(AngleOf(s.element)); },
                 [](ShapeObject& s, const Value& v, Call& call) { s.TurnBy(call, v.Number() - AngleOf(s.element), s.Middle()); });

        property("fill", TypeRef(Type::Color).OrNull(), "Its fill colour; null without one, and for a gradient or a picture (see fillKind). Of a group: of its first shape, set for all.",
                 [](ShapeObject& s) { const auto* e = FirstLeaf(s.element); return e ? ColourOf(e->Style.Fill) : Value(); },
                 [](ShapeObject& s, const Value& v, Call&) { s.SetFill(v); });
        property("fillKind", Type::String, "\"none\", \"color\", \"gradient\" or \"pattern\".",
                 [](ShapeObject& s) { const auto* e = FirstLeaf(s.element); return Value(e ? FillKindOf(e->Style.Fill) : std::string("none")); });
        property("line", TypeRef(Type::Color).OrNull(), "The colour of its line; null without a line. Of a group: of its first shape, set for all.",
                 [](ShapeObject& s) { const auto* e = FirstLeaf(s.element); return e && e->Style.Stroke ? ColourOf(e->Style.Stroke->Fill) : Value(); },
                 [](ShapeObject& s, const Value& v, Call&) { s.SetLine(v); });
        property("lineWidth", Type::Real, "The width of its line in points; 0 takes the line away.",
                 [](ShapeObject& s) { const auto* e = FirstLeaf(s.element); return Value(e && e->Style.Stroke ? static_cast<double>(e->Style.Stroke->Width) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) { s.SetLineWidth(call, v.Number()); });
        const auto lineStyle = [&property](const char* name, const std::string& text, const std::vector<std::string>& names, int ArtLineGallery::LineStyle::* part) {
            property(name, Type::String, text + ": " + OneOf(names) + ".",
                     [&names, part](ShapeObject& s) { return Value(WordFor(names, s.LineStyleHere().*part)); },
                     [&names, part](ShapeObject& s, const Value& v, Call& call) { s.SetLineStyle(call, v.Text(), names, [part](ArtLineGallery::LineStyle& style, int at) { style.*part = at; }); });
        };
        lineStyle("dash", "The dashes of its line", ArtScriptWords::Dashes(), &ArtLineGallery::LineStyle::dash);
        lineStyle("startArrow", "The arrowhead where its line begins", ArtScriptWords::Arrowheads(), &ArtLineGallery::LineStyle::startArrow);
        lineStyle("endArrow", "The arrowhead where its line ends", ArtScriptWords::Arrowheads(), &ArtLineGallery::LineStyle::endArrow);
        property("arrowSize", Type::Real, "How big its arrowheads are: 1 is the usual size for the line's width.",
                 [](ShapeObject& s) { return Value(static_cast<double>(s.LineStyleHere().arrowScale)); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (v.Number() <= 0 || v.Number() > 100) { call.Fail("The size of an arrowhead goes from more than 0 to 100"); return; }
                     s.ChangeLineStyle([&v](ArtLineGallery::LineStyle& style) { style.arrowScale = static_cast<float>(v.Number()); });
                 });
        lineStyle("lineProfile", "How the width of its line runs", ArtScriptWords::Profiles(), &ArtLineGallery::LineStyle::profile);
        lineStyle("brush", "What is stamped along it in place of a plain line", ArtScriptWords::Brushes(), &ArtLineGallery::LineStyle::brush);
        property("feather", Type::Real, "How far its edges fade out, in points; 0 leaves them sharp.",
                 [](ShapeObject& s) { return Value(s.element->Effects.Feather ? static_cast<double>(s.element->Effects.Feather->Radius) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (v.Number() < 0 || v.Number() > 1000) { call.Fail("Edges fade out over 0 to 1000 points"); return; }
                     s.Edit();
                     if (v.Number() > 0) s.element->Effects.Feather = FeatherEffect{ static_cast<float>(v.Number()) };
                     else s.element->Effects.Feather.reset();
                 });
        property("opacity", Type::Real, "How solid it is: 0 (clear) to 1.",
                 [](ShapeObject& s) { return Value(static_cast<double>(s.element->Style.Opacity)); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (v.Number() < 0 || v.Number() > 1) { call.Fail("The opacity goes from 0 to 1"); return; }
                     s.Edit();
                     s.element->Style.Transparency.reset();       // one level for all of it, not a ramp
                     s.element->Style.Opacity = static_cast<float>(v.Number());
                 });
        property("visible", Type::Boolean, "Whether it is shown.", [](ShapeObject& s) { return Value(s.element->Style.Visible); },
                 [](ShapeObject& s, const Value& v, Call&) { s.Edit(); s.element->Style.Visible = v.Boolean(); });
        property("selected", Type::Boolean, "Whether it is selected.",
                 [](ShapeObject& s) { const auto ids = s.session->window->selection->Ids(); return Value(std::find(ids.begin(), ids.end(), s.id) != ids.end()); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     ArtCreatorWindow& w = *s.session->window;
                     if (s.page != w.document) { call.Fail("Only a shape of the page shown can be selected"); return; }
                     w.selection->Rebind(*w.document);
                     if (v.Boolean()) w.selection->Add(s.element);
                     else w.selection->Remove(s.element);
                 });

        property("cornerRadius", Type::Real, "The radius of a rectangle's corners, in points; 0 for other shapes.",
                 [](ShapeObject& s) { const auto* r = dynamic_cast<VectorRect*>(s.element.get()); return Value(r ? static_cast<double>(r->RadiusX) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* r = dynamic_cast<VectorRect*>(s.element.get());
                     if (!r) { call.Fail("Only a rectangle has corners to round, not a " + KindOf(*s.element)); return; }
                     const double most = std::min(r->Bounds.width, r->Bounds.height) / 2;
                     s.Edit();
                     r->RadiusX = r->RadiusY = static_cast<float>(std::clamp(v.Number(), 0.0, std::max(0.0, most)));
                 });
        property("text", Type::String, "The words of a text; \"\" for other shapes. Set, they all take the text's own style.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? ArtScriptWords::TextOf(*t) : std::string()); },
                 [](ShapeObject& s, const Value& v, Call& call) { if (auto* t = s.TextHere(call)) { s.Edit(); ArtScriptWords::SetText(*t, v.Text()); } });
        property("fontFamily", Type::String, "The font of a text.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? t->BaseStyle.FontFamily : std::string()); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (auto* t = s.TextHere(call)) { s.Edit(); ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.FontFamily = v.Text(); }); }
                 });
        property("fontSize", Type::Real, "The size of a text in points.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? static_cast<double>(t->BaseStyle.FontSize) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* t = s.TextHere(call);
                     if (!t) return;
                     if (v.Number() < 0.1 || v.Number() > 10000) { call.Fail("A text is 0.1 to 10000 points high"); return; }
                     s.Edit();
                     ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.FontSize = static_cast<float>(v.Number()); });
                 });
        property("bold", Type::Boolean, "Whether a text is bold.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t && t->BaseStyle.Weight == FontWeight::Bold); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (auto* t = s.TextHere(call)) { s.Edit(); ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.Weight = v.Boolean() ? FontWeight::Bold : FontWeight::Normal; }); }
                 });
        property("italic", Type::Boolean, "Whether a text is italic.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t && t->BaseStyle.Slant == FontSlant::Italic); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (auto* t = s.TextHere(call)) { s.Edit(); ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.Slant = v.Boolean() ? FontSlant::Italic : FontSlant::Normal; }); }
                 });

        property("underline", Type::Boolean, "Whether a text is underlined.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t && t->BaseStyle.Underline); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     if (auto* t = s.TextHere(call)) { s.Edit(); ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.Underline = v.Boolean(); }); }
                 });
        property("align", Type::String, "Which way a text runs from the place it begins at: " + OneOf(ArtScriptWords::Alignments()) + ".",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? WordFor(ArtScriptWords::Alignments(), static_cast<int>(t->BaseStyle.Anchor)) : std::string()); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* t = s.TextHere(call);
                     const int at = t ? Choice(call, v.Text(), ArtScriptWords::Alignments()) : -1;
                     if (at < 0) return;
                     s.Edit();
                     ArtScriptWords::Restyle(*t, [at](VectorTextStyle& st) { st.Anchor = static_cast<TextAnchor>(at); });
                 });
        property("letterSpacing", Type::Real, "What is added between the letters of a text, in points.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? static_cast<double>(t->BaseStyle.LetterSpacing) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* t = s.TextHere(call);
                     if (!t) return;
                     if (std::fabs(v.Number()) > 1000) { call.Fail("The letters are at most 1000 points apart"); return; }
                     s.Edit();
                     ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.LetterSpacing = static_cast<float>(v.Number()); });
                 });
        property("lineSpacing", Type::Real, "From one line of a text to the next, in heights of its letters: 1.2 is usual.",
                 [](ShapeObject& s) { const auto* t = dynamic_cast<VectorText*>(s.element.get()); return Value(t ? static_cast<double>(t->BaseStyle.LineHeight) : 0.0); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* t = s.TextHere(call);
                     if (!t) return;
                     if (v.Number() < 0.1 || v.Number() > 100) { call.Fail("The lines are 0.1 to 100 heights apart"); return; }
                     s.Edit();
                     ArtScriptWords::Restyle(*t, [&v](VectorTextStyle& st) { st.LineHeight = static_cast<float>(v.Number()); });
                 });
        property("data", Type::String, "The data of a path, as document.path() takes it; \"\" for other shapes. In the path's own measures: as it was before it was moved, turned or scaled.",
                 [](ShapeObject& s) { const auto* p = dynamic_cast<VectorPath*>(s.element.get()); return Value(p ? ArtScriptWords::DataOf(p->Path) : std::string()); },
                 [](ShapeObject& s, const Value& v, Call& call) {
                     auto* p = dynamic_cast<VectorPath*>(s.element.get());
                     if (!p) { call.Fail("Only a path has data, not a " + KindOf(*s.element) + ": convertToPath() makes one of it"); return; }
                     const PathData read = ParsePathString(v.Text());
                     if (read.commands.size() < 2) { call.Fail("This is no path data: it reads like \"M 10 10 L 50 10 L 30 40 Z\""); return; }
                     const Rect2Dd b = read.GetBounds();
                     if (!WithinReach(call, { b.x, b.y, b.x + b.width, b.y + b.height })) return;
                     s.Edit();
                     p->Path = read;
                 });

        property("shapes", TypeRef::ListOf("Shape"), "The shapes in a group, the one at the back first; an empty list for other shapes.",
                 [](ShapeObject& s) { const auto* g = dynamic_cast<VectorGroup*>(s.element.get()); return s.session->Shapes(g ? g->Children : std::vector<ElementPtr>(), s.page); });

        const TypeRef shape = TypeRef::Object("Shape");
        command("move", "Moves it, in points.", {{"dx", Type::Real, "To the right"}, {"dy", Type::Real, "Down"}}, shape,
                [](ShapeObject& s, Call& call) { s.MoveBy(call, call[0].Number(), call[1].Number()); return s.Itself(); }).Spoken("by");
        command("moveTo", "Moves its top left corner to a place on the page.", {{"x", Type::Real, "From the left edge of the page"}, {"y", Type::Real, "Down from its top"}}, shape,
                [](ShapeObject& s, Call& call) { const Rect2Dd b = s.Box(); s.MoveBy(call, call[0].Number() - b.x, call[1].Number() - b.y); return s.Itself(); });
        command("resize", "Makes it that wide and high; its top left corner stays.", {{"width", Type::Real, "In points"}, {"height", Type::Real, "In points"}}, shape,
                [](ShapeObject& s, Call& call) { s.SetSize(call, call[0].Number(), call[1].Number()); return s.Itself(); }).Spoken("to");
        command("scale", "Scales it: 2 is twice as big. A negative number mirrors.",
                {{"factor", Type::Real, "Sideways, and up and down when it is alone"}, {"factorY", Type::Real, "Up and down", true},
                 {"about", Type::Point, "The point that stays; its middle when left out", true}}, shape, [](ShapeObject& s, Call& call) {
                    const double sx = call[0].Number(), sy = call.Has(1) ? call[1].Number() : sx;
                    if (sx == 0 || sy == 0) return call.Fail("Scaled by 0 nothing would be left of it");
                    s.ScaleBy(call, sx, sy, call.Has(2) ? call[2].PointValue() : s.Middle());
                    return s.Itself();
                }).Spoken("by");
        command("rotate", "Turns it, in degrees anticlockwise.", {{"degrees", Type::Real, "The angle"}, {"about", Type::Point, "The point that stays; its middle when left out", true}}, shape,
                [](ShapeObject& s, Call& call) { s.TurnBy(call, call[0].Number(), call.Has(1) ? call[1].PointValue() : s.Middle()); return s.Itself(); }).Spoken("by");
        command("skew", "Slants it sideways about its middle, in degrees.", {{"degrees", Type::Real, "-89 to 89"}}, shape, [](ShapeObject& s, Call& call) {
            if (std::fabs(call[0].Number()) > 89) return call.Fail("A slant goes from -89 to 89 degrees");
            s.Edit();
            SkewElements({ s.element }, -call[0].Number() / kDegreesPerRadian, 0, s.Middle());
            return s.Itself();
        }).Spoken("by");
        const char* colours = "The colours it runs through: a list of them, or of [position, colour] with the position from 0 to 1";
        command("linearGradient", "Fills it with colours that run from one point of the page to another.",
                {{"from", Type::Point, "Where the first colour is"}, {"to", Type::Point, "Where the last one is"}, {"colors", Type::List, colours}}, shape,
                [](ShapeObject& s, Call& call) { s.SetGradient(call, false, call[0].PointValue(), call[1].PointValue(), call[2]); return s.Itself(); });
        command("radialGradient", "Fills it with colours that run in rings from a point outwards.",
                {{"center", Type::Point, "Where the first colour is"}, {"edge", Type::Point, "A point of the ring that has the last one"}, {"colors", Type::List, colours}}, shape,
                [](ShapeObject& s, Call& call) { s.SetGradient(call, true, call[0].PointValue(), call[1].PointValue(), call[2]); return s.Itself(); });
        command("shadow", "Gives it a shadow, or changes the one it has.",
                {{"dx", Type::Real, "How far to the right the shadow lies"}, {"dy", Type::Real, "How far down"}, {"blur", Type::Real, "How soft its edge is, in points", true},
                 {"darkness", Type::Real, "0 to 1", true}, {"color", Type::Color, "Its colour", true}, {"kind", Type::String, "How it falls: " + OneOf(ArtScriptWords::Shadows()), true}}, shape,
                [](ShapeObject& s, Call& call) {
                    if (!WithinReach(call, { call[0].Number(), call[1].Number() })) return Value();
                    if (call.Has(2) && (call[2].Number() < 0 || call[2].Number() > 1000)) return call.Fail("The blur of a shadow goes from 0 to 1000 points");
                    if (call.Has(3) && (call[3].Number() < 0 || call[3].Number() > 1)) return call.Fail("The darkness of a shadow goes from 0 to 1");
                    const int kind = call.Has(5) ? Choice(call, call[5].Text(), ArtScriptWords::Shadows()) : 0;
                    if (kind < 0) return Value();
                    s.Edit();
                    ShadowEffect shadow = s.element->Effects.Shadow.value_or(ShadowEffect());
                    shadow.Offset = Point2Dd(call[0].Number(), call[1].Number());
                    if (call.Has(2)) shadow.Blur = static_cast<float>(call[2].Number());
                    if (call.Has(3)) shadow.Darkness = static_cast<float>(call[3].Number());
                    if (call.Has(4)) shadow.Colour = call[4].ColorValue();
                    if (call.Has(5)) shadow.Kind = static_cast<ShadowKind>(kind);
                    s.element->Effects.Shadow = shadow;
                    return s.Itself();
                }).Spoken("by");
        command("removeShadow", "Takes its shadow away.", {}, shape, [](ShapeObject& s, Call&) { s.Edit(); s.element->Effects.Shadow.reset(); return s.Itself(); });
        command("duplicate", "A copy of it, in front of it.", {{"dx", Type::Real, "How far to the right of it", true}, {"dy", Type::Real, "How far below", true}}, shape,
                [](ShapeObject& s, Call& call) {
                    const double dx = call[0].Number(), dy = call[1].Number();
                    const Rect2Dd b = s.Box();
                    if (!WithinReach(call, { b.x + dx, b.y + dy, b.x + b.width + dx, b.y + b.height + dy })) return Value();
                    if (!s.session->RoomForMore(call)) return Value();
                    s.session->IdsOf(*s.page);      // read before the copy, which may repeat one
                    s.Edit();
                    const auto copies = DuplicateElements({ s.element }, dx, dy);
                    if (copies.empty()) return call.Fail("This shape cannot be copied");
                    s.session->NameNew(*s.page, copies.front());
                    return s.session->Shape(copies.front(), s.page);
                }).Spoken("by");
        command("delete", "Takes it out of the drawing.", {}, Type::Void, [](ShapeObject& s, Call&) {
            s.Edit();
            s.session->window->selection->Remove(s.element);
            s.session->ForgetNames(*s.page, s.element);
            DeleteElements({ s.element });
            return Value();
        });
        const auto order = [&command, &shape](const char* name, const char* text, ZOrderMove move) {
            command(name, text, {}, shape, [move](ShapeObject& s, Call&) { s.Edit(); ReorderElements({ s.element }, move); return s.Itself(); });
        };
        order("toFront", "In front of all others of its layer or group.", ZOrderMove::ToFront);
        order("toBack", "Behind all others of its layer or group.", ZOrderMove::ToBack);
        order("forward", "One further to the front.", ZOrderMove::Forward);
        order("backward", "One further to the back.", ZOrderMove::Backward);
        command("moveToLayer", "Moves it to another layer, in front there.", {{"layer", TypeRef::Object("Layer"), "The layer"}}, shape, [](ShapeObject& s, Call& call) {
            auto& to = static_cast<LayerObject&>(*call[0].ObjectValue());
            if (!to.Here(call)) return Value();
            if (to.page != s.page) return call.Fail("This layer is on another page");
            s.Edit();
            ReparentElement(s.element, to.layer, -1);
            return s.Itself();
        });
        command("ungroup", "Takes a group apart and returns its shapes.", {}, TypeRef::ListOf("Shape"), [](ShapeObject& s, Call& call) {
            if (!IsGroupType(s.element->Type)) return call.Fail("This is a " + KindOf(*s.element) + ", not a group");
            s.Edit();
            s.session->window->selection->Remove(s.element);
            s.session->IdsOf(*s.page).erase(s.id);
            return s.session->Shapes(UngroupElements({ s.element }), s.page);
        });
        command("convertToPath", "Turns a rectangle, a circle ... into a path of the same look.", {}, shape, [](ShapeObject& s, Call& call) {
            if (!OutlineOf(*s.element)) return call.Fail("A " + KindOf(*s.element) + " cannot become a path");
            s.Edit();
            if (auto path = ConvertToPath(s.element)) s.element = path;
            return s.Itself();
        });
        return c;
    }

    Value Itself() const { return Value(std::static_pointer_cast<IUltraScriptable>(std::make_shared<ShapeObject>(*this))); }
};

UltraScriptValue ArtCreatorScriptHost::Session::Shape(const ElementPtr& e, const std::shared_ptr<VectorDocument>& page) {
    auto o = std::make_shared<ShapeObject>();
    o->session = shared_from_this();
    o->page = page;
    o->element = e;
    o->id = e->Id;
    return Value(std::static_pointer_cast<IUltraScriptable>(o));
}

UltraScriptValue ArtCreatorScriptHost::Session::Layer(const std::shared_ptr<VectorLayer>& layer, const std::shared_ptr<VectorDocument>& page) {
    if (!layer) return Value();
    auto o = std::make_shared<LayerObject>();
    o->session = shared_from_this();
    o->page = page;
    o->layer = layer;
    o->id = layer->Id;
    return Value(std::static_pointer_cast<IUltraScriptable>(o));
}

bool ArtCreatorScriptHost::Session::Elements(Call& call, const Value& list, std::vector<ElementPtr>& out) {
    for (const auto& item : list.ListValue()->items) {
        auto& shape = static_cast<ShapeObject&>(*item.ObjectValue());        // the declared type has checked it
        if (!shape.Here(call)) return false;
        if (shape.page != window->document) { call.Fail("The shape " + shape.id + " is on another page than the one shown"); return false; }
        if (std::find(out.begin(), out.end(), shape.element) == out.end()) out.push_back(shape.element);
    }
    return true;
}

// ===========================================================================
// THE DOCUMENT
// ===========================================================================

struct ArtCreatorScriptHost::DocumentObject : IUltraScriptable {
    std::shared_ptr<Session> session;

    std::string GetScriptName() const override {
        return session && session->window ? session->window->TabTitle(session->window->activeDrawing) : std::string();
    }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }
    ArtCreatorWindow& Window() { return *session->window; }
    std::shared_ptr<VectorDocument> Page() { return session->window->document; }

    static std::vector<ElementPtr> TopShapes(const VectorDocument& page) {
        std::vector<ElementPtr> all;
        for (const auto& layer : page.Layers) if (layer) all.insert(all.end(), layer->Children.begin(), layer->Children.end());
        return all;
    }

    Value Find(const std::string& name) {
        const auto page = Page();
        const auto found = page->FindElementById(name);
        // Not a layer, nor a definition no layer shows.
        return found && found->Type != VectorElementType::Layer && LayerOf(found) ? session->Shape(found, page) : Value();
    }

    static const UltraScriptClassOf<DocumentObject>& Class() {
        static const auto described = Describe();
        return described;
    }

private:
    static UltraScriptClassOf<DocumentObject> Describe() {
        UltraScriptClassOf<DocumentObject> c("Document", "The drawing shown: its pages, and the layers and shapes of the page shown. Lengths are in points, 72 to the inch; mm(10), cm(1), inch(1) and px(16) are lengths in other units. x goes to the right, y down.");
        using Read = std::function<Value(DocumentObject&)>;
        using Write = std::function<void(DocumentObject&, const Value&, Call&)>;
        const auto alive = [](DocumentObject& d, Call& call) {
            if (d.session && d.session->window && d.session->window->document) return true;
            call.Fail("The script has ended");
            return false;
        };
        const auto property = [&c, alive](const char* name, TypeRef type, const char* text, Read get, Write set = nullptr) {
            Write write;
            if (set) write = [set, alive](DocumentObject& d, const Value& v, Call& call) { if (alive(d, call)) set(d, v, call); };
            c.Property(name, std::move(type), text, [get, alive](DocumentObject& d, Call& call) { return alive(d, call) ? get(d) : Value(); }, write);
        };
        const auto command = [&c, alive](const char* name, const char* text, std::vector<UltraScriptParameter> parameters, TypeRef result,
                                         std::function<Value(DocumentObject&, Call&)> run) -> UltraScriptClassOf<DocumentObject>& {
            return c.Command(name, text, std::move(parameters), std::move(result), [run, alive](DocumentObject& d, Call& call) { return alive(d, call) ? run(d, call) : Value(); });
        };
        const TypeRef shape = TypeRef::Object("Shape");

        property("name", Type::String, "The name on its tab.", [](DocumentObject& d) { return Value(d.GetScriptName()); });
        property("modified", Type::Boolean, "Whether it has changes that are not saved.", [](DocumentObject& d) { return Value(d.Window().modified); });
        property("width", Type::Real, "The width of the page.", [](DocumentObject& d) { return Value(static_cast<double>(d.Page()->Size.width)); });
        property("height", Type::Real, "The height of the page.", [](DocumentObject& d) { return Value(static_cast<double>(d.Page()->Size.height)); });
        property("pageCount", Type::Integer, "How many pages it has.", [](DocumentObject& d) { return Value(d.Window().PageCount()); });
        property("pageNumber", Type::Integer, "The page shown, the first being 1. Set, it shows another.",
                 [](DocumentObject& d) { return Value(d.Window().ActivePageIndex() + 1); },
                 [](DocumentObject& d, const Value& v, Call& call) {
                     const int64_t n = v.Integer();
                     if (n < 1 || n > d.Window().PageCount()) { call.Fail("There is no page " + std::to_string(n) + ": the drawing has " + std::to_string(d.Window().PageCount())); return; }
                     d.Window().ShowPage(static_cast<int>(n) - 1);
                 });
        property("plainStyle", Type::Boolean, "Whether what the script draws from here on is plain - a black line 1 point wide, no fill, black upright text - in place of the colours, line and font the panels show: the drawing is then the same whatever they show. False when a script starts.",
                 [](DocumentObject& d) { return Value(d.session->plainStyle); }, [](DocumentObject& d, const Value& v, Call&) { d.session->plainStyle = v.Boolean(); });
        property("layers", TypeRef::ListOf("Layer"), "The layers of the page, the one at the back first.", [](DocumentObject& d) {
            std::vector<Value> items;
            const auto page = d.Page();
            for (const auto& l : page->Layers) if (l) items.push_back(d.session->Layer(l, page));
            return Value::List(std::move(items));
        });
        property("activeLayer", TypeRef::Object("Layer"), "The layer new shapes go on.",
                 [](DocumentObject& d) { return d.session->Layer(d.Window().ActiveLayer(), d.Page()); },
                 [](DocumentObject& d, const Value& v, Call& call) {
                     auto& layer = static_cast<LayerObject&>(*v.ObjectValue());
                     if (!layer.Here(call)) return;
                     if (layer.page != d.Page()) { call.Fail("This layer is on another page"); return; }
                     d.Window().activeLayerIndex = layer.Index();
                 });
        property("shapes", TypeRef::ListOf("Shape"), "The shapes of the page on all its layers, the one at the back first. A group is one shape.",
                 [](DocumentObject& d) { return d.session->Shapes(TopShapes(*d.Page()), d.Page()); });
        property("selection", TypeRef::ListOf("Shape"), "The selected shapes, in the order they were selected.",
                 [](DocumentObject& d) { d.Window().selection->Rebind(*d.Page()); return d.session->Shapes(d.Window().selection->Elements(), d.Page()); },
                 [](DocumentObject& d, const Value& v, Call& call) {
                     std::vector<ElementPtr> elements;
                     if (d.session->Elements(call, v, elements)) d.Window().selection->Set(elements);
                 });

        // ----- drawing -----
        command("rectangle", "Draws a rectangle. Like every new shape it goes on the active layer, in the colours and with the line the panels show.",
                {{"x", Type::Real, "Its left edge"}, {"y", Type::Real, "Its top edge"}, {"width", Type::Real, "Its width"}, {"height", Type::Real, "Its height"},
                 {"cornerRadius", Type::Real, "Of rounded corners", true}}, shape, [](DocumentObject& d, Call& call) {
                    const double x = call[0].Number(), y = call[1].Number(), w = call[2].Number(), h = call[3].Number();
                    if (w <= 0 || h <= 0) return call.Fail("A rectangle must be wider and higher than 0");
                    if (!WithinReach(call, { x, y, x + w, y + h })) return Value();
                    auto r = std::make_shared<VectorRect>();
                    r->Bounds = Rect2Dd(x, y, w, h);
                    r->RadiusX = r->RadiusY = static_cast<float>(std::clamp(call[4].Number(), 0.0, std::min(w, h) / 2));
                    return d.session->AddDrawn(call, r);
                }).Making("at");
        command("circle", "Draws a circle.", {{"centerX", Type::Real, "Its middle"}, {"centerY", Type::Real, "Its middle"}, {"radius", Type::Real, "Its radius"}}, shape,
                [](DocumentObject& d, Call& call) {
                    const double x = call[0].Number(), y = call[1].Number(), r = call[2].Number();
                    if (r <= 0) return call.Fail("The radius of a circle must be more than 0");
                    if (!WithinReach(call, { x - r, y - r, x + r, y + r })) return Value();
                    auto e = std::make_shared<VectorEllipse>();      // as the Ellipse tool draws one
                    e->Center = Point2Dd(x, y);
                    e->RadiusX = e->RadiusY = static_cast<float>(r);
                    return d.session->AddDrawn(call, e);
                }).Making("at");
        command("ellipse", "Draws an ellipse.",
                {{"centerX", Type::Real, "Its middle"}, {"centerY", Type::Real, "Its middle"}, {"radiusX", Type::Real, "Half its width"}, {"radiusY", Type::Real, "Half its height"}}, shape,
                [](DocumentObject& d, Call& call) {
                    const double x = call[0].Number(), y = call[1].Number(), rx = call[2].Number(), ry = call[3].Number();
                    if (rx <= 0 || ry <= 0) return call.Fail("The radii of an ellipse must be more than 0");
                    if (!WithinReach(call, { x - rx, y - ry, x + rx, y + ry })) return Value();
                    auto e = std::make_shared<VectorEllipse>();
                    e->Center = Point2Dd(x, y);
                    e->RadiusX = static_cast<float>(rx);
                    e->RadiusY = static_cast<float>(ry);
                    return d.session->AddDrawn(call, e);
                }).Making("at");
        command("line", "Draws a straight line.", {{"x1", Type::Real, "Its start"}, {"y1", Type::Real, "Its start"}, {"x2", Type::Real, "Its end"}, {"y2", Type::Real, "Its end"}}, shape,
                [](DocumentObject& d, Call& call) {
                    if (!WithinReach(call, { call[0].Number(), call[1].Number(), call[2].Number(), call[3].Number() })) return Value();
                    auto l = std::make_shared<VectorLine>();
                    l->Start = Point2Dd(call[0].Number(), call[1].Number());
                    l->End = Point2Dd(call[2].Number(), call[3].Number());
                    return d.session->AddDrawn(call, l);
                }).Making("from");
        command("polyline", "Draws straight lines from point to point.", {{"points", Type::List, "[[x, y], [x, y], ...], at least two"}}, shape, [](DocumentObject& d, Call& call) {
            auto p = std::make_shared<VectorPolyline>();
            if (!PointsOf(call, call[0], 2, p->Points)) return Value();
            const Value made = d.session->AddDrawn(call, p);
            if (!call.Failed()) p->Style.Fill.reset();       // open: a line, not an area
            return made;
        }).Making("through");
        command("polygon", "Draws a closed shape with straight sides.", {{"points", Type::List, "Its corners: [[x, y], [x, y], ...], at least three"}}, shape, [](DocumentObject& d, Call& call) {
            auto p = std::make_shared<VectorPolygon>();
            return PointsOf(call, call[0], 3, p->Points) ? d.session->AddDrawn(call, p) : Value();
        }).Making("through");
        command("path", "Draws a path from SVG path data: M, L, H, V, C, S, Q, T, A and Z.", {{"data", Type::String, "\"M 10 10 L 50 10 L 30 40 Z\""}}, shape, [](DocumentObject& d, Call& call) {
            auto p = std::make_shared<VectorPath>();
            p->Path = ParsePathString(call[0].Text());
            if (p->Path.commands.size() < 2) return call.Fail("This is no path data: it reads like \"M 10 10 L 50 10 L 30 40 Z\"");
            const Rect2Dd b = p->GetBoundingBox();
            if (!WithinReach(call, { b.x, b.y, b.x + b.width, b.y + b.height })) return Value();
            return d.session->AddDrawn(call, p);
        }).Making("with");
        command("text", "Writes a text in the font the Text tool has.",
                {{"text", Type::String, "The words; \\n starts a new line"}, {"x", Type::Real, "Where it begins"}, {"y", Type::Real, "What its first line stands on"},
                 {"size", Type::Real, "In points", true}}, shape, [](DocumentObject& d, Call& call) {
                    const ArtToolOptions o = d.session->plainStyle ? ArtToolOptions() : d.Window().toolOptions;
                    if (call[0].Text().empty()) return call.Fail("A text needs words");
                    if (!WithinReach(call, { call[1].Number(), call[2].Number() })) return Value();
                    const double size = call.Has(3) ? call[3].Number() : std::max(1.0f, o.textSize);
                    if (size < 0.1 || size > 10000) return call.Fail("A text is 0.1 to 10000 points high");
                    auto t = std::make_shared<VectorText>();
                    t->Position = Point2Dd(call[1].Number(), call[2].Number());
                    t->BaseStyle.FontFamily = o.textFont;
                    t->BaseStyle.FontSize = static_cast<float>(size);
                    t->BaseStyle.Weight = o.textBold ? FontWeight::Bold : FontWeight::Normal;
                    t->BaseStyle.Slant = o.textItalic ? FontSlant::Italic : FontSlant::Normal;
                    t->Style.Fill = d.session->plainStyle ? Color(0, 0, 0, 255) : d.Window().fillColour;
                    ArtScriptWords::SetText(*t, call[0].Text());
                    return d.session->Add(call, t);
                }).Making("at");

        // ----- finding and arranging -----
        command("shape", "The shape of that name. The script ends with an error when there is none.", {{"name", Type::String, "Its name"}}, shape, [](DocumentObject& d, Call& call) {
            const Value found = d.Find(call[0].Text());
            return found.IsNull() ? call.Fail("There is no shape called " + call[0].Text() + " on this page") : found;
        });
        command("findShape", "The shape of that name, or null when there is none.", {{"name", Type::String, "Its name"}}, shape.OrNull(),
                [](DocumentObject& d, Call& call) { return d.Find(call[0].Text()); });
        command("layer", "The layer of that name. The script ends with an error when there is none.", {{"name", Type::String, "Its name"}}, TypeRef::Object("Layer"),
                [](DocumentObject& d, Call& call) {
                    const auto page = d.Page();
                    for (const auto& l : page->Layers) if (l && l->Name == call[0].Text()) return d.session->Layer(l, page);
                    return call.Fail("There is no layer called " + call[0].Text() + " on this page");
                });
        command("newLayer", "Adds a layer in front of the others and makes it the active one.", {{"name", Type::String, "Its name"}}, TypeRef::Object("Layer"),
                [](DocumentObject& d, Call& call) {
                    const auto page = d.Page();
                    auto& ids = d.session->IdsOf(*page);
                    d.session->Edit(page.get());
                    const auto layer = page->AddLayer(call[0].Text());
                    do { layer->Id = GenerateId("layer"); } while (ids.count(layer->Id));
                    ids.insert(layer->Id);
                    d.Window().activeLayerIndex = static_cast<int>(page->Layers.size()) - 1;
                    return d.session->Layer(layer, page);
                }).Making("");
        command("group", "Makes one group of several shapes.", {{"shapes", TypeRef::ListOf("Shape"), "The shapes"}}, shape, [](DocumentObject& d, Call& call) {
            std::vector<ElementPtr> elements;
            if (!d.session->Elements(call, call[0], elements)) return Value();
            if (elements.empty()) return call.Fail("There is nothing to group: the list is empty");
            for (const auto& e : elements)
                for (auto up = ParentOf(e); up; up = ParentOf(up))
                    if (std::find(elements.begin(), elements.end(), std::static_pointer_cast<VectorElement>(up)) != elements.end())
                        return call.Fail("The shape " + e->Id + " is in a group of the same list");
            const auto page = d.Page();
            auto& ids = d.session->IdsOf(*page);
            d.session->Edit(page.get());
            const auto group = GroupElements(elements);
            if (!group) return call.Fail("These shapes cannot be grouped");
            while (ids.count(group->Id)) group->Id = GenerateId("group");
            ids.insert(group->Id);
            return d.session->Shape(group, page);
        });
        command("selectAll", "Selects every shape of the page that is not on a hidden or locked layer.", {}, Type::Void, [](DocumentObject& d, Call&) { d.Window().CmdSelectAll(); return Value(); });
        command("clearSelection", "Selects nothing.", {}, Type::Void, [](DocumentObject& d, Call&) { d.Window().selection->Clear(); return Value(); });
        return c;
    }
};

// ===========================================================================
// THE APPLICATION
// ===========================================================================

std::string ArtCreatorScriptHost::RefusalOf(const MenuCommand& command) {
    // Named here is what a script may run; anything new is refused until
    // someone has looked whether it asks the user something, which a script
    // cannot answer.
    static const std::set<std::string> allowed = {
        "edit.cut", "edit.copy", "edit.paste", "edit.duplicate", "edit.delete", "edit.select-all", "edit.select-none",
        "bitmap.trace", "bitmap.trace-mono", "bitmap.crop", "bitmap.convert", "bitmap.convert-300",
        "page.new", "page.duplicate", "page.move-up", "page.move-down", "page.previous", "page.next",
        "view.zoom-in", "view.zoom-out", "view.fit-page", "view.fit-width", "view.fit-drawing", "view.fit-selection", "view.actual",
        "view.rulers", "view.grid", "view.guides", "view.pages", "view.clear-guides" };
    static const std::vector<std::string> allowedGroups = {
        "arrange.", "align.", "distribute.", "combine.", "object.", "line.", "layer.", "snap.", "tool." };
    const std::string& id = command.id;
    if (command.onClick || command.onToggle) {
        if (allowed.count(id)) return std::string();
        for (const auto& group : allowedGroups) if (id.rfind(group, 0) == 0) return std::string();
    }
    if (id == "edit.undo" || id == "edit.redo") return "a script is one undo step itself, taken back from the Edit menu when it is done";
    if (id == "page.delete") return "a script cannot delete a page";
    if (id.rfind("file.", 0) == 0 || id == "bitmap.fill" || id == "bitmap.replace" || id == "bitmap.save")
        return "a script has no access to files";
    return "it opens a window, which a script cannot answer";
}

struct ArtCreatorScriptHost::AppObject : IUltraScriptable {
    std::shared_ptr<Session> session;

    std::string GetScriptName() const override { return "ArtCreator"; }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }

    const MenuCommand* Find(Call& call, const std::string& id) {
        if (!session || !session->window) { call.Fail("The script has ended"); return nullptr; }
        if (const MenuCommand* c = session->window->commands.Find(id)) return c;
        std::vector<std::string> known;
        for (const auto& c : Runnable()) known.push_back(c.Text());
        const std::string nearest = UltraScriptNearestName(id, known);
        call.Fail("There is no command " + id + (nearest.empty() ? std::string() : ". Did you mean " + nearest + "?"));
        return nullptr;
    }

    std::vector<Value> Runnable() const {
        std::vector<Value> ids;
        const auto& registry = session->window->commands;
        for (const auto& category : registry.Categories())
            for (const auto* c : registry.InCategory(category)) if (c && RefusalOf(*c).empty()) ids.emplace_back(c->id);
        return ids;
    }

    Value Run(Call& call, const std::string& id) {
        const MenuCommand* c = Find(call, id);
        if (!c) return Value();
        const std::string refusal = RefusalOf(*c);
        if (!refusal.empty()) return call.Fail("A script cannot run " + id + ": " + refusal);
        ArtCreatorWindow& w = *session->window;
        w.selection->Rebind(*w.document);
        if (!c->IsEnabledNow()) return call.Fail(id + " cannot be used now" + (w.selection->Empty() ? ": nothing is selected" : ""));
        // The command records its edit in this script's group.
        session->OpenPage(w.document.get());
        // A copy: the command may have the registry built anew.
        const MenuCommand command = *c;
        if (command.type == MenuItemType::Checkbox) { if (command.onToggle) command.onToggle(!command.IsCheckedNow()); }
        else if (command.type == MenuItemType::Radio) { if (command.onToggle) command.onToggle(true); }
        else if (command.onClick) command.onClick();
        session->idsInUse.clear();      // it may have made shapes of its own
        return Value();
    }

    static const UltraScriptClassOf<AppObject>& Class() {
        static const auto described = [] {
            UltraScriptClassOf<AppObject> c("Application", "ArtCreator itself: its menus' commands by their ids.");
            c.Property("name", Type::String, "\"ArtCreator\".", [](AppObject&, Call&) { return Value("ArtCreator"); });
            c.Property("version", Type::String, "Its version.", [](AppObject&, Call&) { return Value(ARTCREATOR_VERSION); });
            c.Command("commands", "The ids of all the commands run() takes.", {}, Type::List,
                      [](AppObject& a, Call& call) { return a.session && a.session->window ? Value::List(a.Runnable()) : call.Fail("The script has ended"); });
            const std::vector<UltraScriptParameter> id = {{"id", Type::String, "Its id: \"arrange.group\", \"align.left\", \"combine.add\", \"tool.pen\" ..."}};
            c.Command("run", "Runs a command of the menus, on the selection where the menu would. A switch, like \"view.grid\", changes over.", id, Type::Void,
                      [](AppObject& a, Call& call) { return a.Run(call, call[0].Text()); });
            c.Command("isEnabled", "Whether run() would run it now.", id, Type::Boolean, [](AppObject& a, Call& call) {
                const MenuCommand* m = a.Find(call, call[0].Text());
                return m ? Value(RefusalOf(*m).empty() && m->IsEnabledNow()) : Value();
            });
            c.Command("isChecked", "Whether a switch is on, or a tool the active one.", id, Type::Boolean, [](AppObject& a, Call& call) {
                const MenuCommand* m = a.Find(call, call[0].Text());
                return m ? Value(m->IsCheckedNow()) : Value();
            });
            return c;
        }();
        return described;
    }
};

// ===========================================================================
// RUNNING
// ===========================================================================

void ArtCreatorScriptHost::Describe(UltraScriptEnvironment& names, const std::shared_ptr<Session>& session) {
    auto document = std::make_shared<DocumentObject>();
    document->session = session;
    names.SetGlobal("document", Value(std::static_pointer_cast<IUltraScriptable>(document)), "The drawing shown.");
    auto app = std::make_shared<AppObject>();
    app->session = session;
    names.SetGlobal("app", Value(std::static_pointer_cast<IUltraScriptable>(app)), "ArtCreator.");
    names.AddClass(DocumentObject::Class());
    names.AddClass(ShapeObject::Class());
    names.AddClass(LayerObject::Class());
    names.AddClass(AppObject::Class());
    const auto unit = [&names](const char* name, const char* text, double points) {
        UltraScriptFunction f;
        f.name = name;
        f.description = text;
        f.parameters = {{"value", Type::Real, "The length"}};
        f.result = Type::Real;
        f.run = [points](Call& call) { return Value(call[0].Number() * points); };
        names.AddFunction(std::move(f));
    };
    unit("mm", "Millimetres in points.", 72.0 / 25.4);
    unit("cm", "Centimetres in points.", 72.0 / 2.54);
    unit("inch", "Inches in points.", 72.0);
    unit("px", "Pixels, 96 to the inch, in points.", 0.75);
}

std::string ArtCreatorScriptHost::RefusalNow(ArtCreatorWindow& window) {
    if (window.scriptRunning) return "Another script is running";
    if (window.recorder) return "A script is being recorded: stop the recording first";
    if (!window.document || !window.canvas || window.activeDrawing < 0) return "There is no drawing to work on";
    window.CommitTextEdit();
    // What a tool holds - a path the pen is at - goes into the drawing first,
    // as when another page is shown: a script that fails must not take it along.
    if (auto* tool = window.ActiveTool()) tool->Deactivate(window.toolContext);
    window.SelectTool(window.activeTool);
    return window.history->IsEditing() ? "Finish the change that is being made to the drawing first" : std::string();
}

UltraScriptResult ArtCreatorScriptHost::Run(ArtCreatorWindow& window, const std::string& script, const std::function<void(const std::string&)>& log) {
    // Read before anything is touched: a script with a slip in it changes
    // nothing, not even what is being typed on the page.
    const UltraScriptProgram program = UltraScriptParser::Parse(script, UltraScriptParser::SyntaxOf(script));
    if (!program.success) return UltraScriptExecutor(UltraScriptEnvironment()).Execute(program);
    UltraScriptResult refused;
    refused.errorType = "RuntimeError";
    refused.errorMessage = RefusalNow(window);
    if (!refused.errorMessage.empty()) return refused;

    auto session = std::make_shared<Session>();
    session->Begin(window);
    window.scriptRunning = true;
    UltraScriptEnvironment names;
    Describe(names, session);
    UltraScriptApplications others(kArtCreator);
    others.AddTo(names);
    UltraScriptExecutor executor(names);
    executor.onLog = log;
    UltraScriptResult result = executor.Execute(program);
    others.End(result);                 // before the drawing: one that is gone makes the script fail here too
    session->Finish(result.success);
    return result;
}

void ArtCreatorScriptHost::ServeOthers() {
    UltraScriptApplications::SetVisitor([](UltraScriptVisit& visit) {
        const auto session = std::make_shared<Session>();
        Describe(*visit.names, session);
        visit.begin = [session]() -> std::string {
            ArtCreatorWindow* window = ArtCreatorWindow::LastFocusedWindow();
            if (!window && !ArtCreatorWindow::OpenWindows().empty()) window = ArtCreatorWindow::OpenWindows().back().get();
            if (!window) return "There is no drawing to work on";
            const std::string refusal = RefusalNow(*window);
            if (!refusal.empty()) return refusal;
            session->Begin(*window);
            window->scriptRunning = true;
            return std::string();
        };
        visit.end = [session](bool keep) { session->Finish(keep); };
    });
}

// What a script can say, without one running.
struct ArtCreatorScriptHost::Words {
    UltraScriptEnvironment names;
    UltraScriptApplications others{ kArtCreator };
    Words() {
        Describe(names, nullptr);
        others.AddTo(names);
    }
};

UltraScriptWritten ArtCreatorScriptHost::Translate(const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to) {
    const Words words;
    return UltraScriptWriter::Translate(script, from, to, words.names);
}

std::string ArtCreatorScriptHost::ReferenceText(UltraScriptSyntax syntax) {
    const Words words;
    return words.names.DictionaryText(syntax);
}

std::string ArtCreatorScriptHost::DictionaryXml() {
    const Words words;
    return words.names.DictionaryXml(kArtCreator);
}

// ===========================================================================
// THE WINDOW'S PART
// ===========================================================================

UltraScriptResult ArtCreatorWindow::RunScript(const std::string& script, const std::function<void(const std::string&)>& log) {
    return ArtCreatorScriptHost::Run(*this, script, log);
}

void ArtCreatorWindow::RunScriptWhenReady(const std::string& script, const std::function<void(const std::string&)>& log,
                                          const std::function<void(const std::string&)>& progress, const std::function<void(const UltraScriptResult&)>& done) {
    UltraScriptApplications::Prepare(UltraScriptApplications::NamedIn(script), progress, [this, script, log, done](const std::string& refusal) {
        // The window may have gone while another application was asked.
        const auto& windows = OpenWindows();
        if (std::none_of(windows.begin(), windows.end(), [this](const auto& w) { return w.get() == this; })) return;
        UltraScriptResult result;
        if (refusal.empty()) result = RunScript(script, log);
        else { result.errorType = "RuntimeError"; result.errorMessage = refusal; }
        done(result);
    });
}

namespace {
    // What the Script Editor shows the first time.
    constexpr const char* kFirstScript =
        "// A ring of circles. Press Run; Edit > Undo takes it back.\n"
        "const x = document.width / 2;\n"
        "const y = document.height / 2;\n"
        "const r = mm(50);\n"
        "const ring = [];\n"
        "\n"
        "for (let angle = 0; angle < 360; angle += 30) {\n"
        "    const a = radians(angle);\n"
        "    const dot = document.circle(x + r * cos(a), y + r * sin(a), mm(10));\n"
        "    dot.fill = hsl(angle, 80, 55);\n"
        "    ring.append(dot);\n"
        "}\n"
        "document.selection = [document.group(ring)];\n"
        "log(\"Drew \" + ring.length + \" circles\");\n";
}

void ArtCreatorWindow::CmdScriptEditor() {
    if (scriptWindow) { scriptWindow->RaiseAndFocus(); return; }
    UltraCanvasScriptWindowOptions options;
    options.translate = &ArtCreatorScriptHost::Translate;
    options.reference = &ArtCreatorScriptHost::ReferenceText;
    options.firstScript = kFirstScript;
    const std::filesystem::path folder = ArtCreatorSettings::ConfigFolder();
    if (!folder.empty()) options.draftFile = folder / "draft.ultrascript";
    ArtCreatorSettings kept;
    kept.Load();
    options.syntax = kept.scriptSyntax;
    options.onSyntaxChosen = [](UltraScriptSyntax chosen) {
        ArtCreatorSettings now;
        now.Load();
        now.Update([chosen](ArtCreatorSettings& s) { s.scriptSyntax = chosen; });
    };
    auto dialog = std::make_shared<UltraCanvasScriptWindow>(std::move(options));
    dialog->onRun = [this](const std::string& script, const auto& log, const auto& progress, const auto& done) { RunScriptWhenReady(script, log, progress, done); };
    dialog->onWindowClosed = [this]() {
        if (scriptWindow) scriptWindow->SaveDraft();
        scriptWindow.reset();
    };
    scriptWindow = dialog;
    ShowDialog(dialog);
}

// ----- recording -----

void ArtCreatorWindow::StartRecording() {
    if (recorder || !document || activeDrawing < 0) return;
    CommitTextEdit();
    recorder = std::make_shared<ArtCreatorScriptRecorder>(*this);
    recorder->onChanged = [this]() { UpdateRecordingStatus(); };
    UpdateRecordingStatus();
    RefreshCommandStates();
    if (statusHint) statusHint->SetText(Tr("Everything you do to the drawing is recorded until you press Stop Recording"));
}

std::string ArtCreatorWindow::StopRecording() {
    if (!recorder) return std::string();
    const auto ended = std::move(recorder);
    recorder.reset();
    UpdateRecordingStatus();
    RefreshCommandStates();
    return ended->StepCount() > 0 ? ended->Script() : std::string();
}

void ArtCreatorWindow::UpdateRecordingStatus() {
    if (!statusRecording || !stopRecording) return;
    const bool on = IsRecording();
    if (on) statusRecording->SetText(TrN("Recording: 1 step", "Recording: {n} steps", static_cast<long long>(recorder->StepCount())));
    if (statusRecording->IsVisible() == on) return;
    statusRecording->SetVisible(on);
    stopRecording->SetVisible(on);
    statusBar->InvalidateLayout();
}

// Script > Stop Recording: the script in the editor, to be looked at, changed,
// saved and run.
void ArtCreatorWindow::CmdStopRecording() {
    const std::string script = StopRecording();
    if (!script.empty()) ShowRecorded(script);
    else if (statusHint) statusHint->SetText(Tr("Nothing was recorded"));
}

void ArtCreatorWindow::ShowRecorded(const std::string& script) {
    CmdScriptEditor();
    if (scriptWindow) scriptWindow->TakeRecorded(script);
}

void ArtCreatorWindow::EndRecordingOf(const DrawingTab* tab) {
    if (!recorder || !recorder->Records(tab)) return;
    const std::string script = StopRecording();
    if (!script.empty()) ShowRecorded(script);
}

// Script > Run Script: a script from a file, run without the editor. What it
// wrote, and what went wrong, is shown when it is done.
void ArtCreatorWindow::CmdRunScriptFile() {
    UltraCanvasScriptWindow::ChooseScript(window.get(), std::string(), [this](const std::string& path, const std::string& script) {
        const std::string name = path.substr(path.find_last_of("/\\") + 1);
        struct Written { std::string lines; size_t count = 0; };
        const auto written = std::make_shared<Written>();
        RunScriptWhenReady(script, [written](const std::string& line) {
            if (++written->count <= 20) written->lines += (written->lines.empty() ? "" : "\n") + line;
            else if (written->count == 21) written->lines += "\n...";
        }, [this](const std::string& waiting) { if (statusHint) statusHint->SetText(waiting); },
        [this, written, name](const UltraScriptResult& result) {
            if (!result.success) UltraCanvasDialogManager::ShowError(result.ErrorText(), name, nullptr, window.get());
            else if (!written->lines.empty()) UltraCanvasDialogManager::ShowInformation(written->lines, name, nullptr, window.get());
            if (statusHint) statusHint->SetText(result.success ? TrF("Ran {0}", name) : std::string());
        });
    });
}

void ArtCreatorWindow::CmdScriptPermissions() { ShowDialog(std::make_shared<UltraCanvasScriptPermissionsWindow>()); }

} // namespace UltraCanvas

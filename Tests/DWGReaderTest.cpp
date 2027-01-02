// Tests/DWGReaderTest.cpp
// Tests for the CAD import path: the DXF reader's block machinery (BLOCKS
// definitions, nested/scaled/rotated/mirrored/arrayed INSERTs, "0"-layer
// and ByBlock inheritance, DIMENSION blocks, LEADER, 3DFACE, 3D POLYLINE,
// layer/entity visibility, paper-space filtering, geometry-derived extents)
// through a synthetic drawing, and the native DWG decoder through the
// R2000 fixture in Tests/DataFormats (the framework's own test document,
// written by the DXF writer and converted with LibreDWG's dxf2dwg), plus
// the extension dispatch for the rest of the drawing family - .dwt, .dws,
// .sv$ and the content-decided .bak.
//
// Usage: DWGReaderTest [file.dwg ...]
// Extra DWG files are decoded and reported (entity histogram, page size);
// with DWG_TEST_SVG_DIR set, each is also exported as SVG there for a look.
// Exit code is the number of failed checks.
// Author: UltraCanvas Framework

#include "../UltraCanvas/Plugins/Vector/UltraCanvasCADConverters.h"
#include "../UltraCanvas/Plugins/Vector/UltraCanvasDWGDecoder.h"
#include "../UltraCanvas/Plugins/Vector/UltraCanvasVectorFormatsPlugin.h"
#include "UltraCanvasVectorConverter.h"
#include "DataFormats/UltraCanvasVectorStorage.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <algorithm>
#include <vector>
#include "UltraCanvasPathUtf8.h"
#if !defined(_WIN32) && !defined(_WIN64)
#include <unistd.h>   // getpid
#endif

using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL: %s\n", what.c_str());
    } else {
        std::printf("  ok: %s\n", what.c_str());
    }
}

// Every drawable in the imported document, layers/groups flattened.
void CollectDrawables(const VectorElement& e, std::vector<const VectorElement*>& out) {
    if (const auto* g = dynamic_cast<const VectorGroup*>(&e)) {
        for (const auto& child : g->Children) {
            if (child) CollectDrawables(*child, out);
        }
        return;
    }
    out.push_back(&e);
}

std::vector<const VectorElement*> Drawables(const VectorDocument& doc) {
    std::vector<const VectorElement*> out;
    for (const auto& layer : doc.Layers) {
        if (layer) CollectDrawables(*layer, out);
    }
    return out;
}

bool SameColor(const Color& a, const Color& b, int tol) {
    return std::abs(a.r - b.r) <= tol && std::abs(a.g - b.g) <= tol && std::abs(a.b - b.b) <= tol;
}

bool HasFillColor(const VectorDocument& doc, const Color& want, int tol) {
    for (const VectorElement* e : Drawables(doc)) {
        if (!e->Style.Fill) continue;
        if (const Color* c = std::get_if<Color>(&*e->Style.Fill)) {
            if (SameColor(*c, want, tol)) return true;
        }
    }
    return false;
}

const Color* StrokeColor(const VectorElement* e) {
    if (!e->Style.Stroke) return nullptr;
    return std::get_if<Color>(&e->Style.Stroke->Fill);
}

const VectorText* FindText(const VectorDocument& doc) {
    for (const VectorElement* e : Drawables(doc)) {
        if (e->Type == VectorElementType::Text) return static_cast<const VectorText*>(e);
    }
    return nullptr;
}

bool HasDash(const VectorDocument& doc) {
    for (const VectorElement* e : Drawables(doc)) {
        if (e->Style.Stroke && !e->Style.Stroke->DashArray.empty()) return true;
    }
    return false;
}

std::string TextOf(const VectorText& t) {
    std::string s;
    for (const auto& span : t.Spans) s += span.Text;
    return s;
}

// The synthetic drawing: three block definitions and every construct the
// block machinery has to handle.
const char* kBlockDrawing = R"DXF(  0
SECTION
  2
HEADER
  0
ENDSEC
  0
SECTION
  2
TABLES
  0
TABLE
  2
LAYER
  0
LAYER
  2
Walls
 70
0
 62
1
  6
CONTINUOUS
  0
LAYER
  2
Hidden
 70
0
 62
-3
  0
LAYER
  2
Frozen
 70
1
 62
5
  0
ENDTAB
  0
ENDSEC
  0
SECTION
  2
BLOCKS
  0
BLOCK
  8
0
  2
UNIT
 70
0
 10
0
 20
0
  3
UNIT
  0
CIRCLE
  8
0
 62
0
 10
5
 20
5
 40
2
  0
LINE
  8
Walls
 10
0
 20
0
 11
10
 21
0
  0
ENDBLK
  0
BLOCK
  8
0
  2
PAIR
 70
0
 10
0
 20
0
  3
PAIR
  0
INSERT
  8
0
 62
0
  2
UNIT
 10
0
 20
0
  0
INSERT
  8
0
 62
0
  2
UNIT
 10
20
 20
0
  0
ENDBLK
  0
BLOCK
  8
0
  2
*D1
 70
1
 10
0
 20
0
  3
*D1
  0
LINE
  8
0
 10
0
 20
50
 11
30
 21
50
  0
TEXT
  8
0
 10
10
 20
52
 40
2.5
  1
30.00
  0
ENDBLK
  0
ENDSEC
  0
SECTION
  2
ENTITIES
  0
INSERT
  8
Walls
 62
2
  2
PAIR
 10
100
 20
100
 41
2
 42
2
 50
90
  0
INSERT
  8
Walls
  2
UNIT
 10
200
 20
100
210
0
220
0
230
-1
  0
INSERT
  8
Walls
  2
UNIT
 10
0
 20
0
 70
3
 71
2
 44
15
 45
15
  0
DIMENSION
  8
Walls
  2
*D1
 10
0
 20
0
 70
32
  0
LEADER
  8
Walls
 10
0
 20
0
 10
10
 20
10
 10
20
 20
10
  0
3DFACE
  8
Walls
 10
0
 20
0
 30
0
 11
10
 21
0
 31
0
 12
10
 22
10
 32
0
 13
10
 23
10
 33
0
  0
POLYLINE
  8
Walls
 66
1
 70
8
  0
VERTEX
  8
Walls
 10
0
 20
0
 30
5
 70
32
  0
VERTEX
  8
Walls
 10
10
 20
5
 30
7
 70
32
  0
VERTEX
  8
Walls
 10
20
 20
0
 30
9
 70
32
  0
SEQEND
  0
LINE
  8
Hidden
 10
0
 20
0
 11
1000
 21
1000
  0
LINE
  8
Frozen
 10
0
 20
0
 11
-1000
 21
1000
  0
LINE
  8
Walls
 60
1
 10
0
 20
0
 11
-1000
 21
-1000
  0
LINE
  8
Walls
 67
1
 10
5000
 20
5000
 11
6000
 21
6000
  0
INSERT
  8
Walls
  2
MISSING
 10
0
 20
0
  0
ENDSEC
  0
EOF
)DXF";

Point2Dd GlobalPoint(const VectorElement& e, const Point2Dd& p) {
    return e.GetGlobalTransform().Transform(p);
}

void TestBlockMachinery() {
    std::printf("== DXF block machinery\n");
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };
    auto doc = VectorConverter::DXFConverter().ImportFromString(kBlockDrawing, options);
    Check(doc != nullptr, "synthetic drawing imports");
    if (!doc) return;

    auto drawables = Drawables(*doc);
    // array 3x2 -> 6 units x 2 = 12, nested PAIR -> 4, mirrored -> 2,
    // dimension block -> 2, leader, 3dface, 3D polyline -> 3
    Check(drawables.size() == 23,
          "23 drawables after block expansion (got " + std::to_string(drawables.size()) + ")");

    int circles = 0, yellow = 0, red = 0;
    double minX = 1e300, maxX = -1e300, minY = 1e300, maxY = -1e300;
    for (const VectorElement* e : drawables) {
        if (e->Type == VectorElementType::Circle) {
            ++circles;
            const auto* c = static_cast<const VectorCircle*>(e);
            if (const Color* col = StrokeColor(e)) {
                if (SameColor(*col, Color(255, 255, 0, 255), 2)) ++yellow;
                if (SameColor(*col, Color(255, 0, 0, 255), 2)) ++red;
            }
            Point2Dd g = GlobalPoint(*e, c->Center);
            minX = std::min(minX, g.x); maxX = std::max(maxX, g.x);
            minY = std::min(minY, g.y); maxY = std::max(maxY, g.y);
        }
    }
    Check(circles == 9, "9 circles (got " + std::to_string(circles) + ")");
    Check(yellow == 2, "ByBlock circles take the nested insert's colour (yellow x2, got " +
                       std::to_string(yellow) + ")");
    Check(red == 7, "ByBlock circles under ByLayer inserts take the layer colour (red x7, got " +
                    std::to_string(red) + ")");
    // Circle centres in world coordinates: mirrored insert at (-205, 105),
    // array from (5, 5) to (35, 20), nested insert at (90, 110) and
    // (90, 150) (the unit's (5,5) and (25,5) scaled by 2, rotated 90
    // degrees, moved to (100,100)). The spreads are what is checked.
    // The page is the geometry's extents plus a 1% margin: x from -210 to
    // 100 (mirrored insert to nested insert), y 0..160 - 316.2 x 166.2
    // drawing units, scaled so the page is 1000 points wide.
    const double unit = doc->Size.width / 316.2;
    Check(std::fabs(doc->Size.width - 1000) < 0.5,
          "a page derived from the extents is normalised to 1000 points (" +
          std::to_string(doc->Size.width) + ")");
    Check(std::fabs(doc->Size.height / unit - 166.2) < 1.0,
          "page height follows the real extents, block content included (" +
          std::to_string(doc->Size.height / unit) + " units)");
    Check(std::fabs((maxX - minX) / unit - 295) < 1.0,
          "circle centres span the mirrored/array/nested placements (span " +
          std::to_string((maxX - minX) / unit) + " units)");
    Check(std::fabs((maxY - minY) / unit - 145) < 1.0,
          "circle centres span vertically as placed (span " +
          std::to_string((maxY - minY) / unit) + " units)");

    const VectorText* text = FindText(*doc);
    Check(text && TextOf(*text) == "30.00", "dimension block text appears");
    bool missingReported = false;
    for (const auto& w : warnings)
        if (w.rfind("DXF import: references to missing blocks skipped:", 0) == 0 &&
            w.find("INSERT(missing block)") != std::string::npos) missingReported = true;
    Check(missingReported, "insert of a missing block is reported as a missing block");
    bool polyline3d = false;
    for (const VectorElement* e : drawables) {
        if (e->Type == VectorElementType::Polyline) {
            const auto* p = static_cast<const VectorPolyline*>(e);
            if (p->Points.size() == 3) polyline3d = true;
        }
    }
    Check(polyline3d, "3D polyline projects to a 3-point polyline");
}

// A lineweight is a plot width, not a length in the drawing, so it must not
// grow with the scale of the block the entity sits in. The synthetic drawing
// inserts PAIR at 2x, so the same circle appears at two different scales and
// both must come out the same width on the page.
void TestPenWidthIgnoresBlockScale() {
    std::printf("== pen widths under scaled inserts\n");
    VectorConverter::ConversionOptions options;
    auto doc = VectorConverter::DXFConverter().ImportFromString(kBlockDrawing, options);
    Check(doc != nullptr, "synthetic drawing imports");
    if (!doc) return;

    std::vector<double> scales, effective;
    for (const VectorElement* e : Drawables(*doc)) {
        if (e->Type != VectorElementType::Circle || !e->Style.Stroke) continue;
        const Matrix3x3 g = e->GetGlobalTransform();
        const double scale = std::sqrt(std::fabs(g.m[0][0] * g.m[1][1] - g.m[0][1] * g.m[1][0]));
        scales.push_back(scale);
        effective.push_back(e->Style.Stroke->Width * scale);
    }
    Check(effective.size() >= 4, "circles found (got " + std::to_string(effective.size()) + ")");
    if (effective.empty()) return;

    const double lo = *std::min_element(scales.begin(), scales.end());
    const double hi = *std::max_element(scales.begin(), scales.end());
    Check(hi > lo * 1.5, "the drawing really does insert the block at two scales (" +
                         std::to_string(lo) + " and " + std::to_string(hi) + ")");

    const double first = effective.front();
    bool same = true;
    for (double w : effective) {
        if (std::fabs(w - first) > first * 0.01) same = false;
    }
    Check(same, "every circle strokes at the same width on the page, whatever "
                "scale its block was inserted at");
}

// The framework's CAD test document (the one VectorFormatsPluginTest
// round-trips); `--write-dxf <path>` exports it so the DWG fixture can be
// regenerated with LibreDWG's dxf2dwg.
std::shared_ptr<VectorDocument> BuildTestDocument() {
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{400, 300};
    auto layer = doc->AddLayer("Artwork");

    auto rect = std::make_shared<VectorRect>();
    rect->Bounds = Rect2Dd{40, 40, 100, 60};
    rect->Style.Fill = Color(255, 0, 0, 255);
    StrokeData rectStroke;
    rectStroke.Fill = Color(0, 0, 255, 255);
    rectStroke.Width = 2.0f;
    rect->Style.Stroke = rectStroke;
    layer->AddChild(rect);

    auto dashLine = std::make_shared<VectorLine>();
    dashLine->Start = Point2Dd(40, 130);
    dashLine->End = Point2Dd(150, 130);
    StrokeData dashStroke;
    dashStroke.Fill = Color(0, 0, 0, 255);
    dashStroke.Width = 2.0f;
    dashStroke.DashArray = {6.0, 3.0};
    dashLine->Style.Stroke = dashStroke;
    layer->AddChild(dashLine);

    auto path = std::make_shared<VectorPath>();
    path->MoveTo(200, 140);
    path->CurveTo(240, 120, 280, 120, 300, 160);
    path->CurveTo(280, 200, 240, 200, 200, 160);
    path->ClosePath();
    path->Style.Fill = Color(90, 40, 160, 255);
    layer->AddChild(path);

    auto text = std::make_shared<VectorText>();
    text->Position = Point2Dd(40, 250);
    text->BaseStyle.FontFamily = "Liberation Sans";
    text->BaseStyle.FontSize = 18.0f;
    text->SetText("Hello Plugin");
    text->Style.Fill = Color(20, 20, 20, 255);
    layer->AddChild(text);
    return doc;
}

std::string ReadFile(const std::string& path) {
    std::ifstream f(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!f.is_open()) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

bool WriteFile(const std::string& path, const std::string& data) {
    std::ofstream f(UltraCanvas::PathFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!f.is_open()) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

std::map<std::string, int> EntityHistogram(const std::string& dxf) {
    std::map<std::string, int> hist;
    std::istringstream in(dxf);
    std::string code, value, section;
    while (std::getline(in, code) && std::getline(in, value)) {
        if (std::atoi(code.c_str()) != 0) continue;
        if (value == "SECTION") {
            std::getline(in, code);
            std::getline(in, section);
        } else if (section == "ENTITIES" && value != "ENDSEC") {
            ++hist[value];
        }
    }
    return hist;
}

void TestFixture() {
    std::printf("== native DWG decoder (R2000 fixture)\n");
    std::string path = std::string(DWG_TEST_DATA_DIR) + "/cad-test-document.r2000.dwg";
    std::string data = ReadFile(path);
    if (data.empty()) {
        std::printf("  note: fixture %s not found; skipped\n", path.c_str());
        return;
    }
    Check(VectorConverter::DWGDecoderSupportsVersion(data), "fixture version is supported");
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };

    std::string dxf = VectorConverter::DWGConverter::DecodeToDxf(data, options);
    Check(!dxf.empty(), "DecodeToDxf yields DXF text");
    auto hist = EntityHistogram(dxf);
    Check(hist["HATCH"] >= 2, "fills decode as HATCH entities");
    Check(hist["LWPOLYLINE"] + hist["SPLINE"] >= 2, "strokes decode as LWPOLYLINE/SPLINE");
    Check(hist["TEXT"] == 1, "the text entity decodes");

    VectorConverter::DWGConverter dwg;
    auto doc = dwg.ImportFromString(data, options);
    Check(doc != nullptr, "DWG imports natively (no external tool)");
    if (!doc) return;
    for (const auto& w : warnings) std::printf("      warning: %s\n", w.c_str());
    Check(Drawables(*doc).size() >= 4, "all elements survive");
    // R2000 has no true colour: the fixture carries the nearest ACI entries.
    Check(HasFillColor(*doc, Color(255, 0, 0, 255), 4), "red fill survives");
    Check(HasFillColor(*doc, Color(90, 40, 160, 255), 60), "purple bezier fill survives (nearest ACI)");
    Check(HasDash(*doc), "dash pattern survives");
    const VectorText* text = FindText(*doc);
    Check(text != nullptr, "text survives");
    if (text) {
        Check(TextOf(*text) == "Hello Plugin", "text content intact");
        // The page is normalised (no declared extents in a DWG), so the
        // 18-unit text is checked against the page width (~325 units).
        double ratio = text->BaseStyle.FontSize / doc->Size.width;
        Check(ratio > 0.045 && ratio < 0.07,
              "font size scales with the page (" + std::to_string(ratio) + ")");
    }
    // The page is the drawing's own extents: the test document spans
    // x 40..360 and y 40..259 (text baseline), roughly 4:3 landscape.
    Check(doc->Size.width > doc->Size.height, "page is landscape like the source");
}

// The demo's bicycle, written by media/vector/make_samples.py: a block of the
// drawing's own, inserted twice, and the entity types the fixture above has
// none of.
void TestBicycleSample() {
    std::printf("== the shipped bicycle.dwg (R2000, a block inserted twice)\n");
    const std::string data = ReadFile(std::string(DWG_SAMPLES_DIR) + "/bicycle.dwg");
    Check(!data.empty(), "the sample is there");
    if (data.empty()) return;
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };

    auto hist = EntityHistogram(VectorConverter::DWGConverter::DecodeToDxf(data, options));
    Check(hist["INSERT"] == 2, "both wheels are INSERTs");
    Check(hist["LINE"] == 106, "106 LINEs outside the block (" + std::to_string(hist["LINE"]) + ")");
    Check(hist["CIRCLE"] == 7, "7 CIRCLEs outside the block (" + std::to_string(hist["CIRCLE"]) + ")");
    Check(hist["ARC"] == 3, "3 ARCs");
    Check(hist["LWPOLYLINE"] == 6, "6 LWPOLYLINEs (" + std::to_string(hist["LWPOLYLINE"]) + ")");

    auto doc = VectorConverter::DWGConverter().ImportFromString(data, options);
    Check(doc != nullptr, "the sample imports");
    if (!doc) return;
    for (const auto& w : warnings) std::printf("      warning: %s\n", w.c_str());
    Check(warnings.empty(), "without a warning");
    // 122 entities of the drawing, and the wheel's 39 twice.
    Check(Drawables(*doc).size() == 122 + 2 * 39,
          "the wheel is drawn twice (" + std::to_string(Drawables(*doc).size()) + " drawables)");
}

// A drawing does not always arrive named .dwg: AutoCAD writes the same
// database to .dwt (template), .dws (drawing standards) and .sv$ (automatic
// save), and copies it verbatim to .bak. The extension dispatch must reach
// the DWG converter for all of them - and must leave alone a .bak that is
// some other program's backup, since that suffix belongs to no format.
void TestDrawingFamily() {
    std::printf("== DWG family extensions\n");
    using VectorConverter::DWGConverter;
    for (const char* name : {"plan.dwg", "plan.dwt", "plan.dws",
                             "plan_1_1_5678.sv$", "PLAN.DWT", ".dws", "sv$"}) {
        Check(DWGConverter::IsDrawingExtension(name),
              std::string("drawing extension: ") + name);
    }
    for (const char* name : {"plan.dxf", "plan.bak", "plan.svg", "plan"}) {
        Check(!DWGConverter::IsDrawingExtension(name),
              std::string("not a drawing extension: ") + name);
    }
    Check(DWGConverter::IsAmbiguousDrawingExtension("plan.BAK") &&
                  !DWGConverter::IsAmbiguousDrawingExtension("plan.dwg"),
          ".bak is the one decided by content");

    std::string data = ReadFile(std::string(DWG_TEST_DATA_DIR) +
                                "/cad-test-document.r2000.dwg");
    if (data.empty()) {
        std::printf("  note: fixture not found; dispatch checks skipped\n");
        return;
    }
    // The fixture's own bytes under each name of the family.
    for (const char* suffix : {".dwg", ".dwt", ".dws", ".sv$", ".bak"}) {
        const std::string path = std::string("dwg_family_test") + suffix;
        if (!WriteFile(path, data)) {
            std::printf("  note: cannot write %s; skipped\n", path.c_str());
            continue;
        }
        auto doc = UltraCanvasVectorFormatsPlugin::LoadVectorDocument(path);
        Check(doc && !Drawables(*doc).empty(),
              std::string("a drawing named *") + suffix + " loads");
        std::remove(path.c_str());
    }
    // ... and a .bak that holds something else is not a drawing.
    const std::string other = "dwg_family_test_other.bak";
    if (WriteFile(other, "# an editor's backup, not a drawing\n")) {
        Check(UltraCanvasVectorFormatsPlugin::CreateConverterForExtension(other) ==
                      nullptr,
              "a .bak that is not a drawing is left alone");
        Check(UltraCanvasVectorFormatsPlugin::LoadVectorDocument(other) == nullptr,
              "... and does not load as one");
        std::remove(other.c_str());
    }
}

void ReportFile(const std::string& path) {
    std::printf("== %s\n", path.c_str());
    std::string data = ReadFile(path);
    if (data.empty()) { std::printf("  cannot read\n"); return; }
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };
    VectorConverter::DWGDecodeResult res = VectorConverter::DecodeDWG(data, options.WarningCallback);
    std::printf("  %s ok=%d entities=%u blocks=%u skipped=%u %s\n", res.version.c_str(), res.ok,
                res.entities, res.blocks, res.skipped, res.error.c_str());
    for (const auto& w : warnings) std::printf("  warning: %s\n", w.c_str());
    if (!res.ok) return;
    auto hist = EntityHistogram(res.dxf);
    std::printf(" ");
    for (const auto& [k, v] : hist) std::printf(" %s=%d", k.c_str(), v);
    std::printf("\n");
    auto doc = VectorConverter::DXFConverter().ImportFromString(res.dxf, options);
    if (!doc) { std::printf("  DXF import failed\n"); return; }
    std::printf("  document %.1f x %.1f, %zu layers, %zu drawables\n", doc->Size.width,
                doc->Size.height, doc->Layers.size(), Drawables(*doc).size());
    if (const char* dir = std::getenv("DWG_TEST_SVG_DIR")) {
        std::string name = path.substr(path.find_last_of('/') + 1);
        std::string out = std::string(dir) + "/" + name + ".svg";
        VectorConverter::SVGConverter svg;
        std::printf("  svg: %s (%s)\n", out.c_str(), svg.Export(*doc, out) ? "written" : "failed");
    }
}

#if !defined(_WIN32) && !defined(_WIN64)
// The dwg2dxf fallback, with a stand-in for LibreDWG's program: a script
// that records the drawing it was given and answers with a DXF of ours. It
// lives in a directory with a space in its name - the command line this
// used to be pasted into broke there - and what is checked is where the
// drawing went (a private directory, gone afterwards), and which drawings
// reach a program at all.
void TestExternalConverter() {
    std::printf("== dwg2dxf fallback\n");
    namespace fs = std::filesystem;
    using VectorConverter::DWGConverter;

    std::error_code ec;
    const fs::path home = fs::temp_directory_path() / ("uc dwg test " + std::to_string(getpid()));
    fs::remove_all(home, ec);
    fs::create_directories(home);
    const fs::path dxfPath = home / "answer.dxf";
    const fs::path logPath = home / "seen.txt";
    const fs::path tool = home / "dwg2dxf";
    {
        std::ofstream(dxfPath, std::ios::binary)
                << VectorConverter::DXFConverter().ExportToString(*BuildTestDocument());
        std::ofstream(tool) << "#!/bin/sh\n"
                               "# dwg2dxf -y -o <out.dxf> <in.dwg>\n"
                               "printf '%s\\n' \"$4\" > \"$UC_FAKE_SEEN\"\n"
                               "cp \"$UC_FAKE_ANSWER\" \"$3\"\n";
    }
    fs::permissions(tool, fs::perms::owner_all);
    setenv("UC_FAKE_SEEN", logPath.c_str(), 1);
    setenv("UC_FAKE_ANSWER", dxfPath.c_str(), 1);
    const std::string savedPath = std::getenv("PATH") ? std::getenv("PATH") : "";

    auto seen = [&]() {
        std::string line;
        std::ifstream in(logPath);
        std::getline(in, line);
        in.close();
        fs::remove(logPath, ec);
        return line;
    };

    // A drawing older than the decoder reads, and one it reads but refuses.
    const std::string old = "AC1009" + std::string(200, '\0');
    const std::string damaged = "AC1015" + std::string(200, '\x5a');
    DWGConverter converter;

    setenv("ULTRACANVAS_DWG2DXF", tool.c_str(), 1);
    Check(DWGConverter::FindDwg2Dxf() == tool.string(), "dwg2dxf: named by ULTRACANVAS_DWG2DXF");
    auto doc = converter.ImportFromString(old);
    const std::string where = seen();
    Check(doc != nullptr, "dwg2dxf: a pre-R13 drawing is converted by a program in \"" + home.string() + "\"");
    Check(!where.empty() && where.rfind("/tmp/uc_dwg_in_", 0) != 0 &&
          fs::path(where).parent_path().filename().string().rfind("uc-dwg-", 0) == 0,
          "dwg2dxf: the drawing was staged in a directory of its own (" + where + ")");
    Check(!where.empty() && !fs::exists(fs::path(where).parent_path()),
          "dwg2dxf: that directory is gone afterwards");
    doc = converter.ImportFromString(damaged);
    Check(doc != nullptr && !seen().empty(), "dwg2dxf: a damaged drawing goes to the program the variable names");

    unsetenv("ULTRACANVAS_DWG2DXF");
    setenv("PATH", (home.string() + ":" + savedPath).c_str(), 1);
    Check(DWGConverter::FindDwg2Dxf() == tool.string(), "dwg2dxf: found on PATH");
    doc = converter.ImportFromString(old);
    Check(doc != nullptr && !seen().empty(), "dwg2dxf: a pre-R13 drawing goes to the one on PATH");
    std::string warning;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& text) { warning += text + "\n"; };
    doc = converter.ImportFromString(damaged, options);
    Check(doc == nullptr && seen().empty(), "dwg2dxf: a damaged drawing does not go to one that is merely on PATH");
    Check(warning.find("ULTRACANVAS_DWG2DXF") != std::string::npos, "dwg2dxf: the warning says how to have it tried");

    // "" in PATH is the current directory: not a place to find a converter.
    const fs::path cwd = fs::current_path();
    fs::current_path(home);
    setenv("PATH", (":" + std::string("/nonexistent-uc")).c_str(), 1);
    Check(DWGConverter::FindDwg2Dxf().empty(), "dwg2dxf: not picked up from the current directory");
    fs::current_path(cwd);

    setenv("PATH", savedPath.c_str(), 1);
    unsetenv("UC_FAKE_SEEN");
    unsetenv("UC_FAKE_ANSWER");
    fs::remove_all(home, ec);
}
#endif

}   // namespace

// A block of one line, inserted as a `side` x `side` array.
std::string ArrayOfBlocks(int side) {
    const std::string n = std::to_string(side);
    return "  0\nSECTION\n  2\nBLOCKS\n  0\nBLOCK\n  2\nUNIT\n 10\n0\n 20\n0\n"
           "  0\nLINE\n  8\n0\n 10\n0\n 20\n0\n 11\n1\n 21\n1\n  0\nENDBLK\n  0\nENDSEC\n"
           "  0\nSECTION\n  2\nENTITIES\n  0\nINSERT\n  8\n0\n  2\nUNIT\n 10\n0\n 20\n0\n"
           " 70\n" + n + "\n 71\n" + n + "\n 44\n2\n 45\n2\n  0\nENDSEC\n  0\nEOF\n";
}

// What block references may draw is the caller's to say
// (ConversionOptions::MaxBlockReferenceElements): a drawing within it is
// whole, one past it stops there and says so.
void TestBlockReferenceBudget() {
    std::printf("== DXF block reference budget\n");
    const std::string drawing = ArrayOfBlocks(64);   // 4,096 lines, the most one array holds
    const auto import = [&](VectorConverter::ConversionOptions options, bool& tooLarge) {
        tooLarge = false;
        options.WarningCallback = [&](const std::string& w) {
            if (w.find("INSERT(drawing too large)") != std::string::npos) tooLarge = true;
        };
        auto doc = VectorConverter::DXFConverter().ImportFromString(drawing, options);
        return doc ? Drawables(*doc).size() : size_t(0);
    };
    bool tooLarge = false;
    const size_t whole = import(VectorConverter::ConversionOptions(), tooLarge);
    Check(whole == 4096 && !tooLarge,
          "the default budget draws all 4,096 (got " + std::to_string(whole) + ")");

    VectorConverter::ConversionOptions low;
    low.MaxBlockReferenceElements = 500;
    const size_t cut = import(low, tooLarge);
    Check(tooLarge, "a budget of 500 elements reports the drawing as too large");
    Check(cut > 0 && cut <= 500, "and draws no more than 500 (got " + std::to_string(cut) + ")");

    VectorConverter::ConversionOptions none;
    none.MaxBlockReferenceElements = 0;
    const size_t nothing = import(none, tooLarge);
    Check(nothing == 0 && tooLarge, "a budget of 0 draws no block content (got " +
                                    std::to_string(nothing) + ")");
}

// The page comes from measuring the drawing before it is built, and a block
// is measured once: its second and later inserts place the outline of the
// first. A row of two lines, stood on end twice, 40 apart - the page must
// take in both, turned.
void TestBlocksMeasuredOnce() {
    std::printf("== DXF blocks measured once\n");
    const std::string drawing =
        "  0\nSECTION\n  2\nBLOCKS\n"
        "  0\nBLOCK\n  2\nUNIT\n 10\n0\n 20\n0\n"
        "  0\nLINE\n  8\n0\n 10\n0\n 20\n0\n 11\n10\n 21\n0\n  0\nENDBLK\n"
        "  0\nBLOCK\n  2\nROW\n 10\n0\n 20\n0\n"
        "  0\nINSERT\n  8\n0\n  2\nUNIT\n 10\n0\n 20\n0\n"
        "  0\nINSERT\n  8\n0\n  2\nUNIT\n 10\n20\n 20\n0\n  0\nENDBLK\n  0\nENDSEC\n"
        "  0\nSECTION\n  2\nENTITIES\n"
        "  0\nINSERT\n  8\n0\n  2\nROW\n 10\n0\n 20\n0\n 50\n90\n"
        "  0\nINSERT\n  8\n0\n  2\nROW\n 10\n40\n 20\n0\n 50\n90\n"
        "  0\nENDSEC\n  0\nEOF\n";
    auto doc = VectorConverter::DXFConverter().ImportFromString(
            drawing, VectorConverter::ConversionOptions());
    Check(doc != nullptr, "the drawing imports");
    if (!doc) return;
    Check(Drawables(*doc).size() == 4, "four lines (got " +
                                       std::to_string(Drawables(*doc).size()) + ")");
    // 40 x 30 units and a margin of 1 % of the longer side all round.
    const double want = 40.8 / 30.8;
    const double got = doc->Size.height > 0 ? doc->Size.width / doc->Size.height : 0;
    Check(std::fabs(got - want) < 1e-3, "the page is 40 x 30 units and its margin (aspect " +
                                        std::to_string(got) + ")");
}

// An INSERT array of more than 4096 cells is drawn once, and says so.
void TestArrayPastItsLimit() {
    std::printf("== DXF array past its limit\n");
    std::string warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings += w; };
    auto doc = VectorConverter::DXFConverter().ImportFromString(ArrayOfBlocks(65), options);
    Check(doc && Drawables(*doc).size() == 1, "a 65 x 65 array is drawn once");
    Check(warnings.find("INSERT(array of more than 4096 cells, drawn once)") != std::string::npos,
          "and reported (" + warnings + ")");
}

// A rectangle from (x0, y0) to (x1, y1) in a drawing that declares its page
// as $EXTMIN / $EXTMAX (no $EXTMIN / $EXTMAX when `declare` is false).
std::string DeclaredRectangle(double x0, double y0, double x1, double y1, double minX, double minY, double maxX,
                              double maxY, bool declare = true) {
    auto n = [](double v) { return std::to_string(v); };
    auto line = [&](double ax, double ay, double bx, double by) {
        return "  0\nLINE\n  8\n0\n 10\n" + n(ax) + "\n 20\n" + n(ay) + "\n 11\n" + n(bx) + "\n 21\n" + n(by) + "\n";
    };
    std::string header;
    if (declare)
        header = "  0\nSECTION\n  2\nHEADER\n  9\n$EXTMIN\n 10\n" + n(minX) + "\n 20\n" + n(minY) + "\n 30\n0\n"
                 "  9\n$EXTMAX\n 10\n" + n(maxX) + "\n 20\n" + n(maxY) + "\n 30\n0\n  0\nENDSEC\n";
    return header + "  0\nSECTION\n  2\nENTITIES\n" + line(x0, y0, x1, y0) + line(x1, y0, x1, y1) + line(x1, y1, x0, y1) +
           line(x0, y1, x0, y0) + "  0\nENDSEC\n  0\nEOF\n";
}

// The least x and y the imported lines reach on the page.
bool LinesCorner(const VectorDocument& doc, double& x, double& y) {
    bool any = false;
    x = y = 0;
    for (const VectorElement* e : Drawables(doc)) {
        const auto* l = dynamic_cast<const VectorLine*>(e);
        if (!l) continue;
        const double lx = std::min(l->Start.x, l->End.x), ly = std::min(l->Start.y, l->End.y);
        x = any ? std::min(x, lx) : lx;
        y = any ? std::min(y, ly) : ly;
        any = true;
    }
    return any;
}

// The page a file declares ($EXTMIN / $EXTMAX) is its own when it holds the
// drawing, wherever it starts: off the origin, or below it.
void TestDeclaredPageOffOrigin() {
    std::printf("== DXF declared page off the origin\n");
    struct Case {
        const char* what;
        double x0, y0, x1, y1, minX, minY, maxX, maxY;
    };
    const Case cases[] = {
        // Both within four times the drawing's size of the origin: a page
        // from the origin would have been taken, the drawing off its corner.
        {"a page from (100, 100)", 100, 100, 500, 400, 90, 90, 510, 410},
        // Far enough that a page from the origin would have been refused,
        // and the drawing's own outline used instead.
        {"a page from (1000, 2000)", 1000, 2000, 1400, 2300, 990, 1990, 1410, 2310},
        // Below the origin.
        {"a page from (-500, -300)", -490, -290, -90, 10, -500, -300, -80, 20},
    };
    for (const Case& c : cases) {
        auto doc = VectorConverter::DXFConverter().ImportFromString(
                DeclaredRectangle(c.x0, c.y0, c.x1, c.y1, c.minX, c.minY, c.maxX, c.maxY),
                VectorConverter::ConversionOptions());
        Check(doc != nullptr, std::string(c.what) + ": imports");
        if (!doc) continue;
        // 420 x 320 units: a usable page as it is, so one unit is one point.
        const double w = c.maxX - c.minX, h = c.maxY - c.minY;
        Check(std::fabs(doc->Size.width - w) < 1e-6 && std::fabs(doc->Size.height - h) < 1e-6,
              std::string(c.what) + ": the page is the declared " + std::to_string(w) + " x " + std::to_string(h) +
                  " (got " + std::to_string(doc->Size.width) + " x " + std::to_string(doc->Size.height) + ")");
        double x = 0, y = 0;
        // The rectangle's left edge 10 units in; its top (the file's y up)
        // 10 units below the page's top.
        Check(LinesCorner(*doc, x, y) && std::fabs(x - (c.x0 - c.minX)) < 1e-6 && std::fabs(y - (c.maxY - c.y1)) < 1e-6,
              std::string(c.what) + ": the drawing stands where the page puts it (" + std::to_string(x) + ", " +
                  std::to_string(y) + ")");
    }
    // A declared page that does not hold the drawing is not taken: the
    // drawing's own outline and a margin are.
    auto doc = VectorConverter::DXFConverter().ImportFromString(
            DeclaredRectangle(1000, 2000, 1400, 2300, 1100, 2100, 1300, 2200), VectorConverter::ConversionOptions());
    auto measured = VectorConverter::DXFConverter().ImportFromString(
            DeclaredRectangle(1000, 2000, 1400, 2300, 0, 0, 0, 0, false), VectorConverter::ConversionOptions());
    Check(doc && measured && std::fabs(doc->Size.width - measured->Size.width) < 1e-6 &&
              std::fabs(doc->Size.height - measured->Size.height) < 1e-6,
          "a declared page inside the drawing is left for the drawing's outline (" +
              (doc ? std::to_string(doc->Size.width) + " x " + std::to_string(doc->Size.height) : std::string("none")) + ")");
}

// What a limit cut short is reported apart from the entity types the reader
// does not read.
void TestLimitsReportedApart() {
    std::printf("== DXF limits reported apart from unsupported types\n");
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };
    // A 65 x 65 array (past its cap) and an entity the reader does not read.
    std::string drawing = ArrayOfBlocks(65);
    const size_t end = drawing.rfind("  0\nENDSEC\n  0\nEOF\n");
    if (end != std::string::npos) drawing.insert(end, "  0\nWIPEOUT\n  8\n0\n 10\n0\n 20\n0\n");
    auto doc = VectorConverter::DXFConverter().ImportFromString(drawing, options);
    Check(doc != nullptr, "the drawing imports");
    std::string limits, unsupported;
    for (const std::string& w : warnings) {
        if (w.rfind("DXF import: limits reached:", 0) == 0) limits = w;
        if (w.rfind("DXF import: unsupported entity types skipped:", 0) == 0) unsupported = w;
    }
    Check(limits.find("INSERT(array of more than 4096 cells, drawn once) (x1)") != std::string::npos,
          "the array's cap is a limit reached (" + limits + ")");
    Check(unsupported.find("WIPEOUT (x1)") != std::string::npos && unsupported.find("INSERT(") == std::string::npos,
          "the unsupported line names WIPEOUT and no limit (" + unsupported + ")");
    // A block that holds itself, and a budget of nothing: limits too.
    warnings.clear();
    const std::string selfInsert =
        "  0\nSECTION\n  2\nBLOCKS\n  0\nBLOCK\n  2\nLOOP\n 10\n0\n 20\n0\n"
        "  0\nLINE\n  8\n0\n 10\n0\n 20\n0\n 11\n10\n 21\n0\n"
        "  0\nINSERT\n  8\n0\n  2\nLOOP\n 10\n5\n 20\n5\n  0\nENDBLK\n  0\nENDSEC\n"
        "  0\nSECTION\n  2\nENTITIES\n  0\nINSERT\n  8\n0\n  2\nLOOP\n 10\n0\n 20\n0\n  0\nENDSEC\n  0\nEOF\n";
    VectorConverter::DXFConverter().ImportFromString(selfInsert, options);
    bool recursionIsLimit = false, recursionIsUnsupported = false;
    for (const std::string& w : warnings) {
        if (w.find("INSERT(recursive)") == std::string::npos) continue;
        recursionIsLimit = recursionIsLimit || w.rfind("DXF import: limits reached:", 0) == 0;
        recursionIsUnsupported = recursionIsUnsupported || w.rfind("DXF import: unsupported", 0) == 0;
    }
    Check(recursionIsLimit && !recursionIsUnsupported, "a block inside itself is a limit reached");
    warnings.clear();
    VectorConverter::ConversionOptions none = options;
    none.MaxBlockReferenceElements = 0;
    VectorConverter::DXFConverter().ImportFromString(ArrayOfBlocks(2), none);
    bool budgetIsLimit = false;
    for (const std::string& w : warnings)
        budgetIsLimit = budgetIsLimit || (w.rfind("DXF import: limits reached:", 0) == 0 &&
                                          w.find("INSERT(drawing too large)") != std::string::npos);
    Check(budgetIsLimit, "the block reference budget is a limit reached");
}

// A reference to a block the file does not hold is a damaged file, not an
// entity type the reader does not read: it has a warning line of its own.
void TestMissingBlocksReportedApart() {
    std::printf("== DXF references to missing blocks reported apart\n");
    std::vector<std::string> warnings;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [&](const std::string& w) { warnings.push_back(w); };
    const std::string drawing =
        "  0\nSECTION\n  2\nENTITIES\n"
        "  0\nLINE\n  8\n0\n 10\n0\n 20\n0\n 11\n100\n 21\n50\n"
        "  0\nINSERT\n  8\n0\n  2\nGHOST\n 10\n0\n 20\n0\n"        // a block the file lacks
        "  0\nINSERT\n  8\n0\n 10\n0\n 20\n0\n"                      // no block named at all
        "  0\nDIMENSION\n  8\n0\n 10\n0\n 20\n0\n"                   // no rendered block named
        "  0\nDIMENSION\n  8\n0\n  2\n*D9\n 10\n0\n 20\n0\n"        // its rendered block lacking
        "  0\nWIPEOUT\n  8\n0\n 10\n0\n 20\n0\n"                     // a type the reader does not read
        "  0\nENDSEC\n  0\nEOF\n";
    auto doc = VectorConverter::DXFConverter().ImportFromString(drawing, options);
    Check(doc != nullptr, "the drawing imports");
    std::string missing, unsupported;
    for (const std::string& w : warnings) {
        if (w.rfind("DXF import: references to missing blocks skipped:", 0) == 0) missing = w;
        if (w.rfind("DXF import: unsupported entity types skipped:", 0) == 0) unsupported = w;
    }
    for (const char* what : {"INSERT(missing block) (x1)", "INSERT(no block) (x1)",
                             "DIMENSION(no block) (x1)", "DIMENSION(missing block) (x1)"})
        Check(missing.find(what) != std::string::npos,
              std::string("the missing-block line names ") + what + " (" + missing + ")");
    Check(unsupported.find("WIPEOUT (x1)") != std::string::npos &&
              unsupported.find("INSERT(") == std::string::npos &&
              unsupported.find("DIMENSION(") == std::string::npos,
          "the unsupported line names WIPEOUT and no reference (" + unsupported + ")");
    // A drawing whose references all resolve has no such line.
    warnings.clear();
    VectorConverter::DXFConverter().ImportFromString(ArrayOfBlocks(2), options);
    bool anyMissing = false;
    for (const std::string& w : warnings)
        anyMissing = anyMissing || w.rfind("DXF import: references to missing blocks", 0) == 0;
    Check(!anyMissing, "a drawing whose blocks all exist reports no missing block");
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--write-dxf") {
        auto doc = BuildTestDocument();
        bool ok = VectorConverter::DXFConverter().Export(*doc, argv[2]);
        std::printf("%s: %s\n", argv[2], ok ? "written" : "failed");
        return ok ? 0 : 1;
    }
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) ReportFile(argv[i]);
        return 0;
    }
    TestBlockMachinery();
    TestPenWidthIgnoresBlockScale();
    TestBlockReferenceBudget();
    TestBlocksMeasuredOnce();
    TestArrayPastItsLimit();
    TestDeclaredPageOffOrigin();
    TestLimitsReportedApart();
    TestMissingBlocksReportedApart();
    TestFixture();
    TestBicycleSample();
    TestDrawingFamily();
#if !defined(_WIN32) && !defined(_WIN64)
    TestExternalConverter();
#endif
    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}

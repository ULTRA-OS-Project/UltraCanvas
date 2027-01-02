// Tests/RasterEditingTest.cpp
// Headless checks of the raster-editing layer: UCRasterLayer blend and
// composite arithmetic, UCRasterSelection shapes and algebra, the brush
// engine (strokes, opacity cap, fills, shapes, gradients, wand),
// UCRasterDocument layers / undo / redo / selection-aware filters, colour
// keying (Colour to Alpha), text layers (UltraCanvasRasterText.h), the paint
// surface's view through a resize, and the PNG and .ucraster round trips (the
// last three only with libvips).
// Author: UltraCanvas Framework

#include "UltraCanvasRasterLayer.h"
#include "UltraCanvasRasterSelection.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasBrushEngine.h"
#include "UltraCanvasRasterText.h"
#include "UltraCanvasTextFormatBar.h"   // TextFormatCharDelta, TextFormatAtCaret
#include "UltraCanvasRichDocument.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasHistogramModel.h"   // HistogramLuminosity
#include "UltraCanvasApplication.h"   // GetInstalledFontFamilies, GetFontSetGeneration
#include "UltraCanvasConfig.h"        // GetResourcesDir
#include "UltraCanvasPaintSurface.h"
#include "UltraCanvasUCDContainer.h"

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#include <vips/vips8>
#endif

#if defined(__linux__)
#include <fontconfig/fontconfig.h>
#endif
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "UltraCanvasPathUtf8.h"

using namespace UltraCanvas;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, tol) do { ++checks; if (std::abs(static_cast<int>(a) - static_cast<int>(b)) > (tol)) { ++failures; std::printf("FAIL %s:%d: %s=%d vs %s=%d\n", __FILE__, __LINE__, #a, static_cast<int>(a), #b, static_cast<int>(b)); } } while (0)

// Two listeners and the slot all hear a change; a removed listener does
// not, even when it removes itself from inside its own callback.
static void TestListeners() {
    UCRasterDocument doc(4, 4, RasterPixel(0, 0, 0, 0));
    int slotPixels = 0, aPixels = 0, bPixels = 0, aState = 0, aSelection = 0, aStructure = 0;
    doc.onPixelsChanged = [&](const Rect2Di&) { ++slotPixels; };
    UCRasterDocument::Listener a;
    a.pixelsChanged = [&](const Rect2Di& r) { ++aPixels; CHECK(r.width > 0); };
    a.stateChanged = [&]() { ++aState; };
    a.selectionChanged = [&]() { ++aSelection; };
    a.structureChanged = [&]() { ++aStructure; };
    const UCRasterDocument::ListenerId idA = doc.AddListener(a);
    UCRasterDocument::ListenerId idB = 0;
    UCRasterDocument::Listener b;
    b.pixelsChanged = [&](const Rect2Di&) { ++bPixels; doc.RemoveListener(idB); };   // once, then gone
    idB = doc.AddListener(b);
    CHECK(idA != 0 && idB != 0 && idA != idB);

    doc.NotifyChanged(Rect2Di(1, 1, 1, 1));
    CHECK(slotPixels == 1 && aPixels == 1 && bPixels == 1);
    doc.NotifyChanged(Rect2Di(1, 1, 1, 1));
    CHECK(slotPixels == 2 && aPixels == 2 && bPixels == 1);

    doc.SetModified(true);
    CHECK(aState >= 1);
    doc.GetSelection().SetRectangle(Rect2Di(0, 0, 2, 2), RasterSelectionMode::Replace);
    doc.CommitSelectionChange("Select");
    CHECK(aSelection >= 1);
    doc.AddLayer("second");
    CHECK(aStructure >= 1);

    doc.RemoveListener(idA);
    doc.RemoveListener(idA);   // twice is harmless
    const int before = aPixels;
    doc.NotifyChanged(Rect2Di(0, 0, 1, 1));
    CHECK(aPixels == before && slotPixels == 3);
}

static void TestLayerBasics() {
    UCRasterLayer l(8, 4, RasterPixel(10, 20, 30, 255), "t");
    CHECK(l.IsValid());
    CHECK(l.GetPixel(0, 0) == RasterPixel(10, 20, 30, 255));
    CHECK(l.GetPixel(-1, 0) == RasterPixel(0, 0, 0, 0));
    l.SetPixel(7, 3, RasterPixel(1, 2, 3, 4));
    CHECK(l.GetPixel(7, 3) == RasterPixel(1, 2, 3, 4));
    l.FlipHorizontal();
    CHECK(l.GetPixel(0, 3) == RasterPixel(1, 2, 3, 4));
    l.FlipVertical();
    CHECK(l.GetPixel(0, 0) == RasterPixel(1, 2, 3, 4));
    l.Rotate90(true);
    CHECK(l.GetWidth() == 4 && l.GetHeight() == 8);
    CHECK(l.GetPixel(3, 0) == RasterPixel(1, 2, 3, 4));   // top-left goes to top-right
    l.Rotate90(false);
    CHECK(l.GetPixel(0, 0) == RasterPixel(1, 2, 3, 4));
    l.ResizeCanvas(10, 6, 1, 1);
    CHECK(l.GetWidth() == 10 && l.GetPixel(1, 1) == RasterPixel(1, 2, 3, 4) && l.GetPixel(0, 0).a == 0);
    auto crop = l.CropCopy(Rect2Di(1, 1, 2, 2));
    CHECK(crop->GetWidth() == 2 && crop->GetPixel(0, 0) == RasterPixel(1, 2, 3, 4));
    CHECK(!l.IsFullyOpaque());
    CHECK(l.GetOpaqueBounds() == Rect2Di(1, 1, 8, 4) || l.GetOpaqueBounds().width == 8);
}

static void TestBlend() {
    // Normal source-over: 50 % red over opaque white -> pink
    RasterPixel out = RasterBlendPixel(RasterPixel(255, 0, 0, 128), RasterPixel(255, 255, 255, 255), 1.0f);
    CHECK_NEAR(out.r, 255, 1); CHECK_NEAR(out.g, 127, 2); CHECK_NEAR(out.b, 127, 2); CHECK(out.a == 255);
    // over transparent: colour is the source, alpha the source alpha
    out = RasterBlendPixel(RasterPixel(10, 20, 30, 100), RasterPixel(0, 0, 0, 0), 1.0f);
    CHECK(out == RasterPixel(10, 20, 30, 100));
    // coverage scales alpha
    out = RasterBlendPixel(RasterPixel(0, 0, 0, 255), RasterPixel(255, 255, 255, 255), 0.5f);
    CHECK_NEAR(out.r, 127, 2);
    // multiply of 50 % grey over 50 % grey -> 25 %
    CHECK_NEAR(RasterBlendChannel(RasterBlendMode::Multiply, 128, 128), 64, 1);
    CHECK_NEAR(RasterBlendChannel(RasterBlendMode::Screen, 128, 128), 191, 1);
    CHECK(RasterBlendChannel(RasterBlendMode::Difference, 200, 50) == 150);
    CHECK(RasterBlendChannel(RasterBlendMode::Addition, 200, 100) == 255);

    // composite onto premultiplied ARGB32
    UCRasterLayer l(2, 1, RasterPixel(255, 0, 0, 128));
    uint32_t dst[2] = { 0xFFFFFFFFu, 0x00000000u };
    l.CompositeOnto(dst, 2, 1, 2, Rect2Di(0, 0, 2, 1), 1.0f, RasterBlendMode::Normal);
    CHECK(((dst[0] >> 24) & 0xFF) == 255);
    CHECK_NEAR((dst[0] >> 16) & 0xFF, 255, 1);
    CHECK_NEAR((dst[0] >> 8) & 0xFF, 127, 2);
    CHECK_NEAR((dst[1] >> 24) & 0xFF, 128, 1);
    CHECK_NEAR((dst[1] >> 16) & 0xFF, 128, 1);   // premultiplied red
}

static void TestSelection() {
    UCRasterSelection s(20, 20);
    CHECK(!s.IsActive());
    CHECK(s.Coverage(5, 5) == 255);   // inactive == everything
    s.SetRectangle(Rect2Di(2, 2, 4, 4));
    CHECK(s.IsActive());
    CHECK(s.Coverage(3, 3) == 255 && s.Coverage(10, 10) == 0);
    CHECK(s.GetBounds() == Rect2Di(2, 2, 4, 4));
    s.SetRectangle(Rect2Di(4, 4, 4, 4), RasterSelectionMode::Add);
    CHECK(s.Coverage(7, 7) == 255 && s.Coverage(2, 2) == 255);
    s.SetRectangle(Rect2Di(0, 0, 5, 5), RasterSelectionMode::Subtract);
    CHECK(s.Coverage(2, 2) == 0 && s.Coverage(7, 7) == 255);
    s.SetRectangle(Rect2Di(6, 6, 10, 10), RasterSelectionMode::Intersect);
    CHECK(s.Coverage(7, 7) == 255 && s.Coverage(5, 5) == 0);
    s.Invert();
    CHECK(s.Coverage(7, 7) == 0 && s.Coverage(15, 15) == 255);
    s.SelectNone();
    CHECK(!s.IsActive());
    s.SetEllipse(Rect2Di(0, 0, 20, 20));
    CHECK(s.Coverage(10, 10) == 255 && s.Coverage(0, 0) == 0);
    CHECK(s.Coverage(10, 0) > 0);   // edge pixel partially covered / on the rim
    s.SetPolygon({ Point2Df(0, 0), Point2Df(10, 0), Point2Df(10, 10), Point2Df(0, 10) });
    CHECK(s.Coverage(5, 5) == 255 && s.Coverage(15, 15) == 0);
    const auto& outline = s.GetOutline();
    CHECK(!outline.empty());
    s.Feather(2);
    CHECK(s.Coverage(5, 5) == 255 && s.Coverage(10, 5) > 0 && s.Coverage(10, 5) < 255);
    s.SetRectangle(Rect2Di(5, 5, 4, 4));
    s.Grow(1);
    CHECK(s.Coverage(4, 5) == 255 && s.Coverage(3, 5) == 0);
    s.Shrink(2);
    CHECK(s.Coverage(4, 5) == 0 && s.Coverage(6, 6) == 255);
    s.Translate(3, 0);
    CHECK(s.Coverage(9, 6) == 255 && s.Coverage(6, 6) == 0);
}

// A canvas-geometry change re-shapes the selection. If the history does not
// follow, an undo restores a selection made on the old canvas: its bounds
// then fall outside the image and "Crop to Selection" quietly does nothing.
static void TestSelectionFollowsTheCanvas() {
    UCRasterDocument doc(600, 400, RasterPixel(255, 255, 255, 255));
    int selectionSignals = 0;
    doc.onSelectionChanged = [&selectionSignals]() { ++selectionSignals; };

    doc.GetSelection().SetRectangle(Rect2Di(380, 220, 134, 133));
    doc.CommitSelectionChange("Rectangle Select");
    CHECK(doc.GetSelection().IsActive() && doc.GetSelection().GetBounds().width == 134);

    const int before = selectionSignals;
    doc.CropTo(doc.GetSelection().GetBounds());
    CHECK(doc.GetWidth() == 134 && doc.GetHeight() == 133);
    // The crop dropped the selection, so the views have to be told.
    CHECK(!doc.GetSelection().IsActive());
    CHECK(selectionSignals > before);
    CHECK(doc.GetSelection().GetWidth() == doc.GetWidth());

    // Select again on the cropped canvas, then take that selection back.
    doc.GetSelection().SetRectangle(Rect2Di(10, 10, 40, 40));
    doc.CommitSelectionChange("Rectangle Select");
    doc.Undo();
    // Whatever came back has to fit the image that is actually open.
    CHECK(doc.GetSelection().GetWidth() == doc.GetWidth());
    CHECK(doc.GetSelection().GetHeight() == doc.GetHeight());

    // And cropping still works: either nothing is selected, or the selection
    // lies on this canvas and cropping to it changes the image.
    if (doc.GetSelection().IsActive()) {
        const Rect2Di bounds = doc.GetSelection().GetBounds();
        CHECK(bounds.x >= 0 && bounds.y >= 0);
        CHECK(bounds.x + bounds.width <= doc.GetWidth());
        CHECK(bounds.y + bounds.height <= doc.GetHeight());
    }
    doc.GetSelection().SetRectangle(Rect2Di(4, 4, 20, 20));
    doc.CommitSelectionChange("Rectangle Select");
    doc.CropTo(doc.GetSelection().GetBounds());
    CHECK(doc.GetWidth() == 20 && doc.GetHeight() == 20);

    // A rectangle wholly outside the canvas is a no-op, not a broken canvas.
    doc.CropTo(Rect2Di(500, 500, 10, 10));
    CHECK(doc.GetWidth() == 20 && doc.GetHeight() == 20);
}

static void TestBrush() {
    auto layer = std::make_shared<UCRasterLayer>(64, 64, RasterPixel(255, 255, 255, 255));
    UCBrushSettings s;
    s.size = 10; s.hardness = 1.0f; s.opacity = 0.5f; s.flow = 1.0f; s.spacing = 0.1f;
    UCBrushStroke stroke;
    stroke.Begin(layer, nullptr, s, BrushMode::Paint, RasterPixel(0, 0, 0, 255));
    stroke.AddPoint(10, 32);
    stroke.AddPoint(50, 32);
    // go back over the same pixels: opacity must cap, not stack
    stroke.AddPoint(10, 32);
    const Rect2Di dirty = stroke.GetDirtyBounds();
    CHECK(dirty.width > 30 && dirty.height >= 10);
    CHECK_NEAR(layer->GetPixel(30, 32).r, 127, 3);   // 50 % black over white
    CHECK(layer->GetPixel(30, 5).r == 255);           // untouched
    auto before = stroke.GetBefore();
    CHECK(before && before->GetPixel(30, 32).r == 255);
    stroke.End();

    // erase to transparency
    stroke.Begin(layer, nullptr, s, BrushMode::Erase, RasterPixel());
    stroke.AddPoint(30, 32);
    stroke.End();
    CHECK_NEAR(layer->GetPixel(30, 32).a, 127, 3);

    // selection restricts the stroke
    UCRasterSelection sel(64, 64);
    sel.SetRectangle(Rect2Di(0, 0, 32, 64));
    auto layer2 = std::make_shared<UCRasterLayer>(64, 64, RasterPixel(255, 255, 255, 255));
    s.opacity = 1.0f;
    stroke.Begin(layer2, &sel, s, BrushMode::Paint, RasterPixel(0, 0, 0, 255));
    stroke.AddPoint(28, 32);
    stroke.AddPoint(36, 32);
    stroke.End();
    CHECK(layer2->GetPixel(29, 32).r == 0 && layer2->GetPixel(35, 32).r == 255);

    // one-pixel pencil paints exactly one pixel per dab
    auto layer3 = std::make_shared<UCRasterLayer>(16, 16, RasterPixel(255, 255, 255, 255));
    UCBrushSettings pencil; pencil.size = 1; pencil.hardness = 1; pencil.antialias = false;
    stroke.Begin(layer3, nullptr, pencil, BrushMode::Paint, RasterPixel(0, 0, 0, 255));
    stroke.AddPoint(5.5f, 5.5f);
    stroke.End();
    CHECK(layer3->GetPixel(5, 5).r == 0 && layer3->GetPixel(6, 5).r == 255 && layer3->GetPixel(5, 6).r == 255);
}

static void TestRasterPaint() {
    UCRasterLayer l(40, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::ShapeStyle st;
    st.stroke = RasterPixel(0, 0, 255, 255); st.strokeWidth = 2; st.fill = RasterPixel(255, 0, 0, 255);
    Rect2Di r = RasterPaint::DrawRectangle(l, nullptr, Rect2Df(10, 10, 20, 20), st);
    CHECK(r.width > 0);
    CHECK(l.GetPixel(20, 20) == RasterPixel(255, 0, 0, 255));   // filled
    CHECK(l.GetPixel(10, 20).b == 255 && l.GetPixel(10, 20).r < 128); // outline
    CHECK(l.GetPixel(2, 2) == RasterPixel(255, 255, 255, 255));

    RasterPaint::DrawEllipse(l, nullptr, Rect2Df(0, 0, 40, 40), st);
    CHECK(l.GetPixel(20, 0).b == 255 && l.GetPixel(20, 0).r < 128);   // on the 2 px ring
    CHECK(l.GetPixel(20, 3) == RasterPixel(255, 0, 0, 255));           // inside: red fill

    UCRasterLayer g(10, 10, RasterPixel(0, 0, 0, 0));
    RasterPaint::FillGradient(g, nullptr, Point2Df(0, 5), Point2Df(10, 5), RasterPixel(0, 0, 0, 255),
                              RasterPixel(255, 255, 255, 255), RasterPaint::GradientKind::Linear);
    CHECK(g.GetPixel(0, 5).r < 30 && g.GetPixel(9, 5).r > 225 && g.GetPixel(5, 5).r > 100 && g.GetPixel(5, 5).r < 160);

    // flood fill: a white square with a black frame, fill inside
    UCRasterLayer f(20, 20, RasterPixel(255, 255, 255, 255));
    RasterPaint::ShapeStyle frame; frame.stroke = RasterPixel(0, 0, 0, 255); frame.strokeWidth = 2; frame.antialias = false;
    RasterPaint::DrawRectangle(f, nullptr, Rect2Df(5, 5, 10, 10), frame);
    Rect2Di changed = RasterPaint::FloodFill(f, nullptr, 10, 10, RasterPixel(0, 255, 0, 255), 0, true);
    CHECK(changed.width > 0 && changed.width < 12);
    CHECK(f.GetPixel(10, 10) == RasterPixel(0, 255, 0, 255));
    CHECK(f.GetPixel(1, 1) == RasterPixel(255, 255, 255, 255));    // outside untouched
    // global fill replaces every white pixel
    RasterPaint::FloodFill(f, nullptr, 1, 1, RasterPixel(0, 0, 255, 255), 0, false);
    CHECK(f.GetPixel(1, 1).b == 255 && f.GetPixel(18, 18).b == 255);
    // A transparent colour: painted over (Blend) it changes nothing; Replace
    // makes the region transparent, stored as (0, 0, 0, 0), and stops at the frame.
    UCRasterLayer t(20, 20, RasterPixel(255, 255, 255, 255));
    RasterPaint::DrawRectangle(t, nullptr, Rect2Df(5, 5, 10, 10), frame);
    const RasterPixel clear(255, 255, 255, 0);
    RasterPaint::FloodFill(t, nullptr, 10, 10, clear, 0, true);
    CHECK(t.GetPixel(10, 10) == RasterPixel(255, 255, 255, 255));
    RasterPaint::FloodFill(t, nullptr, 10, 10, clear, 0, true, nullptr, RasterBlendMode::Normal, 1.0f,
                           RasterPaint::FillCompositing::Replace);
    CHECK(t.GetPixel(10, 10) == RasterPixel(0, 0, 0, 0));
    CHECK(t.GetPixel(5, 10).a == 255 && t.GetPixel(1, 1) == RasterPixel(255, 255, 255, 255));
    // the cleared area is one region with what a new transparent layer holds
    std::vector<uint8_t> holeWand = RasterPaint::MagicWandMask(t, 10, 10, 0, true);
    CHECK(holeWand[8 * 20 + 8] == 255 && holeWand[1 * 20 + 1] == 0);
    // Replace at half opacity goes half way: the alpha halves, the colour stays white
    UCRasterLayer h(4, 4, RasterPixel(255, 255, 255, 255));
    RasterPaint::FloodFill(h, nullptr, 0, 0, clear, 0, true, nullptr, RasterBlendMode::Normal, 0.5f,
                           RasterPaint::FillCompositing::Replace);
    CHECK_NEAR(h.GetPixel(2, 2).a, 128, 1);
    CHECK(h.GetPixel(2, 2).r == 255 && h.GetPixel(2, 2).g == 255);
    // a half-transparent red replaces rather than tints: alpha 128, pure red
    RasterPaint::FloodFill(h, nullptr, 0, 0, RasterPixel(255, 0, 0, 128), 255, true, nullptr,
                           RasterBlendMode::Normal, 1.0f, RasterPaint::FillCompositing::Replace);
    CHECK(h.GetPixel(1, 1) == RasterPixel(255, 0, 0, 128));
    // for an opaque colour Replace and Blend agree, at any coverage
    for (const float cov : { 0.25f, 0.5f, 1.0f }) {
        const RasterPixel src(10, 200, 30, 255), dst(240, 20, 90, 160);
        const RasterPixel a = RasterBlendPixel(src, dst, cov), b = RasterReplacePixel(src, dst, cov);
        CHECK_NEAR(a.r, b.r, 1); CHECK_NEAR(a.g, b.g, 1); CHECK_NEAR(a.b, b.b, 1); CHECK_NEAR(a.a, b.a, 1);
    }

    std::vector<uint8_t> wand = RasterPaint::MagicWandMask(f, 10, 10, 0, true);
    CHECK(wand[10 * 20 + 10] == 255 && wand[1 * 20 + 1] == 0);

    CHECK(RasterPaint::SampleColour(f, 10, 10, 0) == RasterPixel(0, 255, 0, 255));
    CHECK(RasterPaint::PixelDistance(RasterPixel(0, 0, 0, 255), RasterPixel(255, 255, 255, 255)) == 191);

    uint8_t mask[4] = { 255, 0, 0, 255 };
    UCRasterLayer m(2, 2, RasterPixel(255, 255, 255, 255));
    RasterPaint::StampMask(m, nullptr, mask, 2, 2, 0, 0, RasterPixel(0, 0, 0, 255));
    CHECK(m.GetPixel(0, 0).r == 0 && m.GetPixel(1, 0).r == 255 && m.GetPixel(1, 1).r == 0);
}

// The Lines group's primitives: a polyline's corner and an arrow's shaft
// under its head are painted once (a translucent colour shows it), a curve
// bends where its control points say, an arrow's head is there and a wide
// shaft stops at it.
static void TestLinesCurvesArrows() {
    const RasterPixel clear(0, 0, 0, 0);
    RasterPaint::ShapeStyle half;
    half.stroke = RasterPixel(255, 0, 0, 128);
    half.strokeWidth = 4;

    // polyline: one pass, so the corner is no darker than the rest
    UCRasterLayer pl(40, 40, clear);
    const std::vector<Point2Df> corner = {Point2Df(5, 20), Point2Df(20, 20), Point2Df(20, 5)};
    Rect2Di r = RasterPaint::DrawPolygon(pl, nullptr, corner, false, half);
    CHECK(r.width > 0);
    CHECK_NEAR(pl.GetPixel(10, 20).a, 128, 2);
    CHECK_NEAR(pl.GetPixel(19, 19).a, 128, 2);   // the corner, covered by both segments
    CHECK(pl.GetPixel(12, 12).a == 0);           // open: no segment back to the start
    UCRasterLayer closedPl(40, 40, clear);
    RasterPaint::DrawPolygon(closedPl, nullptr, corner, true, half);
    CHECK(closedPl.GetPixel(12, 12).a > 100);    // closed: the third side runs through it

    // curve: bends towards the control points, not along the chord
    UCRasterLayer cv(60, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::ShapeStyle black;
    black.stroke = RasterPixel(0, 0, 0, 255);
    black.strokeWidth = 2;
    const std::vector<Point2Df> flat = RasterPaint::FlattenCubicBezier(
            Point2Df(5, 30), Point2Df(30, 0), Point2Df(30, 0), Point2Df(55, 30));
    CHECK(flat.size() >= 9);
    CHECK(flat.front().x == 5 && flat.front().y == 30 && flat.back().x == 55 && flat.back().y == 30);
    RasterPaint::DrawCurve(cv, nullptr, Point2Df(5, 30), Point2Df(30, 0), Point2Df(30, 0), Point2Df(55, 30), black);
    CHECK(cv.GetPixel(30, 7).r < 128);           // B(0.5) = (30, 7.5)
    CHECK(cv.GetPixel(30, 29).r == 255);         // the chord's middle stays white

    // arrow: the head, the shaft, nothing past the tip
    UCRasterLayer ar(60, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::DrawArrow(ar, nullptr, Point2Df(5, 20), Point2Df(55, 20), 12, 12, false, black);
    CHECK(ar.GetPixel(50, 21).r == 0);           // in the head
    CHECK(ar.GetPixel(44, 24).r == 0);           // in the head, off the 2 px shaft
    CHECK(ar.GetPixel(20, 19).r == 0);           // the shaft
    CHECK(ar.GetPixel(20, 23).r == 255);
    CHECK(ar.GetPixel(56, 20).r == 255);         // nothing past the tip
    CHECK(ar.GetPixel(12, 21).r == 255);         // no head at the tail
    UCRasterLayer both(60, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::DrawArrow(both, nullptr, Point2Df(5, 20), Point2Df(55, 20), 12, 12, true, black);
    CHECK(both.GetPixel(12, 21).r == 0);         // the head at the tail

    // a shaft wider than the point stops at the head's base
    UCRasterLayer wide(60, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::ShapeStyle thick = black;
    thick.strokeWidth = 10;
    RasterPaint::DrawArrow(wide, nullptr, Point2Df(5, 20), Point2Df(55, 20), 12, 12, false, thick);
    CHECK(wide.GetPixel(30, 16).r == 0);         // the 10 px shaft
    CHECK(wide.GetPixel(53, 15).r == 255);       // beside the point: the shaft does not reach it

    // a translucent arrow: shaft and head meet without a darker seam
    UCRasterLayer seam(60, 40, clear);
    RasterPaint::DrawArrow(seam, nullptr, Point2Df(5, 20), Point2Df(55, 20), 12, 12, false, half);
    CHECK_NEAR(seam.GetPixel(42, 19).a, 128, 2);
    CHECK_NEAR(seam.GetPixel(44, 19).a, 128, 2);

    // a head longer than the arrow is the arrow; a zero-length one is nothing
    UCRasterLayer stub(20, 40, RasterPixel(255, 255, 255, 255));
    RasterPaint::DrawArrow(stub, nullptr, Point2Df(5, 20), Point2Df(10, 20), 50, 12, false, black);
    CHECK(stub.GetPixel(8, 20).r == 0);
    CHECK(stub.GetPixel(2, 20).r == 255);
    CHECK(!RasterPaint::ArrowShape(Point2Df(5, 5), Point2Df(5, 5), 10, 10, false, 2).valid);
    CHECK(RasterPaint::DrawArrow(stub, nullptr, Point2Df(5, 5), Point2Df(5, 5), 10, 10, false, black).width == 0);
}

static void TestDocument() {
    UCRasterDocument doc(30, 20, RasterPixel(255, 255, 255, 255));
    CHECK(doc.IsValid() && doc.GetLayerCount() == 1);
    int structureEvents = 0, pixelEvents = 0;
    doc.onStructureChanged = [&]() { ++structureEvents; };
    doc.onPixelsChanged = [&](const Rect2Di&) { ++pixelEvents; };

    const int idx = doc.AddLayer("Top", RasterPixel(0, 0, 0, 0));
    CHECK(idx == 1 && doc.GetActiveLayerIndex() == 1 && structureEvents > 0);
    CHECK(doc.CanUndo());

    // pixel edit with undo
    doc.BeginEdit("Dot", 1, Rect2Di(0, 0, 30, 20));
    doc.GetLayer(1)->SetPixel(5, 5, RasterPixel(255, 0, 0, 255));
    doc.EndEdit();
    CHECK(pixelEvents > 0);
    CHECK(doc.GetLayer(1)->GetPixel(5, 5).a == 255);
    auto pm = doc.GetCompositePixmap();
    CHECK(pm && pm->GetWidth() == 30);
    CHECK((pm->GetPixel(5, 5) & 0x00FF0000u) == 0x00FF0000u);
    CHECK((pm->GetPixel(6, 5) & 0x00FFFFFFu) == 0x00FFFFFFu);   // white below shows through
    doc.Undo();
    CHECK(doc.GetLayer(1)->GetPixel(5, 5).a == 0);
    doc.Redo();
    CHECK(doc.GetLayer(1)->GetPixel(5, 5).a == 255);

    // structural undo restores the layer list
    doc.Undo(); doc.Undo();
    CHECK(doc.GetLayerCount() == 1);
    doc.Redo();
    CHECK(doc.GetLayerCount() == 2);
    doc.Redo();
    CHECK(doc.GetLayer(1)->GetPixel(5, 5).a == 255);

    // attribute edit is undoable and does not touch pixels
    doc.SetLayerOpacity(1, 0.5f);
    CHECK(doc.GetLayer(1)->opacity == 0.5f);
    doc.Undo();
    CHECK(doc.GetLayer(1)->opacity == 1.0f && doc.GetLayer(1)->GetPixel(5, 5).a == 255);

    // selection-aware fill + delete
    doc.GetSelection().SetRectangle(Rect2Di(0, 0, 10, 20));
    doc.CommitSelectionChange("sel");
    doc.FillSelection(RasterPixel(0, 255, 0, 255));
    CHECK(doc.GetLayer(1)->GetPixel(2, 2).g == 255 && doc.GetLayer(1)->GetPixel(20, 2).a == 0);
    doc.DeleteSelection();
    CHECK(doc.GetLayer(1)->GetPixel(2, 2).a == 0);
    // put the dot back (DeleteSelection erased it) and copy it out
    doc.BeginEdit("Dot again", 1, Rect2Di(5, 5, 1, 1));
    doc.GetLayer(1)->SetPixel(5, 5, RasterPixel(255, 0, 0, 255));
    doc.EndEdit();
    Point2Di origin;
    doc.GetSelection().SelectNone();
    doc.GetSelection().SetRectangle(Rect2Di(4, 4, 3, 3));
    doc.CommitSelectionChange("sel2");
    auto copied = doc.CopySelection(origin);
    CHECK(copied && copied->GetWidth() == 3 && origin.x == 4 && copied->GetPixel(1, 1).a == 255);

    // geometry
    doc.Rotate90(true);
    CHECK(doc.GetWidth() == 20 && doc.GetHeight() == 30);
    doc.Undo();
    CHECK(doc.GetWidth() == 30);
    doc.CropTo(Rect2Di(2, 2, 10, 10));
    CHECK(doc.GetWidth() == 10 && doc.GetLayer(1)->GetPixel(3, 3).a == 255);   // the (5,5) dot moved to (3,3)
    doc.ScaleImage(20, 20);
    CHECK(doc.GetWidth() == 20);
    doc.MergeLayerDown(1);
    CHECK(doc.GetLayerCount() == 1);
    doc.Undo();
    CHECK(doc.GetLayerCount() == 2);
    doc.FlattenImage();
    CHECK(doc.GetLayerCount() == 1);
    auto flat = doc.Flatten();
    CHECK(flat->GetWidth() == 20);
}

#ifdef HAS_LIBVIPS
static void TestPixelFXAndFiles() {
    UCRasterLayer l(16, 8, RasterPixel(200, 100, 50, 255));
    l.SetPixel(0, 0, RasterPixel(1, 2, 3, 4));
    PixelFX::PFXImage img = l.ToPixelFX();
    CHECK(img.Width() == 16 && img.Height() == 8 && img.Bands() == 4);
    UCRasterLayer back;
    CHECK(back.FromPixelFX(img));
    CHECK(back.GetPixel(0, 0) == RasterPixel(1, 2, 3, 4) && back.GetPixel(5, 5) == RasterPixel(200, 100, 50, 255));
    // a 3-band result gets an opaque alpha
    CHECK(back.FromPixelFX(PixelFX::Colour::ExtractBand(img, 0, 3)));
    CHECK(back.GetPixel(5, 5).a == 255);

    UCRasterDocument doc(16, 16, RasterPixel(100, 100, 100, 255));
    doc.GetSelection().SetRectangle(Rect2Di(0, 0, 8, 16));
    doc.CommitSelectionChange("half");
    CHECK(doc.ApplyFilter("Invert", [](const PixelFX::PFXImage& i) {
        PixelFX::PFXImage rgb = PixelFX::Colour::Invert(PixelFX::Colour::ExtractBand(i, 0, 3));
        return PixelFX::Colour::Bandjoin(rgb, PixelFX::Colour::ExtractBand(i, 3));
    }));
    CHECK(doc.GetLayer(0)->GetPixel(2, 2).r == 155 && doc.GetLayer(0)->GetPixel(12, 2).r == 100);
    doc.Undo();
    CHECK(doc.GetLayer(0)->GetPixel(2, 2).r == 100);
    auto preview = doc.PreviewFilter([](const PixelFX::PFXImage& i) { return PixelFX::Colour::Invert(i); });
    CHECK(preview && doc.GetLayer(0)->GetPixel(2, 2).r == 100);

    const std::string dir = (std::filesystem::temp_directory_path() / "ultracanvas-raster-test").string();
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
    std::string err;
    const std::string png = dir + "/a.png";
    CHECK(doc.SaveToFile(png, err));
    UCRasterDocument loaded;
    CHECK(loaded.LoadFromFile(png, err));
    CHECK(loaded.GetWidth() == 16 && loaded.GetLayer(0)->GetPixel(2, 2) == RasterPixel(100, 100, 100, 255));

    doc.AddLayer("Over", RasterPixel(0, 0, 0, 0));
    doc.GetLayer(1)->SetPixel(3, 3, RasterPixel(9, 8, 7, 200));
    doc.SetLayerOpacity(1, 0.25f);
    doc.SetLayerBlendMode(1, RasterBlendMode::Screen);
    const std::string proj = dir + "/a.ucraster";
    CHECK(UCRasterDocument::IsProjectFile(proj));
    CHECK(doc.SaveProject(proj, err));
    UCRasterDocument p2;
    CHECK(p2.LoadProject(proj, err));
    CHECK(p2.GetLayerCount() == 2 && p2.GetLayer(1)->name == "Over");
    CHECK(p2.GetLayer(1)->GetPixel(3, 3) == RasterPixel(9, 8, 7, 200));
    CHECK(p2.GetLayer(1)->opacity == 0.25f && p2.GetLayer(1)->blendMode == RasterBlendMode::Screen);
    std::filesystem::remove_all(UltraCanvas::PathFromUtf8(dir));
}

// Saving back over the file the document was opened from - the commonest
// save UltraPaint makes, and the one that used to fail. libvips keeps a
// finished loader in its operation cache, which for a JPEG leaves the source
// file memory-mapped; Windows refuses to truncate a file that has a mapping
// open in the process, so the save has to let go of the source first. The new
// bytes go through a temporary file next to the target, which must leave no
// trace behind it and must leave the old file alone when a save fails.
static void TestSaveOverTheOpenFile() {
    const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / "ultracanvas-raster-resave";
    std::filesystem::remove_all(UltraCanvas::PathFromUtf8(dir));
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
    const std::string jpg = (dir / "photo.jpg").string();
    std::string err;

    UCRasterDocument original(16, 16, RasterPixel(10, 120, 200, 255));
    CHECK(original.SaveToFile(jpg, err));

    UCRasterDocument doc;
    CHECK(doc.LoadFromFile(jpg, err));
    doc.GetLayer(0)->SetPixel(4, 4, RasterPixel(250, 250, 250, 255));
    CHECK(doc.SaveToFile(jpg, err));

    UCRasterDocument reopened;
    CHECK(reopened.LoadFromFile(jpg, err));
    CHECK(reopened.GetWidth() == 16 && reopened.GetHeight() == 16);
    CHECK(reopened.GetLayer(0)->GetPixel(4, 4).r > reopened.GetLayer(0)->GetPixel(12, 12).r);

    auto strays = [&dir]() {
        int n = 0;
        for (const auto& entry : std::filesystem::directory_iterator(UltraCanvas::PathFromUtf8(dir))) {
            if (entry.path().filename().string().rfind(".ucsave", 0) == 0) ++n;
        }
        return n;
    };
    CHECK(strays() == 0);

    // A save that fails must not cost the user the file that was already
    // there, and must not leave its attempt behind. An image wider than JPEG
    // can represent fails *inside* the encoder, after it has the destination
    // open - which is exactly when writing in place destroys it (libvips
    // truncates on open, so the file the user had becomes 0 bytes).
    const auto sizeBefore = std::filesystem::file_size(UltraCanvas::PathFromUtf8(jpg));
    UCRasterDocument oversized(70000, 2, RasterPixel(1, 2, 3, 255));
    CHECK(!oversized.SaveToFile(jpg, err));
    CHECK(err.find(".ucsave") == std::string::npos);   // the message names the file the caller asked for
    CHECK(std::filesystem::file_size(UltraCanvas::PathFromUtf8(jpg)) == sizeBefore);
    CHECK(strays() == 0);
    UCRasterDocument survived;
    CHECK(survived.LoadFromFile(jpg, err));
    CHECK(survived.GetWidth() == 16 && survived.GetHeight() == 16);

    // A format nothing in this build can write fails before the encoder opens
    // anything, and must be just as tidy.
    const std::string keep = (dir / "keep.zzz").string();
    { std::FILE* f = UltraCanvas::OpenFileUtf8(keep, "wb"); CHECK(f != nullptr); if (f) { std::fputs("not an image", f); std::fclose(f); } }
    UCRasterDocument unsupported(8, 8, RasterPixel(1, 2, 3, 255));
    CHECK(!unsupported.SaveToFile(keep, err));
    CHECK(err.find(".ucsave") == std::string::npos);
    CHECK(std::filesystem::file_size(UltraCanvas::PathFromUtf8(keep)) == 12);
    CHECK(strays() == 0);

    // A name without an extension (saved under "All files") has no format to
    // pick: it fails saying so, and writes nothing.
    const std::string bare = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(dir) / "untitled");
    CHECK(!unsupported.SaveToFile(bare, err));
    CHECK(err.find("no extension") != std::string::npos);
    CHECK(!std::filesystem::exists(UltraCanvas::PathFromUtf8(bare)));
    CHECK(strays() == 0);

    std::filesystem::remove_all(UltraCanvas::PathFromUtf8(dir));
}

// The export path - the one the image export dialog and every UCImageRaster
// save go through, rather than a plain document save - stages its write the
// same way: the picture that is already at the destination survives an export
// that fails, and nothing is left beside it.
static void TestExportIsStaged() {
    const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / "ultracanvas-raster-export";
    std::filesystem::remove_all(UltraCanvas::PathFromUtf8(dir));
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir));
    const std::string png = (dir / "export.png").string();
    std::string err;

    auto strays = [&dir]() {
        int n = 0;
        for (const auto& entry : std::filesystem::directory_iterator(UltraCanvas::PathFromUtf8(dir))) {
            if (entry.path().filename().string().rfind(".ucsave", 0) == 0) ++n;
        }
        return n;
    };

    UCRasterDocument doc(12, 12, RasterPixel(30, 60, 90, 255));
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::PNG;
    CHECK(doc.SaveToFile(png, err, &options));
    CHECK(strays() == 0);

    UCRasterDocument reopened;
    CHECK(reopened.LoadFromFile(png, err));
    CHECK(reopened.GetWidth() == 12 && reopened.GetLayer(0)->GetPixel(5, 5) == RasterPixel(30, 60, 90, 255));

    // Now an export that fails inside the encoder, over the file just
    // written: an image wider than JPEG can represent, once the encoder
    // already has the destination open. Written in place that empties the
    // user's picture; staged, it cannot touch it.
    const auto before = std::filesystem::file_size(UltraCanvas::PathFromUtf8(png));
    UCImageSave::ImageExportOptions oversized;
    oversized.format = UCImageSaveFormat::JPEG;
    UCRasterDocument wide(70000, 2, RasterPixel(255, 0, 0, 255));
    CHECK(!wide.SaveToFile(png, err, &oversized));
    CHECK(err.find(".ucsave") == std::string::npos);
    CHECK(std::filesystem::file_size(UltraCanvas::PathFromUtf8(png)) == before);
    CHECK(strays() == 0);

    UCRasterDocument intact;
    CHECK(intact.LoadFromFile(png, err));
    CHECK(intact.GetWidth() == 12 && intact.GetLayer(0)->GetPixel(5, 5) == RasterPixel(30, 60, 90, 255));

    // And a format no build can write, which fails before the encoder opens
    // anything.
    UCImageSave::ImageExportOptions broken;
    broken.format = static_cast<UCImageSaveFormat>(9999);
    UCRasterDocument other(4, 4, RasterPixel(255, 0, 0, 255));
    CHECK(!other.SaveToFile(png, err, &broken));
    CHECK(std::filesystem::file_size(UltraCanvas::PathFromUtf8(png)) == before);
    CHECK(strays() == 0);

    std::filesystem::remove_all(UltraCanvas::PathFromUtf8(dir));
}

// ExportToFile writes a copy: the document stays with the file it has, its
// unsaved changes stay unsaved, and the next save goes to its own file - in
// every kind of file, flat or layered. SaveToFile takes the file over.
static void TestExportIsACopy() {
    const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / "ultracanvas-raster-export-copy";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::string own = PathToUtf8(dir / "own.ucd");
    const RasterPixel blue(20, 40, 200, 255), red(220, 30, 30, 255);
    std::string err;

    UCRasterDocument doc(16, 12, blue);
    const int top = doc.AddLayer("top", RasterPixel(0, 0, 0, 0));
    CHECK(doc.SaveToFile(own, err));
    CHECK(doc.GetFilePath() == own && !doc.IsModified());

    int told = 0;
    UCRasterDocument::Listener listener;
    listener.stateChanged = [&told]() { ++told; };
    const auto id = doc.AddListener(std::move(listener));

    // Exported unchanged, then with a change that is not saved yet.
    for (const bool changed : { false, true }) {
        if (changed) {
            doc.GetLayer(top)->FillRect(Rect2Di(0, 0, 16, 12), red);
            doc.InvalidateComposite();
            doc.SetModified(true);
        }
        told = 0;
        for (const char* name : { "copy.png", "copy.ucraster", "copy.ucd" }) {
            const std::string copy = PathToUtf8(dir / name);
            CHECK(doc.ExportToFile(copy, err));
            CHECK(doc.GetFilePath() == own);
            CHECK(doc.IsModified() == changed);
            UCRasterDocument back;
            CHECK(back.LoadFromFile(copy, err));
            const auto flat = back.Flatten();
            CHECK(flat && flat->GetWidth() == 16 && flat->GetPixel(5, 5) == (changed ? red : blue));
            CHECK(back.GetLayerCount() == (UCRasterDocument::IsProjectFile(copy) ? 2 : 1));
        }
        CHECK(told == 0);   // nothing about the document changed
    }

    // A picture never saved is still without a file after an export.
    UCRasterDocument fresh(4, 4, blue);
    fresh.SetModified(true);
    CHECK(fresh.ExportToFile(PathToUtf8(dir / "fresh.png"), err));
    CHECK(fresh.GetFilePath().empty() && fresh.IsModified());

    // The next save writes the document's own file, not the copy.
    const auto copySize = std::filesystem::file_size(dir / "copy.png");
    CHECK(doc.SaveToFile(doc.GetFilePath(), err));
    CHECK(!doc.IsModified() && std::filesystem::file_size(dir / "copy.png") == copySize);
    UCRasterDocument saved;
    CHECK(saved.LoadFromFile(own, err));
    CHECK(saved.GetLayerCount() == 2 && saved.Flatten()->GetPixel(5, 5) == red);

    // And a save elsewhere does take the file over.
    const std::string png = PathToUtf8(dir / "taken.png");
    CHECK(doc.SaveToFile(png, err) && doc.GetFilePath() == png);

    // An export that fails says why and changes nothing either.
    doc.SetModified(true);
    err.clear();
    CHECK(!doc.ExportToFile(PathToUtf8(dir / "nowhere" / "copy.png"), err) && !err.empty());
    CHECK(doc.GetFilePath() == png && doc.IsModified());

    doc.RemoveListener(id);
    std::filesystem::remove_all(dir);
}

// PixelFX::Colour::ColourToAlpha - turning a colour into transparency, the
// engine behind UltraPaint's Adjust > Colour to Alpha.
static void TestColourToAlpha() {
    const std::vector<double> white = { 255, 255, 255 };
    // white, near-white, mid grey, black - distances 0, 5, 127, 255 from white
    UCRasterLayer l(4, 1, RasterPixel(255, 255, 255, 255));
    l.SetPixel(1, 0, RasterPixel(250, 250, 250, 255));
    l.SetPixel(2, 0, RasterPixel(128, 128, 128, 255));
    l.SetPixel(3, 0, RasterPixel(0, 0, 0, 255));

    auto keyed = [&](double tolerance, double softness, double amount, bool despill) {
        UCRasterLayer out;
        CHECK(out.FromPixelFX(PixelFX::Colour::ColourToAlpha(l.ToPixelFX(), white,
                                                             tolerance, softness, amount, despill)));
        return out;
    };

    // An exact match goes, everything else stays.
    UCRasterLayer hard = keyed(0, 0, 1.0, false);
    CHECK(hard.GetPixel(0, 0).a == 0);
    CHECK(hard.GetPixel(1, 0).a == 255 && hard.GetPixel(2, 0).a == 255 && hard.GetPixel(3, 0).a == 255);

    // Tolerance reaches the near-white pixel; it is the same distance the
    // magic wand and the flood fill measure, so 8 covers a difference of 5.
    UCRasterLayer tol = keyed(8, 0, 1.0, false);
    CHECK(tol.GetPixel(0, 0).a == 0 && tol.GetPixel(1, 0).a == 0);
    CHECK(tol.GetPixel(2, 0).a == 255 && tol.GetPixel(3, 0).a == 255);

    // The percentage: half transparency leaves half the alpha, it does not
    // remove the colour.
    UCRasterLayer half = keyed(8, 0, 0.5, false);
    CHECK_NEAR(half.GetPixel(0, 0).a, 128, 1);
    CHECK_NEAR(half.GetPixel(1, 0).a, 128, 1);
    CHECK(half.GetPixel(2, 0).a == 255);

    // amount 0 is a no-op however wide the tolerance.
    UCRasterLayer none = keyed(255, 0, 0.0, true);
    for (int x = 0; x < 4; ++x) CHECK(none.GetPixel(x, 0).a == 255);

    // Softness ramps rather than steps: alpha never falls as the distance from
    // the key grows, and climbs over the body of the ramp. The near-white
    // pixel sits far enough into the foot of the smoothstep to still round to
    // zero, so only the ends are pinned exactly.
    UCRasterLayer soft = keyed(0, 255, 1.0, false);
    CHECK(soft.GetPixel(0, 0).a == 0);
    CHECK(soft.GetPixel(0, 0).a <= soft.GetPixel(1, 0).a);
    CHECK(soft.GetPixel(1, 0).a < soft.GetPixel(2, 0).a);
    CHECK(soft.GetPixel(2, 0).a < soft.GetPixel(3, 0).a);
    CHECK(soft.GetPixel(3, 0).a == 255);

    // Despill un-mixes the key out of a part-transparent pixel: mid grey is
    // half black under white, so it comes back black at about half alpha.
    UCRasterLayer spill = keyed(0, 255, 1.0, true);
    CHECK_NEAR(spill.GetPixel(2, 0).a, 127, 3);
    CHECK_NEAR(spill.GetPixel(2, 0).r, 0, 3);

    // Alpha is scaled, never raised: an already-transparent pixel far from the
    // key keeps the alpha it had.
    UCRasterLayer faint(1, 1, RasterPixel(0, 0, 0, 100));
    UCRasterLayer keptFaint;
    CHECK(keptFaint.FromPixelFX(PixelFX::Colour::ColourToAlpha(faint.ToPixelFX(), white, 0, 0, 1.0, false)));
    CHECK(keptFaint.GetPixel(0, 0).a == 100);

    // An image with no alpha band gains one.
    PixelFX::PFXImage opaque = PixelFX::Colour::ExtractBand(l.ToPixelFX(), 0, 3);
    CHECK(PixelFX::Colour::ColourToAlpha(opaque, white, 0, 0, 1.0, false).Bands() == 4);

    // Through the document it is one undoable edit, clipped to the selection.
    UCRasterDocument doc(8, 4, RasterPixel(255, 255, 255, 255));
    doc.GetSelection().SetRectangle(Rect2Di(0, 0, 4, 4));
    doc.CommitSelectionChange("half");
    CHECK(doc.ApplyFilter("Colour to Alpha", [&](const PixelFX::PFXImage& i) {
        return PixelFX::Colour::ColourToAlpha(i, white, 0, 0, 1.0, false);
    }));
    CHECK(doc.GetLayer(0)->GetPixel(1, 1).a == 0);
    CHECK(doc.GetLayer(0)->GetPixel(6, 1).a == 255);
    doc.Undo();
    CHECK(doc.GetLayer(0)->GetPixel(1, 1).a == 255);
}

// PixelFX::Colour::Tint - the hue of one colour over a picture's own
// lightness, the engine behind UltraPaint's Adjust > Tint.
static void TestTint() {
    const std::vector<double> blue = { 40, 80, 220 };
    // black, white, four greys and colours, one of them half transparent
    const std::vector<RasterPixel> pixels = {
        RasterPixel(0, 0, 0, 255), RasterPixel(255, 255, 255, 255), RasterPixel(84, 84, 84, 255),
        RasterPixel(200, 200, 200, 255), RasterPixel(220, 60, 30, 128), RasterPixel(20, 200, 90, 255) };
    UCRasterLayer l(static_cast<int>(pixels.size()), 1, RasterPixel(0, 0, 0, 0));
    for (size_t x = 0; x < pixels.size(); ++x) l.SetPixel(static_cast<int>(x), 0, pixels[x]);
    auto tint = [&](const std::vector<double>& colour, double strength) {
        UCRasterLayer out;
        CHECK(out.FromPixelFX(PixelFX::Colour::Tint(l.ToPixelFX(), colour, strength)));
        CHECK(out.GetWidth() == l.GetWidth() && out.GetHeight() == 1);
        return out;
    };
    auto luma = [](const RasterPixel& p) { return HistogramLuminosity(p.r, p.g, p.b); };

    // The lightness of every pixel stays, at any strength and for a colour
    // that does not fit into the lightest and darkest pixels; so does alpha.
    for (const std::vector<double>& colour : { blue, std::vector<double>{ 255, 0, 0 }, std::vector<double>{ 0, 0, 255 },
                                               std::vector<double>{ 255, 255, 0 } }) {
        for (double strength : { 0.3, 0.5, 1.0 }) {
            UCRasterLayer out = tint(colour, strength);
            for (int x = 0; x < l.GetWidth(); ++x) {
                CHECK_NEAR(luma(out.GetPixel(x, 0)), luma(l.GetPixel(x, 0)), 1);
                CHECK(out.GetPixel(x, 0).a == l.GetPixel(x, 0).a);
            }
        }
    }

    // Black and white have no room for a colour. The luma of `blue` is 84,
    // so a grey of 84 becomes that very colour, and a lighter grey the same
    // hue: green as far between red and blue as there.
    UCRasterLayer full = tint(blue, 1.0);
    CHECK(full.GetPixel(0, 0) == pixels[0] && full.GetPixel(1, 0) == pixels[1]);
    CHECK_NEAR(full.GetPixel(2, 0).r, 40, 1);
    CHECK_NEAR(full.GetPixel(2, 0).g, 80, 1);
    CHECK_NEAR(full.GetPixel(2, 0).b, 220, 1);
    const RasterPixel light = full.GetPixel(3, 0);
    CHECK(light.b == 255 && light.g > light.r);
    CHECK(std::abs(static_cast<double>(light.g - light.r) / (light.b - light.r) - (80.0 - 40.0) / (220.0 - 40.0)) < 0.02);

    // Half the strength is half way between the picture and the full tint;
    // none leaves it alone.
    UCRasterLayer half = tint(blue, 0.5), none = tint(blue, 0.0);
    for (int x = 0; x < l.GetWidth(); ++x) {
        const RasterPixel a = l.GetPixel(x, 0), b = full.GetPixel(x, 0), h = half.GetPixel(x, 0);
        CHECK_NEAR(h.r, (a.r + b.r) / 2.0, 1);
        CHECK_NEAR(h.g, (a.g + b.g) / 2.0, 1);
        CHECK_NEAR(h.b, (a.b + b.b) / 2.0, 1);
        CHECK(none.GetPixel(x, 0) == a);
    }

    // A grey has no hue: the picture's colours go, whatever grey it is.
    for (double grey : { 0.0, 128.0, 255.0 }) {
        const RasterPixel p = tint({ grey, grey, grey }, 1.0).GetPixel(4, 0);
        CHECK(p.r == p.g && p.g == p.b);
    }

    // A picture without an alpha band stays without one; one band becomes
    // three; no colour at all is refused.
    PixelFX::PFXImage opaque = PixelFX::Colour::ExtractBand(l.ToPixelFX(), 0, 3);
    CHECK(PixelFX::Colour::Tint(opaque, blue, 0.7).Bands() == 3);
    CHECK(PixelFX::Colour::Tint(PixelFX::Colour::Grayscale(opaque), blue, 1.0).Bands() == 3);
    bool refused = false;
    try { PixelFX::Colour::Tint(opaque, {}, 1.0); } catch (const PixelFX::PixelFXException&) { refused = true; }
    CHECK(refused);
}
#endif


// ===== TEXT LAYERS =====

// Two paragraphs: "Hello " in bold and "world" in red at 24 pt, then a
// centred line in the layer's default font.
static std::shared_ptr<UCRichDocument> MakeTextDocument() {
    auto doc = std::make_shared<UCRichDocument>();
    RichDocBlock first;
    RichTextRun hello;
    hello.text = "Hello ";
    hello.bold = true;
    RichTextRun world;
    world.text = "world";
    world.color = "#CC0000";
    world.fontSizePt = 24.0f;
    first.runs = { hello, world };
    RichDocBlock second;
    RichTextRun line;
    line.text = "centred line";
    second.runs = { line };
    second.align = RichTextAlign::Center;
    doc->blocks = { first, second };
    return doc;
}

static RasterTextContent MakeTextContent() {
    RasterTextContent content;
    content.document = MakeTextDocument();
    content.x = 10.4;          // drawn from a whole pixel
    content.y = 8;
    content.width = 180;
    content.fontFamily = "Sans";
    content.fontSizePx = 20.0f;
    content.colour = RasterPixel(0, 0, 255, 255);
    return content;
}

static int CountOpaque(const UCRasterLayer& l, const Rect2Di& r) {
    int n = 0;
    for (int y = r.y; y < r.y + r.height; ++y)
        for (int x = r.x; x < r.x + r.width; ++x)
            if (l.GetPixel(x, y).a) ++n;
    return n;
}

static bool SamePixels(const UCRasterLayer& a, const UCRasterLayer& b) {
    return a.GetWidth() == b.GetWidth() && a.GetHeight() == b.GetHeight() &&
           std::equal(a.Data(), a.Data() + a.DataSize(), b.Data());
}

// The fonts a Text tool offers: every scalable family this process can set
// text in, sorted regardless of case, each once.
static void TestInstalledFontFamilies() {
    const std::vector<std::string> families = GetInstalledFontFamilies();
    CHECK(!families.empty());
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    for (size_t i = 1; i < families.size(); ++i) CHECK(lower(families[i - 1]) < lower(families[i]));
    for (const auto& f : families) CHECK(!f.empty());
}

static void TestTextLayers() {
    std::string err;
    const RasterTextContent content = MakeTextContent();
    auto layer = RenderTextLayer(content, 240, 120, err);
    CHECK(layer != nullptr);
    if (!layer) { std::printf("  RenderTextLayer: %s\n", err.c_str()); return; }
    CHECK(layer->IsTextLayer() && layer->GetWidth() == 240 && layer->GetHeight() == 120);
    CHECK(layer->name == "Hello world");
    const Rect2Dd box = layer->text->GetBox();
    CHECK(box.x == 10 && box.y == 8 && box.width == 180);
    CHECK(box.height > 20 && box.height < 112);
    const Rect2Di inside(10, 8, 180, static_cast<int>(std::ceil(box.height)));
    CHECK(CountOpaque(*layer, inside) > 100);
    CHECK(CountOpaque(*layer, layer->GetRect()) == CountOpaque(*layer, inside));   // nothing outside the box
    // The runs' own colour, the layer's colour for the rest.
    bool red = false, blue = false;
    for (int y = 0; y < 120; ++y)
        for (int x = 0; x < 240; ++x) {
            const RasterPixel p = layer->GetPixel(x, y);
            if (p.a == 255 && p.r > 150 && p.b < 60) red = true;
            if (p.a == 255 && p.b > 200 && p.r < 60) blue = true;
        }
    CHECK(red && blue);
    {
        RasterTextContent none = content;
        none.document.reset();
        CHECK(RenderTextLayer(none, 240, 120, err) == nullptr && !err.empty());
        RasterTextContent narrow = content;
        narrow.width = 0;
        CHECK(RenderTextLayer(narrow, 240, 120, err) == nullptr);
    }
    {
        UCRichDocument blank;
        CHECK(IsTextLayerDocumentEmpty(blank) && TextLayerName(blank) == "Text");
        CHECK(!IsTextLayerDocumentEmpty(*content.document));
        CHECK(TextLayerName(*content.document, 5) == "Hell\xE2\x80\xA6");
    }

    // The editor the Text tool puts on the canvas, at 1:1, draws exactly the
    // pixels the layer holds: that is the WYSIWYG promise.
    {
        auto editor = std::make_shared<UltraCanvasRichTextEdit>("probe", 0, 0, 180, 400);
        PrepareTextLayerEditor(*editor, *layer->text, 1.0);
        editor->SetDocument(std::make_shared<UCRichDocument>(*content.document));
        const int h = static_cast<int>(std::ceil(box.height));
        editor->SetBounds(Rect2Df(0, 0, 180, static_cast<float>(h)));
        UCPixmap pixmap;
        CHECK(pixmap.Init(180, h));
        auto ctx = CreateRenderContext(Size2Di(180, h), nullptr);
        ctx->Clear(Colors::Transparent);
        editor->Render(ctx.get(), Rect2Df(0, 0, 180, static_cast<float>(h)));
        ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
        pixmap.MarkDirty();
        pixmap.Flush();
        const uint32_t* px = pixmap.GetPixelData();
        int differing = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < 180; ++x)
                if (static_cast<int>(px[static_cast<size_t>(y) * pixmap.GetRawWidth() + x] >> 24) != layer->GetPixel(10 + x, 8 + y).a) ++differing;
        CHECK(differing == 0);
        CHECK(std::abs(editor->GetContentHeight() - box.height) < 0.01);
        editor->SetZoom(8.0f);   // a canvas zoom past a word processor's 5x
        CHECK(editor->GetZoom() == 8.0f);
    }

    // In the document.
    UCRasterDocument doc(240, 120, RasterPixel(255, 255, 255, 255));
    const int idx = doc.AddLayer(layer);
    CHECK(idx == 1 && doc.GetLayer(1)->IsTextLayer());
    const auto text = doc.GetLayer(1)->text;

    // Duplicating keeps it text; so do attribute edits.
    CHECK(doc.DuplicateLayer(1) == 2 && doc.GetLayer(2)->IsTextLayer());
    doc.Undo();
    doc.SetLayerOpacity(1, 0.5f);
    CHECK(doc.GetLayer(1)->text == text);
    doc.Undo();

    // An edit that changes nothing leaves it text.
    doc.BeginEdit("Nothing", 1, Rect2Di(0, 0, 4, 4));
    doc.EndEdit();
    CHECK(doc.GetLayer(1)->text == text);
    // A pixel edit makes it a bitmap; undo makes it text again, redo not.
    int structureEvents = 0;
    UCRasterDocument::Listener listener;
    listener.structureChanged = [&]() { ++structureEvents; };
    const auto listenerId = doc.AddListener(listener);
    doc.BeginEdit("Paint", 1, Rect2Di(0, 0, 4, 4));
    doc.GetLayer(1)->SetPixel(1, 1, RasterPixel(0, 255, 0, 255));
    doc.EndEdit();
    CHECK(!doc.GetLayer(1)->IsTextLayer() && structureEvents == 1);
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text && doc.GetLayer(1)->GetPixel(1, 1).a == 0);
    doc.Redo();
    CHECK(!doc.GetLayer(1)->IsTextLayer() && doc.GetLayer(1)->GetPixel(1, 1).g == 255);
    doc.Undo();
    doc.RemoveListener(listenerId);
    // A cancelled edit leaves it text.
    doc.BeginEdit("Cancelled", 1, Rect2Di(0, 0, 4, 4));
    doc.GetLayer(1)->SetPixel(1, 1, RasterPixel(0, 255, 0, 255));
    doc.CancelEdit();
    CHECK(doc.GetLayer(1)->text == text && doc.GetLayer(1)->GetPixel(1, 1).a == 0);
    // RecordEdit, the brush strokes' way, too.
    {
        auto before = doc.GetLayer(1)->Clone();
        doc.GetLayer(1)->SetPixel(2, 2, RasterPixel(0, 255, 0, 255));
        doc.RecordEdit("Stroke", 1, Rect2Di(0, 0, 4, 4), *before);
        CHECK(!doc.GetLayer(1)->IsTextLayer());
        doc.Undo();
        CHECK(doc.GetLayer(1)->text == text);
    }
    // So do a fill and a delete through the selection.
    doc.FillSelection(RasterPixel(1, 2, 3, 255));
    CHECK(!doc.GetLayer(1)->IsTextLayer());
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text);

    // The canvas growing, or a crop, moves the box with the pixels.
    doc.ResizeCanvas(300, 160, 20, 30);
    CHECK(doc.GetLayer(1)->IsTextLayer() && doc.GetLayer(1)->text->x == 30 && doc.GetLayer(1)->text->y == 38);
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text);
    doc.CropTo(Rect2Di(5, 4, 200, 100));
    CHECK(doc.GetLayer(1)->IsTextLayer() && doc.GetLayer(1)->text->x == 5 && doc.GetLayer(1)->text->y == 4);
    doc.Undo();
    // Mirroring, turning or scaling the pixels does not.
    doc.FlipHorizontal();
    CHECK(!doc.GetLayer(1)->IsTextLayer());
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text);
    doc.Rotate90(true);
    CHECK(!doc.GetLayer(1)->IsTextLayer());
    doc.Undo();
    doc.ScaleImage(120, 60);
    CHECK(!doc.GetLayer(1)->IsTextLayer());
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text);

    // A copy of the selected pixels is a picture, not words.
    Point2Di origin;
    doc.SetActiveLayerIndex(1);
    auto copied = doc.CopySelection(origin);
    CHECK(copied && !copied->IsTextLayer());

    // Editing the text: the layer drawn again, as one undo step.
    {
        RasterTextContent edited = *text;
        auto changedDoc = std::make_shared<UCRichDocument>(*text->document);
        changedDoc->blocks[1].runs[0].text = "another line";
        edited.document = changedDoc;
        auto rerendered = RenderTextLayerLike(*doc.GetLayer(1), edited, err);
        CHECK(rerendered && rerendered->text && rerendered->name == doc.GetLayer(1)->name);
        CHECK(doc.ReplaceLayer(1, rerendered, "Edit Text"));
        CHECK(doc.GetUndoLabel() == "Edit Text");
        CHECK(doc.GetLayer(1)->text->document->ToPlainText() == changedDoc->ToPlainText());
        doc.Undo();
        CHECK(doc.GetLayer(1)->text == text);
        CHECK(!doc.ReplaceLayer(1, std::make_shared<UCRasterLayer>(10, 10), "Wrong size"));
    }

    // Shown by an editor in place: out of the composite, not out of the image.
    {
        const Rect2Di inBox(10, 8, 180, static_cast<int>(std::ceil(box.height)));
        auto countComposite = [&]() {
            auto pm = doc.GetCompositePixmap();
            const uint32_t* px = pm->GetPixelData();
            int n = 0;
            for (int y = inBox.y; y < inBox.y + inBox.height; ++y)
                for (int x = inBox.x; x < inBox.x + inBox.width; ++x)
                    if ((px[static_cast<size_t>(y) * pm->GetRawWidth() + x] & 0xFFFFFF) != 0xFFFFFF) ++n;
            return n;
        };
        const int withText = countComposite();
        CHECK(withText > 100);
        doc.SetInPlaceEditLayer(doc.GetLayer(1));
        CHECK(countComposite() == 0 && doc.GetInPlaceEditLayer() == doc.GetLayer(1));
        CHECK(CountOpaque(*doc.Flatten(), inBox) > 0);
        doc.SetInPlaceEditLayer(nullptr);
        CHECK(countComposite() == withText);
    }

    // Rasterize, and Merge Down, end it.
    CHECK(!doc.RasterizeLayer(0));
    CHECK(doc.RasterizeLayer(1) && !doc.GetLayer(1)->IsTextLayer() && doc.GetUndoLabel() == "Rasterize Layer");
    CHECK(SamePixels(*doc.GetLayer(1), *layer));
    doc.Undo();
    CHECK(doc.GetLayer(1)->text == text);
    CHECK(doc.MergeLayerDown(1) && doc.GetLayerCount() == 1 && !doc.GetLayer(0)->IsTextLayer());
    doc.Undo();
    // A text layer merged onto by another stops being text too.
    CHECK(doc.AddLayer("over") == 2 && doc.MergeLayerDown(2) && !doc.GetLayer(1)->IsTextLayer());
}

#ifdef HAS_LIBVIPS
// A project keeps a text layer as text: the same pixels on opening, the same
// words, box and default font - and drawn again from what was read, the same
// pixels once more, so editing it after opening moves nothing.
static void TestTextLayerProject() {
    std::string err;
    auto layer = RenderTextLayer(MakeTextContent(), 240, 120, err);
    CHECK(layer != nullptr);
    if (!layer) return;
    UCRasterDocument doc(240, 120, RasterPixel(255, 255, 255, 255));
    doc.AddLayer(layer);
    doc.SetLayerOpacity(1, 0.75f);
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-text";
    std::filesystem::create_directories(dir);
    const std::string proj = PathToUtf8(dir / "text.ucraster");
    CHECK(doc.SaveProject(proj, err));
    UCRasterDocument loaded;
    CHECK(loaded.LoadProject(proj, err));
    CHECK(loaded.GetLayerCount() == 2);
    if (loaded.GetLayerCount() != 2) return;
    auto back = loaded.GetLayer(1);
    CHECK(back->IsTextLayer() && back->opacity == 0.75f && back->name == layer->name);
    CHECK(SamePixels(*back, *layer));
    if (!back->text) return;
    const RasterTextContent& a = *layer->text;
    const RasterTextContent& b = *back->text;
    CHECK(a.x == b.x && a.y == b.y && a.width == b.width && std::abs(a.height - b.height) < 1e-6);
    CHECK(a.fontFamily == b.fontFamily && a.fontSizePx == b.fontSizePx && a.colour == b.colour);
    CHECK(b.document && b.document->ToPlainText() == a.document->ToPlainText());
    auto again = RenderTextLayer(b, 240, 120, err);
    CHECK(again && SamePixels(*again, *layer));
    CHECK(!loaded.GetLayer(0)->IsTextLayer());
    std::filesystem::remove_all(dir);
}
#endif

// Draws `surface` at `width` x `height`, as a window does after its layout
// gave the element that size.
static void RenderSurfaceAt(UltraCanvasPaintSurface& surface, float width, float height) {
    surface.SetBounds(Rect2Df(0, 0, width, height));
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(static_cast<int>(width), static_cast<int>(height)), nullptr);
    CHECK(ctx != nullptr);
    if (ctx) surface.Render(ctx.get(), Rect2Df(0, 0, width, height));
}

// A picture shown at 100 % is its own pixels. One-pixel stripes, black and
// white, in a view with an odd number of pixels to spare either side: centred
// there the picture used to lie half a pixel off, and - smoothed, as it is
// below 200 % - every column came out the grey between its two neighbours. A
// pasted screenshot's text was soft for it.
static void TestSurfaceDrawsOnWholePixels() {
    auto doc = std::make_shared<UCRasterDocument>(64, 64, RasterPixel(255, 255, 255, 255));
    auto layer = doc->GetActiveLayer();
    CHECK(layer != nullptr);
    if (!layer) return;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; x += 2) layer->SetPixel(x, y, RasterPixel(0, 0, 0, 255));
    doc->NotifyChanged(Rect2Di(0, 0, 64, 64));

    auto surface = CreatePaintSurface("sharp-test");
    surface->SetDocument(doc);
    // 201 - 64 = 137: an odd difference both ways
    auto draw = [&surface](UCPixmap& shot) {
        surface->SetBounds(Rect2Df(0, 0, 201, 201));
        std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(201, 201), nullptr);
        CHECK(ctx != nullptr);
        if (!ctx) return false;
        surface->Render(ctx.get(), Rect2Df(0, 0, 201, 201));
        if (!shot.Init(201, 201)) return false;
        ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
        shot.MarkDirty();
        return true;
    };
    UCPixmap shot;
    CHECK(draw(shot));              // the first frame fits the picture
    surface->ZoomToActual();
    CHECK(draw(shot));
    CHECK(surface->GetZoom() == 1.0);
    const double ox = surface->GetTransform().originX, oy = surface->GetTransform().originY;
    CHECK(ox == std::floor(ox) && oy == std::floor(oy));   // on a whole pixel
    CHECK_NEAR(ox, (201 - 64) / 2.0, 1);                    // and still centred, to a pixel
    int own = 0;
    for (int x = 0; x < 64; ++x) {
        const uint32_t p = shot.GetPixel(static_cast<int>(ox) + x, static_cast<int>(oy) + 30);
        const int red = static_cast<int>((p >> 16) & 0xFF);
        if ((x % 2 == 0) ? red < 30 : red > 225) ++own;
    }
    CHECK(own == 64);   // every column the picture's own black or white, none the grey between
}

// The loupe's crosshair points at one pixel of the picture: its diagonals run
// up to that pixel's four corners, at whatever size it is shown, and change
// none of it. One red pixel on white, drawn without the crosshair and with it.
static void TestLoupeCrosshair() {
    auto doc = std::make_shared<UCRasterDocument>(41, 41, RasterPixel(255, 255, 255, 255));
    auto layer = doc->GetActiveLayer();
    CHECK(layer != nullptr);
    if (!layer) return;
    layer->SetPixel(20, 20, RasterPixel(255, 0, 0, 255));
    doc->NotifyChanged(Rect2Di(0, 0, 41, 41));

    const int size = 176;   // UltraPaint's glass inside its frame
    auto loupe = CreatePaintSurface("crosshair-loupe");
    loupe->SetLoupeMode(true);
    loupe->SetShowPixelGrid(false);
    loupe->SetDocument(doc);
    auto draw = [&loupe, size](bool crosshair, UCPixmap& shot) {
        loupe->SetLoupeCrosshair(crosshair);
        std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(size, size), nullptr);
        CHECK(ctx != nullptr);
        if (!ctx) return false;
        loupe->Render(ctx.get(), Rect2Df(0, 0, size, size));
        if (!shot.Init(size, size)) return false;
        ctx->FlushToSurface(shot.GetSurface(), Point2Dd(0, 0));
        shot.MarkDirty();
        return true;
    };
    loupe->SetBounds(Rect2Df(0, 0, size, size));
    // whole and broken zooms, small pixels and large ones
    for (double zoom : { 2.0, 3.0, 3.45, 5.0, 5.75, 7.1, 20.0, 33.3 }) {
        loupe->SetLoupeView(zoom, 20.5, 20.5);
        UCPixmap plain, marked;
        if (!draw(false, plain) || !draw(true, marked)) { CHECK(false); return; }
        int left = size, top = size, right = -1, bottom = -1, covered = 0;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const uint32_t p = plain.GetPixel(x, y);
                if (((p >> 16) & 0xFF) < 200 || ((p >> 8) & 0xFF) > 60) continue;   // not the red pixel
                left = std::min(left, x); right = std::max(right, x);
                top = std::min(top, y); bottom = std::max(bottom, y);
                if (marked.GetPixel(x, y) != p) ++covered;
            }
        }
        CHECK(right >= left && bottom >= top);
        if (right < left) continue;
        CHECK(covered == 0);                                       // nothing drawn over it
        CHECK_NEAR((left + right + 1) / 2.0, size / 2.0, 1);       // and it is the one at the centre
        CHECK_NEAR((top + bottom + 1) / 2.0, size / 2.0, 1);
        // The screen's pixel just outside each corner is the line's.
        CHECK(marked.GetPixel(left - 1, top - 1) != plain.GetPixel(left - 1, top - 1));
        CHECK(marked.GetPixel(right + 1, top - 1) != plain.GetPixel(right + 1, top - 1));
        CHECK(marked.GetPixel(left - 1, bottom + 1) != plain.GetPixel(left - 1, bottom + 1));
        CHECK(marked.GetPixel(right + 1, bottom + 1) != plain.GetPixel(right + 1, bottom + 1));
    }
}

// A resized view shows what it showed: the image point at its centre stays
// there, and an image smaller than the view is centred in it again - in the
// next frame, not at the next edit of the document.
static void TestSurfaceFollowsResize() {
    auto doc = std::make_shared<UCRasterDocument>(800, 600, RasterPixel(255, 255, 255, 255));
    auto surface = CreatePaintSurface("resize-test");
    int viewChanges = 0;
    surface->onViewChanged = [&]() { ++viewChanges; };
    surface->SetDocument(doc);

    // The first frame fits the image and centres it.
    RenderSurfaceAt(*surface, 1000, 700);
    const double zoom = surface->GetZoom();
    CHECK(zoom > 0.5 && zoom < 1.5);
    CHECK_NEAR(surface->GetTransform().originX, (1000 - 800 * zoom) / 2, 1);
    CHECK_NEAR(surface->GetTransform().originY, (700 - 600 * zoom) / 2, 1);

    // A larger window: the same zoom, the image centred in the new size.
    viewChanges = 0;
    RenderSurfaceAt(*surface, 1400, 900);
    CHECK(surface->GetZoom() == zoom);
    CHECK_NEAR(surface->GetTransform().originX, (1400 - 800 * zoom) / 2, 1);
    CHECK_NEAR(surface->GetTransform().originY, (900 - 600 * zoom) / 2, 1);
    CHECK(viewChanges == 1);   // the status bar and overlays hear of it

    // A frame at the same size moves nothing.
    viewChanges = 0;
    RenderSurfaceAt(*surface, 1400, 900);
    CHECK(viewChanges == 0);

    // Zoomed in past the view: the point at the centre stays at the centre.
    surface->SetZoom(4.0);
    surface->ScrollToImagePoint(200, 150);
    RenderSurfaceAt(*surface, 1000, 700);
    const Point2Dd centre = surface->ViewToImage(Point2Di(500, 350));
    CHECK_NEAR(centre.x, 200, 1);
    CHECK_NEAR(centre.y, 150, 1);

    // A view call between the resize and the next frame sees the new size.
    // At 1200 x 800 the centre (600, 400) shows (200, 150) at 4x, so the
    // pointer at (100, 100) is over (75, 75) - and zooming about the pointer
    // keeps that point under it.
    surface->SetBounds(Rect2Df(0, 0, 1200, 800));
    surface->SetZoomAt(8.0, Point2Di(100, 100));
    RenderSurfaceAt(*surface, 1200, 800);
    const Point2Dd underPointer = surface->ViewToImage(Point2Di(100, 100));
    CHECK_NEAR(underPointer.x, 75, 1);
    CHECK_NEAR(underPointer.y, 75, 1);

    // A document change between a resize and the frame brings the view to
    // the new size itself, and reports it like any other view move.
    RenderSurfaceAt(*surface, 1000, 700);
    surface->ZoomToFit();
    const double fitted = surface->GetZoom();
    surface->SetBounds(Rect2Df(0, 0, 1400, 900));
    viewChanges = 0;
    doc->AddLayer("resize-test-layer");
    CHECK(viewChanges == 1);
    CHECK_NEAR(surface->GetTransform().originX, (1400 - 800 * fitted) / 2, 1);
    CHECK_NEAR(surface->GetTransform().originY, (900 - 600 * fitted) / 2, 1);
    // One that moves nothing reports nothing.
    doc->AddLayer("resize-test-layer-2");
    CHECK(viewChanges == 1);

    // A loupe keeps the point SetLoupeView put at its centre.
    auto loupe = CreatePaintSurface("resize-loupe");
    loupe->SetLoupeMode(true);
    loupe->SetDocument(doc);
    loupe->SetBounds(Rect2Df(0, 0, 200, 200));
    loupe->SetLoupeView(8.0, 50, 60);
    RenderSurfaceAt(*loupe, 300, 240);
    const Point2Dd loupeCentre = loupe->ViewToImage(Point2Di(150, 120));
    CHECK_NEAR(loupeCentre.x, 50, 1);
    CHECK_NEAR(loupeCentre.y, 60, 1);
}

// The PNG IHDR's width and height (big-endian at bytes 16 and 20).
static bool PngSize(const std::vector<uint8_t>& png, int& w, int& h) {
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    if (png.size() < 24 || !std::equal(sig, sig + 8, png.begin())) return false;
    auto be = [&](size_t at) {
        return (static_cast<int>(png[at]) << 24) | (static_cast<int>(png[at + 1]) << 16) |
               (static_cast<int>(png[at + 2]) << 8) | static_cast<int>(png[at + 3]);
    };
    w = be(16);
    h = be(20);
    return true;
}

// A UCD layered image (spec 4.7) keeps what a project keeps - layers, their
// attributes, text layers as text - without libvips, and reads at every
// depth: the thumbnail, the pixels, the words.
// A text layer's letter spacing: drawn (the letters further apart), and kept
// by a *.ucd - as a version 2 text frame - and drawn the same again.
static void TestTextLetterSpacing() {
    std::string err;
    RasterTextContent tracked = MakeTextContent();
    tracked.letterSpacingPx = 4.0f;
    auto plain = RenderTextLayer(MakeTextContent(), 300, 150, err);
    auto spaced = RenderTextLayer(tracked, 300, 150, err);
    CHECK(plain && spaced);
    if (!plain || !spaced) return;
    CHECK(!SamePixels(*plain, *spaced));   // the letters moved apart

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-tracking";
    std::filesystem::create_directories(dir);
    UCRasterDocument doc(300, 150, RasterPixel(255, 255, 255, 255));
    doc.AddLayer(spaced);
    const std::string path = PathToUtf8(dir / "tracked.ucd");
    CHECK(doc.SaveToFile(path, err));
    UCRasterDocument loaded;
    CHECK(loaded.LoadFromFile(path, err));
    CHECK(loaded.GetLayerCount() == 2);
    if (loaded.GetLayerCount() == 2) {
        auto back = loaded.GetLayer(1);
        CHECK(back->IsTextLayer() && back->text && back->text->letterSpacingPx == 4.0f);
        if (back->text) {
            auto again = RenderTextLayer(*back->text, 300, 150, err);
            CHECK(again && SamePixels(*again, *spaced));
        }
    }
    std::filesystem::remove_all(dir);
}

// A word's own letter spacing (RichTextRun::letterSpacingPt, what the text
// bar gives the selected words): drawn on that word only, kept by *.ucd
// (the layer's words are ODT there), and the bar's conversions both ways.
// A line ending in a space, at the Text tool's line spacing (each line a set
// height). The space is hidden while the caret is not beside it - the layer
// is drawn so - and a line of a set height once padded that hidden space to
// its whole height: the layer's next line stood 11 px lower than the editor
// showed it while the caret was at the line's end, so the text jumped when
// an edit was finished.
static void TestTextLineEndingInSpace() {
    auto content = [](const std::string& firstLine) {
        auto doc = std::make_shared<UCRichDocument>();
        RichDocBlock first, second;
        RichTextRun one;
        one.text = firstLine;
        first.runs = { one };
        RichTextRun two;
        two.text = "second line";
        second.runs = { two };
        doc->blocks = { first, second };
        RasterTextContent c;
        c.fontFamily = "Sans";
        c.fontSizePx = 32.0f;
        c.width = 300;
        c.x = 0;
        c.y = 0;
        SetTextLineSpacing(*doc, c.fontSizePx, 120.0f);
        c.document = doc;
        return c;
    };
    std::string err;
    const RasterTextContent spacedText = content("Hello there ");
    auto plain = RenderTextLayer(content("Hello there"), 300, 200, err);
    auto spaced = RenderTextLayer(spacedText, 300, 200, err);
    CHECK(plain && spaced);
    if (!plain || !spaced) return;
    // The space draws nothing and takes no room: the same pixels, the same box.
    CHECK(SamePixels(*plain, *spaced));
    CHECK(std::abs(plain->text->height - spaced->text->height) < 0.01);

    // The editor with the caret at the first line's end (beside the space,
    // which it then shows) draws exactly the layer's pixels.
    const int h = static_cast<int>(std::ceil(spaced->text->height));
    auto editor = std::make_shared<UltraCanvasRichTextEdit>("probe", 0, 0, 300, static_cast<float>(h));
    PrepareTextLayerEditor(*editor, *spaced->text, 1.0);
    editor->SetDocument(std::make_shared<UCRichDocument>(*spacedText.document));
    editor->GetEditor().SetCaret(RichDocPosition(0, static_cast<int>(std::string("Hello there ").size())));
    UCPixmap pixmap;
    CHECK(pixmap.Init(300, h));
    auto ctx = CreateRenderContext(Size2Di(300, h), nullptr);
    ctx->Clear(Colors::Transparent);
    editor->Render(ctx.get(), Rect2Df(0, 0, 300, static_cast<float>(h)));
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.MarkDirty();
    pixmap.Flush();
    const uint32_t* px = pixmap.GetPixelData();
    int differing = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < 300; ++x)
            if (static_cast<int>(px[static_cast<size_t>(y) * pixmap.GetRawWidth() + x] >> 24) != spaced->GetPixel(x, y).a) ++differing;
    CHECK(differing == 0);
    CHECK(std::abs(editor->GetContentHeight() - spaced->text->height) < 0.01);
}

static void TestRunLetterSpacing() {
    std::string err;
    RasterTextContent spacedWord = MakeTextContent();
    auto words = std::make_shared<UCRichDocument>(*spacedWord.document);
    words->blocks[0].runs[1].letterSpacingPt = 3.0f;                   // "world"
    spacedWord.document = words;
    auto plain = RenderTextLayer(MakeTextContent(), 300, 150, err);
    auto spaced = RenderTextLayer(spacedWord, 300, 150, err);
    CHECK(plain && spaced);
    if (!plain || !spaced) return;
    CHECK(!SamePixels(*plain, *spaced));                       // "world" spread out
    // "Hello" (bold, 20 px, from x = 10) is untouched: its own pixels are
    // where they were.
    bool helloSame = true;
    for (int y = 0; y < 40 && helloSame; ++y)
        for (int x = 0; x < 50; ++x)
            if (plain->GetPixel(x, y).a != spaced->GetPixel(x, y).a) { helloSame = false; break; }
    CHECK(helloSame);
    // The first line reaches further right.
    auto inkRight = [](const UCRasterLayer& l) {
        int right = 0;
        for (int y = 0; y < 40; ++y)
            for (int x = l.GetWidth() - 1; x > right; --x)
                if (l.GetPixel(x, y).a) { right = x; break; }
        return right;
    };
    CHECK(inkRight(*spaced) > inkRight(*plain) + 8);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-word-spacing";
    std::filesystem::create_directories(dir);
    UCRasterDocument doc(300, 150, RasterPixel(255, 255, 255, 255));
    doc.AddLayer(spaced);
    const std::string path = PathToUtf8(dir / "word-spacing.ucd");
    CHECK(doc.SaveToFile(path, err));
    UCRasterDocument loaded;
    CHECK(loaded.LoadFromFile(path, err));
    if (loaded.GetLayerCount() == 2) {
        auto back = loaded.GetLayer(1);
        bool kept = false;
        if (back->text && back->text->document)
            for (const auto& block : back->text->document->blocks)
                for (const auto& run : block.runs)
                    if (run.text == "world" && run.letterSpacingPt && std::fabs(*run.letterSpacingPt - 3.0f) < 0.01f) kept = true;
        CHECK(kept);
        if (back->text) {
            auto again = RenderTextLayer(*back->text, 300, 150, err);
            CHECK(again && SamePixels(*again, *spaced));
        }
    } else {
        CHECK(loaded.GetLayerCount() == 2);
    }
    std::filesystem::remove_all(dir);

    // The text bar: letter spacing is a character attribute, in the bar's
    // unit one way (4 px = 3 pt) and back.
    CHECK(IsCharacterAttribute(TextFormatAttribute::LetterSpacing));
    CHECK(!IsCharacterAttribute(TextFormatAttribute::LineSpacing));
    TextFormat f;
    f.letterSpacing = 4.0f;
    const RichCharFormatDelta d = TextFormatCharDelta(TextFormatAttribute::LetterSpacing, f, 0.75f);
    CHECK(d.setLetterSpacing && d.letterSpacingPt && std::fabs(*d.letterSpacingPt - 3.0f) < 1e-4f);
    RichCharFormatState state;
    state.letterSpacingPt = 3.0f;
    TextFormat base;
    CHECK(std::fabs(TextFormatAtCaret(state, base, 0.75f).letterSpacing - 4.0f) < 1e-4f);
    state.letterSpacingMixed = true;
    state.letterSpacingPt.reset();
    base.letterSpacing = 1.5f;
    CHECK(TextFormatAtCaret(state, base, 0.75f).letterSpacing == 1.5f);   // mixed: the text's own
}

// The text bar's Font list follows the fonts: a font that arrives while the
// bar exists (the system fonts after a cold start on Windows, a registered
// font file) joins the list when the window lays the bar out again - the
// list made with the window held the bundled fonts alone.
static void TestFontListFollowsTheFonts() {
#if defined(__linux__)
    const std::string file = GetResourcesDir() + "media/microtex/latinmodern-math.otf";
    const std::string family = "Latin Modern Math";
    std::error_code ec;
    if (!std::filesystem::exists(PathFromUtf8(file), ec)) {
        std::printf("  (skipped: %s not found)\n", file.c_str());
        return;
    }
    auto bar = CreateTextFormatBar("font-list-test");
    auto listed = [&]() {
        const auto& families = bar->GetFontFamilies();
        return std::find(families.begin(), families.end(), family) != families.end();
    };
    if (listed()) {
        std::printf("  (skipped: %s is installed here already)\n", family.c_str());
        return;
    }
    const unsigned long before = GetFontSetGeneration();
    CHECK(FcConfigAppFontAddFile(FcConfigGetCurrent(), reinterpret_cast<const FcChar8*>(file.c_str())) == FcTrue);
    RefreshFontConfiguration();
    CHECK(GetFontSetGeneration() > before);       // the fonts changed
    CHECK(!listed());                              // the list is as it was made ...
    bar->InvalidateLayout();                       // ... until the bar is laid out again
    CHECK(listed());
#endif
}

static void TestLayeredUCD() {
    std::string err;
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-ucd";
    std::filesystem::create_directories(dir);

    UCRasterDocument doc(300, 150, RasterPixel(255, 255, 255, 255));
    const int painted = doc.AddLayer("Ebene \xC3\xBC \xE2\x80\x94 rot", RasterPixel(0, 0, 0, 0));
    doc.GetLayer(painted)->FillRect(Rect2Di(20, 30, 100, 50), RasterPixel(200, 10, 20, 180));
    doc.SetLayerOpacity(painted, 0.4f);
    doc.SetLayerBlendMode(painted, RasterBlendMode::Multiply);
    doc.SetLayerLocked(painted, true);
    const int hidden = doc.AddLayer("hidden", RasterPixel(0, 255, 0, 255));
    doc.SetLayerVisible(hidden, false);
    doc.SetLayerBlendMode(hidden, RasterBlendMode::SoftLight);
    auto text = RenderTextLayer(MakeTextContent(), 300, 150, err);
    CHECK(text != nullptr);
    if (!text) return;
    doc.AddLayer(text);
    doc.SetActiveLayerIndex(painted);

    const std::string path = PathToUtf8(dir / "layers.ucd");
    CHECK(UCRasterDocument::IsUCDFile(path) && UCRasterDocument::IsProjectFile(path));
    CHECK(doc.SaveToFile(path, err));
    CHECK(doc.GetFilePath() == path && !doc.IsModified());

    // A filer's read: header and thumbnail, nothing else.
    UCD::Header header;
    std::vector<uint8_t> thumbnail;
    CHECK(UCD::ReadHeaderAndThumbnail(path, header, thumbnail, err));
    CHECK(header.descriptor == "UCBitmap" && header.versionMajor == 2 && header.versionMinor == 3);
    CHECK(header.HasThumbnail() && header.ThumbnailIsPng() && !header.IsEncrypted());
    int tw = 0, th = 0;
    CHECK(PngSize(thumbnail, tw, th) && tw == 256 && th == 128);   // the longer side at 256

    // The container: INDX, LAYR, then a BMAP per layer and a VECT per text layer.
    UCD::Reader reader;
    CHECK(reader.Open(path, err));
    CHECK(reader.GetSections().size() == 7 && reader.GetSections()[0].type == "INDX" &&
          reader.GetSections()[1].type == "LAYR");
    CHECK(reader.FindSections("BMAP").size() == 4 && reader.FindSections("VECT").size() == 1);

    // An editor's read: everything back.
    UCRasterDocument loaded;
    CHECK(loaded.LoadFromFile(path, err));
    CHECK(loaded.GetWidth() == 300 && loaded.GetHeight() == 150 && loaded.GetLayerCount() == 4);
    if (loaded.GetLayerCount() != 4) return;
    CHECK(loaded.GetActiveLayerIndex() == painted && loaded.GetFilePath() == path && !loaded.IsModified());
    for (int i = 0; i < 4; ++i) {
        const auto a = doc.GetLayer(i), b = loaded.GetLayer(i);
        CHECK(SamePixels(*a, *b));
        CHECK(a->name == b->name && a->visible == b->visible && a->locked == b->locked);
        CHECK(a->opacity == b->opacity && a->blendMode == b->blendMode);
        CHECK(a->IsTextLayer() == b->IsTextLayer());
    }
    const auto back = loaded.GetLayer(3);
    if (back->text && text->text) {
        const RasterTextContent& a = *text->text;
        const RasterTextContent& b = *back->text;
        CHECK(a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height);
        CHECK(a.fontFamily == b.fontFamily && a.fontSizePx == b.fontSizePx && a.colour == b.colour);
        CHECK(b.document && b.document->ToPlainText() == a.document->ToPlainText());
        // The words draw again into the same pixels.
        auto again = RenderTextLayer(b, 300, 150, err);
        CHECK(again && SamePixels(*again, *text));
    }

    // A UCBitmap without a layer stack is one image: its first BMAP (here
    // RGB8, the third of UCRW's pixel formats), as the Background.
    {
        std::vector<uint8_t> bmap;
        UCD::AppendPreamble(bmap, "UCRW", 1);
        UCD::ByteWriter w(bmap);
        w.U16(2); w.U16(1); w.U8(1); w.Zeros(3);
        const uint8_t rgb[6] = { 10, 20, 30, 40, 50, 60 };
        w.Bytes(rgb, sizeof(rgb));
        UCD::Writer single("UCBitmap");
        single.AddSection("XTND", { 1, 2, 3 });       // unknown to this reader: skipped
        single.AddSection("BMAP", bmap);
        const std::string one = PathToUtf8(dir / "single.ucd");
        CHECK(single.WriteToFile(one, err));
        UCRasterDocument image;
        CHECK(image.LoadFromFile(one, err));
        CHECK(image.GetLayerCount() == 1 && image.GetWidth() == 2 && image.GetHeight() == 1);
        if (image.GetLayerCount() == 1) {
            CHECK(image.GetLayer(0)->name == "Background");
            CHECK(image.GetLayer(0)->GetPixel(1, 0) == RasterPixel(40, 50, 60, 255));
        }
    }

    // A text frame this cannot read leaves the layer the bitmap it shows;
    // an unknown blend mode composites as Normal.
    {
        std::vector<uint8_t> stack;
        UCD::ByteWriter s(stack);
        s.U8(1); s.Zeros(3); s.U32(4); s.U32(4); s.I32(0); s.U32(1);
        std::vector<uint8_t> record;
        UCD::ByteWriter r(record);
        r.U8(0x01); r.U8(99); r.U16(0); r.F32(1.0f); r.I32(1); r.I32(1);
        r.U32(0); r.U32(0); r.String16("words");
        r.U32(0xDEADBEEF);                          // a field from a later revision: skipped
        s.U32(static_cast<uint32_t>(record.size()));
        s.Bytes(record.data(), record.size());
        std::vector<uint8_t> bmap;
        UCD::AppendPreamble(bmap, "UCRW", 1);
        UCD::ByteWriter b(bmap);
        b.U16(1); b.U16(1); b.U8(0); b.Zeros(3);
        const uint8_t px[4] = { 1, 2, 3, 4 };
        b.Bytes(px, 4);
        std::vector<uint8_t> frame;
        UCD::AppendPreamble(frame, "UCTF", 1);
        UCD::ByteWriter f(frame);
        f.F64(0); f.F64(0); f.F64(4); f.F64(4); f.Zeros(4); f.F32(12.0f); f.String16("Sans");
        f.FourCC("ODT "); f.U32(5); f.Bytes("broke", 5);   // not an OpenDocument text
        UCD::Writer w("UCBitmap");
        w.AddSection("LAYR", stack);
        w.AddSection("BMAP", bmap);
        w.AddSection("VECT", frame, UCD::Compression::Uncompressed);
        const std::string odd = PathToUtf8(dir / "odd.ucd");
        CHECK(w.WriteToFile(odd, err));
        UCRasterDocument image;
        CHECK(image.LoadFromFile(odd, err));
        CHECK(image.GetLayerCount() == 1);
        if (image.GetLayerCount() == 1) {
            const auto l = image.GetLayer(0);
            CHECK(!l->IsTextLayer() && l->name == "words" && l->blendMode == RasterBlendMode::Normal);
            CHECK(l->GetPixel(1, 1) == RasterPixel(1, 2, 3, 4) && l->GetPixel(0, 0).a == 0);   // placed at (1, 1)
        }
    }

    // What this cannot open says why, and leaves the document as it was.
    {
        UCRasterDocument keep(5, 5, RasterPixel(9, 9, 9, 255));
        const std::string notUcd = PathToUtf8(dir / "not.ucd");
        { std::ofstream(PathFromUtf8(notUcd), std::ios::binary) << "UCD\x01 an old one"; }
        std::string why;
        CHECK(!keep.LoadFromFile(notUcd, why) && why.find("version 1") != std::string::npos);
        UCD::Writer empty("UCDoc");
        empty.AddSection("META", { 0 });
        const std::string doc2 = PathToUtf8(dir / "doc.ucd");
        CHECK(empty.WriteToFile(doc2, err));
        why.clear();
        CHECK(!keep.LoadFromFile(doc2, why) && why.find("holds no image") != std::string::npos);
        CHECK(keep.GetWidth() == 5 && keep.GetLayerCount() == 1);
    }
    std::filesystem::remove_all(dir);
}

// A password-protected UCD layered image: saved with the document's
// password, refused without it or with a wrong one (the open document left
// as it was), opened with it - and saved again still protected, still private.
// A copy taken for another thread to write: the image as it was then, whatever
// becomes of the document meanwhile.
static void TestTakeUCDCopy() {
    std::printf("--- a copy of an image, written by another thread ---\n");
    UCRasterDocument doc(60, 40, RasterPixel(10, 20, 30, 255));
    doc.AddLayer("Ink");
    doc.SetFilePath("/somewhere/picture.png");
    doc.SetModified(true);
    std::string err;
    const auto copy = doc.TakeUCDCopy(err);
    CHECK(copy != nullptr);
    if (!copy) return;
    doc.GetLayer(1)->SetPixel(5, 6, RasterPixel(200, 0, 0, 255));   // painted on
    doc.RemoveLayer(0);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-copy";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "taken.ucd").string();
    bool written = false;
    std::thread([&]() { written = copy->WriteToFile(path, err); }).join();
    CHECK(written);
    CHECK(doc.IsModified() && doc.GetFilePath() == "/somewhere/picture.png" && doc.GetLayerCount() == 1);
    UCRasterDocument back;
    CHECK(back.LoadUCD(path, err) && back.GetLayerCount() == 2);
    CHECK(back.GetLayer(0)->GetPixel(3, 3) == RasterPixel(10, 20, 30, 255));
    CHECK(back.GetLayer(1)->name == "Ink" && back.GetLayer(1)->GetPixel(5, 6) == RasterPixel(0, 0, 0, 0));

    // Other layers in place of the document's.
    const auto shown = std::make_shared<UCRasterLayer>(60, 40, RasterPixel(1, 2, 3, 255), "Shown");
    const auto other = doc.TakeUCDCopy(err, { doc.GetLayer(0), shown });
    CHECK(other && other->WriteToFile(path, err) && back.LoadUCD(path, err));
    CHECK(back.GetLayerCount() == 2 && back.GetLayer(1)->name == "Shown" && doc.GetLayerCount() == 1);
    CHECK(back.GetLayer(1)->GetPixel(59, 39) == RasterPixel(1, 2, 3, 255));
    std::filesystem::remove_all(dir);
}

static void TestProtectedUCD() {
    if (!UCD::EncryptionAvailable()) {
        std::printf("TestProtectedUCD: libsodium not available - skipped\n");
        return;
    }
    std::string err;
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ultracanvas-raster-ucd-pw";
    std::filesystem::create_directories(dir);
    const std::string path = PathToUtf8(dir / "secret.ucd");

    UCRasterDocument doc(64, 40, RasterPixel(10, 20, 30, 255));
    const int top = doc.AddLayer("top", RasterPixel(0, 0, 0, 0));
    doc.GetLayer(top)->FillRect(Rect2Di(4, 4, 20, 10), RasterPixel(250, 0, 0, 255));
    auto text = RenderTextLayer(MakeTextContent(), 64, 40, err);
    if (text) doc.AddLayer(text);
    CHECK(!doc.HasUCDPassword());
    doc.SetUCDPassword("p\xC3\xA4sswort", true);
    CHECK(doc.HasUCDPassword() && doc.GetUCDHidesPreview());
    CHECK(doc.SaveToFile(path, err));
    CHECK(UCRasterDocument::IsPasswordProtected(path));
    UCD::Header header;
    std::vector<uint8_t> thumb;
    CHECK(UCD::ReadHeaderAndThumbnail(path, header, thumb, err) && header.IsPrivate() && thumb.empty());

    UCRasterDocument other(3, 3, RasterPixel(1, 1, 1, 255));
    std::string why;
    CHECK(!other.LoadFromFile(path, why) && why.find("password") != std::string::npos);
    why.clear();
    CHECK(!other.LoadUCD(path, why, "passwort") && why == UCD::kWrongPassword);   // what UltraPaint asks again on
    CHECK(other.GetWidth() == 3 && other.GetLayerCount() == 1 && !other.HasUCDPassword());

    CHECK(other.LoadUCD(path, err, "p\xC3\xA4sswort"));
    CHECK(other.GetLayerCount() == doc.GetLayerCount() && other.GetWidth() == 64);
    for (int i = 0; i < std::min(other.GetLayerCount(), doc.GetLayerCount()); ++i) {
        CHECK(SamePixels(*other.GetLayer(i), *doc.GetLayer(i)));
        CHECK(other.GetLayer(i)->IsTextLayer() == doc.GetLayer(i)->IsTextLayer());
    }
    CHECK(other.HasUCDPassword() && other.GetUCDHidesPreview());

    // Saved again under another name: protected and private as it was.
    const std::string again = PathToUtf8(dir / "again.ucd");
    CHECK(other.SaveToFile(again, err));
    UCRasterDocument third;
    CHECK(!third.LoadUCD(again, why) && third.LoadUCD(again, err, "p\xC3\xA4sswort"));
    CHECK(UCD::ReadHeaderAndThumbnail(again, header, thumb, err) && header.IsPrivate());

    // The protection removed: the next save is in the clear; and opening an
    // unprotected file leaves the document without a password.
    other.SetUCDPassword("");
    const std::string plain = PathToUtf8(dir / "plain.ucd");
    CHECK(other.SaveToFile(plain, err) && !UCRasterDocument::IsPasswordProtected(plain));
    third.SetUCDPassword("x");
    CHECK(third.LoadFromFile(plain, err) && !third.HasUCDPassword());
    std::filesystem::remove_all(dir);
}

// Scale Image by method: Nearest copies pixels exactly (with or without
// libvips); every PixelFX method lands on the size asked; sharpening raises
// the contrast at an edge and leaves the transparency alone.
// FlipSelection mirrors what is selected on the active layer inside the
// selection's bounds, takes the selection along, and is one undo step; the
// pixels outside, the other layers and a locked layer are left alone.
static void TestFlipSelection() {
    const RasterPixel white(255, 255, 255, 255), red(255, 0, 0, 255), blue(0, 0, 255, 255), clear(0, 0, 0, 0);
    UCRasterDocument doc(12, 8, white);
    doc.AddLayer("Top");
    CHECK(!doc.FlipSelection(true));   // nothing selected
    auto set = [&](int x, int y, const RasterPixel& p) {
        doc.BeginEdit("Dot", 1, Rect2Di(x, y, 1, 1));
        doc.GetLayer(1)->SetPixel(x, y, p);
        doc.EndEdit();
    };
    set(2, 2, red);      // the selection's left column
    set(3, 2, RasterPixel(10, 200, 30, 90));   // half transparent
    set(9, 2, blue);     // outside
    auto at = [&](int x, int y) { return doc.GetLayer(1)->GetPixel(x, y); };

    // an L: the row y = 2 from x = 2 to 7, and the column x = 2 down to y = 5
    std::vector<uint8_t> mask(12 * 8, 0);
    for (int x = 2; x <= 7; ++x) mask[2 * 12 + x] = 255;
    for (int y = 2; y <= 5; ++y) mask[static_cast<size_t>(y) * 12 + 2] = 255;
    doc.GetSelection().SetMask(mask);
    doc.CommitSelectionChange("L");

    int selectionEvents = 0;
    doc.onSelectionChanged = [&]() { ++selectionEvents; };
    CHECK(doc.FlipSelection(true));
    CHECK(at(7, 2) == red && at(2, 2) == clear);
    CHECK(at(6, 2) == RasterPixel(10, 200, 30, 90) && at(3, 2) == clear);
    CHECK(at(9, 2) == blue);
    CHECK(doc.GetLayer(0)->GetPixel(2, 2) == white && doc.GetLayer(0)->GetPixel(7, 2) == white);
    CHECK(doc.GetSelection().Coverage(7, 5) == 255 && doc.GetSelection().Coverage(2, 5) == 0);   // the L is mirrored
    CHECK(selectionEvents == 1);
    auto pm = doc.GetCompositePixmap();
    CHECK(pm && (pm->GetPixel(7, 2) & 0x00FFFFFFu) == 0x00FF0000u && (pm->GetPixel(2, 2) & 0x00FFFFFFu) == 0x00FFFFFFu);

    doc.Undo();          // one step: the pixels and the selection
    CHECK(at(2, 2) == red && at(7, 2) == clear);
    CHECK(doc.GetSelection().Coverage(2, 5) == 255 && doc.GetSelection().Coverage(7, 5) == 0);
    doc.Redo();
    CHECK(at(7, 2) == red && doc.GetSelection().Coverage(7, 5) == 255);
    CHECK(doc.FlipSelection(true));   // twice is as before
    CHECK(at(2, 2) == red && at(3, 2) == RasterPixel(10, 200, 30, 90) && doc.GetSelection().GetMask() == mask);

    CHECK(doc.FlipSelection(false));  // top to bottom: bounds y = 2 .. 5
    CHECK(at(2, 5) == red && at(2, 2) == clear && doc.GetSelection().Coverage(7, 5) == 255);

    doc.SetLayerLocked(1, true);
    CHECK(!doc.FlipSelection(false) && at(2, 5) == red);
}

static void TestScaleMethods() {
    {
        UCRasterDocument doc(2, 2, RasterPixel(0, 0, 0, 0));
        auto l = doc.GetLayer(0);
        l->SetPixel(0, 0, RasterPixel(255, 0, 0, 255));
        l->SetPixel(1, 0, RasterPixel(0, 255, 0, 255));
        l->SetPixel(0, 1, RasterPixel(0, 0, 255, 128));
        l->SetPixel(1, 1, RasterPixel(10, 20, 30, 0));
        UCScaleImageOptions nearest;
        nearest.method = UCResampleMethod::Nearest;
        nearest.sharpen = 1.0;   // nothing to sharpen in hard pixels: still exact
        doc.ScaleImage(6, 6, nearest);
        auto s = doc.GetLayer(0);
        CHECK(doc.GetWidth() == 6 && doc.GetHeight() == 6);
        bool exact = true;
        for (int y = 0; y < 6; ++y)
            for (int x = 0; x < 6; ++x) {
                const RasterPixel want = l->GetPixel(x / 3, y / 3);
                const RasterPixel got = s->GetPixel(x, y);
                exact = exact && got.r == want.r && got.g == want.g && got.b == want.b && got.a == want.a;
            }
        CHECK(exact);
        doc.Undo();
        CHECK(doc.GetWidth() == 2);
    }
    {
        // Down by a non-whole factor: each new pixel one of the old ones
        UCRasterLayer l(5, 1, RasterPixel(0, 0, 0, 255));
        for (int x = 0; x < 5; ++x) l.SetPixel(x, 0, RasterPixel(static_cast<uint8_t>(x * 50), 0, 0, 255));
        l.ResampleNearest(2, 1);
        CHECK(l.GetWidth() == 2 && l.GetPixel(0, 0).r == 50 && l.GetPixel(1, 0).r == 150);
    }
#ifdef HAS_LIBVIPS
    for (UCResampleMethod m : { UCResampleMethod::Bilinear, UCResampleMethod::Bicubic, UCResampleMethod::Mitchell,
                                UCResampleMethod::Lanczos2, UCResampleMethod::Lanczos3 }) {
        UCRasterDocument doc(8, 8, RasterPixel(200, 100, 50, 255));
        UCScaleImageOptions o;
        o.method = m;
        doc.ScaleImage(20, 13, o);
        CHECK(doc.GetWidth() == 20 && doc.GetHeight() == 13);
        CHECK(doc.GetLayer(0)->GetWidth() == 20 && doc.GetLayer(0)->GetHeight() == 13);
        CHECK_NEAR(doc.GetLayer(0)->GetPixel(10, 6).r, 200, 2);   // a flat colour stays flat
    }
    // A grey step, half see-through below: enlarged 4x with and without sharpening
    auto scaled = [](double sharpen) {
        UCRasterDocument doc(8, 8, RasterPixel(64, 64, 64, 255));
        auto l = doc.GetLayer(0);
        for (int y = 0; y < 8; ++y)
            for (int x = 4; x < 8; ++x) l->SetPixel(x, y, RasterPixel(192, 192, 192, 255));
        for (int y = 4; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                RasterPixel p = l->GetPixel(x, y);
                p.a = 128;
                l->SetPixel(x, y, p);
            }
        UCScaleImageOptions o;
        o.sharpen = sharpen;
        doc.ScaleImage(32, 32, o);
        return doc.GetLayer(0)->Clone();
    };
    auto soft = scaled(0.0), sharp = scaled(1.0);
    // Just either side of the step (old column 4 starts at new x 16)
    CHECK(sharp->GetPixel(14, 4).r < soft->GetPixel(14, 4).r);
    CHECK(sharp->GetPixel(17, 4).r > soft->GetPixel(17, 4).r);
    bool alphaKept = true;
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x) alphaKept = alphaKept && sharp->GetPixel(x, y).a == soft->GetPixel(x, y).a;
    CHECK(alphaKept);
#endif
}

// A viewer may show in a layer what is no part of the picture: UltraPaint's
// adjustments before Apply. Told that the picture is about to change, it takes
// it out. Without that, whatever copies a layer - turning, scaling, even a new
// opacity - keeps it, and shown again it is there twice.
namespace {
    struct TriedOut {
        UCRasterDocument& doc;
        std::shared_ptr<UCRasterLayer> own;       // the layer's own pixels
        std::weak_ptr<UCRasterLayer> layer;
        UCRasterDocument::ListenerId id = 0;
        int told = 0;

        explicit TriedOut(UCRasterDocument& d) : doc(d) {
            UCRasterDocument::Listener l;
            l.aboutToChange = [this]() { ++told; Lift(); };
            id = doc.AddListener(std::move(l));
        }
        ~TriedOut() { doc.RemoveListener(id); }

        void Show() {   // everything 40 darker
            auto active = doc.GetActiveLayer();
            own = active->Clone();
            layer = active;
            for (int y = 0; y < active->GetHeight(); ++y)
                for (int x = 0; x < active->GetWidth(); ++x)
                    for (int c = 0; c < 3; ++c) {
                        uint8_t& v = active->Row(y)[x * 4 + c];
                        v = static_cast<uint8_t>(std::max(0, v - 40));
                    }
            doc.NotifyChanged(active->GetRect());
        }
        void Lift() {
            if (auto shownOn = layer.lock(); shownOn && own) shownOn->CopyFrom(*own, 0, 0);
            own.reset();
            layer.reset();
        }
    };

    // All layers, one after the other: what the picture is made of.
    std::vector<uint8_t> PixelsOfAll(const UCRasterDocument& doc) {
        std::vector<uint8_t> all;
        for (const auto& l : doc.GetLayers()) all.insert(all.end(), l->Data(), l->Data() + l->DataSize());
        return all;
    }

    void MakePicture(UCRasterDocument& doc) {
        doc.GetLayer(0)->FillRect(Rect2Di(0, 0, 9, 5), RasterPixel(200, 120, 90, 255));
        doc.AddLayer("upper", RasterPixel(0, 0, 0, 0));
        doc.GetActiveLayer()->FillRect(Rect2Di(3, 2, 8, 6), RasterPixel(90, 210, 140, 255));
        doc.InvalidateComposite();
        doc.GetSelection().SetRectangle(Rect2Di(1, 1, 7, 5), RasterSelectionMode::Replace);
        doc.CommitSelectionChange("Select");
    }
}

static void TestNothingTriedOutIsKept() {
    struct Change { const char* name; std::function<void(UCRasterDocument&)> run; };
    const std::vector<Change> changes = {
        { "flip horizontal", [](UCRasterDocument& d) { d.FlipHorizontal(); } },
        { "flip vertical",   [](UCRasterDocument& d) { d.FlipVertical(); } },
        { "rotate 90",       [](UCRasterDocument& d) { d.Rotate90(true); } },
        { "rotate 180",      [](UCRasterDocument& d) { d.Rotate180(); } },
        { "scale",           [](UCRasterDocument& d) { d.ScaleImage(32, 24); } },
        { "canvas size",     [](UCRasterDocument& d) { d.ResizeCanvas(20, 20, 2, 2); } },
        { "crop",            [](UCRasterDocument& d) { d.CropTo(Rect2Di(1, 1, 7, 5)); } },
        { "flatten",         [](UCRasterDocument& d) { d.FlattenImage(); } },
        { "merge down",      [](UCRasterDocument& d) { d.MergeLayerDown(1); } },
        { "duplicate",       [](UCRasterDocument& d) { d.DuplicateLayer(1); } },
        { "add layer",       [](UCRasterDocument& d) { d.AddLayer("new", RasterPixel(1, 2, 3, 255)); } },
        { "delete layer",    [](UCRasterDocument& d) { d.RemoveLayer(1); } },
        { "move layer",      [](UCRasterDocument& d) { d.MoveLayer(1, 0); } },
        { "opacity",         [](UCRasterDocument& d) { d.SetLayerOpacity(1, 0.5f); } },
        { "blend mode",      [](UCRasterDocument& d) { d.SetLayerBlendMode(1, RasterBlendMode::Multiply); } },
        { "name",            [](UCRasterDocument& d) { d.SetLayerName(1, "another"); } },
        { "visible",         [](UCRasterDocument& d) { d.SetLayerVisible(1, false); } },
        { "locked",          [](UCRasterDocument& d) { d.SetLayerLocked(1, true); } },
        { "flip selection",  [](UCRasterDocument& d) { d.FlipSelection(true); } },
        { "delete",          [](UCRasterDocument& d) { d.DeleteSelection(); } },
        { "fill",            [](UCRasterDocument& d) { d.FillSelection(RasterPixel(10, 20, 30, 128)); } },
#ifdef HAS_LIBVIPS
        { "filter",          [](UCRasterDocument& d) { d.ApplyFilter("Blur", [](const PixelFX::PFXImage& i) { return PixelFX::Convolution::GaussianBlur(i, 1.5); }); } },
        { "straighten",      [](UCRasterDocument& d) { d.Straighten(5.0); } },
#endif
        // As the tools do it: into the layer, and recorded afterwards.
        { "a stroke",        [](UCRasterDocument& d) {
            d.AboutToChange();
            auto layer = d.GetActiveLayer();
            const auto before = layer->Clone();
            layer->FillRect(Rect2Di(2, 2, 6, 3), RasterPixel(250, 250, 10, 255));
            d.RecordEdit("Stroke", d.GetActiveLayerIndex(), layer->GetRect(), *before);
        } },
    };
    for (const Change& change : changes) {
        UCRasterDocument plain(16, 12, RasterPixel(180, 170, 160, 255)), shown(16, 12, RasterPixel(180, 170, 160, 255));
        MakePicture(plain);
        MakePicture(shown);
        const auto start = PixelsOfAll(plain);
        TriedOut trial(shown);
        int wrong = 0;

        trial.Show();
        change.run(plain);
        change.run(shown);
        const auto after = PixelsOfAll(plain);
        if (after != PixelsOfAll(shown) || trial.told == 0) ++wrong;

        // Shown again on the result, and then back and forth.
        trial.Show();
        plain.Undo();
        shown.Undo();
        if (PixelsOfAll(plain) != start || PixelsOfAll(shown) != start) ++wrong;
        trial.Show();
        shown.Redo();
        if (PixelsOfAll(shown) != after) ++wrong;
        trial.Show();
        trial.Lift();
        if (PixelsOfAll(shown) != after) ++wrong;

        ++checks;
        if (wrong) { ++failures; std::printf("FAIL tried out and kept: %s (%d)\n", change.name, wrong); }
    }
}

int main() {
    TestNothingTriedOutIsKept();
#ifdef HAS_LIBVIPS
    if (VIPS_INIT("RasterEditingTest")) { std::printf("vips init failed\n"); return 1; }
#endif
    TestListeners();
    TestLayerBasics();
    TestBlend();
    TestSelection();
    TestSelectionFollowsTheCanvas();
    TestBrush();
    TestRasterPaint();
    TestLinesCurvesArrows();
    TestDocument();
    TestFlipSelection();
    TestScaleMethods();
    TestInstalledFontFamilies();
    TestTextLayers();
    TestSurfaceDrawsOnWholePixels();
    TestLoupeCrosshair();
    TestSurfaceFollowsResize();
    TestLayeredUCD();
    TestTextLetterSpacing();
    TestRunLetterSpacing();
    TestTextLineEndingInSpace();
    TestFontListFollowsTheFonts();
    TestTakeUCDCopy();
    TestProtectedUCD();
#ifdef HAS_LIBVIPS
    TestTextLayerProject();
    TestPixelFXAndFiles();
    TestSaveOverTheOpenFile();
    TestExportIsStaged();
    TestExportIsACopy();
    TestColourToAlpha();
    TestTint();
#endif
    std::printf("RasterEditingTest: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

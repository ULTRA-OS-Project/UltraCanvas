// Tests/ToolbarMagnificationTest.cpp
// The items of a dock grow under the pointer.
//
// ItemMagnification is the arithmetic: the point under the pointer stays where
// it is (or the icon pointed at would slide away from under it), the items
// beside it are pushed out and keep their order without a gap or an overlap,
// and what is further away than the radius keeps its size.
//
// UltraCanvasToolbar puts its items through it: the one under the pointer as
// large as the scale says, each item standing on the edge the bar lies on, a
// badge at its item's corner, the icon drawn at the item's size, and every
// item back at its place at rest afterwards - also when a layout pass came in
// between, which puts the items at rest and must not have them grow from
// where they had grown to.
//
// No window: the toolbar is laid out by the layout engine alone.
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasItemMagnification.h"
#include "UltraCanvasToolbar.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++g_failures;
}

bool Same(float a, float b, float tolerance = 0.05f) { return std::fabs(a - b) <= tolerance; }
bool Same(const Rect2Df& a, const Rect2Df& b) {
    return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.width, b.width) && Same(a.height, b.height);
}

void TestArithmetic() {
    std::printf("Places along a bar\n");
    ItemMagnification by;
    by.scale = 2.0f;
    by.radius = 90.0f;
    by.pointer = 200.0f;

    Check(Same(by.Place(200.0f), 200.0f), "the point under the pointer stays");
    Check(Same(by.ScaleAt(200.0f), 2.0f), "and is as large as the scale says");
    Check(Same(by.ScaleAt(290.0f), 1.0f) && Same(by.ScaleAt(10.0f), 1.0f), "from the radius on the size is the one at rest");
    Check(by.Place(240.0f) > 240.0f && by.Place(160.0f) < 160.0f, "what is beside it is pushed out, both ways");
    Check(Same(by.Place(400.0f) - 400.0f, by.LengthAdded() / 2.0f) &&
                  Same(0.0f - by.Place(0.0f), by.LengthAdded() / 2.0f),
          "past the radius everything moves by half of what the bar grew");
    Check(Same(by.ScaleAt(230.0f), by.ScaleAt(170.0f)) && by.ScaleAt(230.0f) > by.ScaleAt(260.0f),
          "the size falls off evenly to both sides");

    bool inOrder = true, back = true;
    for (float at = 0.0f; at < 400.0f; at += 1.0f) {
        inOrder = inOrder && by.Place(at + 1.0f) > by.Place(at);
        back = back && Same(by.PlaceAtRest(by.Place(at)), at);
    }
    Check(inOrder, "no two points change their order");
    Check(back, "PlaceAtRest undoes Place");

    by.amount = 0.0f;
    Check(!by.IsActive() && Same(by.Place(240.0f), 240.0f) && by.LengthAdded() == 0.0f, "at rest nothing moves");
    by.amount = 0.5f;
    Check(Same(by.ScaleAt(200.0f), 1.5f), "half way grown is half of it");
    by.amount = 1.0f;
    by.scale = 1.0f;
    Check(!by.IsActive(), "a scale of 1 is none");
}

void LayOut(UltraCanvasToolbar& toolbar, float width, float height) {
    CSSLayout::LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = height;
    CSSLayout::MeasureConstraints mc{{CSSLayout::ConstraintMode::AtMost, width}, {CSSLayout::ConstraintMode::AtMost, height}};
    toolbar.Measure(mc, ctx);
    toolbar.Arrange(Rect2Df{0, 0, width, height}, ctx);
}

void TestToolbar(ToolbarPosition position, const std::string& name) {
    std::printf("A toolbar %s\n", name.c_str());
    const bool vertical = position == ToolbarPosition::Left || position == ToolbarPosition::Right;
    auto toolbar = std::make_shared<UltraCanvasToolbar>("dock", 0, 0, 0, 0);
    toolbar->SetOrientation(vertical ? ToolbarOrientation::Vertical : ToolbarOrientation::Horizontal);
    toolbar->SetToolbarPosition(position);
    toolbar->SetOverflowMode(ToolbarOverflowMode::OverflowNone);
    std::vector<std::shared_ptr<UltraCanvasButton>> items;
    for (int i = 0; i < 7; ++i) {
        auto item = toolbar->AddButton("item" + std::to_string(i), "", "", []() {});
        item->SetElementSize(Size2Df(36, 36));
        item->SetIconSize(24, 24);
        item->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        items.push_back(item);
    }
    const float length = 320.0f, thickness = 50.0f;
    LayOut(*toolbar, vertical ? thickness : length, vertical ? length : thickness);

    std::vector<Rect2Df> rest;
    for (const auto& item : items) rest.push_back(item->GetBounds());
    const auto from = [vertical](const Rect2Df& r) { return vertical ? r.y : r.x; };
    const auto along = [vertical](const Rect2Df& r) { return vertical ? r.height : r.width; };
    const auto across = [vertical](const Rect2Df& r) { return vertical ? r.width : r.height; };
    // The side that stands on the screen's edge
    const auto foot = [position](const Rect2Df& r) {
        switch (position) {
            case ToolbarPosition::Bottom: return r.y + r.height;
            case ToolbarPosition::Right:  return r.x + r.width;
            case ToolbarPosition::Left:   return r.x;
            default:                      return r.y;
        }
    };
    Check(along(rest[3]) > 0 && from(rest[4]) > from(rest[3]), "its items are laid out");

    ItemMagnification by;
    by.scale = 2.0f;
    by.radius = 90.0f;
    by.pointer = from(rest[3]) + along(rest[3]) / 2.0f;
    toolbar->Magnify(by);
    const auto check = [&](const std::string& when) {
        bool joined = true, stands = true, square = true, atRest = true;
        for (size_t i = 0; i < items.size(); ++i) {
            const Rect2Df now = items[i]->GetBounds();
            if (i > 0) joined = joined && from(now) >= from(items[i - 1]->GetBounds()) + along(items[i - 1]->GetBounds());
            stands = stands && Same(foot(now), foot(rest[i]));
            square = square && Same(along(now) / along(rest[i]), across(now) / across(rest[i]));
            atRest = atRest && Same(toolbar->GetItemRestBounds(*items[i]), rest[i]);
        }
        const float grown = along(items[3]->GetBounds()) / along(rest[3]);
        Check(grown > 1.85f && grown <= 2.0f, when + "the item under the pointer is about twice as large");
        Check(along(items[2]->GetBounds()) > along(rest[2]) &&
                      Same(along(items[2]->GetBounds()), along(items[4]->GetBounds()), 0.5f),
              when + "the ones beside it grow less, both alike");
        Check(Same(along(items[0]->GetBounds()), along(rest[0]), 0.5f), when + "the far ones keep their size");
        Check(joined, when + "no item lies over the next");
        Check(stands, when + "each stands on the edge the bar lies on");
        Check(square, when + "and keeps its shape");
        Check(Same(items[3]->GetIconScale(), grown, 0.01f), when + "its icon is drawn as large");
        Check(atRest, when + "the places at rest are known");
    };
    Check(toolbar->IsMagnified(), "it says it is magnified");
    check("");
    // A layout pass while grown - a badge, a name - starts from rest again.
    LayOut(*toolbar, vertical ? thickness : length, vertical ? length : thickness);
    check("after a layout pass ");

    by.amount = 0.0f;
    toolbar->Magnify(by);
    bool back = !toolbar->IsMagnified();
    for (size_t i = 0; i < items.size(); ++i) {
        back = back && Same(items[i]->GetBounds(), rest[i]) && items[i]->GetIconScale() == 1.0f;
    }
    Check(back, "and everything goes back where it was");
}

void TestPreset() {
    std::printf("The dock preset\n");
    auto dock = ToolbarPresets::CreateDockStyleToolbar();
    Check(dock && dock->GetAppearance().enableMagnification && dock->GetAppearance().magnificationScale > 1.0f,
          "grows its items by itself");
    auto plain = std::make_shared<UltraCanvasToolbar>("plain", 0, 0, 0, 0);
    Check(!plain->GetAppearance().enableMagnification && !plain->IsMagnified(), "another toolbar does not");
}

}  // namespace

int main() {
    std::printf("=== Toolbar magnification test ===\n");
    TestArithmetic();
    TestToolbar(ToolbarPosition::Bottom, "at the bottom");
    TestToolbar(ToolbarPosition::Top, "at the top");
    TestToolbar(ToolbarPosition::Left, "on the left");
    TestToolbar(ToolbarPosition::Right, "on the right");
    TestPreset();
    std::printf(g_failures ? "%d FAILED\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}

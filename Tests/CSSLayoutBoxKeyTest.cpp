// Tests/CSSLayoutBoxKeyTest.cpp
// A container's cached layout belongs to the padding and border it was
// computed with, as much as to the constraints.
//
// A scrolling container learns only after it has placed its children whether
// its vertical scrollbar shows. When it does, the container arranges again at
// the same rectangle with a strip of its right padding kept free for the bar.
// The engine found its cached lines and sizes under the same constraints and
// used them: the heights the children had in the wider content, laid out in
// the narrower one. UltraPaint's Adjust panel had a wrapping row of five
// buttons in such a container - three to a line before the bar, two after -
// which was placed in three lines at the height of two, its last button
// under the section that follows.
//
// Pure geometry: the chips are boxes of a set size.
//
// Usage: CSSLayoutBoxKeyTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "CSSLayout/CSSLayout.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::CSSLayout;

static int g_failures = 0;

static void CheckNear(float actual, float expected, const char* what, float tol = 0.01f) {
    if (std::fabs(actual - expected) > tol) {
        std::printf("  FAIL: %s = %.2f (expected %.2f)\n", what, actual, expected);
        ++g_failures;
    } else {
        std::printf("  ok:   %s = %.2f\n", what, actual);
    }
}

// A button: as wide as its word, 28 high.
struct Chip : Element {
    float natural = 80.0f;
    static constexpr float kHeight = 28.0f;

    Size2Df MeasureOwnContent(std::optional<float>, const LayoutContext&) override {
        return Size2Df(natural, kHeight);
    }
    void ComputeIntrinsicSizes(const LayoutContext&) override {
        intrinsic.valid = true;
        intrinsic.minContentWidth = intrinsic.maxContentWidth = natural;
        intrinsic.minContentHeight = intrinsic.maxContentHeight = kHeight;
    }
};

static LayoutContext Context(float width) {
    LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = 800.0f;
    return ctx;
}

// The Adjust panel's scrolling column: a wrapping row of five buttons, a
// section under it.
struct Panel {
    std::shared_ptr<Element> column, row;
    std::vector<std::shared_ptr<Chip>> chips;
    std::shared_ptr<Chip> section;
};

static Panel BuildPanel() {
    Panel p;
    p.column = std::make_shared<Element>();
    p.column->id = "column";
    p.column->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(AlignItems::Stretch);
    p.row = std::make_shared<Element>();
    p.row->id = "row";
    p.row->layout.SetFlexRow().SetFlexWrap(FlexWrap::Wrap).SetFlexGap(5).SetFlexAlignItems(AlignItems::Center);
    p.row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(AlignSelf::Stretch);
    for (float width : {96.0f, 88.0f, 82.0f, 96.0f, 90.0f}) {
        auto chip = std::make_shared<Chip>();
        chip->natural = width;
        chip->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        p.row->AddChild(chip);
        p.chips.push_back(chip);
    }
    p.column->AddChild(p.row);
    p.section = std::make_shared<Chip>();
    p.section->id = "section";
    p.section->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    p.column->AddChild(p.section);
    return p;
}

int main() {
    std::printf("CSSLayout box-key tests\n");
    const float kWidth = 284.0f, kHeight = 400.0f;
    const Rect2Df rect{ 0, 0, kWidth, kHeight };
    const LayoutContext ctx = Context(kWidth);
    const MeasureConstraints exact{ { ConstraintMode::Exact, kWidth }, { ConstraintMode::Exact, kHeight } };

    std::printf("\n-- a wrapping row in a column: three buttons and two --\n");
    Panel p = BuildPanel();
    p.column->Measure(exact, ctx);
    p.column->Arrange(rect, ctx);
    CheckNear(p.chips[2]->finalBounds.y, 0.0f, "the third button is on the first line");
    CheckNear(p.row->finalBounds.height, 61.0f, "the row is two lines high");
    CheckNear(p.section->finalBounds.y, 69.0f, "the section starts under it");

    // What UltraCanvasContainer::Arrange does once its scrollbar shows: the
    // same rectangle, the bar's width more padding, and nothing invalidated.
    std::printf("\n-- arranged again with a scrollbar's width of padding: two, two and one --\n");
    p.column->box.padding.right = Dimension::Px(14.0f);
    p.column->Arrange(rect, ctx);
    CheckNear(p.row->finalBounds.width, 270.0f, "the row is the bar narrower");
    CheckNear(p.chips[2]->finalBounds.y, 33.0f, "the third button is on the second line");
    CheckNear(p.chips[4]->finalBounds.y, 66.0f, "the fifth on a third");
    CheckNear(p.row->finalBounds.height, 94.0f, "the row is three lines high");
    CheckNear(p.section->finalBounds.y, 102.0f, "the section starts under the third line");

    // And when the bar goes again.
    std::printf("\n-- the padding back as it was: three and two again --\n");
    p.column->box.padding.right = Dimension::Px(0.0f);
    p.column->Arrange(rect, ctx);
    CheckNear(p.row->finalBounds.width, 284.0f, "the row is full width");
    CheckNear(p.row->finalBounds.height, 61.0f, "the row is two lines high");
    CheckNear(p.section->finalBounds.y, 69.0f, "the section starts under it");

    // The same rectangle and the same box: still a cache hit.
    std::printf("\n-- nothing changed: nothing is computed again --\n");
    {
        const int before = p.column->ComputedLayout() ? p.column->ComputedLayout()->recomputeCount : -1;
        p.column->Arrange(rect, ctx);
        const int after = p.column->ComputedLayout() ? p.column->ComputedLayout()->recomputeCount : -2;
        CheckNear(static_cast<float>(after), static_cast<float>(before), "the column's layout count");
    }

    // A border narrows the content as padding does.
    std::printf("\n-- a border instead of padding --\n");
    p.column->box.border.left = Dimension::Px(14.0f);
    p.column->Arrange(rect, ctx);
    CheckNear(p.row->finalBounds.height, 94.0f, "the row is three lines high");
    CheckNear(p.section->finalBounds.y, 102.0f, "the section starts under the third line");
    p.column->box.border.left = Dimension::Px(0.0f);

    // A grid sizes its tracks from the content box too.
    std::printf("\n-- a grid of two equal columns --\n");
    {
        auto grid = std::make_shared<Element>();
        grid->id = "grid";
        GridTrackSize half;
        half.kind = GridTrackSizeKind::Fr;
        half.value = Dimension::Fr(1.0f);
        grid->layout.SetGrid().SetGridColumns({ half, half });
        grid->layout.SetGridJustifyItems(JustifyItems::Stretch);
        auto left = std::make_shared<Chip>();
        auto right = std::make_shared<Chip>();
        left->layoutItem.SetGridRowColSimplified(0, 0);
        right->layoutItem.SetGridRowColSimplified(0, 1);
        grid->AddChild(left);
        grid->AddChild(right);
        const Rect2Df gridRect{ 0, 0, 200.0f, 100.0f };
        const LayoutContext gridCtx = Context(200.0f);
        grid->Measure(MeasureConstraints{ { ConstraintMode::Exact, 200.0f }, { ConstraintMode::Exact, 100.0f } }, gridCtx);
        grid->Arrange(gridRect, gridCtx);
        CheckNear(right->finalBounds.x, 100.0f, "the second column starts half way");
        grid->box.padding.right = Dimension::Px(40.0f);
        grid->Arrange(gridRect, gridCtx);
        CheckNear(right->finalBounds.x, 80.0f, "with 40 of padding it starts at half of what is left");
        CheckNear(right->finalBounds.width, 80.0f, "and is that wide");
    }

    std::printf("\n%d failed\n", g_failures);
    return g_failures;
}

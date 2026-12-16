// Tests/CSSLayoutFlexBaseSizeTest.cpp
// A flex line's free space is shared out from the items' flex base sizes
// (CSS Flexbox 9.7); an item's minimum or maximum only decides where it stops.
//
// The engine shared it out on top of the hypothetical sizes - the base sizes
// already raised to the minimum. Two buttons with flex: 1 1 0 (grow, shrink,
// a zero basis: "half the line each") and their words' widths as minimum came
// out as their own word plus half of what was left, so "Auto" was narrower
// than "Equalize" in UltraPaint's Adjust panel. Shared out from the base
// sizes they are equal, and a button whose word needs more than its share
// keeps its word's width while the others share the rest.
//
// The engine also froze every item a minimum or maximum had caught in a
// round; CSS freezes only the kind the line as a whole came out wrong for
// (the last case below).
//
// Pure geometry: the items are boxes.
//
// Usage: CSSLayoutFlexBaseSizeTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "CSSLayout/CSSLayout.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <optional>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::CSSLayout;

static int g_failures = 0;

static void CheckNear(float actual, float expected, const char* what, float tol = 0.02f) {
    if (std::fabs(actual - expected) > tol) {
        std::printf("  FAIL: %s = %.2f (expected %.2f)\n", what, actual, expected);
        ++g_failures;
    } else {
        std::printf("  ok:   %s = %.2f\n", what, actual);
    }
}

// A box with a content width of its own (its word).
struct Box : Element {
    float content = 0.0f;
    Size2Df MeasureOwnContent(std::optional<float>, const LayoutContext&) override {
        return Size2Df(content, 20.0f);
    }
    void ComputeIntrinsicSizes(const LayoutContext&) override {
        intrinsic.valid = true;
        intrinsic.minContentWidth = intrinsic.maxContentWidth = content;
        intrinsic.minContentHeight = intrinsic.maxContentHeight = 20.0f;
    }
};

struct Spec {
    float grow = 1.0f, shrink = 1.0f;
    std::optional<float> basis;      // none: auto
    std::optional<float> width;      // a set width
    float content = 0.0f;            // the word's width
    std::optional<float> min, max;
};

struct Row {
    std::shared_ptr<Element> row;
    std::vector<std::shared_ptr<Box>> items;
    float Width(size_t i) const { return items[i]->finalBounds.width; }
    float X(size_t i) const { return items[i]->finalBounds.x; }
};

static Row LayOut(float width, float gap, std::initializer_list<Spec> specs) {
    Row r;
    r.row = std::make_shared<Element>();
    r.row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(AlignItems::Stretch);
    for (const Spec& spec : specs) {
        auto box = std::make_shared<Box>();
        box->content = spec.content;
        box->layoutItem.SetFlexGrow(spec.grow).SetFlexShrink(spec.shrink);
        if (spec.basis) box->layoutItem.SetFlexBasis(Dimension::Px(*spec.basis));
        if (spec.width) box->size.width = Dimension::Px(*spec.width);
        if (spec.min || spec.max) {
            box->boxConstraints = BoxConstraints{};
            if (spec.min) box->boxConstraints->minWidth = Dimension::Px(*spec.min);
            if (spec.max) box->boxConstraints->maxWidth = Dimension::Px(*spec.max);
        }
        r.row->AddChild(box);
        r.items.push_back(box);
    }
    LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = 600.0f;
    const MeasureConstraints exact{ { ConstraintMode::Exact, width }, { ConstraintMode::Exact, 28.0f } };
    r.row->Measure(exact, ctx);
    r.row->Arrange(Rect2Df{ 0, 0, width, 28.0f }, ctx);
    return r;
}

int main() {
    std::printf("CSSLayout flex base size tests\n");

    std::printf("\n-- two buttons, flex: 1 1 0, their words 80 and 105 wide: half the line each --\n");
    {
        Row r = LayOut(253.0f, 6.0f, { { .basis = 0.0f, .content = 80.0f, .min = 80.0f },
                                       { .basis = 0.0f, .content = 105.0f, .min = 105.0f } });
        CheckNear(r.Width(0), 123.5f, "the first button");
        CheckNear(r.Width(1), 123.5f, "the second button");
        CheckNear(r.X(1), 129.5f, "the second starts after the first and the gap");
    }

    std::printf("\n-- a word that needs more than half keeps its width; the other takes the rest --\n");
    {
        Row r = LayOut(253.0f, 6.0f, { { .basis = 0.0f, .content = 80.0f, .min = 80.0f },
                                       { .basis = 0.0f, .content = 140.0f, .min = 140.0f } });
        CheckNear(r.Width(0), 107.0f, "the first button");
        CheckNear(r.Width(1), 140.0f, "the second button (its word)");
    }

    std::printf("\n-- three, one needing half the line: the two others share the other half --\n");
    {
        Row r = LayOut(300.0f, 0.0f, { { .basis = 0.0f, .min = 150.0f }, { .basis = 0.0f, .min = 20.0f },
                                       { .basis = 0.0f, .min = 20.0f } });
        CheckNear(r.Width(0), 150.0f, "the first");
        CheckNear(r.Width(1), 75.0f, "the second");
        CheckNear(r.Width(2), 75.0f, "the third");
    }

    std::printf("\n-- an empty half beside one button: it is half the line, not its word plus half the rest --\n");
    {
        Row r = LayOut(253.0f, 5.0f, { { .basis = 0.0f, .content = 79.0f, .min = 79.0f }, { .basis = 0.0f } });
        CheckNear(r.Width(0), 124.0f, "the button");
        CheckNear(r.Width(1), 124.0f, "the empty half");
    }

    std::printf("\n-- a set width below the minimum grows from the set width --\n");
    {
        // 84 wide by its constructor, 100 by its word: CSS grows both from 84.
        Row r = LayOut(300.0f, 0.0f, { { .width = 84.0f, .min = 100.0f }, { .width = 84.0f, .min = 60.0f } });
        CheckNear(r.Width(0), 150.0f, "the first");
        CheckNear(r.Width(1), 150.0f, "the second");
    }

    std::printf("\n-- a maximum: it stops there, the other takes what is left --\n");
    {
        Row r = LayOut(300.0f, 0.0f, { { .basis = 0.0f, .max = 50.0f }, { .basis = 0.0f } });
        CheckNear(r.Width(0), 50.0f, "the first (its maximum)");
        CheckNear(r.Width(1), 250.0f, "the second");
    }

    // What has not changed.
    std::printf("\n-- basis auto: each its content plus an equal part, as before --\n");
    {
        Row r = LayOut(300.0f, 0.0f, { { .content = 60.0f }, { .content = 100.0f } });
        CheckNear(r.Width(0), 130.0f, "the first");
        CheckNear(r.Width(1), 170.0f, "the second");
    }
    std::printf("\n-- an item that does not grow keeps its size, minimum and all --\n");
    {
        Row r = LayOut(300.0f, 0.0f, { { .grow = 0.0f, .width = 40.0f, .min = 70.0f }, { .basis = 0.0f } });
        CheckNear(r.Width(0), 70.0f, "the fixed one (its minimum)");
        CheckNear(r.Width(1), 230.0f, "the growing one");
    }
    std::printf("\n-- too wide a line shrinks by size, as before --\n");
    {
        Row r = LayOut(240.0f, 0.0f, { { .width = 200.0f }, { .width = 100.0f } });
        CheckNear(r.Width(0), 160.0f, "the first");
        CheckNear(r.Width(1), 80.0f, "the second");
    }
    std::printf("\n-- shrinking stops at a minimum; the other gives up the rest --\n");
    {
        Row r = LayOut(240.0f, 0.0f, { { .width = 200.0f, .min = 180.0f }, { .width = 100.0f } });
        CheckNear(r.Width(0), 180.0f, "the first (its minimum)");
        CheckNear(r.Width(1), 60.0f, "the second");
    }
    std::printf("\n-- shrinking: a zero basis held up by its minimum stays at the minimum --\n");
    {
        Row r = LayOut(200.0f, 0.0f, { { .basis = 0.0f, .min = 80.0f }, { .width = 200.0f } });
        CheckNear(r.Width(0), 80.0f, "the first (its minimum)");
        CheckNear(r.Width(1), 120.0f, "the second gives up the 80");
    }

    // One round raises A to its minimum (+80) and cuts B to its maximum
    // (-10): the line is 70 too long, so only A is frozen, and B and C share
    // what is left - 60 each, under B's maximum. Freezing B at 90 as well
    // left C with 30.
    std::printf("\n-- a minimum and a maximum caught in the same round: only the minimum is frozen --\n");
    {
        Row r = LayOut(300.0f, 0.0f, { { .basis = 0.0f, .min = 180.0f }, { .basis = 0.0f, .max = 90.0f },
                                       { .basis = 0.0f } });
        CheckNear(r.Width(0), 180.0f, "A (its minimum)");
        CheckNear(r.Width(1), 60.0f, "B");
        CheckNear(r.Width(2), 60.0f, "C");
    }

    std::printf("\n%d failed\n", g_failures);
    return g_failures;
}

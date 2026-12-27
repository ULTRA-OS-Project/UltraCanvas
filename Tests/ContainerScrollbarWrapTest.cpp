// Tests/ContainerScrollbarWrapTest.cpp
// A scrolling container whose scrollbar shows lays its children out again in
// the width the bar leaves - and gives each the height it has in that width.
//
// The container arranges twice at the same rectangle, the second time with a
// strip of its padding kept free for the bar. The layout engine answered the
// second pass from the first one's cache (same constraints), so a wrapping
// row that broke into one more line in the narrower content kept the height
// it had before: its last line was drawn over what follows it. UltraPaint's
// Adjust panel had that row; see also CSSLayoutBoxKeyTest, the same in pure
// geometry.
//
// Headless: real containers, no window.
//
// Usage: ContainerScrollbarWrapTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {
int failures = 0;
void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

constexpr float kChipW = 64.0f, kChipH = 28.0f, kGap = 5.0f;

struct Column {
    std::shared_ptr<UltraCanvasContainer> scroll, row, below;
    std::vector<std::shared_ptr<UltraCanvasContainer>> chips;
};

// A scrolling column `width` wide and 120 high: a wrapping row of five
// chips, and under it a block `belowHeight` high.
Column Build(float width, float belowHeight) {
    Column c;
    c.scroll = CreateScrollableContainer("scroll", 0, 0, static_cast<int>(width), 120);
    ContainerStyle style = c.scroll->GetContainerStyle();
    style.autoShowHorizontalScrollbar = false;
    c.scroll->SetContainerStyle(style);
    c.scroll->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    c.row = std::make_shared<UltraCanvasContainer>("row", 0, 0, 0, 0);
    c.row->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(kGap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    c.row->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    for (int i = 0; i < 5; ++i) {
        auto chip = std::make_shared<UltraCanvasContainer>("chip-" + std::to_string(i), 0, 0,
                                                           static_cast<int>(kChipW), static_cast<int>(kChipH));
        chip->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        c.row->AddChild(chip);
        c.chips.push_back(chip);
    }
    c.scroll->AddChild(c.row);

    c.below = std::make_shared<UltraCanvasContainer>("below", 0, 0, 0, static_cast<int>(belowHeight));
    c.below->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    c.scroll->AddChild(c.below);
    return c;
}

void LayOut(Column& c, float width) {
    CSSLayout::LayoutContext ctx;
    ctx.viewportWidth = width;
    ctx.viewportHeight = 120.0f;
    const CSSLayout::MeasureConstraints exact{ { CSSLayout::ConstraintMode::Exact, width },
                                               { CSSLayout::ConstraintMode::Exact, 120.0f } };
    c.scroll->Measure(exact, ctx);
    c.scroll->Arrange(Rect2Df{ 0, 0, width, 120.0f }, ctx);
}

int Lines(const Column& c) {
    std::vector<float> tops;
    for (const auto& chip : c.chips) {
        const float y = chip->finalBounds.y;
        if (std::none_of(tops.begin(), tops.end(), [y](float t) { return std::fabs(t - y) < 0.5f; })) tops.push_back(y);
    }
    return static_cast<int>(tops.size());
}

float LowestChip(const Column& c) {
    float bottom = 0.0f;
    for (const auto& chip : c.chips) bottom = std::max(bottom, chip->finalBounds.y + chip->finalBounds.height);
    return bottom;
}
} // namespace

int main() {
    // Three chips fit the full width, and no longer once the bar has taken its strip.
    const float track = static_cast<float>(Build(300, 10).scroll->GetContainerStyle().scrollbarStyle.trackSize);
    const float width = 3 * kChipW + 2 * kGap + track / 2.0f;
    std::printf("the scrollbar's track is %.0f wide, the column %.0f\n", track, width);
    Check(track >= 2.0f, "the scrollbar takes room");

    std::printf("-- content that fits: no bar, three chips and two --\n");
    {
        Column c = Build(width, 20);
        LayOut(c, width);
        Check(Lines(c) == 2, "two lines of chips");
        Check(std::fabs(c.row->finalBounds.height - (2 * kChipH + kGap)) < 0.5f, "the row is two lines high");
        Check(c.below->finalBounds.y >= c.row->finalBounds.y + LowestChip(c) - 0.5f, "the block starts under the chips");
    }

    std::printf("-- content taller than the column: the bar shows, two chips to a line --\n");
    {
        Column c = Build(width, 300);
        LayOut(c, width);
        Check(Lines(c) == 3, "three lines of chips");
        Check(std::fabs(c.row->finalBounds.width - (width - track)) < 0.5f, "the row ends where the bar begins");
        Check(std::fabs(c.row->finalBounds.height - (3 * kChipH + 2 * kGap)) < 0.5f,
              "the row is three lines high (" + std::to_string(c.row->finalBounds.height) + ")");
        Check(LowestChip(c) <= c.row->finalBounds.height + 0.5f, "no chip below the row's own edge");
        Check(c.below->finalBounds.y >= c.row->finalBounds.y + LowestChip(c) - 0.5f,
              "the block starts under the last line of chips");

        // Again, as a window lays out again after any change elsewhere.
        LayOut(c, width);
        Check(Lines(c) == 3 && std::fabs(c.row->finalBounds.height - (3 * kChipH + 2 * kGap)) < 0.5f,
              "laid out a second time it is the same");
    }

    std::printf("%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures;
}

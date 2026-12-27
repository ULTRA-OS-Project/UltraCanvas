// Tests/ColumnsTreeAlignmentTest.cpp
// UltraCanvasColumnsTreeView: a column's title and its cells are on the side
// the column is aligned to, whatever the direction of their text. An Arabic
// or Hebrew title of a right-aligned column stood at the column's left, over
// numbers at its right. Read from the pixels of the drawn view, without a
// window; no display.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraCanvasColumnsTreeView.h"
#include "UltraCanvasRenderContext.h"

#include <cairo.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

using namespace UltraCanvas;

static int testCount = 0, failCount = 0;
static void Check(bool ok, const std::string& what) {
    ++testCount;
    if (!ok) { ++failCount; std::printf("FAIL: %s\n", what.c_str()); }
}

namespace {

constexpr int kWidth = 600, kHeight = 120, kHeader = 24, kRow = 24;
constexpr int kColumn = 200;   // each of the two columns after the tree's own

const std::string kLatin  = "Memory";
const std::string kHebrew = "\xD7\x96\xD7\x99\xD7\x9B\xD7\xA8\xD7\x95\xD7\x9F";              // "memory"
const std::string kArabic = "\xD8\xA7\xD9\x84\xD8\xB0\xD8\xA7\xD9\x83\xD8\xB1\xD8\xA9";      // "the memory"

// Where something is drawn between two edges in a band of the picture.
struct Ink {
    int left = -1, right = -1;
    bool Any() const { return left >= 0; }
};

}  // namespace

int main() {
    // The view with one title and one cell in its middle column, everything
    // else empty, as it is drawn.
    const auto draw = [](const std::string& title, const std::string& cell, TextAlignment alignment,
                         const std::function<void(const std::function<Ink(int, int)>&)>& look) {
        auto ctx = CreateRenderContext(Size2Di(kWidth, kHeight), nullptr);
        if (!ctx) { Check(false, "a render context"); return; }
        auto* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
        cairo_save(cr);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_paint(cr);
        cairo_restore(cr);
        UltraCanvasColumnsTreeView tree("tree", 0, 0, kWidth, kHeight);
        tree.SetBounds(Rect2Df(0, 0, kWidth, kHeight));
        TreeColumnStyle style;
        style.columnGap = 0;
        style.headerHeight = kHeader;
        style.headerBackground = Colors::White;
        style.headerBorderColor = Colors::White;
        style.headerTextColor = Colors::Black;
        tree.SetColumnStyle(style);
        tree.SetRowHeight(kRow);
        tree.SetBackgroundColor(Colors::White);
        tree.SetBorders(0);
        tree.SetLineStyle(TreeLineStyle::NoLine);
        tree.SetShowExpandButtons(false);
        tree.SetColumnsResizable(false);
        tree.SetTextColor(Colors::Black);
        tree.SetColumns({{"name", "", 100, 0, 1.0f, TextAlignment::Left, Colors::Transparent, Colors::Transparent, 0, true},
                         {"text", title, kColumn, 0, 1.0f, alignment},
                         {"rest", "", 100, 0, 1.0f, TextAlignment::Left}});
        tree.SetShowColumnHeader(true);
        tree.SetRootVisible(false);
        tree.SetRootNode(TreeNodeData("root", ""));
        TreeNodeData row("row", "");
        row.SetCell("text", cell);
        tree.AddNode("root", row);
        tree.Render(ctx.get(), Rect2Df(0, 0, kWidth, kHeight));

        cairo_surface_t* surface = cairo_get_target(cr);
        cairo_surface_flush(surface);
        const unsigned char* data = cairo_image_surface_get_data(surface);
        const int stride = cairo_image_surface_get_stride(surface);
        look([data, stride](int top, int bottom) {
            Ink ink;
            for (int x = 0; x < kWidth; ++x)
                for (int y = top; y < bottom; ++y) {
                    // The green of an opaque pixel: the text is black on white.
                    const auto pixel = *reinterpret_cast<const uint32_t*>(data + y * stride + x * 4);
                    if (((pixel >> 8) & 0xFF) > 128) continue;
                    if (ink.left < 0) ink.left = x;
                    ink.right = x;
                    break;
                }
            return ink;
        });
    };

    // The middle column's edges, from the view's own layout: a Latin text at
    // its left and at its right.
    int left = 0, right = 0;
    draw(kLatin, kLatin, TextAlignment::Left, [&](const auto& band) { left = band(0, kHeader).left; });
    draw(kLatin, kLatin, TextAlignment::Right, [&](const auto& band) { right = band(0, kHeader).right; });
    Check(right - left > kColumn - 10 && right - left <= kColumn, "the column is as wide as it was set");

    const auto together = [](int a, int b) { return std::abs(a - b) <= 3; };
    for (const std::string& text : {kLatin, kHebrew, kArabic}) {
        const std::string name = text == kLatin ? "a Latin" : text == kHebrew ? "a Hebrew" : "an Arabic";
        draw(text, "12,5", TextAlignment::Right, [&](const auto& band) {
            const Ink title = band(0, kHeader), cell = band(kHeader, kHeader + kRow);
            Check(title.Any() && cell.Any(), "title and number are drawn, " + name + " one");
            Check(together(title.right, right), name + " title of a right-aligned column is at its right");
            Check(together(title.right, cell.right), "... over the number under it");
        });
        draw(text, text, TextAlignment::Left, [&](const auto& band) {
            const Ink title = band(0, kHeader), cell = band(kHeader, kHeader + kRow);
            Check(together(title.left, left), name + " title of a left-aligned column is at its left");
            Check(together(cell.left, left), "... and so is " + name + " cell");
        });
        draw(text, text, TextAlignment::Center, [&](const auto& band) {
            const Ink title = band(0, kHeader);
            Check(together((title.left + title.right) / 2, (left + right) / 2), name + " title is centred as before");
        });
    }

    // One too long for its column ends in an ellipsis and stays in it.
    std::string sentence = kHebrew;
    for (int i = 0; i < 8; ++i) sentence += " " + kHebrew;
    for (const TextAlignment alignment : {TextAlignment::Left, TextAlignment::Right})
        draw(sentence, sentence, alignment, [&](const auto& band) {
            const Ink title = band(0, kHeader), cell = band(kHeader, kHeader + kRow);
            Check(title.left >= left - 3 && title.right <= right + 3, "a long title stays in its column");
            Check(cell.left >= left - 3 && cell.right <= right + 3, "... and a long cell");
        });

    std::printf("ColumnsTreeAlignmentTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}

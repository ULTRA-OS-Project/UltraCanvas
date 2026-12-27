// Tests/SpinnerGlyphSizeTest.cpp
// The spinner's step arrows are in proportion to the number beside them.
//
// The arrows were a fixed 8 px whatever the text size. Where the body text
// is small (Windows: 9) they stood as tall as the digits and read as the
// heaviest thing in the field. SpinnerVisualStyle::glyphSize is now the
// glyph's extent at a 12-size text, and the glyph follows the field's text
// size from there - in whole pixels, and never past its button. Drawn
// offscreen and read back: the width of the arrow's ink in the button column.
//
// Usage: SpinnerGlyphSizeTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasSpinner.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRenderContext.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

struct Box {
    int left = 1 << 30, top = 1 << 30, right = -1, bottom = -1;
    bool Empty() const { return right < 0; }
    int Width() const { return Empty() ? 0 : right - left + 1; }
    int Height() const { return Empty() ? 0 : bottom - top + 1; }
};

// The black of the up arrow: the button column's upper half of a white
// 120 x `h` spinner whose text is `fontSize`.
Box UpArrow(double fontSize, float glyphSize, int h) {
    const int w = 120;
    auto spinner = CreateIntSpinner("spin", 0, 0, w, h, 0, 100, 50, 1);
    SpinnerVisualStyle style = spinner->GetStyle();
    style.backgroundColor = style.buttonColor = style.buttonHoverColor = style.buttonPressedColor = Colors::White;
    style.borderColor = style.buttonBorderColor = style.focusBorderColor = Colors::White;
    style.textColor = Colors::White;             // the number is not what is measured
    style.glyphColor = Colors::Black;
    style.glyphSize = glyphSize;
    style.fontStyle.fontSize = fontSize;
    spinner->SetStyle(style);
    CSSLayout::LayoutContext lctx;
    spinner->Arrange(Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)), lctx);
    auto ctx = CreateRenderContext(Size2Di(w, h), nullptr);
    ctx->Clear(Color(255, 255, 255, 255));
    spinner->Render(ctx.get(), Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)));
    UCPixmap pixmap;
    pixmap.Init(w, h);
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.MarkDirty();
    pixmap.Flush();
    Box box;
    const int column = w - static_cast<int>(style.buttonThickness);
    for (int y = 0; y < h / 2; ++y) {
        for (int x = column; x < w; ++x) {
            const int green = static_cast<int>((pixmap.GetPixel(x, y) >> 8) & 0xFF);
            if (green > 128) continue;
            box.left = std::min(box.left, x); box.right = std::max(box.right, x);
            box.top = std::min(box.top, y); box.bottom = std::max(box.bottom, y);
        }
    }
    return box;
}

std::string Size(const Box& b) { return std::to_string(b.Width()) + " x " + std::to_string(b.Height()) + " px"; }

} // namespace

int main() {
    UCImage::InitializeImageSubsysterm("SpinnerGlyphSizeTest");

    const Box at12 = UpArrow(12.0, 8.0f, 26);
    const Box at9 = UpArrow(9.0, 8.0f, 26);
    const Box at11 = UpArrow(11.0, 8.0f, 26);
    Check(!at12.Empty() && !at9.Empty(), "the arrow is drawn (" + Size(at12) + " at 12, " + Size(at9) + " at 9)");
    Check(at12.Width() == 8, "at a 12-size text the arrow is the style's 8 px wide (" + Size(at12) + ")");
    Check(at9.Width() == 6, "at a 9-size text (Windows' body text) it is 6 px wide (" + Size(at9) + ")");
    Check(at11.Width() == 8, "at an 11-size text it rounds to 8 px, whole pixels (" + Size(at11) + ")");
    Check(at9.Height() < at12.Height(), "and it is less tall with the smaller text");

    // A glyph asked for at half the size is half the size
    const Box half = UpArrow(12.0, 4.0f, 26);
    Check(half.Width() == 4, "glyphSize 4 at a 12-size text is 4 px wide (" + Size(half) + ")");

    // A large text does not push the arrow out of its button: 18 px wide,
    // half the field's height each
    const Box large = UpArrow(30.0, 8.0f, 26);
    Check(!large.Empty() && large.Width() <= 14 && large.Height() <= 11,
          "with a 30-size text the arrow stays inside its button (" + Size(large) + ")");

    std::printf("%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures;
}

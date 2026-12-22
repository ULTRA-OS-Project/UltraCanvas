// Tests/SegmentedIconAboveTest.cpp
// SegmentedControlStyle::iconAbove: a segment's icon above its caption.
//
// A segmented control drew a segment's icon beside its caption only. A
// choice that is best shown as a small picture with its name under it - a
// page upright or on its side, with "Portrait" and "Landscape" (ArtCreator's
// page window) - needs the two one above the other. Drawn offscreen and
// read back:
//
//  1. Beside (the default): the icon is left of the caption, on its line.
//  2. Above (iconAbove): the icon is over the caption, clear of it by the
//     style's iconSpacing, each centred across its segment, and the two as
//     one group in the middle of the segment's height.
//  3. A segment with only an icon, or only a caption, is drawn as ever.
//  4. Captions wider than the control (style.minFontSize): drawn smaller,
//     all of them, instead of shortened - and at full size where they fit.
//
// The icon is a red square written to the temporary folder; the caption is
// black, so the two are told apart by colour.
//
// Usage: SegmentedIconAboveTest
// Exit code is the number of failed checks.
// Version: 1.1.0 - captions drawn smaller to fit (minFontSize)
// Version: 1.0.1 - the room above and below may differ either way (a descender's reach is the font's)
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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
    double CentreX() const { return (left + right + 1) / 2.0; }
    double CentreY() const { return (top + bottom + 1) / 2.0; }
    void Add(int x, int y) {
        left = std::min(left, x); right = std::max(right, x);
        top = std::min(top, y); bottom = std::max(bottom, y);
    }
};

// The red of the icon and the black of the caption in columns [x0, x1).
struct Drawn { Box icon, text; };

Drawn Draw(UltraCanvasSegmentedControl& control, int w, int h, int x0, int x1) {
    CSSLayout::LayoutContext lctx;
    control.Arrange(Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)), lctx);
    auto ctx = CreateRenderContext(Size2Di(w, h), nullptr);
    ctx->Clear(Color(255, 255, 255, 255));
    control.Render(ctx.get(), Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)));
    UCPixmap pixmap;
    pixmap.Init(w, h);
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.MarkDirty();
    pixmap.Flush();
    Drawn d;
    for (int y = 0; y < h; ++y) {
        for (int x = x0; x < x1; ++x) {
            const uint32_t p = pixmap.GetPixel(x, y);
            const int r = static_cast<int>((p >> 16) & 0xFF), g = static_cast<int>((p >> 8) & 0xFF),
                      b = static_cast<int>(p & 0xFF);
            if (r > 200 && g < 80 && b < 80) d.icon.Add(x, y);
            else if (r < 110 && g < 110 && b < 110) d.text.Add(x, y);
        }
    }
    return d;
}

std::shared_ptr<UltraCanvasSegmentedControl> MakeControl(int w, int h, bool above, int spacing) {
    auto control = CreateSegmentedControl("switch", 0, 0, w, h);
    SegmentedControlStyle style = control->GetStyle();
    style.normalColor = style.selectedColor = style.hoverColor = Colors::White;
    style.normalTextColor = style.selectedTextColor = style.hoverTextColor = Colors::Black;
    style.borderWidth = 0;
    style.separatorWidth = 0;
    style.fontSize = 12;
    style.iconSize = 16;
    style.iconSpacing = spacing;
    style.iconAbove = above;
    control->SetStyle(style);
    control->SetWidthMode(SegmentWidthMode::Equal);
    return control;
}

std::string Place(const Box& b) {
    if (b.Empty()) return "(nothing)";
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "(%d..%d across, %d..%d down)", b.left, b.right, b.top, b.bottom);
    return buffer;
}

} // namespace

int main() {
    UCImage::InitializeImageSubsysterm("SegmentedIconAboveTest");

    // The icon: a red square that fills its 16 x 16.
    const std::filesystem::path iconFile = std::filesystem::temp_directory_path() / "uc-segmented-icon-above-test.svg";
    {
        std::ofstream out(iconFile, std::ios::binary | std::ios::trunc);
        out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\">"
               "<rect x=\"0\" y=\"0\" width=\"16\" height=\"16\" fill=\"#ff0000\"/></svg>";
    }
    const std::string icon = PathToUtf8(iconFile);
    const int w = 240, h = 60, half = w / 2;

    std::printf("1. beside its caption (the default)\n");
    {
        auto control = MakeControl(w, h, false, 6);
        control->AddSegment("Portrait", icon);
        control->AddSegment("Landscape", icon);
        const Drawn d = Draw(*control, w, h, 0, half);
        Check(!d.icon.Empty() && !d.text.Empty(), "the icon and the caption are drawn " + Place(d.icon) + " " + Place(d.text));
        Check(d.icon.right < d.text.left, "the icon is left of the caption");
        Check(std::fabs(d.icon.CentreY() - h / 2.0) <= 1.0, "the icon is on the segment's middle line");
    }

    std::printf("2. above its caption (iconAbove)\n");
    for (int segment = 0; segment < 2; ++segment) {
        const int spacing = 3;
        auto control = MakeControl(w, h, true, spacing);
        control->AddSegment("Portrait", icon);
        control->AddSegment("Landscape", icon);
        const int x0 = segment * half, x1 = x0 + half;
        const Drawn d = Draw(*control, w, h, x0, x1);
        const std::string which = segment == 0 ? "the first segment: " : "the second segment: ";
        Check(!d.icon.Empty() && !d.text.Empty(), which + "the icon and the caption are drawn " + Place(d.icon) + " " + Place(d.text));
        if (d.icon.Empty() || d.text.Empty()) continue;
        Check(d.icon.bottom < d.text.top, which + "the icon is above the caption");
        Check(d.icon.right - d.icon.left + 1 == 16 && d.icon.bottom - d.icon.top + 1 == 16,
              which + "the icon keeps its 16 x 16");
        const double middle = (x0 + x1) / 2.0;
        Check(std::fabs(d.icon.CentreX() - middle) <= 1.0, which + "the icon is centred across the segment");
        Check(std::fabs(d.text.CentreX() - middle) <= 1.5, which + "the caption is centred across the segment");
        // The group in the middle of the height: about as much room above
        // the icon as under the caption. The caption's ink is not its line:
        // a word without a descender ends short of the line's foot (more
        // room below), one with a descender reaches it - and how far is the
        // font's, which differs between the platforms. So the two rooms may
        // differ by a line's slack either way, not by more.
        const int above = d.icon.top, below = h - 1 - d.text.bottom;
        Check(above > 4 && below > 4 && std::abs(below - above) <= 8,
              which + "the two are in the middle of the segment's height (" + std::to_string(above) + " px above, " +
              std::to_string(below) + " px below)");
        // The gap is the style's spacing and what the caption's line keeps above its ink
        const int gap = d.text.top - d.icon.bottom - 1;
        Check(gap >= spacing && gap <= spacing + 8, which + "the caption starts " + std::to_string(gap) + " px under the icon");
    }

    std::printf("3. an icon alone, or a caption alone, is drawn as ever\n");
    {
        auto control = MakeControl(w, h, true, 3);
        control->AddSegment("", icon);
        control->AddSegment("Landscape");
        const Drawn first = Draw(*control, w, h, 0, half);
        const Drawn second = Draw(*control, w, h, half, w);
        Check(!first.icon.Empty() && first.text.Empty(), "an icon alone is drawn");
        Check(std::fabs(first.icon.CentreX() - half / 2.0) <= 1.0 && std::fabs(first.icon.CentreY() - h / 2.0) <= 1.0,
              "and sits in the middle of its segment " + Place(first.icon));
        Check(second.icon.Empty() && !second.text.Empty(), "a caption alone is drawn");
        Check(std::fabs(second.text.CentreX() - (half + half / 2.0)) <= 1.5 && std::fabs(second.text.CentreY() - h / 2.0) <= 3.0,
              "and sits in the middle of its segment " + Place(second.text));
    }

    std::printf("4. captions too wide for the control\n");
    for (const SegmentWidthMode mode : {SegmentWidthMode::Equal, SegmentWidthMode::FitContent}) {
        const std::string which = mode == SegmentWidthMode::Equal ? "equal segments: " : "segments by content: ";
        // The first caption's ink in a control of that width.
        auto first = [&](int width, float smallest) {
            auto control = MakeControl(width, h, false, 6);
            SegmentedControlStyle style = control->GetStyle();
            style.paddingHorizontal = 4;
            style.minFontSize = smallest;
            control->SetStyle(style);
            control->SetWidthMode(mode);
            control->AddSegment("Mmmmmmmmmm");
            control->AddSegment("Mmmmmmmmmm");
            return Draw(*control, width, h, 0, width / 2).text;
        };
        auto across = [](const Box& b) { return b.Empty() ? 0.0 : b.right - b.left + 1.0; };
        auto down = [](const Box& b) { return b.Empty() ? 1.0 : b.bottom - b.top + 1.0; };
        const Box full = first(400, 0.0f);
        const int narrow = static_cast<int>(across(full) * 0.85) * 2 + 16;
        const Box same = first(400, 8.0f), cut = first(narrow, 0.0f), small = first(narrow, 8.0f);
        Check(across(same) == across(full) && down(same) == down(full), which + "where they fit they keep their size");
        Check(across(cut) < across(full) && down(cut) == down(full), which + "else they are shortened " + Place(cut));
        Check(down(small) < down(full) && std::fabs(across(small) / down(small) - across(full) / down(full)) < 1.6,
              which + "with a smallest size they are all there, smaller " + Place(small) + ", full size " + Place(full));
    }

    std::error_code ec;
    std::filesystem::remove(iconFile, ec);
    std::printf("%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures;
}
